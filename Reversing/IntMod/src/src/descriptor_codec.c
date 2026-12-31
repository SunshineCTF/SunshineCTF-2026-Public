#include "intmod/descriptor_codec.h"

#include "intmod/xtea.h"

#include <string.h>

#define INTMOD_DESCRIPTOR_MAGIC UINT32_C(0x364d5449)
#define INTMOD_DESCRIPTOR_META_MARKER UINT32_C(0x2a5)
#define INTMOD_DESCRIPTOR_META_MARKER_SHIFT 22U
#define INTMOD_DESCRIPTOR_META_MARKER_MASK UINT32_C(0xffc00000)

#define INTMOD_DESCRIPTOR_MAGIC_OFFSET ((size_t)0)
#define INTMOD_DESCRIPTOR_PC_OFFSET ((size_t)4)
#define INTMOD_DESCRIPTOR_IMMEDIATE_OFFSET ((size_t)8)
#define INTMOD_DESCRIPTOR_KEY_CONTRIBUTION_OFFSET ((size_t)16)
#define INTMOD_DESCRIPTOR_SUCCESSOR_OFFSET ((size_t)24)
#define INTMOD_DESCRIPTOR_META_OFFSET ((size_t)28)
#define INTMOD_DESCRIPTOR_FILLER_OFFSET ((size_t)32)
#define INTMOD_DESCRIPTOR_FILLER_COUNT ((size_t)3)
#define INTMOD_DESCRIPTOR_TAG_OFFSET ((size_t)56)

static uint32_t load_u32_le(const uint8_t bytes[static sizeof(uint32_t)])
{
    return (uint32_t)bytes[0] |
        ((uint32_t)bytes[1] << 8U) |
        ((uint32_t)bytes[2] << 16U) |
        ((uint32_t)bytes[3] << 24U);
}

static uint64_t load_u64_le(const uint8_t bytes[static sizeof(uint64_t)])
{
    return (uint64_t)load_u32_le(bytes) |
        ((uint64_t)load_u32_le(&bytes[sizeof(uint32_t)]) << 32U);
}

static void store_u32_le(
    uint8_t bytes[static sizeof(uint32_t)],
    const uint32_t value
)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

static void store_u64_le(
    uint8_t bytes[static sizeof(uint64_t)],
    const uint64_t value
)
{
    store_u32_le(bytes, (uint32_t)value);
    store_u32_le(&bytes[sizeof(uint32_t)], (uint32_t)(value >> 32U));
}

static uint64_t mix64(uint64_t value)
{
    value ^= value >> 30U;
    value *= UINT64_C(0xbf58476d1ce4e5b9);
    value ^= value >> 27U;
    value *= UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31U);
}

static intmod_xtea_key_t descriptor_key(
    const intmod_control_state_t *const control
)
{
    intmod_xtea_key_t key;
    size_t index;

    for (index = (size_t)0; index < INTMOD_XTEA_KEY_WORD_COUNT; ++index) {
        key.words[index] = control->descriptor_key[index];
    }
    return key;
}

static intmod_xtea_key_t authentication_key(
    const intmod_control_state_t *const control
)
{
    static const uint32_t constants[INTMOD_XTEA_KEY_WORD_COUNT] = {
        UINT32_C(0x243f6a88),
        UINT32_C(0x85a308d3),
        UINT32_C(0x13198a2e),
        UINT32_C(0x03707344)
    };
    intmod_xtea_key_t key;
    size_t index;

    for (index = (size_t)0; index < INTMOD_XTEA_KEY_WORD_COUNT; ++index) {
        key.words[index] =
            control->descriptor_key[
                (index + (size_t)1) % INTMOD_XTEA_KEY_WORD_COUNT
            ] ^ constants[index] ^
            (control->logical_pc * (uint32_t)(index + (size_t)1));
    }
    return key;
}

static uint64_t descriptor_seed(const intmod_control_state_t *const control)
{
    uint64_t seed = control->transition_cookie ^
        ((uint64_t)control->logical_pc << 32U) ^
        UINT64_C(0x6a09e667f3bcc909);
    size_t index;

    for (index = (size_t)0; index < INTMOD_CONTROL_KEY_WORD_COUNT; ++index) {
        seed = mix64(
            seed ^ (uint64_t)control->descriptor_key[index] ^
            (UINT64_C(0xbb67ae8584caa73b) * (uint64_t)(index + (size_t)1))
        );
    }
    return seed;
}

