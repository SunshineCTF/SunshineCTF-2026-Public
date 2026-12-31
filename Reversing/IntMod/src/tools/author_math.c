#include "author_math.h"

#include <stdlib.h>
#include <string.h>

static uint64_t rotate_right(const uint64_t value, const uint8_t amount)
{
    const uint8_t count = (uint8_t)(amount & UINT8_C(63));

    if (count == UINT8_C(0)) {
        return value;
    }
    return (value >> count) | (value << (UINT8_C(64) - count));
}

static uint64_t rotate_left(const uint64_t value, const uint8_t amount)
{
    const uint8_t count = (uint8_t)(amount & UINT8_C(63));

    if (count == UINT8_C(0)) {
        return value;
    }
    return (value << count) | (value >> (UINT8_C(64) - count));
}

static uint64_t inverse_odd_u64(const uint64_t value)
{
    uint64_t inverse = UINT64_C(1);
    unsigned int iteration;

    for (iteration = 0U; iteration < 6U; ++iteration) {
        inverse *= UINT64_C(2) - (value * inverse);
    }
    return inverse;
}

static uint64_t point_prng_next(uint64_t *const state)
{
    uint64_t value = *state;

    value ^= value >> 12U;
    value ^= value << 25U;
    value ^= value >> 27U;
    *state = value;
    return value * UINT64_C(0x2545f4914f6cdd1d);
}

intmod_status_t intmod_author_arx_inverse(
    uint64_t state[INTMOD_VM_WORD_COUNT]
)
{
    size_t round_index = INTMOD_ARX_ROUND_COUNT;

    if (state == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }

    while (round_index != (size_t)0) {
        const intmod_arx_round_spec_t *spec;
        uint64_t temporary;

        --round_index;
        spec = intmod_arx_round_spec(round_index);
        if ((spec == NULL) || ((spec->multiplier & UINT64_C(1)) == UINT64_C(0))) {
            return INTMOD_ERROR_INTEGRITY;
        }

        temporary = state[spec->add_source];
        state[spec->add_source] = state[spec->multiply_destination];
        state[spec->multiply_destination] = temporary;

        state[spec->rotate_destination] = rotate_right(
            state[spec->rotate_destination],
            spec->word_rotation
        );
        state[spec->multiply_destination] *= inverse_odd_u64(spec->multiplier);
        state[spec->xor_destination] ^= state[spec->add_destination];
        state[spec->add_destination] -= rotate_left(
            state[spec->add_source],
            spec->add_rotation
        );
    }

    return INTMOD_OK;
}

