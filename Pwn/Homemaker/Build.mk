
TARGET := homemaker
UBUNTU_VERSION := 22.04

OFLAGS := -O0
CFLAGS := -fno-omit-frame-pointer
CANARY := all
PIE    := 1
RELRO  := 1
STRIP  := 1
NX := 1

DOCKER_IMAGE := bjj/homemaker
DOCKER_PORTS := 26008
DOCKER_TIMELIMIT := 60

PUBLISH_BUILD := $(TARGET)
