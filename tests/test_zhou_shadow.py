"""
Tests of tools/make_zhou_shadow.py, his shadow's stand-in: its skeleton must be his, bone for bone
(the game draws it in ZHOU.JOM's pose), and its boxes' sides must face out (flattened, jo keeps a
quad by the turn of its corners on the screen: a side turned in would leave a hole in the shadow).
Python's standard library only:

    python tests/test_zhou_shadow.py
"""
import json
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'tools'))
import make_zhou_shadow as shadow  # noqa: E402


class Skeleton(unittest.TestCase):
    def test_the_same_bones_in_the_same_order(self):
        rig = json.load(open(os.path.join(HERE, '..', 'tools', 'zhou', 'zhou.json')))
        made = {b['name'] for b in rig['bones'] if b['name'] not in shadow.SKIP}
        out = shadow.shadow_rig(rig, made)
        self.assertEqual(len(out['bones']), len(rig['bones']))
        for mine, his in zip(out['bones'], rig['bones']):
            self.assertEqual(mine['name'], his['name'])
            self.assertEqual(mine.get('parent'), his.get('parent'))
            self.assertEqual(mine['pivot'], his['pivot'])
        self.assertEqual(out['animations'], [])
        self.assertFalse(out['skin'])

    def test_a_bone_with_no_box_moves_nothing(self):
        rig = {'bones': [{'name': 'hips', 'parent': None, 'pivot': [0, 0, 0]},
                         {'name': 'lapel', 'parent': 'hips', 'pivot': [0, 1, 0]},
                         {'name': 'turn', 'parent': None, 'pivot': [0, 0, 0], 'group': None}]}
        out = shadow.shadow_rig(rig, {'hips'})
        self.assertEqual([b['group'] for b in out['bones']], ['hips', None, None])


class Boxes(unittest.TestCase):
    def setUp(self):
        # A long thin part along a slant: 10 long, 2 by 1 across
        self.points = []
        for t in (-5.0, 5.0):
            for u in (-1.0, 1.0):
                for v in (-0.5, 0.5):
                    self.points.append((t * 0.6 + u * 0.8, t * 0.8 - u * 0.6, v))

    def test_four_long_sides(self):
        corners, faces = shadow.box(self.points)
        self.assertEqual(len(corners), 8)
        self.assertEqual(len(faces), 4)

    def test_each_side_faces_out(self):
        corners, faces = shadow.box(self.points)
        centre = tuple(sum(c[i] for c in corners) / 8.0 for i in range(3))
        for ring, normal in faces:
            p = [corners[i] for i in ring]
            turn = shadow.cross(shadow.sub(p[1], p[0]), shadow.sub(p[3], p[0]))
            middle = tuple(sum(q[i] for q in p) / 4.0 for i in range(3))
            # Anticlockwise seen from outside: the corners' turn points away from the box's middle
            self.assertGreater(shadow.dot(turn, shadow.sub(middle, centre)), 0.0)
            self.assertGreater(shadow.dot(normal, shadow.sub(middle, centre)), 0.0)

    def test_as_long_as_the_part(self):
        corners, _ = shadow.box(self.points)
        mid, axes = shadow.principal(self.points)
        along = [shadow.dot(shadow.sub(c, mid), axes[0]) for c in corners]
        self.assertAlmostEqual(max(along) - min(along), 10.0, places=3)


if __name__ == '__main__':
    unittest.main()
