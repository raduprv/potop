// WreckingBall: build things out of pieces and knock them down. A side
// project of Potop's, on the engine's destruction model (engine/wreck.h)
// with a renderer of its own on SDL_GPU (wb_render.h).
//
// For now: one building of a .wreck file on flat ground, the ball and
// blasts. Later: the piece catalog, building by drag and drop, modules,
// water (see the project's notes in Potop's chat history, and TODO).
//
//   wrecking_ball [BUILDING.wreck] [options]
//
//   --play              the simple way (wb_play.h; phones always): a building chosen
//                       with two arrows, then knocked down, by fingers or the
//                       mouse's left button alone
//   --picture-height N  the picture no higher than N pixels, stretched over the window
//   --settings FILE     the model's numbers (default wrecking_ball.ini, here;
//                       one's own changes over them from wrecking_ball.local.ini)
//   --shaders DIR       the compiled shaders (default build/shaders)
//   --shot FILE.png     no window: step --frames frames, save the last one
//   --frames N          (default 1)
//   --size WxH          the picture's size without a window (default 1280x720)
//   --camera EX EY EZ TX TY TZ    where the camera is and looks at
//   --sculpt X Z R M    the ground raised (or lowered, M below 0) M meters round (x, z) before it starts
//   --tree X Z SEED     a tree made up from SEED at (x, z)
//   --add X Z YAW       one more of the building at (x, z), turned yaw degrees
//   --throw-at N        throw a ball from the camera at the building at frame N
//   --blast-at N        a blast in the building's middle at frame N
//   --floor-blast-at N  a blast half a meter over the building's floor, in its middle, at frame N
//   --flood-at N        water 60 cm deep everywhere at frame N
//   --kilograms K       of explosive in the scripted blasts and bomb balls (default 3)
//   --ignite-at N       set the building's first piece of wood alight at frame N
//   --water-blast-at N  a blast 50 cm up, 8 m off the building's side, at frame N
//   --bomb-at N         throw a bomb ball from the camera at the building at frame N
//   --charge-ray EX EY EZ DX DY DZ
//                       a cutting charge stuck at the start on the piece the ray
//                       from E along D meets (through glass); up to 16
//   --detonate-at N     the charges set off at frame N
//   --build-test N      the builder tried: a little thing built by aiming from
//                       above (1: shown as a draft, with its ghost; 2: put up;
//                       3: all of it selected, laid on its side, then put up;
//                       4: the first post's module selected; 5: saved to
//                       constructions/, inserted again beside, put up)
//   --make-module NAME  a construction made by code (wb_module.h: inn) saved
//                       to constructions/NAME.wreck and put up, its shell
//                       (wb_shell.h: the game's plain object of it, for
//                       looks) beside it, NAME_shell.pobj
//   --export-module NAME  the same without a window or a graphics card, and
//                       nothing else done: into the game's data/ (its
//                       wrecks/ and objects/). A constructions/NAME.wreck
//                       that is there already is taken as it is
//   --make-shell FILE   FILE.wreck's shell written beside it (FILE_shell.pobj),
//                       nothing else done; --shell-everything: a second with
//                       nothing left out (FILE_shell_everything.pobj)
//   --settings-window   with --shot: the settings window shown in the picture
//   --trace             with --shot: the fastest loose piece every half second
//   --pour-at N         water poured as with the mouse, for 2 seconds from frame N, 6 m off the building's side
//
// In the window:
//   right button held: turn round what is under the cursor (the middle
//   of the scene over nothing); middle button (or shift and right) held:
//   slide along the ground; wheel: closer or further, towards the cursor;
//   W A S D: move along the ground, Q E: down and up (shift: faster);
//   the hammer button: building (the world stands still: pieces put down
//   with a click, R / shift R / alt R turn the next one, Delete takes away
//   the one under the cursor, alt click picks it up, ctrl Z / ctrl Y);
//   again: put up (its links made where pieces touch) and played with
//   Home: the whole scene in view; F9: the physics' pieces only (not the buildings'
//   own meshes, nor leaves); F11: fullscreen; F12: a screenshot; Tab: the world's numbers (a window to
//   change them while playing; R puts the buildings up with them)
//   1: the wrecking ball, 2: the bomb, 3: water, 4: the bomb ball, 5: fire; left
//   click: the weapon at the cursor (the balls thrown towards it, the bomb
//   ball going off where it first knocks into anything; the bomb set off
//   where it points; water poured there while held, 1000 cubic meters a
//   second)
//   the buttons at the top left: the same tools, and raise / lower ground
//   (held on the ground: shaped under the cursor; [ and ]: the brush smaller
//   or bigger)
//   F: a flood (the water 30 cm higher everywhere); G: the water gone
//   F1 to F4: house, cabin, support, bend, alone in the middle; H: one
//   more of it where the cursor points; R: all again as placed; C or
//   Delete: all taken away; Y: a tree made up at random where the cursor points
//   space: pause; T: slow motion; Esc: quit

// (realpath)
#define _XOPEN_SOURCE 700

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "wb_build.h"
#include "wb_module.h"
#include "wb_shell.h"
#include "wb_debris.h"
#include "wb_diagnostics.h"
#include "system_monitor.h"
#include "wb_plaster.h"
#include "wb_tiles.h"
#include "stb_image.h"
#include "wb_effects.h"
#include "wb_files.h"
#include "wb_play.h"
#include "wb_atlas.h"
#include "wb_ini.h"
#include "wb_math.h"
#include "wreck_file.h"
#include "wreck_mesh.h"
#include "wb_nuklear.h"
#include "wb_settings.h"
#include "wb_particles.h"
#include "wb_render.h"
#include "wb_ui.h"
#include "wb_world.h"

#define BALL_SPEED 30.0f
#define BLAST_KILOGRAMS 3.0f

typedef struct
{
	float position[3];
	float yaw;                         // radians round y, 0 looking along -z
	float pitch;                       // radians up
} fly_camera_t;

typedef struct
{
	const char *building_path;
	const char *settings_path;
	const char *shader_directory;
	const char *shot_path;
	int frames;
	int width;
	int height;
	bool camera_given;
	float camera[6];
	int throw_frame;
	int blast_frame;
	int floor_blast_frame;
	int flood_frame;
	int pour_frame;
	int bomb_frame;
	int charge_count;                  // cutting charges stuck by rays at the start (--charge-ray), set off at detonate_frame
	float charge_rays[WB_CHARGES_MAX][6];
	int detonate_frame;
	bool show_settings;                // the settings window in the picture
	int build_test;                    // a little thing built by aiming from above: 1 drawn as a draft, 2 put up
	const char *module_name;           // a construction made by code (wb_module.h), saved and put up (and its shell written: wb_shell.h)
	const char *export_name;           // a module written into the game's data/ (its .wreck, its shell), and nothing else done
	const char *shell_path;            // a .wreck whose shell is written beside it (NAME_shell.pobj), and nothing else done
	bool shell_everything;             // a shell with nothing left out (NAME_shell_everything.pobj, to compare with)
	int water_blast_frame;
	int ignite_frame;
	float blast_kilograms;             // of the scripted blasts and bomb balls
	bool trace;
	bool play;                         // the simple way (wb_play.h)
	int picture_height;                // the picture no higher than this (0: the window's)
	// More of the same building: x, z, yaw in degrees each
	float extra_buildings[WB_BUILDINGS_MAX][3];
	int extra_building_count;
	// The ground shaped before the first step: x, z, radius, meters each
	float sculpts[8][4];
	int sculpt_count;
	float trees[8][3];                 // x, z, seed
	int tree_count;
} options_t;

static const char *const BUILDING_NAMES[4] = { "house", "cabin", "support", "bend" };

typedef enum
{
	WEAPON_BALL,
	WEAPON_BOMB,
	WEAPON_WATER,
	WEAPON_BOMB_BALL,
	WEAPON_RAISE,                      // the ground raised under the cursor while held
	WEAPON_LOWER,
	WEAPON_FIRE,                       // what can burn set alight where it points
	WEAPON_CHARGE,                     // cutting charges stuck on pieces, set off together (the detonator)
	WEAPON_COUNT
} weapon_t;

static const char *const WEAPON_NAMES[WEAPON_COUNT] = { "wrecking ball", "bomb", "water", "bomb ball", "raise ground", "lower ground", "fire",
	"cutting charge" };

// The interface's buttons, left to right
// (not weapons: the detonator, the buildings window, building on and off,
// the world's numbers; building can be left out, [interface] build = 0)
#define TOOLBAR_BUTTONS 11
#define TOOLBAR_SETTINGS 100
#define TOOLBAR_BUILD 101
#define TOOLBAR_DETONATE 102
#define TOOLBAR_MODULES 103
static const int TOOLBAR_WEAPONS[TOOLBAR_BUTTONS] = { WEAPON_BALL, WEAPON_BOMB_BALL, WEAPON_CHARGE, TOOLBAR_DETONATE, WEAPON_FIRE, WEAPON_WATER,
	WEAPON_RAISE, WEAPON_LOWER, TOOLBAR_MODULES, TOOLBAR_BUILD, TOOLBAR_SETTINGS };
static const wb_icon_t TOOLBAR_ICONS[TOOLBAR_BUTTONS] = { WB_ICON_BALL, WB_ICON_BOMB_BALL, WB_ICON_CHARGE, WB_ICON_DETONATE, WB_ICON_FIRE,
	WB_ICON_WATER, WB_ICON_RAISE, WB_ICON_LOWER, WB_ICON_MODULES, WB_ICON_BUILD, WB_ICON_SETTINGS };

// The buttons shown (building left out if it is not to be), into ids and
// icons; how many
static int toolbar_buttons(bool show_build, int ids[TOOLBAR_BUTTONS], wb_icon_t icons[TOOLBAR_BUTTONS])
{
	int count = 0;

	for (int i = 0; i < TOOLBAR_BUTTONS; i++)
	{
		if (TOOLBAR_WEAPONS[i] != TOOLBAR_BUILD || show_build)
		{
			ids[count] = TOOLBAR_WEAPONS[i];
			icons[count] = TOOLBAR_ICONS[i];
			count++;
		}
	}
	return count;
}

// [interface] in the settings file: what WreckingBall shows (the model
// reads the rest)
typedef struct
{
	bool show_build;                   // the builder's button
} interface_settings_t;

static bool read_interface_key(void *user, const char *section, const char *key, const char *value)
{
	interface_settings_t *interface = user;

	if (strcmp(section, "interface") == 0 && strcmp(key, "build") == 0)
	{
		interface->show_build = atoi(value) != 0;
	}
	// (the rest is the model's: known, just not here)
	return true;
}

// The settings file's [interface], with one's own changes over it
static interface_settings_t read_interface(const char *settings_path)
{
	interface_settings_t interface = { true };
	char local_path[300];

	wb_ini_parse_file(settings_path, read_interface_key, &interface);
	wb_ini_local_path(settings_path, local_path, sizeof(local_path));
	wb_ini_parse_file(local_path, read_interface_key, &interface);
	return interface;
}

#define IGNITE_RADIUS 0.6f
// What a burning slice gives off, a second (fewer as the particles fill up)
#define FLAMES_A_SECOND 12.0f
#define EMBERS_A_SECOND 1.2f
#define SMOKE_A_SECOND 2.5f
// A slice burnt through: a core of charcoal this much of the piece's thickness
#define BURNT_CORE 0.25f
// What has burnt: this color, and thinner by this much of itself when burnt away
#define CHARRED_COLOR 0x1d1714
#define BURNT_THINNING 0.6f

#define SCULPT_METERS_A_SECOND 2.5f           // at the brush's middle
#define SCULPT_PHYSICS_SECONDS 0.1f           // how often the physics learns of the ground while it is shaped
#define BRUSH_RADIUS_DEFAULT 3.0f

#define WATER_POUR_CUBIC_METERS_A_SECOND 1000.0f
#define WATER_POUR_RADIUS 3.0f
#define FLOOD_STEP_METERS 0.3f

// ---------------------------------------------------------------------------
// The camera

static void camera_forward(const fly_camera_t *camera, float forward[3])
{
	forward[0] = -SDL_sinf(camera->yaw) * SDL_cosf(camera->pitch);
	forward[1] = SDL_sinf(camera->pitch);
	forward[2] = -SDL_cosf(camera->yaw) * SDL_cosf(camera->pitch);
}

static void camera_look_at(fly_camera_t *camera, const float eye[3], const float target[3])
{
	float direction[3];

	SDL_memcpy(camera->position, eye, sizeof(camera->position));
	wb_vector_subtract(target, eye, direction);
	wb_vector_normalize(direction);
	camera->pitch = SDL_asinf(SDL_clamp(direction[1], -1.0f, 1.0f));
	camera->yaw = SDL_atan2f(-direction[0], -direction[2]);
}

static void camera_to_render(const fly_camera_t *camera, wb_camera_t *render_camera)
{
	float forward[3];

	camera_forward(camera, forward);
	SDL_memcpy(render_camera->eye, camera->position, sizeof(render_camera->eye));
	for (int k = 0; k < 3; k++)
	{
		render_camera->target[k] = camera->position[k] + forward[k];
	}
	render_camera->vertical_field_of_view_degrees = 60.0f;
}

// The direction from the eye through a point of the window (in its own
// coordinates, as the mouse's are)
static void camera_ray_through(const fly_camera_t *camera, SDL_Window *window, float window_x, float window_y, float direction[3])
{
	float forward[3];
	float right[3];
	float up[3];
	const float world_up[3] = { 0.0f, 1.0f, 0.0f };
	int width;
	int height;
	float half_height = SDL_tanf(0.5f * 60.0f * SDL_PI_F / 180.0f);
	float across;
	float upwards;

	SDL_GetWindowSize(window, &width, &height);
	camera_forward(camera, forward);
	wb_vector_cross(forward, world_up, right);
	wb_vector_normalize(right);
	wb_vector_cross(right, forward, up);
	across = (2.0f * window_x / (float)SDL_max(width, 1) - 1.0f) * half_height * (float)width / (float)SDL_max(height, 1);
	upwards = (1.0f - 2.0f * window_y / (float)SDL_max(height, 1)) * half_height;
	for (int k = 0; k < 3; k++)
	{
		direction[k] = forward[k] + right[k] * across + up[k] * upwards;
	}
	wb_vector_normalize(direction);
}

// The middle of the buildings and half their size (a place in the
// middle of the ground when there are none)
static void building_center(const wb_world_t *world, float center[3], float *radius)
{
	float minimum[3];
	float maximum[3];

	*radius = 0.0f;
	if (!wb_world_buildings_bounds(world, minimum, maximum))
	{
		center[0] = 0.0f;
		center[1] = 1.0f;
		center[2] = 0.0f;
		*radius = 5.0f;
		return;
	}
	for (int k = 0; k < 3; k++)
	{
		center[k] = 0.5f * (minimum[k] + maximum[k]);
		*radius = SDL_max(*radius, 0.5f * (maximum[k] - minimum[k]));
	}
}

