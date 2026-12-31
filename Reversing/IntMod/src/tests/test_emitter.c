#include "intmod/code_arena.h"
#include "intmod/op_ir.h"
#include "intmod/x64_emitter.h"
#include "test_cases.h"
#include "test_support.h"

#include <string.h>

static intmod_ir_op_t rotate_operation(
    const uint8_t destination,
    const uint8_t rotation
)
{
    const intmod_ir_op_t operation = {
        .opcode = INTMOD_OP_ROTATE,
        .destination = destination,
        .source = UINT8_C(0),
        .auxiliary = UINT8_C(0),
        .rotation = rotation,
        .immediate = UINT64_C(0)
    };

    return operation;
}

static bool emission_equals(
    const intmod_x64_emission_t *const emission,
    const uint8_t *const expected,
    const size_t expected_length
)
{
    return (emission != NULL) && (expected != NULL) &&
        (emission->length == expected_length) &&
        (memcmp(emission->bytes, expected, expected_length) == 0);
}

static void test_emitter_buffer(void)
{
    intmod_ir_op_t operation = rotate_operation(UINT8_C(0), UINT8_C(19));
    intmod_x64_emission_t emission;
    intmod_x64_lowering_t lowering;
    static const uint8_t expected_r8[] = {
        UINT8_C(0x49), UINT8_C(0xc1), UINT8_C(0xc0), UINT8_C(19)
    };
    static const uint8_t expected_r12[] = {
        UINT8_C(0x49), UINT8_C(0xc1), UINT8_C(0xc4), UINT8_C(7)
    };

    INTMOD_TEST_CHECK(intmod_x64_supports(&operation));
    INTMOD_TEST_CHECK(intmod_x64_emit(&operation, &emission) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        emission_equals(&emission, expected_r8, sizeof(expected_r8))
    );

    operation = rotate_operation(UINT8_C(4), UINT8_C(7));
    INTMOD_TEST_CHECK(intmod_x64_emit(&operation, &emission) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        emission_equals(&emission, expected_r12, sizeof(expected_r12))
    );

    operation.opcode = INTMOD_OP_FIELD_STEP;
    operation.immediate = UINT64_C(7);
    INTMOD_TEST_CHECK(!intmod_x64_supports(&operation));
    INTMOD_TEST_CHECK(
        intmod_x64_emit(&operation, &emission) == INTMOD_ERROR_UNSUPPORTED
    );
    INTMOD_TEST_CHECK(
        intmod_x64_lower(&operation, &lowering) == INTMOD_ERROR_UNSUPPORTED
    );
    INTMOD_TEST_CHECK(
        intmod_x64_emit(NULL, &emission) == INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(
        intmod_x64_emit(&operation, NULL) == INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(
        intmod_x64_lower(NULL, &lowering) == INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(
        intmod_x64_lower(&operation, NULL) == INTMOD_ERROR_INVALID_ARGUMENT
    );
}

static void test_arx_lowerings(void)
{
    intmod_ir_op_t operation = {
        .opcode = INTMOD_OP_ADD_ROL,
        .destination = UINT8_C(0),
        .source = UINT8_C(1),
        .auxiliary = UINT8_C(0),
        .rotation = UINT8_C(7),
        .immediate = UINT64_C(0)
    };
    intmod_x64_lowering_t lowering;
    intmod_x64_emission_t emission;
    static const uint8_t add_copy[] = {
        UINT8_C(0x4d), UINT8_C(0x8b), UINT8_C(0xf9)
    };
    static const uint8_t add_rotate[] = {
        UINT8_C(0x49), UINT8_C(0xc1), UINT8_C(0xc7), UINT8_C(7)
    };
    static const uint8_t add_finish[] = {
        UINT8_C(0x4d), UINT8_C(0x01), UINT8_C(0xf8)
    };
    static const uint8_t xor_direct[] = {
        UINT8_C(0x4d), UINT8_C(0x31), UINT8_C(0xc2)
    };
    static const uint8_t multiply_load[] = {
        UINT8_C(0x49), UINT8_C(0xbf), UINT8_C(0x87), UINT8_C(0xca),
        UINT8_C(0xeb), UINT8_C(0x85), UINT8_C(0xb1), UINT8_C(0x79),
        UINT8_C(0x37), UINT8_C(0x9e)
    };
    static const uint8_t multiply_finish[] = {
        UINT8_C(0x4d), UINT8_C(0x0f), UINT8_C(0xaf), UINT8_C(0xdf)
    };
    static const uint8_t swap_words[] = {
        UINT8_C(0x4d), UINT8_C(0x87), UINT8_C(0xd9)
    };

    INTMOD_TEST_CHECK(intmod_x64_supports(&operation));
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(lowering.count == (size_t)3);
    INTMOD_TEST_CHECK(lowering.uses_scratch_register);
    INTMOD_TEST_CHECK(
        emission_equals(&lowering.instructions[0], add_copy, sizeof(add_copy))
    );
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[1],
            add_rotate,
            sizeof(add_rotate)
        )
    );
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[2],
            add_finish,
            sizeof(add_finish)
        )
    );
    INTMOD_TEST_CHECK(
        intmod_x64_emit(&operation, &emission) == INTMOD_ERROR_UNSUPPORTED
    );

    operation.opcode = INTMOD_OP_XOR_ROL;
    operation.destination = UINT8_C(2);
    operation.source = UINT8_C(0);
    operation.rotation = UINT8_C(0);
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(lowering.count == (size_t)1);
    INTMOD_TEST_CHECK(!lowering.uses_scratch_register);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[0],
            xor_direct,
            sizeof(xor_direct)
        )
    );

    operation.opcode = INTMOD_OP_MUL_ODD;
    operation.destination = UINT8_C(3);
    operation.source = UINT8_C(0);
    operation.immediate = UINT64_C(0x9e3779b185ebca87);
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(lowering.count == (size_t)2);
    INTMOD_TEST_CHECK(lowering.uses_scratch_register);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[0],
            multiply_load,
            sizeof(multiply_load)
        )
    );
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[1],
            multiply_finish,
            sizeof(multiply_finish)
        )
    );

    operation.opcode = INTMOD_OP_SWAP;
    operation.destination = UINT8_C(1);
    operation.source = UINT8_C(3);
    operation.rotation = UINT8_C(0);
    operation.immediate = UINT64_C(0);
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(lowering.count == (size_t)1);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[0],
            swap_words,
            sizeof(swap_words)
        )
    );
}

