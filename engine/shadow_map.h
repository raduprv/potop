// Sun shadows with a shadow map.
//
// Two maps ("cascades"): the far one covers the whole map and is redrawn
// only when the terrain or the objects change; the near one covers a square
// around the point the camera looks at, finely enough for the shadows of
// branches, and is redrawn when the camera has moved a fair bit, too.
//
// The terrain is drawn from the sun's point of view into a depth texture;
// when shading, each pixel compares its own distance to the sun with the
// stored one to know whether something stands in between.
//
// The sun does not move, so the far map only has to be redrawn when
// something on the map changes. With 4096 texels on a 1024 m map that is
// 25 cm per texel: fine for hills, useless for branches, hence the near map
// (4096 texels over 100 m is about 2.5 cm).

#ifndef SHADOW_MAP_H
#define SHADOW_MAP_H

#include <stdbool.h>

#include "gpu.h"
#include "math3d.h"
#include "terrain.h"

// The moving layer's marks (below): at most this many a frame, more and the
// whole still layer is copied in
#define SHADOW_MAP_MARKS_MAX 128

// A rectangle of the map, in texels
typedef struct
{
	uint32_t x;
	uint32_t y;
	uint32_t width;
	uint32_t height;
} shadow_rectangle_t;

typedef struct
{
	gpu_texture_t *depth_texture; // 1x1 when shadows are off (shaders still bind one)
	// The near map in two layers: what stands still is drawn here (now and
	// then: shadow_map_begin_still), and each frame something moves it is
	// copied into depth_texture and the moving things drawn over it
	// (shadow_map_begin_moving). NULL until first asked for
	gpu_texture_t *still_texture;
	// ...and the still layer being drawn, over several frames, to take
	// its place (shadow_map_begin_next_still, shadow_map_take_next_still).
	// NULL until first asked for
	gpu_texture_t *next_still_texture;
	// The far map being drawn, over several frames, to take the map's
	// place (shadow_map_begin_next_map, shadow_map_take_next_map). NULL
	// until first asked for
	gpu_texture_t *next_depth_texture;
	gpu_pipeline_t *terrain_pipeline;
	int size;                      // texels per side; 0 = shadows disabled
	mat4_t light_view_projection;  // world -> light clip space
	mat4_t light_view;             // world -> light view space
	float depth_near;              // the orthographic depth range
	float depth_far;
	// Near cascade: the square it covers, where it was centered; the far
	// one: only the side of the ground it covers (the map's, or a square's)
	vec3_t center;
	float extent_meters;
	bool needs_render;
	bool fine;                     // the near cascade: its casters' depth bias its own (shadow_map.c, bias_objects)
	// The near map's moving layer: where what moves is drawn this frame
	// (marked: shadow_map_mark_moving) and was drawn the last time
	// (drawn). Only there is the still layer copied in again, not the whole
	// map (16 million texels for a hen); drawn_known false: the last time
	// is not known (the whole map then)
	shadow_rectangle_t marked[SHADOW_MAP_MARKS_MAX];
	int marked_count;
	bool marked_overflow;
	shadow_rectangle_t drawn[SHADOW_MAP_MARKS_MAX];
	int drawn_count;
	bool drawn_known;
} shadow_map_t;

// Creates the depth texture and the terrain's pipeline. size 0 disables
// shadows (the call still succeeds). Returns false if the GPU refuses.
bool shadow_map_create(shadow_map_t *shadow, int size);
void shadow_map_destroy(shadow_map_t *shadow);

// Fits an orthographic light projection around the whole terrain.
void shadow_map_update_projection(shadow_map_t *shadow, const terrain_t *terrain, vec3_t sun_direction);

// The same around a square of the ground only (center_x, center_z, half its
// side; meters): its texels go to that square, while the depth still spans
// the whole map, so whatever stands between the sun and the square, near or
// far, casts into it. A square reaching past the map: the whole map
// The same square, its texels pinned to the ground: the map lies flat over
// the square (a texel a spot of the ground at the square's middle's
// height, wherever the sun is), what stands higher or lower slid along
// the sun's way onto that level, and the depth is the height (top of the
// map's heights: nearest). A spot of the ground keeps its texel and its
// depth as the sun moves: only what is high above it or deep below slides,
// by its height times how much the sun's slant changed. (So parts of the
// map drawn a little apart in time still agree: world_render.c.) Ground
// far from that level near the square's edge slides out of the map: lit
void shadow_map_update_projection_pinned(shadow_map_t *shadow, const terrain_t *terrain, vec3_t sun_direction, float center_x, float center_z,
	float half_side);
void shadow_map_update_projection_around(shadow_map_t *shadow, const terrain_t *terrain, vec3_t sun_direction, float center_x, float center_z,
	float half_side);

// The near cascade: a finer map of a square extent_meters wide around
// center (seen from the sun), with the far map's view and depth range.
// Needs the far map's projection to be up to date.
void shadow_map_update_near_projection(shadow_map_t *near_shadow, const shadow_map_t *far_shadow, vec3_t center, float extent_meters);

