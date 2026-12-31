#include "intmod/backend_policy.h"
#include "intmod/code_arena.h"
#include "intmod/descriptor_pack.h"
#include "intmod/descriptor_store.h"
#include "intmod/field.h"
#include "intmod/interpreter.h"
#include "intmod/nanomite.h"
#include "intmod/op_ir.h"
#include "intmod/program_builder.h"
#include "intmod/signal_vm.h"
#include "intmod/x64_emitter.h"
#include "test_cases.h"
#include "test_fixture.h"
#include "test_support.h"

#include <signal.h>
#include <string.h>

static intmod_status_t pack_signal_program(
    const intmod_program_t *const program,
    const intmod_descriptor_backend_mode_t backend_mode,
    intmod_packed_program_t *const packed,
    intmod_descriptor_store_t **const store
)
{
    intmod_descriptor_pack_options_t options;
    intmod_status_t status;

    intmod_descriptor_pack_options_default(&options);
    options.backend_mode = backend_mode;
    status = intmod_descriptor_pack_program(program, &options, packed);
    if (status != INTMOD_OK) {
        return status;
    }
    return intmod_descriptor_store_create(&packed->image, store);
}

static intmod_status_t build_signal_test_program(intmod_program_t *const program)
{
    static const intmod_ir_op_t operations[] = {
        {INTMOD_OP_ADD_ROL, 0U, 1U, 0U, 7U, UINT64_C(0)},
        {INTMOD_OP_XOR_ROL, 2U, 0U, 0U, 0U, UINT64_C(0)},
        {INTMOD_OP_MUL_ODD, 3U, 0U, 0U, 0U, UINT64_C(0x9e3779b185ebca87)},
        {INTMOD_OP_ROTATE, 4U, 0U, 0U, 19U, UINT64_C(0)},
        {INTMOD_OP_SWAP, 1U, 3U, 0U, 0U, UINT64_C(0)},
        {
            INTMOD_OP_FIELD_STEP, 0U, 0U, 0U, 0U,
            INTMOD_FIELD_STEP_IMMEDIATE(UINT32_C(31337), UINT32_C(777))
        },
        {INTMOD_OP_COMPARE_SHARE, 0U, 0U, 0U, 0U, UINT64_C(4242)},
        {INTMOD_OP_FINISH, 0U, 0U, 0U, 0U, UINT64_C(0)}
    };
    size_t index;

    intmod_program_reset(program);
    for (index = 0; index < INTMOD_ARRAY_LENGTH(operations); ++index) {
        const intmod_status_t status = intmod_program_append(
            program,
            &operations[index]
        );

        if (status != INTMOD_OK) {
            return status;
        }
    }
    return intmod_program_validate(program);
}

static intmod_status_t build_mixed_test_program(intmod_program_t *const program)
{
    uint32_t points[INTMOD_PADDED_LENGTH];
    uint32_t targets[INTMOD_PADDED_LENGTH];
    size_t index;

    for (index = (size_t)0; index < INTMOD_PADDED_LENGTH; ++index) {
        points[index] = (uint32_t)(index + (size_t)1);
        targets[index] = (uint32_t)(
            ((index + (size_t)11) * (size_t)193) %
            (size_t)INTMOD_FIELD_PRIME
        );
    }
    return intmod_program_build_validator(points, targets, program);
}

static bool data_states_equal(
    const intmod_data_state_t *const left,
    const intmod_data_state_t *const right
)
{
    return (memcmp(left->words, right->words, sizeof(left->words)) == 0) &&
        (memcmp(left->scratch, right->scratch, sizeof(left->scratch)) == 0) &&
        (left->field_accumulator == right->field_accumulator) &&
        (left->mismatch == right->mismatch);
}

