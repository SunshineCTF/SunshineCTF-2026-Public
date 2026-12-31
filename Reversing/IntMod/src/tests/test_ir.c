#include "author_math.h"
#include "intmod/arx.h"
#include "intmod/field.h"
#include "intmod/interpreter.h"
#include "intmod/op_ir.h"
#include "intmod/program_builder.h"
#include "test_cases.h"
#include "test_fixture.h"
#include "test_support.h"

#include <string.h>

static uint64_t ir_test_prng_next(uint64_t *const state)
{
    uint64_t value;

    *state += UINT64_C(0x9e3779b97f4a7c15);
    value = *state;
    value = (value ^ (value >> 30U)) * UINT64_C(0xbf58476d1ce4e5b9);
    value = (value ^ (value >> 27U)) * UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31U);
}

static intmod_status_t build_test_program(
    intmod_program_t *const program,
    uint32_t points[INTMOD_PADDED_LENGTH],
    uint32_t targets[INTMOD_PADDED_LENGTH]
)
{
    uint64_t reference_state[INTMOD_VM_WORD_COUNT];
    uint8_t coefficients[INTMOD_PADDED_LENGTH];
    intmod_status_t status;

    status = intmod_arx_pad_input(
        intmod_test_expected_flag,
        INTMOD_FLAG_LENGTH,
        reference_state
    );
    if (status != INTMOD_OK) {
        return status;
    }
    intmod_arx_apply(reference_state);
    intmod_arx_words_to_bytes(reference_state, coefficients);

    status = intmod_author_build_targets(
        coefficients,
        INTMOD_PADDED_LENGTH,
        INTMOD_AUTHOR_POINT_SEED,
        points,
        targets
    );
    if (status != INTMOD_OK) {
        return status;
    }
    return intmod_program_build_validator(points, targets, program);
}

static uint64_t reference_mismatch(
    const uint64_t words[INTMOD_VM_WORD_COUNT],
    const uint32_t points[INTMOD_PADDED_LENGTH],
    const uint32_t targets[INTMOD_PADDED_LENGTH]
)
{
    uint8_t coefficients[INTMOD_PADDED_LENGTH];
    uint64_t mismatch = UINT64_C(0);
    size_t index;

    intmod_arx_words_to_bytes(words, coefficients);
    for (index = 0; index < INTMOD_PADDED_LENGTH; ++index) {
        mismatch |= (uint64_t)(
            intmod_field_evaluate(
                coefficients,
                INTMOD_PADDED_LENGTH,
                points[index]
            ) ^ targets[index]
        );
    }
    return mismatch;
}

