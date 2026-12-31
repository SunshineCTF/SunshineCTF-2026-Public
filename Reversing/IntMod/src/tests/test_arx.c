#include "author_math.h"
#include "intmod/arx.h"
#include "intmod/field.h"
#include "test_cases.h"
#include "test_fixture.h"
#include "test_support.h"

#include <string.h>

static uint64_t test_prng_next(uint64_t *const state)
{
    *state += UINT64_C(0x9e3779b97f4a7c15);
    {
        uint64_t value = *state;

        value = (value ^ (value >> 30U)) * UINT64_C(0xbf58476d1ce4e5b9);
        value = (value ^ (value >> 27U)) * UINT64_C(0x94d049bb133111eb);
        return value ^ (value >> 31U);
    }
}

static bool transform_candidate(
    const uint8_t candidate[INTMOD_FLAG_LENGTH],
    uint8_t transformed[INTMOD_PADDED_LENGTH]
)
{
    uint64_t state[INTMOD_VM_WORD_COUNT];

    if (intmod_arx_pad_input(candidate, INTMOD_FLAG_LENGTH, state) != INTMOD_OK) {
        return false;
    }
    intmod_arx_apply(state);
    intmod_arx_words_to_bytes(state, transformed);
    return true;
}

static bool candidate_matches(
    const uint8_t candidate[INTMOD_FLAG_LENGTH],
    const uint32_t points[INTMOD_PADDED_LENGTH],
    const uint32_t targets[INTMOD_PADDED_LENGTH]
)
{
    uint8_t transformed[INTMOD_PADDED_LENGTH];
    uint32_t mismatch = UINT32_C(0);
    size_t index;

    if (!transform_candidate(candidate, transformed)) {
        return false;
    }

    for (index = 0; index < INTMOD_PADDED_LENGTH; ++index) {
        mismatch |= intmod_field_evaluate(
            transformed,
            INTMOD_PADDED_LENGTH,
            points[index]
        ) ^ targets[index];
    }
    return mismatch == UINT32_C(0);
}

static void test_round_specifications(void)
{
    size_t round_index;

    for (round_index = 0; round_index < INTMOD_ARX_ROUND_COUNT; ++round_index) {
        const intmod_arx_round_spec_t *const spec =
            intmod_arx_round_spec(round_index);

        INTMOD_TEST_CHECK(spec != NULL);
        if (spec == NULL) {
            continue;
        }
        INTMOD_TEST_CHECK(spec->add_destination < INTMOD_VM_WORD_COUNT);
        INTMOD_TEST_CHECK(spec->add_source < INTMOD_VM_WORD_COUNT);
        INTMOD_TEST_CHECK(spec->xor_destination < INTMOD_VM_WORD_COUNT);
        INTMOD_TEST_CHECK(spec->multiply_destination < INTMOD_VM_WORD_COUNT);
        INTMOD_TEST_CHECK(spec->rotate_destination < INTMOD_VM_WORD_COUNT);
        INTMOD_TEST_CHECK(spec->add_rotation > UINT8_C(0));
        INTMOD_TEST_CHECK(spec->add_rotation < UINT8_C(64));
        INTMOD_TEST_CHECK(spec->word_rotation > UINT8_C(0));
        INTMOD_TEST_CHECK(spec->word_rotation < UINT8_C(64));
        INTMOD_TEST_CHECK((spec->multiplier & UINT64_C(1)) == UINT64_C(1));
    }
    INTMOD_TEST_CHECK(intmod_arx_round_spec(INTMOD_ARX_ROUND_COUNT) == NULL);
}

static void test_randomized_round_trips(void)
{
    uint64_t random_state = UINT64_C(0x243f6a8885a308d3);
    size_t trial;

    for (trial = 0; trial < (size_t)10000; ++trial) {
        uint64_t original[INTMOD_VM_WORD_COUNT];
        uint64_t transformed[INTMOD_VM_WORD_COUNT];
        size_t word;

        for (word = 0; word < INTMOD_VM_WORD_COUNT; ++word) {
            original[word] = test_prng_next(&random_state);
            transformed[word] = original[word];
        }

        intmod_arx_apply(transformed);
        INTMOD_TEST_CHECK(intmod_author_arx_inverse(transformed) == INTMOD_OK);
        INTMOD_TEST_CHECK(memcmp(original, transformed, sizeof(original)) == 0);
    }
}

