// Where the volumetric clouds are (see clouds.h): a field over a map of the
// sky CLOUD_WEATHER_METERS a side (it repeats, and the wind carries it).
//
// The clouds' places are scattered at random by the cloud settings: how
// many (coverage), how far apart (cloud_tiling_meters), how big
// (cloud_size) and how tall (cloud_towers; flat sheets for an overcast
// sky), and by the painted sky. Each is a soft round patch of the field;
// no cloud has a shape of its own: the shader's noise makes the clouds out
// of the field (clouds_dome.glsl, field_density). Made again when the
// settings or the paint change.

#ifndef CLOUD_WEATHER_H
#define CLOUD_WEATHER_H

#include <stdbool.h>
#include <stdint.h>

#include "cloud_paint.h"
#include "gpu.h"
#include "settings.h"

// The map's side (meters; CLOUD_MAP_METERS in common.glsl is the shaders'.
// The wind's offset wraps at a multiple of it, see
// terrain_renderer_cloud_uniforms). Twice as far as the clouds are seen at
// their farthest (render.cloud_view_kilometers), so that no cloud and its
// copy a map away are in the sky together
#define CLOUD_WEATHER_METERS 50000.0f
// The field's texels a side
#define CLOUD_FIELD_SIZE 2048

typedef struct
{
	// For each patch of the sky how much of a heap there is (r: 0 none .. 1
	// the middle of one) and how high its top (g, of the layer's thickness;
	// it stands on the layer's bottom); how much of a sheet (b; all at one
	// height, the shader's). Filtered and repeating
	SDL_GPUTexture *field_texture;
	int32_t patch_count;
	float made_for[5];          // the settings it was made for
	bool made;
	uint32_t made_revision;     // the painted sky's revision it was made for
	uint64_t made_ticks;
} cloud_weather_t;

// Makes the field again if the cloud settings or the painted sky (paint,
// may be NULL: as the settings say) changed (not more often than a few
// times a second while a slider is dragged or the sky painted);
// rebuilt_out: whether it did (the upload is waiting then). False if
// there is none.
bool cloud_weather_update(cloud_weather_t *weather, const render_settings_t *settings, const cloud_paint_t *paint, bool *rebuilt_out);

void cloud_weather_destroy(cloud_weather_t *weather);

#endif
