#include <jo/jo.h>
#include "sound.h"
#include "game/cd_panel.h" // the panel's events (sound_panel)
#include "game/cd_puzzle.h" // and what the puzzle made of them (sound_puzzle)
#include "game/cd_manual.h" // the manual's (sound_manual)
#include "game/cd_bit.h"    // what bit said (sound_bit)
#include "game/tube_light.h" // which tube (TUBE_LIGHT_PANEL, _HATCH)
#include "game/fight.h"      // a fight's events (sound_fight)
// (SFX_ON, features.h, is a pause-menu switch: input.c pauses the sound while it is off)

/*
 * How fast the sound chip (the SCSP) plays them: scripts/make_sounds.py makes them at 22050
 * samples a second. Since jo-engine 2026, sample_rate is in Hz, as its docs say: jo works out the
 * chip's own pitch word from it (audio.c, __jo_scsp_pitch: an octave and a fine step).
 * Before, on SGL, the word went to the chip as it was, so this was the word itself, 0xF << 11
 * (an octave down from 44100). Left at that after the move, jo read it as 30720 Hz: every sound
 * played 1.39 times too fast, 6 semitones high (found adding the turn's whoosh, 2026-11-13)
 */
#define SOUND_RATE 22050

static jo_sound hits[3];
static const char *const hit_files[3] = {"HIT1.PCM", "HIT2.PCM", "HIT3.PCM"};
/*
 * The turn's whoosh, twice: the same samples (loaded once, one copy in memory), each with its own
 * pan, so a left turn's heard on the left and a right turn's on the right. Not all the way over:
 * the other ear hears it too, as air rushing past would be. jo turns the pan into the SCSP's
 * level for the other side, pan / 8 steps of 3 dB down (audio.c, jo_audio_pan): 24 is 3 steps,
 * -9 dB, a third as loud. (80, 10 steps, was 30 times quieter there: it sounded only in one ear)
 */
#define WHOOSH_PAN 24
static jo_sound whoosh_left, whoosh_right;

/*
 * The motor's loop (HUM.PCM, make_sounds.py) plays round and round on a channel of its own, the
 * last one: jo gives the other sounds the first free channel, from 0. Its pitch is how fast the
 * chip plays it (jo_audio_set_channel_sample_rate, in Hz: no new sound, one register).
 * It's an electric car's warning sound (AVAS), after a recording the user chose (make_sounds.py
 * has what was measured): a soft chord whose root glides from 334 Hz stood still to 398 Hz at
 * speed, only 19% in all. The first try was a motor's whine, 600 to 840 Hz, 40% up on a boost:
 * "too high pitch and annoying" (the user, 2026-11-14). Made at 11025 with its root at 366 Hz:
 * played at 10050 it's 334 (setting off), 11025 at cruise, 12000 at full boost (398). The rate
 * eases to where it's wanted, a step a frame: it glides, as the recording does (0.8 s from
 * setting off to cruise). Multiplies and adds only
 */
#define ENGINE_CHANNEL (JO_SOUND_MAX_CHANNEL - 1)
#define ENGINE_RATE_START 10050 // setting off: the root at 334 Hz
#define ENGINE_RATE_CRUISE 11025
#define ENGINE_RATE_BOOST 61 // more for each level of boost (16 of them: 12000 at full, 398 Hz)
#define ENGINE_RATE_STEP 20	 // a frame
// Its loudness, of 127. jo's volume is the SCSP's attenuation, ~0.8 dB a step down from 127 (not
// a share: at 70 it was 45 dB down, all but silent, measured from a recording). 98: 23 dB down,
// a quarter as loud as the hits, as it's on all the time
#define ENGINE_VOLUME 98
static jo_sound engine;
static bool engine_on = false;
static int engine_rate;
static bool engine_resume = false; // stopped by a pause: it comes back at engine_rate

/*
 * The CD block room's strip lights (game/tube_light.h): a strike for each flash as they flicker on,
 * the same samples twice, the panel's tube's a tone higher (2 semitones: 22050 x 1.122) so the two
 * don't sound like one. The hatch's tube flashes first, then the panel's: so the run steps up at
 * the end and settles. It was the panel's a tone lower, and the run ended down: "ending flats make
 * it feel uneasy" (the user, 2026-11-28). Once they hold they're silent: a steady hum loop was tried and taken out
 * (the user, 2026-11-25: "Very annoying ... once the lights flicker, stop the sound all together")
 */
