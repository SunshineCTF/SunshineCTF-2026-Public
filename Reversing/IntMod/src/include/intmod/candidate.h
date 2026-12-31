#ifndef INTMOD_CANDIDATE_H
#define INTMOD_CANDIDATE_H

#include "intmod/common.h"
#include "intmod/vm_state.h"

#define INTMOD_CANDIDATE_PADDING_LENGTH \
    (INTMOD_PADDED_LENGTH - INTMOD_FLAG_LENGTH)

/* Runtime-safe candidate packing lives outside the author-side ARX oracle so
 * release binaries need not link the plaintext round specification. */
intmod_status_t intmod_arx_pad_input(
    const uint8_t *input,
    size_t input_length,
    uint64_t output[INTMOD_VM_WORD_COUNT]
);

void intmod_arx_words_to_bytes(
    const uint64_t words[INTMOD_VM_WORD_COUNT],
    uint8_t bytes[INTMOD_PADDED_LENGTH]
);

void intmod_arx_bytes_to_words(
    const uint8_t bytes[INTMOD_PADDED_LENGTH],
    uint64_t words[INTMOD_VM_WORD_COUNT]
);

#endif
