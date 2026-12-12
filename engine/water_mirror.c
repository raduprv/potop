// The big water's mirror. See water_mirror.h.

#include "water_mirror.h"

#include <SDL3/SDL.h>

#include "math3d.h"

// The plane moves to a new height this fast (a share of the way a second),
// at once when further than SNAP_METERS (another water); with no deep
// water in view for this long, the height is forgotten (the next found is
// taken as it is)
static const float FOLLOW_A_SECOND = 4.0f;
static const float SNAP_METERS = 1.0f;
static const float LOST_SECONDS = 1.0f;
// The picture is cut this far under the water's plane, not at it: what
// stands in the water shows down to its waterline in the reflection, with
// no gap where the ripples lift the surface
static const float CUT_UNDER_METERS = 0.05f;
// The eye at least this far over the plane
static const float EYE_OVER_METERS = 0.05f;

bool water_mirror_level(water_mirror_t *mirror, bool found, float found_level, float frame_seconds, float *level_out)
{
	float seconds = SDL_clamp(frame_seconds, 0.0f, 1.0f);

	mirror->lost_seconds += seconds;
	if (found)
	{
		mirror->lost_seconds = 0.0f;
		mirror->level_found = found_level;
		if (!mirror->level_known || SDL_fabsf(found_level - mirror->level) > SNAP_METERS)
		{
			mirror->level = found_level;
		}
		mirror->level_known = true;
	}
	if (mirror->level_known && mirror->lost_seconds > LOST_SECONDS)
	{
		mirror->level_known = false;
	}
	if (!found || !mirror->level_known)
	{
		return false;
	}
	mirror->level += (mirror->level_found - mirror->level) * SDL_min(FOLLOW_A_SECOND * seconds, 1.0f);
	*level_out = mirror->level;
	return true;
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
