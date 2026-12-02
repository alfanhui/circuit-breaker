#!/bin/sh
# Bit's spoken "yes", "no" and "YES!" (game/cd_bit.h): cd/BITYES.PCM, BITNO.PCM and BITYAY.PCM.
#
# Run it in a throwaway Alpine container, from the project's folder (nothing to install on the PC):
#
#     docker run --rm -v "$PWD:/w" -w /w alpine:latest sh scripts/make_bit_voice.sh
#
# (In Git Bash on Windows, put MSYS_NO_PATHCONV=1 in front, or the paths get mangled.)
#
# The voice: Flite's "slt" (Flite is a free speech engine from Carnegie Mellon, permissive licence:
# what it says is ours to ship). Chosen by the user, 2026-11-28, from previews, as "x_3_ringmod":
#   1. said quick: 0.85 of slt's length ("its a bit after all. slow voices won't work")
#   2. its silence trimmed off both ends, so a word starts the instant it's played
#   3. 3 semitones lower, the length kept (sox's pitch): between a woman's and a man's, neutral
#   4. ring-modulated by a 220 Hz sine: the voice multiplied by the tone, so each of its frequencies
#      splits into two, 220 Hz either side, out of tune with each other: metallic, a machine's voice
#   5. made small and rough on purpose: 8000 samples a second, 8 bits (a byte) each. A word is ~2-3 KB
#      (16 bits at 22050 would be ~7 times that), and the grit suits it
#
# Format (jo's JoSoundMono8Bit, sound.c): signed 8-bit samples, one channel, no header. sound.c
# plays them at 8000 a second, a little faster for the higher pitches (bit_pitches).
# Previews to listen to go to tests/build/sounds/BITYES.wav, BITNO.wav and BITYAY.wav.
set -e
apk add -q flite sox >/dev/null
tmp=$(mktemp -d)
mkdir -p tests/build/sounds

# say NAME TEXT STRETCH CENTS: one word, the steps above, into cd/NAME.PCM (CENTS: 100 a semitone)
say() {
	flite -voice slt --setf duration_stretch="$3" -t "$2" -o "$tmp/said.wav"
	# silence: trimmed at the start, then (reversed) at the end. norm -1: as loud as it goes, 1 dB short
	sox "$tmp/said.wav" "$tmp/voice.wav" \
		silence 1 0.01 1% reverse silence 1 0.01 1% reverse \
		rate 16000 pitch "$4" norm -1 synth sine amod 220 norm -1
	sox "$tmp/voice.wav" -r 8000 -b 8 -e signed -t raw "cd/$1.PCM"
	sox "$tmp/voice.wav" -r 8000 -b 8 "tests/build/sounds/$1.wav"
	echo "$1: $(wc -c <"cd/$1.PCM") bytes"
}

say BITYES "yes" 0.85 -300
say BITNO "no" 0.85 -300
# A part of the puzzle solved (the user, 2026-11-28: "it should say 'YES!'"): the same voice, said
# with an exclamation (Flite lifts and stresses it), a little slower and 2 semitones higher than its
# plain yes: excited, and still quick
say BITYAY "yes!" 0.95 -100
rm -r "$tmp"