// Looking at the buildings from a little above, at a distance that shows them whole
static void camera_frame_building(fly_camera_t *camera, const wb_world_t *world)
{
	float center[3];
	float radius;
	float direction[3] = { -0.55f, 0.42f, 0.72f };
	float eye[3];

	building_center(world, center, &radius);
	wb_vector_normalize(direction);
	for (int k = 0; k < 3; k++)
	{
		eye[k] = center[k] + direction[k] * SDL_max(radius, 2.0f) * 2.6f;
	}
	camera_look_at(camera, eye, center);
}

// Turned round a point: the camera moved and turned as one, yaw round the
// vertical and pitch round its own right, so what it looks at stays put
// on the screen
static void camera_orbit(fly_camera_t *camera, const float pivot[3], float yaw_change, float pitch_change)
{
	float offset[3];
	float right[3];
	float forward[3];
	const float up[3] = { 0.0f, 1.0f, 0.0f };
	float new_pitch = SDL_clamp(camera->pitch + pitch_change, -1.5f, 1.5f);
	float cosine;
	float sine;
	float turned[3];

	pitch_change = new_pitch - camera->pitch;
	wb_vector_subtract(camera->position, pivot, offset);
	// Pitch: round the camera's right (level, so the pitch just adds)
	camera_forward(camera, forward);
	wb_vector_cross(forward, up, right);
	wb_vector_normalize(right);
	{
		const float rotation[4] = { right[0] * SDL_sinf(0.5f * pitch_change), right[1] * SDL_sinf(0.5f * pitch_change),
			right[2] * SDL_sinf(0.5f * pitch_change), SDL_cosf(0.5f * pitch_change) };

		wb_quaternion_rotate(rotation, offset, offset);
	}
	// Yaw: round the vertical
	cosine = SDL_cosf(yaw_change);
	sine = SDL_sinf(yaw_change);
	turned[0] = offset[0] * cosine + offset[2] * sine;
	turned[1] = offset[1];
	turned[2] = -offset[0] * sine + offset[2] * cosine;
	for (int k = 0; k < 3; k++)
	{
		camera->position[k] = pivot[k] + turned[k];
	}
	camera->yaw += yaw_change;
	camera->pitch = new_pitch;
}

// Slid along the ground by a drag of the mouse (window points), so the
// grabbed point stays under the cursor: sideways along the camera's right,
// up and down the screen along the ground ahead of it
static void camera_slide(fly_camera_t *camera, SDL_Window *window, const float grab_point[3], float drag_x, float drag_y)
{
	float forward[3];
	float right[3];
	float ahead[3];
	float offset[3];
	const float up[3] = { 0.0f, 1.0f, 0.0f };
	int width;
	int height;
	float meters_per_point;

	SDL_GetWindowSize(window, &width, &height);
	camera_forward(camera, forward);
	wb_vector_cross(forward, up, right);
	wb_vector_normalize(right);
	// (ahead along the ground; looking straight down, the screen's up is
	// the way ahead)
	ahead[0] = forward[0];
	ahead[1] = 0.0f;
	ahead[2] = forward[2];
	if (wb_vector_length(ahead) < 0.1f)
	{
		wb_vector_cross(up, right, ahead);
	}
	wb_vector_normalize(ahead);
	wb_vector_subtract(grab_point, camera->position, offset);
	// (how many meters a point of the window spans at the grabbed point's distance)
	meters_per_point = 2.0f * SDL_tanf(0.5f * 60.0f * SDL_PI_F / 180.0f) * wb_vector_length(offset) / (float)SDL_max(height, 1);
	for (int k = 0; k < 3; k++)
	{
		camera->position[k] += (-right[k] * drag_x + ahead[k] * drag_y) * meters_per_point;
	}
}

// ---------------------------------------------------------------------------
// Drawing

// A number made from another, spread over 0..1
static float hash_unit(uint32_t value)
{
	value ^= value >> 16;
	value *= 0x7feb352du;
	value ^= value >> 15;
	value *= 0x846ca68bu;
	value ^= value >> 16;
	return (float)(value & 0xffffff) / (float)0xffffff;
}

static uint32_t scale_color(uint32_t color, float factor)
{
	uint32_t red = (uint32_t)SDL_clamp((float)((color >> 16) & 0xff) * factor, 0.0f, 255.0f);
	uint32_t green = (uint32_t)SDL_clamp((float)((color >> 8) & 0xff) * factor, 0.0f, 255.0f);
	uint32_t blue = (uint32_t)SDL_clamp((float)(color & 0xff) * factor, 0.0f, 255.0f);

	return (red << 16) | (green << 8) | blue;
}

static uint32_t blend_colors(uint32_t from, uint32_t to, float amount)
{
	uint32_t result = 0;

	amount = SDL_clamp(amount, 0.0f, 1.0f);
	for (int shift = 0; shift <= 16; shift += 8)
	{
		float first = (float)((from >> shift) & 0xff);
		float second = (float)((to >> shift) & 0xff);

		result |= (uint32_t)(first + (second - first) * amount + 0.5f) << shift;
	}
	return result;
}

// Whether the fire has touched a piece at all
static bool piece_touched_by_fire(const wreck_piece_t *piece)
{
	for (int slice = 0; slice < piece->fire_slice_count; slice++)
	{
		if (piece->heat[slice] >= 1.0f || piece->burnt[slice] > 0.0f)
		{
			return true;
		}
	}
	return false;
}

// A piece the fire has touched, slice by slice along its length: each
// thinner and blacker by what has burnt away of it; a slice burnt through
// a thin core of charcoal (the piece is still whole for the physics until
// it comes apart there: an end held up by nothing drawn would hang in the
// air); what burns tinted with the glow
static void draw_burnt_piece(wb_render_t *render, const wreck_model_t *model, int piece_index, b3Transform transform, uint32_t color)
{
	const wreck_piece_t *piece = &model->pieces[piece_index];
	const float rotation[4] = { transform.q.v.x, transform.q.v.y, transform.q.v.z, transform.q.s };
	bool is_log = piece->shape == WRECK_PIECE_LOG;
	int long_axis = is_log ? 0 : piece->long_axis;
	int count = SDL_max(piece->fire_slice_count, 1);

	for (int slice = 0; slice < count; slice++)
	{
		float burnt = piece->burnt[slice];
		bool burning = piece->heat[slice] >= 1.0f && burnt < 1.0f;
		float left = 1.0f - BURNT_THINNING * burnt;
		b3Vec3 place = wreck_model_fire_slice_place(model, piece_index, slice);
		const float position[3] = { place.x, place.y, place.z };
		float scale[3];
		float taper = 1.0f;
		// (wood blackens as soon as it burns, well before it is thinner:
		// half way at once, all of it by a quarter burnt away)
		float charring = SDL_clamp(burnt * 4.0f + (piece->heat[slice] >= 1.0f ? 0.5f : 0.0f), 0.0f, 1.0f);
		uint32_t slice_color = blend_colors(color, CHARRED_COLOR, charring);

		if (burnt >= 1.0f)
		{
			left = BURNT_CORE;
			slice_color = blend_colors(CHARRED_COLOR, 0x000000, 0.4f);
		}
		// A dull red glow while it burns (the flames are the bright part)
		if (burning)
		{
			slice_color = blend_colors(slice_color, 0x8a2408, 0.2f);
		}
		if (is_log)
		{
			// (a tapered log's slice: its radius where it starts, tapering
			// to where it ends)
			float start_radius = piece->radius_start + (piece->radius_end - piece->radius_start) * (float)slice / (float)count;
			float end_radius = piece->radius_start + (piece->radius_end - piece->radius_start) * (float)(slice + 1) / (float)count;

			scale[0] = piece->half_length;
			scale[1] = start_radius * left;
			scale[2] = start_radius * left;
			taper = end_radius / SDL_max(start_radius, 0.0001f);
		}
		else
		{
			scale[0] = piece->half_extents.x * left;
			scale[1] = piece->half_extents.y * left;
			scale[2] = piece->half_extents.z * left;
		}
		if (long_axis >= 0)
		{
			float whole = is_log ? piece->half_length : (&piece->half_extents.x)[long_axis];

			scale[long_axis] = whole / (float)count;
		}
		wb_render_add_tapered(render, is_log ? WB_MESH_PRISM : WB_MESH_BOX, position, rotation, scale, taper, slice_color);
	}
}

// The buildings' own meshes on the GPU (wb_render_add_skin): each
// building's handle (-1: none), and the model it was made for
static int building_skins[WB_BUILDINGS_MAX] = { [0 ... WB_BUILDINGS_MAX - 1] = -1 };
static const wreck_model_t *building_skin_models[WB_BUILDINGS_MAX];
// F9: the pieces as the physics has them, not the buildings' own meshes
static bool show_pieces_only;

// The buildings' own meshes made, let go or moved with their pieces, for
// this frame
static void update_skins(wb_render_t *render, wb_world_t *world)
{
	static float pieces[WRECK_PIECES_MAX][8];

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];
		const wreck_model_t *model = building->model;
		bool wanted = building->used && building->skin.vertex_count > 0;

		// (a building gone, or another in its place: a fresh one still has
		// its pictures)
		if (building_skins[b] >= 0 && (!wanted || building_skin_models[b] != model || building->skin_pictures[0] != NULL))
		{
			wb_render_remove_skin(render, building_skins[b]);
			building_skins[b] = -1;
		}
		if (!wanted)
		{
			continue;
		}
		if (building_skins[b] < 0)
		{
			bool pictures_there = true;

			for (int m = 0; m < building->skin.material_count; m++)
			{
				pictures_there = pictures_there && building->skin_pictures[m] != NULL;
			}
			if (!pictures_there)
			{
				continue;
			}
			building_skins[b] = wb_render_add_skin(render, building->skin.vertices, building->skin.vertex_count, building->skin.indices,
				building->skin.material_count, building->skin.index_counts, (const uint8_t *const *)building->skin_pictures,
				(const int (*)[2])building->skin_picture_sizes);
			building_skin_models[b] = model;
			wb_world_release_skin_pictures(world, b);
			if (building_skins[b] < 0)
			{
				SDL_Log("Render: %s's mesh could not be made; its pieces are drawn", building->path);
				wreck_skin_free(&building->skin);
				continue;
			}
		}
		if (wb_world_rebind_skin(world, b))
		{
			wb_render_set_skin_mesh(render, building_skins[b], building->skin.vertices, building->skin.vertex_count, building->skin.indices,
				building->skin.index_counts);
		}
		// Each piece's body (its group's), or not there
		wreck_skin_poses(model, pieces);
		wb_render_set_skin_pieces(render, building_skins[b], (const float (*)[8])pieces, model->piece_count);
	}
}

// A set of pictures on the GPU, if they are there: data's color, normal and
// ARM pictures (paths under data/, from the repository or from here);
// their mean color out. false: none
static bool load_pictures(wb_render_t *render, int set, const char *const paths[3], uint32_t *mean_color)
{
	static const char *const folders[2] = { "../../data/", "data/" };
	uint8_t *pictures[3] = { NULL, NULL, NULL };
	int sizes[3][2];
	bool all = true;
	bool made = false;

	for (int k = 0; k < 3; k++)
	{
		for (int f = 0; f < 2 && pictures[k] == NULL; f++)
		{
			char path[512];
			int channels;

			SDL_snprintf(path, sizeof(path), "%s%s", folders[f], paths[k]);
			pictures[k] = stbi_load(path, &sizes[k][0], &sizes[k][1], &channels, 4);
		}
		all = all && pictures[k] != NULL;
	}
	if (all && wb_render_set_pictures(render, set, (const uint8_t *const *)pictures, (const int (*)[2])sizes))
	{
		double sums[3] = { 0.0, 0.0, 0.0 };
		size_t texels = (size_t)sizes[0][0] * (size_t)sizes[0][1];

		for (size_t i = 0; i < texels; i++)
		{
			for (int c = 0; c < 3; c++)
			{
				sums[c] += pictures[0][i * 4 + (size_t)c];
			}
		}
		*mean_color = ((uint32_t)(sums[0] / (double)texels) << 16) | ((uint32_t)(sums[1] / (double)texels) << 8) | (uint32_t)(sums[2] / (double)texels);
		made = true;
	}
	else
	{
		SDL_Log("Pictures: no data/%s (and its normal and ARM pictures): drawn flat", paths[0]);
	}
	for (int k = 0; k < 3; k++)
	{
		stbi_image_free(pictures[k]);
	}
	return made;
}

// Plaster's pictures (the casator's stand-in plaster, sage) and the roof
// tiles' (fired clay: tools/potop_texture terracotta terracotta)
static void load_plaster_pictures(wb_render_t *render, wb_world_t *world)
{
	static const char *const tiles[3] = { "textures/terracotta.png", "textures/terracotta_normal.png", "textures/terracotta_arm.png" };

	// (the plaster's colours, [plaster] colors: the first the buildings'
	// that say none)
	for (int c = 0; c < world->plaster.color_count; c++)
	{
		char paths[3][128];
		const char *names[3] = { paths[0], paths[1], paths[2] };
		uint32_t mean;
		bool loaded;

		plaster_color_paths(&world->plaster, c, paths);
		loaded = load_pictures(render, plaster_color_pictures(c), names, &mean);
		if (c == 0)
		{
			world->plaster.textured = loaded;
			world->plaster.shard_color = mean;
		}
	}
	world->tiles.textured = load_pictures(render, WB_PICTURES_TILES, tiles, &world->tiles.shard_color);
	{
		// (wood and stone: the wreck atlas, baked first if it is not up to
		// date, wb_atlas.c)
		const char *const wood[3] = { wb_atlas_names[0], wb_atlas_names[1], wb_atlas_names[2] };
		uint32_t mean;
		static const char *const details[3] = { "props/textures/house_details_color.png", "props/textures/house_details_normal.png",
			"props/textures/house_details_arm.png" };

		{
			char bake_message[256];

			wb_atlas_bake(SDL_GetPathInfo("../../data/wreck.ini", NULL) ? "../../data" : "data", false, bake_message, sizeof(bake_message));
			SDL_Log("%s", bake_message);
		}
		world->wood_textured = load_pictures(render, WB_PICTURES_WOOD, wood, &mean);
		{
			static const char *const shingles[3] = { "textures/shingle_wood.png", "textures/shingle_wood_normal.png", "textures/shingle_wood_arm.png" };

			world->tiles.shingles_textured = load_pictures(render, WB_PICTURES_SHINGLES, shingles, &world->tiles.shingle_shard_color);
		}
		{
			static const char *const slates[3] = { "textures/slate.png", "textures/slate_normal.png", "textures/slate_arm.png" };

			world->tiles.slates_textured = load_pictures(render, WB_PICTURES_SLATES, slates, &world->tiles.slate_shard_color);
		}
		world->details_textured = load_pictures(render, WB_PICTURES_DETAILS, details, &mean);
	}
}

