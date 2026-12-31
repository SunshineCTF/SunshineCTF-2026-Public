#include "intmod/control_chain.h"
#include "test_cases.h"
#include "test_support.h"

#include <string.h>

static void test_successor_round_trip(void)
{
    static const uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT] = {
        UINT32_C(0x01234567),
        UINT32_C(0x89abcdef),
        UINT32_C(0xfedcba98),
        UINT32_C(0x76543210)
    };
    intmod_control_state_t initial;
    intmod_control_state_t advanced;
    uint32_t encoded = UINT32_C(0);

    intmod_control_chain_initialize(
        &initial,
        UINT32_C(3),
        initial_key,
        UINT64_C(0x1122334455667788),
        INTMOD_TRAP_ILLEGAL_INSTRUCTION
    );
    INTMOD_TEST_CHECK(
        intmod_control_chain_encode_successor(
            &initial,
            INTMOD_TRAP_ILLEGAL_INSTRUCTION,
            UINT32_C(7),
            INTMOD_TRAP_DIVIDE_ERROR,
            false,
            UINT64_C(0xa5c3f19d2468ace0),
            (size_t)12,
            &encoded
        ) == INTMOD_OK
    );
    advanced = initial;
    INTMOD_TEST_CHECK(
        intmod_control_chain_advance(
            &advanced,
            INTMOD_TRAP_ILLEGAL_INSTRUCTION,
            encoded,
            UINT64_C(0xa5c3f19d2468ace0),
            (size_t)12
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(advanced.logical_pc == UINT32_C(7));
    INTMOD_TEST_CHECK(advanced.expected_trap == INTMOD_TRAP_DIVIDE_ERROR);
    INTMOD_TEST_CHECK(
        advanced.transition_cookie != initial.transition_cookie
    );
    INTMOD_TEST_CHECK(
        memcmp(
            advanced.descriptor_key,
            initial.descriptor_key,
            sizeof(advanced.descriptor_key)
        ) != 0
    );
}

static void test_successor_integrity(void)
{
    static const uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT] = {
        UINT32_C(0x0f1e2d3c),
        UINT32_C(0x4b5a6978),
        UINT32_C(0x8796a5b4),
        UINT32_C(0xc3d2e1f0)
    };
    intmod_control_state_t initial;
    uint32_t encoded = UINT32_C(0);
    unsigned int bit;

    intmod_control_chain_initialize(
        &initial,
        UINT32_C(0),
        initial_key,
        UINT64_C(0x6a09e667f3bcc909),
        INTMOD_TRAP_BREAKPOINT
    );
    INTMOD_TEST_CHECK(
        intmod_control_chain_encode_successor(
            &initial,
            INTMOD_TRAP_BREAKPOINT,
            UINT32_C(1),
            INTMOD_TRAP_ILLEGAL_INSTRUCTION,
            false,
            UINT64_C(0xbb67ae8584caa73b),
            (size_t)4,
            &encoded
        ) == INTMOD_OK
    );
    for (bit = 0U; bit < 32U; ++bit) {
        intmod_control_state_t corrupted = initial;

        INTMOD_TEST_CHECK(
            intmod_control_chain_advance(
                &corrupted,
                INTMOD_TRAP_BREAKPOINT,
                encoded ^ (UINT32_C(1) << bit),
                UINT64_C(0xbb67ae8584caa73b),
                (size_t)4
            ) == INTMOD_ERROR_INTEGRITY
        );
        INTMOD_TEST_CHECK(memcmp(&corrupted, &initial, sizeof(initial)) == 0);
    }
    {
        intmod_control_state_t wrong_trap = initial;

        INTMOD_TEST_CHECK(
            intmod_control_chain_advance(
                &wrong_trap,
                INTMOD_TRAP_ILLEGAL_INSTRUCTION,
                encoded,
                UINT64_C(0xbb67ae8584caa73b),
                (size_t)4
            ) == INTMOD_ERROR_INTEGRITY
        );
        INTMOD_TEST_CHECK(memcmp(&wrong_trap, &initial, sizeof(initial)) == 0);
    }
}

static void test_terminal_successor(void)
{
    const uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT] = {
        UINT32_C(1), UINT32_C(2), UINT32_C(3), UINT32_C(4)
    };
    intmod_control_state_t control;
    uint32_t encoded = UINT32_C(0);

    intmod_control_chain_initialize(
        &control,
        UINT32_C(5),
        initial_key,
        UINT64_C(0x1234),
        INTMOD_TRAP_DIVIDE_ERROR
    );
    INTMOD_TEST_CHECK(
        intmod_control_chain_encode_successor(
            &control,
            INTMOD_TRAP_DIVIDE_ERROR,
            UINT32_C(6),
            INTMOD_TRAP_BREAKPOINT,
            true,
            UINT64_C(0x55aa),
            (size_t)6,
            &encoded
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_control_chain_advance(
            &control,
            INTMOD_TRAP_DIVIDE_ERROR,
            encoded,
            UINT64_C(0x55aa),
            (size_t)6
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(control.logical_pc == UINT32_C(6));
}

void intmod_test_control_chain(void)
{
    test_successor_round_trip();
    test_successor_integrity();
    test_terminal_successor();
}
