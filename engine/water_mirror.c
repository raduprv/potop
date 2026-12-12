// The big water's mirror. See water_mirror.h.

#include "water_mirror.h"

#include <SDL3/SDL.h>

#include "math3d.h"

// The deep water looked for this far round the eye, a spot every so many
// meters, this often (water at least WATER_MIRROR_LEAST_DEPTH_METERS deep counts)
static const float SEARCH_METERS = 150.0f;
static const float SEARCH_STEP_METERS = 5.0f;
static const float SEARCH_EVERY_SECONDS = 0.25f;
// The water at about the nearest's height (within this) gives the plane's:
// their average
static const float SAME_LEVEL_METERS = 0.2f;
// The plane moves to a new height this fast (a share of the way a second),
// at once when further than SNAP_METERS (another water); with no deep
// water found for this long, there is no plane
static const float FOLLOW_A_SECOND = 4.0f;
static const float SNAP_METERS = 1.0f;
static const float LOST_SECONDS = 1.0f;
// The picture is cut this far under the water's plane, not at it: what
// stands in the water shows down to its waterline in the reflection, with
// no gap where the ripples lift the surface
static const float CUT_UNDER_METERS = 0.05f;
// The eye at least this far over the plane
static const float EYE_OVER_METERS = 0.05f;

// The most spots looked at (a square of them, the search's reach each way)
#define SEARCH_SPOTS_MOST 4096

// Where the plane's water was last found (find_level's spots at its
// height): one mirror, one list
static float level_spots_x[SEARCH_SPOTS_MOST];
static float level_spots_z[SEARCH_SPOTS_MOST];
static int level_spot_count;

// The surface's height of the deep water nearest the eye, the water at
// about that height averaged. False if there is none
static bool find_level(const water_t *water, const terrain_t *terrain, float eye_x, float eye_z, float *level_out)
{
	// (each deep spot's level, kept: looked up once, gone over twice)
	static float levels[SEARCH_SPOTS_MOST];
	static float places_x[SEARCH_SPOTS_MOST];
	static float places_z[SEARCH_SPOTS_MOST];
	int steps = (int)(SEARCH_METERS / SEARCH_STEP_METERS);
	float cell = SDL_max(water->cell_size_meters, 0.01f);
	int level_count = 0;
	float nearest_squared = 1e30f;
	float nearest_level = 0.0f;
	double sum = 0.0;
	int count = 0;

	for (int j = -steps; j <= steps; j++)
	{
		for (int i = -steps; i <= steps; i++)
		{
			// (at a cell's own place: the water's depth is a cell's, the
			// ground's height under it is taken there, not beside it)
			float x = SDL_roundf((eye_x + (float)i * SEARCH_STEP_METERS) / cell) * cell;
			float z = SDL_roundf((eye_z + (float)j * SEARCH_STEP_METERS) / cell) * cell;
			float distance_squared = (x - eye_x) * (x - eye_x) + (z - eye_z) * (z - eye_z);
			float depth = 0.0f;
			float flow_x = 0.0f;
			float flow_z = 0.0f;
			float level;

			if (distance_squared > SEARCH_METERS * SEARCH_METERS || level_count >= SEARCH_SPOTS_MOST
				|| !water_sample(water, x, z, &depth, &flow_x, &flow_z) || depth < WATER_MIRROR_LEAST_DEPTH_METERS)
			{
				continue;
			}
			level = terrain_sample_height_meters(terrain, x, z) + depth;
			places_x[level_count] = x;
			places_z[level_count] = z;
			levels[level_count++] = level;
			if (distance_squared < nearest_squared)
			{
				nearest_squared = distance_squared;
				nearest_level = level;
			}
		}
	}
	if (level_count == 0)
	{
		return false;
	}
	// (and where the plane's own water lies, for water_mirror_seen)
	level_spot_count = 0;
	for (int k = 0; k < level_count; k++)
	{
		if (SDL_fabsf(levels[k] - nearest_level) <= SAME_LEVEL_METERS)
		{
			sum += (double)levels[k];
			count++;
			level_spots_x[level_spot_count] = places_x[k];
			level_spots_z[level_spot_count] = places_z[k];
			level_spot_count++;
		}
	}
	*level_out = count > 0 ? (float)(sum / (double)count) : nearest_level;
	return true;
}

