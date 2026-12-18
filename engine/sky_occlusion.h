// The sky's occlusion ("ambient occlusion", baked): how much of the sky
// each cell of the ground sees (0..1). The ground and the grass light
// themselves from the sky that much (the sun has its shadows).
//
// Worked out once (a map loaded without it, the key U, the button in the
// Settings, a new map), on the GPU, over the whole map: from directions
// spread evenly over the sky (render.sky_occlusion_directions, from the
// zenith down to render.sky_occlusion_lowest_degrees above the horizon)
// the terrain and every object are drawn into a depth map (as the sun's
// far shadow map is: the plants' leaves let some through), and each cell
// adds how visible it is from there, weighted by how much that direction
// faces its ground; at the end, against what it would add if nothing were
// in the way. So a crater's floor, a narrow valley, the ground under a
// tree, round a rock's foot, in a crevice see less sky.
//
// The ground's is kept with the colour of the light that comes (white from
// this bake; a part worked out again by rays, sky_occlusion_refresh.c,
// brings the green under leaves): one texture, how much of the sky is seen
// its strongest of red, green and blue.
//
// Kept with the map (both kinds; map_file.h, sky_occlusion.bin: a byte a
// texel of the ground's, and sky_occlusion_light.bin: the texture's blocks,
// the colour in them). What moves after (a log floating off) leaves its shade until it
// is worked out again.

#ifndef SKY_OCCLUSION_H
#define SKY_OCCLUSION_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "map_file.h"
#include "objects.h"
#include "settings.h"
#include "shadow_map.h"
#include "terrain.h"

#define SKY_OCCLUSION_MOST_DIRECTIONS 256

// The layers in the air: how many, how high above the ground (meters; the
// objects' shaders have the same, ground_water.glsl)
enum { SKY_OCCLUSION_LAYERS = 4 };
extern const float sky_occlusion_layer_heights[SKY_OCCLUSION_LAYERS];
// The farthest the bounce texture's distances go (meters; sky_occlusion.glsl
// has it too)
extern const float SKY_OCCLUSION_BOUNCE_FARTHEST;

typedef struct
{
	// The ground's: the sky's light that comes to each texel, how much and
	// of what colour in one (rgb: white light in the open, less of it in a
	// hollow, less and green under leaves; how much of the sky is seen is
	// the strongest of the three, sky_occlusion.glsl). BC1, sRGB (see
	// ground_size below; NULL: none yet). While it is being worked out on
	// the GPU, and until its bytes are fetched, R8
	gpu_texture_t *texture;
	int map_size;
	// The air above the ground: SKY_OCCLUSION_LAYERS layers that follow it
	// (sky_occlusion_layer_heights above it), layer_size texels per side
	// over the map (about two meters), the four in one texel (RGBA8, r the
	// lowest; layer_size x layer_size; map_file_sky_layer_size. The map
	// file and sky_occlusion_download/upload keep them one under the other,
	// R8, as before)
	gpu_texture_t *layers_texture;
	int layer_size;
	// The light the land round sends back: per texel of the ground (about a
	// meter, bounce_size per side; map_file_sky_bounce_size) the way to what
	// blocks its sky, on the whole, and how far (RGBA8: rgb the way * 0.5 +
	// 0.5, a sqrt(distance / SKY_OCCLUSION_BOUNCE_FARTHEST), 0: nothing)
	gpu_texture_t *bounce_texture;
	int bounce_size;
	bool ready;                        // worked out (or loaded) for this map
	// The ground's texture is ground_size texels a side
	// (map_file_sky_ground_size: two a cell each way, at a quarter of a cell
	// either side of each of the map's points, so that what reads it by
	// where on the map it is reads it the same whatever its size), and
	// BC1 where the GPU has it (RGBA8 else): half a byte a texel.
	// ground_cpu: how much comes, a byte a texel, linear (ground_size x
	// ground_size; NULL: none yet): what is saved with the map, what the
	// cells are made of.
	// light_blocks: the texture's own blocks ((ground_size / 4) squared, 8
	// bytes each; NULL without BC1), for the parts worked out again and for
	// saving the light's colour with the map (the compressed texture is not
	// read back). A whole bake's are grey; a part worked out again by rays
	// (sky_occlusion_refresh.c) brings the colour
	int ground_size;
	uint8_t *ground_cpu;
	uint8_t *light_blocks;
	bool ground_compressed;            // its texture is BC1 (blocks of 4 x 4 texels)
	// Its smaller levels (BC1 only): each half the one before, down to one
	// block, their blocks one level after the other (light_mips; made of
	// light_blocks, not saved). ground_levels: how many the texture has,
	// the first one counted (1: none). Far ground reads the level whose
	// texels are a pixel wide: not eight thousand texels a side skipped
	// through, a few to a pixel
	uint8_t *light_mips;
	int ground_levels;
	// Its cells on the CPU too (map_size x map_size bytes, each the mean
	// of its texels; NULL: none yet), for asking how much sky a place sees
	// (sky_occlusion_open_at). Worked out, the texture is fetched from the
	// GPU between frames (cpu_pending), these made of it and the texture
	// compressed
	uint8_t *cells_cpu;
	bool cpu_pending;
	// (many parts put in one after the other, sky_occlusion_patch: the
	// sums below made once at the end, sky_occlusion_sum_cells, not after
	// each)
	bool sums_held;
	// Their sums over the rectangles from the map's corner ((map_size + 1)
	// squared; a summed-area table): a box's average at once
	uint32_t *cell_sums;
	bool requested;                    // to be worked out when the terrain's textures are there
	gpu_compute_pipeline_t *accumulate_pipeline;
	gpu_compute_pipeline_t *finish_pipeline;
	gpu_compute_pipeline_t *finish_layers_pipeline;  // the layers' end: all four into one RGBA8 texel
	gpu_compute_pipeline_t *layers_pipeline;
	gpu_compute_pipeline_t *bounce_pipeline;
	gpu_compute_pipeline_t *bounce_finish_pipeline;
	bool failed;                       // the shaders did not load, or no R8 storage: none
	bool log_pending;                  // just worked out: its numbers to the log (sky_occlusion_log, between frames)
	bool given_up;                     // no room on the GPU for working it out (until asked again, or a new map)
	// While it is worked out: the directions, how many are done, the sums
	// (R32F a cell), the depth map of one direction
	bool working;
	int steps_since_progress;          // frames worked since its progress was last logged
	float directions[SKY_OCCLUSION_MOST_DIRECTIONS][4];
	int direction_count;
	int directions_done;
	gpu_texture_t *sum_texture;
	gpu_texture_t *weight_texture;    // the cosines' sums (R32F)
	gpu_texture_t *next_texture;      // the result, until it is done
	gpu_texture_t *layer_sum_texture;
	gpu_texture_t *layer_weight_texture;
	gpu_texture_t *next_layers_texture;
	gpu_texture_t *bounce_sums_texture;   // R32F, five sums one under the other
	gpu_texture_t *next_bounce_texture;
	shadow_map_t view;
	uint64_t start_counter;
	// A part of it being worked out again while the game runs
	// (sky_occlusion_refresh.c; NULL: never asked)
	struct sky_occlusion_refresh *refresh;
} sky_occlusion_t;

