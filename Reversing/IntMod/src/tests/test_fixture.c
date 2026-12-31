#include "test_fixture.h"

const uint8_t intmod_test_expected_flag[INTMOD_FLAG_LENGTH + (size_t)1] =
    "sun{I_L0v3_Int3rrupts&SelfMod!!!}";

_Static_assert(
    (sizeof(intmod_test_expected_flag) - (size_t)1) == INTMOD_FLAG_LENGTH,
    "test flag length does not match the challenge contract"
);