#define BEAM_HALF_THICKNESS 0.035f     // a wooden box at least 7 cm thick every way is a beam (the timber's pictures), thinner a board

static void draw_world(wb_render_t *render, const wb_world_t *world, const float *aim_point)
{
	static const uint32_t material_colors[WRECK_MATERIAL_COUNT] = { 0x8a5a36, 0x7e7976, 0xa8c8d8 };
	const float no_turn[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	const float no_place[3] = { 0.0f, 0.0f, 0.0f };
	const float unit_scale[3] = { 1.0f, 1.0f, 1.0f };

	wb_render_begin_frame(render);
	wb_render_add(render, WB_MESH_TERRAIN, no_place, no_turn, unit_scale, 0x7d8768);
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wreck_model_t *model = world->buildings[b].model;

		// (one drawn with its own mesh: not its pieces, nor its leaves)
		if (!world->buildings[b].used || (building_skins[b] >= 0 && !show_pieces_only))
		{
			continue;
		}
		for (int p = 0; p < model->piece_count; p++)
		{
			const wreck_piece_t *piece = &model->pieces[p];
			b3Transform transform;
			float position[3];
			float rotation[4];
			float scale[3];
			float placing[4];
			uint32_t color;
			bool wooden;
			bool beam;
			int column;

			if (piece->crushed || wb_world_piece_fallen(model, p))
			{
				continue;
			}
			transform = wreck_model_piece_transform(model, p);
			position[0] = transform.p.x;
			position[1] = transform.p.y;
			position[2] = transform.p.z;
			rotation[0] = transform.q.v.x;
			rotation[1] = transform.q.v.y;
			rotation[2] = transform.q.v.z;
			rotation[3] = transform.q.s;
			color = scale_color(material_colors[piece->material], 0.88f + 0.24f * hash_unit((uint32_t)(b * WRECK_PIECES_MAX + p) * 2654435761u));
			// (wood with its pictures, each piece its own place on them: a
			// beam or a log the timber's, a board the wood's)
			beam = piece->shape == WRECK_PIECE_LOG
				|| SDL_min(piece->half_extents.x, SDL_min(piece->half_extents.y, piece->half_extents.z)) >= BEAM_HALF_THICKNESS;
			// (wood and stone from the atlas, each piece its column (as the
			// game's: a board its building's wood of its look, a beam or a
			// log its timber, a brick its stone) and its own place on it)
			wooden = piece->material != WRECK_MATERIAL_GLASS && world->wood_textured;
			column = piece->material == WRECK_MATERIAL_BRICK ? world->buildings[b].columns[WB_COLUMN_STONE]
				: beam ? world->buildings[b].columns[WB_COLUMN_TIMBER]
				: world->buildings[b].columns[wreck_file_piece_look(piece->color) == 1 ? WB_COLUMN_WOOD_SECOND : WB_COLUMN_WOOD];
			placing[0] = hash_unit((uint32_t)(b * WRECK_PIECES_MAX + p) * 2246822519u);
			placing[1] = WRECK_MESH_ATLAS_METERS * hash_unit((uint32_t)(b * WRECK_PIECES_MAX + p) * 3266489917u);
			placing[2] = 1.0f;
			placing[3] = WB_PLACING_ATLAS - (float)column;
			if (piece_touched_by_fire(piece))
			{
				draw_burnt_piece(render, model, p, transform, color);
			}
			else if (world->details_textured && world->buildings[b].cells != NULL && piece->shape == WRECK_PIECE_BOX
				&& world->buildings[b].cells[p][2] > world->buildings[b].cells[p][0])
			{
				// (a door's leaf, a window's glass: its cell of the details
				// atlas)
				const float *cell = world->buildings[b].cells[p];
				const float detail_placing[4] = { cell[0], cell[1], cell[2] - cell[0], WB_PLACING_DETAIL };

				scale[0] = piece->half_extents.x;
				scale[1] = piece->half_extents.y;
				scale[2] = piece->half_extents.z;
				wb_render_add_textured(render, WB_TEXTURED_DETAIL_BOX, position, rotation, scale, detail_placing);
			}
			else if (piece->shape == WRECK_PIECE_LOG)
			{
				scale[0] = piece->half_length;
				scale[1] = piece->radius_start;
				scale[2] = piece->radius_start;
				if (wooden)
				{
					wb_render_add_textured_tapered(render, WB_TEXTURED_WOOD_LOG, position, rotation, scale,
						piece->radius_end / SDL_max(piece->radius_start, 0.0001f), placing);
				}
				else
				{
					wb_render_add_tapered(render, WB_MESH_PRISM, position, rotation, scale, piece->radius_end / SDL_max(piece->radius_start, 0.0001f), color);
				}
			}
			else
			{
				scale[0] = piece->half_extents.x;
				scale[1] = piece->half_extents.y;
				scale[2] = piece->half_extents.z;
				if (wooden)
				{
					wb_render_add_textured(render, WB_TEXTURED_WOOD_BOX, position, rotation, scale, placing);
				}
				else
				{
					wb_render_add(render, WB_MESH_BOX, position, rotation, scale, color);
				}
			}
		}
	}
	// The buildings' floors: stone slabs, each drawn in strips no wider than
	// a column of the atlas (the game's wreck_mesh_slab), each its own place
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];
		float room = WRECK_MESH_ATLAS_COLUMN_METERS - 2.0f * WRECK_MESH_ATLAS_MARGIN_METERS;

		for (int f = 0; building->used && f < building->floor_count; f++)
		{
			const wreck_file_slab_t *slab = &building->floor[f];
			int across = slab->half_size[0] <= slab->half_size[2] ? 0 : 2;
			int strips = SDL_max((int)SDL_ceilf(2.0f * slab->half_size[across] / room - 0.001f), 1);

			for (int s = 0; s < strips; s++)
			{
				float local[3] = { 0.0f, 0.0f, 0.0f };
				float moved[3];
				float position[3];
				float scale[3] = { slab->half_size[0], slab->half_size[1], slab->half_size[2] };
				float placing[4];

				scale[across] = slab->half_size[across] / (float)strips;
				local[across] = -slab->half_size[across] + (2.0f * (float)s + 1.0f) * scale[across];
				wb_quaternion_rotate(slab->rotation, local, moved);
				for (int k = 0; k < 3; k++)
				{
					position[k] = slab->position[k] + moved[k];
				}
				placing[0] = hash_unit((uint32_t)(b * 977 + f * 131 + s) * 2246822519u);
				placing[1] = WRECK_MESH_ATLAS_METERS * hash_unit((uint32_t)(b * 977 + f * 131 + s) * 3266489917u);
				placing[2] = 1.0f;
				placing[3] = WB_PLACING_ATLAS - (float)building->columns[WB_COLUMN_STONE];
				if (world->wood_textured)
				{
					wb_render_add_textured(render, WB_TEXTURED_WOOD_BOX, position, slab->rotation, scale, placing);
				}
				else
				{
					wb_render_add(render, WB_MESH_BOX, position, slab->rotation, scale, material_colors[WRECK_MATERIAL_BRICK]);
				}
			}
		}
	}
	// The trees' leaves, riding on their pieces (gone with them, or when
	// the fire reaches them)
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];

		if (!building->used || building_skins[b] >= 0 || show_pieces_only)
		{
			continue;
		}
		for (int i = 0; i < building->leaf_count; i++)
		{
			const wb_leaf_t *leaf = &building->leaves[i];
			const wreck_piece_t *piece = &building->model->pieces[leaf->piece];
			b3Transform transform;
			b3Vec3 place;
			b3Quat turn;
			float position[3];
			float rotation[4];
			const float scale[3] = { leaf->size, leaf->size, leaf->size };

			if (piece->crushed || wb_world_piece_fallen(building->model, leaf->piece) || piece_touched_by_fire(piece))
			{
				continue;
			}
			transform = wreck_model_piece_transform(building->model, leaf->piece);
			place = b3TransformPoint(transform, (b3Vec3){ leaf->offset[0], leaf->offset[1], leaf->offset[2] });
			turn = b3MulQuat(transform.q, (b3Quat){ { leaf->rotation[0], leaf->rotation[1], leaf->rotation[2] }, leaf->rotation[3] });
			position[0] = place.x;
			position[1] = place.y;
			position[2] = place.z;
			rotation[0] = turn.v.x;
			rotation[1] = turn.v.y;
			rotation[2] = turn.v.z;
			rotation[3] = turn.s;
			wb_render_add(render, WB_MESH_BOX, position, rotation, scale, leaf->color);
		}
	}
	// Plaster over the frames (only looks, as the meshes: not with F9)
	if (!show_pieces_only)
	{
		wb_plaster_draw(world, render);
		wb_tiles_draw(world, render);
	}
	for (int i = 0; i < WB_BALLS_MAX; i++)
	{
		const wb_ball_t *ball = &world->balls[i];

		if (ball->used)
		{
			b3Vec3 at = b3Body_GetPosition(ball->body);
			b3Quat turn = b3Body_GetRotation(ball->body);
			const float position[3] = { at.x, at.y, at.z };
			const float rotation[4] = { turn.v.x, turn.v.y, turn.v.z, turn.s };
			const float scale[3] = { ball->radius, ball->radius, ball->radius };

			wb_render_add(render, WB_MESH_SPHERE, position, rotation, scale, ball->explosive ? 0x9a2418 : 0x45474a);
		}
	}
	// The cutting charges, on their pieces: a little block flat on the
	// face (thin along the piece's axis nearest the face's way out)
	for (int i = 0; i < WB_CHARGES_MAX; i++)
	{
		float position[3];
		float rotation[4];
		float normal[3];

		if (wb_world_charge_place(world, i, position, rotation, normal))
		{
			float scale[3] = { 0.09f, 0.09f, 0.09f };
			int thin = 0;

			for (int k = 1; k < 3; k++)
			{
				thin = SDL_fabsf(normal[k]) > SDL_fabsf(normal[thin]) ? k : thin;
			}
			scale[thin] = 0.035f;
			wb_render_add(render, WB_MESH_BOX, position, rotation, scale, 0xd8c890);
		}
	}
	// Where a blast would go (the cross, until there is an interface)
	if (aim_point != NULL)
	{
		const float scale[3] = { 0.06f, 0.06f, 0.06f };

		wb_render_add(render, WB_MESH_SPHERE, aim_point, no_turn, scale, 0xe03020);
	}
}

// The ground brush's ring, as small balls on the ground round a point
static void draw_brush(wb_render_t *render, const wb_world_t *world, const float center[3], float radius)
{
	const float no_turn[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	const float scale[3] = { 0.06f, 0.06f, 0.06f };

	for (int i = 0; i < 40; i++)
	{
		float angle = 2.0f * SDL_PI_F * (float)i / 40.0f;
		float position[3];

		position[0] = center[0] + SDL_cosf(angle) * radius;
		position[2] = center[2] + SDL_sinf(angle) * radius;
		position[1] = wb_world_terrain_height(world, position[0], position[2]) + 0.05f;
		wb_render_add(render, WB_MESH_SPHERE, position, no_turn, scale, 0xf0f2e0);
	}
}

// What burns gives off flames, embers and smoke: from each burning slice,
// somewhere along it
// Milliseconds since a performance counter's reading
static double milliseconds_since(uint64_t start)
{
	return 1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency();
}

static void emit_fire_particles(const wb_world_t *world, wb_particles_t *particles, float seconds)
{
	// (fewer as they fill up, so a house on fire does not starve the rest)
	float holding_back = 1.0f - wb_particles_fullness(particles);

	holding_back *= holding_back;
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wreck_model_t *model = world->buildings[b].model;

		if (!world->buildings[b].used || !model->any_fire)
		{
			continue;
		}
		for (int p = 0; p < model->piece_count; p++)
		{
			const wreck_piece_t *piece = &model->pieces[p];
			bool is_log = piece->shape == WRECK_PIECE_LOG;
			int long_axis = is_log ? 0 : piece->long_axis;
			b3Transform transform;
			b3Vec3 along = { 0.0f, 0.0f, 0.0f };
			float slice_half_length = 0.0f;
			float thickness;

			if (piece->group == WRECK_GONE || piece->crushed)
			{
				continue;
			}
			transform = wreck_model_piece_transform(model, p);
			if (long_axis >= 0)
			{
				b3Vec3 axis = { long_axis == 0 ? 1.0f : 0.0f, long_axis == 1 ? 1.0f : 0.0f, long_axis == 2 ? 1.0f : 0.0f };

				along = b3RotateVector(transform.q, axis);
				slice_half_length = (is_log ? piece->half_length : (&piece->half_extents.x)[long_axis]) / (float)SDL_max(piece->fire_slice_count, 1);
			}
			thickness = is_log ? piece->radius : SDL_min(piece->half_extents.x, SDL_min(piece->half_extents.y, piece->half_extents.z));
			for (int slice = 0; slice < piece->fire_slice_count; slice++)
			{
				const wb_particle_kind_t kinds[3] = { WB_PARTICLE_FLAME, WB_PARTICLE_EMBER, WB_PARTICLE_SMOKE };
				const float rates[3] = { FLAMES_A_SECOND, EMBERS_A_SECOND, SMOKE_A_SECOND };
				float strength;
				b3Vec3 place;

				if (piece->heat[slice] < 1.0f || piece->burnt[slice] >= 1.0f)
				{
					continue;
				}
				// (dying down as it burns away)
				strength = 1.0f - 0.6f * piece->burnt[slice];
				place = wreck_model_fire_slice_place(model, p, slice);
				if (is_log)
				{
					// (a tapered log: as thick as it is at this slice)
					thickness = piece->radius_start + (piece->radius_end - piece->radius_start) * ((float)slice + 0.5f) / (float)SDL_max(piece->fire_slice_count, 1);
				}
				for (int k = 0; k < 3; k++)
				{
					float expected = rates[k] * strength * holding_back * seconds;
					int count = (int)(expected + wb_particles_random(particles));

					for (int i = 0; i < count; i++)
					{
						float offset = (wb_particles_random(particles) * 2.0f - 1.0f) * slice_half_length;
						// (on its outside, not in its middle: a way round
						// it, across its length, up the more the more it
						// lies; a standing trunk burns all round)
						b3Vec3 out = { wb_particles_random(particles) * 2.0f - 1.0f, wb_particles_random(particles) * 2.0f - 1.0f + 1.2f,
							wb_particles_random(particles) * 2.0f - 1.0f };
						float out_length;
						float position[3];

						out = b3Sub(out, b3MulSV(b3Dot(out, along), along));
						out_length = b3Length(out);
						out = out_length > 1e-4f ? b3MulSV(1.0f / out_length, out) : (b3Vec3){ 0.0f, 1.0f, 0.0f };
						position[0] = place.x + along.x * offset + out.x * thickness * 1.15f;
						position[1] = place.y + along.y * offset + out.y * thickness * 1.15f;
						position[2] = place.z + along.z * offset + out.z * thickness * 1.15f;

						wb_particles_emit(particles, kinds[k], position, 0.8f + 1.5f * SDL_min(slice_half_length, 0.4f));
					}
				}
			}
		}
	}
}

