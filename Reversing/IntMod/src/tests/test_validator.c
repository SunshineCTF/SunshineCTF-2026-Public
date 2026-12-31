#include "intmod/code_arena.h"
#include "intmod/control_chain.h"
#include "intmod/descriptor_store.h"
#include "intmod/interpreter.h"
#include "intmod/nanomite.h"
#include "intmod/program_builder.h"
#include "intmod/signal_vm.h"
#include "intmod/vm_state.h"
#include "intmod/x64_emitter.h"
#include "descriptors.h"
#include "test_cases.h"
#include "test_fixture.h"
#include "test_support.h"

#include <string.h>

static bool contains_bytes(
    const uint8_t *const haystack,
    const size_t haystack_length,
    const uint8_t *const needle,
    const size_t needle_length
)
{
    size_t offset;

    if ((needle_length == (size_t)0) || (needle_length > haystack_length)) {
        return false;
    }
    for (offset = (size_t)0;
         offset <= (haystack_length - needle_length);
         ++offset) {
        if (memcmp(&haystack[offset], needle, needle_length) == 0) {
            return true;
        }
    }
    return false;
}

typedef struct {
    size_t reachable_operations;
    size_t native_operations;
    size_t emulated_operations;
    size_t native_instructions;
    size_t alternate_variants;
    size_t mba_variants;
    size_t traps[INTMOD_TRAP_COUNT];
    bool observed_gap;
    intmod_control_state_t final_control;
} generated_profile_t;

