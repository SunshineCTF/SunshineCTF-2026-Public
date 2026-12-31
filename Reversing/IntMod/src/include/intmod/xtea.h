#ifndef INTMOD_XTEA_H
#define INTMOD_XTEA_H

#include "intmod/common.h"

#define INTMOD_XTEA_KEY_WORD_COUNT ((size_t)4)
#define INTMOD_XTEA_BLOCK_WORD_COUNT ((size_t)2)
#define INTMOD_XTEA_BLOCK_SIZE ((size_t)8)
#define INTMOD_XTEA_ROUND_COUNT ((size_t)32)

typedef struct {
    uint32_t words[INTMOD_XTEA_KEY_WORD_COUNT];
} intmod_xtea_key_t;

void intmod_xtea_encrypt_block(
    uint32_t block[INTMOD_XTEA_BLOCK_WORD_COUNT],
    const intmod_xtea_key_t *key
);

void intmod_xtea_decrypt_block(
    uint32_t block[INTMOD_XTEA_BLOCK_WORD_COUNT],
    const intmod_xtea_key_t *key
);

intmod_status_t intmod_xtea_cbc_encrypt(
    uint8_t *bytes,
    size_t length,
    const intmod_xtea_key_t *key,
    const uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT]
);

intmod_status_t intmod_xtea_cbc_decrypt(
    uint8_t *bytes,
    size_t length,
    const intmod_xtea_key_t *key,
    const uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT]
);

#endif
