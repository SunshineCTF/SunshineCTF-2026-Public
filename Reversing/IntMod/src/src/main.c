#include "intmod/code_arena.h"
#include "intmod/common.h"
#include "intmod/descriptor_store.h"
#include "intmod/interpreter.h"
#include "intmod/nanomite.h"
#include "intmod/signal_vm.h"
#include "intmod/vm_state.h"
#include "descriptors.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t bytes[INTMOD_FLAG_LENGTH];
    bool exact_length;
} candidate_line_t;

static intmod_status_t read_candidate(candidate_line_t *const candidate)
{
    size_t length = (size_t)0;
    bool too_long = false;
    int character;

    if (candidate == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    (void)memset(candidate, 0, sizeof(*candidate));
    while (((character = fgetc(stdin)) != EOF) && (character != '\n')) {
        if (length < INTMOD_FLAG_LENGTH) {
            candidate->bytes[length] = (uint8_t)(unsigned int)character;
            ++length;
        } else {
            too_long = true;
        }
    }
    if (ferror(stdin) != 0) {
        return INTMOD_ERROR_SYSTEM;
    }
    candidate->exact_length = !too_long && (length == INTMOD_FLAG_LENGTH);
    return INTMOD_OK;
}

static intmod_status_t execute_validator(
    const candidate_line_t *const candidate,
    bool *const accepted
)
{
    intmod_vm_state_t state;
    intmod_descriptor_store_t *descriptor_store = NULL;
    intmod_code_arena_t *arena = NULL;
    intmod_nanomite_t *nanomite = NULL;
    intmod_signal_vm_t *signal_vm = NULL;
    intmod_signal_vm_config_t config;
    intmod_status_t status;
    bool installed = false;

    if ((candidate == NULL) || (accepted == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    *accepted = false;
    intmod_vm_state_reset(&state, UINT32_C(0), UINT64_C(0));
    status = intmod_interpreter_load_candidate(
        &state,
        candidate->bytes,
        INTMOD_FLAG_LENGTH
    );
    if (status != INTMOD_OK) {
        return status;
    }
    state.data.mismatch = candidate->exact_length ? UINT64_C(0) : UINT64_C(1);

    status = intmod_descriptor_store_create(
        &intmod_generated_descriptor_image,
        &descriptor_store
    );
    if (status != INTMOD_OK) {
        goto cleanup;
    }
    status = intmod_code_arena_create((size_t)1, &arena);
    if (status != INTMOD_OK) {
        goto cleanup;
    }
    status = intmod_nanomite_create(arena, &nanomite);
    if (status != INTMOD_OK) {
        goto cleanup;
    }
    config.state = &state;
    config.descriptor_store = descriptor_store;
    status = intmod_signal_vm_create(&config, &signal_vm);
    if (status != INTMOD_OK) {
        goto cleanup;
    }
    status = intmod_signal_vm_enable_mixed_execution(signal_vm, nanomite);
    if (status != INTMOD_OK) {
        goto cleanup;
    }
    status = intmod_signal_vm_install(signal_vm);
    if (status != INTMOD_OK) {
        goto cleanup;
    }
    installed = true;
    status = intmod_signal_vm_run(signal_vm);
    if (status == INTMOD_OK) {
        *accepted = intmod_interpreter_accepted(&state);
        INTMOD_TRACEF(
            "[trace] validator: descriptors=%zu native=%zu emulated=%zu "
            "single_steps=%zu mismatch=%llu\n",
            intmod_descriptor_store_count(descriptor_store),
            intmod_signal_vm_native_operation_count(signal_vm),
            intmod_signal_vm_emulated_operation_count(signal_vm),
            intmod_signal_vm_native_trace_count(signal_vm),
            (unsigned long long)state.data.mismatch
        );
    }

cleanup:
    if (installed) {
        const intmod_status_t uninstall_status =
            intmod_signal_vm_uninstall(signal_vm);

        if ((status == INTMOD_OK) && (uninstall_status != INTMOD_OK)) {
            status = uninstall_status;
        }
    }
    intmod_signal_vm_destroy(signal_vm);
    intmod_nanomite_destroy(nanomite);
    intmod_code_arena_destroy(arena);
    intmod_descriptor_store_destroy(descriptor_store);
    return status;
}

int main(void)
{
    candidate_line_t candidate;
    bool accepted = false;
    intmod_status_t status = read_candidate(&candidate);

    if (status == INTMOD_OK) {
        status = execute_validator(&candidate, &accepted);
    }
    (void)memset(candidate.bytes, 0, sizeof(candidate.bytes));
    if (status != INTMOD_OK) {
        (void)fprintf(
            stderr,
            "validator failed: %s\n",
            intmod_status_string(status)
        );
        return EXIT_FAILURE;
    }

    (void)puts(accepted ? "Correct" : "Nope");
    return EXIT_SUCCESS;
}
