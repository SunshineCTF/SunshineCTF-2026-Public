TARGET := mad_libs

OFLAGS := -O0
NX     := 1
PIE    := 1
CANARY := all
RELRO  := partial
LDFLAGS := -Wl,-z,relro,-z,lazy
STRIP  := 1

PUBLISH_BUILD := $(TARGET)
PUBLISH_LIBC  := libc.so.6
PUBLISH_LD    := ld-linux-x86-64.so.2

DOCKER_IMAGE     := mad_libs
DOCKER_PORTS     := 26001
DOCKER_TIMELIMIT := 30
