#include "intmod/xtea.h"

#define INTMOD_XTEA_DELTA UINT32_C(0x9e3779b9)
#define INTMOD_XTEA_DECRYPT_SUM UINT32_C(0xc6ef3720)

static uint32_t load_u32_le(const uint8_t bytes[static sizeof(uint32_t)])
{
    return (uint32_t)bytes[0] |
        ((uint32_t)bytes[1] << 8U) |
        ((uint32_t)bytes[2] << 16U) |
        ((uint32_t)bytes[3] << 24U);
}

static void store_u32_le(
    uint8_t bytes[static sizeof(uint32_t)],
    const uint32_t value
)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

void intmod_xtea_encrypt_block(
    uint32_t block[INTMOD_XTEA_BLOCK_WORD_COUNT],
    const intmod_xtea_key_t *const key
)
{
    uint32_t left;
    uint32_t right;
    uint32_t sum = UINT32_C(0);
    size_t round;

    if ((block == NULL) || (key == NULL)) {
        return;
    }
    left = block[0];
    right = block[1];
    for (round = (size_t)0; round < INTMOD_XTEA_ROUND_COUNT; ++round) {
        left += ((((right << 4U) ^ (right >> 5U)) + right) ^
            (sum + key->words[sum & UINT32_C(3)]));
        sum += INTMOD_XTEA_DELTA;
        right += ((((left << 4U) ^ (left >> 5U)) + left) ^
            (sum + key->words[(sum >> 11U) & UINT32_C(3)]));
    }
    block[0] = left;
    block[1] = right;
}

void intmod_xtea_decrypt_block(
    uint32_t block[INTMOD_XTEA_BLOCK_WORD_COUNT],
    const intmod_xtea_key_t *const key
)
{
    uint32_t left;
    uint32_t right;
    uint32_t sum = INTMOD_XTEA_DECRYPT_SUM;
    size_t round;

    if ((block == NULL) || (key == NULL)) {
        return;
    }
    left = block[0];
    right = block[1];
    for (round = (size_t)0; round < INTMOD_XTEA_ROUND_COUNT; ++round) {
        right -= ((((left << 4U) ^ (left >> 5U)) + left) ^
            (sum + key->words[(sum >> 11U) & UINT32_C(3)]));
        sum -= INTMOD_XTEA_DELTA;
        left -= ((((right << 4U) ^ (right >> 5U)) + right) ^
            (sum + key->words[sum & UINT32_C(3)]));
    }
    block[0] = left;
    block[1] = right;
}

intmod_status_t intmod_xtea_cbc_encrypt(
    uint8_t *const bytes,
    const size_t length,
    const intmod_xtea_key_t *const key,
    const uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT]
)
{
    uint32_t chain[INTMOD_XTEA_BLOCK_WORD_COUNT];
    size_t offset;

    if ((bytes == NULL) || (key == NULL) || (iv == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((length == (size_t)0) ||
        ((length % INTMOD_XTEA_BLOCK_SIZE) != (size_t)0)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    chain[0] = iv[0];
    chain[1] = iv[1];
    for (offset = (size_t)0; offset < length; offset += INTMOD_XTEA_BLOCK_SIZE) {
        uint32_t block[INTMOD_XTEA_BLOCK_WORD_COUNT];

        block[0] = load_u32_le(&bytes[offset]) ^ chain[0];
        block[1] = load_u32_le(&bytes[offset + sizeof(uint32_t)]) ^ chain[1];
        intmod_xtea_encrypt_block(block, key);
        store_u32_le(&bytes[offset], block[0]);
        store_u32_le(&bytes[offset + sizeof(uint32_t)], block[1]);
        chain[0] = block[0];
        chain[1] = block[1];
    }
    return INTMOD_OK;
}

intmod_status_t intmod_xtea_cbc_decrypt(
    uint8_t *const bytes,
    const size_t length,
    const intmod_xtea_key_t *const key,
    const uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT]
)
{
    uint32_t chain[INTMOD_XTEA_BLOCK_WORD_COUNT];
    size_t offset;

    if ((bytes == NULL) || (key == NULL) || (iv == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((length == (size_t)0) ||
        ((length % INTMOD_XTEA_BLOCK_SIZE) != (size_t)0)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    chain[0] = iv[0];
    chain[1] = iv[1];
    for (offset = (size_t)0; offset < length; offset += INTMOD_XTEA_BLOCK_SIZE) {
        uint32_t block[INTMOD_XTEA_BLOCK_WORD_COUNT];
        uint32_t ciphertext[INTMOD_XTEA_BLOCK_WORD_COUNT];

        ciphertext[0] = load_u32_le(&bytes[offset]);
        ciphertext[1] = load_u32_le(&bytes[offset + sizeof(uint32_t)]);
        block[0] = ciphertext[0];
        block[1] = ciphertext[1];
        intmod_xtea_decrypt_block(block, key);
        store_u32_le(&bytes[offset], block[0] ^ chain[0]);
        store_u32_le(
            &bytes[offset + sizeof(uint32_t)],
            block[1] ^ chain[1]
        );
        chain[0] = ciphertext[0];
        chain[1] = ciphertext[1];
    }
    return INTMOD_OK;
}
