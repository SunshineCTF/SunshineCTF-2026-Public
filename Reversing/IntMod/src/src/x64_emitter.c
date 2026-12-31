#include "intmod/x64_emitter.h"

#include <string.h>

typedef struct {
    intmod_x64_emission_t *emission;
    size_t cursor;
} emission_builder_t;

#define INTMOD_X64_REX_WRB UINT8_C(0x4d)
#define INTMOD_X64_REX_WB UINT8_C(0x49)
#define INTMOD_X64_MODRM_REGISTER UINT8_C(0xc0)
#define INTMOD_X64_SCRATCH_LOW_REGISTER UINT8_C(7)

static intmod_status_t emit_u8(
    emission_builder_t *const builder,
    const uint8_t value
)
{
    if ((builder == NULL) || (builder->emission == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (builder->cursor >= INTMOD_X64_MAX_INSTRUCTION_LENGTH) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    builder->emission->bytes[builder->cursor] = value;
    ++builder->cursor;
    return INTMOD_OK;
}

static intmod_status_t emit_u64(
    emission_builder_t *const builder,
    const uint64_t value
)
{
    size_t index;

    for (index = (size_t)0; index < sizeof(value); ++index) {
        const intmod_status_t status = emit_u8(
            builder,
            (uint8_t)(value >> (index * (size_t)8))
        );

        if (status != INTMOD_OK) {
            return status;
        }
    }
    return INTMOD_OK;
}

static void emission_begin(
    intmod_x64_emission_t *const emission,
    emission_builder_t *const builder
)
{
    (void)memset(emission, 0, sizeof(*emission));
    builder->emission = emission;
    builder->cursor = (size_t)0;
}

static intmod_status_t emission_finish(emission_builder_t *const builder)
{
    if ((builder == NULL) || (builder->emission == NULL) ||
        (builder->cursor == (size_t)0)) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    builder->emission->length = builder->cursor;
    return INTMOD_OK;
}

static uint8_t register_modrm(
    const uint8_t register_field,
    const uint8_t operand_field
)
{
    return (uint8_t)(
        INTMOD_X64_MODRM_REGISTER |
        (uint8_t)(register_field << UINT8_C(3)) |
        operand_field
    );
}

static intmod_status_t emit_binary_register_instruction(
    intmod_x64_emission_t *const emission,
    const uint8_t opcode,
    const uint8_t destination,
    const uint8_t source
)
{
    emission_builder_t builder;
    intmod_status_t status;

    emission_begin(emission, &builder);
    status = emit_u8(&builder, INTMOD_X64_REX_WRB);
    if (status == INTMOD_OK) {
        status = emit_u8(&builder, opcode);
    }
    if (status == INTMOD_OK) {
        status = emit_u8(
            &builder,
            register_modrm(source, destination)
        );
    }
    if (status == INTMOD_OK) {
        status = emission_finish(&builder);
    }
    return status;
}

static intmod_status_t emit_rotate_instruction(
    intmod_x64_emission_t *const emission,
    const uint8_t register_low_bits,
    const uint8_t rotation,
    const uint8_t extension
)
{
    emission_builder_t builder;
    intmod_status_t status;

    emission_begin(emission, &builder);
    status = emit_u8(&builder, INTMOD_X64_REX_WB);
    if (status == INTMOD_OK) {
        status = emit_u8(&builder, UINT8_C(0xc1));
    }
    if (status == INTMOD_OK) {
        status = emit_u8(
            &builder,
            register_modrm(extension, register_low_bits)
        );
    }
    if (status == INTMOD_OK) {
        status = emit_u8(&builder, rotation);
    }
    if (status == INTMOD_OK) {
        status = emission_finish(&builder);
    }
    return status;
}

static intmod_status_t emit_unary_group_instruction(
    intmod_x64_emission_t *const emission,
    const uint8_t opcode,
    const uint8_t extension,
    const uint8_t register_low_bits
)
{
    emission_builder_t builder;
    intmod_status_t status;

    emission_begin(emission, &builder);
    status = emit_u8(&builder, INTMOD_X64_REX_WB);
    if (status == INTMOD_OK) {
        status = emit_u8(&builder, opcode);
    }
    if (status == INTMOD_OK) {
        status = emit_u8(
            &builder,
            register_modrm(extension, register_low_bits)
        );
    }
    if (status == INTMOD_OK) {
        status = emission_finish(&builder);
    }
    return status;
}

static intmod_status_t emit_copy_to_scratch(
    intmod_x64_emission_t *const emission,
    const uint8_t source
)
{
    emission_builder_t builder;
    intmod_status_t status;

    emission_begin(emission, &builder);
    status = emit_u8(&builder, INTMOD_X64_REX_WRB);
    if (status == INTMOD_OK) {
        status = emit_u8(&builder, UINT8_C(0x8b));
    }
    if (status == INTMOD_OK) {
        status = emit_u8(
            &builder,
            register_modrm(INTMOD_X64_SCRATCH_LOW_REGISTER, source)
        );
    }
    if (status == INTMOD_OK) {
        status = emission_finish(&builder);
    }
    return status;
}

static intmod_status_t emit_move_immediate_to_scratch(
    intmod_x64_emission_t *const emission,
    const uint64_t immediate
)
{
    emission_builder_t builder;
    intmod_status_t status;

    emission_begin(emission, &builder);
    status = emit_u8(&builder, INTMOD_X64_REX_WB);
    if (status == INTMOD_OK) {
        status = emit_u8(
            &builder,
            (uint8_t)(UINT8_C(0xb8) + INTMOD_X64_SCRATCH_LOW_REGISTER)
        );
    }
    if (status == INTMOD_OK) {
        status = emit_u64(&builder, immediate);
    }
    if (status == INTMOD_OK) {
        status = emission_finish(&builder);
    }
    return status;
}

static intmod_status_t emit_multiply_by_scratch(
    intmod_x64_emission_t *const emission,
    const uint8_t destination
)
{
    emission_builder_t builder;
    intmod_status_t status;

    emission_begin(emission, &builder);
    status = emit_u8(&builder, INTMOD_X64_REX_WRB);
    if (status == INTMOD_OK) {
        status = emit_u8(&builder, UINT8_C(0x0f));
    }
    if (status == INTMOD_OK) {
        status = emit_u8(&builder, UINT8_C(0xaf));
    }
    if (status == INTMOD_OK) {
        status = emit_u8(
            &builder,
            register_modrm(destination, INTMOD_X64_SCRATCH_LOW_REGISTER)
        );
    }
    if (status == INTMOD_OK) {
        status = emission_finish(&builder);
    }
    return status;
}

bool intmod_x64_supports(const intmod_ir_op_t *const operation)
{
    if ((operation == NULL) ||
        (intmod_ir_op_validate(operation) != INTMOD_OK)) {
        return false;
    }

    switch (operation->opcode) {
    case INTMOD_OP_ADD_ROL:
    case INTMOD_OP_MUL_ODD:
    case INTMOD_OP_ROTATE:
    case INTMOD_OP_SWAP:
        return true;
    case INTMOD_OP_XOR_ROL:
        return (operation->auxiliary !=
            (uint8_t)INTMOD_ARX_VARIANT_MBA) ||
            (operation->rotation == UINT8_C(0));
    case INTMOD_OP_FIELD_STEP:
    case INTMOD_OP_COMPARE_SHARE:
    case INTMOD_OP_FINISH:
    case INTMOD_OP_COUNT:
    default:
        return false;
    }
}

intmod_status_t intmod_x64_lower(
    const intmod_ir_op_t *const operation,
    intmod_x64_lowering_t *const lowering
)
{
    intmod_status_t status;

    if ((operation == NULL) || (lowering == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (!intmod_x64_supports(operation)) {
        return INTMOD_ERROR_UNSUPPORTED;
    }

    (void)memset(lowering, 0, sizeof(*lowering));
    status = INTMOD_OK;
    switch (operation->opcode) {
    case INTMOD_OP_ADD_ROL:
    case INTMOD_OP_XOR_ROL:
        if (operation->auxiliary == (uint8_t)INTMOD_ARX_VARIANT_MBA) {
            if (operation->opcode == INTMOD_OP_ADD_ROL) {
                size_t cursor = (size_t)0;

                /* x + y == x - (~y) - 1 modulo 2^64. */
                status = emit_copy_to_scratch(
                    &lowering->instructions[cursor],
                    operation->source
                );
                ++cursor;
                if ((status == INTMOD_OK) &&
                    (operation->rotation != UINT8_C(0))) {
                    status = emit_rotate_instruction(
                        &lowering->instructions[cursor],
                        INTMOD_X64_SCRATCH_LOW_REGISTER,
                        operation->rotation,
                        UINT8_C(0)
                    );
                    ++cursor;
                }
                if (status == INTMOD_OK) {
                    status = emit_unary_group_instruction(
                        &lowering->instructions[cursor],
                        UINT8_C(0xf7),
                        UINT8_C(2),
                        INTMOD_X64_SCRATCH_LOW_REGISTER
                    );
                    ++cursor;
                }
                if (status == INTMOD_OK) {
                    status = emit_binary_register_instruction(
                        &lowering->instructions[cursor],
                        UINT8_C(0x29),
                        operation->destination,
                        INTMOD_X64_SCRATCH_LOW_REGISTER
                    );
                    ++cursor;
                }
                if (status == INTMOD_OK) {
                    status = emit_unary_group_instruction(
                        &lowering->instructions[cursor],
                        UINT8_C(0xff),
                        UINT8_C(1),
                        operation->destination
                    );
                    ++cursor;
                }
                lowering->count = cursor;
                lowering->uses_scratch_register = true;
            } else {
                /* x ^ y == (x | y) - (x & y); the terms are disjoint. */
                status = emit_copy_to_scratch(
                    &lowering->instructions[0],
                    operation->destination
                );
                if (status == INTMOD_OK) {
                    status = emit_binary_register_instruction(
                        &lowering->instructions[1],
                        UINT8_C(0x21),
                        INTMOD_X64_SCRATCH_LOW_REGISTER,
                        operation->source
                    );
                }
                if (status == INTMOD_OK) {
                    status = emit_binary_register_instruction(
                        &lowering->instructions[2],
                        UINT8_C(0x09),
                        operation->destination,
                        operation->source
                    );
                }
                if (status == INTMOD_OK) {
                    status = emit_binary_register_instruction(
                        &lowering->instructions[3],
                        UINT8_C(0x29),
                        operation->destination,
                        INTMOD_X64_SCRATCH_LOW_REGISTER
                    );
                }
                lowering->count = (size_t)4;
                lowering->uses_scratch_register = true;
            }
        } else if (operation->rotation == UINT8_C(0)) {
            const bool alternate = operation->auxiliary ==
                (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;

            status = emit_binary_register_instruction(
                &lowering->instructions[0],
                (operation->opcode == INTMOD_OP_ADD_ROL) ?
                    (alternate ? UINT8_C(0x03) : UINT8_C(0x01)) :
                    (alternate ? UINT8_C(0x33) : UINT8_C(0x31)),
                alternate ? operation->source : operation->destination,
                alternate ? operation->destination : operation->source
            );
            lowering->count = (size_t)1;
        } else {
            const bool alternate = operation->auxiliary ==
                (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;

            status = emit_copy_to_scratch(
                &lowering->instructions[0],
                operation->source
            );
            if (status == INTMOD_OK) {
                status = emit_rotate_instruction(
                    &lowering->instructions[1],
                    INTMOD_X64_SCRATCH_LOW_REGISTER,
                    operation->rotation,
                    UINT8_C(0)
                );
            }
            if (status == INTMOD_OK) {
                status = emit_binary_register_instruction(
                    &lowering->instructions[2],
                    (operation->opcode == INTMOD_OP_ADD_ROL) ?
                        (alternate ? UINT8_C(0x03) : UINT8_C(0x01)) :
                        (alternate ? UINT8_C(0x33) : UINT8_C(0x31)),
                    alternate ? INTMOD_X64_SCRATCH_LOW_REGISTER :
                        operation->destination,
                    alternate ? operation->destination :
                        INTMOD_X64_SCRATCH_LOW_REGISTER
                );
            }
            lowering->count = (size_t)3;
            lowering->uses_scratch_register = true;
        }
        break;
    case INTMOD_OP_MUL_ODD:
        status = emit_move_immediate_to_scratch(
            &lowering->instructions[0],
            operation->immediate
        );
        if (status == INTMOD_OK) {
            status = emit_multiply_by_scratch(
                &lowering->instructions[1],
                operation->destination
            );
        }
        lowering->count = (size_t)2;
        lowering->uses_scratch_register = true;
        break;
    case INTMOD_OP_ROTATE:
        if (operation->auxiliary ==
            (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE) {
            const uint8_t reverse_rotation = (uint8_t)(
                (UINT8_C(64) - operation->rotation) & UINT8_C(63)
            );

            status = emit_rotate_instruction(
                &lowering->instructions[0],
                operation->destination,
                reverse_rotation,
                UINT8_C(1)
            );
        } else {
            status = emit_rotate_instruction(
                &lowering->instructions[0],
                operation->destination,
                operation->rotation,
                UINT8_C(0)
            );
        }
        lowering->count = (size_t)1;
        break;
    case INTMOD_OP_SWAP:
        if (operation->auxiliary == (uint8_t)INTMOD_ARX_VARIANT_MBA) {
            /* Three XORs exchange distinct registers without a temporary. */
            status = emit_binary_register_instruction(
                &lowering->instructions[0],
                UINT8_C(0x31),
                operation->destination,
                operation->source
            );
            if (status == INTMOD_OK) {
                status = emit_binary_register_instruction(
                    &lowering->instructions[1],
                    UINT8_C(0x31),
                    operation->source,
                    operation->destination
                );
            }
            if (status == INTMOD_OK) {
                status = emit_binary_register_instruction(
                    &lowering->instructions[2],
                    UINT8_C(0x31),
                    operation->destination,
                    operation->source
                );
            }
            lowering->count = (size_t)3;
        } else {
            const bool alternate = operation->auxiliary ==
                (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;

            status = emit_binary_register_instruction(
                &lowering->instructions[0],
                UINT8_C(0x87),
                alternate ? operation->source : operation->destination,
                alternate ? operation->destination : operation->source
            );
            lowering->count = (size_t)1;
        }
        break;
    case INTMOD_OP_FIELD_STEP:
    case INTMOD_OP_COMPARE_SHARE:
    case INTMOD_OP_FINISH:
    case INTMOD_OP_COUNT:
    default:
        status = INTMOD_ERROR_UNSUPPORTED;
        break;
    }
    if (status != INTMOD_OK) {
        (void)memset(lowering, 0, sizeof(*lowering));
        return status;
    }
    return INTMOD_OK;
}

intmod_status_t intmod_x64_emit(
    const intmod_ir_op_t *const operation,
    intmod_x64_emission_t *const emission
)
{
    intmod_x64_lowering_t lowering;
    intmod_status_t status;

    if ((operation == NULL) || (emission == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    status = intmod_x64_lower(operation, &lowering);
    if (status != INTMOD_OK) {
        return status;
    }
    if (lowering.count != (size_t)1) {
        return INTMOD_ERROR_UNSUPPORTED;
    }

    *emission = lowering.instructions[0];
    return INTMOD_OK;
}
