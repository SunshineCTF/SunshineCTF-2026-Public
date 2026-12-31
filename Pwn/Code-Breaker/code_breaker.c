#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

#define MAX_SLOTS  16
#define MAX_DATA   0x400
#define FRAME_MAX  0x1000
#define KEY_LEN    16
#define NONCE_LEN  16

#define OP_HELLO       0x01
#define OP_HELLO_REPLY 0x02
#define OP_AUTH        0x03
#define OP_AUTH_OK     0x04

#define OP_STORE       0x10
#define OP_LOAD        0x11
#define OP_UPDATE      0x12
#define OP_DELETE      0x13
#define OP_COPY        0x14
#define OP_ECHO        0x15
#define OP_STATUS      0x16

#define STATUS_OK      0x00
#define STATUS_ERR     0xFF

static const uint8_t SBOX[256] = {
    0xb7, 0x82, 0xbf, 0xe0, 0x03, 0xb6, 0xe9, 0x93, 0x10, 0x61, 0x25, 0xdc, 0xea, 0xa4, 0x34, 0xd2,
    0x1c, 0x7a, 0xe5, 0x22, 0xcb, 0x68, 0x91, 0xda, 0xee, 0x97, 0xd8, 0x6a, 0xeb, 0x1d, 0x70, 0xf9,
    0x18, 0xaa, 0xf6, 0xb1, 0xb2, 0x71, 0xbb, 0xa6, 0xc8, 0x4b, 0x99, 0x28, 0xd4, 0xf1, 0x42, 0xa9,
    0xb9, 0xe1, 0x05, 0x63, 0x48, 0xa5, 0x72, 0xae, 0xef, 0x8b, 0xaf, 0x04, 0x81, 0x60, 0x12, 0xd7,
    0x6d, 0x07, 0x0a, 0x17, 0x5d, 0xf8, 0x47, 0xb5, 0xe4, 0x3f, 0x86, 0xf3, 0xca, 0x6c, 0x2f, 0x45,
    0xb3, 0x6f, 0x8e, 0x94, 0x9a, 0xb0, 0xec, 0x08, 0xd1, 0xac, 0x66, 0x37, 0xa2, 0x50, 0x38, 0x4c,
    0x6b, 0x74, 0x29, 0x78, 0x5c, 0x4d, 0xbc, 0xa3, 0xff, 0x77, 0xe7, 0x39, 0x85, 0x67, 0xf2, 0x89,
    0x1f, 0x96, 0xab, 0xa1, 0x26, 0x3b, 0x46, 0xe8, 0x0f, 0xd6, 0x15, 0x23, 0x9d, 0x3d, 0xe6, 0x21,
    0x06, 0x1a, 0xcd, 0x7d, 0xc1, 0x98, 0x7b, 0x1b, 0xc0, 0xa8, 0x59, 0x2e, 0xa7, 0x54, 0x7e, 0x2a,
    0xdf, 0xc4, 0x19, 0x30, 0x69, 0x87, 0x2b, 0xed, 0xf4, 0xf0, 0x24, 0xfb, 0x4e, 0xd5, 0x0b, 0x55,
    0xe3, 0x27, 0x11, 0xbd, 0x0d, 0x4f, 0x56, 0xba, 0x62, 0x01, 0xfc, 0x64, 0x9e, 0x31, 0x33, 0xad,
    0x20, 0x7f, 0xcf, 0x9f, 0x02, 0x41, 0x9b, 0x36, 0xbe, 0x8c, 0x80, 0x35, 0xd0, 0x13, 0xfa, 0x09,
    0x7c, 0x52, 0xd3, 0x5a, 0x92, 0x00, 0x75, 0xc9, 0x58, 0x40, 0xf7, 0x44, 0x8f, 0xe2, 0x3e, 0xfd,
    0xa0, 0xc5, 0x57, 0x95, 0x14, 0x8d, 0x65, 0x73, 0x79, 0x9c, 0xdb, 0xd9, 0xce, 0x5e, 0x51, 0xb4,
    0xcc, 0xde, 0x8a, 0xf5, 0x32, 0x3a, 0x1e, 0x0c, 0x5f, 0xfe, 0xc7, 0x4a, 0xdd, 0x2c, 0x0e, 0x2d,
    0x83, 0x49, 0x53, 0xc6, 0x84, 0x6e, 0x88, 0x3c, 0x5b, 0x16, 0xb8, 0x76, 0xc3, 0x43, 0x90, 0xc2
};

