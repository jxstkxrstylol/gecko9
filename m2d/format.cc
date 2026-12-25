#include "libc23.h"

enum { INTMAX = 2147483647 };

static FILE stdin_file = { 0 };
static FILE stdout_file = { 1 };
static FILE stderr_file = { 2 };
FILE *stdin = &stdin_file;
FILE *stdout = &stdout_file;
FILE *stderr = &stderr_file;

enum { SK_FD, SK_BUF };

struct Sink {
	int kind;
	int fd;
	char *buf;
	usize cap;
	usize len;
	bool failed;
};

static bool is_digit(char c)
{
	return c >= '0' && c <= '9';
}

static void sink_write(Sink *s, const char *p, usize n)
{
	if(s->failed || n == 0)
		return;
	if(n > (usize)INTMAX - s->len){
		s->failed = true;
		return;
	}
	if(s->kind == SK_BUF){
		if(s->buf && s->cap > 0){
			usize avail = s->cap - 1;
			if(s->len < avail){
				usize k = n;
				if(k > avail - s->len)
					k = avail - s->len;
				memcpy(s->buf + s->len, p, k);
			}
		}
		s->len += n;
		return;
	}
	usize done = 0;
	while(done < n){
		long k = write(s->fd, p + done, n - done);
		if(k <= 0){
			s->failed = true;
			return;
		}
		done += (usize)k;
	}
	s->len += n;
}

static void sink_pad(Sink *s, char c, usize n)
{
	if(s->failed || n == 0)
		return;
	if(n > (usize)INTMAX - s->len){
		s->failed = true;
		return;
	}
	if(s->kind == SK_BUF){
		if(s->buf && s->cap > 0){
			usize avail = s->cap - 1;
			if(s->len < avail){
				usize k = n;
				if(k > avail - s->len)
					k = avail - s->len;
				memset(s->buf + s->len, c, k);
			}
		}
		s->len += n;
		return;
	}
	char block[64];
	memset(block, c, sizeof block);
	usize done = 0;
	while(done < n){
		usize k = n - done;
		if(k > sizeof block)
			k = sizeof block;
		long w = write(s->fd, block, k);
		if(w <= 0){
			s->failed = true;
			return;
		}
		done += (usize)w;
	}
	s->len += n;
}

static int sink_finish(Sink *s)
{
	if(s->kind == SK_BUF && s->buf && s->cap > 0){
		usize pos = s->len;
		if(pos >= s->cap)
			pos = s->cap - 1;
		s->buf[pos] = 0;
	}
	return s->failed ? -1 : (int)s->len;
}

static usize make_digits(char *out, unsigned long long v, unsigned base,
	bool upper, bool suppress_zero)
{
	char tmp[32];
	usize n = 0;
	if(v == 0){
		if(suppress_zero)
			return 0;
		out[0] = '0';
		return 1;
	}
	while(v != 0){
		unsigned d = (unsigned)(v % base);
		if(d < 10)
			tmp[n++] = (char)('0' + d);
		else
			tmp[n++] = (char)((upper ? 'A' : 'a') + d - 10);
		v /= base;
	}
	for(usize i = 0; i < n; i++)
		out[i] = tmp[n - 1 - i];
	return n;
}

static void emit_numeric(Sink *s, const char *prefix, usize prelen,
	char *digits, usize dlen, usize zfill, usize width, bool left,
	char padchar, bool pad_after_prefix)
{
	usize content = prelen + zfill + dlen;
	usize pad = width > content ? width - content : 0;
	if(left){
		sink_write(s, prefix, prelen);
		sink_pad(s, '0', zfill);
		sink_write(s, digits, dlen);
		sink_pad(s, ' ', pad);
	}else if(pad_after_prefix){
		sink_write(s, prefix, prelen);
		sink_pad(s, padchar, pad);
		sink_pad(s, '0', zfill);
		sink_write(s, digits, dlen);
	}else{
		sink_pad(s, ' ', pad);
		sink_write(s, prefix, prelen);
		sink_pad(s, '0', zfill);
		sink_write(s, digits, dlen);
	}
}

enum Len { LEN_NONE, LEN_HH, LEN_H, LEN_L, LEN_LL, LEN_Z, LEN_T, LEN_J };

static long long take_signed(va_list ap, Len len)
{
	switch(len){
	case LEN_HH: return (signed char)__builtin_va_arg(ap, int);
	case LEN_H: return (short)__builtin_va_arg(ap, int);
	case LEN_L: return __builtin_va_arg(ap, long);
	case LEN_LL: return __builtin_va_arg(ap, long long);
	case LEN_Z: return __builtin_va_arg(ap, long);
	case LEN_T: return __builtin_va_arg(ap, long);
	case LEN_J: return __builtin_va_arg(ap, long long);
	default: return __builtin_va_arg(ap, int);
	}
}

