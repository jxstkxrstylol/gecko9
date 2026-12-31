/* cc9 POSIX time environment for Plan 9.
 *
 * The pinned posix_llvm.o used to provide tzset/localtime_r/mktime as UTC
 * stubs. Plan 9 programs keep the user time zone in /env/TZ (when set by a
 * POSIX tool) and the 9front system zone in /env/timezone. This implements
 * the POSIX TZ string forms needed by hosted software (for example
 * PST8PDT, EST5EDT, CET-1CEST, UTC0) and falls back to /env/timezone when TZ
 * is absent or names :/etc/localtime. The legacy symbols in posix_llvm.o are
 * renamed by build-runtime.sh so these definitions are the ones linked.
 */
#include <time.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>

extern struct tm *gmtime_r(const time_t *, struct tm *);

char *tzname[2] = { "UTC", "UTC" };
long timezone = 0;
int daylight = 0;

typedef struct PosixRule {
	int kind;               /* 'M', 'J', or 'N' (0..365) */
	int month;              /* 1..12 for 'M' */
	int week;               /* 1..5 for 'M', 5 means last */
	int wday;               /* 0..6, Sunday = 0 */
	int day;                /* Julian day for 'J'/'N' */
	int time;               /* seconds after local midnight */
} PosixRule;

typedef struct ZoneState {
	int kind;               /* 0 = UTC/unknown, 1 = POSIX TZ, 2 = /env/timezone */
	char stdname[32];
	char dstname[32];
	long stdoff;            /* seconds east of UTC (local = UTC + stdoff) */
	long dstoff;
	int hasdst;
	PosixRule start, end;
	/* /env/timezone transition pairs, in local standard seconds. */
	long npairs;
	long pairs[150];
} ZoneState;

static ZoneState zone;
static int zone_loaded;

static long long
floordiv(long long a, long long b)
{
	long long q = a / b;
	long long r = a % b;
	if(r < 0)
		q--;
	return q;
}

static long long
floormod(long long a, long long b)
{
	long long r = a % b;
	if(r < 0)
		r += b;
	return r;
}

static int
isleap(long long y)
{
	return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
}

