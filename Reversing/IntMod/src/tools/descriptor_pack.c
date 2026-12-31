#include "intmod/descriptor_pack.h"

#include "intmod/backend_policy.h"
#include "intmod/control_chain.h"
#include "intmod/descriptor_codec.h"
#include "intmod/x64_emitter.h"

#include <string.h>

static uint64_t mix64(uint64_t value)
{
    value ^= value >> 30U;
    value *= UINT64_C(0xbf58476d1ce4e5b9);
    value ^= value >> 27U;
    value *= UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31U);
}

static uint64_t operation_contribution(
    const intmod_ir_op_t *const operation,
    const size_t logical_pc,
    const uint64_t initial_cookie
)
{
    uint64_t value = initial_cookie ^
        (UINT64_C(0x9e3779b97f4a7c15) * (uint64_t)(logical_pc + (size_t)1));

    value ^= operation->immediate;
    value ^= (uint64_t)operation->opcode << 59U;
    value ^= (uint64_t)operation->destination << 51U;
    value ^= (uint64_t)operation->source << 43U;
    value ^= (uint64_t)operation->auxiliary << 35U;
    value ^= (uint64_t)operation->rotation << 27U;
    return mix64(value ^ UINT64_C(0xd1b54a32d192ed03));
}

static bool opcode_has_alternate_variant(const intmod_opcode_t opcode)
{
    return (opcode == INTMOD_OP_ADD_ROL) ||
        (opcode == INTMOD_OP_XOR_ROL) ||
        (opcode == INTMOD_OP_ROTATE) ||
        (opcode == INTMOD_OP_SWAP);
}

static bool opcode_has_mba_variant(const intmod_opcode_t opcode)
{
    return (opcode == INTMOD_OP_ADD_ROL) ||
        (opcode == INTMOD_OP_XOR_ROL) ||
        (opcode == INTMOD_OP_SWAP);
}

