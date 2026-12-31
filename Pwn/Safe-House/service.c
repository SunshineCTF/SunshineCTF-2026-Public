#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>

#define BROKER_FD   3
#define LINE_SZ     0x400
#define NOTE_SZ     64
#define MAX_NOTES   8
#define REPORT_SZ   64

#define N_SYSTEM    4
#define N_PUBLIC    16
#define N_SLOTS     (N_SYSTEM + N_PUBLIC)
#define PUBLIC_BASE N_SYSTEM
#define OBJ_BUF     0x400
#define MAX_PAYLOAD 0x1000

#define OP_PING  0x01
#define OP_STORE 0x02
#define OP_LOAD  0x03
#define OP_INFO  0x04

#define ST_OK   0x00
#define ST_ERR  0x01
#define ST_DENY 0x02

#define VERSION_STR "SafeHouse v1.0"

enum { KIND_EMPTY = 0, KIND_MEMO = 1, KIND_SECRET = 2 };

struct obj
{
    int kind;
    int fd;
    uint32_t len;
    char buf[OBJ_BUF];
};

static char notes[MAX_NOTES][NOTE_SZ];

static struct obj slots[N_SLOTS];
static struct obj *public_slots = &slots[PUBLIC_BASE];
static int next_public = 0;

static uint32_t session_key;

static void out(const char *s)
{
    write(1, s, strlen(s));
}

static ssize_t rdline(char *b, size_t m)
{
    size_t p = 0;
    while (p < m - 1)
    {
        ssize_t r = read(0, b + p, 1);
        if (r <= 0)
            return -1;
        if (b[p] == '\n')
        {
            b[p] = 0;
            return p;
        }
        p++;
    }
    b[p] = 0;
    return p;
}

static int read_exact(int fd, void *d, size_t n)
{
    size_t o = 0;
    while (o < n)
    {
        ssize_t r = read(fd, (char *)d + o, n - o);
        if (r <= 0)
            return -1;
        o += r;
    }
    return 0;
}

static int write_all(int fd, const void *s, size_t n)
{
    size_t o = 0;
    while (o < n)
    {
        ssize_t w = write(fd, (const char *)s + o, n - o);
        if (w <= 0)
            return -1;
        o += w;
    }
    return 0;
}

__attribute__((noinline)) static void xor_buf(void *d, size_t n, uint32_t key)
{
    uint8_t *p = d;
    uint8_t k[4] = { key >> 24, key >> 16, key >> 8, key };
    for (size_t i = 0; i < n; i++)
        p[i] ^= k[i % 4];
}

__attribute__((noinline)) static int recv_msg(uint8_t *op, uint8_t *pl, uint16_t *len)
{
    uint8_t h[4];
    if (read_exact(BROKER_FD, h, 4))
        return -1;
    xor_buf(h, 4, session_key);
    *op = h[0];
    *len = ((uint16_t)h[1] << 8) | h[2];
    if (*len > MAX_PAYLOAD)
        return -1;
    if (*len)
    {
        if (read_exact(BROKER_FD, pl, *len))
            return -1;
        xor_buf(pl, *len, session_key);
    }
    return 0;
}

__attribute__((noinline)) static void send_msg(uint8_t st, const void *pl, uint16_t len)
{
    uint8_t h[4] = {st, (uint8_t)(len >> 8), (uint8_t)(len & 0xff), 0};
    xor_buf(h, 4, session_key);
    write_all(BROKER_FD, h, 4);
    if (len && pl)
    {
        uint8_t tmp[OBJ_BUF];
        uint16_t n = len > sizeof(tmp) ? sizeof(tmp) : len;
        memcpy(tmp, pl, n);
        xor_buf(tmp, n, session_key);
        write_all(BROKER_FD, tmp, n);
    }
}

static void h_store(uint8_t *pl, uint16_t len)
{
    if (next_public >= N_PUBLIC)
    {
        send_msg(ST_ERR, "full", 4);
        return;
    }
    struct obj *o = &public_slots[next_public];
    uint32_t n = len > OBJ_BUF ? OBJ_BUF : len;
    o->kind = KIND_MEMO;
    o->len = n;
    memcpy(o->buf, pl, n);
    int32_t handle = next_public++;
    send_msg(ST_OK, &handle, 4);
}

static void h_load(uint8_t *pl, uint16_t len)
{
    if (len < 4)
    {
        send_msg(ST_ERR, "short", 5);
        return;
    }

    int32_t handle;
    memcpy(&handle, pl, 4);

    if (handle >= N_PUBLIC)
    {
        send_msg(ST_DENY, "range", 5);
        return;
    }

    struct obj *o = &public_slots[handle];

    if (o->kind == KIND_MEMO)
        send_msg(ST_OK, o->buf, (uint16_t)o->len);
    else if (o->kind == KIND_SECRET)
    {
        char tmp[OBJ_BUF];
        ssize_t n = pread(o->fd, tmp, sizeof(tmp), 0);
        send_msg(ST_OK, tmp, n > 0 ? (uint16_t)n : 0);
    }
    else
        send_msg(ST_ERR, "empty", 5);
}

static void h_info(void)
{
    char b[64];
    int n = snprintf(b, sizeof(b), "vault: %d system, %d/%d public",
                     N_SYSTEM, next_public, N_PUBLIC);
    send_msg(ST_OK, b, (uint16_t)n);
}