static intmod_status_t profile_generated_trace(
    const intmod_descriptor_store_t *const store,
    generated_profile_t *const profile
)
{
    intmod_control_state_t control;
    intmod_status_t status;

    if ((store == NULL) || (profile == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    (void)memset(profile, 0, sizeof(*profile));
    status = intmod_descriptor_store_initialize_control(store, &control);
    if (status != INTMOD_OK) {
        return status;
    }

    while ((size_t)control.logical_pc < intmod_descriptor_store_count(store)) {
        intmod_decoded_op_t descriptor;

        if (profile->reachable_operations >= INTMOD_PROGRAM_MAX_OPERATIONS) {
            return INTMOD_ERROR_OUT_OF_RANGE;
        }
        if (control.logical_pc != (uint32_t)profile->reachable_operations) {
            profile->observed_gap = true;
        }
        status = intmod_descriptor_store_decode(store, &control, &descriptor);
        if (status != INTMOD_OK) {
            return status;
        }
        ++profile->traps[descriptor.trap];
        if (descriptor.backend == INTMOD_BACKEND_NATIVE) {
            intmod_x64_lowering_t lowering;

            status = intmod_x64_lower(&descriptor.semantic, &lowering);
            if (status != INTMOD_OK) {
                return status;
            }
            ++profile->native_operations;
            profile->native_instructions += lowering.count;
            if (descriptor.semantic.auxiliary ==
                (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE) {
                ++profile->alternate_variants;
            } else if (descriptor.semantic.auxiliary ==
                (uint8_t)INTMOD_ARX_VARIANT_MBA) {
                ++profile->mba_variants;
            }
        } else if (descriptor.backend == INTMOD_BACKEND_EMULATED) {
            ++profile->emulated_operations;
        } else {
            return INTMOD_ERROR_INTEGRITY;
        }
        ++profile->reachable_operations;
        status = intmod_control_chain_advance(
            &control,
            descriptor.trap,
            descriptor.encoded_successor,
            descriptor.key_contribution,
            intmod_descriptor_store_count(store)
        );
        if (status != INTMOD_OK) {
            return status;
        }
    }
    profile->final_control = control;
    return INTMOD_OK;
}

void intmod_test_validator(void)
{
    intmod_descriptor_store_t *store = NULL;
    intmod_code_arena_t *arena = NULL;
    intmod_nanomite_t *nanomite = NULL;
    intmod_signal_vm_t *signal_vm = NULL;
    intmod_vm_state_t state;
    intmod_control_state_t accepted_control;
    intmod_signal_vm_config_t config;
    generated_profile_t profile;
    size_t trial;

    INTMOD_TEST_CHECK(
        INTMOD_GENERATED_REACHABLE_COUNT ==
        INTMOD_VALIDATOR_OPERATION_COUNT
    );
    INTMOD_TEST_CHECK(INTMOD_GENERATED_DECOY_COUNT == (size_t)32);
    INTMOD_TEST_CHECK(INTMOD_GENERATED_MBA_VARIANT_COUNT == (size_t)3);
    INTMOD_TEST_CHECK(
        intmod_generated_descriptor_image.count ==
        (INTMOD_GENERATED_REACHABLE_COUNT + INTMOD_GENERATED_DECOY_COUNT)
    );
    INTMOD_TEST_CHECK(
        !contains_bytes(
            (const uint8_t *)intmod_generated_descriptors,
            sizeof(intmod_generated_descriptors),
            intmod_test_expected_flag,
            INTMOD_FLAG_LENGTH
        )
    );
    INTMOD_TEST_CHECK(
        intmod_descriptor_store_create(
            &intmod_generated_descriptor_image,
            &store
        ) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }
    INTMOD_TEST_CHECK(profile_generated_trace(store, &profile) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        profile.reachable_operations == INTMOD_GENERATED_REACHABLE_COUNT
    );
    INTMOD_TEST_CHECK(profile.native_operations == (size_t)45);
    INTMOD_TEST_CHECK(profile.emulated_operations == (size_t)126);
    INTMOD_TEST_CHECK(profile.native_instructions == (size_t)79);
    INTMOD_TEST_CHECK(profile.alternate_variants > (size_t)0);
    INTMOD_TEST_CHECK(
        profile.mba_variants == INTMOD_GENERATED_MBA_VARIANT_COUNT
    );
    INTMOD_TEST_CHECK(profile.observed_gap);
    INTMOD_TEST_CHECK(
        profile.reachable_operations + profile.native_instructions ==
        (size_t)250
    );
    for (trial = (size_t)0;
         trial < (size_t)INTMOD_TRAP_COUNT;
         ++trial) {
        INTMOD_TEST_CHECK(profile.traps[trial] > (size_t)0);
    }
    INTMOD_TEST_CHECK(intmod_code_arena_create((size_t)1, &arena) == INTMOD_OK);
    if (arena == NULL) {
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(intmod_nanomite_create(arena, &nanomite) == INTMOD_OK);
    if (nanomite == NULL) {
        intmod_code_arena_destroy(arena);
        intmod_descriptor_store_destroy(store);
        return;
    }

    intmod_vm_state_reset(&state, UINT32_C(0), UINT64_C(0));
    config.state = &state;
    config.descriptor_store = store;
    INTMOD_TEST_CHECK(intmod_signal_vm_create(&config, &signal_vm) == INTMOD_OK);
    if (signal_vm == NULL) {
        intmod_nanomite_destroy(nanomite);
        intmod_code_arena_destroy(arena);
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(
        intmod_signal_vm_enable_mixed_execution(signal_vm, nanomite) ==
        INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_signal_vm_install(signal_vm) == INTMOD_OK);

    (void)memset(&accepted_control, 0, sizeof(accepted_control));
    for (trial = (size_t)0; trial <= INTMOD_FLAG_LENGTH; ++trial) {
        uint8_t candidate[INTMOD_FLAG_LENGTH];
        size_t events_before[INTMOD_TRAP_COUNT];
        size_t native_before;
        size_t emulated_before;
        size_t single_steps_before;
        size_t trap;

        (void)memcpy(candidate, intmod_test_expected_flag, sizeof(candidate));
        if (trial != (size_t)0) {
            candidate[trial - (size_t)1] ^= UINT8_C(0x5a);
        }
        intmod_vm_state_reset(&state, UINT32_C(0), UINT64_C(0));
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &state,
                candidate,
                sizeof(candidate)
            ) == INTMOD_OK
        );

        native_before = intmod_signal_vm_native_operation_count(signal_vm);
        emulated_before = intmod_signal_vm_emulated_operation_count(signal_vm);
        single_steps_before = intmod_signal_vm_native_trace_count(signal_vm);
        for (trap = (size_t)0;
             trap < (size_t)INTMOD_TRAP_COUNT;
             ++trap) {
            events_before[trap] = intmod_signal_vm_event_count(
                signal_vm,
                (intmod_trap_kind_t)trap
            );
        }

        INTMOD_TEST_CHECK(intmod_signal_vm_run(signal_vm) == INTMOD_OK);
        INTMOD_TEST_CHECK(
            intmod_interpreter_accepted(&state) == (trial == (size_t)0)
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_native_operation_count(signal_vm) - native_before ==
            profile.native_operations
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_emulated_operation_count(signal_vm) -
                emulated_before == profile.emulated_operations
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_native_trace_count(signal_vm) -
                single_steps_before == profile.native_instructions
        );
        for (trap = (size_t)0;
             trap < (size_t)INTMOD_TRAP_COUNT;
             ++trap) {
            INTMOD_TEST_CHECK(
                intmod_signal_vm_event_count(
                    signal_vm,
                    (intmod_trap_kind_t)trap
                ) - events_before[trap] == profile.traps[trap]
            );
        }
        if (trial == (size_t)0) {
            accepted_control = state.control;
            INTMOD_TEST_CHECK(
                memcmp(
                    &accepted_control,
                    &profile.final_control,
                    sizeof(accepted_control)
                ) == 0
            );
        } else {
            INTMOD_TEST_CHECK(
                memcmp(
                    &state.control,
                    &accepted_control,
                    sizeof(accepted_control)
                ) == 0
            );
        }
    }
    INTMOD_TEST_CHECK(intmod_signal_vm_used_alternate_stack(signal_vm));
    INTMOD_TEST_CHECK(intmod_signal_vm_uninstall(signal_vm) == INTMOD_OK);
    intmod_signal_vm_destroy(signal_vm);
    intmod_nanomite_destroy(nanomite);
    intmod_code_arena_destroy(arena);
    intmod_descriptor_store_destroy(store);
}
