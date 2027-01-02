// The world: a map and everything on it, as the engine keeps it. The
// terrain and its water, the objects and the actors on them, the physics
// moving what is loose, the particles, the lights, the sky, the time of
// day, the weather, and what draws all of it (the renderers, the shadow
// maps, the frame's targets). The camera is not in it: it is the
// application's, given to the drawing.
//
// No globals: there could be more than one (the GPU's device is one,
// gpu.h, so only one is drawn).

#ifndef WORLD_H
#define WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "actors.h"
#include "aurora.h"
#include "burning.h"
#include "wreck_looks.h"
#include "wrecks.h"
#include "clouds.h"
#include "cloud_paint.h"
#include "ambient_occlusion.h"
#include "puddles.h"
#include "daylight.h"
#include "erosion.h"
#include "fireflies.h"
#include "object_effects.h"
#include "ground_footprints.h"
#include "fog.h"
#include "gpu_timer.h"
#include "scatter_stones.h"
#include "scatter_test.h"
#include "terrain_sketch.h"
#include "ground_items.h"
#include "ground_overlay.h"
#include "hiz.h"
#include "ray_scene.h"
#include "sky_fill.h"
#include "sky_window.h"
#include "layouts.h"
#include "lights.h"
#include "map_file.h"
#include "navigation.h"
#include "noise.h"
#include "objects.h"
#include "particles.h"
#include "physics.h"
#include "place_cliffs.h"
#include "place_plants.h"
#include "place_river.h"
#include "place_trees.h"
#include "post.h"
#include "rain.h"
#include "render_target.h"
#include "settings.h"
#include "shadow_map.h"
#include "sky_occlusion.h"
#include "sky_renderer.h"
#include "terrain.h"
#include "terrain_renderer.h"
#include "water.h"
#include "water_ice.h"
#include "water_mirror.h"
#include "water_renderer.h"
#include "waterfalls.h"
#include "areas.h"
#include "noises.h"
#include "camera.h"
#include "gpu.h"

// The groups of shaders whose work can be left out a part at a time
// (world_t's shader_skip; the scene block's shader_skip has room for four),
// and the most parts a group has (a mask kept in a float: under 24)
enum
{
	WORLD_SHADER_PLANTS,           // plant.frag, plant.vert (data/shaders/plant_parts.glsl)
	WORLD_SHADER_GROUP_COUNT
};
#define WORLD_SHADER_PARTS_MOST 20

// The parts of the picture world_t's render_skip can leave out (bit
// 1 << WORLD_SKIP_...), to see what each costs: the frame rate without one
// against the frame rate with it (SDL's GPU interface has no timers). What
// is left out changes what the rest costs a little (without the ground,
// more sky is drawn)
enum
{
	WORLD_SKIP_OBJECTS,            // buildings, props, all that is no plant
	WORLD_SKIP_PLANTS,             // the plants' models
	WORLD_SKIP_PLANT_LIGHT,        // the plants' lighting alone: drawn and cut out, but only their depth (they show as holes)
	WORLD_SKIP_GRASS,              // the grass
	WORLD_SKIP_ACTORS,
	WORLD_SKIP_TERRAIN,
	WORLD_SKIP_SKY,
	WORLD_SKIP_AMBIENT,            // the ambient occlusion
	WORLD_SKIP_WATER,              // the water and its reflections
	WORLD_SKIP_PUDDLES,            // the puddles (and the copy of the scene they mirror, if the water wants none)
	WORLD_SKIP_CLOUDS,             // the volumetric clouds
	WORLD_SKIP_FOG,                // the valley fog
	WORLD_SKIP_PARTICLES,          // the lights' cores and the particles (drawn; their simulation goes on)
	WORLD_SKIP_RAIN,               // the rain and the rainbow
	WORLD_SKIP_TAA,                // the temporal anti-aliasing
	WORLD_SKIP_COUNT
};

// The big water's mirror this frame: off (the setting, or the reflections'),
// no water in view, water in view but none deep enough near enough, drawn,
// wanted but not made (no camera for it, no target)
typedef enum
{
	WORLD_MIRROR_OFF = 0,
	WORLD_MIRROR_NO_WATER,
	WORLD_MIRROR_NO_DEEP,
	WORLD_MIRROR_DRAWN,
	WORLD_MIRROR_FAILED,
	WORLD_MIRROR_HIDDEN,           // no water in view, some within the view's bounds behind what is in front
	WORLD_MIRROR_NO_PIXEL,         // far water drawn, the card says too little of it reached the picture: the sky alone in it
	WORLD_MIRROR_NIGHT             // the sun down: the mirror left out (nothing of it would be seen)
} world_mirror_state_t;

