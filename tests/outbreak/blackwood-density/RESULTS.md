# Street density and pressure at Highway Gate

432 CPU encounters across three layouts, three survivor counts and four starting crowds. Each combination uses the same 12 seeds. See the [setup and limits](README.md) and [individual encounters](rooms.csv).

## How many starters escaped?

Column headings give the share of the block occupied by solid cover. Each cell shows individual survivors who boarded as a share of all starters. The last column counts matches with at least one escape across all three layouts. Each additional four CPUs form a rival squad. The zero-Walker control still allows the Apex.

| CPUs | Walkers | Open (5.4%) | Blocks (16.17%) | Dense (26.93%) | Matches with an escape |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 4 | 0 | 100.0% (48/48) | 100.0% (48/48) | 100.0% (48/48) | 36/36 |
| 4 | 12 | 100.0% (48/48) | 100.0% (48/48) | 97.9% (47/48) | 36/36 |
| 4 | 36 | 37.5% (18/48) | 31.2% (15/48) | 27.1% (13/48) | 24/36 |
| 4 | 72 | 2.1% (1/48) | 0.0% (0/48) | 0.0% (0/48) | 1/36 |
| 8 | 0 | 36.5% (35/96) | 33.3% (32/96) | 32.3% (31/96) | 33/36 |
| 8 | 12 | 37.5% (36/96) | 29.2% (28/96) | 27.1% (26/96) | 34/36 |
| 8 | 36 | 34.4% (33/96) | 19.8% (19/96) | 15.6% (15/96) | 29/36 |
| 8 | 72 | 3.1% (3/96) | 0.0% (0/96) | 12.5% (12/96) | 8/36 |
| 12 | 0 | 18.1% (26/144) | 21.5% (31/144) | 12.5% (18/144) | 30/36 |
| 12 | 12 | 20.1% (29/144) | 26.4% (38/144) | 26.4% (38/144) | 34/36 |
| 12 | 36 | 23.6% (34/144) | 23.6% (34/144) | 24.3% (35/144) | 31/36 |
| 12 | 72 | 30.6% (44/144) | 16.7% (24/144) | 16.0% (23/144) | 28/36 |

## Pressure and access

Each row covers 12 encounters. The first four results count rooms where someone entered the defense area, the Apex spawned, boarding opened or someone escaped. Crowd and Chasing are medians of per-match peaks. Crowd counts common infected within 32 units of the gate. Chasing counts visible infected within 25 units focused on one standing CPU.

Across 447,837 samples, we measured how often each standing CPU faced five or more visible pursuers. The 5+ column averages these percentages with equal weight per match. Damage is per starter and includes hits after a down.