// The world's new blasts to their looks, and the pieces shattered since to
// debris (thrown off by the blasts)
static void start_blast_effects(wb_world_t *world, wb_effects_t *effects, wb_debris_t *debris, wb_particles_t *particles)
{
	float blasts[WB_BLASTS_KEPT][4];
	int count = wb_world_take_blasts(world, blasts);

	for (int i = 0; i < count; i++)
	{
		wb_effects_start(effects, blasts[i], blasts[i][3]);
	}
	wb_plaster_blasts(world, (const float (*)[4])blasts, count, debris);
	wb_tiles_blasts(world, (const float (*)[4])blasts, count, debris);
	wb_debris_watch(debris, world, (const float (*)[4])blasts, count, particles);
}

static void update_water(wb_render_t *render, const wb_world_t *world)
{
	const shallow_water_t *water = &world->water;

	wb_render_set_water(render, water->depth, water->floor, world->terrain_heights, water->cells, water->cell_meters, water->origin_x, water->origin_z);
}

static void update_shadow_bounds(wb_render_t *render, const wb_world_t *world)
{
	float center[3];
	float radius;

	building_center(world, center, &radius);
	wb_render_set_shadow_bounds(render, center, SDL_clamp(radius * 1.8f, 10.0f, wb_world_terrain_half_size() * 1.5f));
}

// ---------------------------------------------------------------------------
// Options

static void usage(void)
{
	fprintf(stderr, "wrecking_ball [BUILDING.wreck] [--settings FILE] [--shaders DIR] [--shot FILE.png --frames N --size WxH]\n"
		"              [--camera EX EY EZ TX TY TZ] [--add X Z YAW]... [--throw-at N] [--blast-at N] [--flood-at N] [--pour-at N]\n"
		"              [--bomb-at N] [--water-blast-at N] [--ignite-at N] [--charge-ray EX EY EZ DX DY DZ]... [--detonate-at N]\n"
		"              [--make-module NAME] [--export-module NAME] [--make-shell FILE.wreck] [--shell-everything] [--build-test N] [--trace]\n"
		"              [--play] [--picture-height N]\n");
}