bool water_mirror_level(water_mirror_t *mirror, const water_t *water, const terrain_t *terrain, float eye_x, float eye_z, float frame_seconds,
	float *level_out)
{
	float seconds = SDL_clamp(frame_seconds, 0.0f, 1.0f);

	mirror->look_seconds += seconds;
	mirror->lost_seconds += seconds;
	if (!mirror->level_known || mirror->look_seconds >= SEARCH_EVERY_SECONDS)
	{
		float found = 0.0f;

		mirror->look_seconds = 0.0f;
		if (find_level(water, terrain, eye_x, eye_z, &found))
		{
			mirror->lost_seconds = 0.0f;
			mirror->level_found = found;
			if (!mirror->level_known || SDL_fabsf(found - mirror->level) > SNAP_METERS)
			{
				mirror->level = found;
			}
			mirror->level_known = true;
		}
	}
	if (mirror->level_known && mirror->lost_seconds > LOST_SECONDS)
	{
		mirror->level_known = false;
	}
	if (!mirror->level_known)
	{
		return false;
	}
	mirror->level += (mirror->level_found - mirror->level) * SDL_min(FOLLOW_A_SECOND * seconds, 1.0f);
	*level_out = mirror->level;
	return true;
}

bool water_mirror_seen(const water_mirror_t *mirror, const camera_t *camera)
{
	frustum_t frustum = frustum_from_matrix(camera->view_projection);
	float half = 0.5f * SEARCH_STEP_METERS;

	if (!mirror->level_known)
	{
		return false;
	}
	for (int k = 0; k < level_spot_count; k++)
	{
		vec3_t box_minimum = vec3_make(level_spots_x[k] - half, mirror->level - 0.3f, level_spots_z[k] - half);
		vec3_t box_maximum = vec3_make(level_spots_x[k] + half, mirror->level + 0.3f, level_spots_z[k] + half);

		if (frustum_contains_box(&frustum, box_minimum, box_maximum))
		{
			return true;
		}
	}
	return false;
}

bool water_mirror_camera(const camera_t *camera, float level, camera_t *mirrored_out)
{
	camera_t mirrored = *camera;
	mat4_t reflection = mat4_identity();
	mat4_t flip_y = mat4_identity();
	mat4_t rotation = camera->view;
	mat4_t view_relative;
	mat4_t projection = camera->projection;
	// The water's plane in the mirrored camera's space: its normal (the
	// world's up, turned as the camera turns it) and how far the eye is
	// from it (under it: negative). What is drawn lies where
	// normal . point + offset is positive
	float normal[3];
	float offset;
	float steepest;
	float scale;

	if (camera->underwater || camera->eye_position.y <= level + EYE_OVER_METERS)
	{
		return false;
	}
	// A point mirrored in the plane: its height from the plane turned over
	reflection.m[5] = -1.0f;
	reflection.m[13] = 2.0f * level;
	flip_y.m[5] = -1.0f;
	rotation.m[12] = 0.0f;
	rotation.m[13] = 0.0f;
	rotation.m[14] = 0.0f;
	mirrored.eye_position.y = 2.0f * level - camera->eye_position.y;
	mirrored.view = mat4_multiply(camera->view, reflection);
	// (the same from the mirrored eye: the camera's turning, of a point
	// turned over)
	view_relative = mat4_multiply(rotation, flip_y);
	normal[0] = view_relative.m[4];
	normal[1] = view_relative.m[5];
	normal[2] = view_relative.m[6];
	offset = mirrored.eye_position.y - (level - CUT_UNDER_METERS);
	// How fast the plane's side grows along the view's rays, at most (the
	// corner of the picture that looks most away from the plane): the
	// depth is scaled so that this ray's far end is at the far plane, none
	// past it. No ray leaves the plane: nothing of it is in view
	steepest = SDL_fabsf(normal[0]) / SDL_max(SDL_fabsf(projection.m[0]), 1e-6f) + SDL_fabsf(normal[1]) / SDL_max(SDL_fabsf(projection.m[5]), 1e-6f)
		- normal[2];
	if (steepest <= 1e-4f)
	{
		return false;
	}
	scale = 1.0f / steepest;
	// Left and right swapped (the row that gives x)
	projection.m[0] = -projection.m[0];
	projection.m[4] = -projection.m[4];
	projection.m[8] = -projection.m[8];
	projection.m[12] = -projection.m[12];
	// The depth: 0 at the water's plane, growing away from it (OpenGL's
	// clip space, as the camera's matrices are: -w at the near plane, so
	// twice the plane's side less w; the row that gives w is (0, 0, -1, 0))
	projection.m[2] = 2.0f * scale * normal[0];
	projection.m[6] = 2.0f * scale * normal[1];
	projection.m[10] = 2.0f * scale * normal[2] + 1.0f;
	projection.m[14] = 2.0f * scale * offset;
	mirrored.projection = projection;
	mirrored.view_projection = mat4_multiply(projection, mirrored.view);
	mirrored.view_projection_relative = mat4_multiply(projection, view_relative);
	if (!mat4_inverse(mirrored.view_projection, &mirrored.inverse_view_projection)
		|| !mat4_inverse(mirrored.view_projection_relative, &mirrored.inverse_view_projection_relative))
	{
		return false;
	}
	*mirrored_out = mirrored;
	return true;
}

void water_mirror_destroy(water_mirror_t *mirror)
{
	render_target_destroy(&mirror->target);
	SDL_zerop(mirror);
}
