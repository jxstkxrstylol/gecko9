/*
 * Remote JS-shell test agent for stock 9front.
 *
 * Listens on TCP 20701, reads a length-prefixed command from the host test
 * wrapper, runs /tmp/js in a child, captures stdout/stderr, and writes the
 * exit code and captured output back. Used only by js/harness/js-remote.py so
 * unmodified SpiderMonkey test harnesses can drive the Plan 9 shell.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>

#define AGENT_PORT 20701
#define MAX_ARGS   512
#define MAX_OUT    (64u * 1024u * 1024u)
#define MAX_TIMEOUT 600u

static int read_full(int fd, void *buf, size_t n) {
    unsigned char *p = (unsigned char *)buf;
    while (n > 0) {
        long r = read(fd, p, n);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

static int write_full(int fd, const void *buf, size_t n) {
    const unsigned char *p = (const unsigned char *)buf;
    while (n > 0) {
        long r = write(fd, p, n);
        if (r < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (r == 0) return -1;
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

static int read_u32(int fd, unsigned *v) {
    unsigned char b[4];
    if (read_full(fd, b, 4) < 0) return -1;
    *v = (unsigned)b[0] | ((unsigned)b[1] << 8) |
         ((unsigned)b[2] << 16) | ((unsigned)b[3] << 24);
    return 0;
}

static int write_u32(int fd, unsigned v) {
    unsigned char b[4];
    b[0] = v & 0xff;
    b[1] = (v >> 8) & 0xff;
    b[2] = (v >> 16) & 0xff;
    b[3] = (v >> 24) & 0xff;
    return write_full(fd, b, 4);
}

static char *read_str(int fd) {
    unsigned len;
    if (read_u32(fd, &len) < 0 || len > 1024u * 1024u) return 0;
    char *s = (char *)malloc(len + 1);
    if (!s) return 0;
    if (len && read_full(fd, s, len) < 0) {
        free(s);
        return 0;
    }
    s[len] = 0;
    return s;
}

static void write_empty_response(int fd, int code) {
    write_u32(fd, (unsigned)code);
    write_u32(fd, 0);
    write_u32(fd, 0);
}

static unsigned char *read_file(const char *path, unsigned *out_len) {
    *out_len = 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    unsigned cap = 4096, len = 0;
    unsigned char *buf = (unsigned char *)malloc(cap);
    if (!buf) {
        close(fd);
        return 0;
    }
    for (;;) {
        if (len == cap) {
            if (cap >= MAX_OUT) break;
            unsigned ncap = cap * 2;
            if (ncap > MAX_OUT) ncap = MAX_OUT;
            unsigned char *nb = (unsigned char *)realloc(buf, ncap);
            if (!nb) break;
            buf = nb;
            cap = ncap;
        }
        long r = read(fd, buf + len, cap - len);
        if (r < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (r == 0) break;
        len += (unsigned)r;
    }
    close(fd);
    *out_len = len;
    return buf;
}

static void handle_client(int cfd, unsigned seq) {
    unsigned nargs = 0, timeout = 0;
    if (read_u32(cfd, &nargs) < 0 || read_u32(cfd, &timeout) < 0) return;
    if (nargs > MAX_ARGS) {
        write_empty_response(cfd, 125);
        return;
    }
    if (timeout == 0 || timeout > MAX_TIMEOUT) timeout = 120;

    char *cwd = read_str(cfd);
    if (!cwd) {
        write_empty_response(cfd, 125);
        return;
    }
    char *tz = read_str(cfd);
    if (!tz) {
        free(cwd);
        write_empty_response(cfd, 125);
        return;
    }
    if (nargs == 0 && cwd[0] == 0) {
        free(tz);
        free(cwd);
        write_empty_response(cfd, 0); /* ping */
        return;
    }

    char **argv = (char **)calloc(nargs + 2, sizeof(char *));
    if (!argv) {
        free(tz);
        free(cwd);
        write_empty_response(cfd, 125);
        return;
    }
    argv[0] = (char *)"/tmp/js";
    int ok = 1;
    for (unsigned i = 0; i < nargs; i++) {
        argv[i + 1] = read_str(cfd);
        if (!argv[i + 1]) {
            ok = 0;
            break;
        }
    }
    if (!ok) {
        for (unsigned i = 1; i <= nargs; i++) free(argv[i]);
        free(argv);
        free(tz);
        free(cwd);
        write_empty_response(cfd, 125);
        return;
    }
    argv[nargs + 1] = 0;

    char outpath[64], errpath[64];
    snprintf(outpath, sizeof outpath, "/tmp/agent.%u.%u.out", (unsigned)getpid(), seq);
    snprintf(errpath, sizeof errpath, "/tmp/agent.%u.%u.err", (unsigned)getpid(), seq);

    pid_t pid = fork();
    if (pid < 0) {
        for (unsigned i = 1; i <= nargs; i++) free(argv[i]);
        free(argv);
        free(tz);
        free(cwd);
        write_empty_response(cfd, 125);
        return;
    }
    if (pid == 0) {
        if (tz[0]) {
            if (setenv("TZ", tz, 1) != 0) _exit(125);
        } else {
            unsetenv("TZ");
        }
        int f;
        f = open(outpath, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (f >= 0) { dup2(f, 1); if (f != 1) close(f); }
        f = open(errpath, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (f >= 0) { dup2(f, 2); if (f != 2) close(f); }
        f = open("/dev/null", O_RDONLY);
        if (f >= 0) { dup2(f, 0); if (f != 0) close(f); }
        for (int fd = 3; fd < 128; fd++) close(fd);
        if (cwd[0]) chdir(cwd);
        execv("/tmp/js", argv);
        _exit(127);
    }

    int status = 0;
    int code = 125;
    time_t deadline = time(0) + (time_t)timeout;
    int timed_out = 0;
    for (;;) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) {
            if (WIFEXITED(status)) code = WEXITSTATUS(status);
            else if (WIFSIGNALED(status)) code = 128 + WTERMSIG(status);
            else code = 125;
            break;
        }
        if (w < 0) {
            code = 125;
            break;
        }
        if (time(0) >= deadline) {
            timed_out = 1;
            kill(pid, 9);
            waitpid(pid, &status, 0);
            code = 124;
            break;
        }
        usleep(20000);
    }
    (void)timed_out;

    unsigned outlen = 0, errlen = 0;
    unsigned char *out = read_file(outpath, &outlen);
    unsigned char *err = read_file(errpath, &errlen);
    unlink(outpath);
    unlink(errpath);

    write_u32(cfd, (unsigned)code);
    write_u32(cfd, outlen);
    if (outlen && out) write_full(cfd, out, outlen);
    write_u32(cfd, errlen);
    if (errlen && err) write_full(cfd, err, errlen);

    if (out) free(out);
    if (err) free(err);
    for (unsigned i = 1; i <= nargs; i++) free(argv[i]);
    free(argv);
    free(tz);
    free(cwd);
}

int main(void) {
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) {
        fprintf(stderr, "agent: socket: %s\n", strerror(errno));
        return 1;
    }
    int one = 1;
    (void)setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = INADDR_ANY;
    a.sin_port = htons(AGENT_PORT);
    if (bind(lfd, (struct sockaddr *)&a, sizeof a) < 0) {
        fprintf(stderr, "agent: bind: %s\n", strerror(errno));
        return 1;
    }
    if (listen(lfd, 8) < 0) {
        fprintf(stderr, "agent: listen: %s\n", strerror(errno));
        return 1;
    }
    fprintf(stderr, "AGENT_READY pid=%u port=%u\n", (unsigned)getpid(), (unsigned)AGENT_PORT);
    unsigned seq = 0;
    for (;;) {
        struct sockaddr_in c;
        socklen_t clen = sizeof c;
        int cfd = accept(lfd, (struct sockaddr *)&c, &clen);
        if (cfd < 0) {
            if (errno == EINTR) continue;
            usleep(10000);
            continue;
        }
        handle_client(cfd, ++seq);
        close(cfd);
    }
}
