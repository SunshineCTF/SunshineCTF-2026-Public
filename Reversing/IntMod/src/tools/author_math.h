#ifndef INTMOD_AUTHOR_MATH_H
#define INTMOD_AUTHOR_MATH_H

#include "intmod/arx.h"
#include "intmod/field.h"
#include "intmod/op_ir.h"

#define INTMOD_AUTHOR_POINT_SEED UINT64_C(0x494e544d4f445f31)

intmod_status_t intmod_author_arx_inverse(
    uint64_t state[INTMOD_VM_WORD_COUNT]
);

intmod_status_t intmod_author_program_inverse(
    const intmod_program_t *program,
    uint64_t state[INTMOD_VM_WORD_COUNT]
);

intmod_status_t intmod_author_unpad(
    const uint64_t state[INTMOD_VM_WORD_COUNT],
    uint8_t *output,
    size_t output_capacity,
    size_t *output_length
);

intmod_status_t intmod_author_generate_points(
    uint64_t seed,
    uint32_t *points,
    size_t point_count
);

intmod_status_t intmod_author_build_targets(
    const uint8_t *coefficients,
    size_t coefficient_count,
    uint64_t point_seed,
    uint32_t *points,
    uint32_t *targets
);

intmod_status_t intmod_author_interpolate(
    const uint32_t *points,
    const uint32_t *values,
    size_t point_count,
    uint32_t *coefficients
);

#endif