static void test_full_flag_pipeline(void)
{
    uint8_t transformed[INTMOD_PADDED_LENGTH];
    uint8_t interpolated_bytes[INTMOD_PADDED_LENGTH];
    uint8_t recovered_flag[INTMOD_FLAG_LENGTH];
    uint8_t mutation[INTMOD_FLAG_LENGTH];
    uint8_t invalid_padding[INTMOD_PADDED_LENGTH];
    uint64_t recovered_state[INTMOD_VM_WORD_COUNT];
    uint32_t points[INTMOD_PADDED_LENGTH];
    uint32_t targets[INTMOD_PADDED_LENGTH];
    uint32_t interpolated[INTMOD_PADDED_LENGTH];
    size_t recovered_length = (size_t)0;
    size_t index;

    INTMOD_TEST_CHECK(transform_candidate(intmod_test_expected_flag, transformed));
    INTMOD_TEST_CHECK(
        intmod_author_build_targets(
            transformed,
            INTMOD_PADDED_LENGTH,
            INTMOD_AUTHOR_POINT_SEED,
            points,
            targets
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        candidate_matches(intmod_test_expected_flag, points, targets)
    );

    for (index = 0; index < INTMOD_FLAG_LENGTH; ++index) {
        (void)memcpy(mutation, intmod_test_expected_flag, INTMOD_FLAG_LENGTH);
        mutation[index] ^= UINT8_C(0x5a);
        INTMOD_TEST_CHECK(!candidate_matches(mutation, points, targets));
    }

    INTMOD_TEST_CHECK(
        intmod_author_interpolate(
            points,
            targets,
            INTMOD_PADDED_LENGTH,
            interpolated
        ) == INTMOD_OK
    );
    for (index = 0; index < INTMOD_PADDED_LENGTH; ++index) {
        INTMOD_TEST_CHECK(interpolated[index] <= (uint32_t)UINT8_MAX);
        interpolated_bytes[index] = (uint8_t)interpolated[index];
        INTMOD_TEST_CHECK(interpolated_bytes[index] == transformed[index]);
    }

    intmod_arx_bytes_to_words(interpolated_bytes, recovered_state);
    INTMOD_TEST_CHECK(intmod_author_arx_inverse(recovered_state) == INTMOD_OK);
    INTMOD_TEST_CHECK(
        intmod_author_unpad(
            recovered_state,
            recovered_flag,
            sizeof(recovered_flag),
            &recovered_length
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(recovered_length == INTMOD_FLAG_LENGTH);
    INTMOD_TEST_CHECK(
        memcmp(
            recovered_flag,
            intmod_test_expected_flag,
            INTMOD_FLAG_LENGTH
        ) == 0
    );

    intmod_arx_words_to_bytes(recovered_state, invalid_padding);
    invalid_padding[INTMOD_PADDED_LENGTH - (size_t)1] ^= UINT8_C(1);
    intmod_arx_bytes_to_words(invalid_padding, recovered_state);
    INTMOD_TEST_CHECK(
        intmod_author_unpad(
            recovered_state,
            recovered_flag,
            sizeof(recovered_flag),
            &recovered_length
        ) == INTMOD_ERROR_INTEGRITY
    );
}

void intmod_test_arx(void)
{
    uint64_t state[INTMOD_VM_WORD_COUNT];

    test_round_specifications();
    test_randomized_round_trips();
    test_full_flag_pipeline();

    INTMOD_TEST_CHECK(
        intmod_arx_pad_input(NULL, INTMOD_FLAG_LENGTH, state) ==
        INTMOD_ERROR_INVALID_ARGUMENT
    );
    INTMOD_TEST_CHECK(
        intmod_arx_pad_input(
            intmod_test_expected_flag,
            INTMOD_FLAG_LENGTH - (size_t)1,
            state
        ) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
}

