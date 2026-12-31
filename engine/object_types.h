// Object types: what can stand on the map, read from data/objects.ini.
//
// A type is a model plus everything the game needs to know about it: how
// big it may be, how far away it is still drawn, whether it casts shadows,
// how it takes part in the physics (see physics.h), and where it grows
// when the map is populated or a brush plants it. Several types may use
// the same model (a small and a big variant of a rock, say).
//
// objects.ini has one section per type, named after the type; a [defaults]
// section sets values for the types that follow it. The keys are explained
// at the top of the file.

#ifndef OBJECT_TYPES_H
#define OBJECT_TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include "light_source.h"
#include "module_file.h"

#define OBJECT_TYPE_NAME_LENGTH 48
#define OBJECT_TYPE_LAMPS_MAX 16       // a breakable building's lamps lit while it stands whole (object_type_t.lamps)
#define OBJECT_TYPE_PATH_LENGTH 128
#define OBJECT_TYPES_MAX 4096
// Types kept at the end for models made while the game runs (objects.h,
// objects_procedural_type: a breakable building's pieces), named
// procedural_NNN, with no model till one is made for them
#define OBJECT_PROCEDURAL_TYPES 3072
#define OBJECT_CATEGORY_NAME_LENGTH 32
#define OBJECT_CATEGORIES_MAX 32
#define OBJECT_MODULES_MAX 32

typedef enum
{
	OBJECT_SHADOW_NONE = 0,        // casts no shadow
	OBJECT_SHADOW_NEAR,            // only in the fine shadow map around the camera's target
	OBJECT_SHADOW_ALL              // in both shadow maps
} object_shadow_t;

#define OBJECT_DEBRIS_MAX 8

// How an object takes part in the physics (see objects.ini)
typedef enum
{
	OBJECT_PHYSICS_NONE = 0,       // only drawn
	OBJECT_PHYSICS_FLOOD,          // no body; the water flattens or destroys it
	OBJECT_PHYSICS_STATIC,         // a body that never moves
	OBJECT_PHYSICS_BODY            // a body that moves (once loose, if anchored)
} object_physics_t;

typedef enum
{
	OBJECT_FLOOD_STAY = 0,
	OBJECT_FLOOD_FLATTEN,
	OBJECT_FLOOD_DESTROY
} object_flood_t;

typedef enum
{
	OBJECT_SHAPE_AUTO = 0,         // capsule for long things, hull otherwise
	OBJECT_SHAPE_SPHERE,
	OBJECT_SHAPE_CAPSULE,
	OBJECT_SHAPE_HULL,
	OBJECT_SHAPE_MESH              // the model's triangles (static bodies only)
} object_shape_t;

// What an object is to those that walk (navigation.h): a wall in the map
// of where they can go, a small thing they go round (a trunk, a boulder),
// or a soft one (a bucket: gone round at a walk, run through); auto: by
// its footprint's longest reach and its mass
// object_type_t.grass_clear_meters: by its physics; never
#define OBJECT_GRASS_CLEAR_AUTO (-1.0f)
#define OBJECT_GRASS_CLEAR_NONE (-2.0f)

typedef enum
{
	OBJECT_NAVIGATION_AUTO,
	OBJECT_NAVIGATION_WALL,
	OBJECT_NAVIGATION_ROUND,
	OBJECT_NAVIGATION_SOFT
} object_navigation_t;

// object_type_t.forced_level: its impostor, even near
enum
{
	OBJECT_FORCED_IMPOSTOR = 5,
};

