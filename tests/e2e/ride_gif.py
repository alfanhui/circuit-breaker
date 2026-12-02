"""The data bus's ride from a recorded film (bus_ride.steps): its last SECONDS seconds of frames,
written out as PNGs for a GIF (every STEP-th), and the frame rate the game drew at, second by
second: a frame shown twice (the same picture two fields running) is a game at 30 frames a second,
none twice is 60. Python's standard library only: the PNGs are cut from the film as they are.

  ride_gif.py MOVIE OUT [SECONDS] [STEP]
"""
import sys
import glitch


def main(movie, out, seconds=7.0, step=2):
    offsets = glitch.frame_offsets(movie)
    with open(movie, "rb") as f:
        data = f.read()
    first = max(0, len(offsets) - int(seconds * 60))
    # Each second: how many fields showed the same picture as the one before (the PNG's bytes
    # compared: Mednafen writes the same picture as the same bytes)
    line = []
    for start in range(first, len(offsets), 60):
        repeats = 0
        for i in range(max(start, 1), min(start + 60, len(offsets))):
            a, b = offsets[i - 1], offsets[i]
            if data[a[0]:a[1]] == data[b[0]:b[1]]:
                repeats += 1
        line.append(repeats)
    print("frames %d; fields repeated, a second at a time from %d: %s" % (len(offsets), first, line))
    n = 0
    for i in range(first, len(offsets), step):
        with open("%s/ride_%03d.png" % (out, n), "wb") as f:
            f.write(data[offsets[i][0]:offsets[i][1]])
        n += 1
    print("wrote %d frames" % n)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], float(sys.argv[3]) if len(sys.argv) > 3 else 7.0,
         int(sys.argv[4]) if len(sys.argv) > 4 else 2)
