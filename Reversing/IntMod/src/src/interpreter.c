#include "intmod/interpreter.h"

#include "intmod/candidate.h"
#include "intmod/field.h"

#include <string.h>

static uint64_t rotate_left(const uint64_t value, const uint8_t amount)
{
    const uint8_t count = (uint8_t)(amount & UINT8_C(63));

    if (count == UINT8_C(0)) {
        return value;
    }
    return (value << count) | (value >> (UINT8_C(64) - count));
}

intmod_status_t intmod_interpreter_load_candidate(
    intmod_vm_state_t *const state,
    const uint8_t *const candidate,
    const size_t candidate_length
)
{
    intmod_status_t status;

    if ((state == NULL) || (candidate == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }

    (void)memset(&state->data, 0, sizeof(state->data));
    status = intmod_arx_pad_input(
        candidate,
        candidate_length,
        state->data.words
    );
    return status;
}

intmod_status_t intmod_interpreter_execute(
    intmod_vm_state_t *const state,
    const intmod_ir_op_t *const operation
)
{
    if (state == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    return intmod_interpreter_execute_data(&state->data, operation);
}

intmod_status_t intmod_interpreter_execute_data(
    intmod_data_state_t *const data,
    const intmod_ir_op_t *const operation
)
{
    intmod_status_t status;

    if ((data == NULL) || (operation == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    status = intmod_ir_op_validate(operation);
    if (status != INTMOD_OK) {
        return status;
    }

    switch (operation->opcode) {
    case INTMOD_OP_ADD_ROL:
        data->words[operation->destination] += rotate_left(
            data->words[operation->source],
            operation->rotation
        );
        break;
    case INTMOD_OP_XOR_ROL:
        data->words[operation->destination] ^= rotate_left(
            data->words[operation->source],
            operation->rotation
        );
        break;
    case INTMOD_OP_MUL_ODD:
        data->words[operation->destination] *= operation->immediate;
        break;
    case INTMOD_OP_ROTATE:
        data->words[operation->destination] = rotate_left(
            data->words[operation->destination],
            operation->rotation
        );
        break;
    case INTMOD_OP_SWAP:
        {
            const uint64_t temporary = data->words[operation->destination];

            data->words[operation->destination] = data->words[operation->source];
            data->words[operation->source] = temporary;
        }
        break;
    case INTMOD_OP_FIELD_STEP:
        {
            uint8_t coefficients[INTMOD_PADDED_LENGTH];
            uint32_t evaluation;
            uint32_t residual;

            intmod_arx_words_to_bytes(data->words, coefficients);
            evaluation = intmod_field_evaluate(
                coefficients,
                INTMOD_PADDED_LENGTH,
                intmod_ir_field_step_point(operation->immediate)
            );
            residual = intmod_field_subtract(
                evaluation,
                intmod_ir_field_step_share(operation->immediate)
            );
            data->field_accumulator = (uint64_t)residual;
            data->scratch[operation->auxiliary] = (uint64_t)residual;
        }
        break;
    case INTMOD_OP_COMPARE_SHARE:
        data->mismatch |= data->scratch[operation->auxiliary] ^
            operation->immediate;
        break;
    case INTMOD_OP_FINISH:
        break;
    case INTMOD_OP_COUNT:
    default:
        return INTMOD_ERROR_UNSUPPORTED;
    }

    return INTMOD_OK;
}

intmod_status_t intmod_interpreter_run(
    intmod_vm_state_t *const state,
    const intmod_program_t *const program
)
{
    size_t index;
    intmod_status_t status;

    if ((state == NULL) || (program == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    status = intmod_program_validate(program);
    if (status != INTMOD_OK) {
        return status;
    }

    state->data.field_accumulator = UINT64_C(0);
    state->data.mismatch = UINT64_C(0);
    for (index = 0; index < program->count; ++index) {
        state->control.logical_pc = (uint32_t)index;
        status = intmod_interpreter_execute(
            state,
            &program->operations[index]
        );
        if (status != INTMOD_OK) {
            return status;
        }
    }

    return INTMOD_OK;
}

bool intmod_interpreter_accepted(const intmod_vm_state_t *const state)
{
    return (state != NULL) && (state->data.mismatch == UINT64_C(0));
}
