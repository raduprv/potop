// Making props (rocks, stone walls, wells, wooden fences) into the game's
// objects (.pobj): what tools/potop_prop (the command line) and
// tools/prop_editor (the window) share. How they are made is told in
// prop_grow.c.
//
// A prop is made from a recipe (prop_recipe_t): its kind, its seed, its
// textures and the numbers that shape it. Recipes are kept as text
// (prop_recipe_load, prop_recipe_save; prop_plans/ holds them): one line
// per setting, "key = value". A preset (prop_preset) sets the numbers of a
// sort of prop (a boulder, a slab, a dry stone wall, a picket fence...),
// to start from.
//
// Kinds, among them:
//   rock    one stone (or a few: pebbles), carved out of a lump: its own
//           shape, its lumps, flat faces where it split, layers, holes
//   wall    a dry stone wall of stones laid in courses, straight, or round
//           (a well's ring)
//   fence   a wooden fence: posts, rails, pickets
//   haystack  hay raked round its pole, or a small heap of it
// Rocks and walls are textured triplanar (OBJECT_MATERIAL_TRIPLANAR: by the
// model's own axes, one repeat every texture_meters, no texture
// coordinates, no seams), and say by their vertices where their crevices,
// edges and open sky are, for the moss, the lichen and the snow the game
// grows on them (prop.frag). A fence has texture coordinates of its own,
// each piece of wood along the grain, laid out as
// data/props/wood_template.png (prop_wood_template): the side grain in the
// top three quarters (along U, a repeat every texture_meters), four ends'
// rings in the bottom quarter.
//
// Textures: three files under the data directory (color sRGB; normal,
// OpenGL's +Y; arm: R occlusion, G roughness, B metal), named in the recipe
// as the game names them (relative to data/). None named: the style's own,
// made here once (data/props/textures/<style>_color.png...) as stand-ins
// for real ones.

#ifndef PROP_GROW_H
#define PROP_GROW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "object_format.h"

#define PROP_PATH_LENGTH 512
#define PROP_NAME_LENGTH 32

typedef enum
{
	PROP_KIND_ROCK,
	PROP_KIND_WALL,
	PROP_KIND_FENCE,
	PROP_KIND_BARREL,
	PROP_KIND_LEDGE,
	PROP_KIND_TOR,
	PROP_KIND_HAYSTACK,
	PROP_KIND_COUNT
} prop_kind_t;