static jo_sound tube_strikes[2];
#define TUBE_STRIKE_RATE_HIGH 24750

/*
 * The CD block room's panel (game/cd_panel.h): one click, played at other pitches and loudnesses
 * for each thing that happens (copies of one jo_sound, as the whooshes), a buzz for an end stop, and
 * a hold done is the tube's glassy strike, high. The cursor's tick is the click high and quiet: you
 * hear every move, but it doesn't nag
 */
enum
{
	PANEL_TICK,	 // the cursor moved
	PANEL_THUD,	 // the cursor can't go that way, a hold let go, stepped back
	PANEL_PRESS, // a button, a lamp, a hold started
	PANEL_CLACK, // a switch: lower, heavier
	PANEL_NOTCH, // a slider or dial: high and short
	PANEL_BUZZ,	 // pushed past its end
	PANEL_DONE,	 // the puzzle: a read done, the laser on, a sector repaired
	PANEL_FAIL,	 // the puzzle: a read that failed (the buzz, lower)
	PANEL_SOUNDS
};
static jo_sound panel_sounds[PANEL_SOUNDS];

/*
 * Bit, the CD block's helper (game/cd_bit.h): its yes, its no and its "YES!", spoken (scripts/make_bit_voice.sh:
 * a speech engine's voice, ring-modulated, kept at 8000 samples a second and 8 bits: ~2-3 KB a word),
 * a fizz when its answer went stale, and its wake when it's switched on (make_sounds.py). A stutter's
 * bit of a word is the word cut short: a copy of its jo_sound with a shorter length (jo reads
 * data_length each time it plays one), so only its start plays ("y-", "n-"), from the same place in
 * the sound RAM: no more memory
 */
enum
{
	BIT_YES,
	BIT_YES_PART,
	BIT_NO,
	BIT_NO_PART,
	BIT_FIZZLE,
	BIT_WAKE,
	BIT_CHEER, // "YES!": a part of the puzzle solved
	BIT_SOUNDS
};
static jo_sound bit_sounds[BIT_SOUNDS];
// A word's start: 640 samples (80 ms, a stutter's 5 frames), a byte each (8 bits)
#define BIT_PART_BYTES 640
#define BIT_VOLUME 121 // of 127 (jo's volume: ~0.8 dB a step down)
/*
 * Its pitches (cd_bit.pitch, a word's), up a major chord's notes: its own, a tone, a third, a fifth.
 * Its words are recorded at 8000 a second: played faster, they're higher (and a little quicker)
 */
static const unsigned short bit_pitches[4] = {8000, 8980, 10079, 11986};

/*
 * York (sound_york): the rain's hiss (RAIN.PCM, 2 s round and round, 8 bits: the hiss hides their
 * grain) and the pub's music through its door (PUB.PCM, two bars at 120, 8 bits), each looping on
 * a channel of its own, below the motor's (jo gives everything else the first free one from 0, so
 * these two stay theirs while they play). Their loudness eased a step a frame to what's wanted (jo's
 * volume: the SCSP's, ~0.8 dB a step down from 127). The thunder (THUNDER.PCM, 4.5 s at 8000) and
 * the drips (DRIP.PCM) on any free channel. make_sounds.py makes them all
 */
#define RAIN_CHANNEL (JO_SOUND_MAX_CHANNEL - 2)
#define PUB_CHANNEL (JO_SOUND_MAX_CHANNEL - 3)
#define RAIN_RATE 11025
#define RAIN_VOLUME 112		// all of it come, out in it: ~12 dB under the hits (it's on all the time)
#define RAIN_ARRIVING 40	// quieter by this, the rain just starting (its steps down, of 256 of it to come)
#define RAIN_SHELTERED 20	// and by this, all the way sheltered (through the Bar)
#define PUB_RATE 8000
#define PUB_VOLUME 110		// at its door
#define PUB_FAR 34			// quieter by this as far off as it's heard
#define THUNDER_RATE 8000
#define THUNDER_VOLUME 127	// overhead
#define THUNDER_FAR 4		// quieter by this for each step further off (9: the furthest all but lost under the rain, film york_storm)
#define THUNDER_LOWER 500	// and played slower by this (lower, longer)
#define DRIP_EVERY 50		// frames, about, between drips out in the open (a quarter that, sheltered)
static jo_sound york_rain, york_pub, york_thunder, york_drip;
static bool york_rain_on = false, york_pub_on = false;
static int york_rain_volume = 0, york_pub_volume = 0; // (where each's got to)
static unsigned int york_seed = 0x2545F491u;

