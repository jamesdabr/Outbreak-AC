#ifndef OUTBREAKROUND_H
#define OUTBREAKROUND_H

namespace outbreak_round
{
    enum { GATHER, RUN, EXIT, RESULTS };
#ifdef OUTBREAK_TEST_PHASE_MS
    // Explicit build-only timing for automated smoke tests; never a player setting.
    static_assert(OUTBREAK_TEST_PHASE_MS > 0 && OUTBREAK_TEST_PHASE_MS <= 300000, "invalid test timing");
    const int PHASE_MS = OUTBREAK_TEST_PHASE_MS;
#else
    const int PHASE_MS = 4 * 60 * 1000;
#endif
    const int DURATION_MS = 3 * PHASE_MS;
#ifdef OUTBREAK_BROWSER_SOLO
    const int REVIVE_MS = 3000;
#else
    const int REVIVE_MS = 5000;
#endif
    const int REVIVE_HEALTH = 40;
    const float REVIVE_RANGE = 6.0f;
    inline int bleedtime(int stage) { return stage == GATHER ? 60000 : stage == RUN ? 30000 : 15000; }
    inline int elapsed(int millis) { return millis < 0 ? 0 : millis > DURATION_MS ? DURATION_MS : millis; }
    inline int phase(int millis) { return elapsed(millis) / PHASE_MS; }
    inline bool exit_open(int millis) { return phase(millis) == EXIT; }
    inline const char *name(int phase)
    {
        return phase == GATHER ? "Gather" : phase == RUN ? "Make the run" : phase == EXIT ? "Attempt to exit" : "Round over";
    }
    inline const char *result(bool extracted, int winners)
    {
        return winners == 0 ? "EVERYONE LOST - nobody extracted" : extracted ? "YOU WIN - extracted" : "YOU LOSE - did not extract";
    }
    constexpr float BOARD_RADIUS = 4.f;
    inline bool inside(float dx, float dy, float dz) { return dx*dx + dy*dy <= BOARD_RADIUS*BOARD_RADIUS && dz >= -2.0f && dz <= 2.0f; }
}

#endif