static intmod_status_t apply_generated_variant(
    intmod_decoded_op_t *const descriptor,
    const intmod_descriptor_pack_options_t *const options,
    size_t *const mba_variant_count
)
{
    if ((descriptor == NULL) || (options == NULL) ||
        (mba_variant_count == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((options->variant_mode != INTMOD_DESCRIPTOR_VARIANTS_GENERATED) ||
        (descriptor->backend != INTMOD_BACKEND_NATIVE)) {
        return INTMOD_OK;
    }

    if (opcode_has_mba_variant(descriptor->semantic.opcode) &&
        (*mba_variant_count < options->mba_variant_budget)) {
        descriptor->semantic.auxiliary =
            (uint8_t)INTMOD_ARX_VARIANT_MBA;
        ++*mba_variant_count;
    } else if (opcode_has_alternate_variant(descriptor->semantic.opcode)) {
        descriptor->semantic.auxiliary =
            (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;
    }
    return intmod_x64_supports(&descriptor->semantic) ?
        INTMOD_OK : INTMOD_ERROR_INTEGRITY;
}

static intmod_status_t build_layout(
    const size_t reachable_count,
    const intmod_descriptor_pack_options_t *const options,
    intmod_packed_program_t *const packed
)
{
    bool is_decoy[INTMOD_PROGRAM_MAX_OPERATIONS] = {false};
    uint32_t candidates[INTMOD_PROGRAM_MAX_OPERATIONS];
    const size_t total_count = reachable_count + options->decoy_count;
    const size_t candidate_count = total_count - (size_t)1;
    uint64_t state = options->generation_seed ^ UINT64_C(0x6c61796f75745f38);
    size_t index;
    size_t reachable_cursor = (size_t)0;
    size_t decoy_cursor = (size_t)0;

    for (index = (size_t)0; index < candidate_count; ++index) {
        candidates[index] = (uint32_t)(index + (size_t)1);
    }
    for (index = candidate_count; index > (size_t)1; --index) {
        const size_t last = index - (size_t)1;
        uint32_t temporary;
        size_t selected;

        state = mix64(state + UINT64_C(0x9e3779b97f4a7c15));
        selected = (size_t)(state % (uint64_t)index);
        temporary = candidates[last];
        candidates[last] = candidates[selected];
        candidates[selected] = temporary;
    }
    for (index = (size_t)0; index < options->decoy_count; ++index) {
        is_decoy[candidates[index]] = true;
    }

    /* PC zero remains the public entry. Reachable operations retain their
     * semantic order while successor tokens skip the shuffled decoy slots. */
    for (index = (size_t)0; index < total_count; ++index) {
        if (is_decoy[index]) {
            packed->decoy_pcs[decoy_cursor] = (uint32_t)index;
            ++decoy_cursor;
        } else {
            packed->reachable_pcs[reachable_cursor] = (uint32_t)index;
            ++reachable_cursor;
        }
    }
    if ((reachable_cursor != reachable_count) ||
        (decoy_cursor != options->decoy_count) ||
        (packed->reachable_pcs[0] != UINT32_C(0))) {
        return INTMOD_ERROR_INTEGRITY;
    }
    packed->reachable_count = reachable_cursor;
    packed->decoy_count = decoy_cursor;
    return INTMOD_OK;
}

static intmod_status_t pack_reachable_program(
    const intmod_program_t *const program,
    const intmod_descriptor_pack_options_t *const options,
    const size_t total_count,
    intmod_packed_program_t *const packed
)
{
    intmod_control_state_t control;
    size_t index;
    size_t mba_variant_count = (size_t)0;

    intmod_control_chain_initialize(
        &control,
        packed->reachable_pcs[0],
        options->initial_key,
        options->initial_cookie,
        INTMOD_TRAP_BREAKPOINT
    );

    for (index = (size_t)0; index < program->count; ++index) {
        const intmod_ir_op_t *const operation =
            intmod_program_operation(program, index);
        const uint32_t logical_pc = packed->reachable_pcs[index];
        const bool terminal = index == (program->count - (size_t)1);
        const uint32_t next_pc = terminal ?
            (uint32_t)total_count : packed->reachable_pcs[index + (size_t)1];
        const intmod_trap_kind_t next_trap = terminal ?
            INTMOD_TRAP_BREAKPOINT :
            (intmod_trap_kind_t)(next_pc % (uint32_t)INTMOD_TRAP_COUNT);
        intmod_decoded_op_t descriptor;
        intmod_status_t status;

        if ((operation == NULL) || (control.logical_pc != logical_pc)) {
            return INTMOD_ERROR_INTEGRITY;
        }
        (void)memset(&descriptor, 0, sizeof(descriptor));
        descriptor.semantic = *operation;
        descriptor.backend = INTMOD_BACKEND_EMULATED;
        if (options->backend_mode == INTMOD_DESCRIPTOR_BACKENDS_MIXED) {
            status = intmod_backend_policy_select(
                operation,
                index,
                &descriptor.backend
            );
            if (status != INTMOD_OK) {
                return status;
            }
        }
        status = apply_generated_variant(
            &descriptor,
            options,
            &mba_variant_count
        );
        if (status != INTMOD_OK) {
            return status;
        }

        descriptor.trap = control.expected_trap;
        descriptor.key_contribution = operation_contribution(
            &descriptor.semantic,
            (size_t)logical_pc,
            options->initial_cookie
        );
        status = intmod_control_chain_encode_successor(
            &control,
            descriptor.trap,
            next_pc,
            next_trap,
            terminal,
            descriptor.key_contribution,
            total_count,
            &descriptor.encoded_successor
        );
        if (status != INTMOD_OK) {
            return status;
        }
        status = intmod_descriptor_codec_encode(
            &descriptor,
            &control,
            &packed->descriptors[logical_pc]
        );
        if (status != INTMOD_OK) {
            return status;
        }
        status = intmod_control_chain_advance(
            &control,
            descriptor.trap,
            descriptor.encoded_successor,
            descriptor.key_contribution,
            total_count
        );
        if (status != INTMOD_OK) {
            return status;
        }
    }

    if (mba_variant_count != options->mba_variant_budget) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    packed->mba_variant_count = mba_variant_count;
    packed->final_control = control;
    return INTMOD_OK;
}

static void build_decoy_initial_key(
    const uint64_t generation_seed,
    uint32_t key[INTMOD_CONTROL_KEY_WORD_COUNT]
)
{
    uint64_t state = generation_seed ^ UINT64_C(0x6465636f795f6b38);
    size_t index;

    for (index = (size_t)0;
         index < INTMOD_CONTROL_KEY_WORD_COUNT;
         ++index) {
        state = mix64(
            state +
            (UINT64_C(0x9e3779b97f4a7c15) * (uint64_t)(index + (size_t)1))
        );
        key[index] = (uint32_t)state ^ (uint32_t)(state >> 32U);
    }
}

static intmod_ir_op_t decoy_operation(
    const intmod_program_t *const program,
    const uint64_t generation_seed,
    const size_t index,
    const bool terminal
)
{
    intmod_ir_op_t operation;

    if (terminal) {
        (void)memset(&operation, 0, sizeof(operation));
        operation.opcode = INTMOD_OP_FINISH;
        return operation;
    }
    if (program->count > (size_t)1) {
        const size_t source_index = (size_t)(mix64(
            generation_seed ^
            (UINT64_C(0xa0761d6478bd642f) * (uint64_t)(index + (size_t)1))
        ) % (uint64_t)(program->count - (size_t)1));

        operation = program->operations[source_index];
        return operation;
    }

    (void)memset(&operation, 0, sizeof(operation));
    operation.opcode = INTMOD_OP_ROTATE;
    operation.rotation = UINT8_C(17);
    return operation;
}

static intmod_status_t pack_decoy_chain(
    const intmod_program_t *const program,
    const intmod_descriptor_pack_options_t *const options,
    const size_t total_count,
    intmod_packed_program_t *const packed
)
{
    uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT];
    intmod_control_state_t control;
    const uint64_t initial_cookie = mix64(
        options->generation_seed ^ UINT64_C(0x6465636f795f6338)
    );
    size_t index;

    if (packed->decoy_count == (size_t)0) {
        return INTMOD_OK;
    }
    build_decoy_initial_key(options->generation_seed, initial_key);
    intmod_control_chain_initialize(
        &control,
        packed->decoy_pcs[0],
        initial_key,
        initial_cookie,
        (intmod_trap_kind_t)(
            packed->decoy_pcs[0] % (uint32_t)INTMOD_TRAP_COUNT
        )
    );
    packed->decoy_initial_control = control;

    for (index = (size_t)0; index < packed->decoy_count; ++index) {
        const uint32_t logical_pc = packed->decoy_pcs[index];
        const bool terminal = index == (packed->decoy_count - (size_t)1);
        const uint32_t next_pc = terminal ?
            (uint32_t)total_count : packed->decoy_pcs[index + (size_t)1];
        const intmod_trap_kind_t next_trap = terminal ?
            INTMOD_TRAP_BREAKPOINT :
            (intmod_trap_kind_t)(next_pc % (uint32_t)INTMOD_TRAP_COUNT);
        intmod_decoded_op_t descriptor;
        intmod_status_t status;

        if (control.logical_pc != logical_pc) {
            return INTMOD_ERROR_INTEGRITY;
        }
        (void)memset(&descriptor, 0, sizeof(descriptor));
        descriptor.semantic = decoy_operation(
            program,
            options->generation_seed,
            index,
            terminal
        );
        descriptor.backend = INTMOD_BACKEND_EMULATED;
        if (!terminal &&
            (options->backend_mode == INTMOD_DESCRIPTOR_BACKENDS_MIXED)) {
            status = intmod_backend_policy_select(
                &descriptor.semantic,
                index,
                &descriptor.backend
            );
            if (status != INTMOD_OK) {
                return status;
            }
        }
        if ((options->variant_mode == INTMOD_DESCRIPTOR_VARIANTS_GENERATED) &&
            (descriptor.backend == INTMOD_BACKEND_NATIVE) &&
            opcode_has_alternate_variant(descriptor.semantic.opcode)) {
            descriptor.semantic.auxiliary =
                (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;
        }
        if ((descriptor.backend == INTMOD_BACKEND_NATIVE) &&
            !intmod_x64_supports(&descriptor.semantic)) {
            return INTMOD_ERROR_INTEGRITY;
        }

        descriptor.trap = control.expected_trap;
        descriptor.key_contribution = operation_contribution(
            &descriptor.semantic,
            (size_t)logical_pc,
            initial_cookie
        );
        status = intmod_control_chain_encode_successor(
            &control,
            descriptor.trap,
            next_pc,
            next_trap,
            terminal,
            descriptor.key_contribution,
            total_count,
            &descriptor.encoded_successor
        );
        if (status != INTMOD_OK) {
            return status;
        }
        status = intmod_descriptor_codec_encode(
            &descriptor,
            &control,
            &packed->descriptors[logical_pc]
        );
        if (status != INTMOD_OK) {
            return status;
        }
        status = intmod_control_chain_advance(
            &control,
            descriptor.trap,
            descriptor.encoded_successor,
            descriptor.key_contribution,
            total_count
        );
        if (status != INTMOD_OK) {
            return status;
        }
    }
    packed->decoy_final_control = control;
    return INTMOD_OK;
}

void intmod_descriptor_pack_options_default(
    intmod_descriptor_pack_options_t *const options
)
{
    static const uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT] = {
        UINT32_C(0x7f4a7c15),
        UINT32_C(0x6a09e667),
        UINT32_C(0xbb67ae85),
        UINT32_C(0x3c6ef372)
    };

    if (options == NULL) {
        return;
    }
    (void)memcpy(options->initial_key, initial_key, sizeof(initial_key));
    options->initial_cookie = UINT64_C(0xa4093822299f31d0);
    options->backend_mode = INTMOD_DESCRIPTOR_BACKENDS_MIXED;
    options->variant_mode = INTMOD_DESCRIPTOR_VARIANTS_BASELINE;
    options->generation_seed = UINT64_C(0x4d42415f44454338);
    options->decoy_count = (size_t)0;
    options->mba_variant_budget = (size_t)0;
}

intmod_status_t intmod_descriptor_pack_program(
    const intmod_program_t *const program,
    const intmod_descriptor_pack_options_t *const options,
    intmod_packed_program_t *const packed
)
{
    size_t total_count;
    intmod_status_t status;

    if ((program == NULL) || (options == NULL) || (packed == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    status = intmod_program_validate(program);
    if (status != INTMOD_OK) {
        return status;
    }
    if ((options->backend_mode > INTMOD_DESCRIPTOR_BACKENDS_MIXED) ||
        (options->variant_mode > INTMOD_DESCRIPTOR_VARIANTS_GENERATED)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    if ((options->decoy_count > (program->count / (size_t)4)) ||
        (options->decoy_count >
            (INTMOD_PROGRAM_MAX_OPERATIONS - program->count)) ||
        (options->mba_variant_budget > program->count) ||
        ((options->variant_mode == INTMOD_DESCRIPTOR_VARIANTS_BASELINE) &&
            (options->mba_variant_budget != (size_t)0))) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    total_count = program->count + options->decoy_count;

    (void)memset(packed, 0, sizeof(*packed));
    status = build_layout(program->count, options, packed);
    if (status != INTMOD_OK) {
        return status;
    }
    status = pack_reachable_program(program, options, total_count, packed);
    if (status != INTMOD_OK) {
        return status;
    }
    status = pack_decoy_chain(program, options, total_count, packed);
    if (status != INTMOD_OK) {
        return status;
    }

    packed->image.version = INTMOD_DESCRIPTOR_IMAGE_VERSION;
    packed->image.descriptors = packed->descriptors;
    packed->image.count = total_count;
    packed->image.entry_pc = packed->reachable_pcs[0];
    (void)memcpy(
        packed->image.initial_key,
        options->initial_key,
        sizeof(packed->image.initial_key)
    );
    packed->image.initial_cookie = options->initial_cookie;
    packed->image.entry_trap = INTMOD_TRAP_BREAKPOINT;
    return INTMOD_OK;
}
