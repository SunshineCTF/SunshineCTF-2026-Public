#ifndef INTMOD_DESCRIPTOR_PACK_H
#define INTMOD_DESCRIPTOR_PACK_H

#include "intmod/descriptor_store.h"
#include "intmod/op_ir.h"

typedef enum {
    INTMOD_DESCRIPTOR_BACKENDS_EMULATED = 0,
    INTMOD_DESCRIPTOR_BACKENDS_MIXED
} intmod_descriptor_backend_mode_t;

typedef enum {
    INTMOD_DESCRIPTOR_VARIANTS_BASELINE = 0,
    INTMOD_DESCRIPTOR_VARIANTS_GENERATED
} intmod_descriptor_variant_mode_t;

typedef struct {
    uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT];
    uint64_t initial_cookie;
    intmod_descriptor_backend_mode_t backend_mode;
    intmod_descriptor_variant_mode_t variant_mode;
    uint64_t generation_seed;
    size_t decoy_count;
    size_t mba_variant_budget;
} intmod_descriptor_pack_options_t;

typedef struct {
    intmod_encrypted_descriptor_t descriptors[INTMOD_PROGRAM_MAX_OPERATIONS];
    intmod_descriptor_image_t image;
    intmod_control_state_t final_control;
    intmod_control_state_t decoy_initial_control;
    intmod_control_state_t decoy_final_control;
    uint32_t reachable_pcs[INTMOD_PROGRAM_MAX_OPERATIONS];
    uint32_t decoy_pcs[INTMOD_PROGRAM_MAX_OPERATIONS];
    size_t reachable_count;
    size_t decoy_count;
    size_t mba_variant_count;
} intmod_packed_program_t;

void intmod_descriptor_pack_options_default(
    intmod_descriptor_pack_options_t *options
);

intmod_status_t intmod_descriptor_pack_program(
    const intmod_program_t *program,
    const intmod_descriptor_pack_options_t *options,
    intmod_packed_program_t *packed
);

#endif