static bool paused = false; // sound_pause

/*
 * A sound loaded and moved to the sound RAM (jo_audio_make_resident: 512 KB of its own, the SCSP's),
 * its copy in Work RAM freed. A sound shared by two jo_sound (the whooshes, the strikes) is copied
 * after this: the copy has the place in the sound RAM, not the freed data. If the sound RAM had no
 * room it stays in Work RAM and plays the same
 */
static void load_resident_as(const char *file, jo_sound_mode mode, jo_sound *sound)
{
	if (jo_audio_load_pcm(file, mode, sound))
		jo_audio_make_resident(sound);
}

// Most are 16 bits (make_sounds.py); bit's words are 8 (make_bit_voice.sh)
static void load_resident(const char *file, jo_sound *sound)
{
	load_resident_as(file, JoSoundMono16Bit, sound);
}

void sound_init(void)
{
	/*
	 * All loaded, even if they start switched off (SFX_ON): the pause menu can turn them on.
	 * Each kept in the sound RAM (load_resident): jo_audio_load_pcm reads a file into jo's heap
	 * in Work RAM, and there they were 223 KB of the 352 KB the game's meshes are taken from
	 */
	for (int i = 0; i < 3; ++i)
	{
		// 16-bit mono, big-endian: as make_sounds.py writes them
		load_resident(hit_files[i], &hits[i]);
		hits[i].sample_rate = SOUND_RATE;
	}
	load_resident("WHOOSH.PCM", &whoosh_left);
	whoosh_left.sample_rate = SOUND_RATE;
	whoosh_right = whoosh_left; // the same data, another pan
	whoosh_left.pan = -WHOOSH_PAN;
	whoosh_right.pan = WHOOSH_PAN;
	load_resident("HUM.PCM", &engine);
	engine.volume = ENGINE_VOLUME;
	load_resident("TINK.PCM", &tube_strikes[TUBE_LIGHT_HATCH]);
	tube_strikes[TUBE_LIGHT_HATCH].sample_rate = SOUND_RATE;
	tube_strikes[TUBE_LIGHT_PANEL] = tube_strikes[TUBE_LIGHT_HATCH]; // the same data, played higher
	tube_strikes[TUBE_LIGHT_PANEL].sample_rate = TUBE_STRIKE_RATE_HIGH;
	load_resident("CLICK.PCM", &panel_sounds[PANEL_PRESS]);
	panel_sounds[PANEL_PRESS].sample_rate = SOUND_RATE;
	panel_sounds[PANEL_TICK] = panel_sounds[PANEL_PRESS];
	panel_sounds[PANEL_TICK].sample_rate = 29400; // a fourth up
	panel_sounds[PANEL_TICK].volume = 100;		  // ~20 dB down (jo's volume is the SCSP's: 0.8 dB a step)
	panel_sounds[PANEL_THUD] = panel_sounds[PANEL_PRESS];
	panel_sounds[PANEL_THUD].sample_rate = 14700; // a fifth down
	panel_sounds[PANEL_THUD].volume = 112;
	panel_sounds[PANEL_CLACK] = panel_sounds[PANEL_PRESS];
	panel_sounds[PANEL_CLACK].sample_rate = 16540; // a fourth down
	panel_sounds[PANEL_NOTCH] = panel_sounds[PANEL_PRESS];
	panel_sounds[PANEL_NOTCH].sample_rate = 33075; // a fifth up
	panel_sounds[PANEL_NOTCH].volume = 116;
	load_resident("BUZZ.PCM", &panel_sounds[PANEL_BUZZ]);
	panel_sounds[PANEL_BUZZ].sample_rate = SOUND_RATE;
	panel_sounds[PANEL_BUZZ].volume = 116; // ~9 dB down: as loud as the clicks (it was the loudest thing in the room)
	panel_sounds[PANEL_DONE] = tube_strikes[TUBE_LIGHT_HATCH];
	panel_sounds[PANEL_DONE].sample_rate = 29400;
	panel_sounds[PANEL_FAIL] = panel_sounds[PANEL_BUZZ];
	panel_sounds[PANEL_FAIL].sample_rate = 16540; // a fourth down: heavier than an end stop's
	load_resident_as("BITYES.PCM", JoSoundMono8Bit, &bit_sounds[BIT_YES]);
	bit_sounds[BIT_YES_PART] = bit_sounds[BIT_YES];
	bit_sounds[BIT_YES_PART].data_length = BIT_PART_BYTES;
	load_resident_as("BITNO.PCM", JoSoundMono8Bit, &bit_sounds[BIT_NO]);
	bit_sounds[BIT_NO_PART] = bit_sounds[BIT_NO];
	bit_sounds[BIT_NO_PART].data_length = BIT_PART_BYTES;
	load_resident("BITFIZ.PCM", &bit_sounds[BIT_FIZZLE]);
	bit_sounds[BIT_FIZZLE].sample_rate = SOUND_RATE;
	load_resident_as("BITYAY.PCM", JoSoundMono8Bit, &bit_sounds[BIT_CHEER]);
	bit_sounds[BIT_CHEER].sample_rate = 8000; // (its own take: always at the rate it was made)
	load_resident("BITON.PCM", &bit_sounds[BIT_WAKE]);
	bit_sounds[BIT_WAKE].sample_rate = SOUND_RATE;
	// Its loudness: a held tone, it came out ~10 dB over the panel's clicks (a recording, 120 ms each,
	// rms 5000 against 1700). 6 steps down (~5 dB): still over them, it's talking, but not shouting
	for (int i = 0; i < BIT_SOUNDS; ++i)
		bit_sounds[i].volume = BIT_VOLUME;
	load_resident_as("RAIN.PCM", JoSoundMono8Bit, &york_rain);
	york_rain.sample_rate = RAIN_RATE;
	load_resident_as("PUB.PCM", JoSoundMono8Bit, &york_pub);
	york_pub.sample_rate = PUB_RATE;
	load_resident("THUNDER.PCM", &york_thunder);
	york_thunder.sample_rate = THUNDER_RATE;
	load_resident("DRIP.PCM", &york_drip);
	york_drip.sample_rate = SOUND_RATE;
}

