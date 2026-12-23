# Blackwood Solo coordination results

47,600 nine-second trials across 7,600 matched starting conditions. Each scenario covers four squad profiles, 50 seeds and both assignments of the two CPU slots. Each percentage in the scenario tables covers 400 trials. A dash means the rule was inapplicable.

[Experiment design and limitations](README.md#two-bot-coordination) · [Test rules](coordination.h)

## Pursuit

Both bots had to stay up and clear the Walkers. The final column isolates survival with the current decisions.

| Situation | Current | Retreat | Cover | Both | Split | Current survival |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| P1 · One Walker chasing a wounded bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P2 · Two Walkers in the original wounded teammate setup | 90.2% | 90.2% | 91.0% | 91.8% | 91.8% | 100.0% |
| P3 · Same pair approaching from the west | 95.2% | 96.5% | 97.2% | 97.5% | 97.5% | 100.0% |
| P4 · Two Walkers approaching from opposite sides | 87.8% | 93.0% | 95.0% | 95.8% | 94.8% | 100.0% |
| P5 · Two fast Walkers chasing a wounded bot | 89.8% | 89.5% | 93.5% | 93.5% | 93.5% | 100.0% |
| P6 · A wounded bot with a Walker already close | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P7 · One pursuer per healthy bot | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% |
| P8 · Two Walkers chasing a healthy bot | 90.2% | 90.2% | 90.2% | 90.2% | 90.2% | 100.0% |
| P9 · Wounded bot between two close fast Walkers | 67.2% | 35.0% | 63.5% | 32.0% | 31.0% | 68.0% |
| P10 · Same trap with one hit of health remaining | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% |

## Rescue

Both bots and the patient had to be standing at the end. Deadline changes only the decision to continue an accepted revive. The combined rules add the same decision to Finish. R9 repeats 50 varied layouts across the four profiles and both slot assignments.

| Situation | Current | Cover | Split | Finish | Combined | Deadline |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| R1 · Quiet rescue with two eligible helpers | 100.0% | 100.0% | 100.0% | — | — | — |
| R2 · Wounded helper already reviving under pursuit | 95.0% | 100.0% | 100.0% | 100.0% | 100.0% | 95.0% |
| R3 · 4.2 s to bleed-out and a blocked firing lane | 0.0% | 0.0% | 0.0% | 0.0% | 90.0% | 100.0% |
| R4 · Two pursuers interrupt an accepted revive | 19.0% | 23.5% | 23.5% | 23.5% | 23.5% | 19.0% |
| R5 · Same deadline as R3 with the guard off-axis | 0.0% | 0.0% | 0.0% | 61.0% | 94.8% | 95.8% |
| R6 · Same deadline and lane as R3 with a 42 HP helper | 0.0% | 0.0% | 0.0% | 0.0% | 49.0% | 32.8% |
| R7 · Same as R3 with 9 s to bleed-out | 97.5% | 97.5% | 97.5% | 97.5% | 97.5% | 97.5% |
| R8 · Same as R3 with a 14 HP helper | 0.0% | 14.5% | 0.0% | 0.0% | 0.0% | 0.0% |
| R9 · Varied health, deadline and attacker positions | 14.0% | 16.5% | 16.5% | 20.5% | 41.0% | 35.0% |

## Rescue decisions under changing conditions

R9 starts with a revive in progress. An interrupted rescue can still succeed if there is time to start again. HP lost is the mean across all 400 trials per rule, including failures.

| Rule | Interrupted | Guard fired during aid | Everyone standing | HP lost |
| --- | ---: | ---: | ---: | ---: |
| current | 400 | 29 | 56 | 0.0 |
| cover | 400 | 28 | 66 | 0.0 |
| finish | 344 | 168 | 82 | 1.4 |
| deadline | 321 | 101 | 140 | 3.6 |
| risk | 267 | 219 | 164 | 5.2 |

## Costs and tradeoffs

Gains and losses count matched outcomes that flipped. HP lost and shots are averages per trial across the team. The final column counts trials in which both bots requested the same target on at least one tick.

| Comparison | Pairs | Gains | Losses | HP lost | Shots | Same target |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| P1–P10 · current → retreat | 4000 | 59 | 163 | 3.2 → 3.7 | 7.8 → 7.7 | 282 → 268 |
| P1–P10 · current → cover | 4000 | 82 | 42 | 3.2 → 3.3 | 7.8 → 8.0 | 282 → 1769 |
| P1–P10 · current → both | 4000 | 100 | 179 | 3.2 → 3.8 | 7.8 → 8.0 | 282 → 1708 |
| P1–P10 · both → split | 4000 | 30 | 38 | 3.8 → 3.8 | 8.0 → 7.9 | 1708 → 1243 |
| R2–R8 · current → deadline | 2800 | 914 | 0 | 0.0 → 3.5 | 5.3 → 5.3 | 28 → 147 |
| R2–R8 · split → finish | 2800 | 244 | 0 | 0.0 → 0.5 | 5.3 → 5.3 | 316 → 199 |
| R2–R8 · finish → risk | 2800 | 691 | 0 | 0.5 → 2.9 | 5.3 → 5.4 | 199 → 285 |
| R9 · current → deadline | 400 | 86 | 2 | 0.0 → 3.6 | 6.8 → 6.8 | 0 → 15 |

## Personality and slot checks

Each profile has 100 trials per cell. P2 uses current decisions. R3, R5, R6 and R8 use only the experimental deadline rule. Profile differences in these rescues include the chosen health reserves.

| Squad profile | P2 | R3 | R5 | R6 | R8 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Aggressive | 100.0% | 100.0% | 100.0% | 100.0% | 0.0% |
| Cautious | 98.0% | 100.0% | 100.0% | 0.0% | 0.0% |
| Opportunistic | 63.0% | 100.0% | 83.0% | 0.0% | 0.0% |
| Objective | 100.0% | 100.0% | 100.0% | 31.0% | 0.0% |

| Wounded bot in P2 | Both standing | Both standing and threats cleared |
| --- | ---: | ---: |
| CPU slot 1 | 100.0% | 99.0% |
| CPU slot 2 | 100.0% | 81.5% |

| Close fast Walkers in P9 | Both standing | Both standing and threats cleared |
| --- | ---: | ---: |
| current | 68.0% | 67.2% |
| retreat | 35.0% | 35.0% |
| cover | 63.5% | 63.5% |
| both | 32.0% | 32.0% |
| split | 31.0% | 31.0% |