bool sky_occlusion_create(sky_occlusion_t *occlusion);
void sky_occlusion_destroy(sky_occlusion_t *occlusion);

// A new map: none (and to be worked out if requested)
void sky_occlusion_forget(sky_occlusion_t *occlusion, bool request);

// Each frame, inside it (before the shadow maps; the objects' shadow
// pipelines draw the depth maps): when requested, a few more directions of
// it (render.sky_occlusion_directions_per_frame), and at the last the
// result. The terrain's textures must be up (height_texture; its chunk
// buffers draw it). True while it is working on it
bool sky_occlusion_step(sky_occlusion_t *occlusion, const terrain_t *terrain, objects_t *objects, const render_settings_t *settings,
	gpu_texture_t *height_texture, gpu_buffer_t *chunk_vertex_buffer, gpu_buffer_t *chunk_index_buffer, int chunk_index_count);

// From a saved map: the ground's ground_size x ground_size bytes
// (map_file_sky_ground_size of map_size), its light's blocks with the
// colour in them (light: (ground_size / 4) squared of 8 bytes, as
// sky_occlusion_download gave them; NULL: none saved, grey), and the layers
// (layer_size x SKY_OCCLUSION_LAYERS * layer_size bytes)
bool sky_occlusion_upload(sky_occlusion_t *occlusion, int map_size, int ground_size, const uint8_t *ground, const uint8_t *light, int layer_size,
	const uint8_t *layers, int bounce_size, const uint8_t *bounce);

// A part of it worked out again while the game runs (something was built,
// fell, was taken away), on the CPU, on threads of its own, nothing drawn:
// the square of half_side_meters round (x, z) on the map. Each texel of the
// ground there, and of the layers in the air, sends a ray towards each of
// the bake's directions: a short one (render.sky_occlusion_refresh_meters)
// through the triangles of the objects standing round it, and a long one
// over the terrain's heights alone. A leaf card in the way lets through
// what goes by the leaf (its picture's mean alpha tells how much of the
// card is leaf: no texel is looked at) and, of what falls on the leaf,
// render.sky_occlusion_leaf_light, of the leaf's mean colour: under a crown
// the light is less and green, not gone. A ray that is stopped (a wall, a
// trunk, a slope of the land) brings what that sends back of the sky's
// light on it: render.sky_occlusion_reflected of it (times how much of
// the sky's the point itself gets: what is round it is lit about as it is,
// and a closed room's walls send nothing back), of the colour of what
// stopped it (its material's picture's mean; the land's a dull earth): the
// ground at a pale wall's foot is lit by the wall. The ground's texture
// keeps it all in one, how much comes and its colour (saved with the map). A
// texel inside a solid thing (under a rock's skin) is taken up to where it
// comes out of it: the rock is lit as its top is. So what is near shades it as it is now, the land
// far off as it does, and only the objects farther than the short ray are
// lost, each a ray or two of them all. The objects are those the bake draws
// (not the ones lower than render.sky_occlusion_least_height), as they stand
// when it is asked. The light sent back (the bounce) stays as it was.
//
// False if it cannot start: none worked out yet, one being worked out
// (whole, or another part), no memory. Its result is taken between frames
// (sky_occlusion_between_frames), a second or so later
bool sky_occlusion_refresh_start(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects,
	const render_settings_t *settings, float x, float z, float half_side_meters);