static unsigned long long take_unsigned(va_list ap, Len len)
{
	switch(len){
	case LEN_HH: return (unsigned char)__builtin_va_arg(ap, int);
	case LEN_H: return (unsigned short)__builtin_va_arg(ap, int);
	case LEN_L: return __builtin_va_arg(ap, unsigned long);
	case LEN_LL: return __builtin_va_arg(ap, unsigned long long);
	case LEN_Z: return __builtin_va_arg(ap, unsigned long);
	case LEN_T: return __builtin_va_arg(ap, unsigned long);
	case LEN_J: return __builtin_va_arg(ap, unsigned long long);
	default: return __builtin_va_arg(ap, unsigned int);
	}
}

static void format_common(Sink *s, const char *fmt, va_list ap_in)
{
	if(fmt == nullptr){
		s->failed = true;
		return;
	}
	va_list ap;
	__builtin_va_copy(ap, ap_in);
	const char *p = fmt;
	while(*p && !s->failed){
		const char *lit = p;
		while(*p && *p != '%')
			p++;
		if(p > lit)
			sink_write(s, lit, (usize)(p - lit));
		if(*p == 0)
			break;

		const char *start = p;
		p++;
		if(*p == 0){
			sink_write(s, start, 1);
			break;
		}

		bool left = false, plus = false, space = false;
		bool alt = false, zero = false;
		for(;; p++){
			if(*p == '-')
				left = true;
			else if(*p == '+')
				plus = true;
			else if(*p == ' ')
				space = true;
			else if(*p == '#')
				alt = true;
			else if(*p == '0')
				zero = true;
			else
				break;
		}

		bool bad = false;
		usize width = 0;
		if(*p == '*'){
			int w = __builtin_va_arg(ap, int);
			p++;
			if(w < 0){
				left = true;
				width = (usize)(-(long long)w);
			}else
				width = (usize)w;
		}else{
			while(is_digit(*p)){
				unsigned d = (unsigned)(*p - '0');
				if(!bad){
					if(width > ((usize)INTMAX - d) / 10)
						bad = true;
					else
						width = width * 10 + d;
				}
				p++;
			}
		}

		bool have_prec = false;
		usize prec = 0;
		if(*p == '.'){
			p++;
			have_prec = true;
			if(*p == '*'){
				int pr = __builtin_va_arg(ap, int);
				p++;
				if(pr < 0)
					have_prec = false;
				else
					prec = (usize)pr;
			}else{
				while(is_digit(*p)){
					unsigned d = (unsigned)(*p - '0');
					if(!bad){
						if(prec > ((usize)INTMAX - d) / 10)
							bad = true;
						else
							prec = prec * 10 + d;
					}
					p++;
				}
			}
		}

		Len len = LEN_NONE;
		if(*p == 'h'){
			p++;
			if(*p == 'h'){
				p++;
				len = LEN_HH;
			}else
				len = LEN_H;
		}else if(*p == 'l'){
			p++;
			if(*p == 'l'){
				p++;
				len = LEN_LL;
			}else
				len = LEN_L;
		}else if(*p == 'z'){
			p++;
			len = LEN_Z;
		}else if(*p == 't'){
			p++;
			len = LEN_T;
		}else if(*p == 'j'){
			p++;
			len = LEN_J;
		}

		if(*p == 0){
			sink_write(s, start, (usize)(p - start));
			break;
		}
		char conv = *p++;
		const char *end = p;

		if(conv == '%'){
			sink_write(s, "%", 1);
			continue;
		}
		bool supported = conv == 'd' || conv == 'i' || conv == 'u'
			|| conv == 'o' || conv == 'x' || conv == 'X'
			|| conv == 'c' || conv == 's' || conv == 'p';
		if(bad || !supported){
			sink_write(s, start, (usize)(end - start));
			continue;
		}

		if(conv == 'd' || conv == 'i'){
			long long sv = take_signed(ap, len);
			bool neg = sv < 0;
			unsigned long long uv = neg
				? 0ULL - (unsigned long long)sv
				: (unsigned long long)sv;
			const char *pre = "";
			usize prelen = 0;
			if(neg){
				pre = "-";
				prelen = 1;
			}else if(plus){
				pre = "+";
				prelen = 1;
			}else if(space){
				pre = " ";
				prelen = 1;
			}
			char digits[32];
			usize n = make_digits(digits, uv, 10, false,
				have_prec && prec == 0);
			usize zfill = have_prec && prec > n ? prec - n : 0;
			bool zpad = zero && !have_prec;
			emit_numeric(s, pre, prelen, digits, n, zfill, width,
				left, zpad ? '0' : ' ', zpad);
			continue;
		}

		if(conv == 'u' || conv == 'o' || conv == 'x' || conv == 'X'){
			unsigned long long uv = take_unsigned(ap, len);
			bool nonzero = uv != 0;
			unsigned base = conv == 'o' ? 8 : (conv == 'u' ? 10 : 16);
			bool upper = conv == 'X';
			char digits[32];
			usize n = make_digits(digits, uv, base, upper,
				have_prec && prec == 0);
			usize zfill = have_prec && prec > n ? prec - n : 0;
			const char *pre = "";
			usize prelen = 0;
			if(conv == 'o' && alt){
				if(n == 0){
					digits[0] = '0';
					n = 1;
				}else if(digits[0] != '0' && zfill == 0)
					zfill = 1;
			}else if((conv == 'x' || conv == 'X') && alt && nonzero){
				pre = upper ? "0X" : "0x";
				prelen = 2;
			}
			bool zpad = zero && !have_prec;
			emit_numeric(s, pre, prelen, digits, n, zfill, width,
				left, zpad ? '0' : ' ', zpad);
			continue;
		}

		if(conv == 'p'){
			void *pv = __builtin_va_arg(ap, void *);
			unsigned long long uv = (unsigned long long)(unsigned long)pv;
			char digits[32];
			usize n = make_digits(digits, uv, 16, false, false);
			usize zfill = have_prec && prec > n ? prec - n : 0;
			bool zpad = zero && !have_prec;
			emit_numeric(s, "0x", 2, digits, n, zfill, width,
				left, zpad ? '0' : ' ', zpad);
			continue;
		}

		if(conv == 'c'){
			char ch = (char)__builtin_va_arg(ap, int);
			usize pad = width > 1 ? width - 1 : 0;
			if(left){
				sink_write(s, &ch, 1);
				sink_pad(s, ' ', pad);
			}else{
				sink_pad(s, ' ', pad);
				sink_write(s, &ch, 1);
			}
			continue;
		}

		const char *str = __builtin_va_arg(ap, const char *);
		if(str == nullptr)
			str = "(null)";
		usize slen = strlen(str);
		if(have_prec && prec < slen)
			slen = prec;
		usize pad = width > slen ? width - slen : 0;
		if(left){
			sink_write(s, str, slen);
			sink_pad(s, ' ', pad);
		}else{
			sink_pad(s, ' ', pad);
			sink_write(s, str, slen);
		}
	}
	__builtin_va_end(ap);
}

