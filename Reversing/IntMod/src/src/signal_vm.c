#include "intmod/signal_vm.h"

#include "intmod/control_chain.h"
#include "intmod/descriptor_store.h"
#include "intmod/interpreter.h"

#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>

#if !defined(__x86_64__)
#error "The interrupt VM currently requires Linux x86-64"
#endif

#define INTMOD_ALT_STACK_MULTIPLIER ((size_t)4)
#define INTMOD_X86_TRAP_FLAG ((greg_t)0x100)

struct intmod_signal_vm {
    intmod_signal_vm_config_t config;
    void *alternate_stack_memory;
    size_t alternate_stack_size;
    stack_t previous_stack;
    struct sigaction previous_actions[INTMOD_TRAP_COUNT];
    bool installed;
    volatile sig_atomic_t running;
    volatile sig_atomic_t handler_status;
    volatile sig_atomic_t observed_alternate_stack;
    volatile sig_atomic_t native_trace_count;
    volatile sig_atomic_t native_operation_count;
    volatile sig_atomic_t emulated_operation_count;
#if defined(INTMOD_TRACE)
    volatile sig_atomic_t trace_count;
    volatile sig_atomic_t trace_overflowed;
#endif
    volatile sig_atomic_t event_counts[INTMOD_TRAP_COUNT];
#if defined(INTMOD_TRACE)
    intmod_signal_trace_event_t trace_events[INTMOD_SIGNAL_TRACE_CAPACITY];
#endif
    intmod_nanomite_t *nanomite;
    size_t native_operation_pc;
    uint64_t native_saved_scratch;
    bool native_scratch_saved;
    intmod_control_state_t native_next_control;
    bool native_next_control_valid;
    bool mixed_execution;
    bool trap_backend_enabled[INTMOD_TRAP_COUNT];
};

static intmod_signal_vm_t *volatile installed_vm;

static const int signal_numbers[INTMOD_TRAP_COUNT] = {
    SIGTRAP,
    SIGILL,
    SIGFPE
};

static void set_handler_status(
    intmod_signal_vm_t *const signal_vm,
    const intmod_status_t status
)
{
    signal_vm->handler_status = (sig_atomic_t)status;
}

static void record_trace_event(
    intmod_signal_vm_t *const signal_vm,
    const uint32_t logical_pc,
    const intmod_signal_trace_kind_t kind,
    const intmod_trap_kind_t trap,
    const intmod_backend_t backend
)
{
#if defined(INTMOD_TRACE)
    const size_t index = (size_t)signal_vm->trace_count;

    if (index >= INTMOD_SIGNAL_TRACE_CAPACITY) {
        signal_vm->trace_overflowed = (sig_atomic_t)1;
        return;
    }
    signal_vm->trace_events[index].logical_pc = logical_pc;
    signal_vm->trace_events[index].kind = kind;
    signal_vm->trace_events[index].trap = trap;
    signal_vm->trace_events[index].backend = backend;
    signal_vm->trace_count = (sig_atomic_t)(index + (size_t)1);
#else
    (void)signal_vm;
    (void)logical_pc;
    (void)kind;
    (void)trap;
    (void)backend;
#endif
}

static uint64_t context_register(
    const ucontext_t *const context,
    const int register_index
)
{
    return (uint64_t)context->uc_mcontext.gregs[register_index];
}

static void set_context_register(
    ucontext_t *const context,
    const int register_index,
    const uint64_t value
)
{
    context->uc_mcontext.gregs[register_index] = (greg_t)value;
}

static void data_from_context(
    const ucontext_t *const context,
    intmod_data_state_t *const data
)
{
    data->words[0] = context_register(context, REG_R8);
    data->words[1] = context_register(context, REG_R9);
    data->words[2] = context_register(context, REG_R10);
    data->words[3] = context_register(context, REG_R11);
    data->words[4] = context_register(context, REG_R12);
    data->field_accumulator = context_register(context, REG_R13);
    data->mismatch = context_register(context, REG_R14);
}

