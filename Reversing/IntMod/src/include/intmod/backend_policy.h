#ifndef INTMOD_BACKEND_POLICY_H
#define INTMOD_BACKEND_POLICY_H

#include "intmod/common.h"
#include "intmod/op_ir.h"

intmod_status_t intmod_backend_policy_select(
    const intmod_ir_op_t *operation,
    size_t logical_pc,
    intmod_backend_t *backend
);

#endif
