#ifndef INTMOD_INTERPRETER_H
#define INTMOD_INTERPRETER_H

#include "intmod/op_ir.h"
#include "intmod/vm_state.h"

intmod_status_t intmod_interpreter_load_candidate(
    intmod_vm_state_t *state,
    const uint8_t *candidate,
    size_t candidate_length
);

intmod_status_t intmod_interpreter_execute(
    intmod_vm_state_t *state,
    const intmod_ir_op_t *operation
);

intmod_status_t intmod_interpreter_execute_data(
    intmod_data_state_t *data,
    const intmod_ir_op_t *operation
);

intmod_status_t intmod_interpreter_run(
    intmod_vm_state_t *state,
    const intmod_program_t *program
);

bool intmod_interpreter_accepted(const intmod_vm_state_t *state);

#endif
