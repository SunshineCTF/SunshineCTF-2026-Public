#include "intmod/descriptor_store.h"

#include "intmod/control_chain.h"

#include <stdlib.h>
#include <string.h>

struct intmod_descriptor_store {
    const intmod_encrypted_descriptor_t *descriptors;
    size_t count;
    uint32_t entry_pc;
    uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT];
    uint64_t initial_cookie;
    intmod_trap_kind_t entry_trap;
};

intmod_status_t intmod_descriptor_store_create(
    const intmod_descriptor_image_t *const image,
    intmod_descriptor_store_t **const store
)
{
    intmod_descriptor_store_t *created;

    if ((image == NULL) || (store == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    *store = NULL;
    if ((image->version != INTMOD_DESCRIPTOR_IMAGE_VERSION) ||
        (image->descriptors == NULL) ||
        (image->count == (size_t)0) ||
        (image->count > INTMOD_PROGRAM_MAX_OPERATIONS) ||
        ((size_t)image->entry_pc >= image->count) ||
        (image->entry_trap >= INTMOD_TRAP_COUNT)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    created = malloc(sizeof(*created));
    if (created == NULL) {
        return INTMOD_ERROR_SYSTEM;
    }
    created->descriptors = image->descriptors;
    created->count = image->count;
    created->entry_pc = image->entry_pc;
    (void)memcpy(
        created->initial_key,
        image->initial_key,
        sizeof(created->initial_key)
    );
    created->initial_cookie = image->initial_cookie;
    created->entry_trap = image->entry_trap;
    *store = created;
    return INTMOD_OK;
}

void intmod_descriptor_store_destroy(intmod_descriptor_store_t *const store)
{
    free(store);
}

size_t intmod_descriptor_store_count(
    const intmod_descriptor_store_t *const store
)
{
    if (store == NULL) {
        return (size_t)0;
    }
    return store->count;
}

intmod_status_t intmod_descriptor_store_initialize_control(
    const intmod_descriptor_store_t *const store,
    intmod_control_state_t *const control
)
{
    if ((store == NULL) || (control == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }

    intmod_control_chain_initialize(
        control,
        store->entry_pc,
        store->initial_key,
        store->initial_cookie,
        store->entry_trap
    );
    return INTMOD_OK;
}

intmod_status_t intmod_descriptor_store_decode(
    const intmod_descriptor_store_t *const store,
    const intmod_control_state_t *const control,
    intmod_decoded_op_t *const operation
)
{
    if ((store == NULL) || (control == NULL) || (operation == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((size_t)control->logical_pc >= store->count) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    return intmod_descriptor_codec_decode(
        &store->descriptors[control->logical_pc],
        control,
        operation
    );
}