typedef struct
{
	// What it goes by (the application's, given before anything is done
	// with it): the settings, the soils, whether the ground erodes. The
	// settings are the player's with the map's own on top (map_settings,
	// settings_with_map), made again at each step in (world_refresh_settings):
	// change player_settings, not these
	settings_t *settings;
	settings_t *player_settings;
	settings_t map_effective_settings;
	map_settings_t map_settings;       // the map's own (map.ini's [settings])
	const soil_settings_t *soils;
	bool no_erosion;
	// What the last steps took (seconds; the application reads and clears
	// them), whether the last one moved the water
	double water_seconds_sum;
	double erosion_seconds_sum;
	double physics_seconds_sum;
	bool water_stepped;
	// The world's clock: real seconds since it began, paused or not (what
	// the renderers animate by; the application moves it on each frame)
	double elapsed_seconds;
	bool objects_were_hidden;
	// The smoothing brush's copy of the ground it reads (edit.h)
	int32_t *edit_scratch;
	int32_t edit_scratch_capacity;
	// The sculpt brush's (edit_sculpt): its noise (from the map's seed, made
	// once), its region's heights and their large shapes
	noise_context_t sculpt_noise;
	noise_context_t sculpt_ridges;
	bool sculpt_noise_ready;
	uint32_t sculpt_noise_seed;
	uint32_t regrow_count;         // world_regrow_categories': each a new variation of the vegetation
	float *sculpt_scratch;
	int32_t sculpt_scratch_capacity;
	double water_copy_milliseconds; // this frame's water copies to and from the GPU (diagnostics)
	bool renderers_created;        // world_create ran (world_destroy lets go of them)
	// Told what is being made and how far along (0..1), for a loading
	// screen (NULL: nothing told)
	void (*progress)(void *user, const char *stage, float fraction);
	void *progress_user;      // the objects' hidden flag the shadows were last drawn with

	terrain_t terrain;
	water_t water;
	erosion_t erosion;
	terrain_renderer_t renderer;
	water_renderer_t water_renderer;
	// The big water's mirror (render.water_mirror), and the world's clock
	// when its plane was last followed
	water_mirror_t water_mirror;
	double water_mirror_elapsed;
	// What became of it this frame (world_mirror_state_t, for the debug
	// lines), and the objects' draw calls made into it
	int water_mirror_state;
	int water_mirror_draws;
	// The water found in the camera's view this frame (water_renderer_seen;
	// only looked for with the reflections on), whether the scene was
	// copied for the reflections, and why the puddles' pass ran (0: it did
	// not, 1 the rain, 2 wet ground in view, 3 water in view)
	water_seen_t water_seen;
	bool scene_copied;
	int puddles_why;
	float wet_seen_microseconds;       // what looking for wet ground in view took (0: not looked for)
	terrain_wet_seen_t wet_seen;       // the wet block that told (terrain_renderer_wet_seen)
	shadow_map_t shadow;
	shadow_map_t near_shadow;      // the fine cascade around the camera's target
	double last_near_shadow_render_seconds;
	// The near map's still layer being drawn over several frames
	// (world_render.c; the settings' near_shadow_draw_seconds): whether
	// one is, the map as it will be (its matrices and square), how many
	// of the objects' draws are made and how many there are (0: not known
	// yet), when it began, and the objects' tables as they were then
	// The far map's next one being drawn (render.far_shadow_draw_seconds:
	// the terrain the first frame, a part of the objects' draws a frame
	// after, taken when all are made): its view, the sun it is for, how
	// many draws are made of how many, when it began, the objects' tables
	// as they were then
	// What is in it, told to the GPU once and kept (objects_prepare_shadow_far:
	// milliseconds of this thread): told again when the square moved, the
	// objects' tables were made again, the sun turned far_shadow_turn_degrees
	// from where it was then, the eye went far from where it was (what is
	// left out goes by it), or a setting it goes by changed
	bool far_list_kept;
	uint32_t far_list_tables_serial;
	float far_list_center_x;
	float far_list_center_z;
	float far_list_half_side;
	vec3_t far_list_light;
	vec3_t far_list_eye;
	float far_list_small_meters;
	float far_list_beyond_meters;
	bool far_list_no_plants;
	bool far_list_pinned;
	bool far_next_drawing;
	shadow_map_t far_next_view;
	vec3_t far_next_light;
	// (the terrain first, a part of its chunks a frame over the first
	// tenth of the time: how many are drawn, at which level of detail)
	int far_next_chunks_made;
	int far_next_terrain_level;
	int far_next_draws_made;
	int far_next_draws_total;
	double far_next_began_seconds;
	uint32_t far_next_tables_serial;
	bool near_still_drawing;
	shadow_map_t near_still_view;
	int near_still_draws_made;
	int near_still_draws_total;
	double near_still_began_seconds;
	uint32_t near_still_tables_serial;
	// ...and how many of the map's rows its plants are drawn in (a strip
	// at a time: the settings' near_shadow_plant_strips)
	uint32_t near_still_plant_rows;
	// ...then when its draws were all made (0: not yet): taken the frame
	// after
	double near_still_copy_began_seconds;
	objects_t objects;
	actors_t actors;
	particles_t particles;
	lights_t lights;               // the local lights (fires, torches), gathered each frame
	decals_t decals;               // marks on things (bullet holes, scorches), clustered with the lights
	waterfalls_t waterfalls;       // where the water falls, played as particles
	sky_occlusion_t sky_occlusion; // how much sky each cell sees (worked out once per map)
	// What a new map is made from besides its seed (the editor's sketch,
	// terrain_sketch.h; NULL: the seed alone); its lakes filled after
	terrain_sketch_t *generation_sketch;
	fireflies_t fireflies;
	object_effects_t object_effects; // the fires and smoke the buildings carry (object_effects.h)
	burning_t burning;             // the objects on fire (burning.h)
	wrecks_t wrecks;               // the breakable buildings (wrecks.h)
	wreck_looks_t wreck_looks;     // what they wear and shed, drawn (wreck_looks.h)
	ground_footprints_t ground_footprints; // the ground under the buildings: no grass, no terrain drawn (ground_footprints.h)
	aurora_t aurora;               // the northern lights (aurora.h): the game's (and the World window's) say
	rain_t rain;                   // the rain as it is seen, and the rainbow (rain.h)
	fog_t fog;                     // the valley fog (fog.h)
	puddles_t puddles;                   // what the puddles mirror (puddles.h)
	bool light_shadows;                // the console's light_shadows: the local lights cast shadows by rays, where the rays' scene is on (lights.glsl; on at start)
	bool ray_occlusion;                // the console's rays ao: the ambient occlusion's first step by rays (ambient_occlusion.h)
	ray_scene_t ray_scene;             // the scene as the rays see it (ray_scene.h; a trial, off until the console's rays)
	sky_fill_t sky_fill;               // the sky's light on the ground by rays (sky_fill.h; a trial: the console's sky_fill)
	sky_window_t sky_window;           // the fine window of it round the eye (sky_window.h; a trial: the console's sky_window)
	double water_shown_seconds;        // when the card last said enough of the water reached the picture, or could not say (world_render.c)
	bool water_plenty;                 // enough of it by the last answers (the mirror and the reflections are worth their cost)
	double water_any_seconds;          // when it last said any of it did, or could not say
	bool water_unshown;                // not a pixel of it for WATER_UNSHOWN_SECONDS, near or far: neither the mirror nor the scene's copy for it
	uint32_t water_pixels;             // the last answer (the console's gpu_times)
	bool water_asked;                  // the card can be asked that (the frame's occlusion queries begun)
	int rock_cost_test;                // what the stone's shader leaves out, to time its parts (the console's rock_cost; prop_body.glsl's rock_test)
	// The console's rock_cost all: each of them in turn, two seconds each,
	// the rocks' milliseconds with it told at the end (world_render.c)
	bool rock_cost_hunting;
	bool rock_cost_settled;            // the frames drawn before the turn are out of the timer's sums
	uint64_t rock_cost_ticks;          // when the turn began (SDL_GetTicks)
	double rock_cost_results[13];
	bool rays_started;                 // the rays' scene and that window turned on once, where the card has rays (the first frame)
	ambient_occlusion_t ambient_occlusion; // the small scale ambient occlusion from the scene's depth (ambient_occlusion.h)
	scatter_test_t scatter_test;   // the grass (scatter_test.h) (scatter_test.h)
	scatter_stones_t scatter_stones; // the small stones lying about, a trial too (scatter_stones.h)
	bool scatters_apart;           // the card chooses the two's one after the other, not side by side (console: scatter_beside)
	ground_overlay_t ground_overlay; // snow on the ground (ground_overlay.h)
	water_ice_t ice;               // the ice on the water (water_ice.h)
	int frames_since_load;         // the first frames after a map was loaded: their times logged (what the GPU took up)
	double ice_seconds;            // game time it was last given
	double ground_overlay_seconds; // game time it was last given
	// The snow on things (objects_t.snow_amount): it grows as it snows, it
	// melts after the winter; the game time it last went by, and
	// what the shadows were last drawn with (the branches sag under it)
	double snow_seconds;
	float snow_shadowed;
	bool snow_started;
	double aurora_seconds;         // the clock it was last eased at
	bool physics_off;              // the World window (debugging): no physics steps, the bodies stay where they are
	// The physics' bodies are drawn between its last two steps. While it
	// keeps up, a step each simulation step, by how far the simulation is
	// into the next one (the blend all else is drawn by). While it lags
	// (busy when a step was due: physics_step_missed; one missed between
	// its last two steps: physics_lagging), by how long ago its last step
	// came over how far apart the last two did:
	// its bodies then go on evenly, only slower, not to the end of a step
	// and wait there
	bool physics_step_missed;      // the last simulation step had no physics step
	bool physics_lagging;
	uint64_t physics_step_came;    // SDL_GetPerformanceCounter's: when its last step ended (0: none yet)
	double physics_step_apart_seconds; // how long after the one before
	bool far_shadow_off;           // the World window (debugging): the far shadow map neither drawn nor used
	bool near_shadow_off;          // ... the near one
	// The clouds keep the sun off all of the near shadow map's square
	// (world_render.c's near_square_clouded): the map is neither drawn nor
	// read while they do (nothing casts a shadow that is seen), and drawn
	// again when the sun comes back
	bool near_shadow_clouded;
	// Whose frame this is for the work done in the background (0 the far
	// shadow map's, 1 the clouds', 2 the near map's still layer's:
	// render.background_turns), and what that tells the clouds
	uint32_t background_turn;
	clouds_work_t clouds_work;
	float near_shadow_sun;         // the most of the sun's light the clouds let through anywhere on that square, this frame (the debug overlay)
	float sun_through_clouds;      // and how much at its middle (the ambient occlusion's pass: the sun's share of the light round the eye)
	bool shadows_were_off[2];      // the far and the near map off the frame before (either way): back on, drawn again
	bool far_shadow_was_pinned;     // render.far_shadow_pinned as it was last drawn (switched: drawn again)
	bool far_shadow_had_plants;     // render.debug_far_shadow_no_plants as the far map was last drawn (switched: drawn again)
	// The temporal anti-aliasing (post_temporal): the frames counted (the
	// jitter's pattern), this frame's view and projection unjittered and its
	// inverse, last frame's, whether there was one
	uint32_t temporal_frame;
	float temporal_jitter[2];      // the scene's shift this frame (clip space)
	// (from the eye: camera_t's _relative ones, and the eye's place, so that
	// the reprojection carries only how far the eye moved, not kilometers)
	mat4_t temporal_view_projection;
	mat4_t temporal_inverse;
	mat4_t temporal_previous_view_projection;
	vec3_t temporal_eye;
	vec3_t temporal_previous_eye;
	bool temporal_previous_valid;
	// (render.taa_when_moving: on only while the eye goes somewhere, a
	// little after it stops; standing, turning round, off)
	bool temporal_active;
	vec3_t temporal_last_eye;
	double temporal_moving_until;
	// Where actors can go (navigation.h); F8's overlay of it
	navigation_t navigation;
	uint8_t *navigation_overlay;   // F8: what goes to the terrain renderer
	int navigation_overlay_size;
	double navigation_overlay_seconds; // when it was last filled
	// Not followed at all (the editor, for now: building it for a big map
	// takes minutes and nothing there walks); the actors stand still too,
	// their paths would be looked for on a navigation of another map
	bool navigation_off;
	physics_t physics;             // the objects as rigid bodies (physics.h)
	// What lies on the ground (dropped), looked over now and then for
	// objects gone
	ground_items_t ground_items;
	float ground_items_check_seconds;
	// Game hours gone by not yet given to what was picked (it grows again)
	double harvest_hours_pending;
	uint32_t harvest_random;
	layouts_t layouts;             // villages, camps... (layouts.ini)
	areas_t areas;                 // the map's areas (areas.h): kept with it
	noises_t noises;               // who made a sound where, lately (noises.h)
	// Drawing: what the frame goes through
	gpu_timer_t gpu_timer;
	render_target_t scene_target;  // the scene's light (floats), at render_scale
	post_t post;                   // the scene's light into the picture: exposure, bloom, tone mapping
	hiz_t hiz;                     // the terrain's depth pyramid, for the objects' occlusion culling
	clouds_t clouds;               // volumetric clouds (render.volumetric_clouds)
	cloud_paint_t cloud_paint;     // the sky as the player painted it (the sky window; saved with the map)
	float sky_eye[2];              // where the eye is on the clouds' map (meters, wind taken off), for the sky window
	double sky_seconds;            // the sky's clock: the clouds, their wind and their lives (the console's time)
	double day_hour;               // the time of day, 0..24 (daylight.h; the console's hour and freeze)
	double moon_age_days;          // days since the last new moon (the console's moon)
	bool day_frozen;
	daylight_t daylight;           // what the hour does, this frame
	render_settings_t lit_render;  // the render settings with this hour's sun and sky: what the frame is drawn with
	float sky_time_scale;          // how fast it goes (1: as the game's)
	sky_renderer_t sky_renderer;
	char map_name[MAP_FILE_NAME_LENGTH];  // the map was loaded or saved as this
	float drawn_sun_azimuth;       // the shadows were drawn for this sun
	float drawn_sun_elevation;
	// The water simulation (with erosion, springs and soaking) is stopped:
	// F7, or freeze_after_seconds without touching terrain or water. The
	// physics keeps running on the frozen flow.
	bool water_frozen;
	// The cold holds all of the water still (the ice, water_ice.h: from
	// WATER_ICE_HOLDS_WINTER on, the simulation does not step; F7 and the
	// tools do not start it, the end of the winter does)
	bool water_iced;
	double baked_refused_seconds;  // when the last tool was refused on a baked map
	float water_quiet_seconds;     // since the player last touched terrain or water
	double last_shadow_render_seconds;
	double last_moving_shadow_render_seconds; // the near map's moving layer
	// How many frames the moving layer was drawn in since the console's
	// gpu_times last told, and for what (a frame may count for several):
	// the still layer begun or taken, the whole layer asked for (more
	// moved than can be marked), something marked as moved (a body of the
	// physics, a door, a part that spins), an actor (come, gone or moving
	// near), a breakable building's pieces
	int moving_shadow_frames;
	int moving_shadow_why[5];
	double last_wreck_shadow_render_seconds;  // ... drawn whole for the breakable buildings' pieces
	// The far shadow map follows the light (the sun, at night the moon):
	// drawn again once it has turned more than render.far_shadow_turn_degrees from
	// this, the way it was last drawn. Objects and the ground changing leave
	// it be (a stone washed away, a crater: the near map shows those), but
	// in the editor (far_shadow_follows_edits) where whole hills move
	vec3_t far_shadow_light;
	bool far_shadow_follows_edits;
	// Why the far map is to be drawn again (FAR_SHADOW_FOR_ bits:
	// world_render.c), counted when it is (profile.h)
	uint32_t far_shadow_reasons;
	// The same for the near map's still layer (NEAR_SHADOW_FOR_ bits:
	// world_render.c; the light's here, world_settings.c sets it)
#define NEAR_SHADOW_FOR_LIGHT 32u
	uint32_t near_shadow_reasons;
	// The square of the ground the far map covers with a view distance
	// (camera.h; half its side 0: the whole map), moved on in steps as the
	// camera goes
	float far_shadow_center_x;
	float far_shadow_center_z;
	float far_shadow_half_side;
	// The editor's layers: the water, the actors, the grass not drawn
	// (all of them go on, only unseen)
	bool water_hidden;
	bool actors_hidden;
	bool grass_hidden;
	// Parts of the picture left out, to see what each costs (WORLD_SKIP_*
	// bits; the console's render_skip), and their costs measured one after
	// the other (the console's gpu_costs: world_render_costs): the frame
	// with everything, then with a part out, then with everything again,
	// then with the next out, and so on: each part against the two frames
	// with everything on either side of it (the frame's time drifts)
	uint32_t render_skip;
	// A trial (the console's shading_rate): the terrain's and the water's
	// pixels shaded in blocks of so many a side (0 or 1: each pixel; 2, 4),
	// gpu_pass_shading_rate; to see what it saves and how it looks
	int terrain_shading_block;
	uint32_t terrain_shading_levels;   // a bit a level of the terrain's detail it is for (0: all)
	int water_shading_block;
	struct
	{
		bool running;
		int step;                      // even: everything (the step's half: before that part); odd: the part (step - 1) / 2 out
		int frame;
		int frames_each;
		uint64_t last_counter;
		uint32_t skip_before;
		double whole[WORLD_SKIP_COUNT + 1];    // with everything: before each part, and after the last
		double without[WORLD_SKIP_COUNT];      // with each part out
	} render_costs;
	// The stutters hunted (the console's stutter_hunt: world_stutter_hunt):
	// some seconds with everything, then with each part left out in turn,
	// then with everything again; of each, the frames much longer than its
	// usual one counted. The parts: the picture's (WORLD_SKIP_...), then
	// the work done in the background (WORLD_HUNT_...)
	struct
	{
		bool running;
		int step;                      // 0: everything; 1 .. the parts: that part out; then everything again
		double seconds_each;
		double over_milliseconds;      // a stutter: a frame this much longer than its step's median
		uint64_t last_counter;
		uint64_t step_began;
		float *frames;                 // the step's frames' lengths (ms), after it settled
		int frame_count;
		int frame_capacity;
		uint32_t skip_before;
		bool far_shadow_was_off;
		bool near_shadow_was_off;
		struct
		{
			int frames;
			int stutters;
			int beats;                     // stutters with another three seconds before or after (a series on that clock)
			double usual;
			double worst;
			double seconds;
		} told[WORLD_SKIP_COUNT + 8];
	} stutter_hunt;
	// (the background's work the hunt leaves out, WORLD_HUNT_... bits)
	uint32_t background_skip;
	// (the console's objects_hold: the camera's objects not culled again)
	bool objects_cull_held;
	// The console's check_hiz: the camera's objects held as culled, with
	// the boxes the occlusion culling hid and let be drawn shown, and the
	// camera they were culled for kept, for its view to be drawn while the
	// eye goes elsewhere to look. 0: off; 1: asked, this frame's cull is
	// the one to keep (made with the boxes kept); 2: held from the next
	// frame on; 3: held
	int hiz_check;
	camera_t hiz_check_camera;
	// Parts of the shaders' own work left out, to see what each costs (a
	// mask for each group of shaders, WORLD_SHADER_...; the scene block's
	// shader_skip, scene.glsl's shader_part_off; the console's shader_skip),
	// and a group's parts measured one after the other as render_costs
	// measures the picture's (the console's gpu_profile:
	// world_shader_profile), on top of what render_skip leaves out
	uint32_t shader_skip[WORLD_SHADER_GROUP_COUNT];
	struct
	{
		bool running;
		int group;
		int step;                      // as render_costs'
		int frame;
		int frames_each;
		uint64_t last_counter;
		uint32_t skip_before;
		double whole[WORLD_SHADER_PARTS_MOST + 1];
		double without[WORLD_SHADER_PARTS_MOST];
	} shader_profile;
	double simulation_accumulator_seconds;
	uint64_t simulation_step_count;

	// Diagnostics, logged every diagnostics_interval_seconds of simulated time
	struct
	{
		double simulated_seconds;
		double water_milliseconds_sum;
		double water_milliseconds_max;
		double erosion_milliseconds_sum;
		double erosion_milliseconds_max;
		int step_count;
	} diagnostics;
} world_t;

