#include "intmod/vm_state.h"

#include <string.h>

void intmod_vm_state_reset(
    intmod_vm_state_t *const state,
    const uint32_t entry_pc,
    const uint64_t initial_cookie
)
{
    if (state == NULL) {
        return;
    }

    (void)memset(state, 0, sizeof(*state));
    state->control.logical_pc = entry_pc;
    state->control.transition_cookie = initial_cookie;
    state->control.expected_trap = INTMOD_TRAP_BREAKPOINT;
}

