#ifndef __TUBE_GLOW_H__
#define __TUBE_GLOW_H__

#include <jo/jo.h>

/*
 * The CD room's tubes' glow, turned along each tube on the screen (docs/CD_BLOCK.md, "The tubes'
 * glow"): the game's own VDP2 layer of light, added over the 3D view. game/glow_bar.h works out a
 * bar's cells; this puts them on the screen:
 *
 *  - Its memory, once at a load (tube_glow_prepare): VDP2 cells for 4 frames' bars, the layer's
 *    map, a palette block. VDP2 bank B0, as jo's glows: the floor and sky layer (RBG0) is hidden
 *    while it's shown, as it was with jo's (fine in the room: nothing's seen outside).
 *  - Its cells made once (tube_glow_prepare): a ready-made cell for each direction and distance
 *    to the line (game/glow_bar.h, "The cheap way"). Each frame (tube_glow_draw) the tubes' ends
 *    projected (4 points) and each cell near a tube named: which ready-made cell it shows. Writing
 *    the cells' pixels every frame instead was 96% of a frame where jo's disc was 80% (peaks 111%,
 *    91%; on the slave CPU worse: cd_glow.steps, 2026-11-28).
 *  - At the VBlank where VDP1 shows that frame (jo's frame tag, as jo's glows), the map's cells set
 *    to them, and the palettes to the tubes' light: the glow never runs ahead of the picture.
 *
 * Uses jo's own glow layers (NBG2, added over the sprites: __jo_vdp2_glow_layers_show) and jo's
 * VDP1 frame tags. Those are jo's internal functions, declared here as jo's glow.c declares them: a
 * jo update that renames them breaks the link, not the picture. Nothing in jo is changed (the user,
 * 2026-11-28: "Lets put back our glow modification, but not in jo-engine").
 */

#define TUBE_GLOW_BARS 2 // the room's two tubes

// Once, at a load (not in a frame): its VDP2 memory, its palettes, its light's table. false: no room
// (then it's never shown)
bool tube_glow_prepare(void);

// Shown (the room's lights coming on) or hidden (left the room: the floor's layer back)
void tube_glow_show(bool on);

/*
 * This frame's bars: `count` of them, each from ends[i][0] to ends[i][1] (world units, through the
 * current matrix: the world's), light[i] 0 to 16. The light's width is fixed in pixels
 * (GLOW_BAR_CORE, GLOW_BAR_REACH). Call it where the world's matrix is current
 */
void tube_glow_draw(const jo_pos3D_fixed ends[][2], int count, const unsigned char *light);

// For the debug line: the map names written last frame, and the bars that didn't fit
extern volatile int tube_glow_cells, tube_glow_fails;



#endif
