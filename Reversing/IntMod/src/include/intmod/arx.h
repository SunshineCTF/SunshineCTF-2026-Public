#ifndef INTMOD_ARX_H
#define INTMOD_ARX_H

#include "intmod/candidate.h"

#define INTMOD_ARX_ROUND_COUNT ((size_t)18)
#define INTMOD_ARX_PADDING_LENGTH INTMOD_CANDIDATE_PADDING_LENGTH

typedef struct {
    uint8_t add_destination;
    uint8_t add_source;
    uint8_t xor_destination;
    uint8_t multiply_destination;
    uint8_t rotate_destination;
    uint8_t add_rotation;
    uint8_t word_rotation;
    uint64_t multiplier;
} intmod_arx_round_spec_t;

void intmod_arx_apply(
    uint64_t state[INTMOD_VM_WORD_COUNT]
);

const intmod_arx_round_spec_t *intmod_arx_round_spec(size_t index);

#endif
