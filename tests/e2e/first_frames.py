"""The first frames shown after a black stretch in a recorded film (boot_frames.steps): each one's
mean colour, and the first few saved as PNGs to look at. Python's standard library only.

  first_frames.py MOVIE OUT [COUNT]
"""
import sys
import glitch


def mean(frame):
    width, height, rgb = frame
    n = width * height
    step = 7  # every 7th pixel: enough for a mean
    r = sum(rgb[i * 3] for i in range(0, n, step))
    g = sum(rgb[i * 3 + 1] for i in range(0, n, step))
    b = sum(rgb[i * 3 + 2] for i in range(0, n, step))
    k = len(range(0, n, step))
    return r // k, g // k, b // k


def main(movie, out, count=8):
    offsets = glitch.frame_offsets(movie)
    with open(movie, "rb") as f:
        data = f.read()
    frame = lambda i: glitch.decode_png(data[offsets[i][0]:offsets[i][1]])
    # Back from the end (the game's up there) to the loading's black: decoding every frame of the
    # film in pure Python would take minutes, the last second or two is enough
    i = len(offsets) - 1
    while i > 0 and sum(mean(frame(i))) >= 6:
        i -= 1
    first = i + 1  # the first frame shown after the black
    print("frames %d, the first after the black: %d" % (len(offsets), first))
    for k in range(first - 1, min(first + count, len(offsets))):
        fr = frame(k)
        print(k - first, mean(fr))
        with open("%s/first_%02d.png" % (out, k - first + 1), "wb") as f:
            f.write(glitch.encode_png(*fr))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 8)
