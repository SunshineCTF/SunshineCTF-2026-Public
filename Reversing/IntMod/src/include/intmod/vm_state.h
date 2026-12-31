#ifndef INTMOD_VM_STATE_H
#define INTMOD_VM_STATE_H

#include "intmod/common.h"

#define INTMOD_VM_WORD_COUNT ((size_t)5)
#define INTMOD_VM_SCRATCH_COUNT ((size_t)3)
#define INTMOD_CONTROL_KEY_WORD_COUNT ((size_t)4)

typedef struct {
    uint64_t words[INTMOD_VM_WORD_COUNT];
    uint64_t scratch[INTMOD_VM_SCRATCH_COUNT];
    uint64_t field_accumulator;
    uint64_t mismatch;
} intmod_data_state_t;

typedef struct {
    uint32_t logical_pc;
    uint32_t descriptor_key[INTMOD_CONTROL_KEY_WORD_COUNT];
    uint64_t transition_cookie;
    size_t active_slot;
    intmod_trap_kind_t expected_trap;
} intmod_control_state_t;

typedef struct {
    intmod_data_state_t data;
    intmod_control_state_t control;
} intmod_vm_state_t;

void intmod_vm_state_reset(
    intmod_vm_state_t *state,
    uint32_t entry_pc,
    uint64_t initial_cookie
);

#endif

