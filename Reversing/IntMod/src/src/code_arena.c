#include "intmod/code_arena.h"

#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

struct intmod_code_slot {
    struct intmod_code_arena *arena;
    uint8_t *address;
    size_t index;
    size_t generation;
    intmod_code_slot_state_t state;
};

struct intmod_code_arena {
    uint8_t *mapping;
    size_t mapping_size;
    size_t slot_count;
    intmod_code_slot_t *slots;
};

static intmod_status_t slot_commit(
    intmod_code_slot_t *const slot,
    const uint8_t *const prefix,
    const size_t prefix_length,
    const uint8_t filler,
    const intmod_code_slot_state_t next_state
)
{
    size_t index;

    if ((slot == NULL) || ((prefix == NULL) && (prefix_length != (size_t)0))) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (prefix_length > INTMOD_CODE_SLOT_SIZE) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    for (index = 0; index < INTMOD_CODE_SLOT_SIZE; ++index) {
        slot->address[index] = filler;
    }
    for (index = 0; index < prefix_length; ++index) {
        slot->address[index] = prefix[index];
    }
    __builtin___clear_cache(
        (char *)slot->address,
        (char *)(slot->address + INTMOD_CODE_SLOT_SIZE)
    );
    slot->state = next_state;
    ++slot->generation;
    return INTMOD_OK;
}

static intmod_status_t slot_write_retired(intmod_code_slot_t *const slot)
{
    uint8_t retired[INTMOD_CODE_SLOT_SIZE];
    size_t index;

    retired[0] = UINT8_C(0xcc);
    for (index = (size_t)1; index < INTMOD_CODE_SLOT_SIZE; ++index) {
        retired[index] = (uint8_t)(
            UINT8_C(0x5a) ^
            (uint8_t)index ^
            (uint8_t)slot->generation
        );
    }
    return slot_commit(
        slot,
        retired,
        INTMOD_CODE_SLOT_SIZE,
        UINT8_C(0xcc),
        INTMOD_CODE_SLOT_RETIRED
    );
}