| Layout | CPUs | Walkers | Entered | Apex | Opened | Escaped | Crowd | Chasing | 5+ | HP lost to infected | HP lost to survivors |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| open | 4 | 0 | 12 | 12 | 12 | 12 | 0.0 | 1.0 | 0.0% | 0.0 | 0.0 |
| open | 4 | 12 | 12 | 12 | 12 | 12 | 6.5 | 5.0 | 0.8% | 4.6 | 1.2 |
| open | 4 | 36 | 12 | 12 | 10 | 10 | 23.0 | 16.5 | 34.8% | 100.1 | 2.9 |
| open | 4 | 72 | 11 | 11 | 1 | 1 | 48.0 | 29.5 | 49.9% | 129.5 | 1.9 |
| open | 8 | 0 | 12 | 12 | 12 | 12 | 0.0 | 1.0 | 0.0% | 7.6 | 83.8 |
| open | 8 | 12 | 12 | 12 | 12 | 12 | 5.0 | 4.0 | 0.2% | 7.5 | 82.6 |
| open | 8 | 36 | 12 | 12 | 12 | 11 | 18.5 | 13.0 | 9.3% | 40.4 | 56.9 |
| open | 8 | 72 | 12 | 12 | 7 | 3 | 37.0 | 21.0 | 43.6% | 105.6 | 28.2 |
| open | 12 | 0 | 12 | 12 | 12 | 11 | 0.0 | 1.0 | 0.0% | 8.1 | 91.4 |
| open | 12 | 12 | 12 | 12 | 12 | 12 | 5.0 | 4.0 | 0.1% | 8.9 | 88.5 |
| open | 12 | 36 | 12 | 12 | 11 | 10 | 15.0 | 10.0 | 3.4% | 18.9 | 80.6 |
| open | 12 | 72 | 12 | 12 | 12 | 12 | 34.0 | 18.5 | 20.5% | 70.3 | 34.1 |
| blocks | 4 | 0 | 12 | 12 | 12 | 12 | 0.0 | 1.0 | 0.0% | 4.7 | 0.0 |
| blocks | 4 | 12 | 12 | 12 | 12 | 12 | 6.0 | 5.5 | 0.5% | 12.0 | 0.9 |
| blocks | 4 | 36 | 12 | 12 | 9 | 9 | 20.5 | 16.0 | 30.2% | 109.8 | 2.0 |
| blocks | 4 | 72 | 8 | 7 | 2 | 0 | 37.0 | 27.5 | 44.6% | 126.1 | 1.2 |
| blocks | 8 | 0 | 12 | 12 | 10 | 10 | 0.0 | 1.0 | 0.0% | 9.4 | 84.8 |
| blocks | 8 | 12 | 12 | 12 | 11 | 11 | 5.5 | 5.0 | 0.1% | 15.9 | 82.7 |
| blocks | 8 | 36 | 12 | 12 | 11 | 11 | 16.5 | 11.5 | 10.5% | 47.2 | 65.0 |
| blocks | 8 | 72 | 12 | 12 | 0 | 0 | 43.0 | 24.5 | 33.6% | 109.4 | 21.2 |
| blocks | 12 | 0 | 12 | 12 | 12 | 12 | 0.0 | 1.0 | 0.0% | 8.2 | 89.8 |
| blocks | 12 | 12 | 12 | 12 | 12 | 12 | 5.0 | 4.5 | 0.2% | 6.9 | 84.6 |
| blocks | 12 | 36 | 12 | 12 | 11 | 11 | 15.5 | 10.0 | 3.4% | 19.8 | 79.4 |
| blocks | 12 | 72 | 12 | 12 | 10 | 10 | 31.5 | 19.0 | 24.6% | 81.7 | 38.4 |
| dense | 4 | 0 | 12 | 12 | 12 | 12 | 0.0 | 1.0 | 0.0% | 19.4 | 0.0 |
| dense | 4 | 12 | 12 | 12 | 12 | 12 | 5.0 | 5.0 | 0.2% | 27.5 | 2.2 |
| dense | 4 | 36 | 12 | 12 | 5 | 5 | 19.5 | 14.5 | 18.7% | 109.8 | 4.5 |
| dense | 4 | 72 | 8 | 8 | 1 | 0 | 37.0 | 24.0 | 26.7% | 129.9 | 4.2 |
| dense | 8 | 0 | 12 | 12 | 11 | 11 | 0.0 | 1.0 | 0.0% | 12.7 | 84.1 |
| dense | 8 | 12 | 12 | 12 | 11 | 11 | 5.0 | 5.0 | 0.2% | 20.6 | 89.0 |
| dense | 8 | 36 | 12 | 12 | 7 | 7 | 15.5 | 12.0 | 9.5% | 49.5 | 69.0 |
| dense | 8 | 72 | 11 | 11 | 5 | 5 | 35.0 | 19.0 | 13.2% | 78.0 | 46.6 |
| dense | 12 | 0 | 12 | 12 | 8 | 7 | 0.0 | 1.0 | 0.0% | 12.8 | 93.0 |
| dense | 12 | 12 | 12 | 12 | 10 | 10 | 3.5 | 4.0 | 0.0% | 12.9 | 86.7 |
| dense | 12 | 36 | 12 | 12 | 10 | 10 | 14.0 | 9.0 | 3.1% | 31.6 | 73.3 |
| dense | 12 | 72 | 12 | 12 | 6 | 6 | 32.0 | 17.5 | 9.5% | 62.2 | 49.9 |
