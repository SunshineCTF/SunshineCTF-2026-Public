#include "author_math.h"
#include "intmod/program_builder.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int recover_input(const uint8_t input[INTMOD_FLAG_LENGTH])
{
    uint64_t transformed[INTMOD_VM_WORD_COUNT];
    uint64_t recovered_state[INTMOD_VM_WORD_COUNT];
    uint8_t transformed_bytes[INTMOD_PADDED_LENGTH];
    uint8_t recovered_coefficients[INTMOD_PADDED_LENGTH];
    uint8_t recovered_input[INTMOD_FLAG_LENGTH];
    uint32_t points[INTMOD_PADDED_LENGTH];
    uint32_t targets[INTMOD_PADDED_LENGTH];
    uint32_t coefficients[INTMOD_PADDED_LENGTH];
    intmod_program_t program;
    size_t recovered_length = (size_t)0;
    size_t index;
    intmod_status_t status;

    status = intmod_arx_pad_input(input, INTMOD_FLAG_LENGTH, transformed);
    if (status != INTMOD_OK) {
        return EXIT_FAILURE;
    }
    intmod_arx_apply(transformed);
    intmod_arx_words_to_bytes(transformed, transformed_bytes);

    status = intmod_author_build_targets(
        transformed_bytes,
        INTMOD_PADDED_LENGTH,
        INTMOD_AUTHOR_POINT_SEED,
        points,
        targets
    );
    if (status != INTMOD_OK) {
        return EXIT_FAILURE;
    }
    status = intmod_program_build_validator(points, targets, &program);
    if (status != INTMOD_OK) {
        return EXIT_FAILURE;
    }
    status = intmod_author_interpolate(
        points,
        targets,
        INTMOD_PADDED_LENGTH,
        coefficients
    );
    if (status != INTMOD_OK) {
        return EXIT_FAILURE;
    }

    for (index = 0; index < INTMOD_PADDED_LENGTH; ++index) {
        if (coefficients[index] > (uint32_t)UINT8_MAX) {
            return EXIT_FAILURE;
        }
        recovered_coefficients[index] = (uint8_t)coefficients[index];
    }
    intmod_arx_bytes_to_words(recovered_coefficients, recovered_state);

    status = intmod_author_program_inverse(&program, recovered_state);
    if (status != INTMOD_OK) {
        return EXIT_FAILURE;
    }
    status = intmod_author_unpad(
        recovered_state,
        recovered_input,
        sizeof(recovered_input),
        &recovered_length
    );
    if (status != INTMOD_OK) {
        return EXIT_FAILURE;
    }
    if (memcmp(input, recovered_input, recovered_length) != 0) {
        return EXIT_FAILURE;
    }

    (void)printf(
        "Recovered: %.*s\n",
        (int)recovered_length,
        (const char *)recovered_input
    );
    return EXIT_SUCCESS;
}

int main(const int argument_count, char *const arguments[])
{
    const size_t input_length =
        (argument_count == 2) ? strlen(arguments[1]) : (size_t)0;

    if (input_length != INTMOD_FLAG_LENGTH) {
        (void)fprintf(
            stderr,
            "usage: %s <exactly %zu bytes>\n",
            arguments[0],
            INTMOD_FLAG_LENGTH
        );
        return EXIT_FAILURE;
    }

    return recover_input((const uint8_t *)arguments[1]);
}
