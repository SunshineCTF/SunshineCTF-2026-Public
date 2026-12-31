#include "intmod/common.h"

#if defined(INTMOD_TRACE)
#include <stdarg.h>
#include <stdio.h>
#endif

const char *intmod_status_string(const intmod_status_t status)
{
    switch (status) {
    case INTMOD_OK:
        return "ok";
    case INTMOD_ERROR_INVALID_ARGUMENT:
        return "invalid argument";
    case INTMOD_ERROR_OUT_OF_RANGE:
        return "out of range";
    case INTMOD_ERROR_INVALID_STATE:
        return "invalid state";
    case INTMOD_ERROR_UNSUPPORTED:
        return "unsupported";
    case INTMOD_ERROR_SYSTEM:
        return "system error";
    case INTMOD_ERROR_INTEGRITY:
        return "integrity error";
    default:
        return "unknown status";
    }
}

#if defined(INTMOD_TRACE)
void intmod_trace(const char *const format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    (void)vfprintf(stderr, format, arguments);
    va_end(arguments);
}
#endif