typedef struct
{
	char name[OBJECT_TYPE_NAME_LENGTH];
	char model_path[OBJECT_TYPE_PATH_LENGTH]; // relative to data/
	int model;                     // index into objects_t.models, -1 if it did not load
	int category;                  // index into object_types_t.categories

	// Looks
	float scale_minimum;           // each placed object gets a random size in this range
	float scale_maximum;
	bool random_yaw;               // turned at random (else facing +Z)
	float yaw_spread_degrees;      // turned at random only this far either way from +Z (0: all the way round)
	float front_degrees;           // where the model's front (door, opening) points: 0 = +Z, 90 = +X
	float draw_distance_meters;    // fades out (dithered) over the last part of this
	float far_shadow_draw_distance_meters; // farther than this it casts no shadow in the far shadow map (0: its draw distance and render.far_shadow_beyond_meters)
	float lod_distance_scale;      // its levels of detail that much farther off (times the settings' objects.lod_distance_scale; 1: as they are)
	// Its levels of detail by distance (lod_meters = 40, 90, 200: the
	// first, second and third come that far from the eye, m, whatever the
	// settings say; fewer given: the rest never come; none, 0: the general
	// rule). Found by eye, an object at a time
	float lod_meters[3];
	// The level it is drawn at however far it is, to compare them (the
	// console's lod): 0 none forced, 1..4 its levels 0..3 (never its
	// impostor), OBJECT_FORCED_IMPOSTOR its impostor
	int forced_level;
	bool no_lod;                   // drawn whole at every distance till its impostor (no_lod = 1: a bush whose coarser levels look poor)
	object_shadow_t shadow;
	float footprint_meters;        // radius nothing else solid may grow in (0 = none)
	// The grass round it (grass_mask.h): how far out from where it meets
	// the ground the blades thin away (meters); OBJECT_GRASS_CLEAR_AUTO: as
	// its physics says (solid things clear it, plants do not),
	// OBJECT_GRASS_CLEAR_NONE: the grass grows through it
	float grass_clear_meters;
	// A building's (its OBJECT_MATERIAL_AGED materials, building.frag): how
	// weathered (0 new .. 1 very old), how much that differs from one to the
	// next (by where it stands), how high the dirt splashes up its walls
	float age;
	float age_random;
	float dirt_meters;
	bool floats;                   // rides the water surface (lily pads)
	// Turning all the time (a windmill's sails): round spin_axis (model
	// space, unit) through its model's origin, spin_rpm turns a minute; its
	// origin spin_pivot (meters, as it stands) from the spot it is placed
	// on (spin = x, y, z, rpm; spin_pivot_meters = x, y, z)
	bool spins;
	float spin_axis[3];
	float spin_rpm;
	float spin_pivot[3];
	bool impostor;                 // far away, drawn as a picture of itself (see impostors.h), if its model is worth one
	// A module (module_format.h: module = NAME, data/modules/NAME.pmod):
	// its index in object_types_t.modules (-1: a plain object). Its model is
	// its first part's (the body), its physics, shadow and impostor that
	// part's flags; the other parts are types of their own, made when it is
	// read (named TYPE.PART, after it in the list), placed with it
	char module_path[OBJECT_TYPE_PATH_LENGTH];
	int module;
	// A module's part (not the body): its module's type (-1: none) and which
	// part it is. Never placed on its own: the editor's lists leave it out
	int module_type;
	int module_part;
	// What it leaves on the ground round it (material_map.h): a cover
	// (needles, leaves, trampled ground), so far round (meters at size 1; 0: none). (shelter, shelter_meters: read
	// and not used any more: how much falls under it comes from the sky's
	// occlusion)
	uint8_t cover_material;        // material_type_t, MATERIAL_NONE (255): none
	float cover_meters;
	float shelter;
	float shelter_meters;
	// In the wind (object.vert; render.wind_strength): how far its top
	// leans (meters at size 1, in a gale), and how much its leaves (the cut
	// out materials) shake (meters)
	float sway_meters;
	float flutter_meters;
	float stiffness;               // how hard the wind must blow before it bends (0..1: plant.vert)
	// Given in its own section (not [defaults]): they win over its model's
	// own (a plant's pobj carries its wind from tools/plant_editor)
	bool sway_own;
	bool flutter_own;
	bool stiffness_own;
	light_source_t light;          // the light it gives (torches, candles): see lights.h

	// Physics
	object_physics_t physics;
	float mass_kilograms;          // at size 1; 0: shape volume times density
	float density_kilograms_per_cubic_meter; // below 1000 it floats
	float anchor_newtons;          // force that tears it loose (0 = loose), at size 1
	bool falls_when_uprooted;      // trees tip over before they drift
	object_shape_t shape;
	bool blocks_water;             // a wall for the water simulation
	object_navigation_t navigation; // what it is to those that walk (auto: by its footprint and mass)
	bool blocks_water_given;       // set in the ini (else it follows physics)
	// Flood (physics = flood)
	object_flood_t flood;
	float flood_speed_meters_per_second;
	float flood_depth_meters;
	float flood_recover_seconds;   // 0: flattened for good
	// Damage: intact -> damaged -> destroyed
	float damage_newtons;          // 0: unbreakable
	// A breakable stand-in (data/wrecks/NAME.wreck, wrecks.h; empty: none):
	// hit hard enough (data/wreck.ini's [plants]), the object goes and the
	// wreck takes its place, as big and turned as it was (a tree from
	// tools/potop_plant --wreck, its own mesh beside it)
	char wreck[OBJECT_TYPE_NAME_LENGTH];
	// Its wreck's lamps (its file's pieces marked ", lamp": wrecks.c fills
	// these), where it gives lamp_light while it stands whole: meters from
	// its foot (ground height plus lift), before its yaw and scale
	float lamps[OBJECT_TYPE_LAMPS_MAX][3];
	int lamp_count;
	light_source_t lamp_light;
	char damaged_model_path[OBJECT_TYPE_PATH_LENGTH];   // empty: none
	char destroyed_model_path[OBJECT_TYPE_PATH_LENGTH];
	int damaged_model;             // index into objects_t.models, -1 if none
	int destroyed_model;
	char debris_names[OBJECT_DEBRIS_MAX][OBJECT_TYPE_NAME_LENGTH];
	int debris_types[OBJECT_DEBRIS_MAX];  // resolved after loading, -1 unknown
	int debris_type_count;
	int debris_count;              // how many pieces it throws out
	// Picked by hand (E on foot, harvest.h): what it gives (items.ini's;
	// empty: nothing), how many at a time, whether it goes (a weed) or how
	// many times it can be picked (a willow's twigs), after how many game
	// hours it can be again (0: never), what it turns into while picked
	char harvest_item[OBJECT_TYPE_NAME_LENGTH];
	int harvest_count_minimum;
	int harvest_count_maximum;
	bool harvest_removes;
	int harvest_times;
	float harvest_regrow_hours;
	char harvest_change_object[OBJECT_TYPE_NAME_LENGTH];
	int harvest_change_type;       // resolved after loading, -1 none

	// Where it grows: number per hectare where everything below allows it
	float spawn_per_hectare;       // when the map is populated (0 = never)
	float brush_per_hectare;       // when planted with the brush (0 = never; unset: as dense as inside its patches)
	uint8_t spawn_soils;           // bit mask of soil_type_t
	float spawn_slope_maximum_degrees;
	float spawn_height_minimum;    // fraction of the map's highest point
	float spawn_height_maximum;
	float spawn_spacing_meters;    // grid the candidates are placed on
	// Patches: a noise field shared by every type naming the same patch
	// (forest, flowers); clustering 0 ignores it, 1 grows only inside the
	// patches; inverted grows outside them (meadows between the forests)
	char spawn_patch[OBJECT_CATEGORY_NAME_LENGTH];
	bool spawn_patch_inverted;
	float spawn_clustering;
	float spawn_patch_meters;      // typical patch size
	// Valleys: -1 avoids them, 1 seeks them; valley_minimum (-1..1) only
	// allows places at least this deep in a valley
	float spawn_valley_preference;
	float spawn_valley_minimum;
	// Water standing on the ground at that moment (only matters when the
	// map is repopulated or planted after it has water)
	float spawn_water_minimum_meters;
	float spawn_water_maximum_meters;
	// Water nearby (water deeper than a hand): water_near only this close to
	// it, likelier the closer (willows, reeds); water_far at least this far
	// (0: either ignored)
	float spawn_water_near_meters;
	float spawn_water_far_meters;
	// Neighbors: only where spawn_near_count objects of that category
	// (placed before it: objects.ini's order) stand within spawn_near_meters,
	// likelier up to that many (ferns under trees); !category only where
	// fewer do (clearings)
	char spawn_near[OBJECT_CATEGORY_NAME_LENGTH];
	bool spawn_near_inverted;
	float spawn_near_meters;
	float spawn_near_count;
	int near_category;             // resolved after loading, -1 none
	// On a shelf up the rock (a patch of soil with rock round it: the
	// sketch maps' shelves, the rock's pockets) this much more likely than
	// on average, whatever its patch and valley say (0: as anywhere else)
	float spawn_shelves;
	// Layers: what grows first keeps its room from what comes after (0 big
	// rocks, 1 trees, 2 bushes, dead wood, small rocks, 3 grass, flowers;
	// -1: by its category, see populate.c)
	int spawn_layer;
	// Its crown's room, meters: no other of its layer's crowns closer than
	// the two together (trees in each other); -1: by its model, for trees
	// and bushes; 0: none
	float spawn_crown_meters;
	// Shade: 1 grows under the trees' crowns (ferns, mushrooms), -1 only out
	// of them (dandelions, sunflowers), 0 either
	float spawn_shade;
	// One of the OBJECT_PROCEDURAL_TYPES (its model made while the game
	// runs): not in the editor's browser, not populated
	bool procedural;
} object_type_t;

typedef struct
{
	object_type_t types[OBJECT_TYPES_MAX];
	int type_count;
	char categories[OBJECT_CATEGORIES_MAX][OBJECT_CATEGORY_NAME_LENGTH];
	int category_count;
	// Values that sections after [defaults] start from
	object_type_t defaults;
	char default_category[OBJECT_CATEGORY_NAME_LENGTH];
	// The modules the types name (module = ), read with them
	module_file_t *modules;
	int module_count;
} object_types_t;

// Reads data/objects.ini. Returns false if the file is missing; types with
// errors are logged and kept with what could be read.
bool object_types_load(object_types_t *types);
void object_types_free(object_types_t *types);

// Index of the type or category with that name, -1 if there is none
int object_types_find(const object_types_t *types, const char *name);
int object_types_find_category(const object_types_t *types, const char *name);

// True if the brush can plant something of the category
bool object_types_category_plantable(const object_types_t *types, int category);

#endif
