"""Pictures out of a Mednafen film (the steps' `record`): every n-th frame from one to another.

    python tests/e2e/film_frames.py tests/build/e2e/film.mov OUT_PREFIX FIRST LAST EVERY

A film has every frame the game showed. A shot (`shot`) is taken at the clock's time, and timed
shots missed Zhou's kicks by a second or more (2026-12-03; SKILLS.md): a film's frames don't. Negative FIRST and LAST count from
the film's end.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glitch  # noqa: E402 (reads the film's frames)


def main(argv):
    rec = glitch.Recording(argv[1])
    n = len(rec)
    first, last, every = int(argv[3]), int(argv[4]), int(argv[5])
    first, last = (first + n if first < 0 else first), (last + n if last < 0 else last)
    print('%d frames in the film' % n)
    for i in range(max(0, first), min(n, last), every):
        with open('%s_%06d.png' % (argv[2], i), 'wb') as f:
            f.write(rec.png(i))   # (the film keeps each frame as a PNG: written out as it is)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
