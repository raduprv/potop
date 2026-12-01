// What the breakable buildings wear and shed, drawn: their plaster bits,
// roof tiles and the fragments lying about (wrecks.h; side_projects/common's
// plaster.h, roof_tiles.h, fragments.h). None of them are objects: each
// frame they are gathered (wrecks_draw_looks) into one instance buffer, by
// shape and material, and drawn instanced with the common fragment shapes'
// meshes (wreck_looks.vert, lit by object.frag as the objects are). They
// take the shadows; they cast none (the pieces under them do).
//
// The plaster's pictures: data/props/textures/house_plaster_sage_*; the
// tiles': data/textures/terracotta* (tools/potop_texture terracotta
// terracotta). Without them: plain, in their color. A plain fragment (a
// shard of a piece, charred plaster) is drawn in its color too.

#ifndef WRECK_LOOKS_H
#define WRECK_LOOKS_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "fragments.h"
#include "object_model.h"
#include "objects.h"
#include "settings.h"
#include "shadow_map.h"
#include "wrecks.h"

#define WRECK_LOOKS_PICTURE_SETS 2      // FRAGMENT_PICTURES_PLASTER, FRAGMENT_PICTURES_TILES
#define WRECK_LOOKS_COLORS_MAX 48       // plain colors kept (one small texture each; past it the nearest)
#define WRECK_LOOKS_MATERIALS (WRECK_LOOKS_PICTURE_SETS + WRECK_LOOKS_COLORS_MAX)

typedef struct
{
	SDL_GPUTexture *albedo;
	SDL_GPUTexture *normal;
	SDL_GPUTexture *orm;
} wreck_looks_material_t;

typedef struct
{
	bool created;
	SDL_GPUGraphicsPipeline *pipeline;
	SDL_GPUBuffer *vertex_buffers[FRAGMENT_SHAPE_COUNT];
	SDL_GPUBuffer *index_buffers[FRAGMENT_SHAPE_COUNT];
	uint32_t index_counts[FRAGMENT_SHAPE_COUNT];
	wreck_looks_material_t materials[WRECK_LOOKS_MATERIALS];
	uint32_t colors[WRECK_LOOKS_COLORS_MAX];   // the plain ones' (0xRRGGBB), materials after the pictures'
	int color_count;
	// This frame's instances, gathered (16 floats each: place, turn, half
	// sizes, placing), and the order they go up in (by material and shape)
	float *gathered;
	uint16_t *gathered_keys;
	int gathered_count;
	int gathered_capacity;
	float *sorted;
	SDL_GPUBuffer *instance_buffer;
	uint32_t instance_capacity;
	// The draws: first instance and how many, for each material's shape
	uint32_t draw_first[WRECK_LOOKS_MATERIALS][FRAGMENT_SHAPE_COUNT];
	uint32_t draw_count[WRECK_LOOKS_MATERIALS][FRAGMENT_SHAPE_COUNT];
	int instance_count;                // drawn this frame
} wreck_looks_t;

// The pipeline, the shapes' meshes and the pictures (from the objects'
// texture cache); whether the plaster's and the tiles' pictures are there
// goes into the wrecks' settings (their fragments get them too). False if
// it cannot be drawn (the game goes on without)
bool wreck_looks_create(wreck_looks_t *looks, objects_t *objects, wrecks_t *wrecks);
void wreck_looks_destroy(wreck_looks_t *looks);

// Before the frame's uploads go: this frame's instances gathered and
// uploaded
void wreck_looks_prepare(wreck_looks_t *looks, const wrecks_t *wrecks);
// In the scene's pass (after the objects)
void wreck_looks_draw(wreck_looks_t *looks, SDL_GPURenderPass *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, SDL_GPUTexture *variation_texture);

#endif
