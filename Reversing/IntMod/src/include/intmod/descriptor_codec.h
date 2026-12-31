#ifndef INTMOD_DESCRIPTOR_CODEC_H
#define INTMOD_DESCRIPTOR_CODEC_H

#include "intmod/common.h"
#include "intmod/op_ir.h"
#include "intmod/vm_state.h"

#define INTMOD_DESCRIPTOR_SIZE ((size_t)64)
#define INTMOD_DESCRIPTOR_BLOCK_COUNT ((size_t)8)

typedef struct {
    uint8_t bytes[INTMOD_DESCRIPTOR_SIZE];
} intmod_descriptor_blob_t;

intmod_status_t intmod_descriptor_codec_encode(
    const intmod_decoded_op_t *descriptor,
    const intmod_control_state_t *control,
    intmod_descriptor_blob_t *blob
);

intmod_status_t intmod_descriptor_codec_decode(
    const intmod_descriptor_blob_t *blob,
    const intmod_control_state_t *control,
    intmod_decoded_op_t *descriptor
);

#endif
