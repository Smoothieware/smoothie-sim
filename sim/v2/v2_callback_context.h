#pragma once

// Timer and interrupt callbacks may execute on the cooperative player's host
// stack, but are not player task code and must not yield that task.
inline unsigned &sim_v2_callback_depth()
{
    static unsigned depth = 0;
    return depth;
}

struct SimV2CallbackScope {
    SimV2CallbackScope() { ++sim_v2_callback_depth(); }
    ~SimV2CallbackScope() { --sim_v2_callback_depth(); }
};