// Opens the pass that draws into the map (the scene's terrain, objects and
// actors follow, each with its own shadow pipeline); NULL if shadows are off.
// The sun's matrix is pushed for the vertex shaders (shadow_pass.glsl)
gpu_render_pass_t *shadow_map_begin(shadow_map_t *shadow);

// The still layer (made the first time): cleared, ready for the terrain
// and what stands still. NULL if shadows are off or it cannot be made
gpu_render_pass_t *shadow_map_begin_still(shadow_map_t *shadow);

// A box (world, meters) something moving is drawn within this frame, for
// the moving layer: its texels get the still layer again before it is drawn
// (and next frame too, where it was). Everything drawn over the still layer
// that moved since the last time must be marked (or the whole asked for);
// what is drawn again where it was need not be
void shadow_map_mark_moving(shadow_map_t *shadow, vec3_t minimum, vec3_t maximum);
// Whether any of a box is on the map (what stands off it, and moves, has
// no shadow there to draw again)
bool shadow_map_box_on_map(const shadow_map_t *shadow, vec3_t minimum, vec3_t maximum);

// The map the shading reads: the still layer copied in, ready for what
// moves to be drawn over it (cleared instead if there is no still layer).
// Copied in only where the marks are, this frame's and the last time's,
// unless whole (the still layer drawn again, something moved that was not
// marked) or the marks are not enough; the marks are then cleared
gpu_render_pass_t *shadow_map_begin_moving(shadow_map_t *shadow, bool whole);

// The terrain's chunks, chunk_index_count indices from first_index in the
// chunk index buffer each (a level of detail: terrain_renderer.h)
void shadow_map_render_terrain(shadow_map_t *shadow, gpu_render_pass_t *pass, const terrain_t *terrain, gpu_buffer_t *chunk_vertex_buffer,
	gpu_buffer_t *chunk_index_buffer, int chunk_index_count, int first_index, gpu_texture_t *height_texture, bool cull);

void shadow_map_end(shadow_map_t *shadow, gpu_render_pass_t *pass);
// The near map's still layer drawn over several frames, into a layer of
// its own, while the map goes on being used as it is: a pass into that
// layer (cleared: its first; else what was drawn stays), as seen by view
// (the map as it will be: its matrices; the map's own are those it is
// used with meanwhile). shadow_map_take_next_still: it is drawn and
// copied; it becomes the still layer and its copy the map (those that
// were, the next to be drawn into), the map takes view's matrices and
// square. The moving layer is then to be drawn again, all of it
// (shadow_map_begin_moving: over the copy as it is)
gpu_render_pass_t *shadow_map_begin_next_still(shadow_map_t *shadow, const shadow_map_t *view, bool clear);
// shadow_map_render_terrain's, of the chunks from first_chunk on, chunks of
// them (as they are numbered, row after row): the terrain a part a frame
void shadow_map_render_terrain_part(shadow_map_t *shadow, gpu_render_pass_t *pass, const terrain_t *terrain, gpu_buffer_t *chunk_vertex_buffer,
	gpu_buffer_t *chunk_index_buffer, int chunk_index_count, int first_index, gpu_texture_t *height_texture, bool cull, int first_chunk,
	int chunks);
// A map with no layers (the far one), drawn over several frames while the
// one there is used: shadow_map_begin_next_map begins a pass into the map
// to be, with view's matrices (the map's own stay those of what is used);
// shadow_map_take_next_map, once all is drawn: it becomes the map (the one
// that was, the next to be drawn into), with view's matrices and square
gpu_render_pass_t *shadow_map_begin_next_map(shadow_map_t *shadow, const shadow_map_t *view, bool clear);
void shadow_map_take_next_map(shadow_map_t *shadow, const shadow_map_t *view);
// Once it is drawn: it becomes the still layer (the one that was, the next
// to be drawn into), with view's matrices and square; the map is copied
// from it whole when the moving layer next goes over it
void shadow_map_take_next_still(shadow_map_t *shadow, const shadow_map_t *view);

// The two maps as fragment samplers 0 and 1 (shadows.glsl); the far one
// stands in for a missing near one. The far one with the comparing sampler,
// the near one with one that does not compare: its depths as they are,
// which the shaders compare themselves (shadows.glsl's near_shadow_soft;
// not for a shader with NEAR_SHADOW_COMPARED)
void shadow_map_bind_for_shading(gpu_render_pass_t *pass, const shadow_map_t *far_shadow, const shadow_map_t *near_shadow);
// The same two into the scene's group (scene_group.h), the far one for the
// vertex stage too (sky_vertex.glsl): for the renderers that bind the group
void shadow_map_fill_scene_group(gpu_group_t *scene, const shadow_map_t *far_shadow, const shadow_map_t *near_shadow);

#endif
