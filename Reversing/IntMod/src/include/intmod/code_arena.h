#ifndef INTMOD_CODE_ARENA_H
#define INTMOD_CODE_ARENA_H

#include "intmod/common.h"
#include "intmod/x64_emitter.h"

typedef struct intmod_code_arena intmod_code_arena_t;
typedef struct intmod_code_slot intmod_code_slot_t;

#define INTMOD_CODE_SLOT_SIZE ((size_t)16)

typedef enum {
    INTMOD_CODE_SLOT_RETIRED = 0,
    INTMOD_CODE_SLOT_ARMED,
    INTMOD_CODE_SLOT_MATERIALIZED
} intmod_code_slot_state_t;

intmod_status_t intmod_code_arena_create(
    size_t slot_count,
    intmod_code_arena_t **arena
);

void intmod_code_arena_destroy(intmod_code_arena_t *arena);

intmod_status_t intmod_code_arena_get_slot(
    intmod_code_arena_t *arena,
    size_t index,
    intmod_code_slot_t **slot
);

intmod_status_t intmod_code_slot_arm(
    intmod_code_slot_t *slot,
    intmod_trap_kind_t trap
);

intmod_status_t intmod_code_slot_materialize(
    intmod_code_slot_t *slot,
    const intmod_x64_emission_t *emission
);

intmod_status_t intmod_code_slot_retire(intmod_code_slot_t *slot);

void *intmod_code_slot_entry(const intmod_code_slot_t *slot);

intmod_code_slot_state_t intmod_code_slot_state(
    const intmod_code_slot_t *slot
);

intmod_status_t intmod_code_slot_snapshot(
    const intmod_code_slot_t *slot,
    uint8_t *output,
    size_t output_length
);

#endif