typedef struct
{
	prop_kind_t kind;
	char preset[PROP_NAME_LENGTH];         // what it started from (only shown)
	uint32_t seed;
	char output[PROP_PATH_LENGTH];         // the .pobj (under the data directory)
	// The textures, as the game names them (relative to data/): color,
	// normal, arm; empty: the style's stand-ins
	char textures[3][PROP_PATH_LENGTH];
	char style[PROP_NAME_LENGTH];          // the stand-ins': granite, sandstone, slate, limestone, wood, old_wood
	// The metal's (a barrel's hoops, a bucket's handle): its textures, its
	// stand-ins' style (rusty_iron, iron)
	char metal_textures[3][PROP_PATH_LENGTH];
	char metal_style[PROP_NAME_LENGTH];
	float texture_meters;                  // one repeat of the textures (meters)
	float moss;                            // how much moss grows on it (0..1)
	float lichen;                          // how much lichen (0..1)
	int resolution;                        // cells along a rock's longest side; a wall's: along a stone (the more, the more triangles)
	float sink;                            // how deep its foot is in the ground (meters)
	int triangles;                         // rock, wall: at most about this many (fewer where it is flat; 0: as carved)
	int far_triangles;                     // carved ones: their last level's (LOD 3) at most, about (0: a fortieth of its own); the two levels before it no fewer
	float detail_mm;                       // rock, wall, ledge, tor: over 0, simplified only as far as this (mm off the carved surface, about); triangles: at most
	int smoothing;                         // carved ones: how many times the surface is smoothed after carving (0..8; 2: as it always was)
	float crease_degrees;                  // carved ones: over 0, edges whose faces turn more than this sharp in the light (their vertices split; 0: all smooth)
	int dual_contouring;                   // carved ones: 1: the surface's vertices where its faces' planes meet (flat faces, sharp edges); 0: surface nets (rounded a cell's worth)

	// rock
	float length;                          // its size (meters): along X, up, along Z
	float height;
	float width;
	float boxiness;                        // 0 round .. 1 a block
	float lumps;                           // how lumpy (of its smallest half size)
	float lump_size;                       // how big the lumps (meters)
	float grain;                           // the small roughness (0..1)
	int facets;                            // flat faces where it split
	float facet_depth;                     // how deep they cut (0..1)
	float flat_bottom;                     // its foot cut flat (0: not .. 1: half of it)
	float layers;                          // layered stone: grooves between the layers (0..1)
	float layer_spacing;                   // meters
	float layer_tilt;                      // degrees
	int holes;                             // holes through it (and pits)
	float hole_size;                       // their radius, of its smallest half size
	int stones;                            // 1; more: a heap of pebbles that many, each of the size above or smaller
	float spread;                          // the heap's radius (meters)

	// wall
	float wall_length;                     // meters (a ring: ignored)
	float wall_height;
	float wall_thickness;                  // at its foot
	float stone_size;                      // a stone's length (meters)
	float ring_radius;                     // a ring (a well) this wide, its middle's; 0: a straight wall
	float ruin;                            // 0: whole .. 1: stones gone from its top
	float batter;                          // how much narrower at its top (0..0.6)

	// fence
	float fence_length;
	float fence_height;
	float post_spacing;
	float post_thickness;
	int rails;
	float rail_height;                     // a rail's board: its height, its thickness
	float rail_depth;
	float picket_spacing;                  // 0: no pickets
	float picket_width;
	float picket_point;                    // how far the pickets' tops are pointed (meters)
	float wear;                            // 0: new .. 1: leaning, sagging, gaps (a barrel's: open, staves gone)

	// barrel (a tub, a bucket)
	float barrel_height;
	float barrel_radius;                   // at its middle
	float barrel_end_radius;               // at its ends (smaller: it bulges)
	int staves;
	float stave_thickness;
	int hoops;
	float hoop_width;
	float hoop_thickness;
	int lid;                               // 1: a lid on its top; 0: open (a tub)
	int lying;                             // 1: lying on its side
	int handle;                            // 1: an iron handle over its top (a bucket)

	// haystack: hay raked round a pole (lumps: how uneven; the textures: the
	// hay's, the metal's its poles'; its outside: potop_texture hay_locks)
	float hay_radius;                      // where it is widest (meters)
	float hay_height;                      // without its pole
	float hay_narrow;                      // 0: bellied as a bell .. 1: drawn up as a cone from its foot
	float hay_shaggy;                      // how far its locks stand off it, how many tufts (0..3; 1)
	float hay_pole;                        // how far its pole stands out of its top (meters; 0: none)
	int hay_sticks;                        // laid down from its top against the wind
	int hay_props;                         // poles leaned on it

	// ledge: a sandstone outcrop of beds (its size: length, height, width
	// above; layer_tilt: the beds' dip, toward a random side; lumps, lump_size: its faces'
	// roughness; grain)
	int beds;                              // beds of rock, bottom to top
	float bed_variety;                     // 0: all as thick .. 1: very different
	float bed_steps;                       // how far a bed steps in or out from the one below (meters)
	float undercut;                        // how deep the soft beds are hollowed (meters)
	float rounding;                        // the beds' edges worn round (0..1)
	float wander;                          // how far its outline wanders (meters)
	int joints;                            // vertical cracks through it
	float joint_width;                     // their width at its top (meters)
	float taper;                           // how much further in at its top than at its foot (meters), toward a summit off its middle: an outcrop on flat ground
	float ragged_top;                      // its top worn down in places (0: flat .. 0.9 of its height)
	int blocks;                            // its outline: this many blocks side by side, turned a little (1..4)
	float overhang;                        // how much further worn back down low than up high (meters): the top over its foot
	float laminae;                         // how many of the hard beds are split in thin plates (0..1)
	int slumps;                            // blocks fallen at its foot (a third big, the rest rubble)
	int break_faces;                       // 0; 1: its +Z side a joint's face; 2: both long sides (to stand two face to face: a passage)
	float break_flatness;                  // those faces: 0 worn as the rest .. 1 flat

	// tor: a granite mass cut by joints, the blocks that stand of it (its
	// size: length, height, width above; grain: its edges' fine wandering;
	// slab_thin, slab_thick: the sheets' thickness at its top and its foot;
	// shrink, irregular: its shape; bevel: the blocks' edges round)
	int stacks;                            // stacks side by side (1..4)
	float slab_thin;                       // a slab's thickness: from (meters)
	float slab_thick;                      // to (meters; thinner up high)
	float shrink;                          // a stack: its full height out to this share of it, lower out to its edge (tor: 1 steep .. 0.3 a dome)
	float irregular;                       // its shape lumpy, its columns higher or lower (0..1)
	float bevel;                           // every edge worn round by so much (meters): sharp .. pillows
	int cap_stones;                        // angular stones on top
	float profile;                         // the slabs' sides: bulging here, undercut there (0: straight up .. 1: a third of a slab deep)
	float chips;                           // chips off the slabs' edges: about how many a meter and a half of edge (0..4)
	float chip_size;                       // a chip's, at most (meters)
	float cracks;                          // tor: how many of the blocks' faces in the open have a crack (0..1)
	float crack_width;                     // their mouths' (meters)
	float crack_depth;                     // how far in (meters)
	float juts;                            // (no longer used: recipes that have it still read)
	float block_turn;                      // each slab turned from the one below by up to this (degrees)
	float joint_spacing;                   // the upright joints: about this far apart (meters)
	float joint_angle;                     // their two sets: off square by up to this (degrees)
	float joint_wave;                      // the joints wandering off flat (0..1)
	float joint_continuity;                // how many upright joints go through a sheet (the rest: blocks two cells or more)
	float erosion;                         // the blocks worn back from their bare faces (0..1; more up high)
	float open_joints;                     // how many joints between blocks are open (0..1)
	float sheet_wave;                      // the sheets' joints wavy, now and then stepped up or down (0..1)
	int geology;                           // 0: its shape from length, width, shrink; 1: grown as a tor grows (rotted under a hill, washed out)
	float overburden;                      // by geology: how much rock was once over its top (meters)
	float dome;                            // by geology: the hill domed over it (0: flat .. 1)
	float face_lumps;                      // the blocks' faces in the open lumpy (0: flat .. 1: by 15 cm)
	int shape_only;                        // 1: only its shape, a lump, no joints (cracks over 0: one crack right across it);
	                                       // 2: weathered on voxels; 3: the same with no cracks; 4: a pile of blocks;
	                                       // 5: a boulder split along joints (a slab lying, a pillar standing; the slab_ keys);
	                                       // 6: columns of basalt; 7: a hoodoo; 8: a natural arch; 9: a mushroom rock (a split boulder worn to a neck); 10: a butte;
	                                       // 11: stones balanced on a split boulder (its own body again, tipped)
	                                       // (6 to 11 on trial, their own numbers in the code)
	// A boulder split along joints (shape_only 5); shares are of its least side
	int slab_sides;                        // its sides round it, about (2 either way)
	float slab_inset;                      // each side drawn in from its outline by up to this share (0..0.5)
	float slab_round;                      // its edges round by about this share (standing ones: 0.6 of it)
	float slab_wedge;                      // its top off parallel to its bottom by up to this (degrees)
	float slab_bulge;                      // its faces bulged out by up to this share (8 cm at most)
	float slab_knobs;                      // knobs on its faces, out only, up to this share (3 cm at most)
	int slab_chips;                        // chips off its edges and corners, at most (half of it at least)
	float slab_chip_depth;                 // each chip in by about this share (15 cm at most)
	float slab_head_slant;                 // standing: its head split off by a joint this steep, about (degrees off flat)
	float slab_head_points;                // standing: the share with two such joints, a blunt point
	float slab_lean;                       // its sides lean off upright by up to this (degrees; less the taller it is for its size)
	int slab_weather;                      // weathering steps on voxels: its edges and corners worn round a little more each
	// A hoodoo's cap rock (shape_only 7)
	float hoodoo_cap_thick;                // its thickness, about, a share of the hoodoo's height
	float hoodoo_cap_round;                // 0: a flat slab, its sides upright .. 1: a rounded boulder
	float hoodoo_cap_width;                // its radius, about, a share of the pillar's at its foot
	float hoodoo_cap_tilt;                 // tilted by up to this (degrees)
	float crack_tilt;                      // that crack: tilted from flat by this (degrees; 90: upright)
	float crack_width_least;               // its width where narrowest (meters; crack_width: where widest), changing slowly along it

	int variants;                          // made with the next seeds too, as name_1.pobj .. name_N.pobj (potop_prop --all)
} prop_recipe_t;

