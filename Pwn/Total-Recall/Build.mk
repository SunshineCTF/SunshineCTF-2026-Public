TARGET := total_recall
SRCS   := total_recall.S

NO_EXTRA_FLAGS := 1
NO_UNBUFFERED_STDIO := 1
CFLAGS  := -nostdlib -static -no-pie -Wl,--build-id=none -fno-stack-protector
LDFLAGS := -nostdlib -static -no-pie -Wl,--build-id=none -Wl,-s
STRIP   := 1

PUBLISH_BUILD := $(TARGET)

DOCKER_IMAGE     := total_recall
DOCKER_PORTS     := 26003
DOCKER_TIMELIMIT := 30
