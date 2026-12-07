"""How far his hands go into his body, frame by frame through the form (60 a second).

    python tools/hand_check.py            # the worst frames, and the form's lines they come from

The body here is the torso (character.py's hips, waist and chest groups, the lapel too) at rest.
Each torso bone takes the slice of it at its own heights. A hand's point (hand_ and fing_) is
brought back into each torso bone's rest frame (the inverse of where the bone puts it now). It is
inside if it's nearer the slice's middle than the torso's surface is that way round. That's the
torso's shape at rest, sliced 1.5 units thick and looked at in 24 directions round: near enough to
say a fist is in the hip, not to the last millimetre.

A tool to measure with, not part of the build: make_zhou.py's check does the same (hand_depths).
"""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_zhou   # noqa: E402 (sets character up for Zhou)
import character as C   # noqa: E402


def main():
    F = make_zhou.build_form()
    _, frames, _ = C.sample_form(F)
    worst = C.hand_depths(frames)
    print('frames: %d (%.1f s)' % (len(frames), len(frames) / 60.0))
    for s in 'rl':
        d, fi = worst[s][0], worst[s][1]
        print('hand_%s: deepest %.2f units into the body (%.1f cm) at %.2f s, form line %d' %
              (s, d, d * 2.3, fi / 60.0, F.where[frames[fi][2]]))
    # Which frames are a key's own pose (the last frame of the way to it), and which are between
    keyed = {fi for fi in range(len(frames)) if fi + 1 == len(frames) or frames[fi + 1][2] != frames[fi][2]}
    by_line = {}
    for fi, s, d in worst['all']:
        line = (F.where[frames[fi][2]], fi in keyed)
        if d > by_line.get((line, s), 0.0):
            by_line[(line, s)] = d
    for ((line, key), s), d in sorted(by_line.items()):
        print('  form line %d, hand_%s, %s: %.2f' % (line, s, 'the key' if key else 'on the way to it', d))


if __name__ == '__main__':
    main()
