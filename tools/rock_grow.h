// The rockator's core: rock formations described block by block (a tor's
// stacks of beds cut by joints, slabs lying loose, stones round its foot) in
// a plan (rock_plans/*.rock, a text file) and made into a mesh with its
// levels of detail. No window and no graphics card: tools/potop_rock is its
// command line. Its mesh is the prop generator's (prop_grow.h), so that
// prop_write writes it and prop_sheet draws it.
//
// How: every block is a formula, not a mesh: how far a point is from its
// surface (a convex solid between two beds, cut by planes, its edges
// chamfered, chips struck off). They are drawn into a grid of distances,
// the grid is meshed by dual contouring (each vertex put where the planes
// of the formula itself meet: sharp edges, whatever the grid's step), and
// the mesh simplified by quadrics, on and on, one level after the other.
//
// A plan's lines (# starts a comment; lengths in meters, angles in degrees;
// what follows a line's name comes in any order, each key once):
//
//   moss 0.2                     how much of it the world may grow (0..1); lichen the same
//   texture_meters 2             one repeat of the granite
//   scale 1.4                    the whole of it so much bigger than its lines say (1), its shape the same; the
//                                stone's own skin, grain and crystals stay as big as they are
//   step 0.05                    the grid's (meters; else 0.03): a big one needs a coarser, for the memory
//   triangles A B C D            its levels', at most (300000 100000 30000 10000)
//   stone granite|sandstone|quartzite|limestone|river|wood      its colors (granite)
//   crag NAME                    hard stone broken along its joints, its faces in the same few planes: rock_crag.h has its lines
//   boulder X Y Z [size..]       one rough stone, lying or standing on end: rock_boulder.h has what follows
//   sheet planks|tall_planks     all its boards cut from one sheet of them: rock_planks.h
//   sheet canvas|tarp|striped|striped_blue|olive|nylon     its tents, all from one sheet of cloth, poles and rope: rock_tent.h
//   tent KIND [seed N]           ridge, low_ridge, fly, lean_to, pavilion, long, square, bell, stall, dome, tunnel, army
//   sheet goods                  its things, all from one sheet: rock_goods.h
//   thing KIND [seed N]          bench, log_bench, outhouse, fire_spit, fire_pit, chest, open_chest, crate, long_crate, slatted_crate, open_crate, table, pallet, fire_cauldron
//   sheet household              its baskets, sacks, firewood, all from one sheet: rock_household.h
//   item KIND [seed N]           round_basket, long_basket, sack, tied_sack, open_sack, sack_pile, fire_logs, firewood
//   sheet tires|road             what is left along a road, each from one sheet: rock_roadside.h
//   litter KIND [seed N]         tire, tire_pile_3, tire_pile_5; road_slab, road_slab_line, road_slabs_heaved, road_chunks, road_stretch, road_stretch_line
//   sheet masts                  pylons, telecommunication towers: rock_masts.h
//   mast KIND [seed N]
//   sheet machines               its machines, all from one sheet: rock_machines.h
//   machine KIND [seed N]        drum, red_drum, jerrycan, red_jerrycan, solar_panel, diesel_generator, reactor
//   sheet poles|wattle           all its limbs wrapped in one sheet of skins: rock_poles.h
//   limb, board, nail            wood: rock_wood.h has what follows
//   shape, bone                  bones, and the clay they are modelled in: rock_bone.h
//   part NAME X Z                the boulders and the wood after it are an object of their own, NAME.pobj beside --out, their places
//                                from its middle; X Z: where it lies while it is made, clear of the others (3 m or so).
//                                All a plan's parts share the one set of textures
//   fin NAME                     a body of layered stone standing on edge, holes worn through it (an arch): rock_fin.h has
//                                its lines
//   stack NAME                   a stack of beds; its lines are those that follow, up to the next stack, fin, crag, loose or ring
//     at X Y Z                   its foot's middle
//     turn YAW PITCH ROLL
//     wave 0.13                  how far its beds are from flat
//     jitter 0.1                 how unevenly its blocks stick out
//     seed 11
//     outline X,Z X,Z ...        its corners in order round it, seen from above (either way round)
//     bed THICKNESS [out M] [shift X Z] [round M] [lens 0..1] [joints X X..] [cross Z]     from the bottom up
//                                lens: thinner toward its edge (0.05); out: sticks out (under 0: set back); joints: upright cuts across x; cross: one across z
//   loose X Y Z [turn YAW PITCH ROLL] [size HALF_X HALF_Y HALF_Z] [lens 0..1] [round M] [seed N]
//                                a block lying loose; lens: thinner toward its edge
//   ring COUNT [center X Z] [reach X Z] [spread 0..1] [size LEAST MOST] [flat M] [sink M] [tilt DEGREES] [round M] [seed N]
//                                stones round about, on an ellipse; flat: how high each is, of its size

#ifndef ROCK_GROW_H
#define ROCK_GROW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "prop_grow.h"
#include "rock_bake.h"
#include "rock_fin.h"
#include "rock_crag.h"
#include "rock_boulder.h"
#include "rock_planks.h"
#include "rock_poles.h"
#include "rock_tent.h"
#include "rock_goods.h"
#include "rock_machines.h"
#include "rock_masts.h"
#include "rock_household.h"
#include "rock_roadside.h"
#include "rock_wood.h"
#include "rock_bone.h"

