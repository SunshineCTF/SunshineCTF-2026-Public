#include "intmod/xtea.h"
#include "test_cases.h"
#include "test_support.h"

#include <string.h>

static void test_xtea_known_answer(void)
{
    const intmod_xtea_key_t zero_key = {{
        UINT32_C(0), UINT32_C(0), UINT32_C(0), UINT32_C(0)
    }};
    uint32_t block[INTMOD_XTEA_BLOCK_WORD_COUNT] = {
        UINT32_C(0), UINT32_C(0)
    };

    intmod_xtea_encrypt_block(block, &zero_key);
    INTMOD_TEST_CHECK(block[0] == UINT32_C(0xdee9d4d8));
    INTMOD_TEST_CHECK(block[1] == UINT32_C(0xf7131ed9));
    intmod_xtea_decrypt_block(block, &zero_key);
    INTMOD_TEST_CHECK(block[0] == UINT32_C(0));
    INTMOD_TEST_CHECK(block[1] == UINT32_C(0));
}

static void test_xtea_cbc_round_trip(void)
{
    const intmod_xtea_key_t key = {{
        UINT32_C(0x00112233),
        UINT32_C(0x44556677),
        UINT32_C(0x8899aabb),
        UINT32_C(0xccddeeff)
    }};
    const uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT] = {
        UINT32_C(0x10213243), UINT32_C(0x54657687)
    };
    uint8_t bytes[INTMOD_XTEA_BLOCK_SIZE * (size_t)3] = {
        0x00U, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U,
        0x88U, 0x99U, 0xaaU, 0xbbU, 0xccU, 0xddU, 0xeeU, 0xffU,
        0x13U, 0x37U, 0xc0U, 0xdeU, 0x42U, 0x69U, 0x5aU, 0xa5U
    };
    uint8_t original[sizeof(bytes)];

    (void)memcpy(original, bytes, sizeof(original));
    INTMOD_TEST_CHECK(
        intmod_xtea_cbc_encrypt(bytes, sizeof(bytes), &key, iv) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(memcmp(bytes, original, sizeof(bytes)) != 0);
    INTMOD_TEST_CHECK(
        intmod_xtea_cbc_decrypt(bytes, sizeof(bytes), &key, iv) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(memcmp(bytes, original, sizeof(bytes)) == 0);

    INTMOD_TEST_CHECK(
        intmod_xtea_cbc_encrypt(NULL, sizeof(bytes), &key, iv) ==
        INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(
        intmod_xtea_cbc_encrypt(bytes, (size_t)7, &key, iv) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
    INTMOD_TEST_CHECK(
        intmod_xtea_cbc_decrypt(bytes, (size_t)0, &key, iv) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
}

void intmod_test_xtea(void)
{
    test_xtea_known_answer();
    test_xtea_cbc_round_trip();
}