#define PROP_MAX_MATERIALS 4

// One of the mesh's materials: its indices are a range of the mesh's, its
// own first, then its levels of detail's (OBJECT_MATERIAL_LOD_MESHES)
typedef struct
{
	char name[PROP_NAME_LENGTH];
	bool triplanar;                        // its vertices' tangents are the weathering (object_format.h)
	bool weathered;                        // moss, lichen, snow on it (prop.frag)
	bool lit_by_normals;                   // cut out: its normals light it, its back as its front (hay's locks)
	bool cut_out;                          // holes where its color's alpha is low, seen from both sides (never solid)
	bool collision_only;                   // never drawn
	bool passable;                         // drawn, not in the way
	float texture_meters;                  // triplanar: one repeat (meters)
	char textures[3][PROP_PATH_LENGTH];    // the files it names (relative to data/); none: its factors alone
	float base_color[3];                   // linear, times its texture (1 with one)
	float metallic;                        // times its arm's (1 with one)
	float roughness;
	size_t first_index;
	size_t own_index_count;
	size_t lod_index_count[3];             // its levels' (0: no levels, all its own)
} prop_material_t;

// The prop's mesh, in memory
typedef struct
{
	object_file_vertex_t *vertices;
	size_t vertex_count;
	size_t vertex_capacity;
	uint32_t *indices;                     // counter clockwise; the materials' one after the other
	size_t index_count;
	size_t index_capacity;
	prop_material_t materials[PROP_MAX_MATERIALS];
	int material_count;
	float lod_errors[3];                   // how far off each level is (meters; the game picks them by it)
	float minimum[3];
	float maximum[3];
	float moss;
	float lichen;
} prop_mesh_t;