intmod_status_t intmod_author_program_inverse(
    const intmod_program_t *const program,
    uint64_t state[INTMOD_VM_WORD_COUNT]
)
{
    size_t operation_index;
    intmod_status_t status;

    if ((program == NULL) || (state == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    status = intmod_program_validate(program);
    if (status != INTMOD_OK) {
        return status;
    }

    operation_index = program->count;
    while (operation_index != (size_t)0) {
        const intmod_ir_op_t *operation;

        --operation_index;
        operation = intmod_program_operation(program, operation_index);
        if (operation == NULL) {
            return INTMOD_ERROR_INTEGRITY;
        }

        switch (operation->opcode) {
        case INTMOD_OP_ADD_ROL:
            state[operation->destination] -= rotate_left(
                state[operation->source],
                operation->rotation
            );
            break;
        case INTMOD_OP_XOR_ROL:
            state[operation->destination] ^= rotate_left(
                state[operation->source],
                operation->rotation
            );
            break;
        case INTMOD_OP_MUL_ODD:
            if ((operation->immediate & UINT64_C(1)) == UINT64_C(0)) {
                return INTMOD_ERROR_INTEGRITY;
            }
            state[operation->destination] *= inverse_odd_u64(
                operation->immediate
            );
            break;
        case INTMOD_OP_ROTATE:
            state[operation->destination] = rotate_right(
                state[operation->destination],
                operation->rotation
            );
            break;
        case INTMOD_OP_SWAP:
            {
                const uint64_t temporary = state[operation->destination];

                state[operation->destination] = state[operation->source];
                state[operation->source] = temporary;
            }
            break;
        case INTMOD_OP_FIELD_STEP:
        case INTMOD_OP_COMPARE_SHARE:
        case INTMOD_OP_FINISH:
            break;
        case INTMOD_OP_COUNT:
        default:
            return INTMOD_ERROR_UNSUPPORTED;
        }
    }

    return INTMOD_OK;
}

intmod_status_t intmod_author_unpad(
    const uint64_t state[INTMOD_VM_WORD_COUNT],
    uint8_t *const output,
    const size_t output_capacity,
    size_t *const output_length
)
{
    uint8_t padded[INTMOD_PADDED_LENGTH];
    size_t index;

    if ((state == NULL) || (output == NULL) || (output_length == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (output_capacity < INTMOD_FLAG_LENGTH) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    intmod_arx_words_to_bytes(state, padded);
    for (index = INTMOD_FLAG_LENGTH; index < INTMOD_PADDED_LENGTH; ++index) {
        if (padded[index] != (uint8_t)INTMOD_ARX_PADDING_LENGTH) {
            return INTMOD_ERROR_INTEGRITY;
        }
    }

    (void)memcpy(output, padded, INTMOD_FLAG_LENGTH);
    *output_length = INTMOD_FLAG_LENGTH;
    return INTMOD_OK;
}

intmod_status_t intmod_author_generate_points(
    uint64_t seed,
    uint32_t *const points,
    const size_t point_count
)
{
    size_t index;

    if ((points == NULL) && (point_count != (size_t)0)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (point_count > (size_t)(INTMOD_FIELD_PRIME - UINT32_C(1))) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    if (seed == UINT64_C(0)) {
        seed = UINT64_C(0x6a09e667f3bcc909);
    }

    for (index = 0; index < point_count; ++index) {
        uint32_t candidate;
        bool duplicate;

        do {
            size_t previous;

            candidate = (uint32_t)(
                point_prng_next(&seed) %
                (uint64_t)(INTMOD_FIELD_PRIME - UINT32_C(1))
            ) + UINT32_C(1);
            duplicate = false;
            for (previous = 0; previous < index; ++previous) {
                if (points[previous] == candidate) {
                    duplicate = true;
                    break;
                }
            }
        } while (duplicate);

        points[index] = candidate;
    }

    return INTMOD_OK;
}

intmod_status_t intmod_author_build_targets(
    const uint8_t *const coefficients,
    const size_t coefficient_count,
    const uint64_t point_seed,
    uint32_t *const points,
    uint32_t *const targets
)
{
    intmod_status_t status;
    size_t index;

    if ((coefficients == NULL) || (points == NULL) || (targets == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (coefficient_count == (size_t)0) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    status = intmod_author_generate_points(point_seed, points, coefficient_count);
    if (status != INTMOD_OK) {
        return status;
    }

    for (index = 0; index < coefficient_count; ++index) {
        targets[index] = intmod_field_evaluate(
            coefficients,
            coefficient_count,
            points[index]
        );
    }

    return INTMOD_OK;
}

intmod_status_t intmod_author_interpolate(
    const uint32_t *const points,
    const uint32_t *const values,
    const size_t point_count,
    uint32_t *const coefficients
)
{
    uint32_t *matrix;
    size_t width;
    size_t row;

    if ((points == NULL) || (values == NULL) || (coefficients == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((point_count == (size_t)0) || (point_count > (size_t)UINT32_MAX)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    if (point_count > (SIZE_MAX / (point_count + (size_t)1))) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    width = point_count + (size_t)1;
    if ((point_count * width) > (SIZE_MAX / sizeof(*matrix))) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    matrix = calloc(point_count * width, sizeof(*matrix));
    if (matrix == NULL) {
        return INTMOD_ERROR_SYSTEM;
    }

    for (row = 0; row < point_count; ++row) {
        uint32_t power = UINT32_C(1);
        size_t column;

        for (column = 0; column < point_count; ++column) {
            matrix[(row * width) + column] = power;
            power = intmod_field_multiply(power, points[row]);
        }
        matrix[(row * width) + point_count] = values[row] % INTMOD_FIELD_PRIME;
    }

    for (row = 0; row < point_count; ++row) {
        size_t pivot = row;
        uint32_t inverse;
        intmod_status_t status;
        size_t column;
        size_t other_row;

        while (
            (pivot < point_count) &&
            (matrix[(pivot * width) + row] == UINT32_C(0))
        ) {
            ++pivot;
        }
        if (pivot == point_count) {
            free(matrix);
            return INTMOD_ERROR_INTEGRITY;
        }

        if (pivot != row) {
            for (column = 0; column < width; ++column) {
                const size_t left_index = (row * width) + column;
                const size_t right_index = (pivot * width) + column;
                const uint32_t temporary = matrix[left_index];

                matrix[left_index] = matrix[right_index];
                matrix[right_index] = temporary;
            }
        }

        status = intmod_field_inverse(matrix[(row * width) + row], &inverse);
        if (status != INTMOD_OK) {
            free(matrix);
            return status;
        }
        for (column = row; column < width; ++column) {
            const size_t index = (row * width) + column;
            matrix[index] = intmod_field_multiply(matrix[index], inverse);
        }

        for (other_row = 0; other_row < point_count; ++other_row) {
            uint32_t factor;

            if (other_row == row) {
                continue;
            }
            factor = matrix[(other_row * width) + row];
            if (factor == UINT32_C(0)) {
                continue;
            }

            for (column = row; column < width; ++column) {
                const size_t destination = (other_row * width) + column;
                const size_t source = (row * width) + column;
                matrix[destination] = intmod_field_subtract(
                    matrix[destination],
                    intmod_field_multiply(factor, matrix[source])
                );
            }
        }
    }

    for (row = 0; row < point_count; ++row) {
        coefficients[row] = matrix[(row * width) + point_count];
    }
    free(matrix);
    return INTMOD_OK;
}