static void descriptor_iv(
    const intmod_control_state_t *const control,
    uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT]
)
{
    const uint64_t mixed = mix64(
        descriptor_seed(control) ^ UINT64_C(0x3c6ef372fe94f82b)
    );

    iv[0] = (uint32_t)mixed ^ UINT32_C(0xa54ff53a);
    iv[1] = (uint32_t)(mixed >> 32U) ^ UINT32_C(0x510e527f);
}

static uint64_t descriptor_filler(
    const intmod_control_state_t *const control,
    const uint64_t key_contribution,
    const size_t index
)
{
    return mix64(
        descriptor_seed(control) ^ key_contribution ^
        (UINT64_C(0x1f83d9abfb41bd6b) * (uint64_t)(index + (size_t)1))
    );
}

static uint64_t descriptor_tag(
    const uint8_t plaintext[INTMOD_DESCRIPTOR_SIZE],
    const intmod_control_state_t *const control
)
{
    const intmod_xtea_key_t key = authentication_key(control);
    uint32_t state[INTMOD_XTEA_BLOCK_WORD_COUNT];
    size_t offset;

    state[0] = (uint32_t)control->transition_cookie ^ UINT32_C(0x9b05688c);
    state[1] = (uint32_t)(control->transition_cookie >> 32U) ^
        control->logical_pc ^ UINT32_C(0x1f83d9ab);
    for (offset = (size_t)0;
         offset < INTMOD_DESCRIPTOR_TAG_OFFSET;
         offset += INTMOD_XTEA_BLOCK_SIZE) {
        state[0] ^= load_u32_le(&plaintext[offset]);
        state[1] ^= load_u32_le(&plaintext[offset + sizeof(uint32_t)]);
        intmod_xtea_encrypt_block(state, &key);
    }
    state[0] ^= (uint32_t)INTMOD_DESCRIPTOR_TAG_OFFSET;
    state[1] ^= UINT32_C(0xa5a5f00d);
    intmod_xtea_encrypt_block(state, &key);
    return (uint64_t)state[0] | ((uint64_t)state[1] << 32U);
}

static uint32_t pack_meta(const intmod_decoded_op_t *const descriptor)
{
    uint32_t meta = INTMOD_DESCRIPTOR_META_MARKER <<
        INTMOD_DESCRIPTOR_META_MARKER_SHIFT;

    meta |= (uint32_t)descriptor->semantic.opcode;
    meta |= (uint32_t)descriptor->backend << 4U;
    meta |= (uint32_t)descriptor->trap << 5U;
    meta |= (uint32_t)descriptor->semantic.destination << 7U;
    meta |= (uint32_t)descriptor->semantic.source << 10U;
    meta |= (uint32_t)descriptor->semantic.auxiliary << 13U;
    meta |= (uint32_t)descriptor->semantic.rotation << 16U;
    return meta;
}

static intmod_status_t unpack_meta(
    const uint32_t meta,
    intmod_decoded_op_t *const descriptor
)
{
    if ((meta & INTMOD_DESCRIPTOR_META_MARKER_MASK) !=
        (INTMOD_DESCRIPTOR_META_MARKER << INTMOD_DESCRIPTOR_META_MARKER_SHIFT)) {
        return INTMOD_ERROR_INTEGRITY;
    }

    descriptor->semantic.opcode = (intmod_opcode_t)(meta & UINT32_C(0x0f));
    descriptor->backend = (intmod_backend_t)((meta >> 4U) & UINT32_C(0x01));
    descriptor->trap = (intmod_trap_kind_t)((meta >> 5U) & UINT32_C(0x03));
    descriptor->semantic.destination = (uint8_t)((meta >> 7U) & UINT32_C(0x07));
    descriptor->semantic.source = (uint8_t)((meta >> 10U) & UINT32_C(0x07));
    descriptor->semantic.auxiliary = (uint8_t)((meta >> 13U) & UINT32_C(0x07));
    descriptor->semantic.rotation = (uint8_t)((meta >> 16U) & UINT32_C(0x3f));
    if ((descriptor->backend >= INTMOD_BACKEND_COUNT) ||
        (descriptor->trap >= INTMOD_TRAP_COUNT) ||
        (intmod_ir_op_validate(&descriptor->semantic) != INTMOD_OK)) {
        return INTMOD_ERROR_INTEGRITY;
    }
    return INTMOD_OK;
}

