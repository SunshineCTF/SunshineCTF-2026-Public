#ifndef INTMOD_FIELD_H
#define INTMOD_FIELD_H

#include "intmod/common.h"

#define INTMOD_FIELD_PRIME UINT32_C(65521)

uint32_t intmod_field_add(uint32_t left, uint32_t right);
uint32_t intmod_field_subtract(uint32_t left, uint32_t right);
uint32_t intmod_field_multiply(uint32_t left, uint32_t right);
intmod_status_t intmod_field_inverse(uint32_t value, uint32_t *inverse);
uint32_t intmod_field_evaluate(
    const uint8_t *coefficients,
    size_t coefficient_count,
    uint32_t point
);

#endif