static void test_variant_lowerings(void)
{
    intmod_ir_op_t operation = {
        .opcode = INTMOD_OP_ADD_ROL,
        .destination = UINT8_C(0),
        .source = UINT8_C(1),
        .auxiliary = (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE,
        .rotation = UINT8_C(7),
        .immediate = UINT64_C(0)
    };
    intmod_x64_lowering_t lowering;
    static const uint8_t alternate_add[] = {
        UINT8_C(0x4d), UINT8_C(0x03), UINT8_C(0xc7)
    };
    static const uint8_t mba_not[] = {
        UINT8_C(0x49), UINT8_C(0xf7), UINT8_C(0xd7)
    };
    static const uint8_t mba_sub[] = {
        UINT8_C(0x4d), UINT8_C(0x29), UINT8_C(0xf8)
    };
    static const uint8_t mba_decrement[] = {
        UINT8_C(0x49), UINT8_C(0xff), UINT8_C(0xc8)
    };
    static const uint8_t alternate_xor[] = {
        UINT8_C(0x4d), UINT8_C(0x33), UINT8_C(0xd0)
    };
    static const uint8_t mba_and[] = {
        UINT8_C(0x4d), UINT8_C(0x21), UINT8_C(0xc7)
    };
    static const uint8_t mba_or[] = {
        UINT8_C(0x4d), UINT8_C(0x09), UINT8_C(0xc2)
    };
    static const uint8_t alternate_rotate[] = {
        UINT8_C(0x49), UINT8_C(0xc1), UINT8_C(0xcc), UINT8_C(57)
    };
    static const uint8_t alternate_swap[] = {
        UINT8_C(0x4d), UINT8_C(0x87), UINT8_C(0xcb)
    };
    static const uint8_t mba_swap_first[] = {
        UINT8_C(0x4d), UINT8_C(0x31), UINT8_C(0xd9)
    };
    static const uint8_t mba_swap_second[] = {
        UINT8_C(0x4d), UINT8_C(0x31), UINT8_C(0xcb)
    };

    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(lowering.count == (size_t)3);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[2],
            alternate_add,
            sizeof(alternate_add)
        )
    );

    operation.auxiliary = (uint8_t)INTMOD_ARX_VARIANT_MBA;
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        lowering.count == INTMOD_X64_MAX_LOWERED_INSTRUCTIONS
    );
    INTMOD_TEST_CHECK(lowering.uses_scratch_register);
    INTMOD_TEST_CHECK(
        emission_equals(&lowering.instructions[2], mba_not, sizeof(mba_not))
    );
    INTMOD_TEST_CHECK(
        emission_equals(&lowering.instructions[3], mba_sub, sizeof(mba_sub))
    );
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[4],
            mba_decrement,
            sizeof(mba_decrement)
        )
    );

    operation.opcode = INTMOD_OP_XOR_ROL;
    operation.destination = UINT8_C(2);
    operation.source = UINT8_C(0);
    operation.rotation = UINT8_C(0);
    operation.auxiliary = (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[0],
            alternate_xor,
            sizeof(alternate_xor)
        )
    );
    operation.auxiliary = (uint8_t)INTMOD_ARX_VARIANT_MBA;
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(lowering.count == (size_t)4);
    INTMOD_TEST_CHECK(
        emission_equals(&lowering.instructions[1], mba_and, sizeof(mba_and))
    );
    INTMOD_TEST_CHECK(
        emission_equals(&lowering.instructions[2], mba_or, sizeof(mba_or))
    );
    operation.rotation = UINT8_C(1);
    INTMOD_TEST_CHECK(!intmod_x64_supports(&operation));

    operation.opcode = INTMOD_OP_ROTATE;
    operation.destination = UINT8_C(4);
    operation.rotation = UINT8_C(7);
    operation.auxiliary = (uint8_t)INTMOD_ARX_VARIANT_ALTERNATE;
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[0],
            alternate_rotate,
            sizeof(alternate_rotate)
        )
    );

    operation.opcode = INTMOD_OP_SWAP;
    operation.destination = UINT8_C(1);
    operation.source = UINT8_C(3);
    operation.rotation = UINT8_C(0);
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[0],
            alternate_swap,
            sizeof(alternate_swap)
        )
    );
    operation.auxiliary = (uint8_t)INTMOD_ARX_VARIANT_MBA;
    INTMOD_TEST_CHECK(intmod_x64_lower(&operation, &lowering) == INTMOD_OK);
    INTMOD_TEST_CHECK(lowering.count == (size_t)3);
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[0],
            mba_swap_first,
            sizeof(mba_swap_first)
        )
    );
    INTMOD_TEST_CHECK(
        emission_equals(
            &lowering.instructions[1],
            mba_swap_second,
            sizeof(mba_swap_second)
        )
    );
}