void sound_engine(bool riding, int boost)
{
	const int wanted = ENGINE_RATE_CRUISE + boost * ENGINE_RATE_BOOST;

	if (paused)
		return;
	if (!riding)
	{
		engine_resume = false; // the ride's over: the next one winds up from a standstill
		if (engine_on)
			jo_audio_stop_sound(&engine);
		engine_on = false;
		return;
	}
	if (!engine_on)
	{
		if (!engine_resume)
			engine_rate = ENGINE_RATE_START;
		engine_resume = false;
		engine.sample_rate = (unsigned short)engine_rate;
		jo_audio_play_sound_loop_on_channel(&engine, ENGINE_CHANNEL);
		engine_on = true;
		return;
	}
	if (engine_rate == wanted)
		return;
	engine_rate = engine_rate < wanted - ENGINE_RATE_STEP	? engine_rate + ENGINE_RATE_STEP
				  : engine_rate > wanted + ENGINE_RATE_STEP ? engine_rate - ENGINE_RATE_STEP
															: wanted;
	jo_audio_set_channel_sample_rate(ENGINE_CHANNEL, (unsigned short)engine_rate);
}

void sound_pause(bool now)
{
	if (now == paused)
		return;
	paused = now;
	if (!paused)
		return;
	// Everything that may be playing, stopped (jo finds each one's channel, if it's still on one)
	for (int i = 0; i < 3; ++i)
		jo_audio_stop_sound(&hits[i]);
	jo_audio_stop_sound(&whoosh_left);
	jo_audio_stop_sound(&whoosh_right);
	jo_audio_stop_sound(&tube_strikes[0]);
	jo_audio_stop_sound(&tube_strikes[1]);
	for (int i = 0; i < PANEL_SOUNDS; ++i)
		jo_audio_stop_sound(&panel_sounds[i]);
	for (int i = 0; i < BIT_SOUNDS; ++i)
		jo_audio_stop_sound(&bit_sounds[i]);
	if (engine_on)
	{
		jo_audio_stop_sound(&engine);
		engine_on = false;
		engine_resume = true;
	}
	// York's: its loops come back on their own (sound_york, the next frame it's heard)
	jo_audio_stop_sound(&york_thunder);
	jo_audio_stop_sound(&york_drip);
	if (york_rain_on)
		jo_audio_stop_channel(RAIN_CHANNEL);
	if (york_pub_on)
		jo_audio_stop_channel(PUB_CHANNEL);
	york_rain_on = york_pub_on = false;
}