#define ROCK_MAX_JOINTS 4
#define ROCK_MAX_BEDS 24
#define ROCK_MAX_OUTLINE 10
#define ROCK_MAX_STACKS 24
#define ROCK_MAX_LOOSE 128
#define ROCK_MAX_RINGS 8
#define ROCK_MAX_FINS 6
#define ROCK_MAX_BOULDERS 96
#define ROCK_MAX_PARTS 32
#define ROCK_MAX_WOOD 1024
#define ROCK_LEVELS 4                      // its own, then OBJECT_MATERIAL_LOD_MESHES' three

typedef struct
{
	char name[64];
	float at[2];                           // x, z
	float bounds[4];                       // the middles of its things: least and most x, z
} rock_part_t;

typedef struct
{
	float thickness;
	float out;
	float shift[2];                        // x, z
	float rounding;
	int joint_count;
	float joints[ROCK_MAX_JOINTS];
	float lens;                            // thinner toward its edge, bulging (0..1)
	bool crossed;
	float cross_joint;
} rock_bed_t;

typedef struct
{
	char name[32];
	float at[3];
	float turn[3];                         // degrees: yaw, pitch, roll
	float wave;
	float jitter;
	uint32_t seed;
	int outline_count;
	float outline[ROCK_MAX_OUTLINE][2];
	int bed_count;
	rock_bed_t beds[ROCK_MAX_BEDS];
} rock_stack_t;

typedef struct
{
	float at[3];
	float turn[3];
	float size[3];                         // halves
	float lens;
	float rounding;
	uint32_t seed;
} rock_loose_t;

typedef struct
{
	int count;
	float center[2];
	float reach[2];
	float spread;
	float size[2];
	float flat;
	float sink;
	float tilt;
	float rounding;
	uint32_t seed;
} rock_ring_t;

typedef struct
{
	float moss;
	float lichen;
	float texture_meters;
	float scale;
	float step;                            // 0: not said
	float triangles[ROCK_LEVELS];          // the same
	bool with_crag;
	rock_crag_t crag;
	rock_stone_t stone;
	int fin_count;
	rock_fin_t fins[ROCK_MAX_FINS];
	int stack_count;
	rock_stack_t stacks[ROCK_MAX_STACKS];
	int loose_count;
	rock_loose_t loose[ROCK_MAX_LOOSE];
	int ring_count;
	rock_ring_t rings[ROCK_MAX_RINGS];
	int boulder_count;
	rock_boulder_t boulders[ROCK_MAX_BOULDERS];
	bool planks;                           // its boards are cut from a sheet:
	planks_t planks_sheet;
	rock_tent_t tents[ROCK_MAX_TENTS];
	int tent_count;
	rock_thing_t things[ROCK_MAX_THINGS];
	int thing_count;
	rock_machine_t machines[ROCK_MAX_MACHINES];
	int machine_count;
	rock_item_t items[ROCK_MAX_ITEMS];
	int item_count;
	rock_litter_t litter[ROCK_MAX_LITTER];
	int litter_count;
	rock_mast_t masts[ROCK_MAX_MASTS];
	int mast_count;
	int wood_count;
	rock_wood_t wood[ROCK_MAX_WOOD];
	int nail_count;
	float nails[WOOD_MAX_NAILS][3];
	rock_bones_t bones;
	int part_count;
	rock_part_t parts[ROCK_MAX_PARTS];
} rock_plan_t;

typedef struct
{
	float step;                            // the grid's (meters)
	size_t triangles[ROCK_LEVELS];         // at most, each level (0: as meshed, and no levels after it)
	int texture_size;                      // its own textures', baked (0: none, the granite laid on it from the sides)
	bool verbose;                          // says how long each step took (stderr)
} rock_settings_t;

// What came out, to check
typedef struct
{
	int blocks;
	size_t meshed_triangles;               // before it was simplified
	size_t triangles[ROCK_LEVELS];
	float errors[ROCK_LEVELS];             // how far each level is from the formula (meters; all but its worst hundredth)
	int pieces;                            // not touching each other
	int floating;                          // of them, off the ground and on nothing
	size_t open_edges;                     // holes: edges of one triangle, but for its cut off foot
	size_t tangled_edges;                  // edges of more than two
} rock_report_t;

const char *rock_last_error(void);
void rock_settings_defaults(rock_settings_t *settings);
bool rock_plan_load(rock_plan_t *plan, const char *path);
// Which of a plan's parts a place on the ground (the mesh's x, z) is nearest to
int rock_part_at(const rock_plan_t *plan, float x, float z);
// The mesh, its levels in it, and (settings' texture_size not 0) its own
// textures; its material's are the caller's to name (their files, or
// prop_style_textures). prop_mesh_free and rock_textures_free free them
bool rock_grow(const rock_plan_t *plan, const rock_settings_t *settings, prop_mesh_t *mesh_out, rock_textures_t *textures_out, rock_report_t *report);

#endif
