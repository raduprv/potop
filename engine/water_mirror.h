// The big water's mirror (render.water_mirror): what a lake or the sea
// mirrors, drawn for it. The scene is drawn a second time, smaller and
// with less in it, by a camera mirrored in the water's plane (from under
// it, looking up), and the water's surface reads that picture where it
// lies at the plane's height.
//
// The march over the screen (water_ssr.glsl) finds only what is on the
// screen and not hidden: a branch between the eye and the water leaves its
// shape in the reflection behind it, what is above the screen's top is not
// mirrored at all. This picture has neither fault. But it is of one plane:
// the water chosen is the deep water nearest the eye (water_mirror_level);
// other water on the screen (puddles, a pond higher up, a stream down a
// slope) keeps the march.
//
// The ground, the objects and the plants are drawn into it (not yet the
// grass, the actors, the wrecks' pieces). Never the sky:
// the target is empty (alpha 0) where the land is not, and there the
// surface mirrors the sky by itself, the volumetric clouds with it.

#ifndef WATER_MIRROR_H
#define WATER_MIRROR_H

#include <stdbool.h>

#include "camera.h"
#include "render_target.h"
#include "terrain.h"
#include "water.h"

// Water at least this deep is big water: its level is the mirror's plane
#define WATER_MIRROR_LEAST_DEPTH_METERS 0.4f

typedef struct
{
	// The picture: the scene's own kind of target (so the scene's pipelines
	// draw into it), half the scene's size
	render_target_t target;
	// This frame's picture is there, of a plane at this height (m)
	bool drawn;
	float level;
	// The plane's height followed: looked for every so often, moved to
	// little by little (a level that jumps makes the whole reflection jump)
	bool level_known;
	float level_found;
	float look_seconds;            // since it was last looked for
	float lost_seconds;            // since deep water was last found
} water_mirror_t;

// The height of the plane to mirror in: that of the deep water nearest
// (eye_x, eye_z), followed over the frames. False while there is none
// near (nothing to mirror: the march does it all)
bool water_mirror_level(water_mirror_t *mirror, const water_t *water, const terrain_t *terrain, float eye_x, float eye_z, float frame_seconds,
	float *level_out);

// Whether any of the plane's water is within the camera's view: the spots
// the level's search last found at its height (one every few meters, out
// to its reach), each a small flat box, against the view. Not told from
// behind a hill. False: nothing on screen to show the mirror, not drawn
bool water_mirror_seen(const water_mirror_t *mirror, const camera_t *camera);

// The camera mirrored in the plane at that height: its eye under the
// plane, its picture's left and right swapped (a mirrored view turns the
// triangles' winding round: swapped back, the pipelines' culling holds),
// and its near plane laid in the water's plane (what is under the water is
// not in the picture: an oblique near plane, the far one moved out so that
// nothing in view is past it). The water's surface finds a point's
// reflection at its own place on the screen, left and right swapped. False
// when there is no such view (the eye at or under the plane)
bool water_mirror_camera(const camera_t *camera, float level, camera_t *mirrored_out);

void water_mirror_destroy(water_mirror_t *mirror);

#endif
