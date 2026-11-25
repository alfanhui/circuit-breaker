#include <string.h>
#include "test.h"
#include "../src/game/settings.h"
#include "../src/game/jumps.h"
#include "../src/features.h"

static void starts_as_features_h_says(void)
{
	settings s;

	settings_init(&s);
	CHECK_EQ(SHOW_DEBUG_TEXT ? 1 : 0, settings_value(&s, SETTING_DEBUG_TEXT));
	CHECK_EQ(SFX_ON ? 1 : 0, settings_value(&s, SETTING_SFX));
	CHECK_EQ(CYCLE_SHAPE, settings_value(&s, SETTING_CYCLE_SHAPE));
	CHECK_EQ(0, settings_value(&s, SETTING_NO_TERMINATION)); // a crash terminates you, at boot
	CHECK_EQ(0, s.cursor);
}

// L: down the list, and round from the last to the first
static void l_goes_round_the_list(void)
{
	settings s;

	settings_init(&s);
	for (int i = 1; i < SETTING_COUNT; ++i)
	{
		settings_next(&s);
		CHECK_EQ(i, s.cursor);
	}
	settings_next(&s);
	CHECK_EQ(0, s.cursor);
}

// R: off -> on -> off, only the one under the cursor
static void r_flips_the_one_under_the_cursor(void)
{
	settings s;

	settings_init(&s);
	s.value[SETTING_SFX] = 1;
	s.value[SETTING_DEBUG_TEXT] = 1;
	s.cursor = SETTING_SFX;
	CHECK_EQ(SETTING_SFX, settings_change(&s));
	CHECK_EQ(0, settings_value(&s, SETTING_SFX));
	CHECK_EQ(1, settings_value(&s, SETTING_DEBUG_TEXT)); // the others as they were
	settings_change(&s);
	CHECK_EQ(1, settings_value(&s, SETTING_SFX));
}

// The shape steps through all four, then back to the first
static void the_shape_goes_through_four(void)
{
	settings s;

	settings_init(&s);
	s.value[SETTING_CYCLE_SHAPE] = 0;
	s.cursor = SETTING_CYCLE_SHAPE;
	for (int i = 1; i < 4; ++i)
	{
		settings_change(&s);
		CHECK_EQ(i, settings_value(&s, SETTING_CYCLE_SHAPE));
	}
	settings_change(&s);
	CHECK_EQ(0, settings_value(&s, SETTING_CYCLE_SHAPE));
}

// Z flips no termination wherever the cursor is
static void one_flipped_away_from_the_cursor(void)
{
	settings s;

	settings_init(&s);
	settings_change_one(&s, SETTING_NO_TERMINATION);
	CHECK(settings_on(&s, SETTING_NO_TERMINATION));
	CHECK_EQ(0, s.cursor);
}

// Every line the same length (it covers the last one printed there), the cursor's marked
static void lines_are_all_one_length(void)
{
	settings s;
	char line[SETTINGS_LINE_LENGTH + 1];

	settings_init(&s);
	s.value[SETTING_SFX] = 1;
	s.cursor = SETTING_SFX;
	settings_line(&s, SETTING_SFX, line);
	CHECK(strcmp(line, "> Sound effects ....... on") == 0);
	settings_line(&s, SETTING_DEBUG_TEXT, line);
	CHECK_EQ(' ', line[0]);
	for (int which = 0; which < SETTING_COUNT; ++which)
		for (int value = 0; value < 4; ++value)
		{
			s.value[which] = (unsigned char)(which == SETTING_CYCLE_SHAPE ? value : value & 1);
			settings_line(&s, (setting)which, line);
			CHECK_EQ(SETTINGS_LINE_LENGTH, (int)strlen(line));
		}
	s.value[SETTING_CYCLE_SHAPE] = 1;
	settings_line(&s, SETTING_CYCLE_SHAPE, line);
	CHECK(strcmp(line + SETTINGS_LINE_LENGTH - 5, "token") == 0);
}

// "Jump to": R goes round every place (game/jumps.h) and back to stay; its line names the place
static void jump_goes_round_the_places(void)
{
	settings s;
	char line[SETTINGS_LINE_LENGTH + 1];

	settings_init(&s);
	CHECK_EQ(JUMP_NONE, settings_value(&s, SETTING_JUMP));
	s.cursor = SETTING_JUMP;
	for (int i = 1; i < JUMP_COUNT; ++i)
	{
		CHECK_EQ(SETTING_JUMP, settings_change(&s));
		CHECK_EQ(i, settings_value(&s, SETTING_JUMP));
		settings_line(&s, SETTING_JUMP, line);
		CHECK_EQ(SETTINGS_LINE_LENGTH, (int)strlen(line));
	}
	settings_change(&s);
	CHECK_EQ(JUMP_NONE, settings_value(&s, SETTING_JUMP));
	s.value[SETTING_JUMP] = JUMP_CD_HUB;
	settings_line(&s, SETTING_JUMP, line);
	CHECK(strcmp(line, "> Jump to ......... CD hub") == 0);
}

