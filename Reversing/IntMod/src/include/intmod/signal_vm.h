#ifndef INTMOD_SIGNAL_VM_H
#define INTMOD_SIGNAL_VM_H

#include "intmod/common.h"
#include "intmod/descriptor_store.h"
#include "intmod/nanomite.h"
#include "intmod/op_ir.h"
#include "intmod/vm_state.h"

typedef struct intmod_signal_vm intmod_signal_vm_t;

#define INTMOD_SIGNAL_TRACE_CAPACITY ((size_t)512)

typedef enum {
    INTMOD_SIGNAL_TRACE_LOGICAL_INTERRUPT = 0,
    INTMOD_SIGNAL_TRACE_NATIVE_SINGLE_STEP
} intmod_signal_trace_kind_t;

typedef struct {
    uint32_t logical_pc;
    intmod_signal_trace_kind_t kind;
    intmod_trap_kind_t trap;
    intmod_backend_t backend;
} intmod_signal_trace_event_t;

typedef struct {
    intmod_vm_state_t *state;
    const intmod_descriptor_store_t *descriptor_store;
} intmod_signal_vm_config_t;

intmod_status_t intmod_signal_vm_create(
    const intmod_signal_vm_config_t *config,
    intmod_signal_vm_t **signal_vm
);

void intmod_signal_vm_destroy(intmod_signal_vm_t *signal_vm);
intmod_status_t intmod_signal_vm_install(intmod_signal_vm_t *signal_vm);
intmod_status_t intmod_signal_vm_uninstall(intmod_signal_vm_t *signal_vm);
intmod_status_t intmod_signal_vm_run(intmod_signal_vm_t *signal_vm);

intmod_status_t intmod_signal_vm_enable_native_operation(
    intmod_signal_vm_t *signal_vm,
    intmod_nanomite_t *nanomite,
    size_t logical_pc
);

intmod_status_t intmod_signal_vm_enable_mixed_execution(
    intmod_signal_vm_t *signal_vm,
    intmod_nanomite_t *nanomite
);

intmod_status_t intmod_signal_vm_set_trap_backend_enabled(
    intmod_signal_vm_t *signal_vm,
    intmod_trap_kind_t trap,
    bool enabled
);

intmod_status_t intmod_signal_vm_classify_signal(
    int signal_number,
    intmod_trap_kind_t *trap
);

intmod_status_t intmod_signal_vm_last_status(
    const intmod_signal_vm_t *signal_vm
);

size_t intmod_signal_vm_event_count(
    const intmod_signal_vm_t *signal_vm,
    intmod_trap_kind_t trap
);

bool intmod_signal_vm_used_alternate_stack(
    const intmod_signal_vm_t *signal_vm
);

size_t intmod_signal_vm_native_trace_count(
    const intmod_signal_vm_t *signal_vm
);

size_t intmod_signal_vm_native_operation_count(
    const intmod_signal_vm_t *signal_vm
);

size_t intmod_signal_vm_emulated_operation_count(
    const intmod_signal_vm_t *signal_vm
);

size_t intmod_signal_vm_trace_count(const intmod_signal_vm_t *signal_vm);

intmod_status_t intmod_signal_vm_trace_event(
    const intmod_signal_vm_t *signal_vm,
    size_t index,
    intmod_signal_trace_event_t *event
);

bool intmod_signal_vm_trace_overflowed(
    const intmod_signal_vm_t *signal_vm
);

#endif
