#include "dnsrelay.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static DebugLevel g_debug_level = DEBUG_NONE;

void set_debug_level(DebugLevel level)
{
    g_debug_level = level;
}

void debug_log(DebugLevel level, const char *fmt, ...)
{
    va_list args;

    if (g_debug_level < level) {
        return;
    }

    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

u16 read_u16(const u8 *p)
{
    return (u16)((p[0] << 8) | p[1]);
}

void write_u16(u8 *p, u16 v)
{
    p[0] = (u8)(v >> 8);
    p[1] = (u8)(v & 0xff);
}

void write_u32(u8 *p, u32 v)
{
    p[0] = (u8)(v >> 24);
    p[1] = (u8)((v >> 16) & 0xff);
    p[2] = (u8)((v >> 8) & 0xff);
    p[3] = (u8)(v & 0xff);
}

void lower_string(char *s)
{
    while (*s) {
        *s = (char)tolower((unsigned char)*s);
        ++s;
    }
}

void trim_line(char *s)
{
    char *start = s;
    char *end;

    while (*start && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }

    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        *--end = '\0';
    }
}
