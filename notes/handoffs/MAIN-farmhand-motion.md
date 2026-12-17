# Farmhand animation and movement

- Owner request — Animate and move the existing Farmhand in the Blackwood preview. Codex in the owner chat, based on 9d09619d. The three pre-existing untracked question notes are untouched. No ticket or gameplay contract changes.
- Files — source/src/{browser_map_profile.h,farmhand.h,outbreaksolo.h,rendergl.cpp,rendermodel.cpp}, web/solo/{README.md,checkpoint.py,farmhand.py,index.html} and this handoff. Patch reference is the commit containing this note.

## Implementation

The single-frame preview now uses four looping MD3 clips. Knees follow a two-segment leg solution with a planted stance and different swing heights. The embedded server updates one local actor in Follow me. It crosses the dairy yard, turns toward a visible player, follows at two speeds and stops for inspection. A short memory retains the last sighting before resuming patrol. World collisions can trigger a detour via the existing waypoint graph. The three-angle preview remains available with idle motion.

The preview uses provisional distances and timings. It does not use a roster slot or add infected to regular matches. No attacks, damage, Director, multiplayer replication or physics blocking the human player. Detours use local steering and may stick in crowded geometry. No new dependencies.

## Verification

- PASS — Linux x86_64, Emscripten 7.0.0, Chromium software WebGL. Launch `./play-browser.sh --no-open`. Open its local address, choose Blackwood and Farmhand · Follow me, start the walkthrough and click inside. Observed side-on walking, pivot, approach and idle. Backing up with S produced the faster approach. Also backed up and moved right behind the dairy sign. It obscured the Walker. This check does not prove every obstacle detour. Reload and choose Farmhand · Three angles for the idle lineup.
- PASS — Rebuild the mesh from the repository root and verify the frame table, unique poses, ground contact and planted foot travel at constant speed.

```sh
python3 -B - <<'PY'
from web.solo.farmhand import *
from struct import unpack_from
data=mesh()
count,=unpack_from('<i',data,76)
start,end=unpack_from('<2i',data,100)
assert end==len(data) and count==96
n,m=unpack_from('<2i',data,start+80)
off=start+unpack_from('<i',data,start+100)[0]
assert off+count*n*8==len(data)
for idx,(name,_,rate,stride) in enumerate(CLIPS):
 frames=[data[off+8*n*i:off+8*n*(i+1)] for i in range(idx*FRAMES,(idx+1)*FRAMES)]
 assert len(set(frames))==FRAMES
 for frame in frames:
  assert min(unpack_from('<h',frame,i*8+4)[0] for i in range(n))==0
 for side in [-1,1]:
  for i in range(12):
   a=i/FRAMES+(.5 if side<0 else 0)
   x,z,*_=leg_pose(side,a,stride,3.02,name=='pivot')
   assert z==0
   if stride: assert abs(stride*i/FRAMES + x-stride/4)<1e-6
 print(name, len(frames), rate, 'fps', stride*rate/FRAMES,'units/s')
print(n,m,count,len(data))
PY
```

- NOT RUN — Mac hardware, full matches and exhaustive navigation. The local preview recording uses a fixed capture timestep, so it is not a benchmark.
