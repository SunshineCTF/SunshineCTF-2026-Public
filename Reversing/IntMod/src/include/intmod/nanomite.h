#ifndef INTMOD_NANOMITE_H
#define INTMOD_NANOMITE_H

#include "intmod/code_arena.h"
#include "intmod/common.h"
#include "intmod/op_ir.h"

typedef struct intmod_nanomite intmod_nanomite_t;

typedef enum {
    INTMOD_NANOMITE_NEXT_INSTRUCTION = 0,
    INTMOD_NANOMITE_OPERATION_COMPLETE
} intmod_nanomite_transition_kind_t;

typedef struct {
    intmod_nanomite_transition_kind_t kind;
    void *entry_point;
    uintptr_t resume_address;
} intmod_nanomite_transition_t;

/* Each advance retires the instruction that just single-stepped. A continued
 * operation returns the entry point of the next freshly materialized slot. */

intmod_status_t intmod_nanomite_create(
    intmod_code_arena_t *arena,
    intmod_nanomite_t **nanomite
);

void intmod_nanomite_destroy(intmod_nanomite_t *nanomite);

bool intmod_nanomite_supports(const intmod_ir_op_t *operation);

intmod_status_t intmod_nanomite_begin(
    intmod_nanomite_t *nanomite,
    const intmod_ir_op_t *operation,
    uintptr_t resume_address,
    void **entry_point
);

intmod_status_t intmod_nanomite_complete(
    intmod_nanomite_t *nanomite,
    uintptr_t *resume_address
);

intmod_status_t intmod_nanomite_advance(
    intmod_nanomite_t *nanomite,
    intmod_nanomite_transition_t *transition
);

intmod_status_t intmod_nanomite_cancel(
    intmod_nanomite_t *nanomite,
    uintptr_t *resume_address
);

bool intmod_nanomite_is_active(const intmod_nanomite_t *nanomite);
size_t intmod_nanomite_execution_count(const intmod_nanomite_t *nanomite);
size_t intmod_nanomite_active_instruction_count(
    const intmod_nanomite_t *nanomite
);

#endif
