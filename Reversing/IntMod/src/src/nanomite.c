#include "intmod/nanomite.h"

#include "intmod/x64_emitter.h"

#include <stdlib.h>
#include <string.h>

struct intmod_nanomite {
    intmod_code_arena_t *arena;
    intmod_code_slot_t *slot;
    intmod_x64_lowering_t lowering;
    uintptr_t resume_address;
    size_t execution_count;
    size_t instruction_index;
    bool active;
};

static intmod_status_t materialize_instruction(
    intmod_nanomite_t *const nanomite,
    const size_t instruction_index
)
{
    intmod_status_t status;

    if ((nanomite == NULL) ||
        (instruction_index >= nanomite->lowering.count)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    status = intmod_code_slot_arm(
        nanomite->slot,
        INTMOD_TRAP_BREAKPOINT
    );
    if (status != INTMOD_OK) {
        return status;
    }
    status = intmod_code_slot_materialize(
        nanomite->slot,
        &nanomite->lowering.instructions[instruction_index]
    );
    if (status != INTMOD_OK) {
        (void)intmod_code_slot_retire(nanomite->slot);
        return status;
    }
    return INTMOD_OK;
}

static void reset_active_operation(intmod_nanomite_t *const nanomite)
{
    (void)memset(&nanomite->lowering, 0, sizeof(nanomite->lowering));
    nanomite->resume_address = (uintptr_t)0;
    nanomite->instruction_index = (size_t)0;
    nanomite->active = false;
}

intmod_status_t intmod_nanomite_create(
    intmod_code_arena_t *const arena,
    intmod_nanomite_t **const nanomite
)
{
    intmod_nanomite_t *created;
    intmod_status_t status;

    if ((arena == NULL) || (nanomite == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }

    created = calloc((size_t)1, sizeof(*created));
    if (created == NULL) {
        return INTMOD_ERROR_SYSTEM;
    }
    status = intmod_code_arena_get_slot(arena, (size_t)0, &created->slot);
    if (status != INTMOD_OK) {
        free(created);
        return status;
    }
    created->arena = arena;
    *nanomite = created;
    return INTMOD_OK;
}

void intmod_nanomite_destroy(intmod_nanomite_t *const nanomite)
{
    if (nanomite == NULL) {
        return;
    }
    if (nanomite->active) {
        (void)intmod_code_slot_retire(nanomite->slot);
    }
    free(nanomite);
}

bool intmod_nanomite_supports(const intmod_ir_op_t *const operation)
{
    return intmod_x64_supports(operation);
}

intmod_status_t intmod_nanomite_begin(
    intmod_nanomite_t *const nanomite,
    const intmod_ir_op_t *const operation,
    const uintptr_t resume_address,
    void **const entry_point
)
{
    intmod_status_t status;

    if ((nanomite == NULL) || (operation == NULL) || (entry_point == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (nanomite->active) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    status = intmod_x64_lower(operation, &nanomite->lowering);
    if (status != INTMOD_OK) {
        return status;
    }
    nanomite->instruction_index = (size_t)0;
    status = materialize_instruction(nanomite, nanomite->instruction_index);
    if (status != INTMOD_OK) {
        (void)memset(&nanomite->lowering, 0, sizeof(nanomite->lowering));
        return status;
    }

    nanomite->resume_address = resume_address;
    nanomite->active = true;
    *entry_point = intmod_code_slot_entry(nanomite->slot);
    return INTMOD_OK;
}

intmod_status_t intmod_nanomite_complete(
    intmod_nanomite_t *const nanomite,
    uintptr_t *const resume_address
)
{
    intmod_nanomite_transition_t transition;
    intmod_status_t status;

    if ((nanomite == NULL) || (resume_address == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (!nanomite->active) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    if ((nanomite->instruction_index + (size_t)1) !=
        nanomite->lowering.count) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    status = intmod_nanomite_advance(nanomite, &transition);
    if (status != INTMOD_OK) {
        return status;
    }
    if (transition.kind != INTMOD_NANOMITE_OPERATION_COMPLETE) {
        return INTMOD_ERROR_INTEGRITY;
    }
    *resume_address = transition.resume_address;
    return INTMOD_OK;
}

intmod_status_t intmod_nanomite_advance(
    intmod_nanomite_t *const nanomite,
    intmod_nanomite_transition_t *const transition
)
{
    intmod_status_t status;

    if ((nanomite == NULL) || (transition == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (!nanomite->active) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    transition->kind = INTMOD_NANOMITE_OPERATION_COMPLETE;
    transition->entry_point = NULL;
    transition->resume_address = nanomite->resume_address;

    status = intmod_code_slot_retire(nanomite->slot);
    if (status != INTMOD_OK) {
        return status;
    }

    ++nanomite->instruction_index;
    if (nanomite->instruction_index < nanomite->lowering.count) {
        status = materialize_instruction(
            nanomite,
            nanomite->instruction_index
        );
        if (status != INTMOD_OK) {
            return status;
        }
        transition->kind = INTMOD_NANOMITE_NEXT_INSTRUCTION;
        transition->entry_point = intmod_code_slot_entry(nanomite->slot);
        transition->resume_address = (uintptr_t)0;
        return INTMOD_OK;
    }

    ++nanomite->execution_count;
    reset_active_operation(nanomite);
    return INTMOD_OK;
}

intmod_status_t intmod_nanomite_cancel(
    intmod_nanomite_t *const nanomite,
    uintptr_t *const resume_address
)
{
    intmod_status_t status = INTMOD_OK;

    if ((nanomite == NULL) || (resume_address == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (!nanomite->active) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    *resume_address = nanomite->resume_address;
    if (intmod_code_slot_state(nanomite->slot) != INTMOD_CODE_SLOT_RETIRED) {
        status = intmod_code_slot_retire(nanomite->slot);
    }
    reset_active_operation(nanomite);
    return status;
}

bool intmod_nanomite_is_active(const intmod_nanomite_t *const nanomite)
{
    return (nanomite != NULL) && nanomite->active;
}

size_t intmod_nanomite_execution_count(
    const intmod_nanomite_t *const nanomite
)
{
    if (nanomite == NULL) {
        return (size_t)0;
    }
    return nanomite->execution_count;
}

size_t intmod_nanomite_active_instruction_count(
    const intmod_nanomite_t *const nanomite
)
{
    if ((nanomite == NULL) || !nanomite->active) {
        return (size_t)0;
    }
    return nanomite->lowering.count;
}