// The player changed terrain or water (a tool, a spring, rain, a new map):
// the water runs again, and the freeze timer starts over
// Before anything else: the settings and soils the world goes by (the
// application's, kept), the morning of a new day, the sky as the settings
// make it
void world_init(world_t *world, settings_t *settings, const soil_settings_t *soils);
// The land and its water at that size (no renderers: the headless tests
// need no more), empty
bool world_create_land(world_t *world, int32_t size, float cell_size_meters, bool baked);
// The rest: renderers, objects (their types and models), actors,
// navigation, physics, the villages' layouts. Nothing planted yet.
bool world_create(world_t *world);
// A new map's: trees and villages planted (plant), every object into the
// physics, the paths found (a loaded map: world_load does its part)
void world_populate(world_t *world, bool plant);
// Lets go of everything (session_destroy first: what lies on the ground is
// in the session's inventories)
void world_destroy(world_t *world);

// Once a frame: what is followed as the settings change (the season in
// the plants, the snow on things, the shadows after the sun, the levels of
// detail)
void world_follow_settings(world_t *world);
// The settings the world goes by made again: the player's, the map's on
// top (every step in does it; after a change of the map's own, too)
void world_refresh_settings(world_t *world);
// The settings that rebuild things (textures, shadow maps: Apply)
void world_apply_render_settings(world_t *world);
// The vegetation grown anew (what was put by hand stays)
void world_regrow(world_t *world);
// The same for the categories whose bits are set in category_mask (the
// others stay as they are)
void world_regrow_categories(world_t *world, uint32_t category_mask);
// The cliffs at the mountains' feet, the old ones away (place_cliffs.h);
// from_x, from_z: where the nearest is told from
bool world_place_cliffs(world_t *world, float from_x, float from_z, place_cliffs_result_t *result);

