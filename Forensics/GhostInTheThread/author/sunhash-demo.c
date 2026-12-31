/*
 * Harmless, freestanding x86-64 CTF artifact.
 *
 * It performs no mining, networking, persistence, process hiding, or
 * meaningful CPU work. The flag is XOR-encoded and bound to the originating
 * document ID so a plaintext filesystem search cannot recover it.
 */

typedef unsigned long usize;
typedef unsigned int u32;

static const char description[] =
    "SunHash proof-of-work benchmark simulator (offline)\n";
static const char prompt[] = "Document-ID: ";
static const char rejected[] = "source binding rejected\n";
static const char newline[] = "\n";

static const unsigned char encoded_flag[] = {
    0x59, 0x40, 0x19, 0x10, 0x16, 0x08, 0x1a, 0x37, 0x04, 0x4b,
    0x56, 0x1c, 0x0e, 0x06, 0x31, 0x0f, 0x11, 0x33, 0x45, 0x53,
    0x11, 0x09, 0x0d, 0x0f, 0x1f, 0x0c, 0x09, 0x58, 0x46, 0x0a
};

static long write_fd(long fd, const void *buffer, usize length) {
    long result;
    __asm__ volatile (
        "syscall"
        : "=a"(result)
        : "a"(1L), "D"(fd), "S"(buffer), "d"(length)
        : "rcx", "r11", "memory"
    );
    return result;
}

static long read_fd(long fd, void *buffer, usize length) {
    long result;
    __asm__ volatile (
        "syscall"
        : "=a"(result)
        : "a"(0L), "D"(fd), "S"(buffer), "d"(length)
        : "rcx", "r11", "memory"
    );
    return result;
}

static u32 fnv1a(const char *text, usize length) {
    u32 hash = 2166136261u;
    for (usize i = 0; i < length; i++) {
        hash ^= (unsigned char)text[i];
        hash *= 16777619u;
    }
    return hash;
}

int artifact_main(void) {
    char document_id[32];
    write_fd(1, description, sizeof(description) - 1);
    write_fd(1, prompt, sizeof(prompt) - 1);

    long received = read_fd(0, document_id, sizeof(document_id));
    if (received <= 0) return 1;

    usize key_length = (usize)received;
    while (key_length > 0 &&
           (document_id[key_length - 1] == '\n' ||
            document_id[key_length - 1] == '\r')) {
        key_length--;
    }

    if (key_length != 9 || fnv1a(document_id, key_length) != 0xef492cf7u) {
        write_fd(1, rejected, sizeof(rejected) - 1);
        return 2;
    }

    char decoded[sizeof(encoded_flag)];
    for (usize i = 0; i < sizeof(encoded_flag); i++) {
        decoded[i] = encoded_flag[i] ^ document_id[i % key_length] ^ 0x5a;
    }

    write_fd(1, decoded, sizeof(decoded));
    write_fd(1, newline, sizeof(newline) - 1);
    return 0;
}

__asm__(
    ".global _start\n"
    "_start:\n"
    "call artifact_main\n"
    "mov %eax, %edi\n"
    "mov $60, %eax\n"
    "syscall\n"
);