// The wireframe (main.c, jo_3d_set_wireframe): off at boot, the line after "Jump to", R flips it
static void wireframe_is_off_and_last(void)
{
	settings s;
	char line[SETTINGS_LINE_LENGTH + 1];

	settings_init(&s);
	CHECK(!settings_on(&s, SETTING_WIREFRAME));
	CHECK_EQ(SETTING_JUMP + 1, SETTING_WIREFRAME); // ("Jump to" stays six L's down: the films press that)
	s.cursor = SETTING_WIREFRAME;
	CHECK_EQ(SETTING_WIREFRAME, settings_change(&s));
	CHECK(settings_on(&s, SETTING_WIREFRAME));
	settings_line(&s, SETTING_WIREFRAME, line);
	CHECK(strcmp(line, "> Wireframe ........... on") == 0);
}

/*
 * The watchdog's shape (drone_draw.c; the user, 2026-11-24: "too much like an actual drone", trial
 * a timer and an eye between brackets): starts as features.h says, the last line (so "Jump to"
 * stays where the films press for it), R goes drone, timer, eye and round again, each named
 */
static void the_watchdog_goes_through_three(void)
{
	settings s;
	char line[SETTINGS_LINE_LENGTH + 1];

	settings_init(&s);
	CHECK_EQ(WATCHDOG_SHAPE, settings_value(&s, SETTING_WATCHDOG_SHAPE));
	CHECK_EQ(8, SETTING_WATCHDOG_SHAPE); // the films press L eight times for it (watchdog_shapes.steps)
	s.value[SETTING_WATCHDOG_SHAPE] = WATCHDOG_DRONE;
	s.cursor = SETTING_WATCHDOG_SHAPE;
	settings_line(&s, SETTING_WATCHDOG_SHAPE, line);
	CHECK(strcmp(line, "> Watchdog ......... drone") == 0);
	CHECK_EQ(SETTING_WATCHDOG_SHAPE, settings_change(&s));
	CHECK_EQ(WATCHDOG_TIMER, settings_value(&s, SETTING_WATCHDOG_SHAPE));
	settings_line(&s, SETTING_WATCHDOG_SHAPE, line);
	CHECK(strcmp(line, "> Watchdog ......... timer") == 0);
	settings_change(&s);
	CHECK_EQ(WATCHDOG_EYE, settings_value(&s, SETTING_WATCHDOG_SHAPE));
	settings_line(&s, SETTING_WATCHDOG_SHAPE, line);
	CHECK(strcmp(line, "> Watchdog ....... eye [ ]") == 0);
	settings_change(&s);
	CHECK_EQ(WATCHDOG_DRONE, settings_value(&s, SETTING_WATCHDOG_SHAPE));
}

/*
 * The city's walls (level.c, grey_side_add; the user, 2026-11-24: art deco piers, settled on after a
 * trial against a grid): starts as features.h says, the last line, R goes grey, piers and back
 */
static void the_city_walls_go_grey_and_piers(void)
{
	settings s;
	char line[SETTINGS_LINE_LENGTH + 1];

	settings_init(&s);
	CHECK_EQ(CITY_WALLS, settings_value(&s, SETTING_CITY_WALLS));
	CHECK_EQ(9, SETTING_CITY_WALLS); // after the watchdog (8): the films press L nine times to it
	s.value[SETTING_CITY_WALLS] = CITY_WALLS_GREY;
	s.cursor = SETTING_CITY_WALLS;
	settings_line(&s, SETTING_CITY_WALLS, line);
	CHECK(strcmp(line, "> City walls ........ grey") == 0);
	CHECK_EQ(SETTING_CITY_WALLS, settings_change(&s));
	CHECK_EQ(CITY_WALLS_PIERS, settings_value(&s, SETTING_CITY_WALLS));
	settings_line(&s, SETTING_CITY_WALLS, line);
	CHECK(strcmp(line, "> City walls ....... piers") == 0);
	settings_change(&s);
	CHECK_EQ(CITY_WALLS_GREY, settings_value(&s, SETTING_CITY_WALLS));
}

// Freeze view: off at boot, last, on and off (level.c keeps your view for what's drawn while it's on)
static void freeze_view_is_off_and_last(void)
{
	settings s;
	char line[SETTINGS_LINE_LENGTH + 1];

	settings_init(&s);
	CHECK_EQ(SETTING_COUNT - 1, SETTING_FREEZE_VIEW);
	CHECK(!settings_on(&s, SETTING_FREEZE_VIEW));
	s.cursor = SETTING_FREEZE_VIEW;
	settings_line(&s, SETTING_FREEZE_VIEW, line);
	CHECK(strcmp(line, "> Freeze view ........ off") == 0);
	settings_change(&s);
	CHECK(settings_on(&s, SETTING_FREEZE_VIEW));
	settings_line(&s, SETTING_FREEZE_VIEW, line);
	CHECK(strcmp(line, "> Freeze view ......... on") == 0);
}

void run_settings_tests(void)
{
	freeze_view_is_off_and_last();
	the_city_walls_go_grey_and_piers();
	the_watchdog_goes_through_three();
	wireframe_is_off_and_last();
	jump_goes_round_the_places();
	starts_as_features_h_says();
	l_goes_round_the_list();
	r_flips_the_one_under_the_cursor();
	the_shape_goes_through_four();
	one_flipped_away_from_the_cursor();
	lines_are_all_one_length();
}
