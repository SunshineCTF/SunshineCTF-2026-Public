#ifndef INTMOD_X64_EMITTER_H
#define INTMOD_X64_EMITTER_H

#include "intmod/common.h"
#include "intmod/op_ir.h"

#define INTMOD_X64_MAX_INSTRUCTION_LENGTH ((size_t)15)
#define INTMOD_X64_MAX_LOWERED_INSTRUCTIONS ((size_t)5)

typedef struct {
    uint8_t bytes[INTMOD_X64_MAX_INSTRUCTION_LENGTH];
    size_t length;
} intmod_x64_emission_t;

typedef struct {
    intmod_x64_emission_t instructions[INTMOD_X64_MAX_LOWERED_INSTRUCTIONS];
    size_t count;
    bool uses_scratch_register;
} intmod_x64_lowering_t;

/* A lowering may contain several instructions, but slots expose them one at a
 * time. intmod_x64_emit is the convenience path for one-instruction results. */

intmod_status_t intmod_x64_lower(
    const intmod_ir_op_t *operation,
    intmod_x64_lowering_t *lowering
);

intmod_status_t intmod_x64_emit(
    const intmod_ir_op_t *operation,
    intmod_x64_emission_t *emission
);

bool intmod_x64_supports(const intmod_ir_op_t *operation);

#endif