// The boulders under them (place_boulders)
bool world_place_boulders(world_t *world, place_boulders_result_t *result);

// The woods (place_trees)
bool world_place_trees(world_t *world, place_trees_result_t *result);

// The other rocks (place_rocks)
bool world_place_rocks(world_t *world, place_rocks_result_t *result);

// The shrubs, the dead wood, the small plants (place_shrubs, place_wood, place_plants)
bool world_place_shrubs(world_t *world, place_shrubs_result_t *result);
bool world_place_wood(world_t *world, place_wood_result_t *result);
bool world_place_plants(world_t *world, place_plants_result_t *result);

// A river's bed down from there and a bridge over it (place_river)
bool world_place_river(world_t *world, float from_x, float from_z, const char *bridge_type, bool with_mill, place_river_result_t *result);

void world_touch_water(world_t *world);

// Terrain, water, erosion and the objects' grid made anew at that size,
// empty (false: out of memory, the game cannot go on)
bool world_resize(world_t *world, int32_t size, float cell_size_meters, bool baked);

// A new active map from the terrain settings and the seed: the land, its
// vegetation and villages (objects.populate), nothing else placed (false:
// out of memory)
bool world_generate(world_t *world, uint32_t seed);

// One step of the simulation: the water (unless frozen or iced), the
// erosion, the physics
void world_step(world_t *world, float step_seconds);
// The bodies round a point all made now, the call waiting for them (a map
// just loaded, its loading screen still up)
void world_make_bodies(world_t *world, float focus_x, float focus_z);
// The modules' doors as ways through for the navigation (navigation_set_links):
// each frame, before the actors move
void world_update_door_links(world_t *world);

