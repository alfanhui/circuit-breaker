@ECHO OFF
REM Builds and runs the host unit tests for the pure game modules (src/game).
REM Uses gcc if it is on PATH, otherwise MSVC via vcvars64.bat.
SETLOCAL
CD /D "%~dp0"
IF NOT EXIST build MKDIR build

SET SOURCES=test_main.c test_trail.c test_cycle.c test_press_latch.c test_arena.c test_trail_pieces.c test_floor_fade.c test_view_cull.c test_wall_clip.c test_turn_ease.c test_depth_fog.c test_turn_gate.c test_collision.c test_minimap.c test_rider.c test_bot.c test_trail_occlusion.c test_game_state.c test_camera_shake.c test_status_message.c test_attract_route.c test_loop_break.c test_intro_flight.c test_arrival_flight.c test_surround.c test_rounds.c test_wall_flicker.c test_breach.c test_corridor.c test_walker.c test_city.c test_frustum.c test_vdp1_gauge.c test_occluder.c test_skyline.c test_lift.c test_landmarks.c test_city_seen.c test_board.c test_target.c test_body.c test_settings.c test_drone.c test_bench.c test_draw_budget.c test_floor_hides.c test_sky_slide.c test_near_first.c test_seen_glow.c test_jumps.c test_screen_wall.c test_fastmath.c test_cd_room.c test_tube_light.c test_cd_panel.c test_cd_puzzle.c test_cd_bit.c test_cd_window.c test_cd_manual.c test_glow_bar.c test_podium.c test_warp.c test_landing.c test_kept.c test_fight.c test_boxman.c test_figure.c test_york.c ..\src\game\trail.c ..\src\game\cycle.c ..\src\game\press_latch.c ..\src\game\arena.c ..\src\game\trail_pieces.c ..\src\game\floor_fade.c ..\src\game\view_cull.c ..\src\game\wall_clip.c ..\src\game\turn_ease.c ..\src\game\depth_fog.c ..\src\game\turn_gate.c ..\src\game\collision.c ..\src\game\minimap.c ..\src\game\rider.c ..\src\game\bot.c ..\src\game\trail_occlusion.c ..\src\game\game_state.c ..\src\game\camera_shake.c ..\src\game\status_message.c ..\src\game\attract_route.c ..\src\game\attract_text.c ..\src\game\loop_break.c ..\src\game\intro_flight.c ..\src\game\arrival_flight.c ..\src\game\surround.c ..\src\game\rounds.c ..\src\game\wall_flicker.c ..\src\game\breach.c ..\src\game\corridor.c ..\src\game\walker.c ..\src\game\city.c ..\src\game\frustum.c ..\src\game\vdp1_gauge.c ..\src\game\occluder.c ..\src\game\skyline.c ..\src\game\lift.c ..\src\game\landmarks.c ..\src\game\city_seen.c ..\src\game\board.c ..\src\game\target.c ..\src\game\body.c ..\src\game\settings.c ..\src\game\drone.c ..\src\game\bench.c ..\src\game\draw_budget.c ..\src\game\floor_hides.c ..\src\game\sky_slide.c ..\src\game\near_first.c ..\src\game\seen_glow.c ..\src\game\jumps.c ..\src\game\screen_wall.c ..\src\utils\fastmath.c ..\src\game\cd_room.c ..\src\game\tube_light.c ..\src\game\cd_panel.c ..\src\game\cd_puzzle.c ..\src\game\cd_bit.c ..\src\game\cd_window.c ..\src\game\cd_manual.c ..\src\game\glow_bar.c ..\src\game\podium.c ..\src\game\warp.c ..\src\game\landing.c ..\src\game\kept.c ..\src\game\fight.c ..\src\game\boxman.c ..\src\game\figure.c ..\src\game\york.c

WHERE gcc >NUL 2>&1
IF %ERRORLEVEL%==0 (
	gcc -std=c99 -W -Wall -Wextra -Werror -o build\tests.exe %SOURCES% || EXIT /B 1
	GOTO run
)

SET VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
FOR /F "usebackq tokens=*" %%i IN (`%VSWHERE% -latest -products * -property installationPath`) DO SET VSDIR=%%i
IF NOT DEFINED VSDIR (
	ECHO No gcc on PATH and no Visual Studio found.
	EXIT /B 1
)
CALL "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >NUL 2>&1
cl /nologo /W4 /WX /Fobuild\ /Febuild\tests.exe %SOURCES% || EXIT /B 1

:run
build\tests.exe || EXIT /B 1
REM The film checker's own tests (tests/e2e/glitch.py, SG-6): Python's standard library only
python e2e\test_glitch.py || EXIT /B 1
REM His shadow's stand-in (tools/make_zhou_shadow.py): his skeleton, its sides facing out
python test_zhou_shadow.py || EXIT /B 1
