#ifndef INTMOD_COMMON_H
#define INTMOD_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define INTMOD_FLAG_LENGTH ((size_t)33)
#define INTMOD_PADDED_LENGTH ((size_t)40)
#define INTMOD_ARRAY_LENGTH(array) (sizeof(array) / sizeof((array)[0]))

typedef enum {
    INTMOD_OK = 0,
    INTMOD_ERROR_INVALID_ARGUMENT,
    INTMOD_ERROR_OUT_OF_RANGE,
    INTMOD_ERROR_INVALID_STATE,
    INTMOD_ERROR_UNSUPPORTED,
    INTMOD_ERROR_SYSTEM,
    INTMOD_ERROR_INTEGRITY
} intmod_status_t;

typedef enum {
    INTMOD_TRAP_BREAKPOINT = 0,
    INTMOD_TRAP_ILLEGAL_INSTRUCTION,
    INTMOD_TRAP_DIVIDE_ERROR,
    INTMOD_TRAP_COUNT
} intmod_trap_kind_t;

const char *intmod_status_string(intmod_status_t status);

#if defined(INTMOD_TRACE)
void intmod_trace(const char *format, ...)
    __attribute__((format(printf, 1, 2)));
#define INTMOD_TRACEF(...) intmod_trace(__VA_ARGS__)
#else
#define INTMOD_TRACEF(...) ((void)0)
#endif

#endif

