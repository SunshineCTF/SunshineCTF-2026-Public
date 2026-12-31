#ifndef INTMOD_TEST_SUPPORT_H
#define INTMOD_TEST_SUPPORT_H

#include <stdbool.h>

void intmod_test_record_failure(
    const char *file,
    int line,
    const char *expression
);

unsigned int intmod_test_failure_count(void);

#define INTMOD_TEST_CHECK(condition)                                           \
    do {                                                                        \
        if (!(condition)) {                                                     \
            intmod_test_record_failure(__FILE__, __LINE__, #condition);         \
        }                                                                       \
    } while (false)

#endif