// A frame, in its order: world_begin_frame (the clocks, the hour, the
// light, the rain, models changed on disk), then the application's input,
// world_update_actors, world_simulate (the fixed steps), what the
// application does with their results, world_end_frame, world_render.
void world_begin_frame(world_t *world, double frame_seconds);
// The actors move and animate (their events wait in actors_poll_event)
void world_update_actors(world_t *world, float seconds);
// Fixed steps for game_seconds of (scaled) time, the bodies near (focus_x,
// focus_z) made first; each step is step(user, seconds) (NULL: world_step;
// an editor puts its brushes in before it). exactly_one: one step whatever
// the time (screenshots). How many steps
int world_simulate(world_t *world, double game_seconds, float focus_x, float focus_z, bool exactly_one, void (*step)(void *user, float step_seconds),
	void *user);
// After the steps: the fireflies and particles (seconds of game time), the
// water's textures, the bodies and the water between the last two steps
// (held: paused, the water as the last step left it; exact: both as it
// left them), the models' textures
void world_end_frame(world_t *world, const camera_t *camera, float seconds, bool held, bool exact);

// How a frame is drawn, beside the world and the camera
typedef struct
{
	brush_outline_t brush;         // the outline on the ground (radius 0: none)
	bool paused;                   // the actors stand still: their shadows are not redrawn for moving
	bool capture;                  // the frame goes to a screenshot (post_draw)
	// Called in the scene's pass after everything of the world, before the
	// exposure and tone (the weapon in hand); may be NULL
	void (*draw_in_scene)(void *user, gpu_render_pass_t *pass, int scene_width, int scene_height);
	void *user;
} world_render_options_t;