static uint8_t  session_key[KEY_LEN];
static uint32_t tx_ctr;
static uint32_t rx_ctr;

struct slot
{
    char    *data;
    uint16_t size;
    uint16_t refcnt;
};

static struct slot slots[MAX_SLOTS];

static void default_hook(const char *msg)
{
    (void)msg;
}

static struct
{
    void (*fn)(const char *);
    char  server_name[64];
    char  version[32];
    uint32_t max_conn;
    uint32_t flags;
    char  reserved[128];
} vault_cfg __attribute__((aligned(16)));

static void vault_init(void)
{
    system("true");

    vault_cfg.fn = default_hook;
    strncpy(vault_cfg.server_name, "CodeBreaker", sizeof(vault_cfg.server_name) - 1);
    strncpy(vault_cfg.version, "2.1.4", sizeof(vault_cfg.version) - 1);
    vault_cfg.max_conn = 48;
}

static int readn(int fd, void *buf, size_t n)
{
    size_t off = 0;

    while (off < n)
    {
        ssize_t r = read(fd, (char *)buf + off, n - off);

        if (r <= 0)
            return -1;

        off += r;
    }

    return 0;
}

static int writen(int fd, const void *buf, size_t n)
{
    size_t off = 0;

    while (off < n)
    {
        ssize_t w = write(fd, (const char *)buf + off, n - off);

        if (w <= 0)
            return -1;

        off += w;
    }

    return 0;
}

static int recv_frame(uint8_t *buf, uint16_t *out_len)
{
    uint8_t hdr[2];

    if (readn(STDIN_FILENO, hdr, 2) < 0)
        return -1;

    *out_len = ((uint16_t)hdr[0] << 8) | hdr[1];

    if (*out_len > FRAME_MAX)
        return -1;

    if (*out_len == 0)
        return 0;

    return readn(STDIN_FILENO, buf, *out_len);
}

static int send_frame(const uint8_t *buf, uint16_t len)
{
    uint8_t hdr[2] = { (uint8_t)(len >> 8), (uint8_t)(len & 0xFF) };

    if (writen(STDOUT_FILENO, hdr, 2) < 0)
        return -1;

    if (len > 0)
        return writen(STDOUT_FILENO, buf, len);

    return 0;
}

static void stream_crypt(uint8_t *data, uint16_t len, uint32_t *ctr)
{
    for (uint16_t i = 0; i < len; i++)
    {
        uint8_t ks = SBOX[(session_key[i % KEY_LEN] + *ctr) & 0xFF];
        data[i] ^= ks;
        (*ctr)++;
    }
}

static int recv_encrypted(uint8_t *buf, uint16_t *out_len)
{
    if (recv_frame(buf, out_len) < 0)
        return -1;

    stream_crypt(buf, *out_len, &rx_ctr);

    return 0;
}

static int send_encrypted(const uint8_t *data, uint16_t len)
{
    uint8_t tmp[FRAME_MAX];

    if (len > FRAME_MAX)
        return -1;

    memcpy(tmp, data, len);
    stream_crypt(tmp, len, &tx_ctr);

    return send_frame(tmp, len);
}

