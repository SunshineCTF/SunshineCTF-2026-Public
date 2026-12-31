#ifndef INTMOD_PROGRAM_BUILDER_H
#define INTMOD_PROGRAM_BUILDER_H

#include "intmod/arx.h"
#include "intmod/field.h"
#include "intmod/op_ir.h"

#define INTMOD_ARX_OPERATIONS_PER_ROUND ((size_t)5)
#define INTMOD_ARX_OPERATION_COUNT \
    (INTMOD_ARX_ROUND_COUNT * INTMOD_ARX_OPERATIONS_PER_ROUND)
#define INTMOD_VALIDATOR_OPERATION_COUNT \
    (INTMOD_ARX_OPERATION_COUNT + (INTMOD_PADDED_LENGTH * (size_t)2) + (size_t)1)

intmod_status_t intmod_program_build_validator(
    const uint32_t points[INTMOD_PADDED_LENGTH],
    const uint32_t targets[INTMOD_PADDED_LENGTH],
    intmod_program_t *program
);

#endif

