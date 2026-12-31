#include "intmod/program_builder.h"

static uint64_t mix64(uint64_t value)
{
    value ^= value >> 30U;
    value *= UINT64_C(0xbf58476d1ce4e5b9);
    value ^= value >> 27U;
    value *= UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31U);
}

static uint32_t target_share(
    const uint32_t point,
    const uint32_t target,
    const size_t index
)
{
    uint32_t share = (uint32_t)(mix64(
        UINT64_C(0x494e544d4f445f37) ^
        ((uint64_t)point << 32U) ^
        (uint64_t)target ^
        (UINT64_C(0x9e3779b97f4a7c15) * (uint64_t)(index + (size_t)1))
    ) % (uint64_t)INTMOD_FIELD_PRIME);

    if (share == UINT32_C(0)) {
        share = UINT32_C(1);
    }
    if (share == target) {
        ++share;
        if (share == INTMOD_FIELD_PRIME) {
            share = UINT32_C(1);
        }
    }
    return share;
}

static intmod_status_t validate_field_system(
    const uint32_t points[INTMOD_PADDED_LENGTH],
    const uint32_t targets[INTMOD_PADDED_LENGTH]
)
{
    size_t index;

    for (index = (size_t)0; index < INTMOD_PADDED_LENGTH; ++index) {
        size_t previous;

        if ((points[index] == UINT32_C(0)) ||
            (points[index] >= INTMOD_FIELD_PRIME) ||
            (targets[index] >= INTMOD_FIELD_PRIME)) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        for (previous = (size_t)0; previous < index; ++previous) {
            if (points[previous] == points[index]) {
                return INTMOD_ERROR_INTEGRITY;
            }
        }
    }
    return INTMOD_OK;
}

static intmod_status_t append_operation(
    intmod_program_t *const program,
    const intmod_opcode_t opcode,
    const uint8_t destination,
    const uint8_t source,
    const uint8_t rotation,
    const uint64_t immediate
)
{
    const intmod_ir_op_t operation = {
        .opcode = opcode,
        .destination = destination,
        .source = source,
        .auxiliary = UINT8_C(0),
        .rotation = rotation,
        .immediate = immediate
    };

    return intmod_program_append(program, &operation);
}

static intmod_status_t append_field_operation(
    intmod_program_t *const program,
    const intmod_opcode_t opcode,
    const uint8_t scratch_lane,
    const uint64_t immediate
)
{
    const intmod_ir_op_t operation = {
        .opcode = opcode,
        .destination = UINT8_C(0),
        .source = UINT8_C(0),
        .auxiliary = scratch_lane,
        .rotation = UINT8_C(0),
        .immediate = immediate
    };

    return intmod_program_append(program, &operation);
}

static intmod_status_t append_arx_round(
    intmod_program_t *const program,
    const intmod_arx_round_spec_t *const spec
)
{
    intmod_status_t status;

    status = append_operation(
        program,
        INTMOD_OP_ADD_ROL,
        spec->add_destination,
        spec->add_source,
        spec->add_rotation,
        UINT64_C(0)
    );
    if (status != INTMOD_OK) {
        return status;
    }
    status = append_operation(
        program,
        INTMOD_OP_XOR_ROL,
        spec->xor_destination,
        spec->add_destination,
        UINT8_C(0),
        UINT64_C(0)
    );
    if (status != INTMOD_OK) {
        return status;
    }
    status = append_operation(
        program,
        INTMOD_OP_MUL_ODD,
        spec->multiply_destination,
        UINT8_C(0),
        UINT8_C(0),
        spec->multiplier
    );
    if (status != INTMOD_OK) {
        return status;
    }
    status = append_operation(
        program,
        INTMOD_OP_ROTATE,
        spec->rotate_destination,
        UINT8_C(0),
        spec->word_rotation,
        UINT64_C(0)
    );
    if (status != INTMOD_OK) {
        return status;
    }
    return append_operation(
        program,
        INTMOD_OP_SWAP,
        spec->add_source,
        spec->multiply_destination,
        UINT8_C(0),
        UINT64_C(0)
    );
}

intmod_status_t intmod_program_build_validator(
    const uint32_t points[INTMOD_PADDED_LENGTH],
    const uint32_t targets[INTMOD_PADDED_LENGTH],
    intmod_program_t *const program
)
{
    size_t group_start;
    intmod_status_t status;

    if ((points == NULL) || (targets == NULL) || (program == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (INTMOD_VALIDATOR_OPERATION_COUNT > INTMOD_PROGRAM_MAX_OPERATIONS) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    status = validate_field_system(points, targets);
    if (status != INTMOD_OK) {
        return status;
    }

    intmod_program_reset(program);
    for (group_start = (size_t)0;
         group_start < INTMOD_ARX_ROUND_COUNT;
         ++group_start) {
        const size_t index = group_start;
        const intmod_arx_round_spec_t *const spec = intmod_arx_round_spec(index);

        if (spec == NULL) {
            return INTMOD_ERROR_INTEGRITY;
        }
        status = append_arx_round(program, spec);
        if (status != INTMOD_OK) {
            return status;
        }
    }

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

            first_shares[offset] = target_share(
                points[index],
                targets[index],
                index
            );
            status = append_field_operation(
                program,
                INTMOD_OP_FIELD_STEP,
                (uint8_t)offset,
                INTMOD_FIELD_STEP_IMMEDIATE(
                    points[index],
                    first_shares[offset]
                )
            );
            if (status != INTMOD_OK) {
                return status;
            }
        }
        for (offset = (size_t)0; offset < group_count; ++offset) {
            const size_t index = group_start + offset;

            status = append_field_operation(
                program,
                INTMOD_OP_COMPARE_SHARE,
                (uint8_t)offset,
                (uint64_t)intmod_field_subtract(
                    targets[index],
                    first_shares[offset]
                )
            );
            if (status != INTMOD_OK) {
                return status;
            }
        }
    }

    return append_operation(
        program,
        INTMOD_OP_FINISH,
        UINT8_C(0),
        UINT8_C(0),
        UINT8_C(0),
        UINT64_C(0)
    );
}