static void init_vault(void)
{
    int fd = open("flag.txt", O_RDONLY);
    slots[0].kind = KIND_SECRET;
    slots[0].fd = fd;

    for (int i = 1; i < N_SYSTEM; i++)
    {
        slots[i].kind = KIND_SECRET;
        slots[i].fd = open("/dev/null", O_RDONLY);
    }
}

static void broker_main(void)
{
    signal(SIGPIPE, SIG_IGN);
    init_vault();

    uint8_t op, pl[MAX_PAYLOAD];
    uint16_t len;
    for (;;)
    {
        if (recv_msg(&op, pl, &len))
            break;
        switch (op)
        {
            case OP_PING:
                send_msg(ST_OK, "OK", 2);
                break;
            case OP_STORE:
                h_store(pl, len);
                break;
            case OP_LOAD:
                h_load(pl, len);
                break;
            case OP_INFO:
                h_info();
                break;
            default:
                send_msg(ST_ERR, "op", 2);
                break;
        }
    }
    _exit(0);
}

#define ALLOW(nr) BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, (nr), 0, 1), BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW)

static void lockdown(void)
{
    struct sock_filter f[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_X86_64, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS),
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr)),
        ALLOW(__NR_read),
        ALLOW(__NR_write),
        ALLOW(__NR_close),
        ALLOW(__NR_mmap),
        ALLOW(__NR_mprotect),
        ALLOW(__NR_brk),
        ALLOW(__NR_rt_sigreturn),
        ALLOW(__NR_exit_group),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS),
    };
    struct sock_fprog p = {.len = sizeof(f) / sizeof(f[0]), .filter = f};
    prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    if (syscall(__NR_seccomp, SECCOMP_SET_MODE_FILTER, 0, &p) < 0)
        prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &p);
}

static void c_note(const char *a)
{
    if (!a)
    {
        out("ERR usage: NOTE <idx> <text>\n");
        return;
    }
    char *e;
    long i = strtol(a, &e, 10);
    if (i < 0 || i >= MAX_NOTES)
    {
        out("ERR bad idx\n");
        return;
    }
    while (*e == ' ')
        e++;
    strncpy(notes[i], e, NOTE_SZ - 1);
    notes[i][NOTE_SZ - 1] = 0;
    out("OK\n");
}

static void __attribute__((noinline)) c_relay(const char *a)
{
    char req[8];
    char resp[0x100];

    if (!a)
    {
        out("ERR usage: RELAY <op> [data]\n");
        return;
    }

    long op = strtol(a, NULL, 10);
    if (op < 1 || op > 4)
    {
        out("ERR bad op\n");
        return;
    }

    uint8_t hdr[4] = { (uint8_t)op, 0, 0, 0 };
    xor_buf(hdr, 4, session_key);
    write(BROKER_FD, hdr, 4);

    ssize_t n = read(BROKER_FD, resp, sizeof(resp));
    if (n < 4)
    {
        out("ERR no response\n");
        return;
    }

    xor_buf(resp, n, session_key);
    uint8_t st = resp[0];
    uint16_t rlen = ((uint16_t)resp[1] << 8) | resp[2];

    if (st == ST_OK && rlen > 0 && rlen <= (uint16_t)(n - 4))
        write(1, resp + 4, rlen);

    out("\n");
}

static void __attribute__((noinline)) c_submit(const char *a)
{
    char report[REPORT_SZ];

    if (!a)
    {
        out("ERR usage: SUBMIT <size>\n");
        return;
    }

    long raw = strtol(a, NULL, 10);
    uint8_t sz = (uint8_t)raw;
    if (sz == 0)
    {
        out("ERR bad size\n");
        return;
    }

    out("GO\n");
    ssize_t n = read(0, report, sz);
    if (n <= 0)
        return;
    out("OK\n");
}

int main(void)
{
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0)
        _exit(1);

    session_key = (uint32_t)getpid() * 0x45d9f3b;
    session_key = ((session_key >> 16) ^ session_key) * 0x45d9f3b;
    session_key = (session_key >> 16) ^ session_key;

    pid_t pid = fork();
    if (pid < 0)
        _exit(1);

    if (pid == 0)
    {
        close(sv[0]);
        dup2(sv[1], BROKER_FD);
        if (sv[1] != BROKER_FD)
            close(sv[1]);
        int dn = open("/dev/null", O_RDWR);
        dup2(dn, 0);
        dup2(dn, 1);
        broker_main();
    }

    close(sv[1]);
    dup2(sv[0], BROKER_FD);
    if (sv[0] != BROKER_FD)
        close(sv[0]);

    lockdown();

    char line[LINE_SZ];
    out(VERSION_STR "\nType HELP.\n");
    for (;;)
    {
        out("sh> ");
        if (rdline(line, sizeof(line)) < 0)
            break;
        char *c = line;
        while (*c == ' ')
            c++;
        if (!strncmp(c, "PING", 4))
            out("PONG\n");
        else if (!strncmp(c, "HELP", 4))
            out("cmds: PING HELP NOTE RELAY SUBMIT QUIT\n");
        else if (!strncmp(c, "NOTE", 4))
            c_note(c[4] == ' ' ? c + 5 : NULL);
        else if (!strncmp(c, "RELAY", 5))
            c_relay(c[5] == ' ' ? c + 6 : NULL);
        else if (!strncmp(c, "SUBMIT", 6))
            c_submit(c[6] == ' ' ? c + 7 : NULL);
        else if (!strncmp(c, "QUIT", 4))
        {
            out("bye\n");
            break;
        }
        else
            out("ERR unknown\n");
    }
    return 0;
}
