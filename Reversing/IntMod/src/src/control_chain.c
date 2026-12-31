#include "intmod/control_chain.h"

#include <string.h>

#define INTMOD_SUCCESSOR_PC_MASK UINT32_C(0x0000ffff)
#define INTMOD_SUCCESSOR_TRAP_SHIFT 16U
#define INTMOD_SUCCESSOR_TRAP_MASK UINT32_C(0x00030000)
#define INTMOD_SUCCESSOR_TERMINAL UINT32_C(0x00040000)
#define INTMOD_SUCCESSOR_CHECK_SHIFT 19U
#define INTMOD_SUCCESSOR_CHECK_MASK UINT32_C(0xfff80000)
#define INTMOD_SUCCESSOR_CHECK_VALUE_MASK UINT32_C(0x00001fff)

static uint64_t rotate_left_64(const uint64_t value, const unsigned int count)
{
    return (value << count) | (value >> (64U - count));
}

static uint64_t mix64(uint64_t value)
{
    value ^= value >> 30U;
    value *= UINT64_C(0xbf58476d1ce4e5b9);
    value ^= value >> 27U;
    value *= UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31U);
}

static uint64_t control_seed(
    const intmod_control_state_t *const control,
    const intmod_trap_kind_t observed_trap,
    const uint64_t key_contribution
)
{
    uint64_t seed = control->transition_cookie ^ key_contribution;
    size_t index;

    seed ^= (uint64_t)control->logical_pc << 32U;
    seed ^= (uint64_t)observed_trap * UINT64_C(0xd6e8feb86659fd93);
    for (index = (size_t)0; index < INTMOD_CONTROL_KEY_WORD_COUNT; ++index) {
        seed = mix64(
            seed ^ ((uint64_t)control->descriptor_key[index] <<
                ((index & (size_t)1) * 32U)) ^
            (UINT64_C(0x9e3779b97f4a7c15) * (uint64_t)(index + (size_t)1))
        );
    }
    return seed;
}

static uint32_t successor_mask(
    const intmod_control_state_t *const control,
    const intmod_trap_kind_t observed_trap,
    const uint64_t key_contribution
)
{
    const uint64_t mixed = mix64(
        control_seed(control, observed_trap, key_contribution) ^
        UINT64_C(0xa0761d6478bd642f)
    );

    return (uint32_t)mixed ^ (uint32_t)(mixed >> 32U);
}

static uint32_t successor_check(
    const intmod_control_state_t *const control,
    const intmod_trap_kind_t observed_trap,
    const uint64_t key_contribution,
    const uint32_t next_pc,
    const intmod_trap_kind_t next_trap,
    const bool terminal
)
{
    uint64_t value = control_seed(control, observed_trap, key_contribution);

    value ^= (uint64_t)next_pc * UINT64_C(0x9e3779b185ebca87);
    value ^= (uint64_t)next_trap << 57U;
    if (terminal) {
        value ^= UINT64_C(0xe7037ed1a0b428db);
    }
    return (uint32_t)mix64(value) & INTMOD_SUCCESSOR_CHECK_VALUE_MASK;
}

static void update_control_key(
    intmod_control_state_t *const control,
    const intmod_trap_kind_t observed_trap,
    const uint32_t encoded_successor,
    const uint64_t key_contribution
)
{
    uint32_t next_key[INTMOD_CONTROL_KEY_WORD_COUNT];
    uint64_t seed = control_seed(control, observed_trap, key_contribution) ^
        (uint64_t)encoded_successor;
    size_t index;

    for (index = (size_t)0; index < INTMOD_CONTROL_KEY_WORD_COUNT; ++index) {
        const uint64_t adjacent =
            ((uint64_t)control->descriptor_key[index] << 32U) |
            (uint64_t)control->descriptor_key[
                (index + (size_t)1) % INTMOD_CONTROL_KEY_WORD_COUNT
            ];
        const uint64_t mixed = mix64(
            seed ^ adjacent ^
            (UINT64_C(0x8ebc6af09c88c6e3) * (uint64_t)(index + (size_t)1))
        );

        next_key[index] = (uint32_t)mixed ^ (uint32_t)(mixed >> 32U);
        seed = rotate_left_64(seed + mixed, 11U + (unsigned int)(index * 7U));
    }
    control->transition_cookie = mix64(
        seed ^ control->transition_cookie ^ key_contribution ^
        ((uint64_t)encoded_successor << 17U)
    );
    for (index = (size_t)0; index < INTMOD_CONTROL_KEY_WORD_COUNT; ++index) {
        control->descriptor_key[index] = next_key[index];
    }
}