// Its triangles at a level of detail (0: its own), all its materials'
size_t prop_mesh_triangles(const prop_mesh_t *mesh, int level);
// Whether it has levels of detail
bool prop_mesh_has_levels(const prop_mesh_t *mesh);

const char *prop_last_error(void);

const char *prop_kind_name(prop_kind_t kind);
int prop_kind_find(const char *name);       // -1: none

void prop_recipe_defaults(prop_recipe_t *recipe);
int prop_preset_count(void);
const char *prop_preset_name(int index);
// A preset's numbers (its kind, its style); the seed, the output and the
// textures stay. False: no such preset
bool prop_preset(prop_recipe_t *recipe, const char *name);
// One setting, by its recipe key (the command line's --set KEY=VALUE)
bool prop_recipe_set(prop_recipe_t *recipe, const char *key, const char *value);
bool prop_recipe_load(prop_recipe_t *recipe, const char *path);
bool prop_recipe_save(const prop_recipe_t *recipe, const char *path);

// The prop's mesh (its textures named: the recipe's, or the style's
// stand-ins, made under the data directory if missing)
bool prop_grow(const prop_recipe_t *recipe, const char *data_directory, prop_mesh_t *mesh_out);
void prop_mesh_free(prop_mesh_t *mesh);
bool prop_write(const char *path, const prop_mesh_t *mesh);

// The style's stand-in textures (made if missing, or always if remake):
// their names (relative to data/) into names_out
bool prop_style_textures(const char *style, const char *data_directory, bool remake, char names_out[3][PROP_PATH_LENGTH]);
// The wood's layout, as a picture to paint over (or to give the one making
// the textures): the side grain's part, the four ends
bool prop_wood_template(const char *path);

#endif
