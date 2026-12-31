CC ?= cc
SANITIZER_CC ?= clang
PYTHON ?= python3

# Keep the challenge flag at the repository root.  Derive this path from the
# Makefile location so both `make -C src` and invocation from src/ work.
MAKEFILE_DIR := $(dir $(lastword $(MAKEFILE_LIST)))
FLAG_FILE ?= $(MAKEFILE_DIR)../flag.txt

CPPFLAGS := -D_GNU_SOURCE -Iinclude -Itools -Itests -Igenerated
COMMON_CFLAGS := \
	-std=gnu11 \
	-Wall \
	-Wextra \
	-Wpedantic \
	-Werror \
	-Wconversion \
	-Wsign-conversion \
	-Wshadow \
	-Wstrict-prototypes \
	-Wmissing-prototypes \
	-Wformat=2 \
	-Wundef
DEBUG_CFLAGS := -O0 -g3 -fno-omit-frame-pointer -DINTMOD_TRACE
RELEASE_CFLAGS := -O2 -DNDEBUG -fvisibility=hidden
RELEASE_LDFLAGS := -no-pie -Wl,-s
RELEASE_BUNDLE_NAME := intmod-bsides-orlando-2026
RELEASE_STAGE := build/release/$(RELEASE_BUNDLE_NAME)
RELEASE_ARCHIVE := build/release/$(RELEASE_BUNDLE_NAME).tar.gz
SOLVE_TRACE := build/solve/trace.json

RUNTIME_SOURCES := \
	src/common.c \
	src/vm_state.c \
	src/op_ir.c \
	src/interpreter.c \
	src/field.c \
	src/candidate.c \
	src/xtea.c \
	src/control_chain.c \
	src/descriptor_codec.c \
	src/descriptor_store.c \
	src/code_arena.c \
	src/x64_emitter.c \
	src/nanomite.c \
	src/signal_vm.c
PROGRAM_SOURCES := src/main.c $(RUNTIME_SOURCES)
TEST_SOURCES := \
	tests/test_main.c \
	tests/test_fixture.c \
	tests/test_field.c \
	tests/test_arx.c \
	tests/test_ir.c \
	tests/test_backend_policy.c \
	tests/test_xtea.c \
	tests/test_control_chain.c \
	tests/test_descriptor_store.c \
	tests/test_signal_vm.c \
	tests/test_emitter.c \
	tests/test_validator.c \
	tools/author_math.c \
	tools/descriptor_pack.c \
	src/common.c \
	src/vm_state.c \
	src/op_ir.c \
	src/backend_policy.c \
	src/program_builder.c \
	src/interpreter.c \
	src/signal_vm.c \
	src/code_arena.c \
	src/x64_emitter.c \
	src/nanomite.c \
	src/field.c \
	src/candidate.c \
	src/arx.c \
	src/xtea.c \
	src/control_chain.c \
	src/descriptor_codec.c \
	src/descriptor_store.c
AUTHOR_TOOL_SOURCES := \
	tools/inverse_check.c \
	tools/author_math.c \
	src/common.c \
	src/vm_state.c \
	src/op_ir.c \
	src/program_builder.c \
	src/field.c \
	src/candidate.c \
	src/arx.c
PACK_TOOL_SOURCES := \
	tools/pack.c \
	tools/descriptor_pack.c \
	tools/author_math.c \
	src/common.c \
	src/vm_state.c \
	src/op_ir.c \
	src/backend_policy.c \
	src/program_builder.c \
	src/field.c \
	src/candidate.c \
	src/arx.c \
	src/x64_emitter.c \
	src/xtea.c \
	src/control_chain.c \
	src/descriptor_codec.c
EMITTER_SANITIZER_SOURCES := \
	tests/test_emitter_runner.c \
	tests/test_emitter.c \
	tests/test_backend_policy.c \
	src/program_builder.c \
	src/arx.c \
	src/op_ir.c \
	src/field.c \
	src/backend_policy.c \
	src/x64_emitter.c \
	src/code_arena.c
DESCRIPTOR_SANITIZER_SOURCES := \
	tests/test_descriptor_runner.c \
	tests/test_xtea.c \
	tests/test_control_chain.c \
	tests/test_descriptor_store.c \
	tools/descriptor_pack.c \
	src/common.c \
	src/vm_state.c \
	src/op_ir.c \
	src/backend_policy.c \
	src/field.c \
	src/x64_emitter.c \
	src/xtea.c \
	src/control_chain.c \
	src/descriptor_codec.c \
	src/descriptor_store.c

DEBUG_OBJECTS := $(patsubst %.c,build/debug/%.o,$(PROGRAM_SOURCES))
RELEASE_OBJECTS := $(patsubst %.c,build/release/%.o,$(PROGRAM_SOURCES))
TEST_OBJECTS := $(patsubst %.c,build/test/%.o,$(TEST_SOURCES))
AUTHOR_TOOL_OBJECTS := $(patsubst %.c,build/tool/%.o,$(AUTHOR_TOOL_SOURCES))
PACK_TOOL_OBJECTS := $(patsubst %.c,build/tool/%.o,$(PACK_TOOL_SOURCES))
EMITTER_SANITIZER_OBJECTS := \
	$(patsubst %.c,build/sanitize/%.o,$(EMITTER_SANITIZER_SOURCES))