static void test_signal_classification(void)
{
    intmod_trap_kind_t trap = INTMOD_TRAP_COUNT;

    INTMOD_TEST_CHECK(
        intmod_signal_vm_classify_signal(SIGTRAP, &trap) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(trap == INTMOD_TRAP_BREAKPOINT);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_classify_signal(SIGILL, &trap) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(trap == INTMOD_TRAP_ILLEGAL_INSTRUCTION);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_classify_signal(SIGFPE, &trap) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(trap == INTMOD_TRAP_DIVIDE_ERROR);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_classify_signal(SIGUSR1, &trap) ==
        INTMOD_ERROR_UNSUPPORTED
    );
    INTMOD_TEST_CHECK(
        intmod_signal_vm_classify_signal(SIGTRAP, NULL) ==
        INTMOD_ERROR_INVALID_ARGUMENT
    );
}

static void test_repeated_signal_execution(
    intmod_signal_vm_t *const signal_vm,
    intmod_vm_state_t *const signaled_state,
    const intmod_program_t *const program
)
{
    size_t trial;

    for (trial = 0; trial < (size_t)64; ++trial) {
        uint8_t candidate[INTMOD_FLAG_LENGTH];
        intmod_vm_state_t interpreted_state;
        size_t before[INTMOD_TRAP_COUNT];
        size_t trap_index;

        (void)memcpy(candidate, intmod_test_expected_flag, sizeof(candidate));
        candidate[trial % INTMOD_FLAG_LENGTH] ^= (uint8_t)((trial % 251U) + 1U);

        intmod_vm_state_reset(
            &interpreted_state,
            UINT32_C(0),
            UINT64_C(0x1111222233334444)
        );
        intmod_vm_state_reset(
            signaled_state,
            UINT32_C(0),
            UINT64_C(0x1111222233334444)
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &interpreted_state,
                candidate,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                signaled_state,
                candidate,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_run(&interpreted_state, program) == INTMOD_OK
        );

        for (trap_index = 0; trap_index < (size_t)INTMOD_TRAP_COUNT; ++trap_index) {
            before[trap_index] = intmod_signal_vm_event_count(
                signal_vm,
                (intmod_trap_kind_t)trap_index
            );
        }

        INTMOD_TEST_CHECK(intmod_signal_vm_run(signal_vm) == INTMOD_OK);
        INTMOD_TEST_CHECK(
            data_states_equal(&interpreted_state.data, &signaled_state->data)
        );
        INTMOD_TEST_CHECK(
            signaled_state->control.logical_pc == (uint32_t)program->count
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_event_count(
                signal_vm,
                INTMOD_TRAP_BREAKPOINT
            ) - before[INTMOD_TRAP_BREAKPOINT] == (size_t)3
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_event_count(
                signal_vm,
                INTMOD_TRAP_ILLEGAL_INSTRUCTION
            ) - before[INTMOD_TRAP_ILLEGAL_INSTRUCTION] == (size_t)3
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_event_count(
                signal_vm,
                INTMOD_TRAP_DIVIDE_ERROR
            ) - before[INTMOD_TRAP_DIVIDE_ERROR] == (size_t)2
        );
    }
}

