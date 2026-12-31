#include "intmod/backend_policy.h"
#include "intmod/field.h"
#include "intmod/program_builder.h"
#include "intmod/x64_emitter.h"
#include "test_cases.h"
#include "test_support.h"

static intmod_status_t build_policy_test_program(intmod_program_t *const program)
{
    uint32_t points[INTMOD_PADDED_LENGTH];
    uint32_t targets[INTMOD_PADDED_LENGTH];
    size_t index;

    for (index = (size_t)0; index < INTMOD_PADDED_LENGTH; ++index) {
        points[index] = (uint32_t)(index + (size_t)1);
        targets[index] = (uint32_t)(
            (index * (size_t)97) % (size_t)INTMOD_FIELD_PRIME
        );
    }
    return intmod_program_build_validator(points, targets, program);
}

void intmod_test_backend_policy(void)
{
    intmod_program_t program;
    size_t native_by_opcode[INTMOD_OP_COUNT] = {0};
    size_t emulated_by_opcode[INTMOD_OP_COUNT] = {0};
    size_t index;
    intmod_backend_t backend = INTMOD_BACKEND_COUNT;

    INTMOD_TEST_CHECK(
        intmod_backend_policy_select(NULL, (size_t)0, &backend) ==
        INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(build_policy_test_program(&program) == INTMOD_OK);

    for (index = (size_t)0; index < program.count; ++index) {
        const intmod_ir_op_t *const operation =
            intmod_program_operation(&program, index);

        INTMOD_TEST_CHECK(operation != NULL);
        if (operation == NULL) {
            continue;
        }
        INTMOD_TEST_CHECK(
            intmod_backend_policy_select(operation, index, &backend) ==
            INTMOD_OK
        );
        if (backend == INTMOD_BACKEND_NATIVE) {
            ++native_by_opcode[operation->opcode];
            INTMOD_TEST_CHECK(intmod_x64_supports(operation));
        } else {
            ++emulated_by_opcode[operation->opcode];
        }
    }

    for (index = (size_t)INTMOD_OP_ADD_ROL;
         index <= (size_t)INTMOD_OP_SWAP;
         ++index) {
        INTMOD_TEST_CHECK(native_by_opcode[index] == (size_t)9);
        INTMOD_TEST_CHECK(emulated_by_opcode[index] == (size_t)9);
    }
    INTMOD_TEST_CHECK(native_by_opcode[INTMOD_OP_FIELD_STEP] == (size_t)0);
    INTMOD_TEST_CHECK(native_by_opcode[INTMOD_OP_COMPARE_SHARE] == (size_t)0);
    INTMOD_TEST_CHECK(native_by_opcode[INTMOD_OP_FINISH] == (size_t)0);
    INTMOD_TEST_CHECK(
        emulated_by_opcode[INTMOD_OP_FIELD_STEP] == INTMOD_PADDED_LENGTH
    );
    INTMOD_TEST_CHECK(
        emulated_by_opcode[INTMOD_OP_COMPARE_SHARE] == INTMOD_PADDED_LENGTH
    );
    INTMOD_TEST_CHECK(emulated_by_opcode[INTMOD_OP_FINISH] == (size_t)1);
}