DESCRIPTOR_SANITIZER_OBJECTS := \
	$(patsubst %.c,build/descriptor-sanitize/%.o,$(DESCRIPTOR_SANITIZER_SOURCES))
DEPENDENCY_FILES := \
	$(DEBUG_OBJECTS:.o=.d) \
	$(RELEASE_OBJECTS:.o=.d) \
	$(TEST_OBJECTS:.o=.d) \
	$(AUTHOR_TOOL_OBJECTS:.o=.d) \
	$(PACK_TOOL_OBJECTS:.o=.d) \
	$(EMITTER_SANITIZER_OBJECTS:.o=.d) \
	$(DESCRIPTOR_SANITIZER_OBJECTS:.o=.d)

.DEFAULT_GOAL := debug
.DELETE_ON_ERROR:

.PHONY: debug test emitter-sanitize descriptor-sanitize author-check release release-bundle release-audit pack solve-check clean

debug: build/debug/intmod

test: build/test/test_runner
	./build/test/test_runner

emitter-sanitize: build/sanitize/emitter_test_runner
	ASAN_OPTIONS=detect_leaks=0 ./build/sanitize/emitter_test_runner

descriptor-sanitize: build/descriptor-sanitize/descriptor_test_runner
	ASAN_OPTIONS=detect_leaks=0 ./build/descriptor-sanitize/descriptor_test_runner

author-check: build/tools/inverse_check

release: build/release/intmod $(RELEASE_ARCHIVE)

release-bundle: $(RELEASE_ARCHIVE)

release-audit: release
	bash tools/audit_release.sh \
		build/release/intmod \
		$(FLAG_FILE) \
		$(RELEASE_ARCHIVE)

pack: generated/descriptors.h

generated/descriptors.h: build/tools/pack $(FLAG_FILE)
	@mkdir -p generated
	./build/tools/pack $(FLAG_FILE) generated/descriptors.h

solve-check: build/release/intmod
	@mkdir -p build/solve
	$(PYTHON) ../extract_trace.py \
		build/release/intmod \
		--output $(SOLVE_TRACE)
	$(PYTHON) ../solve.py \
		build/release/intmod \
		--trace $(SOLVE_TRACE) \
		--check

build/debug/intmod: $(DEBUG_OBJECTS)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/release/intmod: $(RELEASE_OBJECTS) Makefile
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) $(RELEASE_LDFLAGS) $(RELEASE_OBJECTS) $(LDLIBS) -o $@

$(RELEASE_STAGE)/intmod: build/release/intmod
	@mkdir -p $(@D)
	cp $< $@

$(RELEASE_STAGE)/README.txt: player/README.txt
	@mkdir -p $(@D)
	cp $< $@

$(RELEASE_ARCHIVE): \
	$(RELEASE_STAGE)/intmod \
	$(RELEASE_STAGE)/README.txt
	@mkdir -p $(@D)
	tar --sort=name \
		--mtime='UTC 2026-01-01' \
		--owner=0 --group=0 --numeric-owner \
		-czf $@ \
		-C build/release \
		$(RELEASE_BUNDLE_NAME)/README.txt \
		$(RELEASE_BUNDLE_NAME)/intmod

build/test/test_runner: $(TEST_OBJECTS)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/tools/inverse_check: $(AUTHOR_TOOL_OBJECTS)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/tools/pack: $(PACK_TOOL_OBJECTS)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/sanitize/emitter_test_runner: $(EMITTER_SANITIZER_OBJECTS)
	@mkdir -p $(@D)
	$(SANITIZER_CC) -fsanitize=address,undefined $^ -o $@

build/descriptor-sanitize/descriptor_test_runner: $(DESCRIPTOR_SANITIZER_OBJECTS)
	@mkdir -p $(@D)
	$(SANITIZER_CC) -fsanitize=address,undefined $^ -o $@

build/debug/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(COMMON_CFLAGS) $(DEBUG_CFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

build/debug/src/main.o build/release/src/main.o: generated/descriptors.h
build/test/tests/test_validator.o: generated/descriptors.h

build/release/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(COMMON_CFLAGS) $(RELEASE_CFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

build/test/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(COMMON_CFLAGS) $(DEBUG_CFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

build/tool/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(COMMON_CFLAGS) $(DEBUG_CFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

build/sanitize/%.o: %.c
	@mkdir -p $(@D)
	$(SANITIZER_CC) $(CPPFLAGS) $(COMMON_CFLAGS) -O1 -g \
		-fno-omit-frame-pointer -fsanitize=address,undefined \
		-MMD -MP -c $< -o $@

build/descriptor-sanitize/%.o: %.c
	@mkdir -p $(@D)
	$(SANITIZER_CC) $(CPPFLAGS) $(COMMON_CFLAGS) -O1 -g \
		-fno-omit-frame-pointer -fsanitize=address,undefined \
		-MMD -MP -c $< -o $@

clean:
	rm -rf build

-include $(DEPENDENCY_FILES)