static int
daysinmonth(long long y, int m)
{
	static const int dim[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
	if(m < 1 || m > 12)
		return 30;
	if(m == 2 && isleap(y))
		return 29;
	return dim[m-1];
}

/* Days since 1970-01-01 from a proleptic Gregorian civil date. */
static long long
days_from_civil(long long y, int m, int d)
{
	long long era, yoe, doe;
	unsigned uyoe, udoy, udoe;

	y -= m <= 2;
	era = (y >= 0 ? y : y - 399) / 400;
	yoe = y - era * 400;
	uyoe = (unsigned)yoe;
	udoy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
	udoe = uyoe * 365 + uyoe / 4 - uyoe / 100 + udoy;
	doe = (long long)udoe;
	return era * 146097 + doe - 719468;
}

static int
is_name_char(int c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static const char *
parse_tzname(const char *p, char *out, size_t outsz)
{
	size_t n = 0;
	if(*p == '<'){
		p++;
		while(*p && *p != '>'){
			if(n + 1 < outsz)
				out[n++] = *p;
			p++;
		}
		if(*p != '>')
			return 0;
		p++;
	}else{
		while(is_name_char((unsigned char)*p)){
			if(n + 1 < outsz)
				out[n++] = *p;
			p++;
		}
	}
	if(n == 0)
		return 0;
	out[n] = 0;
	return p;
}

/* Parse [+-]hh[:mm[:ss]] in POSIX seconds-west-of-UTC form. */
static const char *
parse_offset(const char *p, long *out)
{
	long sign = 1, h = 0, m = 0, s = 0;
	int nd = 0;

	if(*p == '+'){
		p++;
	}else if(*p == '-'){
		sign = -1;
		p++;
	}
	while(*p >= '0' && *p <= '9'){
		if(nd < 3)
			h = h * 10 + (*p - '0');
		nd++;
		p++;
	}
	if(nd == 0)
		return 0;
	if(*p == ':'){
		p++;
		nd = 0;
		while(*p >= '0' && *p <= '9'){
			if(nd < 2)
				m = m * 10 + (*p - '0');
			nd++;
			p++;
		}
		if(nd == 0)
			return 0;
		if(*p == ':'){
			p++;
			nd = 0;
			while(*p >= '0' && *p <= '9'){
				if(nd < 2)
					s = s * 10 + (*p - '0');
				nd++;
				p++;
			}
			if(nd == 0)
				return 0;
		}
	}
	*out = sign * (h * 3600 + m * 60 + s);
	return p;
}

static int
read_int(const char **pp, int *out)
{
	const char *p = *pp;
	int v = 0, n = 0;
	while(*p >= '0' && *p <= '9'){
		v = v * 10 + (*p - '0');
		p++;
		n++;
	}
	if(n == 0)
		return 0;
	*pp = p;
	*out = v;
	return 1;
}

static const char *
parse_rule(const char *p, PosixRule *r)
{
	memset(r, 0, sizeof(*r));
	r->time = 2 * 3600;
	if(*p == 'M'){
		p++;
		if(!read_int(&p, &r->month) || *p != '.')
			return 0;
		p++;
		if(!read_int(&p, &r->week) || *p != '.')
			return 0;
		p++;
		if(!read_int(&p, &r->wday))
			return 0;
		if(r->month < 1 || r->month > 12 || r->week < 1 || r->week > 5 ||
		   r->wday < 0 || r->wday > 6)
			return 0;
		r->kind = 'M';
	}else if(*p == 'J'){
		p++;
		if(!read_int(&p, &r->day))
			return 0;
		if(r->day < 1 || r->day > 365)
			return 0;
		r->kind = 'J';
	}else if(*p >= '0' && *p <= '9'){
		if(!read_int(&p, &r->day))
			return 0;
		if(r->day < 0 || r->day > 365)
			return 0;
		r->kind = 'N';
	}else
		return 0;
	if(*p == '/'){
		long t;
		p++;
		if(!(p = parse_offset(p, &t)))
			return 0;
		r->time = (int)t;
	}
	return p;
}

static void
set_default_rules(ZoneState *z)
{
	/* The legacy POSIX names map to modern US rules. CET/CEST use the
	 * European rules (last Sunday March/October, 01:00 UTC). */
	int eu = strcmp(z->stdname, "CET") == 0 || strcmp(z->stdname, "CEST") == 0 ||
	         strcmp(z->stdname, "MET") == 0 || strcmp(z->dstname, "CEST") == 0;
	z->start.kind = 'M';
	z->start.month = 3;
	z->start.wday = 0;
	z->end.kind = 'M';
	z->end.month = eu ? 10 : 11;
	z->end.wday = 0;
	if(eu){
		z->start.week = 5;
		z->start.time = 2 * 3600;
		z->end.week = 5;
		z->end.time = 3 * 3600;
	}else{
		z->start.week = 2;
		z->start.time = 2 * 3600;
		z->end.week = 1;
		z->end.time = 2 * 3600;
	}
}

static int
parse_posix_tz(const char *p, ZoneState *z)
{
	long stdwest, dstwest;
	const char *q;

	memset(z, 0, sizeof(*z));
	q = parse_tzname(p, z->stdname, sizeof(z->stdname));
	if(!q)
		return 0;
	p = q;
	if(*p == '+' || *p == '-' || (*p >= '0' && *p <= '9')){
		p = parse_offset(p, &stdwest);
		if(!p)
			return 0;
	}else
		stdwest = 0;
	z->stdoff = -stdwest;
	if(*p == '<' || is_name_char((unsigned char)*p)){
		q = parse_tzname(p, z->dstname, sizeof(z->dstname));
		if(!q)
			return 0;
		p = q;
		dstwest = stdwest - 3600;
		if(*p == '+' || *p == '-' || (*p >= '0' && *p <= '9')){
			p = parse_offset(p, &dstwest);
			if(!p)
				return 0;
		}
		z->hasdst = 1;
		z->dstoff = -dstwest;
		if(*p == ','){
			p++;
			p = parse_rule(p, &z->start);
			if(!p || *p != ',')
				return 0;
			p++;
			p = parse_rule(p, &z->end);
			if(!p)
				return 0;
		}else
			set_default_rules(z);
	}
	if(*p != 0)
		return 0;
	z->kind = 1;
	return 1;
}

static int
read_token(char **pp, char *out, size_t outsz)
{
	char *p = *pp;
	size_t n = 0;
	while(*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
		p++;
	if(!*p)
		return 0;
	while(*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r'){
		if(n + 1 < outsz)
			out[n++] = *p;
		p++;
	}
	if(n == 0)
		return 0;
	out[n] = 0;
	*pp = p;
	return 1;
}

static int
read_long_tok(char **pp, long *out)
{
	char *p = *pp;
	long v = 0;
	int neg = 0, n = 0;
	while(*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
		p++;
	if(*p == '-'){ neg = 1; p++; }
	else if(*p == '+'){ p++; }
	while(*p >= '0' && *p <= '9'){
		v = v * 10 + (*p - '0');
		p++;
		n++;
	}
	if(n == 0)
		return 0;
	if(neg)
		v = -v;
	*out = v;
	*pp = p;
	return 1;
}

static int
load_plan9_zone(const char *path, ZoneState *z)
{
	char buf[4096];
	char *p;
	int fd, n, total = 0;

	memset(z, 0, sizeof(*z));
	fd = open(path, O_RDONLY);
	if(fd < 0)
		return 0;
	while(total < (int)sizeof(buf) - 1){
		n = (int)read(fd, buf + total, sizeof(buf) - 1 - (size_t)total);
		if(n <= 0)
			break;
		total += n;
	}
	close(fd);
	if(total <= 0)
		return 0;
	buf[total] = 0;
	p = buf;
	if(!read_token(&p, z->stdname, sizeof(z->stdname)))
		return 0;
	if(!read_long_tok(&p, &z->stdoff))
		return 0;
	if(!read_token(&p, z->dstname, sizeof(z->dstname)))
		return 0;
	if(!read_long_tok(&p, &z->dstoff))
		return 0;
	z->npairs = 0;
	while(z->npairs < (long)(sizeof(z->pairs) / sizeof(z->pairs[0]))){
		long v;
		if(!read_long_tok(&p, &v))
			break;
		if(v == 0)
			break;
		z->pairs[z->npairs++] = v;
	}
	z->hasdst = z->npairs >= 2;
	z->kind = 2;
	return 1;
}

static void
set_utc_zone(ZoneState *z)
{
	memset(z, 0, sizeof(*z));
	z->kind = 0;
	strcpy(z->stdname, "UTC");
	strcpy(z->dstname, "UTC");
}

static void
refresh_globals(void)
{
	const char *dst = zone.hasdst ? zone.dstname : zone.stdname;
	tzname[0] = zone.stdname;
	tzname[1] = (char *)dst;
	timezone = -zone.stdoff;
	daylight = zone.hasdst ? 1 : 0;
}

void
tzset(void)
{
	const char *tz, *p;
	ZoneState z;

	tz = getenv("TZ");
	if(tz == 0 || *tz == 0){
		if(!load_plan9_zone("/env/timezone", &z))
			set_utc_zone(&z);
		zone = z;
		zone_loaded = 1;
		refresh_globals();
		return;
	}
	p = tz;
	if(*p == ':')
		p++;
	if(*p == '/'){
		if(strcmp(p, "/etc/localtime") == 0){
			if(!load_plan9_zone("/env/timezone", &z))
				set_utc_zone(&z);
		}else
			set_utc_zone(&z);
	}else if(!parse_posix_tz(p, &z)){
		set_utc_zone(&z);
	}
	zone = z;
	zone_loaded = 1;
	refresh_globals();
}

static void
ensure_zone(void)
{
	if(!zone_loaded)
		tzset();
}

static long long
rule_seconds(const PosixRule *r, int year)
{
	long long days;

	if(r->kind == 'M'){
		long long first = days_from_civil(year, r->month, 1);
		int fdow = (int)floormod(first + 4, 7);
		int delta = (r->wday - fdow + 7) % 7;
		int day = 1 + delta + (r->week - 1) * 7;
		int dim = daysinmonth(year, r->month);
		while(day > dim)
			day -= 7;
		days = first + day - 1;
	}else if(r->kind == 'J'){
		int idx = r->day - 1;
		if(isleap(year) && r->day >= 60)
			idx++;
		days = days_from_civil(year, 1, 1) + idx;
	}else{
		days = days_from_civil(year, 1, 1) + r->day;
	}
	return days * 86400 + r->time;
}

static int
posix_is_dst(long long t)
{
	long long start, end;
	int year;
	struct tm tm;
	time_t localstd;

	localstd = (time_t)(t + zone.stdoff);
	if(!gmtime_r(&localstd, &tm))
		return 0;
	year = tm.tm_year + 1900;
	start = rule_seconds(&zone.start, year) - zone.stdoff;
	end = rule_seconds(&zone.end, year) - zone.dstoff;
	if(start < end)
		return t >= start && t < end;
	return t >= start || t < end;
}

static int
file_is_dst(long long t)
{
	long long localstd = t + zone.stdoff;
	long i;
	for(i = 0; i + 1 < zone.npairs; i += 2){
		if(localstd >= zone.pairs[i] && localstd < zone.pairs[i + 1])
			return 1;
	}
	return 0;
}

static int
zone_is_dst(long long t)
{
	if(!zone.hasdst)
		return 0;
	if(zone.kind == 1)
		return posix_is_dst(t);
	if(zone.kind == 2)
		return file_is_dst(t);
	return 0;
}

static long
zone_offset(long long t, int *isdst)
{
	int dst = zone_is_dst(t);
	if(isdst)
		*isdst = dst;
	return dst ? zone.dstoff : zone.stdoff;
}

struct tm *
localtime_r(const time_t *tim, struct tm *result)
{
	long long t;
	time_t local;
	int isdst;
	struct tm *ct;

	ensure_zone();
	if(!tim || !result)
		return 0;
	t = (long long)*tim;
	zone_offset(t, &isdst);
	local = (time_t)(t + (isdst ? zone.dstoff : zone.stdoff));
	ct = gmtime_r(&local, result);
	if(!ct)
		return 0;
	result->tm_isdst = isdst;
	return result;
}

struct tm *
localtime(const time_t *tim)
{
	static struct tm xtime;
	return localtime_r(tim, &xtime);
}

static long long
normalize_tm(struct tm *t)
{
	long long year, mon, sec, min, hour, day;
	long long days, secs;

	year = (long long)t->tm_year + 1900;
	mon = t->tm_mon;
	sec = t->tm_sec;
	min = (long long)t->tm_min + floordiv(sec, 60);
	sec = floormod(sec, 60);
	hour = (long long)t->tm_hour + floordiv(min, 60);
	min = floormod(min, 60);
	day = (long long)t->tm_mday + floordiv(hour, 24);
	hour = floormod(hour, 24);
	year += floordiv(mon, 12);
	mon = floormod(mon, 12);
	days = days_from_civil(year, (int)mon + 1, 1) + (day - 1);
	secs = days * 86400 + hour * 3600 + min * 60 + sec;
	return secs;
}

time_t
mktime(struct tm *t)
{
	long long local, utc;
	time_t localt;
	int isdst = 0;
	long long off;
	struct tm norm;

	if(!t)
		return (time_t)-1;
	ensure_zone();
	local = normalize_tm(t);
	if(zone.hasdst){
		if(t->tm_isdst > 0)
			isdst = 1;
		else if(t->tm_isdst == 0)
			isdst = 0;
		else
			isdst = zone_is_dst(local - zone.stdoff);
	}
	off = isdst ? zone.dstoff : zone.stdoff;
	utc = local - off;
	localt = (time_t)local;
	if(gmtime_r(&localt, &norm)){
		*t = norm;
		t->tm_isdst = isdst;
	}
	return (time_t)utc;
}

time_t
timegm(struct tm *t)
{
	long long local;
	time_t localt;
	struct tm norm;

	if(!t)
		return (time_t)-1;
	local = normalize_tm(t);
	localt = (time_t)local;
	if(gmtime_r(&localt, &norm)){
		*t = norm;
		t->tm_isdst = 0;
	}
	return (time_t)local;
}