static void test_program_contracts(void)
{
    intmod_program_t program;
    intmod_ir_op_t operation = {
        .opcode = INTMOD_OP_MUL_ODD,
        .destination = UINT8_C(0),
        .source = UINT8_C(0),
        .auxiliary = UINT8_C(0),
        .rotation = UINT8_C(0),
        .immediate = UINT64_C(2)
    };

    intmod_program_reset(&program);
    INTMOD_TEST_CHECK(intmod_program_validate(&program) == INTMOD_ERROR_OUT_OF_RANGE);
    INTMOD_TEST_CHECK(
        intmod_program_append(&program, &operation) == INTMOD_ERROR_OUT_OF_RANGE
    );

    operation.immediate = UINT64_C(3);
    operation.auxiliary = (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;
    INTMOD_TEST_CHECK(
        intmod_program_append(&program, &operation) == INTMOD_ERROR_OUT_OF_RANGE
    );
    operation.opcode = INTMOD_OP_ROTATE;
    operation.immediate = UINT64_C(0);
    operation.rotation = UINT8_C(7);
    operation.auxiliary = (uint8_t)INTMOD_ARX_VARIANT_MBA;
    INTMOD_TEST_CHECK(
        intmod_program_append(&program, &operation) == INTMOD_ERROR_OUT_OF_RANGE
    );

    operation.opcode = INTMOD_OP_FINISH;
    operation.immediate = UINT64_C(0);
    operation.auxiliary = UINT8_C(0);
    operation.rotation = UINT8_C(0);
    INTMOD_TEST_CHECK(intmod_program_append(&program, &operation) == INTMOD_OK);
    INTMOD_TEST_CHECK(intmod_program_validate(&program) == INTMOD_OK);

    operation.opcode = INTMOD_OP_FINISH;
    INTMOD_TEST_CHECK(intmod_program_append(&program, &operation) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_program_validate(&program) == INTMOD_ERROR_INVALID_STATE
    );
    INTMOD_TEST_CHECK(intmod_program_operation(&program, program.count) == NULL);
}

static void test_oracle_equivalence(
    const intmod_program_t *const program,
    const uint32_t points[INTMOD_PADDED_LENGTH],
    const uint32_t targets[INTMOD_PADDED_LENGTH]
)
{
    uint64_t random_state = UINT64_C(0x13198a2e03707344);
    size_t trial;

    for (trial = 0; trial < (size_t)2000; ++trial) {
        uint8_t candidate[INTMOD_FLAG_LENGTH];
        uint64_t reference_state[INTMOD_VM_WORD_COUNT];
        intmod_vm_state_t interpreted;
        uint64_t expected_mismatch;
        size_t index;

        for (index = 0; index < INTMOD_FLAG_LENGTH; ++index) {
            candidate[index] = (uint8_t)ir_test_prng_next(&random_state);
        }

        INTMOD_TEST_CHECK(
            intmod_arx_pad_input(
                candidate,
                INTMOD_FLAG_LENGTH,
                reference_state
            ) == INTMOD_OK
        );
        intmod_arx_apply(reference_state);
        expected_mismatch = reference_mismatch(reference_state, points, targets);

        intmod_vm_state_reset(
            &interpreted,
            UINT32_C(0),
            UINT64_C(0xdecafbad12345678)
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &interpreted,
                candidate,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_run(&interpreted, program) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            memcmp(
                interpreted.data.words,
                reference_state,
                sizeof(reference_state)
            ) == 0
        );
        INTMOD_TEST_CHECK(
            (interpreted.data.mismatch == UINT64_C(0)) ==
            (expected_mismatch == UINT64_C(0))
        );
        INTMOD_TEST_CHECK(
            interpreted.control.transition_cookie ==
            UINT64_C(0xdecafbad12345678)
        );
    }
}

static void test_distributed_field_shares(
    const intmod_program_t *const program,
    const uint32_t points[INTMOD_PADDED_LENGTH],
    const uint32_t targets[INTMOD_PADDED_LENGTH]
)
{
    size_t cursor = INTMOD_ARX_OPERATION_COUNT;
    size_t group_start;

    for (group_start = (size_t)0;
         group_start < INTMOD_PADDED_LENGTH;
         group_start += INTMOD_VM_SCRATCH_COUNT) {
        uint32_t first_shares[INTMOD_VM_SCRATCH_COUNT];
        size_t group_count = INTMOD_PADDED_LENGTH - group_start;
        size_t offset;

        if (group_count > INTMOD_VM_SCRATCH_COUNT) {
            group_count = INTMOD_VM_SCRATCH_COUNT;
        }
        for (offset = (size_t)0; offset < group_count; ++offset) {
            const size_t index = group_start + offset;
            const intmod_ir_op_t *const operation =
                intmod_program_operation(program, cursor);

            ++cursor;
            INTMOD_TEST_CHECK(operation != NULL);
            if (operation == NULL) {
                continue;
            }
            first_shares[offset] = intmod_ir_field_step_share(
                operation->immediate
            );
            INTMOD_TEST_CHECK(operation->opcode == INTMOD_OP_FIELD_STEP);
            INTMOD_TEST_CHECK(operation->auxiliary == (uint8_t)offset);
            INTMOD_TEST_CHECK(
                intmod_ir_field_step_point(operation->immediate) ==
                points[index]
            );
            INTMOD_TEST_CHECK(first_shares[offset] != UINT32_C(0));
            INTMOD_TEST_CHECK(first_shares[offset] != targets[index]);
        }
        for (offset = (size_t)0; offset < group_count; ++offset) {
            const size_t index = group_start + offset;
            const intmod_ir_op_t *const operation =
                intmod_program_operation(program, cursor);
            uint32_t second_share;

            ++cursor;
            INTMOD_TEST_CHECK(operation != NULL);
            if (operation == NULL) {
                continue;
            }
            second_share = (uint32_t)operation->immediate;
            INTMOD_TEST_CHECK(operation->opcode == INTMOD_OP_COMPARE_SHARE);
            INTMOD_TEST_CHECK(operation->auxiliary == (uint8_t)offset);
            INTMOD_TEST_CHECK(second_share != UINT32_C(0));
            INTMOD_TEST_CHECK(second_share != targets[index]);
            INTMOD_TEST_CHECK(
                intmod_field_add(first_shares[offset], second_share) ==
                targets[index]
            );
        }
    }
    INTMOD_TEST_CHECK(cursor == (program->count - (size_t)1));
    INTMOD_TEST_CHECK(
        intmod_program_operation(program, cursor)->opcode == INTMOD_OP_FINISH
    );
}

static void test_flag_and_reverse_replay(
    const intmod_program_t *const program
)
{
    intmod_vm_state_t state;
    uint64_t reversed[INTMOD_VM_WORD_COUNT];
    uint8_t recovered[INTMOD_FLAG_LENGTH];
    uint8_t mutation[INTMOD_FLAG_LENGTH];
    size_t recovered_length = (size_t)0;

    intmod_vm_state_reset(&state, UINT32_C(0), UINT64_C(0));
    INTMOD_TEST_CHECK(
        intmod_interpreter_load_candidate(
            &state,
            intmod_test_expected_flag,
            INTMOD_FLAG_LENGTH
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_interpreter_run(&state, program) == INTMOD_OK);
    INTMOD_TEST_CHECK(intmod_interpreter_accepted(&state));
    INTMOD_TEST_CHECK(
        state.control.logical_pc == (uint32_t)(program->count - (size_t)1)
    );

    (void)memcpy(reversed, state.data.words, sizeof(reversed));
    INTMOD_TEST_CHECK(
        intmod_author_program_inverse(program, reversed) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_author_unpad(
            reversed,
            recovered,
            sizeof(recovered),
            &recovered_length
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(recovered_length == INTMOD_FLAG_LENGTH);
    INTMOD_TEST_CHECK(
        memcmp(recovered, intmod_test_expected_flag, INTMOD_FLAG_LENGTH) == 0
    );

    (void)memcpy(mutation, intmod_test_expected_flag, sizeof(mutation));
    mutation[INTMOD_FLAG_LENGTH / (size_t)2] ^= UINT8_C(1);
    INTMOD_TEST_CHECK(
        intmod_interpreter_load_candidate(
            &state,
            mutation,
            INTMOD_FLAG_LENGTH
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_interpreter_run(&state, program) == INTMOD_OK);
    INTMOD_TEST_CHECK(!intmod_interpreter_accepted(&state));
}

void intmod_test_ir(void)
{
    intmod_program_t program;
    uint32_t points[INTMOD_PADDED_LENGTH];
    uint32_t targets[INTMOD_PADDED_LENGTH];

    test_program_contracts();
    INTMOD_TEST_CHECK(build_test_program(&program, points, targets) == INTMOD_OK);
    INTMOD_TEST_CHECK(program.count == INTMOD_VALIDATOR_OPERATION_COUNT);
    INTMOD_TEST_CHECK(intmod_program_validate(&program) == INTMOD_OK);
    test_distributed_field_shares(&program, points, targets);
    test_oracle_equivalence(&program, points, targets);
    test_flag_and_reverse_replay(&program);

    points[1] = points[0];
    INTMOD_TEST_CHECK(
        intmod_program_build_validator(points, targets, &program) ==
        INTMOD_ERROR_INTEGRITY
    );
    points[1] = UINT32_C(0);
    INTMOD_TEST_CHECK(
        intmod_program_build_validator(points, targets, &program) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
}