static void derive_key(const uint8_t *s_nonce, const uint8_t *c_nonce)
{
    uint8_t combined[32];

    memcpy(combined, s_nonce, NONCE_LEN);
    memcpy(combined + NONCE_LEN, c_nonce, NONCE_LEN);

    memset(session_key, 0, KEY_LEN);

    for (int round = 0; round < 4; round++)
    {
        for (int i = 0; i < KEY_LEN; i++)
        {
            uint8_t idx = combined[(round * 8 + i) % 32] ^ session_key[i];
            session_key[i] = SBOX[idx] ^ combined[(i + round * 3) % 32];
            session_key[i] = (session_key[i] << 3) | (session_key[i] >> 5);
        }
    }
}

static int check_auth(const uint8_t *token)
{
    uint8_t expected[KEY_LEN];

    for (int i = 0; i < KEY_LEN; i++)
        expected[i] = SBOX[session_key[i]] ^ session_key[(i + 5) % KEY_LEN];

    return memcmp(token, expected, KEY_LEN) == 0;
}

static int negotiate_session(void)
{
    uint8_t buf[FRAME_MAX];
    uint16_t len;
    uint8_t s_nonce[NONCE_LEN], c_nonce[NONCE_LEN];

    FILE *f = fopen("/dev/urandom", "r");

    if (!f)
        return -1;

    if (fread(s_nonce, 1, NONCE_LEN, f) != NONCE_LEN)
    {
        fclose(f);
        return -1;
    }

    fclose(f);

    buf[0] = OP_HELLO;
    memcpy(buf + 1, s_nonce, NONCE_LEN);

    if (send_frame(buf, 1 + NONCE_LEN) < 0)
        return -1;

    if (recv_frame(buf, &len) < 0)
        return -1;

    if (len < 1 + NONCE_LEN || buf[0] != OP_HELLO_REPLY)
        return -1;

    memcpy(c_nonce, buf + 1, NONCE_LEN);

    derive_key(s_nonce, c_nonce);
    tx_ctr = 0;
    rx_ctr = 0;

    if (recv_encrypted(buf, &len) < 0)
        return -1;

    if (len < 1 + KEY_LEN || buf[0] != OP_AUTH)
        return -1;

    uint8_t reply[2];
    reply[0] = OP_AUTH_OK;

    if (!check_auth(buf + 1))
    {
        reply[1] = STATUS_ERR;
        send_encrypted(reply, 2);
        return -1;
    }

    reply[1] = STATUS_OK;
    return send_encrypted(reply, 2);
}

static void handle_store(uint8_t *payload, uint16_t plen)
{
    uint8_t reply[2] = { OP_STORE, STATUS_ERR };

    if (plen < 4)
        goto out;

    uint8_t idx = payload[0];
    uint16_t size = ((uint16_t)payload[1] << 8) | payload[2];

    if (idx >= MAX_SLOTS || slots[idx].data)
        goto out;

    if (size == 0 || size > MAX_DATA)
        goto out;

    if (plen < 3 + size)
        goto out;

    char *p = malloc(size);

    if (!p)
        goto out;

    memcpy(p, payload + 3, size);

    slots[idx].data = p;
    slots[idx].size = size;
    slots[idx].refcnt = 1;
    reply[1] = STATUS_OK;

out:
    send_encrypted(reply, 2);
}

static void handle_load(uint8_t *payload, uint16_t plen)
{
    uint8_t err[2] = { OP_LOAD, STATUS_ERR };

    if (plen < 1)
    {
        send_encrypted(err, 2);
        return;
    }

    uint8_t idx = payload[0];

    if (idx >= MAX_SLOTS || !slots[idx].data)
    {
        send_encrypted(err, 2);
        return;
    }

    uint16_t sz = slots[idx].size;
    uint8_t reply[4 + MAX_DATA];

    reply[0] = OP_LOAD;
    reply[1] = STATUS_OK;
    reply[2] = (uint8_t)(sz >> 8);
    reply[3] = (uint8_t)(sz & 0xFF);
    memcpy(reply + 4, slots[idx].data, sz);

    send_encrypted(reply, 4 + sz);
}

