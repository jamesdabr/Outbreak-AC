# Blackwood midgame routes

## What the player decides

The 12-minute round gives survivors four minutes to gather, four to make the run and up to four to extract. All times below count down. A team can skip every task and still board. Tasks never select the final exit, reserve seats or reduce the 60-second defense.

| When | Task | Reason to go | Reason to skip |
| --- | --- | --- | --- |
| 08:00–06:00 | **Recon**. Hold E at the radio for 5 seconds. | Immediately rule out one of the three exits for your squad or current pact. Use the head start to avoid a bad crossing. | Only the time before 06:00 has value. An interrupted hold must restart. |
| 08:00–04:00 | **Siren**. Hold E for 3 seconds in the supply district, then leave. | Pull idle Walkers within 120 units toward the alarm for up to 45 seconds while someone loots. | Pursuers keep their targets. Ringing the bell gives away activity and can put the operator in danger. |
| Marked at 08:00, open 07:30–06:00 | **Shared supplies**. Pick what you need from six items. | Rearm after a return or replace weak gear. The 30-second notice gives distant groups time to approach. | The stock is shared. Another survivor can take the item you wanted. |
| 05:45–04:15 | **Salvage**. Loot the site Command ruled out at 06:00. | Recover after a fight or resupply if you were already heading there. | A well-equipped group can move toward the two live candidates while rivals detour. |

At 04:00 eligible returns land, the final exit and seat count become public, and all optional objectives close. See [controls and item lists](../web/solo/README.md#optional-tasks-during-make-the-run).

## Why opposite districts

With Pine Trail supplies and School recon, a player returning at Motor Works would need **1,056–1,068 units** to reach the nearer option. That is about 106 seconds of a 120-second window at the planning pace of 10 units per second. A 30-second redeployment during the run could consume the rest.

The Director now places the radio opposite the first cache. Each row below is a possible match. Values are the shorter of the two walking routes, taking the **longest** result across the pads in each starting area. N, S, W and E refer to the map. Squads rotate through the four corners. Rogues use 32 independent pads.

| First cache and nearby siren | Opposite radio | Cedar Heights NW | North Orchard NE | Blackwood Dairy SW | Motor Works SE | Worst Rogue |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| North campus | Market | 492 | 492 | 402 | 522 | 726 |
| Market Square | School | 384 | 528 | 438 | 438 | 690 |
| Pine Trail | Freight depot | 408 | 348 | 432 | 528 | 768 |
| Freight Road | Ranger station | 342 | 396 | 522 | 420 | 732 |

These are shortest paths on [Blackwood’s six-unit navigation grid](../tools/content/checkpoint.py), with each pad and destination snapped to a nearby node. The grid accounts for walls, doorways and clearance. The 10 units/s estimate allows for turns. It excludes combat and looting. The [route test](../tests/solo/checkpoint_supplies_test.py) checks all 48 pads against all four pairings.

Three practical consequences follow.

- **Choose a side first.** From Cedar Heights with School recon, allow about 38 seconds to reach the radio and five to use it. Leaving at 08:00 gives roughly 77 seconds of private intel. From Motor Works in the same match, Market Square supplies are at most 438 units away. Both routes lead back toward the center.
- **One local diversion fits.** The siren is 84–108 walking units from its cache, about 8–11 seconds. Moving between the cache and the opposite radio takes 594–762 units. Chaining both is risky, especially after a return.
- **Leave salvage when you have what you need.** Highway Gate to either outer exit takes 240 units. Helipad to Rail Yard takes 456. Someone who waits until 04:15 to leave may still be travelling when the exit is confirmed. The last 15 seconds leave enough time to start moving. A full crossing takes longer.

## What changed once the match was moving

In [headless Blackwood rooms](../tests/outbreak/blackwood-decisions/README.md#full-blackwood-rooms), seeds 11–16 per mode, the two human slots disconnected after the first tick. At 08:00 the median distance from a standing CPU to the nearer task was 324 units in Squads and 330 in Rogues. **237 of 251** were within 600 units by then. The map therefore shows a fresh walking distance for each player. A starting district alone cannot predict where someone will be four minutes later.

| Six rooms per mode | First cache used | Salvage used | Recon completed | Siren used |
| --- | ---: | ---: | ---: | ---: |
| Squads | 2 | 4 | 0 | 0 |
| Rogues | 5 | 5 | 1 | 0 |

Counts are rooms with at least one use. The one recon completion came just 7.45 seconds before the public update. These trials measure CPU behavior. Human timing and preferences still need playtesting.

## Next task to test, design only

**Rig a diversion at the abandoned site.** Test this as an alternative to the fixed siren. Give a group that already has a full loadout a reason to consider salvage.

1. At 05:45, the lost site offers one battery beside its supplies. Hold E for three seconds to take it. Damage or leaving range cancels the attempt. Ordinary loot stays accessible.
2. Carry the battery to either of the two remaining approaches. A three-second interaction at the outside edge arms a decoy. A dropped battery stays public. The installation never confirms which exit is real.
3. After a ten-second delay, the decoy draws idle Walkers away from the approach for 30 seconds. Everyone can hear and benefit from it. A group that guessed wrong has spent time helping a route nobody needs.

The longest site-to-site leg is about 46 seconds. With two holds and the delay, budget about 62 seconds before the noise starts. A player starting at 05:45 has roughly 43 seconds of slack before confirmation. Stop accepting activations at 04:10 and expire unused batteries at 04:00. Check how often players reach the battery, finish both holds and actually divert Walkers before considering a permanent change.
