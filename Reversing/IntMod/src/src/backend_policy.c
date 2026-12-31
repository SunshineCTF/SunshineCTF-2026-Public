#include "intmod/backend_policy.h"

#include "intmod/program_builder.h"
#include "intmod/x64_emitter.h"

intmod_status_t intmod_backend_policy_select(
    const intmod_ir_op_t *const operation,
    const size_t logical_pc,
    intmod_backend_t *const backend
)
{
    size_t round_index;
    size_t selector;
    intmod_status_t status;

    if ((operation == NULL) || (backend == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    status = intmod_ir_op_validate(operation);
    if (status != INTMOD_OK) {
        return status;
    }

    *backend = INTMOD_BACKEND_EMULATED;
    if (!intmod_x64_supports(operation)) {
        return INTMOD_OK;
    }

    round_index = logical_pc / INTMOD_ARX_OPERATIONS_PER_ROUND;
    selector = round_index + (size_t)operation->opcode;
    if ((selector % (size_t)2) != (size_t)0) {
        *backend = INTMOD_BACKEND_NATIVE;
    }
    return INTMOD_OK;
}