static void handle_update(uint8_t *payload, uint16_t plen)
{
    uint8_t reply[2] = { OP_UPDATE, STATUS_ERR };

    if (plen < 4)
        goto out;

    uint8_t idx = payload[0];
    uint16_t size = ((uint16_t)payload[1] << 8) | payload[2];

    if (idx >= MAX_SLOTS || !slots[idx].data)
        goto out;

    if (size > slots[idx].size)
        goto out;

    if (plen < 3 + size)
        goto out;

    memcpy(slots[idx].data, payload + 3, size);
    reply[1] = STATUS_OK;

out:
    send_encrypted(reply, 2);
}

static void handle_delete(uint8_t *payload, uint16_t plen)
{
    uint8_t reply[2] = { OP_DELETE, STATUS_ERR };

    if (plen < 1)
        goto out;

    uint8_t idx = payload[0];

    if (idx >= MAX_SLOTS || !slots[idx].data)
        goto out;

    free(slots[idx].data);
    slots[idx].refcnt--;

    if (slots[idx].refcnt == 0)
    {
        slots[idx].data = NULL;
        slots[idx].size = 0;
    }

    reply[1] = STATUS_OK;

out:
    send_encrypted(reply, 2);
}

static void handle_copy(uint8_t *payload, uint16_t plen)
{
    uint8_t reply[2] = { OP_COPY, STATUS_ERR };

    if (plen < 2)
        goto out;

    uint8_t dst = payload[0];
    uint8_t src = payload[1];

    if (dst >= MAX_SLOTS || src >= MAX_SLOTS)
        goto out;

    if (!slots[src].data || slots[dst].data)
        goto out;

    slots[dst].data   = slots[src].data;
    slots[dst].size   = slots[src].size;
    slots[dst].refcnt = 1;
    slots[src].refcnt++;

    reply[1] = STATUS_OK;

out:
    send_encrypted(reply, 2);
}

static void handle_echo(uint8_t *payload, uint16_t plen)
{
    char msg[FRAME_MAX];

    memcpy(msg, payload, plen);
    msg[plen] = '\0';
    vault_cfg.fn(msg);

    uint8_t reply[2 + FRAME_MAX];

    reply[0] = OP_ECHO;
    reply[1] = STATUS_OK;
    memcpy(reply + 2, payload, plen);

    send_encrypted(reply, 2 + plen);
}

static void handle_status(uint8_t *payload, uint16_t plen)
{
    (void)payload;
    (void)plen;

    uint8_t reply[2 + sizeof(vault_cfg)];

    reply[0] = OP_STATUS;
    reply[1] = STATUS_OK;
    memcpy(reply + 2, &vault_cfg, sizeof(vault_cfg));

    send_encrypted(reply, 2 + sizeof(vault_cfg));
}

static void dispatch_loop(void)
{
    uint8_t buf[FRAME_MAX];
    uint16_t len;

    for (;;)
    {
        if (recv_encrypted(buf, &len) < 0)
            break;

        if (len < 1)
            continue;

        switch (buf[0])
        {
        case OP_STORE:
            handle_store(buf + 1, len - 1);
            break;

        case OP_LOAD:
            handle_load(buf + 1, len - 1);
            break;

        case OP_UPDATE:
            handle_update(buf + 1, len - 1);
            break;

        case OP_DELETE:
            handle_delete(buf + 1, len - 1);
            break;

        case OP_COPY:
            handle_copy(buf + 1, len - 1);
            break;

        case OP_ECHO:
            handle_echo(buf + 1, len - 1);
            break;

        case OP_STATUS:
            handle_status(buf + 1, len - 1);
            break;

        default:
        {
            uint8_t reply[2] = { buf[0], STATUS_ERR };
            send_encrypted(reply, 2);
        }
        }
    }
}

int main(void)
{
    vault_init();

    if (negotiate_session() < 0)
        return 1;

    dispatch_loop();

    return 0;
}
