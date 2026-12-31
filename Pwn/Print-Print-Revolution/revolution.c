/*
 * Print Print Revolution -- the dance-pad scoreboard.
 *
 * Renders score cards through a small custom templating engine with its own
 * directive set:
 *   %p          next stack word as hex   (sequential)
 *   %N$p        stack word N as hex       (positional, 1-based)
 *   %s / %N$s   C string at that word
 *   %N$w        write: *(word N) = (word N+1)
 *   %%          literal '%'
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void outs(const char *s, size_t n)
{
    (void)write(1, s, n);
}
static void outz(const char *s)
{
    outs(s, strlen(s));
}

static void out_hex(unsigned long v)
{
    char b[19];
    b[0] = '0';
    b[1] = 'x';
    int i;
    for (i = 0; i < 16; i++)
        b[2 + i] = "0123456789abcdef"[(v >> ((15 - i) * 4)) & 0xf];
    outs(b, 18);
}

/* fetch the idx-th vararg (1-based) without disturbing the main walk */
static unsigned long arg_at(va_list base, int idx)
{
    va_list cp;
    va_copy(cp, base);
    unsigned long v = 0;
    for (int i = 0; i < idx; i++)
        v = va_arg(cp, unsigned long);
    va_end(cp);
    return v;
}

static void render(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int seq = 0;

    for (const char *p = fmt; *p; p++)
    {
        if (*p != '%')
        {
            outs(p, 1);
            continue;
        }
        p++;
        if (*p == '%')
        {
            outs("%", 1);
            continue;
        }
        if (*p == 0)
            break;

        int pos = 0, have_pos = 0;
        while (*p >= '0' && *p <= '9')
        {
            pos = pos * 10 + (*p - '0');
            have_pos = 1;
            p++;
        }
        if (have_pos)
        {
            if (*p == '$')
                p++;
            else
                continue;
        }

        int idx = have_pos ? pos : ++seq;

        switch (*p)
        {
            case 'p':
            case 'x':
                out_hex(arg_at(ap, idx));
                break;
            case 's':
            {
                char *s = (char *)arg_at(ap, idx);
                if (s)
                    outz(s);
                break;
            }
            case 'w':
            {
                unsigned long *dst = (unsigned long *)arg_at(ap, idx);
                unsigned long val = arg_at(ap, idx + 1);
                *dst = val;
                outz("ok");
                break;
            }
            default:
                outs(p, 1);
        }
    }
    va_end(ap);
}

int main(void)
{
    char line[0x200];

    outz("=== PRINT PRINT REVOLUTION ===\n");
    outz("Enter your score card template:\n");

    for (;;)
    {
        outz("score> ");
        ssize_t n = read(0, line, sizeof(line) - 1);
        if (n <= 0)
            break;
        line[n] = 0;
        line[strcspn(line, "\n")] = 0;
        render(line);
        outz("\n");
    }
    return 0;
}
