#include "author_math.h"
#include "intmod/arx.h"
#include "intmod/descriptor_pack.h"
#include "intmod/program_builder.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INTMOD_MILESTONE_EIGHT_DECOY_COUNT ((size_t)32)
#define INTMOD_MILESTONE_EIGHT_MBA_BUDGET ((size_t)3)
#define INTMOD_MILESTONE_EIGHT_SEED UINT64_C(0x53554e5f4d424138)

static void wipe_bytes(uint8_t *const bytes, const size_t length)
{
    volatile uint8_t *const cursor = bytes;
    size_t index;

    for (index = (size_t)0; index < length; ++index) {
        cursor[index] = UINT8_C(0);
    }
}

static intmod_status_t read_author_flag(
    const char *const path,
    uint8_t flag[INTMOD_FLAG_LENGTH]
)
{
    uint8_t file_bytes[INTMOD_FLAG_LENGTH + (size_t)2];
    FILE *input;
    size_t length;
    int extra;
    intmod_status_t status = INTMOD_OK;

    if ((path == NULL) || (flag == NULL)) {
        return INTMOD_ERROR_INVALID_ARGUMENT;
    }
    input = fopen(path, "rb");
    if (input == NULL) {
        (void)fprintf(stderr, "cannot open %s: %s\n", path, strerror(errno));
        return INTMOD_ERROR_SYSTEM;
    }
    length = fread(file_bytes, (size_t)1, sizeof(file_bytes), input);
    extra = fgetc(input);
    if (ferror(input) != 0) {
        status = INTMOD_ERROR_SYSTEM;
    } else if (extra != EOF) {
        status = INTMOD_ERROR_OUT_OF_RANGE;
    } else if ((length == (INTMOD_FLAG_LENGTH + (size_t)1)) &&
        (file_bytes[INTMOD_FLAG_LENGTH] == (uint8_t)'\n')) {
        length = INTMOD_FLAG_LENGTH;
    } else if (length != INTMOD_FLAG_LENGTH) {
        status = INTMOD_ERROR_OUT_OF_RANGE;
    }
    if (fclose(input) != 0) {
        status = INTMOD_ERROR_SYSTEM;
    }
    if (status == INTMOD_OK) {
        (void)memcpy(flag, file_bytes, INTMOD_FLAG_LENGTH);
    }
    wipe_bytes(file_bytes, sizeof(file_bytes));
    return status;
}

static intmod_status_t build_validator_program(
    const uint8_t flag[INTMOD_FLAG_LENGTH],
    intmod_program_t *const program
)
{
    uint64_t transformed[INTMOD_VM_WORD_COUNT];
    uint8_t coefficients[INTMOD_PADDED_LENGTH];
    uint32_t points[INTMOD_PADDED_LENGTH];
    uint32_t targets[INTMOD_PADDED_LENGTH];
    intmod_status_t status;

    status = intmod_arx_pad_input(flag, INTMOD_FLAG_LENGTH, transformed);
    if (status == INTMOD_OK) {
        intmod_arx_apply(transformed);
        intmod_arx_words_to_bytes(transformed, coefficients);
        status = intmod_author_build_targets(
            coefficients,
            INTMOD_PADDED_LENGTH,
            INTMOD_AUTHOR_POINT_SEED,
            points,
            targets
        );
    }
    if (status == INTMOD_OK) {
        status = intmod_program_build_validator(points, targets, program);
    }
    wipe_bytes((uint8_t *)transformed, sizeof(transformed));
    wipe_bytes(coefficients, sizeof(coefficients));
    wipe_bytes((uint8_t *)targets, sizeof(targets));
    return status;
}

static int write_blob(
    FILE *const output,
    const intmod_encrypted_descriptor_t *const descriptor
)
{
    size_t index;

    if (fputs("    {{", output) == EOF) {
        return -1;
    }
    for (index = (size_t)0; index < INTMOD_DESCRIPTOR_SIZE; ++index) {
        if ((index != (size_t)0) && (fputs(", ", output) == EOF)) {
            return -1;
        }
        if (fprintf(output, "0x%02xU", (unsigned int)descriptor->bytes[index]) < 0) {
            return -1;
        }
    }
    return fputs("}},\n", output) == EOF ? -1 : 0;
}

