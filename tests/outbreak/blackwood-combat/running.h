// Included only in the probe's private copy of soloinfected.h, in namespace
// solo. Do not reuse alarm.until (also suppresses hearing) or waveUntil
// (also changes visual range, memory, hearing and interception).
static int trialUntil[WALKER_CAP], trialLife[WALKER_CAP];

static bool trialRunning(const infected &w)
{
    const int id = &w - &zombie(0);
    return id >= 0 && id < WALKER_CAP && trialLife[id] == w.generation &&
           sg->gamemillis < trialUntil[id];
}

extern "C" EMSCRIPTEN_KEEPALIVE int trial_run(int slot, int ms)
{
    if(slot < 0 || slot >= WALKER_CAP || ms != solo_walker::alarm::RUN_MS) return 0;
    const infected &w = zombie(slot);
    if(!w.hp || w.kind != WALKER) return 0;
    trialLife[slot] = w.generation;
    trialUntil[slot] = sg->gamemillis + ms;
    return 1;
}
