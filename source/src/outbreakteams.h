#ifndef OUTBREAKTEAMS_H
#define OUTBREAKTEAMS_H

// Keep stock wire IDs stable; new sides are only admitted in Outbreak Teams.
enum
{
    TEAM_CLA = 0, TEAM_RVSF, TEAM_CLA_SPECT, TEAM_RVSF_SPECT, TEAM_SPECT,
    TEAM_GREEN, TEAM_GOLD, TEAM_GREEN_SPECT, TEAM_GOLD_SPECT,
    TEAM_NUM, TEAM_ANYACTIVE
};
enum { OUTBREAK_TEAM_COUNT = 4, OUTBREAK_TEAM_CAPACITY = 4 };

inline bool team_isvalid(int t) { return t >= 0 && t < TEAM_NUM; }
inline bool team_isactive(int t) { return t == TEAM_CLA || t == TEAM_RVSF || t == TEAM_GREEN || t == TEAM_GOLD; }
inline bool team_isspect(int t) { return team_isvalid(t) && !team_isactive(t); }
inline int team_base(int t)
{
    if(t == TEAM_GREEN || t == TEAM_GREEN_SPECT) return 2;
    if(t == TEAM_GOLD || t == TEAM_GOLD_SPECT) return 3;
    return t & 1;
}
inline int team_frombase(int t) { return t == 0 ? TEAM_CLA : t == 1 ? TEAM_RVSF : t == 2 ? TEAM_GREEN : t == 3 ? TEAM_GOLD : TEAM_SPECT; }
inline int team_group(int t) { return t == TEAM_SPECT ? TEAM_SPECT : team_frombase(team_base(t)); }
inline int team_tospec(int t)
{
    return t == TEAM_SPECT ? TEAM_SPECT : t == TEAM_GREEN ? TEAM_GREEN_SPECT : t == TEAM_GOLD ? TEAM_GOLD_SPECT :
        t == TEAM_GREEN_SPECT || t == TEAM_GOLD_SPECT ? t : team_base(t) + TEAM_CLA_SPECT;
}
// Only the legacy flag/arena modes have an opposite side.
inline int team_opposite(int t) { return t >= TEAM_CLA && t <= TEAM_RVSF_SPECT ? t ^ 1 : TEAM_SPECT; }
inline int team_skinbase(int t) { return team_base(t) & 1; }
inline bool team_allowed(int t, bool fourteams)
{
    return team_isvalid(t) && (fourteams || t <= TEAM_SPECT);
}
inline const float *outbreak_color(int base)
{
    static const float rgb[4][3] = {
        {1, .19f, .15f}, {.18f, .46f, 1}, {.16f, 1, .30f}, {1, .78f, .12f}
    };
    return rgb[base];
}
inline int outbreak_team_pick(const int counts[OUTBREAK_TEAM_COUNT])
{
    int pick = -1;
    for(int i = 0; i < OUTBREAK_TEAM_COUNT; ++i)
        if(counts[i] < OUTBREAK_TEAM_CAPACITY && (pick < 0 || counts[i] < counts[pick])) pick = i;
    return pick < 0 ? TEAM_SPECT : team_frombase(pick);
}

#endif