void intmod_control_chain_initialize(
    intmod_control_state_t *const control,
    const uint32_t entry_pc,
    const uint32_t initial_key[INTMOD_CONTROL_KEY_WORD_COUNT],
    const uint64_t initial_cookie,
    const intmod_trap_kind_t entry_trap
)
{
    if ((control == NULL) || (initial_key == NULL) ||
        (entry_trap >= INTMOD_TRAP_COUNT)) {
        return;
    }

    (void)memset(control, 0, sizeof(*control));
    control->logical_pc = entry_pc;
    for (size_t index = (size_t)0;
         index < INTMOD_CONTROL_KEY_WORD_COUNT;
         ++index) {
        control->descriptor_key[index] = initial_key[index];
    }
    control->transition_cookie = initial_cookie;
    control->active_slot = (size_t)0;
    control->expected_trap = entry_trap;
}

intmod_status_t intmod_control_chain_encode_successor(
    const intmod_control_state_t *const control,
    const intmod_trap_kind_t observed_trap,
    const uint32_t next_pc,
    const intmod_trap_kind_t next_trap,
    const bool terminal,
    const uint64_t key_contribution,
    const size_t descriptor_count,
    uint32_t *const encoded_successor
)
{
    uint32_t clear_successor;
    uint32_t check;

    if ((control == NULL) || (encoded_successor == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((descriptor_count == (size_t)0) ||
        (descriptor_count > (size_t)INTMOD_SUCCESSOR_PC_MASK) ||
        ((size_t)control->logical_pc >= descriptor_count) ||
        (observed_trap >= INTMOD_TRAP_COUNT) ||
        (next_trap >= INTMOD_TRAP_COUNT)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    if (observed_trap != control->expected_trap) {
        return INTMOD_ERROR_INTEGRITY;
    }
    if ((terminal && ((size_t)next_pc != descriptor_count)) ||
        (!terminal && ((size_t)next_pc >= descriptor_count))) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    check = successor_check(
        control,
        observed_trap,
        key_contribution,
        next_pc,
        next_trap,
        terminal
    );
    clear_successor = next_pc & INTMOD_SUCCESSOR_PC_MASK;
    clear_successor |= (uint32_t)next_trap << INTMOD_SUCCESSOR_TRAP_SHIFT;
    if (terminal) {
        clear_successor |= INTMOD_SUCCESSOR_TERMINAL;
    }
    clear_successor |= check << INTMOD_SUCCESSOR_CHECK_SHIFT;
    *encoded_successor = clear_successor ^ successor_mask(
        control,
        observed_trap,
        key_contribution
    );
    return INTMOD_OK;
}

intmod_status_t intmod_control_chain_advance(
    intmod_control_state_t *const control,
    const intmod_trap_kind_t observed_trap,
    const uint32_t encoded_successor,
    const uint64_t key_contribution,
    const size_t descriptor_count
)
{
    intmod_control_state_t next;
    uint32_t clear_successor;
    uint32_t next_pc;
    uint32_t stored_check;
    uint32_t expected_check;
    intmod_trap_kind_t next_trap;
    bool terminal;

    if (control == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if ((descriptor_count == (size_t)0) ||
        (descriptor_count > (size_t)INTMOD_SUCCESSOR_PC_MASK) ||
        ((size_t)control->logical_pc >= descriptor_count) ||
        (observed_trap >= INTMOD_TRAP_COUNT)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    if (observed_trap != control->expected_trap) {
        return INTMOD_ERROR_INTEGRITY;
    }

    clear_successor = encoded_successor ^ successor_mask(
        control,
        observed_trap,
        key_contribution
    );
    next_pc = clear_successor & INTMOD_SUCCESSOR_PC_MASK;
    next_trap = (intmod_trap_kind_t)(
        (clear_successor & INTMOD_SUCCESSOR_TRAP_MASK) >>
        INTMOD_SUCCESSOR_TRAP_SHIFT
    );
    terminal = (clear_successor & INTMOD_SUCCESSOR_TERMINAL) != UINT32_C(0);
    stored_check = (clear_successor & INTMOD_SUCCESSOR_CHECK_MASK) >>
        INTMOD_SUCCESSOR_CHECK_SHIFT;

    if (next_trap >= INTMOD_TRAP_COUNT) {
        return INTMOD_ERROR_INTEGRITY;
    }
    if ((terminal && ((size_t)next_pc != descriptor_count)) ||
        (!terminal && ((size_t)next_pc >= descriptor_count))) {
        return INTMOD_ERROR_INTEGRITY;
    }
    expected_check = successor_check(
        control,
        observed_trap,
        key_contribution,
        next_pc,
        next_trap,
        terminal
    );
    if (stored_check != expected_check) {
        return INTMOD_ERROR_INTEGRITY;
    }

    next = *control;
    update_control_key(
        &next,
        observed_trap,
        encoded_successor,
        key_contribution
    );
    next.logical_pc = next_pc;
    next.expected_trap = next_trap;
    *control = next;
    return INTMOD_OK;
}
