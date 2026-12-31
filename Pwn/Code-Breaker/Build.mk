TARGET := code_breaker

OFLAGS := -O2
NX     := 1
PIE    := 1
CANARY := normal
RELRO  := partial
LDFLAGS := -Wl,-z,relro,-z,lazy
STRIP  := 1

PUBLISH_BUILD := $(TARGET)
PUBLISH_LIBC  := libc.so.6
PUBLISH_LD    := ld-linux-x86-64.so.2

DOCKER_IMAGE     := code_breaker
DOCKER_PORTS     := 26005
DOCKER_TIMELIMIT := 30
