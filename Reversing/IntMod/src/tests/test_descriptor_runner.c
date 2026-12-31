#include "test_cases.h"
#include "test_support.h"

#include <stdio.h>
#include <stdlib.h>

static unsigned int failure_count;

void intmod_test_record_failure(
    const char *const file,
    const int line,
    const char *const expression
)
{
    (void)fprintf(
        stderr,
        "%s:%d: check failed: %s\n",
        file,
        line,
        expression
    );
    ++failure_count;
}

unsigned int intmod_test_failure_count(void)
{
    return failure_count;
}

int main(void)
{
    intmod_test_xtea();
    intmod_test_control_chain();
    intmod_test_descriptor_store();

    if (intmod_test_failure_count() != 0U) {
        return EXIT_FAILURE;
    }
    (void)puts("Descriptor sanitizer tests passed");
    return EXIT_SUCCESS;
}
