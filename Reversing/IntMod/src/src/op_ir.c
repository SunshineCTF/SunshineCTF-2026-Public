#include "intmod/op_ir.h"

#include "intmod/field.h"

#include <string.h>

static bool lane_is_valid(const uint8_t lane)
{
    return (size_t)lane < INTMOD_VM_WORD_COUNT;
}

uint32_t intmod_ir_field_step_point(const uint64_t immediate)
{
    return (uint32_t)(immediate & INTMOD_FIELD_STEP_COMPONENT_MASK);
}

uint32_t intmod_ir_field_step_share(const uint64_t immediate)
{
    return (uint32_t)(immediate >> INTMOD_FIELD_STEP_SHARE_SHIFT);
}

void intmod_program_reset(intmod_program_t *const program)
{
    if (program == NULL) {
        return;
    }
    (void)memset(program, 0, sizeof(*program));
}

intmod_status_t intmod_ir_op_validate(const intmod_ir_op_t *const operation)
{
    if (operation == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (operation->opcode >= INTMOD_OP_COUNT) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    switch (operation->opcode) {
    case INTMOD_OP_ADD_ROL:
    case INTMOD_OP_XOR_ROL:
        if (!lane_is_valid(operation->destination) ||
            !lane_is_valid(operation->source) ||
            (operation->rotation >= UINT8_C(64)) ||
            (operation->auxiliary >= (uint8_t)INTMOD_ARX_VARIANT_COUNT)) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        break;
    case INTMOD_OP_MUL_ODD:
        if (!lane_is_valid(operation->destination) ||
            (operation->auxiliary !=
                (uint8_t)INTMOD_ARX_VARIANT_BASELINE) ||
            ((operation->immediate & UINT64_C(1)) == UINT64_C(0))) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        break;
    case INTMOD_OP_ROTATE:
        if (!lane_is_valid(operation->destination) ||
            (operation->rotation >= UINT8_C(64)) ||
            (operation->auxiliary >
                (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE)) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        break;
    case INTMOD_OP_SWAP:
        if (!lane_is_valid(operation->destination) ||
            !lane_is_valid(operation->source) ||
            (operation->destination == operation->source) ||
            (operation->auxiliary >= (uint8_t)INTMOD_ARX_VARIANT_COUNT)) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        break;
    case INTMOD_OP_FIELD_STEP:
        if ((operation->auxiliary >= (uint8_t)INTMOD_VM_SCRATCH_COUNT) ||
            (intmod_ir_field_step_point(operation->immediate) == UINT32_C(0)) ||
            (intmod_ir_field_step_point(operation->immediate) >=
                INTMOD_FIELD_PRIME) ||
            (intmod_ir_field_step_share(operation->immediate) >=
                INTMOD_FIELD_PRIME)) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        break;
    case INTMOD_OP_COMPARE_SHARE:
        if ((operation->auxiliary >= (uint8_t)INTMOD_VM_SCRATCH_COUNT) ||
            (operation->immediate >= (uint64_t)INTMOD_FIELD_PRIME)) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        break;
    case INTMOD_OP_FINISH:
        break;
    case INTMOD_OP_COUNT:
    default:
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    return INTMOD_OK;
}

intmod_status_t intmod_program_append(
    intmod_program_t *const program,
    const intmod_ir_op_t *const operation
)
{
    intmod_status_t status;

    if ((program == NULL) || (operation == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (program->count >= INTMOD_PROGRAM_MAX_OPERATIONS) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    status = intmod_ir_op_validate(operation);
    if (status != INTMOD_OK) {
        return status;
    }

    program->operations[program->count] = *operation;
    ++program->count;
    return INTMOD_OK;
}

const intmod_ir_op_t *intmod_program_operation(
    const intmod_program_t *const program,
    const size_t index
)
{
    if ((program == NULL) || (index >= program->count)) {
        return NULL;
    }
    return &program->operations[index];
}

intmod_status_t intmod_program_validate(const intmod_program_t *const program)
{
    size_t index;

    if (program == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((program->count == (size_t)0) ||
        (program->count > INTMOD_PROGRAM_MAX_OPERATIONS)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    for (index = 0; index < program->count; ++index) {
        const intmod_status_t status =
            intmod_ir_op_validate(&program->operations[index]);

        if (status != INTMOD_OK) {
            return status;
        }
        if ((program->operations[index].opcode == INTMOD_OP_FINISH) &&
            (index != (program->count - (size_t)1))) {
            return INTMOD_ERROR_INVALID_STATE;
        }
    }

    if (program->operations[program->count - (size_t)1].opcode !=
        INTMOD_OP_FINISH) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    return INTMOD_OK;
}