// Draws the world as the camera sees it, into the swapchain (gpu.h's frame
// must have begun); marks the camera under water or not
// The background's work that can be left out, for the stutters' hunt
// (world.background_skip's bits; the shadow maps by the World window's
// own switches)
enum
{
	WORLD_HUNT_FAR_SHADOW,         // the far shadow map: neither drawn nor used
	WORLD_HUNT_NEAR_SHADOW,        // the near one
	WORLD_HUNT_CLOUD_WORK,         // the clouds' dome's passes and their shadow map's rows (the dome stays as it was)
	WORLD_HUNT_OBJECTS_CULL,       // the camera's objects culled each frame (drawn from the last cull: objects.h, cull_held)
	WORLD_HUNT_COUNT
};

// The stutters hunted: seconds_each with everything, then with each part of
// the picture and of the background's work left out in turn, then with
// everything again; for each, how many frames were over_milliseconds
// longer than its usual one, told in the log at the end. Wants the frame
// rate unlimited and the camera left alone. (0: 20 s, 1.5 ms.) Stopped,
// and what it had told, by world_stutter_hunt_stop
void world_stutter_hunt(world_t *world, double seconds_each, double over_milliseconds);
void world_stutter_hunt_stop(world_t *world);
// The models and textures written on disk since they were loaded (the
// converter, potop_plant, potop_tree run while the game is open), loaded
// again (objects_reload_changed). Only when asked for (the console's
// "reload"): looking at every file's time on its own, while the game ran,
// made a frame longer each time. True if anything changed
bool world_reload_changed_files(world_t *world);