static void build_block_permutation(
    const intmod_control_state_t *const control,
    uint8_t permutation[INTMOD_DESCRIPTOR_BLOCK_COUNT]
)
{
    uint64_t state = descriptor_seed(control) ^ UINT64_C(0x5be0cd19137e2179);
    size_t index;

    for (index = (size_t)0; index < INTMOD_DESCRIPTOR_BLOCK_COUNT; ++index) {
        permutation[index] = (uint8_t)index;
    }
    for (index = INTMOD_DESCRIPTOR_BLOCK_COUNT - (size_t)1;
         index > (size_t)0;
         --index) {
        uint8_t temporary;
        size_t selected;

        state = mix64(state + UINT64_C(0x9e3779b97f4a7c15));
        selected = (size_t)(state % (uint64_t)(index + (size_t)1));
        temporary = permutation[index];
        permutation[index] = permutation[selected];
        permutation[selected] = temporary;
    }
}

static void permute_blocks(
    const uint8_t canonical[INTMOD_DESCRIPTOR_SIZE],
    const uint8_t permutation[INTMOD_DESCRIPTOR_BLOCK_COUNT],
    uint8_t stored[INTMOD_DESCRIPTOR_SIZE]
)
{
    size_t index;

    for (index = (size_t)0; index < INTMOD_DESCRIPTOR_BLOCK_COUNT; ++index) {
        size_t byte_index;

        for (byte_index = (size_t)0;
             byte_index < INTMOD_XTEA_BLOCK_SIZE;
             ++byte_index) {
            stored[((size_t)permutation[index] * INTMOD_XTEA_BLOCK_SIZE) +
                byte_index] = canonical[
                    (index * INTMOD_XTEA_BLOCK_SIZE) + byte_index
                ];
        }
    }
}

static void unpermute_blocks(
    const uint8_t stored[INTMOD_DESCRIPTOR_SIZE],
    const uint8_t permutation[INTMOD_DESCRIPTOR_BLOCK_COUNT],
    uint8_t canonical[INTMOD_DESCRIPTOR_SIZE]
)
{
    size_t index;

    for (index = (size_t)0; index < INTMOD_DESCRIPTOR_BLOCK_COUNT; ++index) {
        size_t byte_index;

        for (byte_index = (size_t)0;
             byte_index < INTMOD_XTEA_BLOCK_SIZE;
             ++byte_index) {
            canonical[(index * INTMOD_XTEA_BLOCK_SIZE) + byte_index] = stored[
                ((size_t)permutation[index] * INTMOD_XTEA_BLOCK_SIZE) +
                byte_index
            ];
        }
    }
}

static void clear_descriptor(intmod_decoded_op_t *const descriptor)
{
    descriptor->semantic.opcode = INTMOD_OP_ADD_ROL;
    descriptor->semantic.destination = UINT8_C(0);
    descriptor->semantic.source = UINT8_C(0);
    descriptor->semantic.auxiliary = UINT8_C(0);
    descriptor->semantic.rotation = UINT8_C(0);
    descriptor->semantic.immediate = UINT64_C(0);
    descriptor->backend = INTMOD_BACKEND_EMULATED;
    descriptor->trap = INTMOD_TRAP_BREAKPOINT;
    descriptor->encoded_successor = UINT32_C(0);
    descriptor->key_contribution = UINT64_C(0);
}

static void wipe_bytes(uint8_t *const bytes, const size_t length)
{
    volatile uint8_t *cursor = bytes;
    size_t index;

    for (index = (size_t)0; index < length; ++index) {
        cursor[index] = UINT8_C(0);
    }
}

