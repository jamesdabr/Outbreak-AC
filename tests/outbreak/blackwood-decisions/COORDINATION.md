# Blackwood Solo coordination results

47,600 nine-second trials across 7,600 matched starting conditions. Each scenario covers four squad profiles, 50 seeds and both assignments of the two CPU slots. Each percentage in the scenario tables covers 400 trials. A dash means the rule was inapplicable.

**Current** uses the live decision tree alone. Other columns apply additional test rules after the live decisions. See the [earlier experiment](https://github.com/jamesdabr/Outbreak-AC/blob/c0c6cce9/tests/outbreak/blackwood-decisions/COORDINATION.md) for the same scenarios before integration.

[Experiment design and limitations](README.md#two-bot-coordination) · [Test rules](coordination.h)

## Pursuit

Both bots had to stay up and clear the Walkers. The final column isolates survival with the current decisions.

| Situation | Current | Retreat | Cover | Both | Split | Current survival |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| P1 · One Walker chasing a wounded bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P2 · Two Walkers in the original wounded teammate setup | 99.0% | 99.0% | 99.0% | 99.2% | 99.2% | 100.0% |
| P3 · Same pair approaching from the west | 99.0% | 99.0% | 98.8% | 98.5% | 98.5% | 100.0% |
| P4 · Two Walkers approaching from opposite sides | 96.5% | 96.5% | 96.5% | 97.0% | 96.5% | 100.0% |
| P5 · Two fast Walkers chasing a wounded bot | 98.8% | 98.8% | 97.8% | 98.8% | 98.8% | 100.0% |
| P6 · A wounded bot with a Walker already close | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P7 · One pursuer per healthy bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P8 · Two Walkers chasing a healthy bot | 90.2% | 90.2% | 90.2% | 90.2% | 90.2% | 100.0% |
| P9 · Wounded bot between two close fast Walkers | 67.5% | 35.0% | 63.5% | 32.0% | 31.0% | 68.0% |
| P10 · Same trap with one hit of health remaining | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% |

## Rescue

Both bots and the patient had to be standing at the end. Deadline changes only the decision to continue an accepted revive. The combined rules add the same decision to Finish. R9 repeats 50 varied layouts across the four profiles and both slot assignments.

| Situation | Current | Cover | Split | Finish | Combined | Deadline |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| R1 · Quiet rescue with two eligible helpers | 100.0% | 100.0% | 100.0% | — | — | — |
| R2 · Wounded helper already reviving under pursuit | 96.0% | 100.0% | 100.0% | 100.0% | 100.0% | 96.0% |
| R3 · 4.2 s to bleed-out and a blocked firing lane | 99.0% | 99.0% | 99.0% | 99.0% | 99.0% | 99.0% |
| R4 · Two pursuers interrupt an accepted revive | 20.5% | 23.5% | 23.5% | 23.5% | 23.5% | 20.5% |
| R5 · Same deadline as R3 with the guard off-axis | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| R6 · Same deadline and lane as R3 with a 42 HP helper | 49.0% | 49.0% | 49.0% | 49.0% | 49.0% | 49.0% |
| R7 · Same as R3 with 9 s to bleed-out | 97.0% | 97.0% | 97.0% | 97.0% | 97.0% | 97.0% |
| R8 · Same as R3 with a 14 HP helper | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% |
| R9 · Varied health, deadline and attacker positions | 37.0% | 36.8% | 36.5% | 36.5% | 42.2% | 42.8% |

## Rescue decisions under changing conditions

R9 starts with a revive in progress. An interrupted rescue can still succeed if there is time to start again. HP lost is the mean across all 400 trials per rule, including failures.

| Rule | Interrupted | Guard fired during aid | Everyone standing | HP lost |
| --- | ---: | ---: | ---: | ---: |
| current | 282 | 197 | 148 | 3.9 |
| cover | 283 | 197 | 147 | 3.8 |
| finish | 275 | 205 | 146 | 4.4 |
| deadline | 266 | 211 | 171 | 4.5 |
| risk | 259 | 219 | 169 | 5.1 |

## Costs and tradeoffs

Gains and losses count matched outcomes that flipped. HP lost and shots are averages per trial across the team. The final column counts trials in which both bots requested the same target on at least one tick.

| Comparison | Pairs | Gains | Losses | HP lost | Shots | Same target |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| P1–P10 · current → retreat | 4000 | 25 | 155 | 3.2 → 3.7 | 8.0 → 7.9 | 288 → 262 |
| P1–P10 · current → cover | 4000 | 18 | 39 | 3.2 → 3.3 | 8.0 → 8.1 | 288 → 1760 |
| P1–P10 · current → both | 4000 | 35 | 176 | 3.2 → 3.8 | 8.0 → 8.0 | 288 → 1706 |
| P1–P10 · both → split | 4000 | 30 | 36 | 3.8 → 3.8 | 8.0 → 8.0 | 1706 → 1250 |
| R2–R8 · current → deadline | 2800 | 0 | 0 | 2.8 → 2.8 | 5.3 → 5.3 | 93 → 93 |
| R2–R8 · split → finish | 2800 | 0 | 0 | 2.8 → 2.8 | 5.4 → 5.4 | 383 → 231 |
| R2–R8 · finish → risk | 2800 | 0 | 0 | 2.8 → 2.8 | 5.4 → 5.4 | 231 → 231 |
| R9 · current → deadline | 400 | 23 | 0 | 3.9 → 4.5 | 6.9 → 6.9 | 21 → 25 |

## Personality and slot checks

Each profile has 100 trials per cell. All cells use the live decisions alone. Profile differences in these rescues include the chosen health reserves.

| Squad profile | P2 | R3 | R5 | R6 | R8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Aggressive | 100.0% | 100.0% | 100.0% | 100.0% | 0.0% |
| Cautious | 98.0% | 100.0% | 100.0% | 0.0% | 0.0% |
| Opportunistic | 98.0% | 96.0% | 100.0% | 0.0% | 0.0% |
| Objective | 100.0% | 100.0% | 100.0% | 96.0% | 0.0% |

| Wounded bot in P2 | Both standing | Both standing and threats cleared |
| --- | ---: | ---: |
| CPU slot 1 | 100.0% | 99.0% |
| CPU slot 2 | 100.0% | 99.0% |

| Close fast Walkers in P9 | Both standing | Both standing and threats cleared |
| --- | ---: | ---: |
| current | 68.0% | 67.5% |
| retreat | 35.0% | 35.0% |
| cover | 63.5% | 63.5% |
| both | 32.0% | 32.0% |
| split | 31.0% | 31.0% |
