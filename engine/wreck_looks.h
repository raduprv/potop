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

#define WRECK_LOOKS_PICTURE_SETS FRAGMENT_PICTURES_SETS // FRAGMENT_PICTURES_PLASTER, FRAGMENT_PICTURES_TILES, (wood, timber: none), FRAGMENT_PICTURES_DETAILS, (none), FRAGMENT_PICTURES_SHINGLES, the plaster's other colours, FRAGMENT_PICTURES_SLATES
#define WRECK_LOOKS_COLORS_MAX 48       // plain colors kept (one small texture each; past it the nearest)
#define WRECK_LOOKS_MATERIALS (WRECK_LOOKS_PICTURE_SETS + WRECK_LOOKS_COLORS_MAX)

typedef struct
{
	SDL_GPUTexture *albedo;
	SDL_GPUTexture *normal;
	SDL_GPUTexture *orm;
} wreck_looks_material_t;

// A building's own mesh on the GPU (wrecks.h: its skin), and its pieces'
// places, a frame's
typedef struct
{
	const wreck_model_t *model;        // the building it is (another in its place: made anew)
	int version;                       // its skin's version uploaded
	SDL_GPUBuffer *vertices;
	SDL_GPUBuffer *indices;
	uint32_t vertex_capacity;
	uint32_t index_capacity;
	SDL_GPUBuffer *poses;              // 8 floats a piece (wreck_skin_poses)
	int material_count;
	// Its triangles as uploaded (wreck_skin_split): each material's of the
	// pieces standing, then each material's of the loose ones (never split:
	// all loose)
	uint32_t standing_counts[WRECK_SKIN_MATERIALS_MAX];
	uint32_t loose_counts[WRECK_SKIN_MATERIALS_MAX];
	SDL_GPUTexture *pictures[WRECK_SKIN_MATERIALS_MAX];
	bool cut_out[WRECK_SKIN_MATERIALS_MAX];   // foliage: cut out by its alpha, both sides lit
	// The plant it is the wreck of (wrecks.h's plant_type, -1: none): what
	// stands drawn as that plant (plant.vert's WRECK_SKIN, plant.frag), its
	// one instance the tree's foot, turn and size
	int plant_type;
	SDL_GPUBuffer *instance;
} wreck_looks_skin_t;

typedef struct
{
	bool created;
	objects_t *objects;                // (its texture cache: the skins' pictures)
	SDL_GPUGraphicsPipeline *pipeline;
	SDL_GPUGraphicsPipeline *skin_pipeline;
	SDL_GPUGraphicsPipeline *skin_shadow_pipeline;
	// What stands of a tree's own mesh, as the plant it was: its wood
	// (culled), its foliage (both sides), its shadow
	SDL_GPUGraphicsPipeline *plant_pipeline;
	SDL_GPUGraphicsPipeline *plant_alpha_pipeline;
	SDL_GPUGraphicsPipeline *plant_shadow_pipeline;
	wreck_looks_skin_t skins[WRECKS_MAX];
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
	int gathered_generation;           // the wrecks' looks_generation they were gathered at (-1: never)
	// Each is drawn between where it was before the last physics step and
	// where it is (wreck_looks.vert): by blend, as the objects' bodies are
	// (the world's, each frame). Some gathered moving in a step
	// (gathered_moving, gathered_step: fragments_step's) are gathered
	// again after the next though nothing changed: they are at rest then
	float blend;
	bool gathered_moving;
	uint32_t gathered_step;
	int colors_before;                 // (plain colors made by then)
} wreck_looks_t;

// The pipeline, the shapes' meshes and the pictures (from the objects'
// texture cache); whether the plaster's and the tiles' pictures are there
// goes into the wrecks' settings (their fragments get them too). False if
// it cannot be drawn (the game goes on without)
bool wreck_looks_create(wreck_looks_t *looks, objects_t *objects, wrecks_t *wrecks);
void wreck_looks_destroy(wreck_looks_t *looks);

// Before the frame's uploads go: this frame's instances gathered and
// uploaded, the buildings' own meshes made or made anew, their pieces'
// places
void wreck_looks_prepare(wreck_looks_t *looks, const wrecks_t *wrecks);
// The buildings' own meshes into the near shadow map's moving layer (the
// rest cast no shadow: the pieces under them do); whether any moved since
// it was last drawn is told to the objects (their moving_shadows) by wrecks.c
void wreck_looks_render_shadow(const wreck_looks_t *looks, SDL_GPURenderPass *pass);
// In the scene's pass (after the objects)
void wreck_looks_draw(wreck_looks_t *looks, SDL_GPURenderPass *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, SDL_GPUTexture *variation_texture);

#endif
