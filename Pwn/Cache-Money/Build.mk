TARGET := cache_money

OFLAGS := -O2
NX     := 1
RELRO  := partial
CANARY := normal
STRIP  := 1

PUBLISH_BUILD := $(TARGET)
PUBLISH_LIBC  := libc.so.6
PUBLISH_LD    := ld-linux-x86-64.so.2

DOCKER_IMAGE     := cache_money
DOCKER_PORTS     := 26004
DOCKER_TIMELIMIT := 30