/*
 * A loop on its channel, wanted at a loudness (0: not at all): started at it, quiet, if it wasn't
 * playing; eased a step a frame toward it if it was; stopped once it's wanted no more
 */
static void york_loop(jo_sound *sound, int channel, bool *on, int *volume, int wanted)
{
	if (wanted <= 0)
	{
		if (*on)
			jo_audio_stop_channel((unsigned char)channel);
		*on = false;
		return;
	}
	if (!*on)
	{
		*volume = wanted;
		sound->volume = (unsigned char)wanted;
		jo_audio_play_sound_loop_on_channel(sound, (unsigned char)channel);
		*on = true;
		return;
	}
	if (*volume == wanted)
		return;
	*volume += *volume < wanted ? 1 : -1;
	jo_audio_set_channel_volume((unsigned char)channel, (unsigned char)*volume);
}

static unsigned int york_random(unsigned int below)
{
	york_seed = york_seed * 1664525u + 1013904223u;
	return (york_seed >> 8) % below;
}

void sound_york(bool there, int rain, int shelter, int pub)
{
	if (paused)
		return;
	if (!there)
		rain = pub = 0;
	rain = rain < 0 ? 0 : rain > 256 ? 256 : rain;
	shelter = shelter < 0 ? 0 : shelter > 256 ? 256 : shelter;
	pub = pub < 0 ? 0 : pub > 256 ? 256 : pub;
	york_loop(&york_rain, RAIN_CHANNEL, &york_rain_on, &york_rain_volume,
			  rain == 0 ? 0 : RAIN_VOLUME - (256 - rain) * RAIN_ARRIVING / 256 - shelter * RAIN_SHELTERED / 256);
	york_loop(&york_pub, PUB_CHANNEL, &york_pub_on, &york_pub_volume, pub == 0 ? 0 : PUB_VOLUME - (256 - pub) * PUB_FAR / 256);
	// A drip off the eaves, now and then while it's raining: each its own pitch and loudness (a big
	// drop, a small one, near, further); more often under the eaves, and nearer
	if (rain > 128 && york_random(shelter > 0 ? DRIP_EVERY / 4 : DRIP_EVERY) == 0)
	{
		york_drip.sample_rate = (unsigned short)(16000 + york_random(12000));
		york_drip.volume = (unsigned char)((shelter > 0 ? 120 : 108) + york_random(8)); // (96 to 108: lost in the hiss, film york_storm)
		jo_audio_play_sound(&york_drip);
	}
}

void sound_york_thunder(int far)
{
	if (paused || far < 0)
		return;
	york_thunder.volume = (unsigned char)(THUNDER_VOLUME - far * THUNDER_FAR);
	york_thunder.sample_rate = (unsigned short)(THUNDER_RATE - far * THUNDER_LOWER);
	jo_audio_play_sound(&york_thunder);
}

void sound_play_turn(int direction)
{
	if (paused)
		return;
	// jo plays it on a free channel: a quick second turn overlaps the first's tail
	jo_audio_play_sound(direction < 0 ? &whoosh_left : &whoosh_right);
}

void sound_play_hit(int press)
{
	if (paused)
		return;
	if (press >= 1 && press <= 3)
		jo_audio_play_sound(&hits[press - 1]);
}

void sound_play_tube_strike(int tube)
{
	if (paused || tube < 0 || tube > 1)
		return;
	jo_audio_play_sound(&tube_strikes[tube]);
}


void sound_panel(int event, int kind)
{
	int which;

	if (paused)
		return;
	switch (event)
	{
	case CD_PANEL_MOVED:
		which = PANEL_TICK;
		break;
	case CD_PANEL_STUCK:
	case CD_PANEL_HOLD_DROP:
	case CD_PANEL_LEFT:
		which = PANEL_THUD;
		break;
	case CD_PANEL_PRESSED:
	case CD_PANEL_HOLD_START:
		which = PANEL_PRESS;
		break;
	case CD_PANEL_FLIPPED:
		which = PANEL_CLACK;
		break;
	case CD_PANEL_NOTCHED:
		which = kind == CD_PANEL_SLIDER ? PANEL_PRESS : PANEL_NOTCH; // the sled's heavier than a dial
		break;
	case CD_PANEL_DENIED:
		which = PANEL_BUZZ;
		break;
	default:
		return; // (a hold done is a read: sound_puzzle says how it went)
	}
	jo_audio_play_sound(&panel_sounds[which]);
}