intmod_status_t intmod_code_arena_create(
    const size_t slot_count,
    intmod_code_arena_t **const arena
)
{
    intmod_code_arena_t *created;
    long page_size_result;
    size_t page_size;
    size_t requested_size;
    size_t page_count;
    size_t index;

    if (arena == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((slot_count == (size_t)0) ||
        (slot_count > (SIZE_MAX / INTMOD_CODE_SLOT_SIZE))) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    page_size_result = sysconf(_SC_PAGESIZE);
    if (page_size_result <= 0L) {
        return INTMOD_ERROR_SYSTEM;
    }
    page_size = (size_t)page_size_result;
    requested_size = slot_count * INTMOD_CODE_SLOT_SIZE;
    if (requested_size > (SIZE_MAX - (page_size - (size_t)1))) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    page_count =
        (requested_size + page_size - (size_t)1) / page_size;

    created = calloc((size_t)1, sizeof(*created));
    if (created == NULL) {
        return INTMOD_ERROR_SYSTEM;
    }
    created->slots = calloc(slot_count, sizeof(*created->slots));
    if (created->slots == NULL) {
        free(created);
        return INTMOD_ERROR_SYSTEM;
    }
    created->mapping_size = page_count * page_size;
    created->mapping = mmap(
        NULL,
        created->mapping_size,
        PROT_READ | PROT_WRITE | PROT_EXEC,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );
    if (created->mapping == MAP_FAILED) {
        free(created->slots);
        free(created);
        return INTMOD_ERROR_SYSTEM;
    }
    created->slot_count = slot_count;

    for (index = 0; index < slot_count; ++index) {
        intmod_code_slot_t *const slot = &created->slots[index];

        slot->arena = created;
        slot->address = created->mapping + (index * INTMOD_CODE_SLOT_SIZE);
        slot->index = index;
        slot->state = INTMOD_CODE_SLOT_RETIRED;
        (void)slot_write_retired(slot);
    }

    *arena = created;
    return INTMOD_OK;
}

void intmod_code_arena_destroy(intmod_code_arena_t *const arena)
{
    if (arena == NULL) {
        return;
    }
    if (arena->mapping != NULL) {
        (void)munmap(arena->mapping, arena->mapping_size);
    }
    free(arena->slots);
    free(arena);
}

intmod_status_t intmod_code_arena_get_slot(
    intmod_code_arena_t *const arena,
    const size_t index,
    intmod_code_slot_t **const slot
)
{
    if ((arena == NULL) || (slot == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (index >= arena->slot_count) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    *slot = &arena->slots[index];
    return INTMOD_OK;
}

intmod_status_t intmod_code_slot_arm(
    intmod_code_slot_t *const slot,
    const intmod_trap_kind_t trap
)
{
    static const uint8_t breakpoint[] = {UINT8_C(0xcc)};
    static const uint8_t illegal[] = {UINT8_C(0x0f), UINT8_C(0x0b)};
    static const uint8_t divide_error[] = {
        UINT8_C(0x31), UINT8_C(0xc9),
        UINT8_C(0xb8), UINT8_C(0x01), UINT8_C(0x00), UINT8_C(0x00),
        UINT8_C(0x00), UINT8_C(0x31), UINT8_C(0xd2),
        UINT8_C(0xf7), UINT8_C(0xf1)
    };

    if (slot == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (slot->state != INTMOD_CODE_SLOT_RETIRED) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    switch (trap) {
    case INTMOD_TRAP_BREAKPOINT:
        return slot_commit(
            slot,
            breakpoint,
            INTMOD_ARRAY_LENGTH(breakpoint),
            UINT8_C(0x90),
            INTMOD_CODE_SLOT_ARMED
        );
    case INTMOD_TRAP_ILLEGAL_INSTRUCTION:
        return slot_commit(
            slot,
            illegal,
            INTMOD_ARRAY_LENGTH(illegal),
            UINT8_C(0x90),
            INTMOD_CODE_SLOT_ARMED
        );
    case INTMOD_TRAP_DIVIDE_ERROR:
        return slot_commit(
            slot,
            divide_error,
            INTMOD_ARRAY_LENGTH(divide_error),
            UINT8_C(0x90),
            INTMOD_CODE_SLOT_ARMED
        );
    case INTMOD_TRAP_COUNT:
    default:
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
}

intmod_status_t intmod_code_slot_materialize(
    intmod_code_slot_t *const slot,
    const intmod_x64_emission_t *const emission
)
{
    if ((slot == NULL) || (emission == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (slot->state != INTMOD_CODE_SLOT_ARMED) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    if ((emission->length == (size_t)0) ||
        (emission->length > INTMOD_X64_MAX_INSTRUCTION_LENGTH) ||
        (emission->length > INTMOD_CODE_SLOT_SIZE)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    return slot_commit(
        slot,
        emission->bytes,
        emission->length,
        UINT8_C(0x90),
        INTMOD_CODE_SLOT_MATERIALIZED
    );
}

intmod_status_t intmod_code_slot_retire(intmod_code_slot_t *const slot)
{
    if (slot == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (slot->state == INTMOD_CODE_SLOT_RETIRED) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    return slot_write_retired(slot);
}

void *intmod_code_slot_entry(const intmod_code_slot_t *const slot)
{
    if (slot == NULL) {
        return NULL;
    }
    return slot->address;
}

intmod_code_slot_state_t intmod_code_slot_state(
    const intmod_code_slot_t *const slot
)
{
    if (slot == NULL) {
        return INTMOD_CODE_SLOT_RETIRED;
    }
    return slot->state;
}

intmod_status_t intmod_code_slot_snapshot(
    const intmod_code_slot_t *const slot,
    uint8_t *const output,
    const size_t output_length
)
{
    size_t index;

    if ((slot == NULL) || (output == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (output_length < INTMOD_CODE_SLOT_SIZE) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    for (index = 0; index < INTMOD_CODE_SLOT_SIZE; ++index) {
        output[index] = slot->address[index];
    }
    return INTMOD_OK;
}

