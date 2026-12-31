#ifndef INTMOD_CONTROL_CHAIN_H
#define INTMOD_CONTROL_CHAIN_H

#include "intmod/common.h"
#include "intmod/vm_state.h"

void intmod_control_chain_initialize(
    intmod_control_state_t *control,
    uint32_t entry_pc,
    const uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT],
    uint64_t initial_cookie,
    intmod_trap_kind_t entry_trap
);

intmod_status_t intmod_control_chain_encode_successor(
    const intmod_control_state_t *control,
    intmod_trap_kind_t observed_trap,
    uint32_t next_pc,
    intmod_trap_kind_t next_trap,
    bool terminal,
    uint64_t key_contribution,
    size_t descriptor_count,
    uint32_t *encoded_successor
);

intmod_status_t intmod_control_chain_advance(
    intmod_control_state_t *control,
    intmod_trap_kind_t observed_trap,
    uint32_t encoded_successor,
    uint64_t key_contribution,
    size_t descriptor_count
);

#endif
