#ifndef INTMOD_DESCRIPTOR_STORE_H
#define INTMOD_DESCRIPTOR_STORE_H

#include "intmod/common.h"
#include "intmod/descriptor_codec.h"
#include "intmod/op_ir.h"
#include "intmod/vm_state.h"

typedef struct intmod_descriptor_store intmod_descriptor_store_t;

#define INTMOD_DESCRIPTOR_IMAGE_VERSION UINT32_C(1)

typedef intmod_descriptor_blob_t intmod_encrypted_descriptor_t;

typedef struct {
    uint32_t version;
    const intmod_encrypted_descriptor_t *descriptors;
    size_t count;
    uint32_t entry_pc;
    uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT];
    uint64_t initial_cookie;
    intmod_trap_kind_t entry_trap;
} intmod_descriptor_image_t;

intmod_status_t intmod_descriptor_store_create(
    const intmod_descriptor_image_t *image,
    intmod_descriptor_store_t **store
);

void intmod_descriptor_store_destroy(intmod_descriptor_store_t *store);

size_t intmod_descriptor_store_count(
    const intmod_descriptor_store_t *store
);

intmod_status_t intmod_descriptor_store_initialize_control(
    const intmod_descriptor_store_t *store,
    intmod_control_state_t *control
);

intmod_status_t intmod_descriptor_store_decode(
    const intmod_descriptor_store_t *store,
    const intmod_control_state_t *control,
    intmod_decoded_op_t *operation
);

#endif
