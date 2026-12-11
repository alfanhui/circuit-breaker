#ifndef __SOUND_H__
#define __SOUND_H__

#include <stdbool.h>

/*
 * Sound effects: raw PCM files on the CD (made by scripts/make_sounds.py), loaded once at
 * start-up and played through the Saturn's sound chip (the SCSP) with jo's audio module.
 * Switched off (the pause menu's "Sound effects", SFX_ON in features.h at boot), they're silent
 * as if paused: input.c passes sound_pause the two together.
 */

// Loads the sounds. Once, at start-up, after jo_core_init
void sound_init(void);

// The prologue's hits on the loop (game/loop_break.h): press 1, 2 or 3 (3: it breaks)
void sound_play_hit(int press);

// A whoosh as the cycle turns: direction is TURN_LEFT (-1) or TURN_RIGHT (1, game/turn_gate.h),
// and it's heard on that side
void sound_play_turn(int direction);

/*
 * The cycle's motor: an electric hum that sings higher as you boost. Every frame: riding (you're
 * on the cycle, moving, and it's you riding it) and the boost's level (0 .. CYCLE_BOOST_FULL,
 * game/cycle.h). It starts low as you set off and winds up; not riding, it stops
 */
void sound_engine(bool riding, int boost);

/*
 * Every frame: whether the sound's held: the game's paused (START, input.c), or the menu has the
 * sound effects off. Pausing stops every
 * sound playing at once (a hit, a whoosh, the hum), and nothing plays while it's paused: the
 * calls above do nothing. Unpaused, the hum comes back where it was (its pitch kept, not wound
 * up again from a standstill), the next time sound_engine says you're riding
 */
void sound_pause(bool paused);

// The CD block room's strip lights (game/tube_light.h): a tube's strike as it flashes
// (TUBE_LIGHT_PANEL or TUBE_LIGHT_HATCH: each its own pitch, the panel's, last on, a tone higher).
// Nothing once they hold
void sound_play_tube_strike(int tube);


// The CD block room's panel: what happened there this step (game/cd_panel.h: a cd_panel_event) to
// a control of a kind (cd_panel_kind). A click for each, pitched by what it was; a buzz at an end stop
void sound_panel(int event, int kind);

// The manual on the room's floor (game/cd_manual.h: a cd_manual_event): the panel's own sounds, a
// hand on paper not being worth a sample of its own yet. Picked up and put down, the press and the
// thud; a page turned, the tick; nothing that way, the thud
void sound_manual(int event);

// And what the puzzle made of it (game/cd_puzzle.h: a cd_puzzle_result): the glassy strike, high, for
// what worked (the laser on, a read, a repair), the buzz a fourth down for a read that failed. For
// now one sound for each: the window (slice 4) shows which way it failed
void sound_puzzle(int result);

// Bit, the CD block's helper (game/cd_bit.h): what it said this frame (a cd_bit_said), about a yes or a
// no, at a pitch (0 to 3, cd_bit.pitch). A word, a bit of one (a stutter), a fizz, its wake
void sound_bit(int said, bool answer, int pitch);

// A fight in York (game/fight.h): what happened this step (its FIGHT_EVENT_ bits). For
// now the sounds there are: the prologue's hits for a blow (the heaviest for a lock won or a man
// down, the lightest for a block or a grab taking hold), the whoosh for a swing that missed, the
// panel's tick for a prompt done or a get-up tap, its buzz for a wrong press
void sound_fight(unsigned int events);

/*
 * York heard (game/york.h; docs/BACKLOG.md, "The rain and the street heard"), every frame:
 * whether you're there (not: its loops stopped), how much of the rain's come (0 .. 256: arriving,
 * or going as the phone box takes you), how sheltered you are from it (york_shelter: 0 .. 256, the
 * hiss quieter under the eaves, all but gone through the Bar), and how near the pub's door
 * (0 .. 256: its music, muffled, louder as you come up to it). The rain's hiss all round, drips off
 * the eaves now and then (more of them, nearer, sheltered), the pub's music: each its own channel
 */
void sound_york(bool there, int rain, int shelter, int pub);

// A thunderclap, from a flash far (0 overhead .. 3: york_storm's) away: fainter and lower the further
void sound_york_thunder(int far);

#endif
