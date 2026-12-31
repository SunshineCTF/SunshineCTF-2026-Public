#ifndef INTMOD_OP_IR_H
#define INTMOD_OP_IR_H

#include "intmod/common.h"
#include "intmod/vm_state.h"

#define INTMOD_PROGRAM_MAX_OPERATIONS ((size_t)256)
#define INTMOD_FIELD_STEP_SHARE_SHIFT 32U
#define INTMOD_FIELD_STEP_COMPONENT_MASK UINT64_C(0xffffffff)
#define INTMOD_FIELD_STEP_IMMEDIATE(point, share) \
    (((uint64_t)(uint32_t)(point)) | \
     ((uint64_t)(uint32_t)(share) << INTMOD_FIELD_STEP_SHARE_SHIFT))

typedef enum {
    INTMOD_OP_ADD_ROL = 0,
    INTMOD_OP_XOR_ROL,
    INTMOD_OP_MUL_ODD,
    INTMOD_OP_ROTATE,
    INTMOD_OP_SWAP,
    INTMOD_OP_FIELD_STEP,
    INTMOD_OP_COMPARE_SHARE,
    INTMOD_OP_FINISH,
    INTMOD_OP_COUNT
} intmod_opcode_t;

typedef enum {
    INTMOD_BACKEND_EMULATED = 0,
    INTMOD_BACKEND_NATIVE,
    INTMOD_BACKEND_COUNT
} intmod_backend_t;

typedef enum {
    INTMOD_ARX_VARIANT_BASELINE = 0,
    INTMOD_ARX_VARIANT_ALTERNATE,
    INTMOD_ARX_VARIANT_MBA,
    INTMOD_ARX_VARIANT_COUNT
} intmod_arx_variant_t;

typedef struct {
    intmod_opcode_t opcode;
    uint8_t destination;
    uint8_t source;
    uint8_t auxiliary;
    uint8_t rotation;
    uint64_t immediate;
} intmod_ir_op_t;

typedef struct {
    intmod_ir_op_t operations[INTMOD_PROGRAM_MAX_OPERATIONS];
    size_t count;
} intmod_program_t;

typedef struct {
    intmod_ir_op_t semantic;
    intmod_backend_t backend;
    intmod_trap_kind_t trap;
    uint32_t encoded_successor;
    uint64_t key_contribution;
} intmod_decoded_op_t;

void intmod_program_reset(intmod_program_t *program);

intmod_status_t intmod_ir_op_validate(const intmod_ir_op_t *operation);

intmod_status_t intmod_program_append(
    intmod_program_t *program,
    const intmod_ir_op_t *operation
);

const intmod_ir_op_t *intmod_program_operation(
    const intmod_program_t *program,
    size_t index
);

intmod_status_t intmod_program_validate(const intmod_program_t *program);

uint32_t intmod_ir_field_step_point(uint64_t immediate);
uint32_t intmod_ir_field_step_share(uint64_t immediate);

#endif
