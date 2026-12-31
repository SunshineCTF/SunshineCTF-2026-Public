#include "intmod/candidate.h"

#include <string.h>

void intmod_arx_words_to_bytes(
    const uint64_t words[INTMOD_VM_WORD_COUNT],
    uint8_t bytes[INTMOD_PADDED_LENGTH]
)
{
    size_t word_index;

    if ((words == NULL) || (bytes == NULL)) {
        return;
    }

    for (word_index = (size_t)0;
         word_index < INTMOD_VM_WORD_COUNT;
         ++word_index) {
        size_t byte_index;

        for (byte_index = (size_t)0;
             byte_index < sizeof(uint64_t);
             ++byte_index) {
            const size_t output_index =
                (word_index * sizeof(uint64_t)) + byte_index;

            bytes[output_index] = (uint8_t)(
                words[word_index] >> (byte_index * (size_t)8)
            );
        }
    }
}

void intmod_arx_bytes_to_words(
    const uint8_t bytes[INTMOD_PADDED_LENGTH],
    uint64_t words[INTMOD_VM_WORD_COUNT]
)
{
    size_t word_index;

    if ((bytes == NULL) || (words == NULL)) {
        return;
    }

    for (word_index = (size_t)0;
         word_index < INTMOD_VM_WORD_COUNT;
         ++word_index) {
        uint64_t word = UINT64_C(0);
        size_t byte_index;

        for (byte_index = (size_t)0;
             byte_index < sizeof(uint64_t);
             ++byte_index) {
            const size_t input_index =
                (word_index * sizeof(uint64_t)) + byte_index;

            word |= (uint64_t)bytes[input_index] <<
                (byte_index * (size_t)8);
        }
        words[word_index] = word;
    }
}

intmod_status_t intmod_arx_pad_input(
    const uint8_t *const input,
    const size_t input_length,
    uint64_t output[INTMOD_VM_WORD_COUNT]
)
{
    uint8_t padded[INTMOD_PADDED_LENGTH];

    if ((input == NULL) || (output == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    if (input_length != INTMOD_FLAG_LENGTH) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }

    (void)memcpy(padded, input, input_length);
    (void)memset(
        &padded[input_length],
        (int)INTMOD_CANDIDATE_PADDING_LENGTH,
        INTMOD_CANDIDATE_PADDING_LENGTH
    );
    intmod_arx_bytes_to_words(padded, output);
    return INTMOD_OK;
}