// The skippable parts' names (WORLD_SKIP_...), and their costs measured
// from now on: frames_each frames with each left out in turn (after some to
// settle), told in the log when done. Wants the frame rate unlimited (no
// vsync, no max_fps) and the camera left alone meanwhile
const char *world_render_skip_name(int part);
void world_render_costs(world_t *world, int frames_each);
// The groups of shaders whose work can be left out a part at a time
// (WORLD_SHADER_...): a group by its name (-1: none such), its name, how
// many parts it has and their names; and a group's parts measured one
// after the other, told in the log (frames_each 0: 500)
int world_shader_group(const char *name);
const char *world_shader_group_name(int group);
int world_shader_part_count(int group);
const char *world_shader_part_name(int group, int part);
void world_shader_profile(world_t *world, int group, int frames_each);
void world_render(world_t *world, camera_t *camera, const world_render_options_t *options, int pixel_width, int pixel_height);

// What a map's file keeps besides the land (map_file.h): the lights, the
// effects, the waterfalls (search: the baked map's, looked for), the sky's
// occlusion, what was picked, the actors. The items are the session's
// (session_gather_items)
void world_gather_features(world_t *world, bool baked, map_features_t *features, waterfalls_t *search);
// A loaded map's (the ones placed before go)
void world_apply_features(world_t *world, const map_features_t *features);
// The map into its file (path: map_file_path's), the session's items with
// it (NULL: none), the camera's place (where it opens). Baked: for play
// (a baked map can only be saved baked)
struct session_s;
bool world_save(world_t *world, struct session_s *session, const char *path, bool baked, const camera_t *camera);
// A map from its file instead of the one there is (the session's items
// too: NULL, none); info_out: what it says (its camera), complete_out:
// false if parts of it were damaged. False if it could not be read (or
// memory ran out: the game cannot go on then)
bool world_load(world_t *world, struct session_s *session, const char *path, map_file_info_t *info_out, bool *complete_out);

// Parts of those on their own (a game's own saves): the actors (a loaded
// map's instead of the ones there were; their ids new, the game's numbers
// kept), what was picked off the objects (found again by type and place)
void world_gather_actors(world_t *world, map_features_t *features);
void world_apply_actors(world_t *world, const map_features_t *features);
void world_gather_areas(world_t *world, map_features_t *features);
void world_apply_areas(world_t *world, const map_features_t *features);
void world_gather_harvest(world_t *world, map_features_t *features);
void world_apply_harvest(world_t *world, const map_features_t *features);

// What the stone's shader leaves out at a rock_cost (0..8), in words
const char *world_rock_cost_name(int test);

#endif
