#include "intmod/arx.h"

static const intmod_arx_round_spec_t round_specs[] = {
    {0U, 1U, 2U, 3U, 4U,  7U, 19U, UINT64_C(0x9e3779b185ebca87)},
    {3U, 0U, 4U, 1U, 2U, 13U, 31U, UINT64_C(0xc2b2ae3d27d4eb4f)},
    {1U, 4U, 3U, 2U, 0U, 29U, 11U, UINT64_C(0x165667b19e3779f9)},
    {4U, 2U, 0U, 3U, 1U, 43U, 23U, UINT64_C(0x85ebca77c2b2ae63)},
    {2U, 3U, 1U, 0U, 4U, 17U, 37U, UINT64_C(0x27d4eb2f165667c5)},
    {0U, 2U, 4U, 1U, 3U,  5U, 47U, UINT64_C(0x94d049bb133111eb)},
    {4U, 1U, 3U, 0U, 2U, 41U,  9U, UINT64_C(0xbf58476d1ce4e5b9)},
    {2U, 0U, 1U, 4U, 3U, 23U, 53U, UINT64_C(0xd6e8feb86659fd93)},
    {1U, 3U, 0U, 4U, 2U, 31U,  7U, UINT64_C(0xa0761d6478bd642f)},
    {3U, 4U, 2U, 1U, 0U, 11U, 39U, UINT64_C(0xe7037ed1a0b428db)},
    {0U, 4U, 3U, 2U, 1U, 37U, 17U, UINT64_C(0x8ebc6af09c88c6e3)},
    {2U, 1U, 4U, 3U, 0U, 19U, 43U, UINT64_C(0x589965cc75374cc3)},
    {4U, 3U, 1U, 0U, 2U, 47U, 13U, UINT64_C(0x1d8e4e27c47d124f)},
    {1U, 0U, 2U, 4U, 3U,  3U, 29U, UINT64_C(0xeb44accab455d165)},
    {3U, 2U, 0U, 1U, 4U, 53U, 21U, UINT64_C(0x9ddfea08eb382d69)},
    {0U, 3U, 2U, 4U, 1U, 27U, 49U, UINT64_C(0xc6bc279692b5c323)},
    {4U, 0U, 3U, 1U, 2U,  9U, 35U, UINT64_C(0xdb4f0b9175ae2165)},
    {2U, 4U, 1U, 3U, 0U, 45U, 15U, UINT64_C(0xbbe0563303a4615f)}
};

_Static_assert(
    INTMOD_ARRAY_LENGTH(round_specs) == INTMOD_ARX_ROUND_COUNT,
    "ARX round count does not match its specification"
);

static uint64_t rotate_left(const uint64_t value, const uint8_t amount)
{
    const uint8_t count = (uint8_t)(amount & UINT8_C(63));

    if (count == UINT8_C(0)) {
        return value;
    }
    return (value << count) | (value >> (UINT8_C(64) - count));
}

void intmod_arx_apply(uint64_t state[INTMOD_VM_WORD_COUNT])
{
    size_t round_index;

    if (state == NULL) {
        return;
    }

    for (round_index = 0; round_index < INTMOD_ARX_ROUND_COUNT; ++round_index) {
        const intmod_arx_round_spec_t *const spec = &round_specs[round_index];
        uint64_t temporary;

        state[spec->add_destination] += rotate_left(
            state[spec->add_source],
            spec->add_rotation
        );
        state[spec->xor_destination] ^= state[spec->add_destination];
        state[spec->multiply_destination] *= spec->multiplier;
        state[spec->rotate_destination] = rotate_left(
            state[spec->rotate_destination],
            spec->word_rotation
        );

        temporary = state[spec->add_source];
        state[spec->add_source] = state[spec->multiply_destination];
        state[spec->multiply_destination] = temporary;
    }
}

const intmod_arx_round_spec_t *intmod_arx_round_spec(const size_t index)
{
    if (index >= INTMOD_ARX_ROUND_COUNT) {
        return NULL;
    }
    return &round_specs[index];
}
