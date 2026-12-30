"""The Locker reuses the render mesh and preserves the animated head tag."""
from pathlib import Path
import struct
import unittest

from tools.content import survivor

MODELS = Path(__file__).resolve().parents[2] / 'packages/models'


class SurvivorTest(unittest.TestCase):
    def test_preview(self):
        models = survivor.preview(MODELS)
        for name, folder in [('body', 'playermodels'), ('rifle', 'weapons/assault/world')]:
            data = (MODELS / folder / 'tris.md2').read_bytes()
            h = struct.unpack_from('<17i', data)
            mesh = models[name]
            self.assertEqual(len(mesh['indices']), 3*h[8])
            self.assertEqual(len(mesh['xyz'])*2, len(mesh['uv'])*3)
            self.assertLess(max(mesh['indices']), len(mesh['xyz'])//3)
            # MD2 addresses texel centers. One stock rifle point extends
            # slightly past 1.0 and both renderers clamp to the edge.
            for axis, size in enumerate(h[2:4]):
                self.assertTrue(all(-.5/size <= t <= 1+.5/size for t in mesh['uv'][axis::2]))
        self.assertEqual(len(models['rifle']['xyz']), len(models['rifle']['slung']))
        self.assertNotEqual(models['rifle']['xyz'], models['rifle']['slung'])

    def test_head_anchors_and_animation(self):
        original = (MODELS / 'playermodels/tris.md2').read_bytes()
        h = struct.unpack_from('<17i', original)
        staged = survivor.unmask(original, h)
        self.assertEqual(staged[:h[14]], original[:h[14]])
        self.assertEqual(staged[h[15]:], original[h[15]:])
        self.assertEqual(h[10]+len(survivor.CHANNELS)*(survivor.STEPS+1), 323)
        self.assertNotEqual(staged, original)
        allowed = {72, 73, 74, 85, 101, 102, 103, 104, 105, 107}
        for frame in range(h[10]):
            offset = h[14]+frame*h[4]
            self.assertEqual(staged[offset:offset+40], original[offset:offset+40])
            for i in range(h[6]):
                start = offset+40+4*i
                lo = start+3 if i in allowed else start
                self.assertEqual(staged[lo:start+4], original[lo:start+4])
        pose = survivor.read(staged, h, 0)
        self.assertLess(pose[103][0], pose[77][0])  # lips behind the nose
        xyz = survivor.preview(MODELS)['body']['xyz']
        for idx, raw in [(215, 95), (223, 97), (188, 77)]:
            self.assertEqual(xyz[idx*3:idx*3+3], [round(x, 3) for x in pose[raw]])
