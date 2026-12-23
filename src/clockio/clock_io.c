// Private adapters for the three exact newlib objects selected by clock.cmake.
// They never receive application format strings. strftime itself still parses
// the user's format and locale. No replacement of any public stdio symbol.
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *dst;
    size_t room;
    size_t count;
} Output;

static void put(Output *out, const char *bytes, size_t n, char pad) {
    size_t take = n < out->room ? n : out->room;
    if (take) {
        if (bytes) memcpy(out->dst, bytes, take);
        else memset(out->dst, pad, take);
        out->dst += take;
        out->room -= take;
    }
    out->count += n;
}

// Fixed decimal patterns, the sign and precision constructed by strftime,
// and two 3-byte, possibly unterminated names supplied by asctime_r.
static int render(char *dst, size_t size, const char *fmt, va_list ap) {
    Output out = {dst, size ? size - 1 : 0, 0};
    while (*fmt) {
        if (*fmt != '%') {
            put(&out, fmt++, 1, 0);
            continue;
        }
        ++fmt;
        int plus = *fmt == '+';
        fmt += plus;
        int zero = *fmt == '0';
        fmt += zero;
        int width = 0, precision = -1;
        if (*fmt >= '1' && *fmt <= '9') width = *fmt++ - '0';
        if (*fmt == '.') {
            ++fmt;
            if (*fmt == '*') {
                precision = va_arg(ap, int);
                ++fmt;
            } else if (*fmt >= '0' && *fmt <= '9') precision = *fmt++ - '0';
            else return -1;
        }
        if (*fmt == 's') {
            const char *s = va_arg(ap, const char *);
            size_t n = 0;
            while ((precision < 0 || n < (size_t)precision) && s[n]) ++n;
            put(&out, s, n, 0);
            ++fmt;
            continue;
        }
        int longs = 0;
        while (*fmt == 'l') { ++longs; ++fmt; }
        uint64_t magnitude;
        char sign = '+';
        if (*fmt == 'd') {
            int64_t value = longs == 2 ? va_arg(ap, long long) :
                            longs ? va_arg(ap, long) : va_arg(ap, int);
            magnitude = (uint64_t)value;
            if (value < 0) { sign = '-'; magnitude = 0 - magnitude; }
        } else if (*fmt == 'u') {
            magnitude = longs ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
        } else return -1;
        ++fmt;
        char digits[20];
        char *end = digits + sizeof digits, *p = end;
        while (magnitude > UINT32_MAX) {
            *--p = '0' + magnitude % 10;
            magnitude /= 10;
        }
        uint32_t v = (uint32_t)magnitude;
        if (v || precision != 0 || p != end) {
            do { *--p = '0' + v % 10; v /= 10; } while (v);
        }
        int count = (int)(end - p);
        int zeros = precision > count ? precision - count : 0;
        int signed_field = plus || sign == '-';
        int fill = width - signed_field - count - zeros;
        if (fill > 0 && zero && precision < 0) { zeros += fill; fill = 0; }
        if (fill > 0) put(&out, NULL, (size_t)fill, ' ');
        if (signed_field) put(&out, &sign, 1, 0);
        if (zeros) put(&out, NULL, (size_t)zeros, '0');
        put(&out, p, (size_t)count, 0);
        if (out.count > INT_MAX) {
            if (size) *out.dst = 0;
            errno = EOVERFLOW;
            return -1;
        }
    }
    if (size) *out.dst = 0;
    return (int)out.count;
}

int jacce_clock_print(char *dst, size_t size, const char *fmt, ...) {
    if (size > INT_MAX) { errno = EOVERFLOW; return -1; }
    va_list ap;
    va_start(ap, fmt);
    int result = render(dst, size, fmt, ap);
    va_end(ap);
    return result;
}

int jacce_clock_asctime(char *dst, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    // The pinned asctime_r uses the original unbounded siprintf ABI.
    int result = render(dst, INT_MAX, fmt, ap);
    va_end(ap);
    return result;
}

// tzset_r uses only two 11-byte scansets, literal separators and %hu%n.
// Match the number of assignments, not the number of %n stores.
int jacce_clock_scan(const char *src, const char *fmt, ...) {
    const char *s = src;
    int count = 0;
    va_list ap;
    va_start(ap, fmt);
    while (*fmt) {
        if (!*s) { if (!count) count = -1; break; }
        if (*fmt != '%') {
            if (*s != *fmt) break;
            ++s;
            ++fmt;
            continue;
        }
        if (!strncmp(fmt, "%11[", 4)) {
            int extended = fmt[4] == '-';
            const char *start = s;
            while (s - start < 11) {
                unsigned char c = (unsigned char)*s;
                if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                      (extended && (c == '-' || c == '+' || (c >= '0' && c <= '9'))))) break;
                ++s;
            }
            if (s == start) break;
            char *name = va_arg(ap, char *);
            memcpy(name, start, (size_t)(s - start));
            name[s - start] = 0;
            fmt = strchr(fmt, ']') + 1;
        } else if (!strncmp(fmt, "%hu", 3)) {
            while (isspace((unsigned char)*s)) ++s;
            if (!*s) { if (!count) count = -1; break; }
            const char *first = s + (*s == '-' || *s == '+');
            if (*first < '0' || *first > '9') break;
            char *end;
            unsigned long number = strtoul(s, &end, 10);
            *va_arg(ap, unsigned short *) = (unsigned short)number;
            s = end;
            fmt += 3;
        } else break;
        ++count;
        if (*fmt == '%' && fmt[1] == 'n') {
            *va_arg(ap, int *) = (int)(s - src);
            fmt += 2;
        }
    }
    va_end(ap);
    return count;
}
