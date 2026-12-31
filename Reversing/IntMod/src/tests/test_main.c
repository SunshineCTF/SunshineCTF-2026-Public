#include "intmod/common.h"
#include "intmod/vm_state.h"
#include "test_cases.h"
#include "test_support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned int failure_count;

void intmod_test_record_failure(
    const char *const file,
    const int line,
    const char *const expression
)
{
    (void)fprintf(
        stderr,
        "%s:%d: check failed: %s\n",
        file,
        line,
        expression
    );
    ++failure_count;
}

unsigned int intmod_test_failure_count(void)
{
    return failure_count;
}

static void test_public_constants(void)
{
    INTMOD_TEST_CHECK(INTMOD_FLAG_LENGTH == (size_t)33);
    INTMOD_TEST_CHECK(INTMOD_PADDED_LENGTH == (size_t)40);
    INTMOD_TEST_CHECK(
        INTMOD_VM_WORD_COUNT * sizeof(uint64_t) == INTMOD_PADDED_LENGTH
    );
}

static void test_status_strings(void)
{
    INTMOD_TEST_CHECK(strcmp(intmod_status_string(INTMOD_OK), "ok") == 0);
    INTMOD_TEST_CHECK(
        strcmp(
            intmod_status_string(INTMOD_ERROR_INTEGRITY),
            "integrity error"
        ) == 0
    );
    INTMOD_TEST_CHECK(
        strcmp(
            intmod_status_string((intmod_status_t)999),
            "unknown status"
        ) == 0
    );
}

static void test_vm_state_reset(void)
{
    intmod_vm_state_t state;
    size_t index;

    (void)memset(&state, 0xa5, sizeof(state));
    intmod_vm_state_reset(&state, UINT32_C(17), UINT64_C(0x123456789abcdef0));

    for (index = 0; index < INTMOD_VM_WORD_COUNT; ++index) {
        INTMOD_TEST_CHECK(state.data.words[index] == UINT64_C(0));
    }
    for (index = 0; index < INTMOD_VM_SCRATCH_COUNT; ++index) {
        INTMOD_TEST_CHECK(state.data.scratch[index] == UINT64_C(0));
    }
    for (index = 0; index < INTMOD_CONTROL_KEY_WORD_COUNT; ++index) {
        INTMOD_TEST_CHECK(state.control.descriptor_key[index] == UINT32_C(0));
    }

    INTMOD_TEST_CHECK(state.data.field_accumulator == UINT64_C(0));
    INTMOD_TEST_CHECK(state.data.mismatch == UINT64_C(0));
    INTMOD_TEST_CHECK(state.control.logical_pc == UINT32_C(17));
    INTMOD_TEST_CHECK(
        state.control.transition_cookie == UINT64_C(0x123456789abcdef0)
    );
    INTMOD_TEST_CHECK(state.control.active_slot == (size_t)0);
    INTMOD_TEST_CHECK(state.control.expected_trap == INTMOD_TRAP_BREAKPOINT);
}

int main(void)
{
    test_public_constants();
    test_status_strings();
    test_vm_state_reset();
    intmod_test_field();
    intmod_test_arx();
    intmod_test_ir();
    intmod_test_backend_policy();
    intmod_test_xtea();
    intmod_test_control_chain();
    intmod_test_descriptor_store();
    intmod_test_signal_vm();
    intmod_test_emitter();
    intmod_test_validator();

    if (intmod_test_failure_count() != 0U) {
        (void)fprintf(
            stderr,
            "%u test(s) failed\n",
            intmod_test_failure_count()
        );
        return EXIT_FAILURE;
    }

    (void)puts("Milestone 9 tests passed");
    return EXIT_SUCCESS;
}