static void data_to_context(
    ucontext_t *const context,
    const intmod_data_state_t *const data
)
{
    set_context_register(context, REG_R8, data->words[0]);
    set_context_register(context, REG_R9, data->words[1]);
    set_context_register(context, REG_R10, data->words[2]);
    set_context_register(context, REG_R11, data->words[3]);
    set_context_register(context, REG_R12, data->words[4]);
    set_context_register(context, REG_R13, data->field_accumulator);
    set_context_register(context, REG_R14, data->mismatch);
}

static void advance_fault_instruction(
    ucontext_t *const context,
    const intmod_trap_kind_t trap
)
{
    if ((trap == INTMOD_TRAP_ILLEGAL_INSTRUCTION) ||
        (trap == INTMOD_TRAP_DIVIDE_ERROR)) {
        context->uc_mcontext.gregs[REG_RIP] += (greg_t)2;
    }
}

static uintptr_t fault_resume_address(
    const ucontext_t *const context,
    const intmod_trap_kind_t trap
)
{
    uintptr_t resume = (uintptr_t)context->uc_mcontext.gregs[REG_RIP];

    if ((trap == INTMOD_TRAP_ILLEGAL_INSTRUCTION) ||
        (trap == INTMOD_TRAP_DIVIDE_ERROR)) {
        resume += (uintptr_t)2;
    }
    return resume;
}

static bool is_native_trace(
    const int signal_number,
    const intmod_signal_vm_t *const signal_vm
)
{
    return (signal_number == SIGTRAP) &&
        (signal_vm->nanomite != NULL) &&
        intmod_nanomite_is_active(signal_vm->nanomite);
}

