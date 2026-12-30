#ifndef OUTBREAK_SOLO_POPULATION_H
#define OUTBREAK_SOLO_POPULATION_H

// The authority and the online renderer address the same pool by slot.
// Common infected share a budget. Predator slots follow them.
namespace solo_population
{
    constexpr int SCALE = 4;
    constexpr int COMMON = 384*SCALE, PREDATORS = 3, TOTAL = COMMON+PREDATORS;
}
#endif