extern "C" int vsnprintf(char *buf, usize size, const char *fmt, va_list ap)
{
	Sink s = { SK_BUF, -1, buf, size, 0, false };
	format_common(&s, fmt, ap);
	return sink_finish(&s);
}

extern "C" int snprintf(char *buf, usize size, const char *fmt, ...)
{
	va_list ap;
	__builtin_va_start(ap, fmt);
	int r = vsnprintf(buf, size, fmt, ap);
	__builtin_va_end(ap);
	return r;
}

extern "C" int sprintf(char *buf, const char *fmt, ...)
{
	Sink s = { SK_BUF, -1, buf, (usize)-1, 0, false };
	va_list ap;
	__builtin_va_start(ap, fmt);
	format_common(&s, fmt, ap);
	__builtin_va_end(ap);
	return sink_finish(&s);
}

extern "C" int vfprintf(FILE *stream, const char *fmt, va_list ap)
{
	if(stream == nullptr || stream->fd < 0)
		return -1;
	Sink s = { SK_FD, stream->fd, nullptr, 0, 0, false };
	format_common(&s, fmt, ap);
	return sink_finish(&s);
}

extern "C" int fprintf(FILE *stream, const char *fmt, ...)
{
	va_list ap;
	__builtin_va_start(ap, fmt);
	int r = vfprintf(stream, fmt, ap);
	__builtin_va_end(ap);
	return r;
}

extern "C" int vprintf(const char *fmt, va_list ap)
{
	return vfprintf(stdout, fmt, ap);
}

extern "C" int printf(const char *fmt, ...)
{
	va_list ap;
	__builtin_va_start(ap, fmt);
	int r = vfprintf(stdout, fmt, ap);
	__builtin_va_end(ap);
	return r;
}
