#include "intmod/control_chain.h"
#include "intmod/descriptor_pack.h"
#include "intmod/descriptor_store.h"
#include "intmod/op_ir.h"
#include "test_cases.h"
#include "test_support.h"

#include <string.h>

static intmod_status_t build_descriptor_test_program(
    intmod_program_t *const program
)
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
    for (index = (size_t)0; index < INTMOD_ARRAY_LENGTH(operations); ++index) {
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

static bool operations_equal(
    const intmod_ir_op_t *const left,
    const intmod_ir_op_t *const right
)
{
    return (left->opcode == right->opcode) &&
        (left->destination == right->destination) &&
        (left->source == right->source) &&
        (left->auxiliary == right->auxiliary) &&
        (left->rotation == right->rotation) &&
        (left->immediate == right->immediate);
}

static bool operations_equal_ignoring_auxiliary(
    const intmod_ir_op_t *const left,
    const intmod_ir_op_t *const right
)
{
    return (left->opcode == right->opcode) &&
        (left->destination == right->destination) &&
        (left->source == right->source) &&
        (left->rotation == right->rotation) &&
        (left->immediate == right->immediate);
}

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

static void store_u64_le(uint8_t output[sizeof(uint64_t)], const uint64_t value)
{
    size_t index;

    for (index = (size_t)0; index < sizeof(uint64_t); ++index) {
        output[index] = (uint8_t)(value >> (unsigned int)(index * (size_t)8));
    }
}

static intmod_status_t walk_store(
    const intmod_descriptor_store_t *const store,
    const intmod_program_t *const program,
    intmod_control_state_t *const final_control
)
{
    intmod_control_state_t control;
    size_t step;
    intmod_status_t status;

    status = intmod_descriptor_store_initialize_control(store, &control);
    if (status != INTMOD_OK) {
        return status;
    }
    for (step = (size_t)0; step < program->count; ++step) {
        intmod_decoded_op_t descriptor;
        const intmod_ir_op_t *const expected = intmod_program_operation(
            program,
            control.logical_pc
        );

        if (expected == NULL) {
            return INTMOD_ERROR_INTEGRITY;
        }
        status = intmod_descriptor_store_decode(store, &control, &descriptor);
        if (status != INTMOD_OK) {
            return status;
        }
        if (!operations_equal(&descriptor.semantic, expected) ||
            (descriptor.backend != INTMOD_BACKEND_EMULATED) ||
            (descriptor.trap != control.expected_trap)) {
            return INTMOD_ERROR_INTEGRITY;
        }
        status = intmod_control_chain_advance(
            &control,
            descriptor.trap,
            descriptor.encoded_successor,
            descriptor.key_contribution,
            program->count
        );
        if (status != INTMOD_OK) {
            return status;
        }
    }
    if ((size_t)control.logical_pc != program->count) {
        return INTMOD_ERROR_INTEGRITY;
    }
    *final_control = control;
    return INTMOD_OK;
}

static void test_pack_decode_and_key_parity(void)
{
    intmod_program_t program;
    intmod_descriptor_pack_options_t options;
    intmod_packed_program_t packed;
    intmod_descriptor_store_t *store = NULL;
    intmod_control_state_t runtime_final;
    uint8_t immediate_bytes[sizeof(uint64_t)];

    INTMOD_TEST_CHECK(build_descriptor_test_program(&program) == INTMOD_OK);
    intmod_descriptor_pack_options_default(&options);
    options.backend_mode = INTMOD_DESCRIPTOR_BACKENDS_EMULATED;
    INTMOD_TEST_CHECK(
        intmod_descriptor_pack_program(&program, &options, &packed) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_descriptor_store_create(&packed.image, &store) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }
    INTMOD_TEST_CHECK(intmod_descriptor_store_count(store) == program.count);
    INTMOD_TEST_CHECK(
        walk_store(store, &program, &runtime_final) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        memcmp(
            &runtime_final,
            &packed.final_control,
            sizeof(runtime_final)
        ) == 0
    );

    store_u64_le(immediate_bytes, UINT64_C(0x9e3779b185ebca87));
    INTMOD_TEST_CHECK(
        !contains_bytes(
            (const uint8_t *)packed.descriptors,
            program.count * INTMOD_DESCRIPTOR_SIZE,
            immediate_bytes,
            sizeof(immediate_bytes)
        )
    );
    store_u64_le(
        immediate_bytes,
        INTMOD_FIELD_STEP_IMMEDIATE(UINT32_C(31337), UINT32_C(777))
    );
    INTMOD_TEST_CHECK(
        !contains_bytes(
            (const uint8_t *)packed.descriptors,
            program.count * INTMOD_DESCRIPTOR_SIZE,
            immediate_bytes,
            sizeof(immediate_bytes)
        )
    );
    store_u64_le(immediate_bytes, UINT64_C(4242));
    INTMOD_TEST_CHECK(
        !contains_bytes(
            (const uint8_t *)packed.descriptors,
            program.count * INTMOD_DESCRIPTOR_SIZE,
            immediate_bytes,
            sizeof(immediate_bytes)
        )
    );
    intmod_descriptor_store_destroy(store);
}

static void test_descriptor_corruption(void)
{
    intmod_program_t program;
    intmod_descriptor_pack_options_t options;
    intmod_packed_program_t packed;
    intmod_descriptor_store_t *store = NULL;
    size_t corrupted_index;

    INTMOD_TEST_CHECK(build_descriptor_test_program(&program) == INTMOD_OK);
    intmod_descriptor_pack_options_default(&options);
    options.backend_mode = INTMOD_DESCRIPTOR_BACKENDS_EMULATED;
    INTMOD_TEST_CHECK(
        intmod_descriptor_pack_program(&program, &options, &packed) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_descriptor_store_create(&packed.image, &store) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }

    for (corrupted_index = (size_t)0;
         corrupted_index < program.count;
         ++corrupted_index) {
        const size_t byte_index =
            (corrupted_index * (size_t)13) % INTMOD_DESCRIPTOR_SIZE;
        intmod_control_state_t control;
        size_t step;
        intmod_status_t status = INTMOD_OK;

        packed.descriptors[corrupted_index].bytes[byte_index] ^= UINT8_C(0x40);
        INTMOD_TEST_CHECK(
            intmod_descriptor_store_initialize_control(store, &control) ==
            INTMOD_OK
        );
        for (step = (size_t)0; step <= corrupted_index; ++step) {
            intmod_decoded_op_t descriptor;

            status = intmod_descriptor_store_decode(store, &control, &descriptor);
            if (status != INTMOD_OK) {
                break;
            }
            status = intmod_control_chain_advance(
                &control,
                descriptor.trap,
                descriptor.encoded_successor,
                descriptor.key_contribution,
                program.count
            );
            if (status != INTMOD_OK) {
                break;
            }
        }
        INTMOD_TEST_CHECK(status == INTMOD_ERROR_INTEGRITY);
        packed.descriptors[corrupted_index].bytes[byte_index] ^= UINT8_C(0x40);
    }

    {
        intmod_control_state_t wrong_control;
        intmod_decoded_op_t descriptor;

        INTMOD_TEST_CHECK(
            intmod_descriptor_store_initialize_control(store, &wrong_control) ==
            INTMOD_OK
        );
        wrong_control.descriptor_key[2] ^= UINT32_C(1);
        INTMOD_TEST_CHECK(
            intmod_descriptor_store_decode(
                store,
                &wrong_control,
                &descriptor
            ) == INTMOD_ERROR_INTEGRITY
        );
    }
    intmod_descriptor_store_destroy(store);
}

static void test_generated_variants_and_decoys(void)
{
    intmod_program_t program;
    intmod_descriptor_pack_options_t options;
    intmod_packed_program_t packed;
    intmod_packed_program_t repeated;
    intmod_descriptor_store_t *store = NULL;
    intmod_control_state_t control;
    bool occupied[INTMOD_PROGRAM_MAX_OPERATIONS] = {false};
    bool observed_gap = false;
    size_t index;

    INTMOD_TEST_CHECK(build_descriptor_test_program(&program) == INTMOD_OK);
    intmod_descriptor_pack_options_default(&options);
    options.variant_mode = INTMOD_DESCRIPTOR_VARIANTS_GENERATED;
    options.generation_seed = UINT64_C(0x123456789abcdef0);
    options.decoy_count = (size_t)2;
    options.mba_variant_budget = (size_t)1;
    INTMOD_TEST_CHECK(
        intmod_descriptor_pack_program(&program, &options, &packed) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_descriptor_pack_program(&program, &options, &repeated) ==
        INTMOD_OK
    );
    INTMOD_TEST_CHECK(repeated.image.count == packed.image.count);
    INTMOD_TEST_CHECK(
        memcmp(
            repeated.descriptors,
            packed.descriptors,
            packed.image.count * sizeof(packed.descriptors[0])
        ) == 0
    );
    INTMOD_TEST_CHECK(
        memcmp(
            repeated.reachable_pcs,
            packed.reachable_pcs,
            packed.reachable_count * sizeof(packed.reachable_pcs[0])
        ) == 0
    );
    INTMOD_TEST_CHECK(
        memcmp(
            repeated.decoy_pcs,
            packed.decoy_pcs,
            packed.decoy_count * sizeof(packed.decoy_pcs[0])
        ) == 0
    );
    INTMOD_TEST_CHECK(packed.reachable_count == program.count);
    INTMOD_TEST_CHECK(packed.decoy_count == (size_t)2);
    INTMOD_TEST_CHECK(packed.mba_variant_count == (size_t)1);
    INTMOD_TEST_CHECK(packed.image.count == (program.count + (size_t)2));
    INTMOD_TEST_CHECK(
        intmod_descriptor_store_create(&packed.image, &store) == INTMOD_OK
    );
    if (store == NULL) {
        return;
    }

    INTMOD_TEST_CHECK(
        intmod_descriptor_store_initialize_control(store, &control) == INTMOD_OK
    );
    for (index = (size_t)0; index < packed.reachable_count; ++index) {
        intmod_decoded_op_t descriptor;
        const intmod_ir_op_t *const expected =
            intmod_program_operation(&program, index);

        INTMOD_TEST_CHECK(control.logical_pc == packed.reachable_pcs[index]);
        INTMOD_TEST_CHECK(!occupied[control.logical_pc]);
        occupied[control.logical_pc] = true;
        if (control.logical_pc != (uint32_t)index) {
            observed_gap = true;
        }
        INTMOD_TEST_CHECK(
            intmod_descriptor_store_decode(store, &control, &descriptor) ==
            INTMOD_OK
        );
        INTMOD_TEST_CHECK(expected != NULL);
        if (expected != NULL) {
            INTMOD_TEST_CHECK(
                operations_equal_ignoring_auxiliary(
                    &descriptor.semantic,
                    expected
                )
            );
        }
        INTMOD_TEST_CHECK(
            intmod_control_chain_advance(
                &control,
                descriptor.trap,
                descriptor.encoded_successor,
                descriptor.key_contribution,
                packed.image.count
            ) == INTMOD_OK
        );
    }
    INTMOD_TEST_CHECK(observed_gap);
    INTMOD_TEST_CHECK((size_t)control.logical_pc == packed.image.count);
    INTMOD_TEST_CHECK(
        memcmp(&control, &packed.final_control, sizeof(control)) == 0
    );

    control = packed.decoy_initial_control;
    for (index = (size_t)0; index < packed.decoy_count; ++index) {
        intmod_decoded_op_t descriptor;
        const bool terminal = index == (packed.decoy_count - (size_t)1);

        INTMOD_TEST_CHECK(control.logical_pc == packed.decoy_pcs[index]);
        INTMOD_TEST_CHECK(!occupied[control.logical_pc]);
        occupied[control.logical_pc] = true;
        INTMOD_TEST_CHECK(
            intmod_descriptor_store_decode(store, &control, &descriptor) ==
            INTMOD_OK
        );
        INTMOD_TEST_CHECK(
            (descriptor.semantic.opcode == INTMOD_OP_FINISH) == terminal
        );
        INTMOD_TEST_CHECK(
            intmod_control_chain_advance(
                &control,
                descriptor.trap,
                descriptor.encoded_successor,
                descriptor.key_contribution,
                packed.image.count
            ) == INTMOD_OK
        );
    }
    INTMOD_TEST_CHECK((size_t)control.logical_pc == packed.image.count);
    INTMOD_TEST_CHECK(
        memcmp(&control, &packed.decoy_final_control, sizeof(control)) == 0
    );
    for (index = (size_t)0; index < packed.image.count; ++index) {
        INTMOD_TEST_CHECK(occupied[index]);
    }
    intmod_descriptor_store_destroy(store);

    options.decoy_count = (program.count / (size_t)4) + (size_t)1;
    INTMOD_TEST_CHECK(
        intmod_descriptor_pack_program(&program, &options, &packed) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
}

void intmod_test_descriptor_store(void)
{
    intmod_descriptor_image_t invalid_image;
    intmod_descriptor_store_t *store = NULL;

    (void)memset(&invalid_image, 0, sizeof(invalid_image));
    INTMOD_TEST_CHECK(
        intmod_descriptor_store_create(&invalid_image, &store) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
    INTMOD_TEST_CHECK(store == NULL);
    test_pack_decode_and_key_parity();
    test_descriptor_corruption();
    test_generated_variants_and_decoys();
}