intmod_status_t intmod_descriptor_codec_encode(
    const intmod_decoded_op_t *const descriptor,
    const intmod_control_state_t *const control,
    intmod_descriptor_blob_t *const blob
)
{
    uint8_t plaintext[INTMOD_DESCRIPTOR_SIZE];
    uint8_t permutation[INTMOD_DESCRIPTOR_BLOCK_COUNT];
    uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT];
    intmod_xtea_key_t key;
    size_t index;
    intmod_status_t status;

    if ((descriptor == NULL) || (control == NULL) || (blob == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    key = descriptor_key(control);
    if ((descriptor->backend >= INTMOD_BACKEND_COUNT) ||
        (descriptor->trap >= INTMOD_TRAP_COUNT) ||
        (descriptor->trap != control->expected_trap)) {
        return INTMOD_ERROR_OUT_OF_RANGE;
    }
    status = intmod_ir_op_validate(&descriptor->semantic);
    if (status != INTMOD_OK) {
        return status;
    }

    (void)memset(plaintext, 0, sizeof(plaintext));
    store_u32_le(&plaintext[INTMOD_DESCRIPTOR_MAGIC_OFFSET], INTMOD_DESCRIPTOR_MAGIC);
    store_u32_le(&plaintext[INTMOD_DESCRIPTOR_PC_OFFSET], control->logical_pc);
    store_u64_le(
        &plaintext[INTMOD_DESCRIPTOR_IMMEDIATE_OFFSET],
        descriptor->semantic.immediate
    );
    store_u64_le(
        &plaintext[INTMOD_DESCRIPTOR_KEY_CONTRIBUTION_OFFSET],
        descriptor->key_contribution
    );
    store_u32_le(
        &plaintext[INTMOD_DESCRIPTOR_SUCCESSOR_OFFSET],
        descriptor->encoded_successor
    );
    store_u32_le(&plaintext[INTMOD_DESCRIPTOR_META_OFFSET], pack_meta(descriptor));
    for (index = (size_t)0; index < INTMOD_DESCRIPTOR_FILLER_COUNT; ++index) {
        store_u64_le(
            &plaintext[INTMOD_DESCRIPTOR_FILLER_OFFSET +
                (index * sizeof(uint64_t))],
            descriptor_filler(control, descriptor->key_contribution, index)
        );
    }
    store_u64_le(
        &plaintext[INTMOD_DESCRIPTOR_TAG_OFFSET],
        descriptor_tag(plaintext, control)
    );

    descriptor_iv(control, iv);
    status = intmod_xtea_cbc_encrypt(plaintext, sizeof(plaintext), &key, iv);
    if (status == INTMOD_OK) {
        build_block_permutation(control, permutation);
        permute_blocks(plaintext, permutation, blob->bytes);
    }
    wipe_bytes(plaintext, sizeof(plaintext));
    return status;
}

intmod_status_t intmod_descriptor_codec_decode(
    const intmod_descriptor_blob_t *const blob,
    const intmod_control_state_t *const control,
    intmod_decoded_op_t *const descriptor
)
{
    uint8_t plaintext[INTMOD_DESCRIPTOR_SIZE];
    uint8_t permutation[INTMOD_DESCRIPTOR_BLOCK_COUNT];
    uint32_t iv[INTMOD_XTEA_BLOCK_WORD_COUNT];
    intmod_xtea_key_t key;
    uint64_t difference = UINT64_C(0);
    uint64_t stored_tag;
    uint64_t expected_tag;
    size_t index;
    intmod_status_t status;

    if ((blob == NULL) || (control == NULL) || (descriptor == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    key = descriptor_key(control);

    build_block_permutation(control, permutation);
    unpermute_blocks(blob->bytes, permutation, plaintext);
    descriptor_iv(control, iv);
    status = intmod_xtea_cbc_decrypt(plaintext, sizeof(plaintext), &key, iv);
    if (status != INTMOD_OK) {
        wipe_bytes(plaintext, sizeof(plaintext));
        return status;
    }

    difference |= (uint64_t)(
        load_u32_le(&plaintext[INTMOD_DESCRIPTOR_MAGIC_OFFSET]) ^
        INTMOD_DESCRIPTOR_MAGIC
    );
    difference |= (uint64_t)(
        load_u32_le(&plaintext[INTMOD_DESCRIPTOR_PC_OFFSET]) ^
        control->logical_pc
    );
    descriptor->semantic.immediate = load_u64_le(
        &plaintext[INTMOD_DESCRIPTOR_IMMEDIATE_OFFSET]
    );
    descriptor->key_contribution = load_u64_le(
        &plaintext[INTMOD_DESCRIPTOR_KEY_CONTRIBUTION_OFFSET]
    );
    descriptor->encoded_successor = load_u32_le(
        &plaintext[INTMOD_DESCRIPTOR_SUCCESSOR_OFFSET]
    );
    status = unpack_meta(
        load_u32_le(&plaintext[INTMOD_DESCRIPTOR_META_OFFSET]),
        descriptor
    );
    if (status != INTMOD_OK) {
        difference |= UINT64_C(1);
    }
    for (index = (size_t)0; index < INTMOD_DESCRIPTOR_FILLER_COUNT; ++index) {
        difference |= load_u64_le(
            &plaintext[INTMOD_DESCRIPTOR_FILLER_OFFSET +
                (index * sizeof(uint64_t))]
        ) ^ descriptor_filler(control, descriptor->key_contribution, index);
    }
    stored_tag = load_u64_le(&plaintext[INTMOD_DESCRIPTOR_TAG_OFFSET]);
    expected_tag = descriptor_tag(plaintext, control);
    difference |= stored_tag ^ expected_tag;
    difference |= (uint64_t)(
        (unsigned int)descriptor->trap ^ (unsigned int)control->expected_trap
    );

    wipe_bytes(plaintext, sizeof(plaintext));
    if (difference != UINT64_C(0)) {
        clear_descriptor(descriptor);
        return INTMOD_ERROR_INTEGRITY;
    }
    return INTMOD_OK;
}