static int write_header(
    FILE *const output,
    const intmod_packed_program_t *const packed
)
{
    size_t index;

    if (fputs(
            "#ifndef INTMOD_GENERATED_DESCRIPTORS_H\n"
            "#define INTMOD_GENERATED_DESCRIPTORS_H\n\n"
            "#include \"intmod/descriptor_store.h\"\n\n",
            output
        ) == EOF) {
        return -1;
    }
    if (fprintf(
            output,
            "#define INTMOD_GENERATED_REACHABLE_COUNT ((size_t)%zu)\n"
            "#define INTMOD_GENERATED_DECOY_COUNT ((size_t)%zu)\n"
            "#define INTMOD_GENERATED_MBA_VARIANT_COUNT ((size_t)%zu)\n\n"
            "static const intmod_encrypted_descriptor_t "
            "intmod_generated_descriptors[] = {\n",
            packed->reachable_count,
            packed->decoy_count,
            packed->mba_variant_count
        ) < 0) {
        return -1;
    }
    for (index = (size_t)0; index < packed->image.count; ++index) {
        if (write_blob(output, &packed->descriptors[index]) != 0) {
            return -1;
        }
    }
    if (fprintf(
            output,
            "};\n\n"
            "static const intmod_descriptor_image_t "
            "intmod_generated_descriptor_image = {\n"
            "    .version = INTMOD_DESCRIPTOR_IMAGE_VERSION,\n"
            "    .descriptors = intmod_generated_descriptors,\n"
            "    .count = (size_t)%zu,\n"
            "    .entry_pc = UINT32_C(%u),\n"
            "    .initial_key = {\n"
            "        UINT32_C(0x%08x), UINT32_C(0x%08x),\n"
            "        UINT32_C(0x%08x), UINT32_C(0x%08x)\n"
            "    },\n"
            "    .initial_cookie = UINT64_C(0x%016llx),\n"
            "    .entry_trap = (intmod_trap_kind_t)%u\n"
            "};\n\n"
            "#endif\n",
            packed->image.count,
            packed->image.entry_pc,
            packed->image.initial_key[0],
            packed->image.initial_key[1],
            packed->image.initial_key[2],
            packed->image.initial_key[3],
            (unsigned long long)packed->image.initial_cookie,
            (unsigned int)packed->image.entry_trap
        ) < 0) {
        return -1;
    }
    return 0;
}

int main(const int argument_count, char **const arguments)
{
    const char *flag_path;
    const char *output_path;
    uint8_t flag[INTMOD_FLAG_LENGTH];
    intmod_program_t program;
    intmod_descriptor_pack_options_t options;
    intmod_packed_program_t packed;
    intmod_status_t status;
    FILE *output;
    int write_status;

    if ((argument_count != 2) && (argument_count != 3)) {
        (void)fprintf(
            stderr,
            "usage: %s [AUTHOR_FLAG] OUTPUT_HEADER\n",
            arguments[0]
        );
        return EXIT_FAILURE;
    }
    flag_path = (argument_count == 3) ? arguments[1] : "author/flag.txt";
    output_path = (argument_count == 3) ? arguments[2] : arguments[1];
    status = read_author_flag(flag_path, flag);
    if (status != INTMOD_OK) {
        (void)fprintf(stderr, "author flag must contain exactly %zu bytes\n",
            INTMOD_FLAG_LENGTH);
        return EXIT_FAILURE;
    }
    status = build_validator_program(flag, &program);
    wipe_bytes(flag, sizeof(flag));
    if (status != INTMOD_OK) {
        (void)fprintf(stderr, "program build failed: %d\n", (int)status);
        return EXIT_FAILURE;
    }
    intmod_descriptor_pack_options_default(&options);
    options.variant_mode = INTMOD_DESCRIPTOR_VARIANTS_GENERATED;
    options.generation_seed = INTMOD_MILESTONE_EIGHT_SEED;
    options.decoy_count = INTMOD_MILESTONE_EIGHT_DECOY_COUNT;
    options.mba_variant_budget = INTMOD_MILESTONE_EIGHT_MBA_BUDGET;
    status = intmod_descriptor_pack_program(&program, &options, &packed);
    if (status != INTMOD_OK) {
        (void)fprintf(stderr, "descriptor pack failed: %d\n", (int)status);
        return EXIT_FAILURE;
    }

    output = fopen(output_path, "w");
    if (output == NULL) {
        (void)fprintf(
            stderr,
            "cannot open %s: %s\n",
            output_path,
            strerror(errno)
        );
        return EXIT_FAILURE;
    }
    write_status = write_header(output, &packed);
    if ((fclose(output) != 0) || (write_status != 0)) {
        (void)fprintf(stderr, "failed to write %s\n", output_path);
        return EXIT_FAILURE;
    }
    (void)printf(
        "packed %zu reachable and %zu decoy descriptors (%zu total) "
        "into %s\n",
        packed.reachable_count,
        packed.decoy_count,
        packed.image.count,
        output_path
    );
    return EXIT_SUCCESS;
}