static void test_native_nanomite_execution(const intmod_program_t *const program)
{
    intmod_packed_program_t packed;
    intmod_descriptor_store_t *store = NULL;
    intmod_code_arena_t *arena = NULL;
    intmod_code_slot_t *slot = NULL;
    intmod_nanomite_t *nanomite = NULL;
    intmod_signal_vm_t *signal_vm = NULL;
    intmod_vm_state_t signaled_state;
    intmod_signal_vm_config_t config;
    size_t trial;
    uint8_t snapshot[INTMOD_CODE_SLOT_SIZE];

    intmod_vm_state_reset(&signaled_state, UINT32_C(0), UINT64_C(0));
    INTMOD_TEST_CHECK(
        pack_signal_program(
            program,
            INTMOD_DESCRIPTOR_BACKENDS_EMULATED,
            &packed,
            &store
        ) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }
    config.state = &signaled_state;
    config.descriptor_store = store;

    INTMOD_TEST_CHECK(intmod_code_arena_create((size_t)1, &arena) == INTMOD_OK);
    if (arena == NULL) {
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(
        intmod_code_arena_get_slot(arena, (size_t)0, &slot) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_nanomite_create(arena, &nanomite) == INTMOD_OK);
    if (nanomite == NULL) {
        intmod_code_arena_destroy(arena);
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(intmod_signal_vm_create(&config, &signal_vm) == INTMOD_OK);
    if (signal_vm == NULL) {
        intmod_nanomite_destroy(nanomite);
        intmod_code_arena_destroy(arena);
        intmod_descriptor_store_destroy(store);
        return;
    }

    INTMOD_TEST_CHECK(
        intmod_signal_vm_enable_native_operation(
            signal_vm,
            nanomite,
            (size_t)5
        ) == INTMOD_ERROR_UNSUPPORTED
    );
    INTMOD_TEST_CHECK(
        intmod_signal_vm_enable_native_operation(
            signal_vm,
            nanomite,
            (size_t)3
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_signal_vm_install(signal_vm) == INTMOD_OK);

    for (trial = 0; trial < (size_t)32; ++trial) {
        intmod_vm_state_t interpreted_state;
        uint8_t candidate[INTMOD_FLAG_LENGTH];

        (void)memcpy(candidate, intmod_test_expected_flag, sizeof(candidate));
        candidate[trial % INTMOD_FLAG_LENGTH] ^= (uint8_t)(trial + (size_t)1);

        intmod_vm_state_reset(&interpreted_state, UINT32_C(0), UINT64_C(0));
        intmod_vm_state_reset(&signaled_state, UINT32_C(0), UINT64_C(0));
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &interpreted_state,
                candidate,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &signaled_state,
                candidate,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_run(&interpreted_state, program) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(intmod_signal_vm_run(signal_vm) == INTMOD_OK);
        INTMOD_TEST_CHECK(
            data_states_equal(&interpreted_state.data, &signaled_state.data)
        );
        INTMOD_TEST_CHECK(!intmod_nanomite_is_active(nanomite));
        INTMOD_TEST_CHECK(
            intmod_code_slot_state(slot) == INTMOD_CODE_SLOT_RETIRED
        );
        INTMOD_TEST_CHECK(
            intmod_nanomite_execution_count(nanomite) == (trial + (size_t)1)
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_native_trace_count(signal_vm) ==
            (trial + (size_t)1)
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_native_operation_count(signal_vm) ==
            (trial + (size_t)1)
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_emulated_operation_count(signal_vm) ==
            ((trial + (size_t)1) * (program->count - (size_t)1))
        );
    }
    INTMOD_TEST_CHECK(
        intmod_code_slot_snapshot(slot, snapshot, sizeof(snapshot)) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(snapshot[0] == UINT8_C(0xcc));

    INTMOD_TEST_CHECK(intmod_signal_vm_uninstall(signal_vm) == INTMOD_OK);
    intmod_signal_vm_destroy(signal_vm);
    intmod_nanomite_destroy(nanomite);
    intmod_code_arena_destroy(arena);
    intmod_descriptor_store_destroy(store);
}

typedef struct {
    size_t native_operations;
    size_t emulated_operations;
    size_t native_instructions;
    size_t traps[INTMOD_TRAP_COUNT];
} mixed_expectations_t;

static intmod_status_t calculate_mixed_expectations(
    const intmod_program_t *const program,
    mixed_expectations_t *const expectations
)
{
    size_t index;

    if ((program == NULL) || (expectations == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    (void)memset(expectations, 0, sizeof(*expectations));

    for (index = (size_t)0; index < program->count; ++index) {
        const intmod_ir_op_t *const operation =
            intmod_program_operation(program, index);
        intmod_backend_t backend = INTMOD_BACKEND_COUNT;
        intmod_status_t status;

        if (operation == NULL) {
            return INTMOD_ERROR_INTEGRITY;
        }
        ++expectations->traps[index % (size_t)INTMOD_TRAP_COUNT];
        status = intmod_backend_policy_select(operation, index, &backend);
        if (status != INTMOD_OK) {
            return status;
        }
        if (backend == INTMOD_BACKEND_NATIVE) {
            intmod_x64_lowering_t lowering;

            status = intmod_x64_lower(operation, &lowering);
            if (status != INTMOD_OK) {
                return status;
            }
            ++expectations->native_operations;
            expectations->native_instructions += lowering.count;
        } else if (backend == INTMOD_BACKEND_EMULATED) {
            ++expectations->emulated_operations;
        } else {
            return INTMOD_ERROR_INTEGRITY;
        }
    }
    return INTMOD_OK;
}

static intmod_status_t validate_mixed_trace(
    const intmod_signal_vm_t *const signal_vm,
    const intmod_program_t *const program
)
{
    size_t cursor = (size_t)0;
    size_t logical_pc;

    if ((signal_vm == NULL) || (program == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (intmod_signal_vm_trace_overflowed(signal_vm)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    for (logical_pc = (size_t)0;
         logical_pc < program->count;
         ++logical_pc) {
        const intmod_ir_op_t *const operation =
            intmod_program_operation(program, logical_pc);
        intmod_signal_trace_event_t event;
        intmod_backend_t backend = INTMOD_BACKEND_COUNT;
        intmod_status_t status;

        if (operation == NULL) {
            return INTMOD_ERROR_INTEGRITY;
        }
        status = intmod_backend_policy_select(
            operation,
            logical_pc,
            &backend
        );
        if (status != INTMOD_OK) {
            return status;
        }
        status = intmod_signal_vm_trace_event(signal_vm, cursor, &event);
        if (status != INTMOD_OK) {
            return status;
        }
        if ((event.kind != INTMOD_SIGNAL_TRACE_LOGICAL_INTERRUPT) ||
            (event.logical_pc != (uint32_t)logical_pc) ||
            (event.trap != (intmod_trap_kind_t)(
                logical_pc % (size_t)INTMOD_TRAP_COUNT
            )) ||
            (event.backend != backend)) {
            return INTMOD_ERROR_INTEGRITY;
        }
        ++cursor;

        if (backend == INTMOD_BACKEND_NATIVE) {
            intmod_x64_lowering_t lowering;
            size_t instruction_index;

            status = intmod_x64_lower(operation, &lowering);
            if (status != INTMOD_OK) {
                return status;
            }
            for (instruction_index = (size_t)0;
                 instruction_index < lowering.count;
                 ++instruction_index) {
                status = intmod_signal_vm_trace_event(
                    signal_vm,
                    cursor,
                    &event
                );
                if (status != INTMOD_OK) {
                    return status;
                }
                if ((event.kind != INTMOD_SIGNAL_TRACE_NATIVE_SINGLE_STEP) ||
                    (event.logical_pc != (uint32_t)logical_pc) ||
                    (event.trap != INTMOD_TRAP_BREAKPOINT) ||
                    (event.backend != INTMOD_BACKEND_NATIVE)) {
                    return INTMOD_ERROR_INTEGRITY;
                }
                ++cursor;
            }
        }
    }

    if (cursor != intmod_signal_vm_trace_count(signal_vm)) {
        return INTMOD_ERROR_INTEGRITY;
    }
    return INTMOD_OK;
}

static void test_mixed_native_execution(void)
{
    intmod_program_t program;
    intmod_packed_program_t packed;
    intmod_descriptor_store_t *store = NULL;
    mixed_expectations_t expectations;
    intmod_code_arena_t *arena = NULL;
    intmod_code_slot_t *slot = NULL;
    intmod_nanomite_t *nanomite = NULL;
    intmod_signal_vm_t *signal_vm = NULL;
    intmod_vm_state_t signaled_state;
    intmod_signal_vm_config_t config;
    size_t trial;

    INTMOD_TEST_CHECK(build_mixed_test_program(&program) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        calculate_mixed_expectations(&program, &expectations) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(expectations.native_operations == (size_t)45);
    INTMOD_TEST_CHECK(expectations.emulated_operations == (size_t)126);
    INTMOD_TEST_CHECK(expectations.native_instructions == (size_t)72);
    INTMOD_TEST_CHECK(
        expectations.native_operations + expectations.emulated_operations ==
        program.count
    );
    INTMOD_TEST_CHECK(
        expectations.native_instructions > expectations.native_operations
    );
    INTMOD_TEST_CHECK(
        program.count + expectations.native_instructions == (size_t)243
    );

    intmod_vm_state_reset(&signaled_state, UINT32_C(0), UINT64_C(0));
    INTMOD_TEST_CHECK(
        pack_signal_program(
            &program,
            INTMOD_DESCRIPTOR_BACKENDS_MIXED,
            &packed,
            &store
        ) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }
    config.state = &signaled_state;
    config.descriptor_store = store;
    INTMOD_TEST_CHECK(intmod_code_arena_create((size_t)1, &arena) == INTMOD_OK);
    if (arena == NULL) {
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(
        intmod_code_arena_get_slot(arena, (size_t)0, &slot) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_nanomite_create(arena, &nanomite) == INTMOD_OK);
    if (nanomite == NULL) {
        intmod_code_arena_destroy(arena);
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(intmod_signal_vm_create(&config, &signal_vm) == INTMOD_OK);
    if (signal_vm == NULL) {
        intmod_nanomite_destroy(nanomite);
        intmod_code_arena_destroy(arena);
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(
        intmod_signal_vm_enable_mixed_execution(NULL, nanomite) ==
        INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(
        intmod_signal_vm_enable_mixed_execution(signal_vm, NULL) ==
        INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(
        intmod_signal_vm_enable_mixed_execution(signal_vm, nanomite) ==
        INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_signal_vm_enable_mixed_execution(signal_vm, nanomite) ==
        INTMOD_ERROR_INVALID_STATE
    );
    INTMOD_TEST_CHECK(intmod_signal_vm_install(signal_vm) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_set_trap_backend_enabled(
            signal_vm,
            INTMOD_TRAP_BREAKPOINT,
            false
        ) == INTMOD_ERROR_INVALID_STATE
    );

    for (trial = (size_t)0; trial < (size_t)8; ++trial) {
        intmod_vm_state_t interpreted_state;
        uint8_t candidate[INTMOD_FLAG_LENGTH];
        size_t event_before[INTMOD_TRAP_COUNT];
        size_t native_before;
        size_t emulated_before;
        size_t trace_before;
        size_t trap_index;

        (void)memcpy(candidate, intmod_test_expected_flag, sizeof(candidate));
        if (trial != (size_t)0) {
            candidate[trial % INTMOD_FLAG_LENGTH] ^=
                (uint8_t)(trial * (size_t)17);
        }
        intmod_vm_state_reset(
            &interpreted_state,
            UINT32_C(0),
            UINT64_C(0x123456789abcdef0)
        );
        intmod_vm_state_reset(
            &signaled_state,
            UINT32_C(0),
            UINT64_C(0x123456789abcdef0)
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &interpreted_state,
                candidate,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &signaled_state,
                candidate,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_run(&interpreted_state, &program) == INTMOD_OK
        );

        native_before = intmod_signal_vm_native_operation_count(signal_vm);
        emulated_before = intmod_signal_vm_emulated_operation_count(signal_vm);
        trace_before = intmod_signal_vm_native_trace_count(signal_vm);
        for (trap_index = (size_t)0;
             trap_index < (size_t)INTMOD_TRAP_COUNT;
             ++trap_index) {
            event_before[trap_index] = intmod_signal_vm_event_count(
                signal_vm,
                (intmod_trap_kind_t)trap_index
            );
        }

        INTMOD_TEST_CHECK(intmod_signal_vm_run(signal_vm) == INTMOD_OK);
        INTMOD_TEST_CHECK(
            validate_mixed_trace(signal_vm, &program) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            data_states_equal(&interpreted_state.data, &signaled_state.data)
        );
        INTMOD_TEST_CHECK(
            memcmp(
                &signaled_state.control,
                &packed.final_control,
                sizeof(signaled_state.control)
            ) == 0
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_native_operation_count(signal_vm) - native_before ==
            expectations.native_operations
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_emulated_operation_count(signal_vm) -
                emulated_before == expectations.emulated_operations
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_native_trace_count(signal_vm) - trace_before ==
            expectations.native_instructions
        );
        for (trap_index = (size_t)0;
             trap_index < (size_t)INTMOD_TRAP_COUNT;
             ++trap_index) {
            INTMOD_TEST_CHECK(
                intmod_signal_vm_event_count(
                    signal_vm,
                    (intmod_trap_kind_t)trap_index
                ) - event_before[trap_index] == expectations.traps[trap_index]
            );
        }
        INTMOD_TEST_CHECK(!intmod_nanomite_is_active(nanomite));
        INTMOD_TEST_CHECK(
            intmod_code_slot_state(slot) == INTMOD_CODE_SLOT_RETIRED
        );
        INTMOD_TEST_CHECK(
            intmod_nanomite_execution_count(nanomite) ==
            ((trial + (size_t)1) * expectations.native_operations)
        );
    }

    INTMOD_TEST_CHECK(intmod_signal_vm_uninstall(signal_vm) == INTMOD_OK);
    intmod_signal_vm_destroy(signal_vm);
    intmod_nanomite_destroy(nanomite);
    intmod_code_arena_destroy(arena);
    intmod_descriptor_store_destroy(store);
}

static void test_disabled_trap_backends(const intmod_program_t *const program)
{
    intmod_packed_program_t packed;
    intmod_descriptor_store_t *store = NULL;
    size_t trap_index;

    INTMOD_TEST_CHECK(
        pack_signal_program(
            program,
            INTMOD_DESCRIPTOR_BACKENDS_EMULATED,
            &packed,
            &store
        ) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }

    for (trap_index = (size_t)0;
         trap_index < (size_t)INTMOD_TRAP_COUNT;
         ++trap_index) {
        intmod_vm_state_t state;
        intmod_signal_vm_config_t config;
        intmod_signal_vm_t *signal_vm = NULL;

        intmod_vm_state_reset(&state, UINT32_C(0), UINT64_C(0));
        config.state = &state;
        config.descriptor_store = store;
        INTMOD_TEST_CHECK(
            intmod_signal_vm_create(&config, &signal_vm) == INTMOD_OK
        );
        if (signal_vm == NULL) {
            continue;
        }
        INTMOD_TEST_CHECK(
            intmod_signal_vm_set_trap_backend_enabled(
                signal_vm,
                (intmod_trap_kind_t)trap_index,
                false
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            intmod_interpreter_load_candidate(
                &state,
                intmod_test_expected_flag,
                INTMOD_FLAG_LENGTH
            ) == INTMOD_OK
        );
        INTMOD_TEST_CHECK(intmod_signal_vm_install(signal_vm) == INTMOD_OK);
        INTMOD_TEST_CHECK(
            intmod_signal_vm_run(signal_vm) == INTMOD_ERROR_UNSUPPORTED
        );
        INTMOD_TEST_CHECK(
            intmod_signal_vm_last_status(signal_vm) == INTMOD_ERROR_UNSUPPORTED
        );
        INTMOD_TEST_CHECK(
            state.control.logical_pc == (uint32_t)trap_index
        );
        INTMOD_TEST_CHECK(intmod_signal_vm_uninstall(signal_vm) == INTMOD_OK);
        intmod_signal_vm_destroy(signal_vm);
    }
    intmod_descriptor_store_destroy(store);
}

static void test_corrupt_descriptor_rejection(
    const intmod_program_t *const program
)
{
    intmod_packed_program_t packed;
    intmod_descriptor_store_t *store = NULL;
    intmod_signal_vm_t *signal_vm = NULL;
    intmod_vm_state_t state;
    intmod_signal_vm_config_t config;
    const size_t corrupted_pc = (size_t)3;

    INTMOD_TEST_CHECK(
        pack_signal_program(
            program,
            INTMOD_DESCRIPTOR_BACKENDS_EMULATED,
            &packed,
            &store
        ) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }
    packed.descriptors[corrupted_pc].bytes[17] ^= UINT8_C(0x80);
    intmod_vm_state_reset(&state, UINT32_C(0), UINT64_C(0));
    config.state = &state;
    config.descriptor_store = store;
    INTMOD_TEST_CHECK(intmod_signal_vm_create(&config, &signal_vm) == INTMOD_OK);
    if (signal_vm == NULL) {
        intmod_descriptor_store_destroy(store);
        return;
    }
    INTMOD_TEST_CHECK(
        intmod_interpreter_load_candidate(
            &state,
            intmod_test_expected_flag,
            INTMOD_FLAG_LENGTH
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_signal_vm_install(signal_vm) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_run(signal_vm) == INTMOD_ERROR_INTEGRITY
    );
    INTMOD_TEST_CHECK(
        intmod_signal_vm_last_status(signal_vm) == INTMOD_ERROR_INTEGRITY
    );
    INTMOD_TEST_CHECK(state.control.logical_pc == (uint32_t)corrupted_pc);
    INTMOD_TEST_CHECK(intmod_signal_vm_uninstall(signal_vm) == INTMOD_OK);
    intmod_signal_vm_destroy(signal_vm);
    intmod_descriptor_store_destroy(store);
}

void intmod_test_signal_vm(void)
{
    intmod_program_t program;
    intmod_packed_program_t packed;
    intmod_descriptor_store_t *store = NULL;
    intmod_vm_state_t state;
    intmod_signal_vm_t *signal_vm = NULL;
    intmod_signal_vm_config_t config;

    test_signal_classification();
    INTMOD_TEST_CHECK(build_signal_test_program(&program) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        pack_signal_program(
            &program,
            INTMOD_DESCRIPTOR_BACKENDS_EMULATED,
            &packed,
            &store
        ) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }

    intmod_vm_state_reset(&state, UINT32_C(0), UINT64_C(0));
    config.state = &state;
    config.descriptor_store = store;
    INTMOD_TEST_CHECK(intmod_signal_vm_create(&config, &signal_vm) == INTMOD_OK);
    if (signal_vm == NULL) {
        intmod_descriptor_store_destroy(store);
        return;
    }

    INTMOD_TEST_CHECK(intmod_signal_vm_install(signal_vm) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_install(signal_vm) == INTMOD_ERROR_INVALID_STATE
    );

    INTMOD_TEST_CHECK(raise(SIGTRAP) == 0);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_last_status(signal_vm) == INTMOD_ERROR_INVALID_STATE
    );

    test_repeated_signal_execution(signal_vm, &state, &program);
    INTMOD_TEST_CHECK(intmod_signal_vm_used_alternate_stack(signal_vm));

    INTMOD_TEST_CHECK(
        intmod_signal_vm_event_count(signal_vm, INTMOD_TRAP_COUNT) == (size_t)0
    );

    INTMOD_TEST_CHECK(intmod_signal_vm_uninstall(signal_vm) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_signal_vm_uninstall(signal_vm) == INTMOD_ERROR_INVALID_STATE
    );
    intmod_signal_vm_destroy(signal_vm);
    intmod_descriptor_store_destroy(store);

    test_native_nanomite_execution(&program);
    test_mixed_native_execution();
    test_disabled_trap_backends(&program);
    test_corrupt_descriptor_rejection(&program);
}
