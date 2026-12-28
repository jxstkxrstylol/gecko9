/* Compatibility shim for the pinned cc9 base archive.
 *
 * The tracked runtime/n9libc.c signal() calls cc9_signal_install(), which
 * lives in a newer posix_llvm.c than the one in the pinned base archive.
 * The base archive's sigaction() shares its handler table with n9libc.c
 * through cc9_set_sigh(), so route the install through sigaction().
 */
#include <signal.h>
#include <string.h>

typedef void (*n9_sigh)(int);

n9_sigh cc9_signal_install(int s, n9_sigh h)
{
    struct sigaction act, old;

    if (s < 0 || s >= NSIG)
        return (n9_sigh)SIG_ERR;
    memset(&act, 0, sizeof act);
    act.sa_handler = h;
    memset(&old, 0, sizeof old);
    if (sigaction(s, &act, &old) < 0)
        return (n9_sigh)SIG_ERR;
    return old.sa_handler;
}
