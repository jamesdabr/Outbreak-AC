# Designing Blackwood

Start each location with a decision a player will make there. Sketch where a rival can interrupt it and what changes when infected arrive. Use that sketch to place walls, stairs, windows, cover and loot.

## Map work order

| Phase | Work | Ready to move on when |
| --- | --- | --- |
| 1 | Architecture | The kit can make a deep storefront, an L-shaped wing and a U-shaped courtyard with different floor plans. Stairs, ramps, mezzanines and bridge landings fit the uses of the buildings. Standalone variants work without a neighbor. |
| 2 | Districts and connections | Each district, the routes between districts and the three exit approaches have distinct landmarks, reasons to visit and encounter plans. Follow routes across lot boundaries in both directions. |
| 3 | Environmental detail | Furniture, vehicles, damage and signs explain how the place worked. Players can read the passable gaps, exposed crossings, solid cover and dead ends from the approach. |
| 4 | Procedural towns | Seeds can change the street network, district adjacencies and building combinations while preserving the route choices below. Reject or rebuild combinations that break them. |
| 5 | Extraction and infected movement | Walkers, crowds and the Apex can contest the generated terrain. Resolve pursuit, crowding and extraction behavior against the finished street layouts. |
| 6 | Full internal validation and playtesting | **On hold until all five preceding phases are complete.** Validate the whole map internally before asking the owner to play. |

Design for infected and PvP from Phase 1. Phase 5 is when movement and extraction behavior are tuned. The layouts below are proposals for the main Blackwood map. They do not change the live rules, loot tables or population settings.

## Review each location before drawing the final walls

Use these five questions for a building, a street, a crossing or a whole district. Draw one plan per playable level. Include the neighboring lot and the first cover beyond each exit.

1. **What was here before the outbreak?** Place the public entrance, staff or delivery route and working spaces. Cover the name on the drawing. What still identifies the place?
2. **Why enter?** Mark the shortcut, supplies, view or [task](blackwood-midgame.md) that earns the detour. Show what a solo player gives up by stopping and where a squad can split and regroup.
3. **How do infected reach me?** Trace one Walker, a crowd behind it and the Apex from plausible approaches. Occupy the stair with the front rank. Where can the rest move? For every standable crate, vehicle, railing and deck, explain how infected reach someone at the lip **and** in the middle. Use a valid climb, a walkable route or a legitimate attack within reach. Remove inaccessible perches. Never rely on hits through floors.
4. **How can another player challenge me?** Mark the strongest firing position and everything visible from it. Draw the rival's approach, first exposed step, flank and retreat. Swap sides. Two doors that lead through the same watched landing count as one approach.
5. **What happens when the fight draws infected?** Put a pursuer on the preferred retreat and a rival on the best angle. Identify the last point where each side can change plans. A risky dead end is fair when players can recognize it before committing. Keep mandatory routes out of it.

Record which geometry changed because of the encounter, what a seed can vary and one arrangement to reject. Revisit the sketch when the neighboring lot changes. A door above ground needs an actual landing. A bridge needs both ends and clearance for the street below.

## Worked proposals

### Motor Works · three-level parking garage and dispatch

**Decision.** Cut through the ground-level repair bays or climb for a view of the service street and a possible crossing to dispatch.

| Level | Layout | Encounter that shapes it |
| --- | --- | --- |
| Street | A lift bay and abandoned cars separate the pedestrian stair from a turning vehicle ramp. Leave a continuous aisle beside the cars. | A solo player can bypass the fight. A squad can split between stair and ramp. Walkers pursuing through the bay can reach anyone standing on a car. |
| Middle | Offset the stair landing from the ramp exit behind a concrete core. A short detour into the parts cage costs sight of the stair. Open the bridge only onto a matching dispatch landing. | A defender watching dispatch has to move to see the ramp. A rival can climb behind the core while a crowd fills the stairs. |
| Top | End the ramp and stair on opposite sides of a service enclosure. Leave the street-facing edge exposed. | A player looking down the street gives up sight of one approach. When the Apex comes up the ramp, the defender can break sight behind the enclosure and take the stairs. |

**Combined case.** A shooter on the middle deck fires across the bridge. Walkers follow the shooter up the stairs while a rival climbs the ramp. The shooter can cross into dispatch at the cost of exposure or turn away from the bridge to contest the ramp. In a standalone garage, close the bridge wall and keep a path around the core to the next ramp. Reject a rotation where one position covers both landings and the crossing.

### Market Square · diner with a private flat

**Decision.** Slip from the arcade through the kitchen to the delivery court or risk the upstairs flat for supplies. A narrow frontage opens into a deep room with booths, a serving counter and a kitchen pass. The private stair is visible from the kitchen, with a clearly enclosed landing above.

**Combined case.** A rival watches the front door from the booths. Walkers enter from the arcade after gunfire. The rival has to leave the booth to cover the kitchen, giving a player in the court a chance to push or disengage. Leave clearance around the end of the counter so infected can follow either player. Upstairs, the same stair that brought the looter in also brings pursuit. Keep that commitment optional and aim the flat's window away from the delivery door.

**Seed variation.** Mirror the booths and counter together. Keep the court connected to another street. Reject a neighboring wall that seals the delivery route or turns both entrances toward the same shooter. The flat needs no exterior door.

## District encounter sketches

These are starting situations for Phase 2. Apply the five questions to individual locations within each area.

| Area | Situation to design around |
| --- | --- |
| Cedar Heights | A bridge watcher controls a crossing. Keep an apartment courtyard route below while infected pursue upstairs through either connected building. |
| North Orchard | A farmhouse window overlooks the harvest track. Break its view of the packing shed exit so a player chased through the conveyors can turn into the trees. |
| Blackwood Dairy | A hayloft shooter guards the internal stair. Let rivals use the loading stair and keep its landing clear when Walkers crowd the stalls. |
| Motor Works | Preserve the repair-bay bypass when dispatch and the garage are both contested. |
| North campus | A squad leaving the wards meets fire across the highway. Offset the gym doors so crossing the court with infected behind offers a chance to break sight. |
| Market Square | A fight spills from the diner into the service court. Give the adjoining shops a way out beyond the diner's firing angle. |
| Pine Trail | A rifle covers the long trail. The wooded bypass trades that exposure for close contact at the saw shed. |
| Freight Road | A rival holds the depot lane. Keep a second container cross-aisle usable when a pursuing crowd fills the first. |
| North and south houses | Trace each route from the homes to the next junction. Break long views with offset yards while leaving a way around an occupied porch. |
| Highway Gate | A truck shooter watches the queue. Allow a push through inspection and a Walker climb onto the truck. |
| Helipad | A player leaving the hangar has to cross open ground. Separate the ambulance approach so one shooter cannot pin both arrivals while infected press from behind. |
| Rail Yard | A crowd pours through a carriage while a rival watches the platform. Preserve a way across the tracks outside that sightline and space for pursuing infected to turn. |

## When Phase 6 opens

Repeat the [vertical pursuit checks](../tests/outbreak/blackwood-vertical/README.md) and compare generated towns in ordinary Blackwood matches. Include solo and squad encounters, contested tasks, crowded exits and an Apex appearance. Record the seed, route, player positions and failure point for any safe perch, stalled crowd or unavoidable firing lane.

Compare density and Walker count separately across the same player counts and seeds. Track time to contact, pursuers, damage, stalls and escapes. The [Motor Works to Rail Yard results](../tests/outbreak/blackwood-density/MOTOR_WORKS.md) cover one corridor on one seed. Use them as a baseline before deciding whether a denser town can sustain pressure with fewer infected.
