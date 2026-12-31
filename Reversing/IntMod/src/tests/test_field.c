#include "author_math.h"
#include "intmod/field.h"
#include "test_cases.h"
#include "test_support.h"

#include <string.h>

void intmod_test_field(void)
{
    static const uint8_t polynomial[] = {5U, 7U, 11U, 13U, 17U};
    uint32_t points[INTMOD_ARRAY_LENGTH(polynomial)];
    uint32_t targets[INTMOD_ARRAY_LENGTH(polynomial)];
    uint32_t recovered[INTMOD_ARRAY_LENGTH(polynomial)];
    uint32_t inverse = UINT32_C(0);
    uint32_t value;
    size_t index;

    INTMOD_TEST_CHECK(
        intmod_field_add(INTMOD_FIELD_PRIME - UINT32_C(1), UINT32_C(2)) ==
        UINT32_C(1)
    );
    INTMOD_TEST_CHECK(
        intmod_field_subtract(UINT32_C(1), UINT32_C(2)) ==
        INTMOD_FIELD_PRIME - UINT32_C(1)
    );
    INTMOD_TEST_CHECK(
        intmod_field_multiply(UINT32_C(300), UINT32_C(400)) == UINT32_C(54479)
    );
    INTMOD_TEST_CHECK(
        intmod_field_evaluate(
            (const uint8_t[]){1U, 2U, 3U},
            (size_t)3,
            UINT32_C(4)
        ) == UINT32_C(57)
    );
    INTMOD_TEST_CHECK(
        intmod_field_inverse(UINT32_C(0), &inverse) ==
        INTMOD_ERROR_OUT_OF_RANGE
    );
    INTMOD_TEST_CHECK(
        intmod_field_inverse(UINT32_C(1), NULL) ==
        INTMOD_ERROR_INVALID_ARGUMENT
    );

    for (value = UINT32_C(1); value < INTMOD_FIELD_PRIME; ++value) {
        INTMOD_TEST_CHECK(intmod_field_inverse(value, &inverse) == INTMOD_OK);
        INTMOD_TEST_CHECK(
            intmod_field_multiply(value, inverse) == UINT32_C(1)
        );
    }

    INTMOD_TEST_CHECK(
        intmod_author_build_targets(
            polynomial,
            INTMOD_ARRAY_LENGTH(polynomial),
            INTMOD_AUTHOR_POINT_SEED,
            points,
            targets
        ) == INTMOD_OK
    );
    INTMOD_TEST_CHECK(
        intmod_author_interpolate(
            points,
            targets,
            INTMOD_ARRAY_LENGTH(polynomial),
            recovered
        ) == INTMOD_OK
    );
    for (index = 0; index < INTMOD_ARRAY_LENGTH(polynomial); ++index) {
        INTMOD_TEST_CHECK(recovered[index] == (uint32_t)polynomial[index]);
    }

    points[1] = points[0];
    INTMOD_TEST_CHECK(
        intmod_author_interpolate(
            points,
            targets,
            INTMOD_ARRAY_LENGTH(polynomial),
            recovered
        ) == INTMOD_ERROR_INTEGRITY
    );

    (void)memset(recovered, 0, sizeof(recovered));
}

