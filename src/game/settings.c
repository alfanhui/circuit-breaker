#include "settings.h"
#include "../features.h" // the defaults: SHOW_DEBUG_TEXT, SFX_ON, CYCLE_SHAPE ...
#include "jumps.h"		 // "Jump to"'s places

settings game_settings;

// Each switch's name on the menu, and how many values it has (2: off / on)
static const char *const names[SETTING_COUNT] = {
	"Debug text", "Flight text", "Sound effects", "Cycle shape", "City sides", "No termination", "Jump to", "Wireframe",
	"Watchdog", "City walls", "Freeze view",
};
static const unsigned char choices[SETTING_COUNT] = {2, 2, 2, 4, 2, 2, JUMP_COUNT, 2, 3, 2, 2};
static const char *const off_on[2] = {"off", "on"};
static const char *const shapes[4] = {"ribbon", "token", "cursor", "linked"}; // CYCLE_RIBBON ... CYCLE_LINKED
static const char *const watchdogs[3] = {"drone", "timer", "eye [ ]"};		  // WATCHDOG_DRONE ... WATCHDOG_EYE
static const char *const walls[2] = {"grey", "piers"};						  // CITY_WALLS_GREY, CITY_WALLS_PIERS

void settings_init(settings *s)
{
	s->value[SETTING_DEBUG_TEXT] = SHOW_DEBUG_TEXT ? 1 : 0;
	s->value[SETTING_FLIGHT_TEXT] = SHOW_FLIGHT_DEBUG ? 1 : 0;
	s->value[SETTING_SFX] = SFX_ON ? 1 : 0;
	s->value[SETTING_CYCLE_SHAPE] = CYCLE_SHAPE;
	s->value[SETTING_CITY_SIDES] = CITY_SIDES_TO_BOARD ? 1 : 0;
	s->value[SETTING_NO_TERMINATION] = 0; // always on at boot: a crash terminates you
	s->value[SETTING_JUMP] = JUMP_NONE;	  // stay: nowhere yet
	s->value[SETTING_WIREFRAME] = 0;	  // a debug view: always off at boot
	s->value[SETTING_WATCHDOG_SHAPE] = WATCHDOG_SHAPE;
	s->value[SETTING_CITY_WALLS] = CITY_WALLS;
	s->value[SETTING_FREEZE_VIEW] = 0; // a debug view: always off at boot
	s->cursor = 0;
}

void settings_next(settings *s)
{
	// Round without a remainder (%: a division on the SH-2)
	if (++s->cursor >= SETTING_COUNT)
		s->cursor = 0;
}

void settings_change_one(settings *s, setting which)
{
	if (++s->value[which] >= choices[which])
		s->value[which] = 0;
}

setting settings_change(settings *s)
{
	const setting which = (setting)s->cursor;

	settings_change_one(s, which);
	return which;
}

void settings_line(const settings *s, setting which, char *out)
{
	const char *name = names[which];
	const char *value = which == SETTING_CYCLE_SHAPE	  ? shapes[s->value[which] & 3]
						: which == SETTING_JUMP			  ? jump_name(s->value[which])
						: which == SETTING_WATCHDOG_SHAPE ? watchdogs[s->value[which] < 3 ? s->value[which] : 0]
						: which == SETTING_CITY_WALLS	  ? walls[s->value[which] ? 1 : 0]
														  : off_on[s->value[which] ? 1 : 0];
	int length = 0, at = 0;

	while (value[length])
		length++;
	out[0] = s->cursor == which ? '>' : ' ';
	out[1] = ' ';
	at = 2;
	while (*name)
		out[at++] = *name++;
	out[at++] = ' ';
	// Dots up to a space before the value, which ends the line
	while (at < SETTINGS_LINE_LENGTH - length - 1)
		out[at++] = '.';
	out[at++] = ' ';
	while (*value)
		out[at++] = *value++;
	out[at] = 0;
}
