#include "intmod/field.h"

static uint32_t field_normalize(const uint32_t value)
{
    return value % INTMOD_FIELD_PRIME;
}

static uint32_t field_power(uint32_t base, uint32_t exponent)
{
    uint32_t result = UINT32_C(1);

    base = field_normalize(base);
    while (exponent != UINT32_C(0)) {
        if ((exponent & UINT32_C(1)) != UINT32_C(0)) {
            result = intmod_field_multiply(result, base);
        }
        base = intmod_field_multiply(base, base);
        exponent >>= 1U;
    }

    return result;
}

uint32_t intmod_field_add(const uint32_t left, const uint32_t right)
{
    const uint64_t sum =
        (uint64_t)field_normalize(left) + (uint64_t)field_normalize(right);

    return (uint32_t)(sum % (uint64_t)INTMOD_FIELD_PRIME);
}

uint32_t intmod_field_subtract(const uint32_t left, const uint32_t right)
{
    const uint32_t normalized_left = field_normalize(left);
    const uint32_t normalized_right = field_normalize(right);

    if (normalized_left >= normalized_right) {
        return normalized_left - normalized_right;
    }

    return INTMOD_FIELD_PRIME - (normalized_right - normalized_left);
}

uint32_t intmod_field_multiply(const uint32_t left, const uint32_t right)
{
    const uint64_t product =
        (uint64_t)field_normalize(left) * (uint64_t)field_normalize(right);

    return (uint32_t)(product % (uint64_t)INTMOD_FIELD_PRIME);
}

intmod_status_t intmod_field_inverse(
    const uint32_t value,
    uint32_t *const inverse
)
{
    const uint32_t normalized = field_normalize(value);

    if (inverse == NULL) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (normalized == UINT32_C(0)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    *inverse = field_power(normalized, INTMOD_FIELD_PRIME - UINT32_C(2));
    return INTMOD_OK;
}

uint32_t intmod_field_evaluate(
    const uint8_t *const coefficients,
    const size_t coefficient_count,
    const uint32_t point
)
{
    uint32_t accumulator = UINT32_C(0);
    size_t index = coefficient_count;

    if ((coefficients == NULL) && (coefficient_count != (size_t)0)) {
        return UINT32_C(0);
    }

    while (index != (size_t)0) {
        --index;
        accumulator = intmod_field_add(
            intmod_field_multiply(accumulator, point),
            (uint32_t)coefficients[index]
        );
    }

    return accumulator;
}
