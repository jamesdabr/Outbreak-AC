# Blackwood Solo coordination results

47,600 nine-second trials across 7,600 matched starting conditions. Each scenario covers four squad profiles, 50 seeds and both assignments of the two CPU slots. Each percentage in the scenario tables covers 400 trials. A dash means the rule was inapplicable.

**Current** uses the live decision tree alone. Other columns apply additional test rules after the live decisions. See the [earlier experiment](https://github.com/jamesdabr/Outbreak-AC/blob/c0c6cce9/tests/outbreak/blackwood-decisions/COORDINATION.md) for the same scenarios before integration.

[Experiment design and limitations](README.md#two-bot-coordination) · [Test rules](coordination.h)

## Pursuit

Both bots had to stay up and clear the Walkers. The final column isolates survival with the current decisions.

| Situation | Current | Retreat | Cover | Both | Split | Current survival |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| P1 · One Walker chasing a wounded bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P2 · Two Walkers in the original wounded teammate setup | 100.0% | 99.8% | 100.0% | 99.5% | 99.5% | 100.0% |
| P3 · Same pair approaching from the west | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P4 · Two Walkers approaching from opposite sides | 93.5% | 97.0% | 93.8% | 97.2% | 97.0% | 100.0% |
| P5 · Two fast Walkers chasing a wounded bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P6 · A wounded bot with a Walker already close | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P7 · One pursuer per healthy bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P8 · Two Walkers chasing a healthy bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P9 · Wounded bot between two close fast Walkers | 69.0% | 33.0% | 62.0% | 33.0% | 32.0% | 69.0% |
| P10 · Same trap with one hit of health remaining | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% |

## Rescue

Both bots and the patient had to be standing at the end. Deadline changes only the decision to continue an accepted revive. The combined rules add the same decision to Finish. R9 repeats 50 varied layouts across the four profiles and both slot assignments.

| Situation | Current | Cover | Split | Finish | Combined | Deadline |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| R1 · Quiet rescue with two eligible helpers | 100.0% | 100.0% | 100.0% | — | — | — |
| R2 · Wounded helper already reviving under pursuit | 92.0% | 100.0% | 100.0% | 100.0% | 100.0% | 92.0% |
| R3 · 4.2 s to bleed-out and a blocked firing lane | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| R4 · Two pursuers interrupt an accepted revive | 39.0% | 46.0% | 46.0% | 46.0% | 47.0% | 40.0% |
| R5 · Same deadline as R3 with the guard off-axis | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| R6 · Same deadline and lane as R3 with a 42 HP helper | 50.0% | 50.0% | 50.0% | 50.0% | 50.0% | 50.0% |
| R7 · Same as R3 with 9 s to bleed-out | 98.0% | 98.0% | 98.0% | 98.0% | 98.0% | 98.0% |
| R8 · Same as R3 with a 14 HP helper | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% |
| R9 · Varied health, deadline and attacker positions | 40.0% | 40.5% | 40.5% | 40.5% | 43.5% | 43.8% |

## Rescue decisions under changing conditions

R9 starts with a revive in progress. An interrupted rescue can still succeed if there is time to start again. HP lost is the mean across all 400 trials per rule, including failures.

| Rule | Interrupted | Guard fired during aid | Everyone standing | HP lost |
| --- | ---: | ---: | ---: | ---: |
| current | 272 | 206 | 160 | 4.9 |
| cover | 270 | 209 | 162 | 4.5 |
| finish | 262 | 217 | 162 | 5.1 |
| deadline | 260 | 208 | 175 | 5.3 |
| risk | 253 | 219 | 174 | 5.2 |

## Costs and tradeoffs

Gains and losses count matched outcomes that flipped. HP lost and shots are averages per trial across the team. The final column counts trials in which both bots requested the same target on at least one tick.

| Comparison | Pairs | Gains | Losses | HP lost | Shots | Same target |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| P1–P10 · current → retreat | 4000 | 34 | 165 | 3.2 → 3.7 | 8.4 → 8.4 | 252 → 268 |
| P1–P10 · current → cover | 4000 | 1 | 28 | 3.2 → 3.3 | 8.4 → 8.6 | 252 → 1774 |
| P1–P10 · current → both | 4000 | 42 | 173 | 3.2 → 3.7 | 8.4 → 8.6 | 252 → 1831 |
| P1–P10 · both → split | 4000 | 24 | 29 | 3.7 → 3.8 | 8.6 → 8.5 | 1831 → 1331 |
| R2–R8 · current → deadline | 2800 | 4 | 0 | 2.8 → 2.8 | 5.3 → 5.3 | 110 → 110 |
| R2–R8 · split → finish | 2800 | 0 | 0 | 2.5 → 3.2 | 5.4 → 5.4 | 397 → 209 |
| R2–R8 · finish → risk | 2800 | 4 | 0 | 3.2 → 3.2 | 5.4 → 5.4 | 209 → 209 |
| R9 · current → deadline | 400 | 15 | 0 | 4.9 → 5.3 | 7.2 → 7.2 | 17 → 18 |

## Personality and slot checks

Each profile has 100 trials per cell. All cells use the live decisions alone. Profile differences in these rescues include the chosen health reserves.

| Squad profile | P2 | R3 | R5 | R6 | R8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Aggressive | 100.0% | 100.0% | 100.0% | 100.0% | 0.0% |
| Cautious | 100.0% | 100.0% | 100.0% | 0.0% | 0.0% |
| Opportunistic | 100.0% | 100.0% | 100.0% | 0.0% | 0.0% |
| Objective | 100.0% | 100.0% | 100.0% | 100.0% | 0.0% |

| Wounded bot in P2 | Both standing | Both standing and threats cleared |
| --- | ---: | ---: |
| CPU slot 1 | 100.0% | 100.0% |
| CPU slot 2 | 100.0% | 100.0% |

| Close fast Walkers in P9 | Both standing | Both standing and threats cleared |
| --- | ---: | ---: |
| current | 69.0% | 69.0% |
| retreat | 33.0% | 33.0% |
| cover | 62.0% | 62.0% |
| both | 33.0% | 33.0% |
| split | 32.0% | 32.0% |