static intmod_status_t operation_uses_native_backend(
    const intmod_signal_vm_t *const signal_vm,
    const intmod_decoded_op_t *const descriptor,
    const size_t logical_pc,
    bool *const uses_native
)
{
    if ((signal_vm == NULL) || (descriptor == NULL) || (uses_native == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }

    *uses_native = false;
    if (signal_vm->nanomite == NULL) {
        return (descriptor->backend == INTMOD_BACKEND_EMULATED) ?
            INTMOD_OK : INTMOD_ERROR_UNSUPPORTED;
    }
    if (!signal_vm->mixed_execution) {
        *uses_native = logical_pc == signal_vm->native_operation_pc;
        return INTMOD_OK;
    }
    *uses_native = descriptor->backend == INTMOD_BACKEND_NATIVE;
    return INTMOD_OK;
}

static void restore_native_scratch(
    intmod_signal_vm_t *const signal_vm,
    ucontext_t *const context
)
{
    if (signal_vm->native_scratch_saved) {
        set_context_register(context, REG_R15, signal_vm->native_saved_scratch);
        signal_vm->native_saved_scratch = UINT64_C(0);
        signal_vm->native_scratch_saved = false;
    }
}

static void cancel_native_operation(
    intmod_signal_vm_t *const signal_vm,
    ucontext_t *const context,
    const intmod_status_t failure_status
)
{
    uintptr_t resume_address = (uintptr_t)0;

    if ((signal_vm->nanomite != NULL) &&
        intmod_nanomite_is_active(signal_vm->nanomite)) {
        const intmod_status_t cancel_status = intmod_nanomite_cancel(
            signal_vm->nanomite,
            &resume_address
        );

        if ((cancel_status != INTMOD_OK) &&
            (failure_status == INTMOD_OK)) {
            set_handler_status(signal_vm, cancel_status);
        }
    }
    context->uc_mcontext.gregs[REG_EFL] &= ~INTMOD_X86_TRAP_FLAG;
    if (resume_address != (uintptr_t)0) {
        context->uc_mcontext.gregs[REG_RIP] = (greg_t)resume_address;
    }
    restore_native_scratch(signal_vm, context);
    signal_vm->native_next_control_valid = false;
    if (failure_status != INTMOD_OK) {
        set_handler_status(signal_vm, failure_status);
    }
}

static void complete_native_operation(
    intmod_signal_vm_t *const signal_vm,
    ucontext_t *const context
)
{
    intmod_nanomite_transition_t transition;
    intmod_status_t status;
    const uint32_t logical_pc = signal_vm->config.state->control.logical_pc;

    record_trace_event(
        signal_vm,
        logical_pc,
        INTMOD_SIGNAL_TRACE_NATIVE_SINGLE_STEP,
        INTMOD_TRAP_BREAKPOINT,
        INTMOD_BACKEND_NATIVE
    );
    status = intmod_nanomite_advance(
        signal_vm->nanomite,
        &transition
    );
    ++signal_vm->native_trace_count;
    if (status != INTMOD_OK) {
        cancel_native_operation(signal_vm, context, status);
        return;
    }

    if (transition.kind == INTMOD_NANOMITE_NEXT_INSTRUCTION) {
        if (transition.entry_point == NULL) {
            cancel_native_operation(
                signal_vm,
                context,
                INTMOD_ERROR_INTEGRITY
            );
            return;
        }
        context->uc_mcontext.gregs[REG_RIP] =
            (greg_t)(uintptr_t)transition.entry_point;
        context->uc_mcontext.gregs[REG_EFL] |= INTMOD_X86_TRAP_FLAG;
        return;
    }
    if (transition.kind != INTMOD_NANOMITE_OPERATION_COMPLETE) {
        cancel_native_operation(
            signal_vm,
            context,
            INTMOD_ERROR_INTEGRITY
        );
        return;
    }
    if (!signal_vm->native_next_control_valid) {
        cancel_native_operation(
            signal_vm,
            context,
            INTMOD_ERROR_INTEGRITY
        );
        return;
    }

    {
        intmod_data_state_t data = signal_vm->config.state->data;

        data_from_context(context, &data);
        signal_vm->config.state->data = data;
        data_to_context(context, &data);
    }
    context->uc_mcontext.gregs[REG_EFL] &= ~INTMOD_X86_TRAP_FLAG;
    context->uc_mcontext.gregs[REG_RIP] =
        (greg_t)transition.resume_address;
    restore_native_scratch(signal_vm, context);
    signal_vm->config.state->control = signal_vm->native_next_control;
    signal_vm->native_next_control_valid = false;
    ++signal_vm->native_operation_count;
}

intmod_status_t intmod_signal_vm_classify_signal(
    const int signal_number,
    intmod_trap_kind_t *const trap
)
{
    if (trap == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }

    switch (signal_number) {
    case SIGTRAP:
        *trap = INTMOD_TRAP_BREAKPOINT;
        return INTMOD_OK;
    case SIGILL:
        *trap = INTMOD_TRAP_ILLEGAL_INSTRUCTION;
        return INTMOD_OK;
    case SIGFPE:
        *trap = INTMOD_TRAP_DIVIDE_ERROR;
        return INTMOD_OK;
    default:
        return INTMOD_ERROR_UNSUPPORTED;
    }
}

static void signal_handler(
    const int signal_number,
    siginfo_t *const information,
    void *const raw_context
)
{
    intmod_signal_vm_t *const signal_vm = installed_vm;
    ucontext_t *const context = raw_context;
    intmod_trap_kind_t observed_trap;
    intmod_status_t status;
    uint32_t logical_pc;
    intmod_decoded_op_t descriptor;
    intmod_control_state_t next_control;
    intmod_data_state_t data;
    uintptr_t handler_stack_address;
    uintptr_t alternate_stack_start;
    uintptr_t alternate_stack_end;
    bool uses_native;

    (void)information;
    if (signal_vm == NULL) {
        return;
    }
    handler_stack_address = (uintptr_t)&data;
    alternate_stack_start = (uintptr_t)signal_vm->alternate_stack_memory;
    alternate_stack_end =
        alternate_stack_start + signal_vm->alternate_stack_size;
    if (signal_vm->running == (sig_atomic_t)0) {
        set_handler_status(signal_vm, INTMOD_ERROR_INVALID_STATE);
        return;
    }
    if ((handler_stack_address >= alternate_stack_start) &&
        (handler_stack_address < alternate_stack_end)) {
        signal_vm->observed_alternate_stack = (sig_atomic_t)1;
    }
    if (is_native_trace(signal_number, signal_vm)) {
        complete_native_operation(signal_vm, context);
        return;
    }

    status = intmod_signal_vm_classify_signal(signal_number, &observed_trap);
    if (status != INTMOD_OK) {
        set_handler_status(signal_vm, status);
        return;
    }
    if (observed_trap != signal_vm->config.state->control.expected_trap) {
        set_handler_status(signal_vm, INTMOD_ERROR_INTEGRITY);
        advance_fault_instruction(context, observed_trap);
        return;
    }

    logical_pc = signal_vm->config.state->control.logical_pc;
    if ((size_t)logical_pc >= intmod_descriptor_store_count(
            signal_vm->config.descriptor_store
        )) {
        set_handler_status(signal_vm, INTMOD_ERROR_OUT_OF_RANGE);
        advance_fault_instruction(context, observed_trap);
        return;
    }
    status = intmod_descriptor_store_decode(
        signal_vm->config.descriptor_store,
        &signal_vm->config.state->control,
        &descriptor
    );
    if (status != INTMOD_OK) {
        set_handler_status(signal_vm, status);
        advance_fault_instruction(context, observed_trap);
        return;
    }
    if (descriptor.trap != observed_trap) {
        set_handler_status(signal_vm, INTMOD_ERROR_INTEGRITY);
        advance_fault_instruction(context, observed_trap);
        return;
    }

    next_control = signal_vm->config.state->control;
    status = intmod_control_chain_advance(
        &next_control,
        observed_trap,
        descriptor.encoded_successor,
        descriptor.key_contribution,
        intmod_descriptor_store_count(signal_vm->config.descriptor_store)
    );
    if (status != INTMOD_OK) {
        set_handler_status(signal_vm, status);
        advance_fault_instruction(context, observed_trap);
        return;
    }
    if ((descriptor.semantic.opcode == INTMOD_OP_FINISH) !=
        ((size_t)next_control.logical_pc == intmod_descriptor_store_count(
            signal_vm->config.descriptor_store
        ))) {
        set_handler_status(signal_vm, INTMOD_ERROR_INTEGRITY);
        advance_fault_instruction(context, observed_trap);
        return;
    }

    status = operation_uses_native_backend(
        signal_vm,
        &descriptor,
        (size_t)logical_pc,
        &uses_native
    );
    if (status != INTMOD_OK) {
        set_handler_status(signal_vm, status);
        advance_fault_instruction(context, observed_trap);
        return;
    }

    if (uses_native) {
        void *entry_point = NULL;
        const uintptr_t resume_address =
            fault_resume_address(context, observed_trap);

        status = intmod_nanomite_begin(
            signal_vm->nanomite,
            &descriptor.semantic,
            resume_address,
            &entry_point
        );
        if ((status != INTMOD_OK) || (entry_point == NULL)) {
            set_handler_status(
                signal_vm,
                (status == INTMOD_OK) ? INTMOD_ERROR_INTEGRITY : status
            );
            advance_fault_instruction(context, observed_trap);
            return;
        }

        signal_vm->native_saved_scratch = context_register(context, REG_R15);
        signal_vm->native_scratch_saved = true;
        signal_vm->native_next_control = next_control;
        signal_vm->native_next_control_valid = true;
        record_trace_event(
            signal_vm,
            logical_pc,
            INTMOD_SIGNAL_TRACE_LOGICAL_INTERRUPT,
            observed_trap,
            INTMOD_BACKEND_NATIVE
        );
        ++signal_vm->event_counts[observed_trap];
        context->uc_mcontext.gregs[REG_RIP] =
            (greg_t)(uintptr_t)entry_point;
        context->uc_mcontext.gregs[REG_EFL] |= INTMOD_X86_TRAP_FLAG;
        return;
    }

    data = signal_vm->config.state->data;
    data_from_context(context, &data);
    status = intmod_interpreter_execute_data(&data, &descriptor.semantic);
    if (status != INTMOD_OK) {
        set_handler_status(signal_vm, status);
        advance_fault_instruction(context, observed_trap);
        return;
    }

    signal_vm->config.state->data = data;
    data_to_context(context, &data);
    record_trace_event(
        signal_vm,
        logical_pc,
        INTMOD_SIGNAL_TRACE_LOGICAL_INTERRUPT,
        observed_trap,
        INTMOD_BACKEND_EMULATED
    );
    ++signal_vm->event_counts[observed_trap];
    ++signal_vm->emulated_operation_count;
    signal_vm->config.state->control = next_control;
    advance_fault_instruction(context, observed_trap);
}

static void trigger_interrupt(
    intmod_data_state_t *const data,
    const intmod_trap_kind_t trap
)
{
    register uint64_t word0 __asm__("r8") = data->words[0];
    register uint64_t word1 __asm__("r9") = data->words[1];
    register uint64_t word2 __asm__("r10") = data->words[2];
    register uint64_t word3 __asm__("r11") = data->words[3];
    register uint64_t word4 __asm__("r12") = data->words[4];
    register uint64_t field_accumulator __asm__("r13") = data->field_accumulator;
    register uint64_t mismatch __asm__("r14") = data->mismatch;

    switch (trap) {
    case INTMOD_TRAP_BREAKPOINT:
        __asm__ volatile(
            "int3"
            : "+r"(word0), "+r"(word1), "+r"(word2), "+r"(word3),
              "+r"(word4), "+r"(field_accumulator), "+r"(mismatch)
            :
            : "cc", "memory"
        );
        break;
    case INTMOD_TRAP_ILLEGAL_INSTRUCTION:
        __asm__ volatile(
            "ud2"
            : "+r"(word0), "+r"(word1), "+r"(word2), "+r"(word3),
              "+r"(word4), "+r"(field_accumulator), "+r"(mismatch)
            :
            : "cc", "memory"
        );
        break;
    case INTMOD_TRAP_DIVIDE_ERROR:
        __asm__ volatile(
            "xorl %%ecx, %%ecx\n\t"
            "movl $1, %%eax\n\t"
            "xorl %%edx, %%edx\n\t"
            "divl %%ecx"
            : "+r"(word0), "+r"(word1), "+r"(word2), "+r"(word3),
              "+r"(word4), "+r"(field_accumulator), "+r"(mismatch)
            :
            : "rax", "rcx", "rdx", "cc", "memory"
        );
        break;
    case INTMOD_TRAP_COUNT:
    default:
        return;
    }

    data->words[0] = word0;
    data->words[1] = word1;
    data->words[2] = word2;
    data->words[3] = word3;
    data->words[4] = word4;
    data->field_accumulator = field_accumulator;
    data->mismatch = mismatch;
}

intmod_status_t intmod_signal_vm_create(
    const intmod_signal_vm_config_t *const config,
    intmod_signal_vm_t **const signal_vm
)
{
    intmod_signal_vm_t *created;
    size_t trap_index;
    const size_t base_stack_size = (size_t)SIGSTKSZ;

    if ((config == NULL) || (signal_vm == NULL) ||
        (config->state == NULL) || (config->descriptor_store == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (intmod_descriptor_store_count(config->descriptor_store) == (size_t)0) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    if (base_stack_size > (SIZE_MAX / INTMOD_ALT_STACK_MULTIPLIER)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    created = calloc((size_t)1, sizeof(*created));
    if (created == NULL) {
        return INTMOD_ERROR_SYSTEM;
    }
    created->alternate_stack_size =
        base_stack_size * INTMOD_ALT_STACK_MULTIPLIER;
    created->alternate_stack_memory = malloc(created->alternate_stack_size);
    if (created->alternate_stack_memory == NULL) {
        free(created);
        return INTMOD_ERROR_SYSTEM;
    }
    created->config = *config;
    created->native_operation_pc = SIZE_MAX;
    for (trap_index = (size_t)0;
         trap_index < (size_t)INTMOD_TRAP_COUNT;
         ++trap_index) {
        created->trap_backend_enabled[trap_index] = true;
    }
    set_handler_status(created, INTMOD_OK);
    *signal_vm = created;
    return INTMOD_OK;
}

void intmod_signal_vm_destroy(intmod_signal_vm_t *const signal_vm)
{
    if (signal_vm == NULL) {
        return;
    }
    if (signal_vm->installed) {
        (void)intmod_signal_vm_uninstall(signal_vm);
    }
    free(signal_vm->alternate_stack_memory);
    free(signal_vm);
}

intmod_status_t intmod_signal_vm_install(intmod_signal_vm_t *const signal_vm)
{
    stack_t new_stack;
    struct sigaction action;
    size_t installed_count = (size_t)0;

    if (signal_vm == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (signal_vm->installed || (installed_vm != NULL)) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    if (sigaltstack(NULL, &signal_vm->previous_stack) != 0) {
        return INTMOD_ERROR_SYSTEM;
    }

    new_stack.ss_sp = signal_vm->alternate_stack_memory;
    new_stack.ss_size = signal_vm->alternate_stack_size;
    new_stack.ss_flags = 0;
    if (sigaltstack(&new_stack, NULL) != 0) {
        return INTMOD_ERROR_SYSTEM;
    }

    (void)memset(&action, 0, sizeof(action));
    action.sa_sigaction = signal_handler;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    (void)sigemptyset(&action.sa_mask);
    (void)sigaddset(&action.sa_mask, SIGTRAP);
    (void)sigaddset(&action.sa_mask, SIGILL);
    (void)sigaddset(&action.sa_mask, SIGFPE);

    installed_vm = signal_vm;
    while (installed_count < (size_t)INTMOD_TRAP_COUNT) {
        if (sigaction(
                signal_numbers[installed_count],
                &action,
                &signal_vm->previous_actions[installed_count]
            ) != 0) {
            size_t rollback = installed_count;

            while (rollback != (size_t)0) {
                --rollback;
                (void)sigaction(
                    signal_numbers[rollback],
                    &signal_vm->previous_actions[rollback],
                    NULL
                );
            }
            installed_vm = NULL;
            (void)sigaltstack(&signal_vm->previous_stack, NULL);
            return INTMOD_ERROR_SYSTEM;
        }
        ++installed_count;
    }

    signal_vm->installed = true;
    return INTMOD_OK;
}

intmod_status_t intmod_signal_vm_uninstall(intmod_signal_vm_t *const signal_vm)
{
    intmod_status_t result = INTMOD_OK;
    size_t index;

    if (signal_vm == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (!signal_vm->installed || (installed_vm != signal_vm)) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    signal_vm->running = (sig_atomic_t)0;
    for (index = 0; index < (size_t)INTMOD_TRAP_COUNT; ++index) {
        if (sigaction(
                signal_numbers[index],
                &signal_vm->previous_actions[index],
                NULL
            ) != 0) {
            result = INTMOD_ERROR_SYSTEM;
        }
    }
    installed_vm = NULL;
    if (sigaltstack(&signal_vm->previous_stack, NULL) != 0) {
        result = INTMOD_ERROR_SYSTEM;
    }
    signal_vm->installed = false;
    return result;
}

intmod_status_t intmod_signal_vm_run(intmod_signal_vm_t *const signal_vm)
{
    intmod_status_t status;
    size_t step_count = (size_t)0;
    const size_t descriptor_count = intmod_descriptor_store_count(
        signal_vm == NULL ? NULL : signal_vm->config.descriptor_store
    );

    if (signal_vm == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (!signal_vm->installed || (installed_vm != signal_vm) ||
        (signal_vm->running != (sig_atomic_t)0)) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    status = intmod_descriptor_store_initialize_control(
        signal_vm->config.descriptor_store,
        &signal_vm->config.state->control
    );
    if (status != INTMOD_OK) {
        return status;
    }

    set_handler_status(signal_vm, INTMOD_OK);
    signal_vm->native_next_control_valid = false;
#if defined(INTMOD_TRACE)
    signal_vm->trace_count = (sig_atomic_t)0;
    signal_vm->trace_overflowed = (sig_atomic_t)0;
#endif
    signal_vm->running = (sig_atomic_t)1;
    while (
        (size_t)signal_vm->config.state->control.logical_pc <
        descriptor_count
    ) {
        const uint32_t previous_pc =
            signal_vm->config.state->control.logical_pc;

        if (!signal_vm->trap_backend_enabled[
                signal_vm->config.state->control.expected_trap
            ]) {
            status = INTMOD_ERROR_UNSUPPORTED;
            set_handler_status(signal_vm, status);
            break;
        }
        trigger_interrupt(
            &signal_vm->config.state->data,
            signal_vm->config.state->control.expected_trap
        );
        status = (intmod_status_t)signal_vm->handler_status;
        if (status != INTMOD_OK) {
            break;
        }
        ++step_count;
        if ((signal_vm->config.state->control.logical_pc == previous_pc) ||
            (step_count > descriptor_count)) {
            status = INTMOD_ERROR_INVALID_STATE;
            set_handler_status(signal_vm, status);
            break;
        }
    }
    if ((status == INTMOD_OK) &&
        ((size_t)signal_vm->config.state->control.logical_pc !=
            descriptor_count)) {
        status = INTMOD_ERROR_INTEGRITY;
        set_handler_status(signal_vm, status);
    }
    signal_vm->running = (sig_atomic_t)0;
    return status;
}

static intmod_status_t decode_reachable_operation(
    const intmod_descriptor_store_t *const store,
    const size_t requested_pc,
    intmod_decoded_op_t *const requested
)
{
    intmod_control_state_t control;
    const size_t descriptor_count = intmod_descriptor_store_count(store);
    size_t step;
    intmod_status_t status;

    if ((store == NULL) || (requested == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (requested_pc >= descriptor_count) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    status = intmod_descriptor_store_initialize_control(store, &control);
    if (status != INTMOD_OK) {
        return status;
    }

    for (step = (size_t)0; step < descriptor_count; ++step) {
        intmod_decoded_op_t descriptor;

        status = intmod_descriptor_store_decode(store, &control, &descriptor);
        if (status != INTMOD_OK) {
            return status;
        }
        if ((size_t)control.logical_pc == requested_pc) {
            *requested = descriptor;
            return INTMOD_OK;
        }
        status = intmod_control_chain_advance(
            &control,
            descriptor.trap,
            descriptor.encoded_successor,
            descriptor.key_contribution,
            descriptor_count
        );
        if (status != INTMOD_OK) {
            return status;
        }
        if ((size_t)control.logical_pc >= descriptor_count) {
            break;
        }
    }
    return INTMOD_ERROR_OUT_OF_RANGE;
}

intmod_status_t intmod_signal_vm_enable_native_operation(
    intmod_signal_vm_t *const signal_vm,
    intmod_nanomite_t *const nanomite,
    const size_t logical_pc
)
{
    intmod_decoded_op_t descriptor;
    intmod_status_t status;

    if ((signal_vm == NULL) || (nanomite == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (signal_vm->installed || (signal_vm->nanomite != NULL)) {
        return INTMOD_ERROR_INVALID_STATE;
    }
    status = decode_reachable_operation(
        signal_vm->config.descriptor_store,
        logical_pc,
        &descriptor
    );
    if (status != INTMOD_OK) {
        return status;
    }
    if (!intmod_nanomite_supports(&descriptor.semantic)) {
        return INTMOD_ERROR_UNSUPPORTED;
    }

    signal_vm->nanomite = nanomite;
    signal_vm->native_operation_pc = logical_pc;
    signal_vm->mixed_execution = false;
    return INTMOD_OK;
}

intmod_status_t intmod_signal_vm_enable_mixed_execution(
    intmod_signal_vm_t *const signal_vm,
    intmod_nanomite_t *const nanomite
)
{
    if ((signal_vm == NULL) || (nanomite == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (signal_vm->installed || (signal_vm->nanomite != NULL)) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    signal_vm->nanomite = nanomite;
    signal_vm->native_operation_pc = SIZE_MAX;
    signal_vm->mixed_execution = true;
    return INTMOD_OK;
}

intmod_status_t intmod_signal_vm_set_trap_backend_enabled(
    intmod_signal_vm_t *const signal_vm,
    const intmod_trap_kind_t trap,
    const bool enabled
)
{
    if (signal_vm == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (trap >= INTMOD_TRAP_COUNT) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    if (signal_vm->installed ||
        (signal_vm->running != (sig_atomic_t)0)) {
        return INTMOD_ERROR_INVALID_STATE;
    }

    signal_vm->trap_backend_enabled[trap] = enabled;
    return INTMOD_OK;
}

intmod_status_t intmod_signal_vm_last_status(
    const intmod_signal_vm_t *const signal_vm
)
{
    if (signal_vm == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    return (intmod_status_t)signal_vm->handler_status;
}

size_t intmod_signal_vm_event_count(
    const intmod_signal_vm_t *const signal_vm,
    const intmod_trap_kind_t trap
)
{
    if ((signal_vm == NULL) || (trap >= INTMOD_TRAP_COUNT)) {
        return (size_t)0;
    }
    return (size_t)signal_vm->event_counts[trap];
}

bool intmod_signal_vm_used_alternate_stack(
    const intmod_signal_vm_t *const signal_vm
)
{
    return (signal_vm != NULL) &&
        (signal_vm->observed_alternate_stack != (sig_atomic_t)0);
}

size_t intmod_signal_vm_native_trace_count(
    const intmod_signal_vm_t *const signal_vm
)
{
    if (signal_vm == NULL) {
        return (size_t)0;
    }
    return (size_t)signal_vm->native_trace_count;
}

size_t intmod_signal_vm_native_operation_count(
    const intmod_signal_vm_t *const signal_vm
)
{
    if (signal_vm == NULL) {
        return (size_t)0;
    }
    return (size_t)signal_vm->native_operation_count;
}

size_t intmod_signal_vm_emulated_operation_count(
    const intmod_signal_vm_t *const signal_vm
)
{
    if (signal_vm == NULL) {
        return (size_t)0;
    }
    return (size_t)signal_vm->emulated_operation_count;
}

size_t intmod_signal_vm_trace_count(
    const intmod_signal_vm_t *const signal_vm
)
{
#if defined(INTMOD_TRACE)
    if (signal_vm == NULL) {
        return (size_t)0;
    }
    return (size_t)signal_vm->trace_count;
#else
    (void)signal_vm;
    return (size_t)0;
#endif
}

intmod_status_t intmod_signal_vm_trace_event(
    const intmod_signal_vm_t *const signal_vm,
    const size_t index,
    intmod_signal_trace_event_t *const event
)
{
#if defined(INTMOD_TRACE)
    if ((signal_vm == NULL) || (event == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (index >= (size_t)signal_vm->trace_count) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    *event = signal_vm->trace_events[index];
    return INTMOD_OK;
#else
    (void)signal_vm;
    (void)index;
    (void)event;
    return INTMOD_ERROR_UNSUPPORTED;
#endif
}

bool intmod_signal_vm_trace_overflowed(
    const intmod_signal_vm_t *const signal_vm
)
{
#if defined(INTMOD_TRACE)
    return (signal_vm != NULL) &&
        (signal_vm->trace_overflowed != (sig_atomic_t)0);
#else
    (void)signal_vm;
    return false;
#endif
}