// The same, the rays on the GPU (sky_rays.comp; what to ask of them and
// what to make of what comes stays the thread's): a few points each frame,
// between frames, so that the frames go on (points_a_frame, 128 rays each;
// 0: 16384). height_texture: the terrain's points' heights (the terrain
// renderer's), which must stay until it is done or stopped. compare: once
// done the same is worked out on the CPU and how the two differ told in the
// log (the GPU's is what is taken)
bool sky_occlusion_refresh_start_gpu(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects,
	const render_settings_t *settings, gpu_texture_t *height_texture, float x, float z, float half_side_meters, int points_a_frame, bool compare);
// The whole map so, a square of 256 m after the other, each taken as it is
// done (objects and settings must stay until the end: the world's, the
// settings' own). Told in the log as it goes; sky_occlusion_refresh_stop
// gives it up (the squares done stay)
bool sky_occlusion_refresh_whole(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects,
	const render_settings_t *settings, gpu_texture_t *height_texture, int points_a_frame);
// For looking into what the rays do at one place: the ground's texel point
// is in, and point itself, each worked out here and now with everything
// told in the log (what a ray straight up goes through, how many rays each
// object stops, the light that comes), and what the ground's texture holds
// round (axis_x, axis_z), the object's place. Changes nothing
void sky_occlusion_refresh_probe(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects, const render_settings_t *settings,
	vec3_t point, float axis_x, float axis_z);
// Whether a part is being worked out
bool sky_occlusion_refresh_busy(const sky_occlusion_t *occlusion);
// Gives up the part being worked out, if any, and waits for its threads:
// before the terrain or the objects' models go (a map loaded, the end)
void sky_occlusion_refresh_stop(sky_occlusion_t *occlusion);
// (sky_occlusion_refresh.c's own, for sky_occlusion.c) Between frames: the
// part's result taken if it is there. And the last of it freed
void sky_occlusion_refresh_take(sky_occlusion_t *occlusion);
void sky_occlusion_refresh_destroy(sky_occlusion_t *occlusion);

// (sky_occlusion.c's own, for sky_occlusion_refresh.c) The bake's
// directions: spread evenly over the sky from the zenith down to
// lowest_degrees above the horizon; returns how many (count clamped)
int sky_occlusion_make_directions(float directions[SKY_OCCLUSION_MOST_DIRECTIONS][4], int count, float lowest_degrees);
// A part of it put in the place of what was there: the ground's texels
// from (ground_x, ground_y), ground_width x ground_height bytes (how much
// comes, linear; all four multiples of 4: whole blocks, whole cells) and
// each one's colour (ground_hue: three bytes a texel, linear, the strongest
// 255; NULL: white); the layers' from (layer_x, layer_y), four bytes a
// texel; and the cells' new sums (cell_sums, taken: the occlusion's own
// from now on; NULL: summed here, which takes a while)
void sky_occlusion_patch(sky_occlusion_t *occlusion, int ground_x, int ground_y, int ground_width, int ground_height, const uint8_t *ground,
	const uint8_t *ground_hue, int layer_x, int layer_y, int layer_width, int layer_height, const uint8_t *layers, uint32_t *cell_sums);

// The cells' sums made again of the cells as they are (after parts put in
// with sums_held)
void sky_occlusion_sum_cells(sky_occlusion_t *occlusion);

// Between frames: what came out (how much sky the cells see: the least,
// the mean, tenths), if it was just worked out
void sky_occlusion_log(sky_occlusion_t *occlusion);
// Between frames (the game's and the editor's): its cells to the CPU if
// just worked out, and its numbers to the log
void sky_occlusion_between_frames(sky_occlusion_t *occlusion);
// How much of the sky the ground at (x, z) sees (meters; between the
// cells, as the texture filters), 0..1; 1 if it is not known yet
float sky_occlusion_open_at(const sky_occlusion_t *occlusion, float cell_size_meters, float x, float z);
// The same on average over a square radius_meters round (x, z): a place
// at the edge of a wood is neither the wood's dark nor the field's light
float sky_occlusion_open_around(const sky_occlusion_t *occlusion, float cell_size_meters, float x, float z, float radius_meters);

// For saving: the ground's ground_size x ground_size bytes (SDL_free them), NULL if there is
// none; with layers_out and bounce_out, the layers and the bounce texture
// too (bounce_size x bounce_size x 4 bytes; SDL_free them; NULL: none);
// with light_out, the ground's light's blocks (the colour in them:
// (ground_size / 4) squared of 8 bytes; SDL_free them; NULL: none)
uint8_t *sky_occlusion_download(sky_occlusion_t *occlusion, uint8_t **layers_out, uint8_t **bounce_out, uint8_t **light_out);

#endif