void sound_manual(int event)
{
	switch (event)
	{
	case CD_MANUAL_PICKED_UP:
		sound_panel(CD_PANEL_PRESSED, CD_PANEL_BUTTON);
		break;
	case CD_MANUAL_TURNED:
		sound_panel(CD_PANEL_MOVED, CD_PANEL_BUTTON);
		break;
	case CD_MANUAL_STUCK:
	case CD_MANUAL_PUT_DOWN:
		sound_panel(CD_PANEL_STUCK, CD_PANEL_BUTTON);
		break;
	default:
		break;
	}
}

void sound_puzzle(int result)
{
	int which;

	if (paused)
		return;
	switch (result)
	{
	case CD_PUZZLE_POWERED:
	case CD_PUZZLE_READ_TOC:
	case CD_PUZZLE_READ_FILE:
	case CD_PUZZLE_REPAIRED:
	case CD_PUZZLE_SOLVED:
		which = PANEL_DONE;
		break;
	case CD_PUZZLE_FLARE:
	case CD_PUZZLE_DIM:
	case CD_PUZZLE_BLUR:
	case CD_PUZZLE_SMEAR:
	case CD_PUZZLE_BLANK:
	case CD_PUZZLE_DAMAGED:
		which = PANEL_FAIL;
		break;
	default:
		return; // nothing, or a lamp's flip (the panel's click already)
	}
	jo_audio_play_sound(&panel_sounds[which]);
}

void sound_bit(int said, bool answer, int pitch)
{
	jo_sound *s;

	if (paused)
		return;
	switch (said)
	{
	case CD_BIT_SAID_WORD:
		s = &bit_sounds[answer ? BIT_YES : BIT_NO];
		break;
	case CD_BIT_SAID_PART:
		s = &bit_sounds[answer ? BIT_YES_PART : BIT_NO_PART];
		break;
	case CD_BIT_SAID_FIZZLE:
	case CD_BIT_SAID_OFF: // (switching itself off: the same fizz)
		jo_audio_play_sound(&bit_sounds[BIT_FIZZLE]);
		return;
	case CD_BIT_SAID_ON:
		jo_audio_play_sound(&bit_sounds[BIT_WAKE]);
		return;
	case CD_BIT_SAID_CHEER:
		s = &bit_sounds[BIT_CHEER];
		break;
	default:
		return;
	}
	/*
	 * One word at a time: the last one stopped, if it's still going (a quick repeat comes before a
	 * word's end: it cuts it off, "ye-ye-yes", rather than two voices over each other, each on a
	 * channel). Then its pitch, set on the one jo_sound before it plays (jo reads it then: no copy)
	 */
	for (int i = BIT_YES; i <= BIT_NO_PART; ++i)
		jo_audio_stop_sound(&bit_sounds[i]);
	jo_audio_stop_sound(&bit_sounds[BIT_CHEER]);
	if (s != &bit_sounds[BIT_CHEER])
		s->sample_rate = bit_pitches[pitch & 3];
	jo_audio_play_sound(s);
}

void sound_fight(unsigned int events)
{
	if (paused || events == 0)
		return;
	if (events & (FIGHT_EVENT_LOCK_WON | FIGHT_EVENT_DOWN | FIGHT_EVENT_LOCK_BROKE))
		jo_audio_play_sound(&hits[2]);
	else if (events & FIGHT_EVENT_HIT)
		jo_audio_play_sound(&hits[1]);
	else if (events & (FIGHT_EVENT_BLOCK | FIGHT_EVENT_LOCK | FIGHT_EVENT_GETUP))
		jo_audio_play_sound(&hits[0]);
	else if (events & FIGHT_EVENT_SWING)
		jo_audio_play_sound(&whoosh_right);
	if (events & FIGHT_EVENT_WRONG)
		jo_audio_play_sound(&panel_sounds[PANEL_BUZZ]);
	else if (events & (FIGHT_EVENT_PROMPT | FIGHT_EVENT_GETUP_TAP))
		jo_audio_play_sound(&panel_sounds[PANEL_TICK]);
}