static void test_code_slot_lifecycle(void)
{
    intmod_code_arena_t *arena = NULL;
    intmod_code_slot_t *slot = NULL;
    intmod_ir_op_t operation = rotate_operation(UINT8_C(2), UINT8_C(11));
    intmod_x64_emission_t emission;
    intmod_x64_emission_t invalid_emission;
    uint8_t snapshot[INTMOD_CODE_SLOT_SIZE];

    INTMOD_TEST_CHECK(
        intmod_code_arena_create((size_t)0, &arena) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
    INTMOD_TEST_CHECK(intmod_code_arena_create((size_t)2, &arena) == INTMOD_OK);
    if (arena == NULL) {
        return;
    }

    INTMOD_TEST_CHECK(
        intmod_code_arena_get_slot(arena, (size_t)0, &slot) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(slot != NULL);
    if (slot == NULL) {
        intmod_code_arena_destroy(arena);
        return;
    }
    INTMOD_TEST_CHECK(
        intmod_code_arena_get_slot(arena, (size_t)2, &slot) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
    INTMOD_TEST_CHECK(intmod_code_slot_state(slot) == INTMOD_CODE_SLOT_RETIRED);
    INTMOD_TEST_CHECK(intmod_code_slot_entry(slot) != NULL);
    INTMOD_TEST_CHECK(
        intmod_code_slot_snapshot(slot, snapshot, sizeof(snapshot)) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(snapshot[0] == UINT8_C(0xcc));
    INTMOD_TEST_CHECK(
        intmod_code_slot_snapshot(
            slot,
            snapshot,
            INTMOD_CODE_SLOT_SIZE - (size_t)1
        ) == INTMOD_ERROR_OUT_OF_RANGE
    );

    INTMOD_TEST_CHECK(intmod_x64_emit(&operation, &emission) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_code_slot_materialize(slot, &emission) ==
        INTMOD_ERROR_INVALID_STATE
    );
    INTMOD_TEST_CHECK(
        intmod_code_slot_arm(slot, INTMOD_TRAP_ILLEGAL_INSTRUCTION) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(intmod_code_slot_state(slot) == INTMOD_CODE_SLOT_ARMED);
    INTMOD_TEST_CHECK(
        intmod_code_slot_snapshot(slot, snapshot, sizeof(snapshot)) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(snapshot[0] == UINT8_C(0x0f));
    INTMOD_TEST_CHECK(snapshot[1] == UINT8_C(0x0b));
    INTMOD_TEST_CHECK(intmod_code_slot_retire(slot) == INTMOD_OK);

    INTMOD_TEST_CHECK(
        intmod_code_slot_arm(slot, INTMOD_TRAP_BREAKPOINT) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_code_slot_materialize(slot, &emission) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_code_slot_state(slot) == INTMOD_CODE_SLOT_MATERIALIZED
    );
    INTMOD_TEST_CHECK(
        intmod_code_slot_snapshot(slot, snapshot, sizeof(snapshot)) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        memcmp(snapshot, emission.bytes, emission.length) == 0
    );

    INTMOD_TEST_CHECK(intmod_code_slot_retire(slot) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_code_slot_arm(slot, INTMOD_TRAP_BREAKPOINT) == INTMOD_OK
    );
    invalid_emission = emission;
    invalid_emission.length = INTMOD_X64_MAX_INSTRUCTION_LENGTH + (size_t)1;
    INTMOD_TEST_CHECK(
        intmod_code_slot_materialize(slot, &invalid_emission) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
    invalid_emission.length = (size_t)0;
    INTMOD_TEST_CHECK(
        intmod_code_slot_materialize(slot, &invalid_emission) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
    INTMOD_TEST_CHECK(intmod_code_slot_retire(slot) == INTMOD_OK);
    INTMOD_TEST_CHECK(intmod_code_slot_state(slot) == INTMOD_CODE_SLOT_RETIRED);
    INTMOD_TEST_CHECK(
        intmod_code_slot_snapshot(slot, snapshot, sizeof(snapshot)) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(snapshot[0] == UINT8_C(0xcc));
    INTMOD_TEST_CHECK(
        memcmp(snapshot, emission.bytes, emission.length) != 0
    );
    INTMOD_TEST_CHECK(
        intmod_code_slot_retire(slot) == INTMOD_ERROR_INVALID_STATE
    );

    intmod_code_arena_destroy(arena);
}

void intmod_test_emitter(void)
{
    test_emitter_buffer();
    test_arx_lowerings();
    test_variant_lowerings();
    test_code_slot_lifecycle();
}