static bool read_options(int argument_count, char **arguments, options_t *options)
{
	SDL_zerop(options);
	options->building_path = "../../data/wrecks/house.wreck";
	options->settings_path = "wrecking_ball.ini";
	options->shader_directory = "build/shaders";
	options->frames = 1;
	options->width = 1280;
	options->height = 720;
	options->throw_frame = -1;
	options->blast_frame = -1;
	options->floor_blast_frame = -1;
	options->flood_frame = -1;
	options->pour_frame = -1;
	options->bomb_frame = -1;
	options->detonate_frame = -1;
	options->water_blast_frame = -1;
	options->ignite_frame = -1;
	options->blast_kilograms = BLAST_KILOGRAMS;
	for (int i = 1; i < argument_count; i++)
	{
		const char *argument = arguments[i];
		bool has_value = i + 1 < argument_count;

		if (strcmp(argument, "--settings") == 0 && has_value)
		{
			options->settings_path = arguments[++i];
		}
		else if (strcmp(argument, "--shaders") == 0 && has_value)
		{
			options->shader_directory = arguments[++i];
		}
		else if (strcmp(argument, "--shot") == 0 && has_value)
		{
			options->shot_path = arguments[++i];
		}
		else if (strcmp(argument, "--frames") == 0 && has_value)
		{
			int frames = atoi(arguments[++i]);

			options->frames = frames > 1 ? frames : 1;
		}
		else if (strcmp(argument, "--size") == 0 && has_value)
		{
			if (sscanf(arguments[++i], "%dx%d", &options->width, &options->height) != 2 || options->width < 16 || options->height < 16)
			{
				usage();
				return false;
			}
		}
		else if (strcmp(argument, "--camera") == 0 && i + 6 < argument_count)
		{
			for (int k = 0; k < 6; k++)
			{
				options->camera[k] = (float)atof(arguments[++i]);
			}
			options->camera_given = true;
		}
		else if (strcmp(argument, "--tree") == 0 && i + 3 < argument_count)
		{
			if (options->tree_count < 8)
			{
				for (int k = 0; k < 3; k++)
				{
					options->trees[options->tree_count][k] = (float)atof(arguments[i + 1 + k]);
				}
				options->tree_count++;
			}
			i += 3;
		}
		else if (strcmp(argument, "--sculpt") == 0 && i + 4 < argument_count)
		{
			if (options->sculpt_count < 8)
			{
				for (int k = 0; k < 4; k++)
				{
					options->sculpts[options->sculpt_count][k] = (float)atof(arguments[i + 1 + k]);
				}
				options->sculpt_count++;
			}
			i += 4;
		}
		else if (strcmp(argument, "--add") == 0 && i + 3 < argument_count)
		{
			if (options->extra_building_count < WB_BUILDINGS_MAX)
			{
				for (int k = 0; k < 3; k++)
				{
					options->extra_buildings[options->extra_building_count][k] = (float)atof(arguments[i + 1 + k]);
				}
				options->extra_building_count++;
			}
			i += 3;
		}
		else if (strcmp(argument, "--floor-blast-at") == 0 && has_value)
		{
			options->floor_blast_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--throw-at") == 0 && has_value)
		{
			options->throw_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--blast-at") == 0 && has_value)
		{
			options->blast_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--kilograms") == 0 && has_value)
		{
			options->blast_kilograms = (float)atof(arguments[++i]);
		}
		else if (strcmp(argument, "--ignite-at") == 0 && has_value)
		{
			options->ignite_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--water-blast-at") == 0 && has_value)
		{
			options->water_blast_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--charge-ray") == 0 && i + 6 < argument_count && options->charge_count < WB_CHARGES_MAX)
		{
			for (int k = 0; k < 6; k++)
			{
				options->charge_rays[options->charge_count][k] = (float)atof(arguments[++i]);
			}
			options->charge_count++;
		}
		else if (strcmp(argument, "--detonate-at") == 0 && has_value)
		{
			options->detonate_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--bomb-at") == 0 && has_value)
		{
			options->bomb_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--make-module") == 0 && has_value)
		{
			options->module_name = arguments[++i];
		}
		else if (strcmp(argument, "--export-module") == 0 && has_value)
		{
			options->export_name = arguments[++i];
		}
		else if (strcmp(argument, "--make-shell") == 0 && has_value)
		{
			options->shell_path = arguments[++i];
		}
		else if (strcmp(argument, "--shell-everything") == 0)
		{
			options->shell_everything = true;
		}
		else if (strcmp(argument, "--build-test") == 0 && has_value)
		{
			options->build_test = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--settings-window") == 0)
		{
			options->show_settings = true;
		}
		else if (strcmp(argument, "--play") == 0)
		{
			options->play = true;
		}
		else if (strcmp(argument, "--picture-height") == 0 && has_value)
		{
			options->picture_height = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--trace") == 0)
		{
			options->trace = true;
		}
		else if (strcmp(argument, "--pour-at") == 0 && has_value)
		{
			options->pour_frame = atoi(arguments[++i]);
		}
		else if (strcmp(argument, "--flood-at") == 0 && has_value)
		{
			options->flood_frame = atoi(arguments[++i]);
		}
		else if (argument[0] != '-')
		{
			options->building_path = argument;
		}
		else
		{
			usage();
			return false;
		}
	}
	return true;
}

static void add_extra_buildings(wb_world_t *world, const options_t *options, const char *path)
{
	for (int i = 0; i < options->extra_building_count; i++)
	{
		wb_world_add_building_apart(world, path, options->extra_buildings[i][0], options->extra_buildings[i][1],
			options->extra_buildings[i][2] * SDL_PI_F / 180.0f);
	}
}

// The fastest moving and fastest turning of the loose pieces, and how high
// the highest is: for tuning the water from the command line
// With --trace, at the end: the links nearest their limits and the most
// bent pieces of each building (from the last support pass)
static void print_stress(const wb_world_t *world)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wreck_model_t *model = world->buildings[b].model;
		int shown[12];
		int shown_count = 0;

		if (!world->buildings[b].used || model == NULL)
		{
			continue;
		}
		SDL_Log("Stress of building %d: %d pieces, %d links, %d overloaded", b, model->piece_count, model->link_count, model->overloaded_count);
		// (the cut pieces, the first 30: shorter than they were whole)
		{
			int listed = 0;

			for (int p = 0; p < model->piece_count && listed < 30; p++)
			{
				const wreck_piece_t *piece = &model->pieces[p];
				const float *half = &piece->half_extents.x;
				b3Transform place;

				if (piece->whole_axis < 0 || piece->whole_axis > 2 || piece->shape == WRECK_PIECE_LOG
					|| half[piece->whole_axis] >= piece->whole_half_length - 0.005f)
				{
					continue;
				}
				place = wreck_model_piece_transform(model, p);
				SDL_Log("  cut: piece %d, %.2f of %.2f m (%.2f x %.2f x %.2f) at %.2f %.2f %.2f", p, (double)(2.0f * half[piece->whole_axis]),
					(double)(2.0f * piece->whole_half_length), (double)(2.0f * half[0]), (double)(2.0f * half[1]), (double)(2.0f * half[2]), (double)place.p.x,
					(double)place.p.y, (double)place.p.z);
				listed++;
			}
		}
		// (the most bent pieces, the first 6)
		{
			int shown[6];
			int shown_count = 0;

			for (int k = 0; k < 6; k++)
			{
				int best = -1;

				for (int p = 0; p < model->piece_count; p++)
				{
					bool taken = false;

					for (int j = 0; j < shown_count; j++)
					{
						taken = taken || shown[j] == p;
					}
					if (!taken && (best < 0 || model->pieces[p].bent > model->pieces[best].bent))
					{
						best = p;
					}
				}
				if (best < 0 || model->pieces[best].bent <= 0.0f)
				{
					break;
				}
				shown[shown_count++] = best;
				{
					b3Transform place = wreck_model_piece_transform(model, best);
					const wreck_piece_t *piece = &model->pieces[best];

					SDL_Log("  bent: piece %d %.2f (%.2f x %.2f x %.2f) at %.2f %.2f %.2f", best, (double)piece->bent, (double)(2.0f * piece->half_extents.x),
						(double)(2.0f * piece->half_extents.y), (double)(2.0f * piece->half_extents.z), (double)place.p.x, (double)place.p.y,
						(double)place.p.z);
				}
			}
		}
		// (the loose pieces, the first 20: where they are)
		{
			int listed = 0;

			for (int p = 0; p < model->piece_count && listed < 20; p++)
			{
				const wreck_piece_t *piece = &model->pieces[p];
				b3Transform place;

				if (piece->group < 0 || piece->group >= WRECK_PIECES_MAX || model->groups[piece->group].anchored)
				{
					continue;
				}
				place = wreck_model_piece_transform(model, p);
				SDL_Log("  loose: piece %d (%.2f x %.2f x %.2f) at %.2f %.2f %.2f", p, (double)(2.0f * piece->half_extents.x),
					(double)(2.0f * piece->half_extents.y), (double)(2.0f * piece->half_extents.z), (double)place.p.x, (double)place.p.y, (double)place.p.z);
				listed++;
			}
		}
		// (the links broken, the first 40 by when)
		{
			int listed = 0;
			int last_frame = -1;

			while (listed < 40)
			{
				int next_frame = 1 << 30;

				for (int l = 0; l < model->link_count; l++)
				{
					if (model->links[l].broken && model->links[l].broken_frame > last_frame)
					{
						next_frame = SDL_min(next_frame, model->links[l].broken_frame);
					}
				}
				if (next_frame == 1 << 30)
				{
					break;
				}
				for (int l = 0; l < model->link_count && listed < 40; l++)
				{
					const wreck_link_t *link = &model->links[l];

					if (link->broken && link->broken_frame == next_frame)
					{
						const wreck_piece_t *a = &model->pieces[link->piece_a];
						const wreck_piece_t *other = link->piece_b >= 0 ? &model->pieces[link->piece_b] : NULL;

						SDL_Log("  broken at frame %d: link %d, %d (%.2f x %.2f x %.2f) to %d (%.2f x %.2f x %.2f), at %.2f %.2f %.2f", next_frame, l,
							link->piece_a, (double)(2.0f * a->half_extents.x), (double)(2.0f * a->half_extents.y), (double)(2.0f * a->half_extents.z),
							link->piece_b, other != NULL ? (double)(2.0f * other->half_extents.x) : 0.0, other != NULL ? (double)(2.0f * other->half_extents.y) : 0.0,
							other != NULL ? (double)(2.0f * other->half_extents.z) : 0.0, (double)link->local_point.x, (double)link->local_point.y,
							(double)link->local_point.z);
						listed++;
					}
				}
				last_frame = next_frame;
			}
		}
		for (int k = 0; k < 12; k++)
		{
			int best = -1;

			for (int l = 0; l < model->link_count; l++)
			{
				bool taken = false;

				for (int j = 0; j < shown_count; j++)
				{
					taken = taken || shown[j] == l;
				}
				if (!taken && !model->links[l].broken && (best < 0 || model->links[l].overload > model->links[best].overload))
				{
					best = l;
				}
			}
			if (best < 0)
			{
				break;
			}
			shown[shown_count++] = best;
			{
				const wreck_link_t *link = &model->links[best];
				const wreck_piece_t *a = &model->pieces[link->piece_a];

				SDL_Log("  link %d: %.2f of its limit, pieces %d (%.2f x %.2f x %.2f at %.2f %.2f %.2f) and %d, pressed %.0f N, pulled %.0f N, "
					"sideways %.0f N, turning %.0f Nm",
					best, (double)link->overload, link->piece_a, (double)(2.0f * a->half_extents.x), (double)(2.0f * a->half_extents.y),
					(double)(2.0f * a->half_extents.z), (double)link->local_point.x, (double)link->local_point.y, (double)link->local_point.z,
					link->piece_b, (double)link->static_compression, (double)link->static_pull, (double)link->static_sideways,
					(double)link->static_moment);
			}
		}
	}
}

static void print_fastest_piece(const wb_world_t *world)
{
	float fastest = 0.0f;
	float fastest_turning = 0.0f;
	float highest = 0.0f;
	int loose = 0;
	int fallen = 0;

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wreck_model_t *model = world->buildings[b].model;

		if (!world->buildings[b].used)
		{
			continue;
		}
		for (int p = 0; p < model->piece_count; p++)
		{
			const wreck_piece_t *piece = &model->pieces[p];
			const wreck_group_t *group;

			if (piece->group == WRECK_GONE)
			{
				fallen++;
				continue;
			}
			if (piece->crushed)
			{
				continue;
			}
			group = &model->groups[piece->group];
			if (group->anchored || !b3Body_IsValid(group->body))
			{
				continue;
			}
			loose++;
			fastest = SDL_max(fastest, b3Length(b3Body_GetLinearVelocity(group->body)));
			fastest_turning = SDL_max(fastest_turning, b3Length(b3Body_GetAngularVelocity(group->body)));
			highest = SDL_max(highest, wreck_model_piece_transform(model, p).p.y);
		}
	}
	printf("frame %4d: %3d loose (%d gone: crushed or off the world), fastest %5.1f m/s, turning %5.1f rad/s, highest %5.1f m\n", world->frame_index, loose,
		fallen, (double)fastest, (double)fastest_turning, (double)highest);
}

// The building's middle, for the scripted ball and blast
static void scripted_events(wb_world_t *world, const options_t *options, const fly_camera_t *camera)
{
	float center[3];
	float radius;

	building_center(world, center, &radius);
	if (world->frame_index == options->throw_frame)
	{
		float direction[3];

		wb_vector_subtract(center, camera->position, direction);
		wb_vector_normalize(direction);
		wb_world_throw_ball(world, camera->position, direction, BALL_SPEED);
	}
	if (world->frame_index == 0)
	{
		for (int c = 0; c < options->charge_count; c++)
		{
			float direction[3] = { options->charge_rays[c][3], options->charge_rays[c][4], options->charge_rays[c][5] };

			wb_vector_normalize(direction);
			if (!wb_world_place_charge(world, options->charge_rays[c], direction))
			{
				printf("charge %d: the ray meets no piece\n", c);
			}
		}
	}
	if (world->frame_index == options->detonate_frame)
	{
		printf("detonated %d charges\n", wb_world_detonate_charges(world));
	}
	if (world->frame_index == options->bomb_frame)
	{
		float direction[3];

		wb_vector_subtract(center, camera->position, direction);
		wb_vector_normalize(direction);
		wb_world_throw_bomb(world, camera->position, direction, BALL_SPEED, options->blast_kilograms);
	}
	if (world->frame_index == options->blast_frame)
	{
		wb_world_blast(world, center, options->blast_kilograms);
	}
	if (world->frame_index == options->floor_blast_frame && world->buildings[0].used)
	{
		// (over the first building's floor, or its lowest piece's foot)
		const wb_building_t *building = &world->buildings[0];
		float point[3] = { center[0], 0.0f, center[2] };

		point[1] = building->floor_count > 0 ? building->floor[0].position[1] + building->floor[0].half_size[1] + 0.5f
			: wb_world_terrain_height(world, center[0], center[2]) + 0.5f;
		wb_world_blast(world, point, options->blast_kilograms);
	}
	if (options->pour_frame >= 0 && world->frame_index >= options->pour_frame && world->frame_index < options->pour_frame + 2 * WB_WORLD_STEPS_PER_SECOND)
	{
		shallow_water_pour(&world->water, center[0] + radius + 6.0f, center[2], WATER_POUR_RADIUS,
			WATER_POUR_CUBIC_METERS_A_SECOND / (float)WB_WORLD_STEPS_PER_SECOND);
	}
	if (world->frame_index == options->ignite_frame)
	{
		// (at the first piece of wood: its middle)
		const wreck_model_t *model = world->buildings[0].used ? world->buildings[0].model : NULL;

		for (int p = 0; model != NULL && p < model->piece_count; p++)
		{
			if (model->pieces[p].material == WRECK_MATERIAL_WOOD)
			{
				b3Vec3 at = wreck_model_piece_transform(model, p).p;
				const float position[3] = { at.x, at.y, at.z };

				printf("ignite: %d slices caught\n", wb_world_ignite(world, position, IGNITE_RADIUS));
				break;
			}
		}
	}
	if (world->frame_index == options->water_blast_frame)
	{
		const float position[3] = { center[0] + radius + 8.0f, 0.5f, center[2] };

		wb_world_blast(world, position, options->blast_kilograms);
	}
	if (world->frame_index == options->flood_frame)
	{
		shallow_water_fill_to(&world->water, 0.6f);
	}
}

// ---------------------------------------------------------------------------
// Without a window: a picture of a frame

static bool write_shells(const char *wreck_path, bool everything);

static int run_shot(const options_t *options)
{
	wb_world_t *world = SDL_calloc(1, sizeof(*world));
	static wb_effects_t effects_storage;
	wb_effects_t *effects = &effects_storage;
	static wb_particles_t particles_storage;
	wb_particles_t *particles = &particles_storage;
	static wb_debris_t debris_storage;
	wb_debris_t *debris = &debris_storage;
	wb_render_t *render;
	fly_camera_t camera;
	wb_camera_t render_camera;
	bool saved;

	if (world == NULL || !wb_world_create(world, options->settings_path))
	{
		return 1;
	}
	for (int i = 0; i < options->sculpt_count; i++)
	{
		wb_world_sculpt(world, options->sculpts[i][0], options->sculpts[i][1], options->sculpts[i][2], options->sculpts[i][3]);
	}
	if (options->sculpt_count > 0)
	{
		wb_world_terrain_changed(world);
	}
	if (strcmp(options->building_path, "none") != 0)
	{
		wb_world_add_building(world, options->building_path, 0.0f, 0.0f, 0.0f);
		add_extra_buildings(world, options, options->building_path);
	}
	for (int i = 0; i < options->tree_count; i++)
	{
		wb_world_add_tree(world, options->trees[i][0], options->trees[i][1], (uint32_t)options->trees[i][2]);
	}
	static wb_build_t build;
	// A construction made by code: saved to constructions/, put up
	if (options->module_name != NULL && wb_build_create(&build, "wrecking_ball_pieces.ini"))
	{
		if (wb_module_make(&build, world, options->module_name))
		{
			char wreck_path[256];

			wb_build_save(&build, world, options->module_name);
			SDL_snprintf(wreck_path, sizeof(wreck_path), "%s/%s.wreck", WB_CONSTRUCTIONS_FOLDER, options->module_name);
			write_shells(wreck_path, options->shell_everything);
			wb_build_put_up(&build, world);
		}
		printf("%s\n", build.message);
	}
	if (options->build_test > 0 && wb_build_create(&build, "wrecking_ball_pieces.ini"))
	{
		// Four posts in a square, a beam across each pair, planks on top:
		// each aimed at from above, straight down
		const float down[3] = { 0.0f, -1.0f, 0.0f };
		const float posts[4][2] = { { -1.4f, -0.9f }, { 1.4f, -0.9f }, { -1.4f, 0.9f }, { 1.4f, 0.9f } };

		for (int p = 0; p < build.preset_count; p++)
		{
			if (SDL_strstr(build.presets[p].name, "post") != NULL)
			{
				build.selected_preset = p;
			}
		}
		for (int i = 0; i < 4; i++)
		{
			const float eye[3] = { posts[i][0], 10.0f, posts[i][1] };

			wb_build_aim(&build, world, eye, down);
			wb_build_place(&build);
		}
		for (int p = 0; p < build.preset_count; p++)
		{
			if (SDL_strstr(build.presets[p].name, "beam") != NULL)
			{
				build.selected_preset = p;
			}
		}
		for (int i = 0; i < 2; i++)
		{
			const float eye[3] = { 0.02f, 10.0f, i == 0 ? -0.9f : 0.9f };

			wb_build_aim(&build, world, eye, down);
			wb_build_place(&build);
		}
		for (int p = 0; p < build.preset_count; p++)
		{
			if (SDL_strcmp(build.presets[p].name, "plank 2 m") == 0)
			{
				build.selected_preset = p;
			}
		}
		wb_build_turn(&build, 1, 1.0f);
		for (int i = 0; i < 9; i++)
		{
			const float eye[3] = { -1.2f + 0.3f * (float)i, 10.0f, 0.03f };

			wb_build_aim(&build, world, eye, down);
			wb_build_place(&build);
		}
		// (the next one, shown as the ghost)
		{
			const float eye[3] = { 1.6f, 10.0f, 0.3f };
			// (moved by hand: pinned half a meter up, turned upright)
			const float lift[3] = { 0.0f, 0.5f, 0.0f };

			wb_build_aim(&build, world, eye, down);
			wb_build_nudge(&build, lift);
			wb_build_turn(&build, 2, 1.0f);
			wb_build_aim(&build, world, eye, down);
		}
		printf("build test: %d pieces drafted\n", build.draft.count);
		// (5: saved as constructions/build_test.wreck, then inserted again 4 m off)
		if (options->build_test == 5)
		{
			const float beside[3] = { 4.0f, 0.0f, 0.0f };

			wb_build_save(&build, world, "build_test");
			printf("build test: %s\n", build.message);
			wb_build_load(&build, world, WB_CONSTRUCTIONS_FOLDER "/build_test.wreck", true, beside);
			printf("build test: %s, %d selected\n", build.message, build.selected_count);
		}
		// (4: the module of the first post selected)
		if (options->build_test == 4)
		{
			build.hovered = 0;
			wb_build_select_connected(&build, false);
			printf("build test: the first post's module, %d pieces\n", build.selected_count);
		}
		// (3: all of it turned onto its side, then an eighth round the vertical)
		if (options->build_test == 3)
		{
			wb_build_select_all(&build);
			wb_build_turn_selection(&build, 0, 1.0f);
			wb_build_turn_selection(&build, 1, 0.5f);
		}
		if (options->build_test >= 2)
		{
			wb_build_put_up(&build, world);
		}
	}
	render = wb_render_create(NULL, options->width, options->height, options->shader_directory);
	if (render == NULL)
	{
		wb_world_destroy(world);
		SDL_free(world);
		return 1;
	}
	load_plaster_pictures(render, world);
	wb_render_set_terrain(render, world->terrain_heights, WB_TERRAIN_CELLS, WB_TERRAIN_CELL_METERS, -wb_world_terrain_half_size(),
		-wb_world_terrain_half_size());
	update_shadow_bounds(render, world);
	SDL_zero(camera);
	if (options->camera_given)
	{
		camera_look_at(&camera, &options->camera[0], &options->camera[3]);
	}
	else
	{
		camera_frame_building(&camera, world);
	}
	for (int frame = 1; frame < options->frames; frame++)
	{
		scripted_events(world, options, &camera);
		wb_world_step(world);
		start_blast_effects(world, effects, debris, particles);
		wb_effects_update(effects, 1.0f / (float)WB_WORLD_STEPS_PER_SECOND);
		emit_fire_particles(world, particles, 1.0f / (float)WB_WORLD_STEPS_PER_SECOND);
		wb_particles_update(particles, 1.0f / (float)WB_WORLD_STEPS_PER_SECOND);
		wb_debris_update(debris, world, 1.0f / (float)WB_WORLD_STEPS_PER_SECOND);
		wb_plaster_update(world, debris, particles);
		wb_tiles_update(world, debris, particles, 1.0f / (float)WB_WORLD_STEPS_PER_SECOND);
		if (options->trace && world->frame_index % (WB_WORLD_STEPS_PER_SECOND / 2) == 0)
		{
			print_fastest_piece(world);
		}
	}
	if (options->trace)
	{
		print_stress(world);
	}
	update_skins(render, world);
	draw_world(render, world, NULL);
	if (options->build_test == 1)
	{
		wb_build_draw(&build, render);
	}
	wb_effects_draw(effects, render);
	wb_particles_draw(particles, render);
	wb_debris_draw(debris, render);
	update_water(render, world);
	// (the interface too, as it would show)
	{
		static wb_ui_t ui;
		static wb_ui_vertex_t ui_vertices[1024];

		if (wb_ui_create(&ui) && wb_render_set_ui_atlas(render, ui.atlas, ui.atlas_width, ui.atlas_height))
		{
			int ids[TOOLBAR_BUTTONS];
			wb_icon_t icons[TOOLBAR_BUTTONS];
			int count = toolbar_buttons(read_interface(options->settings_path).show_build, ids, icons);

			wb_ui_layout(&ui, options->width, options->height, ids, icons, count);
			wb_render_set_ui(render, ui_vertices, wb_ui_build(&ui, WEAPON_BALL, options->show_settings ? TOOLBAR_SETTINGS : -1, -1.0f, -1.0f, ui_vertices, 1024));
		}
		wb_ui_destroy(&ui);
	}
	if (options->show_settings)
	{
		static wb_nuklear_t nuklear;
		static wb_settings_t settings;

		if (wb_nuklear_create(&nuklear, render, 15.0f * SDL_clamp((float)options->height / 720.0f, 1.0f, 2.5f))
			&& wb_settings_load(&settings, options->settings_path))
		{
			settings.open = true;
			// (two frames: Nuklear lays a tree out open only once it has seen it)
			for (int pass = 0; pass < 2; pass++)
			{
				wb_nuklear_begin_input(&nuklear, 1.0f);
				wb_nuklear_end_input(&nuklear);
				wb_settings_window(&settings, &nuklear.context, wb_world_set_setting, world, (float)options->width, (float)options->height);
				if (pass == 0)
				{
					nk_clear(&nuklear.context);
				}
			}
			wb_nuklear_draw(&nuklear, render);
		}
	}
	camera_to_render(&camera, &render_camera);
	saved = wb_render_end_frame(render, &render_camera, options->shot_path);
	if (saved)
	{
		printf("%s: frame %d, %d links broken\n", options->shot_path, world->frame_index, wb_world_broken_link_count(world));
	}
	wb_render_destroy(render);
	wb_world_destroy(world);
	SDL_free(world);
	return saved ? 0 : 1;
}

// ---------------------------------------------------------------------------
// The window

// The path of one of the buildings next to the first one given
static void numbered_building_path(const char *first_path, int number, char *path, size_t path_size)
{
	const char *slash = strrchr(first_path, '/');
	int directory_length = slash != NULL ? (int)(slash - first_path) + 1 : 0;

	SDL_snprintf(path, path_size, "%.*s%s.wreck", directory_length, first_path, BUILDING_NAMES[number]);
}

// The keys that move the piece in hand while building
static bool is_nudge_key(SDL_Keycode key)
{
	return key == SDLK_UP || key == SDLK_DOWN || key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_PAGEUP || key == SDLK_PAGEDOWN;
}

// A module made, saved (constructions/NAME.wreck) and placed as a building
// with its foot's middle at a point of the ground (so that resetting the
// world reads it again); it becomes the building more are added of
static bool place_module(wb_world_t *world, const char *name, const float point[3], char *building_path, size_t building_path_size)
{
	static wb_build_t module_build;
	static bool made;
	char path[160];

	if (!made)
	{
		made = wb_build_create(&module_build, "wrecking_ball_pieces.ini");
	}
	if (!made || !wb_module_make(&module_build, world, name) || !wb_build_save(&module_build, world, name))
	{
		SDL_Log("Modules: %s", module_build.message);
		return false;
	}
	SDL_snprintf(path, sizeof(path), "%s/%s.wreck", WB_CONSTRUCTIONS_FOLDER, name);
	if (wb_world_add_building_apart(world, path, point[0], point[2], 0.0f) < 0)
	{
		return false;
	}
	SDL_strlcpy(building_path, path, building_path_size);
	return true;
}

// The weapon fired along a direction from the camera: a ball thrown (lifted
// for gravity, so it lands where it points), or the bomb set off where it
// points
static void fire_weapon(wb_world_t *world, const fly_camera_t *camera, const float aim_direction[3], weapon_t weapon)
{
	if (weapon == WEAPON_FIRE)
	{
		float hit[3];

		if (wb_world_cast_ray(world, camera->position, aim_direction, 200.0f, hit))
		{
			wb_world_ignite(world, hit, IGNITE_RADIUS);
		}
		return;
	}
	if (weapon == WEAPON_BALL || weapon == WEAPON_BOMB_BALL)
	{
		float hit[3];
		float throw_direction[3];

		// Lifted by what gravity takes off it on the way, so it
		// lands where the cursor points
		SDL_memcpy(throw_direction, aim_direction, sizeof(throw_direction));
		if (wb_world_cast_ray(world, camera->position, aim_direction, 200.0f, hit))
		{
			float offset[3];
			float flight_seconds;

			wb_vector_subtract(hit, camera->position, offset);
			flight_seconds = wb_vector_length(offset) / BALL_SPEED;
			throw_direction[1] += 0.5f * 9.81f * flight_seconds / BALL_SPEED;
		}
		wb_vector_normalize(throw_direction);
		if (weapon == WEAPON_BOMB_BALL)
		{
			wb_world_throw_bomb(world, camera->position, throw_direction, BALL_SPEED, BLAST_KILOGRAMS);
		}
		else
		{
			wb_world_throw_ball(world, camera->position, throw_direction, BALL_SPEED);
		}
	}
	else
	{
		float hit[3];

		if (wb_world_cast_ray(world, camera->position, aim_direction, 200.0f, hit))
		{
			wb_world_blast(world, hit, BLAST_KILOGRAMS);
		}
	}
}

// The weapons of the simple way to play, down the left
#define PLAY_WEAPONS 5
static const int PLAY_WEAPON_IDS[PLAY_WEAPONS] = { WEAPON_BALL, WEAPON_BOMB_BALL, WEAPON_CHARGE, WEAPON_FIRE, WEAPON_WATER };
static const wb_icon_t PLAY_WEAPON_ICONS[PLAY_WEAPONS] = { WB_ICON_BALL, WB_ICON_BOMB_BALL, WB_ICON_CHARGE, WB_ICON_FIRE, WB_ICON_WATER };
#define PLAY_POUR_SECONDS 0.3f         // what a tap pours
#define PLAY_POUR_CUBIC_METERS_A_SECOND 400.0f

// The simple way's buttons over the window, clear of its notch
static void lay_out_play(const wb_play_t *play, wb_ui_t *ui, SDL_Window *window, int picture_width, int picture_height, float pixels_per_point,
	bool charges_set)
{
	SDL_Rect safe;
	int window_width;
	int window_height;
	float inset = 0.0f;

	SDL_GetWindowSize(window, &window_width, &window_height);
	if (SDL_GetWindowSafeArea(window, &safe))
	{
		inset = (float)SDL_max(safe.x, window_width - safe.x - safe.w) * pixels_per_point;
	}
	wb_play_layout(play, ui, picture_width, picture_height, SDL_max(inset, 0.0f), PLAY_WEAPON_IDS, PLAY_WEAPON_ICONS, PLAY_WEAPONS, charges_set);
}

static int run_window(const options_t *options)
{
	SDL_Window *window;
	wb_render_t *render;
	wb_world_t *world = SDL_calloc(1, sizeof(*world));
	static wb_effects_t effects_storage;
	wb_effects_t *effects = &effects_storage;
	static wb_particles_t particles_storage;
	wb_particles_t *particles = &particles_storage;
	static wb_debris_t debris_storage;
	wb_debris_t *debris = &debris_storage;
	fly_camera_t camera;
	bool running = true;
	bool paused = false;
	bool slow = false;
	weapon_t weapon = WEAPON_BALL;
	bool orbiting = false;
	bool sculpting = false;
	bool terrain_dirty = false;
	float physics_terrain_wait = 0.0f;
	float brush_radius = BRUSH_RADIUS_DEFAULT;
	float pixels_per_point = 1.0f;
	static wb_ui_t ui;
	static wb_ui_vertex_t ui_vertices[1024];
	static wb_nuklear_t nuklear;
	static wb_settings_t settings;
	static wb_build_t build;
	static wb_diagnostics_t diagnostics;
	uint64_t draw_start = 0;
	bool building = false;             // building (the world stands still), or playing
	int draft_building = -1;           // the draft put up in the world while playing
	interface_settings_t interface = read_interface(options->settings_path);
	int toolbar_ids[TOOLBAR_BUTTONS];
	wb_icon_t toolbar_icons[TOOLBAR_BUTTONS];
	int toolbar_count = toolbar_buttons(interface.show_build, toolbar_ids, toolbar_icons);
	bool modules_open = false;         // the buildings window
	char screenshot_path[128] = "";    // F12: the next frame saved there
	bool modules_replace = true;       // a module picked there replaces what is there
	bool interface_ready;
	bool pouring = false;
	float flood_level = 0.0f;
	bool panning = false;
	float grab_point[3] = { 0.0f, 0.0f, 0.0f };     // what the camera turns round or slides by
	float right_drag = 0.0f;                        // how far the mouse went with the right button held (a click if hardly)
	char building_path[512];
	uint64_t last_ticks;
	double step_time_left = 0.0;
	uint64_t title_ticks = 0;
	int frames_counted = 0;

	// Made as big as the desktop leaves room for (not only maximized after:
	// screen recorders take the size a window was made with)
	SDL_Rect usable = { 0, 0, 1280, 720 };
	// The simple way to play: what it asked of the world this frame
	static wb_play_t play;
	bool play_show = options->play;    // the chosen building to be put up (at the start the first)
	bool play_again = false;           // it whole again
	float play_pour_left = 0.0f;       // seconds a tap's water still comes
	float play_pour_point[2] = { 0.0f, 0.0f };
	uint64_t play_log_ticks = 0;

	if (!SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable))
	{
		usable.w = 1280;
		usable.h = 720;
	}
	window = SDL_CreateWindow("WreckingBall", usable.w, usable.h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_MAXIMIZED);
	if (window == NULL || world == NULL)
	{
		SDL_Log("No window: %s", SDL_GetError());
		return 1;
	}
	if (SDL_strcmp(SDL_GetPlatform(), "Android") == 0)
	{
		SDL_SetWindowFullscreen(window, true);
	}
	render = wb_render_create(window, options->width, options->height, options->shader_directory);
	if (render == NULL || !wb_world_create(world, options->settings_path))
	{
		SDL_DestroyWindow(window);
		return 1;
	}
	wb_render_set_most_height(render, options->picture_height);
	wb_play_create(&play);
	load_plaster_pictures(render, world);
	SDL_strlcpy(building_path, options->building_path, sizeof(building_path));
	if (!options->play)
	{
		wb_world_add_building(world, building_path, 0.0f, 0.0f, 0.0f);
		add_extra_buildings(world, options, building_path);
	}
	wb_render_set_terrain(render, world->terrain_heights, WB_TERRAIN_CELLS, WB_TERRAIN_CELL_METERS, -wb_world_terrain_half_size(),
		-wb_world_terrain_half_size());
	update_shadow_bounds(render, world);
	if (!wb_ui_create(&ui) || !wb_render_set_ui_atlas(render, ui.atlas, ui.atlas_width, ui.atlas_height))
	{
		SDL_Log("No interface");
	}
	interface_ready = false;
	if (!options->play)
	{
		int picture_width;
		int picture_height;

		wb_render_size(render, &picture_width, &picture_height);
		interface_ready = wb_nuklear_create(&nuklear, render, 15.0f * SDL_clamp((float)picture_height / 720.0f, 1.0f, 2.5f));
	}
	if (!wb_settings_load(&settings, options->settings_path))
	{
		SDL_Log("No %s to change the numbers of", options->settings_path);
	}
	// (typed text is for the windows alone; it would bring a phone's
	// keyboard up)
	if (!options->play)
	{
		SDL_StartTextInput(window);
	}
	if (!wb_build_create(&build, "wrecking_ball_pieces.ini"))
	{
		SDL_Log("No builder");
	}
	// A construction made by code: saved to constructions/, put up as the
	// draft (the hammer takes it back to be built on)
	else if (options->module_name != NULL)
	{
		if (wb_module_make(&build, world, options->module_name))
		{
			char wreck_path[256];

			wb_build_save(&build, world, options->module_name);
			SDL_snprintf(wreck_path, sizeof(wreck_path), "%s/%s.wreck", WB_CONSTRUCTIONS_FOLDER, options->module_name);
			write_shells(wreck_path, options->shell_everything);
			draft_building = wb_build_put_up(&build, world);
		}
		SDL_Log("%s", build.message);
	}
	SDL_zero(camera);
	if (options->camera_given)
	{
		camera_look_at(&camera, &options->camera[0], &options->camera[3]);
	}
	else
	{
		camera_frame_building(&camera, world);
	}
	last_ticks = SDL_GetTicksNS();
	while (running)
	{
		SDL_Event event;
		uint64_t now_ticks = SDL_GetTicksNS();
		double seconds = (double)(now_ticks - last_ticks) / 1e9;
		const bool *keys = SDL_GetKeyboardState(NULL);
		float forward[3];
		float right[3];
		const float up[3] = { 0.0f, 1.0f, 0.0f };
		float speed;
		float aim_point[3];
		float aim_direction[3];
		float mouse_x;
		float mouse_y;
		bool aiming;
		wb_camera_t render_camera;

		last_ticks = now_ticks;
		seconds = SDL_min(seconds, 0.1);
		camera_forward(&camera, forward);
		// Aimed at the cursor (at the middle while looking round: the
		// cursor is hidden then)
		SDL_GetMouseState(&mouse_x, &mouse_y);
		// (the interface is laid out in the picture's pixels; the mouse
		// comes in the window's points)
		{
			int window_width;
			int window_height;
			int picture_width;
			int picture_height;

			SDL_GetWindowSize(window, &window_width, &window_height);
			wb_render_size(render, &picture_width, &picture_height);
			pixels_per_point = (float)picture_width / (float)SDL_max(window_width, 1);
			if (options->play)
			{
				lay_out_play(&play, &ui, window, picture_width, picture_height, pixels_per_point, wb_world_charge_count(world) > 0);
			}
			else
			{
				wb_ui_layout(&ui, picture_width, picture_height, toolbar_ids, toolbar_icons, toolbar_count);
			}
		}
		if (orbiting || panning)
		{
			SDL_memcpy(aim_direction, forward, sizeof(aim_direction));
		}
		else
		{
			camera_ray_through(&camera, window, mouse_x, mouse_y, aim_direction);
		}
		if (interface_ready)
		{
			wb_nuklear_begin_input(&nuklear, pixels_per_point);
		}
		while (SDL_PollEvent(&event))
		{
			// (what the interface's windows take is not the world's)
			if (interface_ready && wb_nuklear_event(&nuklear, &event))
			{
				continue;
			}
			// The simple way: fingers, its own buttons, nothing of the rest
			if (options->play)
			{
				wb_play_action_t action;
				bool taken = wb_play_event(&play, &ui, window, pixels_per_point, &event, &action);

				if (action == WB_PLAY_BACK || (action == WB_PLAY_PRESS && play.action_id == WB_PLAY_BUTTON_MENU))
				{
					if (play.screen == WB_PLAY_CHOOSING)
					{
						running = false;
					}
					else
					{
						play.screen = WB_PLAY_CHOOSING;
						play_show = true;
					}
				}
				else if (play.screen == WB_PLAY_CHOOSING && action != WB_PLAY_NOTHING)
				{
					if (action == WB_PLAY_TAP || play.action_id == WB_PLAY_BUTTON_START)
					{
						play.screen = WB_PLAY_SMASHING;
					}
					else
					{
						wb_play_choose(&play, play.action_id == WB_PLAY_BUTTON_NEXT ? 1 : -1);
						play_show = true;
					}
					// (the next events meet the new screen's buttons only
					// once they are laid out)
					break;
				}
				else if (action == WB_PLAY_PRESS && play.action_id == WB_PLAY_BUTTON_AGAIN)
				{
					play_again = true;
				}
				else if (action == WB_PLAY_PRESS && play.action_id == WB_PLAY_BUTTON_DETONATE)
				{
					wb_world_detonate_charges(world);
				}
				else if (action == WB_PLAY_PRESS)
				{
					weapon = (weapon_t)play.action_id;
				}
				else if (action == WB_PLAY_TAP)
				{
					camera_ray_through(&camera, window, play.action_x, play.action_y, aim_direction);
					if (weapon == WEAPON_WATER)
					{
						play_pour_left = PLAY_POUR_SECONDS;
						play_pour_point[0] = play.action_x;
						play_pour_point[1] = play.action_y;
					}
					else if (weapon == WEAPON_CHARGE)
					{
						wb_world_place_charge(world, camera.position, aim_direction);
					}
					else
					{
						fire_weapon(world, &camera, aim_direction, weapon);
					}
				}
				if (taken)
				{
					continue;
				}
			}
			if (event.type == SDL_EVENT_QUIT)
			{
				running = false;
			}
			else if ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && (event.button.button == SDL_BUTTON_RIGHT || event.button.button == SDL_BUTTON_MIDDLE))
				&& !orbiting && !panning)
			{
				// Held: the right button turns round what is under the cursor,
				// the middle one (or the right with shift) slides along the
				// ground; the point under the cursor is caught now (or the
				// middle of the scene, over nothing)
				float direction[3];
				bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;

				camera_ray_through(&camera, window, event.button.x, event.button.y, direction);
				if (!wb_world_cast_ray(world, camera.position, direction, 500.0f, grab_point))
				{
					float radius;

					building_center(world, grab_point, &radius);
				}
				right_drag = 0.0f;
				if (event.button.button == SDL_BUTTON_MIDDLE || shift)
				{
					panning = true;
				}
				else
				{
					orbiting = true;
				}
				SDL_SetWindowRelativeMouseMode(window, true);
			}
			else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && (event.button.button == SDL_BUTTON_RIGHT || event.button.button == SDL_BUTTON_MIDDLE))
			{
				// (a right click, not a turn round, while building: the
				// piece in hand let go)
				if (building && orbiting && event.button.button == SDL_BUTTON_RIGHT && right_drag < 4.0f)
				{
					if (build.selected_count > 0)
					{
						wb_build_select_none(&build);
					}
					else
					{
						wb_build_let_go(&build);
					}
				}
				orbiting = false;
				panning = false;
				SDL_SetWindowRelativeMouseMode(window, false);
			}
			else if (event.type == SDL_EVENT_MOUSE_MOTION && orbiting)
			{
				right_drag += SDL_fabsf(event.motion.xrel) + SDL_fabsf(event.motion.yrel);
				camera_orbit(&camera, grab_point, -event.motion.xrel * 0.005f, -event.motion.yrel * 0.005f);
			}
			else if (event.type == SDL_EVENT_MOUSE_MOTION && panning)
			{
				camera_slide(&camera, window, grab_point, event.motion.xrel, event.motion.yrel);
			}
			else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
			{
				// On the interface: a button picked, nothing else
				float pixel_x = event.button.x * pixels_per_point;
				float pixel_y = event.button.y * pixels_per_point;
				int picked = wb_ui_button_at(&ui, pixel_x, pixel_y);

				if (picked == TOOLBAR_DETONATE)
				{
					wb_world_detonate_charges(world);
					continue;
				}
				if (picked == TOOLBAR_MODULES)
				{
					modules_open = !modules_open;
					continue;
				}
				if (picked == TOOLBAR_SETTINGS)
				{
					settings.open = !settings.open;
					continue;
				}
				if (picked == TOOLBAR_BUILD)
				{
					// Building: the draft taken down (the world stands still);
					// playing: put up, its links made where its pieces touch
					building = !building;
					if (building)
					{
						wb_world_remove_building(world, draft_building);
						draft_building = -1;
					}
					else
					{
						draft_building = wb_build_put_up(&build, world);
						update_shadow_bounds(render, world);
					}
					continue;
				}
				if (picked >= 0)
				{
					weapon = (weapon_t)picked;
					continue;
				}
				if (wb_ui_covers(&ui, pixel_x, pixel_y))
				{
					continue;
				}
				// The left button is the tool's alone: fired at once, or
				// water and the ground tools while it is held; while
				// building, a piece put down (with alt: the one under the
				// cursor picked up)
				camera_ray_through(&camera, window, event.button.x, event.button.y, aim_direction);
				if (building)
				{
					wb_build_aim(&build, world, camera.position, aim_direction);
					if ((SDL_GetModState() & SDL_KMOD_ALT) != 0)
					{
						wb_build_pick_hovered(&build);
					}
					else if (!build.holding && (SDL_GetModState() & SDL_KMOD_SHIFT) != 0)
					{
						// (with shift: all that hangs together with it; with
						// ctrl as well, added to the selection)
						wb_build_select_connected(&build, (SDL_GetModState() & SDL_KMOD_CTRL) != 0);
					}
					else if (!build.holding)
					{
						// (the hand empty: the piece under it selected; with
						// ctrl added to the selection or taken out)
						wb_build_select_hovered(&build, (SDL_GetModState() & SDL_KMOD_CTRL) != 0);
					}
					else
					{
						wb_build_place(&build);
					}
				}
				else if (weapon == WEAPON_CHARGE)
				{
					wb_world_place_charge(world, camera.position, aim_direction);
				}
				else if (weapon == WEAPON_WATER)
				{
					pouring = true;
				}
				else if (weapon == WEAPON_RAISE || weapon == WEAPON_LOWER)
				{
					sculpting = true;
				}
				else
				{
					fire_weapon(world, &camera, aim_direction, weapon);
				}
			}
			else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT)
			{
				pouring = false;
				if (sculpting)
				{
					sculpting = false;
					// (the physics and the water told at once when let go)
					wb_world_terrain_changed(world);
					physics_terrain_wait = 0.0f;
				}
			}
			else if (event.type == SDL_EVENT_MOUSE_WHEEL && !orbiting && !panning)
			{
				// Towards the cursor, a part of the way to what it points
				// at (closer, slower), or a meter
				float hit[3];
				float distance = 5.0f;

				if (wb_world_cast_ray(world, camera.position, aim_direction, 200.0f, hit))
				{
					float offset[3];

					wb_vector_subtract(hit, camera.position, offset);
					distance = wb_vector_length(offset);
				}
				for (int k = 0; k < 3; k++)
				{
					camera.position[k] += aim_direction[k] * event.wheel.y * SDL_max(distance * 0.15f, 0.2f);
				}
			}
			else if (event.type == SDL_EVENT_KEY_DOWN && building && is_nudge_key(event.key.key))
			{
				// The piece in hand moved by hand (repeating while held):
				// the arrows along the ground, on the world's axis nearest
				// to where the camera looks and to its right; page up and
				// down vertically; a centimeter, with shift ten
				float step = (event.key.mod & SDL_KMOD_SHIFT) != 0 ? 0.1f : 0.01f;
				float delta[3] = { 0.0f, 0.0f, 0.0f };
				SDL_Keycode key = event.key.key;

				if (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN)
				{
					delta[1] = key == SDLK_PAGEUP ? step : -step;
				}
				else
				{
					int along = SDL_fabsf(forward[0]) > SDL_fabsf(forward[2]) ? 0 : 2;
					float sign = forward[along] >= 0.0f ? 1.0f : -1.0f;

					if (key == SDLK_UP || key == SDLK_DOWN)
					{
						delta[along] = key == SDLK_UP ? sign * step : -sign * step;
					}
					else
					{
						int across = along == 0 ? 2 : 0;
						float camera_right[3];
						float right_sign;

						wb_vector_cross(forward, up, camera_right);
						right_sign = camera_right[across] >= 0.0f ? 1.0f : -1.0f;

						delta[across] = key == SDLK_RIGHT ? right_sign * step : -right_sign * step;
					}
				}
				if (build.selected_count > 0)
				{
					wb_build_move_selection(&build, delta);
				}
				else
				{
					wb_build_nudge(&build, delta);
				}
			}
			else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
			{
				SDL_Keycode key = event.key.key;

				if (key == SDLK_ESCAPE)
				{
					running = false;
				}
				else if (key == SDLK_TAB)
				{
					settings.open = !settings.open;
				}
				else if (key == SDLK_F12)
				{
					// A screenshot of the next frame, named by the time
					// (screenshots/, beside the program)
					SDL_Time now = 0;
					SDL_DateTime local;

					SDL_GetCurrentTime(&now);
					SDL_TimeToDateTime(now, &local, true);
					SDL_CreateDirectory("screenshots");
					SDL_snprintf(screenshot_path, sizeof(screenshot_path), "screenshots/wrecking_ball_%04d%02d%02d_%02d%02d%02d.png", local.year,
						local.month, local.day, local.hour, local.minute, local.second);
				}
				else if (key == SDLK_F3)
				{
					diagnostics.open = !diagnostics.open;
				}
				else if (key == SDLK_F9)
				{
					show_pieces_only = !show_pieces_only;
					wb_render_hide_skins(render, show_pieces_only);
				}
				else if (key == SDLK_F11)
				{
					// Fullscreen on the desktop's own mode, and back
					SDL_SetWindowFullscreen(window, (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0);
				}
				else if (key == SDLK_HOME)
				{
					camera_frame_building(&camera, world);
				}
				else if (key == SDLK_SPACE)
				{
					paused = !paused;
				}
				else if (key == SDLK_T)
				{
					slow = !slow;
				}
				else if (building && key == SDLK_R)
				{
					// Quarter turns: round the vertical; with shift round
					// its length; with alt round its width
					SDL_Keymod mods = SDL_GetModState();

					int axis = (mods & SDL_KMOD_SHIFT) != 0 ? 0 : ((mods & SDL_KMOD_ALT) != 0 ? 2 : 1);

					// (the selection, if any, round the world's axes)
					if (build.selected_count > 0)
					{
						wb_build_turn_selection(&build, axis, 1.0f);
					}
					else
					{
						wb_build_turn(&build, axis, 1.0f);
					}
				}
				else if (building && key == SDLK_A && (SDL_GetModState() & SDL_KMOD_CTRL) != 0)
				{
					wb_build_select_all(&build);
				}
				else if (building && (key == SDLK_RETURN || key == SDLK_KP_ENTER))
				{
					wb_build_place(&build);
				}
				else if (building && (key == SDLK_DELETE || key == SDLK_BACKSPACE))
				{
					if (build.selected_count > 0)
					{
						wb_build_remove_selection(&build);
					}
					else
					{
						wb_build_remove_hovered(&build);
					}
				}
				else if (building && key == SDLK_Z && (SDL_GetModState() & SDL_KMOD_CTRL) != 0)
				{
					if ((SDL_GetModState() & SDL_KMOD_SHIFT) != 0)
					{
						wb_build_redo(&build);
					}
					else
					{
						wb_build_undo(&build);
					}
				}
				else if (building && key == SDLK_Y && (SDL_GetModState() & SDL_KMOD_CTRL) != 0)
				{
					wb_build_redo(&build);
				}
				else if (key == SDLK_R)
				{
					settings.changed = false;
					wb_world_reset_buildings(world);
					wb_effects_clear(effects);
					wb_particles_clear(particles);
					wb_debris_clear(debris);
					// (the draft, put up again as it was drafted)
					if (draft_building >= 0)
					{
						draft_building = wb_build_put_up(&build, world);
					}
				}
				else if (key == SDLK_H)
				{
					// Another building where the cursor points, turned any way
					float hit[3];

					if (wb_world_cast_ray(world, camera.position, aim_direction, 200.0f, hit))
					{
						float yaw = (float)SDL_rand(3600) * SDL_PI_F / 1800.0f;

						if (wb_world_add_building_apart(world, building_path, hit[0], hit[2], yaw) >= 0)
						{
							update_shadow_bounds(render, world);
						}
					}
				}
				else if (key == SDLK_Y)
				{
					// A tree where the cursor points (a new one each time)
					float hit[3];

					if (wb_world_cast_ray(world, camera.position, aim_direction, 200.0f, hit) && wb_world_add_tree(world, hit[0], hit[2], SDL_rand_bits()) >= 0)
					{
						update_shadow_bounds(render, world);
					}
				}
				else if (key == SDLK_DELETE || key == SDLK_C)
				{
					wb_world_clear(world);
					draft_building = -1;
				}
				else if (key == SDLK_1)
				{
					weapon = WEAPON_BALL;
				}
				else if (key == SDLK_2)
				{
					weapon = WEAPON_BOMB;
				}
				else if (key == SDLK_3)
				{
					weapon = WEAPON_WATER;
				}
				else if (key == SDLK_4)
				{
					weapon = WEAPON_BOMB_BALL;
				}
				else if (key == SDLK_5)
				{
					weapon = WEAPON_FIRE;
				}
				else if (key == SDLK_6)
				{
					weapon = WEAPON_CHARGE;
				}
				else if (!building && (key == SDLK_RETURN || key == SDLK_KP_ENTER))
				{
					wb_world_detonate_charges(world);
				}
				else if (key == SDLK_LEFTBRACKET)
				{
					brush_radius = SDL_max(brush_radius / 1.25f, 0.75f);
				}
				else if (key == SDLK_RIGHTBRACKET)
				{
					brush_radius = SDL_min(brush_radius * 1.25f, 15.0f);
				}
				else if (key == SDLK_F)
				{
					flood_level += FLOOD_STEP_METERS;
					shallow_water_fill_to(&world->water, flood_level);
				}
				else if (key == SDLK_G)
				{
					flood_level = 0.0f;
					shallow_water_clear(&world->water);
				}
				else if (key == SDLK_F1 || key == SDLK_F2 || key == SDLK_F4 || key == SDLK_F5)
				{
					// That kind of building, alone in the middle (H then adds
					// more of it; F3 is the diagnostics: the third is F5)
					int kind = key == SDLK_F5 ? 2 : (int)(key - SDLK_F1);

					numbered_building_path(options->building_path, kind, building_path, sizeof(building_path));
					wb_world_clear(world);
					draft_building = -1;
					if (wb_world_add_building(world, building_path, 0.0f, 0.0f, 0.0f) >= 0)
					{
						update_shadow_bounds(render, world);
						camera_frame_building(&camera, world);
					}
				}
			}
		}
		if (interface_ready)
		{
			int picture_width;
			int picture_height;

			wb_nuklear_end_input(&nuklear);
			wb_render_size(render, &picture_width, &picture_height);
			// The buildings window: a module made, saved and placed (alone
			// in the middle, or where the camera looks), or the world cleared
			if (modules_open && !building)
			{
				int picked = wb_module_window(&nuklear.context, (float)picture_height, &modules_replace);

				if (picked == WB_MODULE_WINDOW_CLEAR || (picked >= 0 && modules_replace))
				{
					wb_world_clear(world);
					wb_effects_clear(effects);
					wb_particles_clear(particles);
					wb_debris_clear(debris);
					draft_building = -1;
				}
				if (picked >= 0)
				{
					float place[3] = { 0.0f, 0.0f, 0.0f };

					if (!modules_replace)
					{
						float look_direction[3];

						camera_forward(&camera, look_direction);
						wb_world_cast_ray(world, camera.position, look_direction, 200.0f, place);
					}
					if (place_module(world, wb_module_name(picked), place, building_path, sizeof(building_path)))
					{
						update_shadow_bounds(render, world);
						if (modules_replace)
						{
							camera_frame_building(&camera, world);
						}
					}
				}
			}
			if (wb_settings_window(&settings, &nuklear.context, wb_world_set_setting, world, (float)picture_width, (float)picture_height))
			{
				wb_world_reset_buildings(world);
				wb_effects_clear(effects);
				wb_particles_clear(particles);
				wb_debris_clear(debris);
				if (draft_building >= 0)
				{
					draft_building = wb_build_put_up(&build, world);
				}
			}
			wb_diagnostics_window(&diagnostics, &nuklear.context, world, debris, particles, (float)picture_width, (float)picture_height);
			if (building)
			{
				// (a construction loaded or inserted where the camera
				// looks, else in the middle)
				float look_direction[3];
				float look_point[3] = { 0.0f, 0.0f, 0.0f };

				camera_forward(&camera, look_direction);
				wb_world_cast_ray(world, camera.position, look_direction, 200.0f, look_point);
				wb_build_window(&build, &nuklear.context, (float)picture_height, world, look_point);
			}
		}
		if (options->play)
		{
			float eye[3];
			float target[3];

			if (play_show || play_again)
			{
				wb_effects_clear(effects);
				wb_particles_clear(particles);
				wb_debris_clear(debris);
				shallow_water_clear(&world->water);
				play_pour_left = 0.0f;
			}
			if (play_show)
			{
				const float middle[3] = { 0.0f, 0.0f, 0.0f };
				float center[3];
				float radius;

				wb_world_clear(world);
				if (!place_module(world, wb_play_building_name(play.choice), middle, building_path, sizeof(building_path)))
				{
					SDL_Log("Play: no %s", wb_play_building_name(play.choice));
				}
				update_shadow_bounds(render, world);
				building_center(world, center, &radius);
				wb_play_frame(&play, center, radius);
				// (the making is not time the world went on)
				last_ticks = SDL_GetTicksNS();
			}
			else if (play_again)
			{
				wb_world_reset_buildings(world);
				last_ticks = SDL_GetTicksNS();
			}
			play_show = false;
			play_again = false;
			wb_play_update(&play, (float)seconds);
			wb_play_camera(&play, eye, target);
			camera_look_at(&camera, eye, target);
			// Water, while a finger is held (or for a moment after a tap)
			if (play.screen == WB_PLAY_SMASHING && weapon == WEAPON_WATER)
			{
				bool held = wb_play_held(&play, &play_pour_point[0], &play_pour_point[1]);
				float hit[3];

				camera_ray_through(&camera, window, play_pour_point[0], play_pour_point[1], aim_direction);
				if ((held || play_pour_left > 0.0f) && wb_world_cast_ray(world, camera.position, aim_direction, 200.0f, hit))
				{
					shallow_water_pour(&world->water, hit[0], hit[2], WATER_POUR_RADIUS, PLAY_POUR_CUBIC_METERS_A_SECOND * (float)seconds);
				}
				play_pour_left -= (float)seconds;
			}
		}
		// Moving: level (along the ground, whichever way the camera looks
		// down), Q and E down and up
		camera_forward(&camera, forward);
		forward[1] = 0.0f;
		wb_vector_normalize(forward);
		wb_vector_cross(forward, up, right);
		wb_vector_normalize(right);
		speed = (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT] ? 18.0f : 6.0f) * (float)seconds;
		// (not while ctrl is held for a shortcut, nor while typing in a window)
		if ((SDL_GetModState() & SDL_KMOD_CTRL) != 0 || (interface_ready && nuklear.context.text_edit.active))
		{
			speed = 0.0f;
		}
		if (options->play)
		{
			speed = 0.0f;
		}
		for (int k = 0; k < 3; k++)
		{
			float move = 0.0f;

			move += keys[SDL_SCANCODE_W] ? forward[k] : 0.0f;
			move -= keys[SDL_SCANCODE_S] ? forward[k] : 0.0f;
			move += keys[SDL_SCANCODE_D] ? right[k] : 0.0f;
			move -= keys[SDL_SCANCODE_A] ? right[k] : 0.0f;
			move += keys[SDL_SCANCODE_E] ? up[k] : 0.0f;
			move -= keys[SDL_SCANCODE_Q] ? up[k] : 0.0f;
			camera.position[k] += move * speed;
		}
		// Stepping, at a fixed rate
		// Shaping the ground: drawn at once, told to the physics now and then
		if (sculpting)
		{
			float hit[3];

			if (wb_world_cast_ray(world, camera.position, aim_direction, 200.0f, hit))
			{
				wb_world_sculpt(world, hit[0], hit[2], brush_radius,
					(weapon == WEAPON_RAISE ? 1.0f : -1.0f) * SCULPT_METERS_A_SECOND * (float)seconds);
				terrain_dirty = true;
			}
			physics_terrain_wait += (float)seconds;
			if (physics_terrain_wait >= SCULPT_PHYSICS_SECONDS)
			{
				wb_world_terrain_changed(world);
				physics_terrain_wait = 0.0f;
			}
		}
		if (terrain_dirty)
		{
			wb_render_set_terrain(render, world->terrain_heights, WB_TERRAIN_CELLS, WB_TERRAIN_CELL_METERS, -wb_world_terrain_half_size(),
				-wb_world_terrain_half_size());
			terrain_dirty = false;
		}
		if (pouring && weapon == WEAPON_WATER && !paused)
		{
			float hit[3];

			if (wb_world_cast_ray(world, camera.position, aim_direction, 200.0f, hit))
			{
				shallow_water_pour(&world->water, hit[0], hit[2], WATER_POUR_RADIUS,
					WATER_POUR_CUBIC_METERS_A_SECOND * (float)seconds * (slow ? 0.25f : 1.0f));
			}
		}
		// (the world stands still while building, and while one is chosen)
		if (!paused && !building && !(options->play && play.screen == WB_PLAY_CHOOSING))
		{
			int steps = 0;

			uint64_t timing_start = SDL_GetPerformanceCounter();

			step_time_left += seconds * (slow ? 0.25 : 1.0);
			while (step_time_left >= 1.0 / WB_WORLD_STEPS_PER_SECOND && steps < 4)
			{
				wb_world_step(world);
				step_time_left -= 1.0 / WB_WORLD_STEPS_PER_SECOND;
				steps++;
			}
			if (steps == 4)
			{
				step_time_left = 0.0;
			}
			wb_diagnostics_time(&diagnostics, WB_TIMING_STEPS, milliseconds_since(timing_start));
			timing_start = SDL_GetPerformanceCounter();
			start_blast_effects(world, effects, debris, particles);
			wb_effects_update(effects, (float)seconds * (slow ? 0.25f : 1.0f));
			emit_fire_particles(world, particles, (float)seconds * (slow ? 0.25f : 1.0f));
			wb_particles_update(particles, (float)seconds * (slow ? 0.25f : 1.0f));
			wb_debris_update(debris, world, (float)seconds * (slow ? 0.25f : 1.0f));
			wb_plaster_update(world, debris, particles);
			wb_tiles_update(world, debris, particles, (float)seconds * (slow ? 0.25f : 1.0f));
			wb_diagnostics_time(&diagnostics, WB_TIMING_LOOKS, milliseconds_since(timing_start));
		}
		draw_start = SDL_GetPerformanceCounter();
		// (no cursor to mark under fingers)
		aiming = !options->play && wb_world_cast_ray(world, camera.position, aim_direction, 200.0f, aim_point);
		update_skins(render, world);
		draw_world(render, world, building ? NULL : (aiming ? aim_point : NULL));
		if (building)
		{
			// (the cursor over a window: no ghost)
			if (!orbiting && !panning && !nk_window_is_any_hovered(&nuklear.context)
				&& !wb_ui_covers(&ui, mouse_x * pixels_per_point, mouse_y * pixels_per_point))
			{
				wb_build_aim(&build, world, camera.position, aim_direction);
			}
			else
			{
				build.ghost_shown = false;
				build.hovered = -1;
			}
			wb_build_draw(&build, render);
		}
		else if (aiming && (weapon == WEAPON_RAISE || weapon == WEAPON_LOWER))
		{
			draw_brush(render, world, aim_point, brush_radius);
		}
		wb_render_set_ui(render, ui_vertices,
			wb_ui_build(&ui, building ? TOOLBAR_BUILD : (int)weapon, modules_open ? TOOLBAR_MODULES : (settings.open ? TOOLBAR_SETTINGS : -1),
				options->play ? -1.0f : mouse_x * pixels_per_point, options->play ? -1.0f : mouse_y * pixels_per_point, ui_vertices, 1024));
		if (interface_ready)
		{
			wb_nuklear_draw(&nuklear, render);
		}
		wb_effects_draw(effects, render);
		wb_particles_draw(particles, render);
		wb_debris_draw(debris, render);
		if (!paused || pouring)
		{
			update_water(render, world);
		}
		camera_to_render(&camera, &render_camera);
		if (wb_render_end_frame(render, &render_camera, screenshot_path[0] != '\0' ? screenshot_path : NULL) && screenshot_path[0] != '\0')
		{
			SDL_Log("Screenshot: %s", screenshot_path);
		}
		screenshot_path[0] = '\0';
		wb_diagnostics_time(&diagnostics, WB_TIMING_DRAW, milliseconds_since(draw_start));
		wb_diagnostics_time(&diagnostics, WB_TIMING_FRAME, seconds * 1000.0);
		wb_diagnostics_frame(&diagnostics);
		// The title says how it goes (until there is an interface)
		frames_counted++;
		if (now_ticks - title_ticks >= 500000000ull)
		{
			char title[256];
			const char *name = strrchr(building_path, '/');
			double fps = (double)frames_counted * 1e9 / (double)(now_ticks - title_ticks);

			SDL_snprintf(title, sizeof(title), "WreckingBall - %s (%d charges set) - %s x%d: %d pieces, %d links broken - water %.0f m3 - %.0f fps%s%s",
				WEAPON_NAMES[weapon], wb_world_charge_count(world), name != NULL ? name + 1 : building_path, wb_world_building_count(world),
				wb_world_piece_count(world), wb_world_broken_link_count(world), world->water.total_volume, fps, paused ? " - paused" : "", slow ? " - slow" : "");
			SDL_SetWindowTitle(window, title);
			// (a phone shows no title: how it goes, now and then, in its log)
			if (options->play && now_ticks - play_log_ticks >= 5000000000ull)
			{
				SDL_Log("%s", title);
				play_log_ticks = now_ticks;
			}
			title_ticks = now_ticks;
			frames_counted = 0;
		}
	}
	system_monitor_stop();
	SDL_StopTextInput(window);
	wb_build_destroy(&build);
	if (!options->play)
	{
		wb_nuklear_destroy(&nuklear);
	}
	wb_ui_destroy(&ui);
	wb_render_destroy(render);
	wb_world_destroy(world);
	SDL_free(world);
	SDL_DestroyWindow(window);
	return 0;
}

// A file copied (not onto itself: the same file by another path left be)
static bool copy_file(const char *from, const char *to)
{
	char *from_real = realpath(from, NULL);
	char *to_real = realpath(to, NULL);
	bool same = from_real != NULL && to_real != NULL && strcmp(from_real, to_real) == 0;
	size_t size = 0;
	void *data;
	bool copied;

	free(from_real);
	free(to_real);
	if (same)
	{
		return true;
	}
	data = SDL_LoadFile(from, &size);
	if (data == NULL)
	{
		printf("Cannot read %s to copy it\n", from);
		return false;
	}
	copied = SDL_SaveFile(to, data, size);
	SDL_free(data);
	printf(copied ? "Copied to %s\n" : "Cannot write %s\n", to);
	return copied;
}

// A .wreck's shell written beside it (NAME_shell.pobj; everything: also
// NAME_shell_everything.pobj, nothing left out), with the game's looks
// (data/wreck.ini, from here or from the repository's top)
static bool write_shells(const char *wreck_path, bool everything)
{
	static const char *const game_inis[2] = { "../../data/wreck.ini", "data/wreck.ini" };
	const char *game_ini = NULL;
	char stem[256];
	char path[300];
	char message[300];
	size_t length = strlen(wreck_path);
	bool written;

	for (int i = 0; i < 2 && game_ini == NULL; i++)
	{
		FILE *probe = fopen(game_inis[i], "r");

		if (probe != NULL)
		{
			fclose(probe);
			game_ini = game_inis[i];
		}
	}
	SDL_snprintf(stem, sizeof(stem), "%s", wreck_path);
	if (length > 6 && strcmp(wreck_path + length - 6, ".wreck") == 0 && length - 6 < sizeof(stem))
	{
		stem[length - 6] = '\0';
	}
	SDL_snprintf(path, sizeof(path), "%s_shell.pobj", stem);
	written = wb_shell_write(wreck_path, path, game_ini, false, message, sizeof(message));
	printf("%s\n", message);
	// (the building and its shell into the game's data/ too: its wrecks/
	// and objects/, by its wreck.ini)
	if (written && game_ini != NULL)
	{
		const char *name = strrchr(stem, '/') != NULL ? strrchr(stem, '/') + 1 : stem;
		char data_directory[256];
		char target[400];
		char *slash;

		SDL_snprintf(data_directory, sizeof(data_directory), "%s", game_ini);
		slash = strrchr(data_directory, '/');
		if (slash != NULL)
		{
			*slash = '\0';
		}
		else
		{
			SDL_snprintf(data_directory, sizeof(data_directory), ".");
		}
		SDL_snprintf(target, sizeof(target), "%s/wrecks", data_directory);
		SDL_CreateDirectory(target);
		SDL_snprintf(target, sizeof(target), "%s/wrecks/%s.wreck", data_directory, name);
		written = copy_file(wreck_path, target);
		SDL_snprintf(target, sizeof(target), "%s/objects/%s_shell.pobj", data_directory, name);
		written = copy_file(path, target) && written;
	}
	if (written && everything)
	{
		SDL_snprintf(path, sizeof(path), "%s_shell_everything.pobj", stem);
		written = wb_shell_write(wreck_path, path, game_ini, true, message, sizeof(message));
		printf("%s\n", message);
	}
	return written;
}

// --export-module: a module, its shell and what they need into the game's
// data/ (the world only for its ground: nothing is drawn)
static bool export_module(const options_t *options)
{
	static wb_build_t build;
	wb_world_t *world;
	char wreck_path[256];
	bool made;

	SDL_snprintf(wreck_path, sizeof(wreck_path), "%s/%s.wreck", WB_CONSTRUCTIONS_FOLDER, options->export_name);
	if (SDL_GetPathInfo(wreck_path, NULL))
	{
		printf("%s: there already, taken as it is\n", wreck_path);
		return write_shells(wreck_path, options->shell_everything);
	}
	world = SDL_calloc(1, sizeof(*world));
	if (world == NULL || !wb_world_create(world, options->settings_path) || !wb_build_create(&build, "wrecking_ball_pieces.ini"))
	{
		SDL_free(world);
		return false;
	}
	made = wb_module_make(&build, world, options->export_name) && wb_build_save(&build, world, options->export_name);
	printf("%s\n", build.message);
	return made && write_shells(wreck_path, options->shell_everything);
}

int main(int argument_count, char **arguments)
{
	options_t options;
	int result;

	if (!read_options(argument_count, arguments, &options))
	{
		return 2;
	}
	// A phone: always the simple way, its files out of the APK first
	if (SDL_strcmp(SDL_GetPlatform(), "Android") == 0)
	{
		options.play = true;
		options.picture_height = 900;
		SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
		SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
		if (!wb_files_unpack())
		{
			return 1;
		}
	}
	// A module or a shell written, nothing else done
	if (options.export_name != NULL)
	{
		return export_module(&options) ? 0 : 1;
	}
	if (options.shell_path != NULL)
	{
		return write_shells(options.shell_path, options.shell_everything) ? 0 : 1;
	}
	// (no window for a picture: the GPU still wants the video subsystem)
	if (options.shot_path != NULL)
	{
		SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
	}
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		fprintf(stderr, "wrecking_ball: SDL_Init: %s\n", SDL_GetError());
		return 1;
	}
	result = options.shot_path != NULL ? run_shot(&options) : run_window(&options);
	SDL_Quit();
	return result;
}
