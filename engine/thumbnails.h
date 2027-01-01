// The editor's pictures of the models (its object browser): each model once,
// from a three quarter view, lit. Drawn on the GPU when asked for, read back
// and lit here (objects_update_thumbnails keeps them, a texture a model).

#ifndef THUMBNAILS_H
#define THUMBNAILS_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "object_model.h"

#define THUMBNAIL_PIXELS 128

// Zeroed: nothing made; the first thumbnail_make makes it
typedef struct
{
	bool tried;
	gpu_pipeline_t *pipeline;
	gpu_pipeline_t *plant_pipeline;   // a plant's: its plant data too (thumbnail_plant.vert)
	gpu_texture_t *color_target;
	gpu_texture_t *depth_target;
	gpu_readback_t *download;
} thumbnail_maker_t;

void thumbnail_maker_destroy(thumbnail_maker_t *maker);

// A picture of the model (sRGB RGBA, THUMBNAIL_PIXELS square, alpha 0 or
// 255), its geometry where geometry says (NULL: in its own buffers).
// Outside a frame (it waits for the GPU). False if it could not be made
bool thumbnail_make(thumbnail_maker_t *maker, const object_model_t *model, const object_model_place_t *geometry, uint8_t *rgba_out);

#endif
