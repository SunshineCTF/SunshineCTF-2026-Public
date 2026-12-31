TARGET := revolution

OFLAGS := -O2
NX     := 1
RELRO  := partial
STRIP  := 1

PUBLISH_BUILD := $(TARGET)
PUBLISH_LIBC  := libc.so.6
PUBLISH_LD    := ld-linux-x86-64.so.2

DOCKER_IMAGE     := print_print_revolution
DOCKER_PORTS     := 26002
DOCKER_TIMELIMIT := 30
