# Blackwood pursuit inventory

Surveyed before staging encounters on **173 Dense**, the default generated town at `42a28349`. Coordinates are world (x, y, foot z) in game units. Priorities rank the investigation. They do not imply a confirmed failure. The screenshots have no seed, coordinates or actor state. The minimap scale and orientation suggest the Depot garage and the cut by the northern Pine Trail house. The Clinic has the same cart, rails and stair layout. Both garages are included.

| Priority / location | Survey point | Feature and rise | Available route, risk and expected response |
|---|---|---|---|
| High · Cedar Heights Depot | (311,302,14.4) | 2-wide south rail, +2.4 over deck | Approach on deck at 12, or take north stair at x311 from street. Check for a missed swing at the outside lip and crowding below it. Strike only an exposed body within reach. |
| High · Cedar Heights Clinic | (199,224,14.4) | Matching south rail, +2.4 | From deck or x203 stair. Moving a fraction toward the drop could break targeting. Approach the near side without climbing the railing. |
| High · Clinic crossing | (167,213,14.4) | Bridge curb +2.4, deck +12 above street | Enter from clinic at x149 or garage at x185. Use either lane. Check the rail and the street directly below for false floor changes or attacks through the slab. |
| High · Depot cart | (299,296,15.4) | Maintenance cart roof +3.4 above deck | Approach from either flank at 12. A narrow prop can block the landing. Swipe an exposed target, never climb through the model. |
| High · Pine Trail house | (100,359,11) | Road cut at y357, +11 | From y354 use lower western courses near x78–86 or southern terraces near x96. Avoid retrying the sheer face. Compare lip, inset and crest. |
| High · Pine Trail sawmill | (98,496,11) | +11 on west side of lane x100–107 | Longer way around via north or south skirt and western terraces. Short probes can miss the ascent. Do not scale either vertical lane wall. |
| High · Freight Road | (872,485,8), (872,534,13), (872,604,13) | Separate cargo stacks +8 and +13 | Open aisles around each. A Walker can pull onto the first. Follow-up inspection found a +5 terrace at (886,528) by the second. Test that flank separately. The southern stack at y604 has no intermediate landing. Do not climb or hit it from the street. Staging there only tests a limit. |
| Medium · Pine Trail timber | (135,455,4) | Logs +3/+4 with one-unit gaps | Step or pull by courses, or go around the ends x124/142. Avoid vibrating in a gap. |
| Medium · Highway Gate | (532,512,7), (551,523,5) | Truck +7, crate +5 | Climb from street or lower cab/stack, drop when chasing away. Check for a blocked landing at the lip and separation in crowds. |
| Medium · Highway south bank | (473,598.5,11) | Crest +11, inner courses +4 to +11 | Round the back via the dirt cut near x460 or lower north face. Preserve existing bank pursuit. |
| Medium · Helipad hollow | (391,504,3) | L-shaped bank +1/+2/+3 | Walk from x380 or x404 over the shallow courses. Avoid a needless street detour or a stall on descent. |
| Medium · Cedar apartments | (89,261,0), (98,300,24) | Garden fence +3 near (74,253), door and two +12 flights | Round fence ends, enter front door, follow stair and return at x74. Avoid aiming through the wall or taking a floor shortcut. |
| Medium · North campus | (485,254.5,1) | Bench +1 inside shelter, +11 back wall | Use open ends past posts, step to bench. Check blind corner, path around the screen and short reach through solid cover. |
| Medium · Motor Works | (731,810,12), (720,771,24) | Two +12 vehicle ramps and stair | Turn around divider via (720,810,12) or use independent stair near x744. Follow changing elevation, respect roof and stair core. |
| Medium · Blackwood Dairy | (236,768,12) | Hayloft +12 | Climb outside at x257 then turn west or use inside flight. Avoid cutting the landing corner. |
| Medium · Motor Works freight shed | (740,912,0) | Level cross-aisles beside +11 cargo | Enter from either axis through 12-wide portals. Avoid turning into fittings or losing the target behind cargo. |
| Control · Highway | (508,396,0) | Flush lane and shoulder, +0 | Close directly from either direction. Check ordinary chase speed, line of sight and windup. |

## Evidence

- Generated with [town.generate](../../../tools/content/town.py) and inspected the 18,589 graph points, terrain cells, building plans and 2,016 collision hulls. The graph samples every six units and stores z two units above support. The [street grid](../../../tools/content/checkpoint.py) omits raised terrain. The layered extension adds walkable slabs and stair treads, excluding the tops of railings, furniture and fences. Lane stripes and standard road shoulders are flush.
- [Architecture](../../../tools/content/town_architecture.py) defines solid CLIP boxes separately from decorative trim. [Districts](../../../tools/content/town_districts.py), [street details](../../../tools/content/town_details.py) and [halls](../../../tools/content/town_halls.py) place the collision, portals, yard cover and landings. [Terrain](../../../tools/content/checkpoint.py) defines graded ridges, interchanges, vehicles and container stacks. Subsequent town grading cuts some ridges vertically.
- [Collision](../../../source/src/physics.cpp) uses body radius, clearance and the highest support under the footprint. [Movement](../../../source/src/outbreaksolo.h) accepts ordinary steps up or down by at most 1.25. [Walker pulls](../../../source/src/soloclimb.h) require solid terrain, up to 8 per pull, with 900 ms up and 450 ms down. [Pursuit](../../../source/src/soloinfected.h) combines perception, last known position, graph nodes, local detours, crowd steering and a separate reach test at windup and impact.
