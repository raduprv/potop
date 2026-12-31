// Growing plants (see plant_grow.h): a plant, procedurally, into an
// object for the game (.pobj, see engine/object_format.h): trees, bushes, and
// the small things on the ground (grass tufts, rosettes like dandelions,
// ferns, flowers). For the desktop tools (potop_plant, plant_editor): not
// part of the game, never shipped with it.
//
// Trees are grown the way Weber and Penn's "Creation and rendering of
// realistic trees" (1995) does it, simplified: a trunk, branches out of it,
// smaller ones out of those, each a bent tube that tapers; they spiral
// round their parent by the golden angle, lean out from it, droop or reach
// up, and are longest where the crown is widest. On the finest branches go
// leaves, cards cut out by their texture's alpha; or a twig texture (a
// sprig with its leaves) stands in for the finest branches, two crossed
// cards each; or some of each (--twig-share), and leaves along the other
// branches as well (--loose-leaves). Fruit hangs from the finest branches
// or sits on them (--fruit): cherries, nuts, cones, pods, small solids
// (spheres, spindles, pods) wrapped in their picture, or crossed cards; on
// a stalk, in clusters, where in the crown they grow. The small plants are
// cards too: in a star (tufts), lying in a
// ring with stalks and heads (rosettes), arched (ferns), on stems (flowers).
// The same seed grows the same plant; another seed, another of the kind.
// The plant stands on the origin, its foot at 0, in meters, Y up.
//
// The leaves, sprigs, fronds, blades and heads all live in atlases shared
// by every plant of the game: data/textures/conifers, broadleaved (trees,
// bushes) and small_plants (the rest), each a .dds (BC7, a layer for each
// part of the year that looks its own: engine/plant_atlas_file.h) with an
// .ini that lists what is in which cell. A picture's months are pictures
// of their own beside it (twig_m1.png .. twig_m12.png: a month shows its
// own, or the latest one before it round the year), all of one size, cut
// to one box so they lie on one another exactly. A leaf given here that is not in its atlas yet goes in
// the first free cell that fits (square ones, and tall ones for long
// leaves: see the .ini); one that is there already keeps its cell. The
// atlases are made again from the .ini's list each time (so a line taken
// out frees its cell, a source drawn again shows), and written only if
// they changed. The objects name the atlases and the bark rather than
// carry their pixels: the game loads each once for every plant, and again
// when it is written while the game runs (so a plant made again shows at
// once beside the open game).
//

// realpath (POSIX)
#define _XOPEN_SOURCE 700

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#include <stdarg.h>

#include <pthread.h>

#include "bc7enc/bc7enc.h"
#include "plant_atlas_file.h"
#include "mesh_simplify.h"
#include "plant_grow.h"
#include "stb_image.h"
#include "stb_image_write.h"
#include "tool_files.h"

#define PI_F 3.14159265f
#define GOLDEN_ANGLE_DEGREES 137.5f
#define MAX_LEVELS PLANT_MAX_LEVELS
#define PATH_LENGTH PLANT_PATH_LENGTH
#define MAX_SOURCES PLANT_MAX_PICTURES

#define MATERIAL_TRUNK PLANT_MATERIAL_TRUNK
#define MATERIAL_BARK PLANT_MATERIAL_BARK
#define MATERIAL_FOLIAGE PLANT_MATERIAL_FOLIAGE
#define MATERIAL_FRUIT PLANT_MATERIAL_FRUIT
#define MATERIAL_SNOW PLANT_MATERIAL_SNOW
#define MATERIAL_COUNT PLANT_MATERIAL_COUNT

// What went wrong last (plant_last_error); also said on stderr
static char error_text[1024];

static void plant_error(const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	vsnprintf(error_text, sizeof(error_text), format, arguments);
	va_end(arguments);
	fputs(error_text, stderr);
	// Without the line's end, for a window to show
	{
		size_t length = strlen(error_text);

		while (length > 0 && (error_text[length - 1] == '\n' || error_text[length - 1] == '\r'))
		{
			error_text[--length] = '\0';
		}
	}
}

const char *plant_last_error(void)
{
	return error_text;
}

// ---------------------------------------------------------------------------
// The kinds

// How fruit grows, and where in the crown, and its shape (plant_grow.h)
typedef plant_fruit_hang_t fruit_hang_t;
typedef plant_fruit_zone_t fruit_zone_t;
typedef plant_fruit_shape_t fruit_shape_t;
#define FRUIT_DOWN PLANT_FRUIT_DOWN
#define FRUIT_UP PLANT_FRUIT_UP
#define FRUIT_OUT PLANT_FRUIT_OUT
#define FRUIT_OUTER PLANT_FRUIT_OUTER
#define FRUIT_TOP PLANT_FRUIT_TOP
#define FRUIT_ALL PLANT_FRUIT_ALL
#define FRUIT_SPHERE PLANT_FRUIT_SPHERE
#define FRUIT_SPINDLE PLANT_FRUIT_SPINDLE
#define FRUIT_POD PLANT_FRUIT_POD
#define FRUIT_CARD PLANT_FRUIT_CARD
#define FRUIT_BOLL PLANT_FRUIT_BOLL
#define FRUIT_ROD PLANT_FRUIT_ROD

typedef enum
{
	SHAPE_TREE,
	SHAPE_TUFT,
	SHAPE_ROSETTE,
	SHAPE_FERN,
	SHAPE_FLOWER,
	SHAPE_MUSHROOM,
	SHAPE_STUMP,
	SHAPE_LOG,
	SHAPE_CACTUS,
	SHAPE_PALM
} shape_t;

// Dead wood (stumps, logs): still, no leaves, its pictures its fruit
static bool shape_is_dead_wood(shape_t shape)
{
	return shape == SHAPE_STUMP || shape == SHAPE_LOG;
}

// The outline of a tree's crown: how long the trunk's branches are up it
typedef enum
{
	CROWN_ROUND,                        // widest a little above the middle (oak, birch)
	CROWN_CONE,                         // widest at the foot, to a point (spruce, fir)
	CROWN_SPIRE,                        // a cone, fuller: soon wide under its top (an old spruce)
	CROWN_COLUMN,                       // about as wide all the way, rounded at the top (thuja, juniper)
	CROWN_DOME                          // a bare trunk, the crown high and wide (pine)
} crown_t;

typedef struct
{
	const char *name;
	const char *alias;                  // an older name for it
	shape_t shape;
	const char *atlas;
	float height_meters;
	// Trees
	int stems;                          // trunks out of the ground (bushes have several)
	float stem_lean_degrees;            // how far the stems lean out from upright
	// The stems lie out each its own way (stem_lean_degrees from upright),
	// for lean_length of their length, then turn up again (straighten), as
	// the wind's lean does a trunk: a mountain pine's, a creeping shrub's
	bool sprawl;
	int levels;                         // branch levels under the trunk (1..MAX_LEVELS)
	float trunk_radius_ratio;           // the trunk's radius at its foot, of the height
	float taper;                        // a branch's radius at its tip, of its foot's
	float trunk_taper;                  // the trunk's (0: taper)
	float thinnest_radius;              // no branch thinner than this (m; 0: THINNEST_BRANCH_RADIUS)
	float bend;                         // random bend, radians per meter
	float crown_start;                  // the trunk's first branches, as a fraction of its height
	int children[MAX_LEVELS];           // branches out of each one of the level above
	float length_ratio[MAX_LEVELS];     // their length, of their parent's
	float down_degrees[MAX_LEVELS];     // how far they lean out from their parent
	float down_spread_degrees;          // and give or take this much
	float reach[MAX_LEVELS];            // up (+) or down (-) they curve, per meter of their length
	float child_radius_ratio;           // a branch's radius at its foot, of its parent's there
	crown_t crown;
	float child_start;                  // the first branches out of a branch (not the trunk), as a fraction of its length
	int leaves_per_branch;              // on each of the finest branches
	// Twigs (--twigs): a sprig picture for each finest branch, and
	float twig_scale;                   // its length, of the branch it stands for (above 1: they overlap)
	float side_twigs;                   // more along the other branches (not the trunk), per meter of them
	bool tip_twig;                      // one more at the end of each of those
	float twig_flat;                    // 0: the two crossed cards at random; 1: lying flat, the way fir sprays do
	float twig_meters;                  // a finest branch longer than this has twigs one after the other along it (0: one)
	bool twig_curved;                   // one card each, arched across, drooping, a little twisted (add_curved_twig) instead of two crossed
	bool branch_cards;                  // the finest branches are whole boughs, each a picture of one seen from above, along it (add_branch_card)
	// The finest branches a big spruce's boughs (add_hanging_twigs): the
	// twig pictures (of whole boughs, not of a hand's length) out to both
	// sides of them and bent down, and hanging under them all along, this
	// many to a meter (0: no)
	float hanging_twigs;
	// The trunk's branches turned up by this many degrees at its top (less
	// and less down it), and as long as they are by chance: this much more
	// or less (0: as little as any tree's)
	float rise_at_top;
	float uneven;
	// Each twig a small spray of real shoots (a pine's): a leader and shoots
	// round it, each a thin bark tube with its needles in open cones round
	// it, the shoot through their middles (the twig picture: needles
	// standing side by side); no flat picture of a twig
	bool brushes;
	int brush_strips;                   // strips round each cone
	float brush_spacing;                // cones along a shoot this many needle lengths apart
	fruit_hang_t fruit_hang;            // its fruit (--fruit): how it grows
	fruit_zone_t fruit_zone;            // and where
	// The branches' shape under their own weight: how far they bend down
	// (radians per meter per meter of the branch: bent more the longer it
	// is, more towards its tip, as a loaded beam), and how far their tips
	// turn up again (radians per meter, over their outer third)
	float droop;
	float tip_lift;
	// Thicker where they join: a branch's foot swells by this much of its
	// radius (the collar), the trunk's foot too (towards the roots)
	float collar;
	float root_flare;
	// Foliage only above this much of the plant's height (below it, the
	// branches are bare but for their tips, a little way down)
	float leaves_from;
	// Dead branches on the bare trunk under the crown (a pine's, shaded out
	// as it grew up): this many to a stem, bare, thin, mostly broken short,
	// the longer the nearer the crown
	float dead_branches;
	// A buttressed trunk (a bald cypress's): its foot swelling out in
	// ribs, this much of its radius at the ground on the ribs (0: round),
	// fading up it over buttress_reach of its radius; buttress_ribs of them
	float buttress;
	int buttress_ribs;
	float buttress_reach;
	// Knees (a bald cypress's pneumatophores): this many knobbly cones of
	// wood out of the ground round the trunk, out to knee_reach meters
	// from it, up to knee_height meters tall
	float knees;
	float knee_reach;
	float knee_height;
	// The trunk kept straight the way it set out (0: it wanders with bend
	// and gnarl; 1: straight, a conifer's)
	float trunk_upright;
	// How hard a crooked (gnarled) trunk's stems turn up again past a fork
	// (0: 3, as the trunk below it; less: they stay out as they leaned)
	float stem_rise;
	// The light's middle (crown_normal: the foliage's normals out from it)
	// this many times the height below the crown's foot, in the middle: a
	// mat on the ground lit from above, not out to its sides (0: as is)
	float light_from_below;
	// Stems grown together: one trunk up to fork_height (of the height),
	// then stems parting (0: apart from the ground); one stem more than
	// stems by this chance (by the seed)
	float fork_height;
	float extra_stem_chance;
	// Gnarled: the branches wander, swell and narrow (0: smooth); kinked:
	// a branch turns away from each one that leaves it (sympodial growth)
	float gnarl;
	float kinks;
	float gnarl_branches;               // the branches' gnarl, of the trunk's (0: as much; pollards' shoots are straight)
	// Bent by the wind: the trunk leaves the ground lean_degrees from
	// upright, goes so for lean_length of its length, then turns up again
	// (straighten: 1 upright by its top, 0 not at all); the branches on the
	// side the wind comes from shorter and fewer (wind_side)
	float lean_degrees;
	float lean_length;
	float straighten;
	float wind_side;
	// The trunk's head swells into a knob (pollards, where the shoots are cut back year after year)
	float knob;
	// Through the seasons (plant.frag): the moss on the bark's north side;
	// how much lighter the foliage's tips are (the new growth); what the
	// foliage turns to in the autumn (sRGB, a card somewhere between the
	// two), how much (0: evergreen), and whether it falls then
	float moss;
	float tips;
	float autumn_colors[2][3];
	float autumn;
	bool falls;
	// The months (1..12) the autumn takes: it turns from the start of the
	// first, falls (where it does) by the end of the last, and stays bare
	// until leaves_month comes (0: October, November and April)
	int autumn_first_month;
	int autumn_last_month;
	int leaves_month;
	// How far the branches sag under the winter's snow (of the height, at
	// the crown's edge)
	float snow_sag;
	// All
	float leaf_size;                    // meters
	int parts;                          // small plants: blades, leaves, fronds or stems
} plant_kind_t;

// Each kind is a species, roughly; trees take their twigs (or leaves) from
// the options. A first guess at each, from how they grow: tune with the
// options (--branches, --leaves-per-branch, --twig-scale, --branch-length)
static const plant_kind_t kinds[] =
{
	// Broadleaved
	{
		.name = "oak", .alias = "deciduous", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 11.0f, .stems = 1,
		.stem_lean_degrees = 3.0f, .levels = 3, .trunk_radius_ratio = 0.03f, .taper = 0.35f, .bend = 0.18f, .crown_start = 0.3f,
		.children = { 9, 7, 6 }, .length_ratio = { 0.6f, 0.45f, 0.4f }, .down_degrees = { 58.0f, 48.0f, 40.0f },
		.down_spread_degrees = 14.0f, .reach = { 0.03f, 0.02f, 0.0f }, .child_radius_ratio = 0.6f, .crown = CROWN_ROUND,
		.child_start = 0.15f, .leaves_per_branch = 10, .leaf_size = 0.16f,
		.twig_scale = 1.2f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f,
		.droop = 0.015f, .tip_lift = 0.0f, .collar = 0.6f, .root_flare = 0.5f, .leaves_from = 0.0f,
		.fork_height = 0.25f, .extra_stem_chance = 0.15f, .gnarl = 0.5f, .kinks = 0.5f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.60f, .tips = 0.25f, .autumn_colors = { { 0.55f, 0.36f, 0.12f }, { 0.72f, 0.52f, 0.18f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.030f,
	},
	{
		.name = "birch", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 14.0f, .stems = 1, .stem_lean_degrees = 4.0f,
		.levels = 3, .trunk_radius_ratio = 0.016f, .taper = 0.3f, .bend = 0.15f, .crown_start = 0.35f,
		.children = { 11, 8, 7 }, .length_ratio = { 0.42f, 0.5f, 0.55f }, .down_degrees = { 38.0f, 45.0f, 55.0f },
		.down_spread_degrees = 10.0f, .reach = { 0.04f, -0.06f, -0.2f }, .child_radius_ratio = 0.55f, .crown = CROWN_ROUND,
		.child_start = 0.15f, .leaves_per_branch = 12, .leaf_size = 0.07f,
		.twig_scale = 1.2f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f,
		.droop = 0.035f, .tip_lift = 0.0f, .collar = 0.35f, .root_flare = 0.2f, .leaves_from = 0.0f,
		.fork_height = 0.03f, .extra_stem_chance = 0.2f, .gnarl = 0.15f, .kinks = 0.1f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.25f, .tips = 0.25f, .autumn_colors = { { 0.95f, 0.78f, 0.18f }, { 0.85f, 0.62f, 0.10f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.040f,
	},
	// A beech: a tall straight smooth trunk, flaring at its foot; its
	// branches up and out, then spreading level; its twigs flat sprays
	// layered to the light; a dense oval crown; copper brown in the autumn
	{
		.name = "beech", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 18.0f, .stems = 1, .stem_lean_degrees = 2.0f,
		.levels = 3, .trunk_radius_ratio = 0.022f, .taper = 0.35f, .bend = 0.12f, .crown_start = 0.32f,
		.children = { 10, 7, 6 }, .length_ratio = { 0.5f, 0.5f, 0.45f }, .down_degrees = { 42.0f, 50.0f, 55.0f },
		.down_spread_degrees = 12.0f, .reach = { 0.05f, -0.02f, -0.08f }, .child_radius_ratio = 0.55f, .crown = CROWN_ROUND,
		.child_start = 0.15f, .leaves_per_branch = 10, .leaf_size = 0.09f,
		.twig_scale = 1.3f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.6f,
		.droop = 0.02f, .tip_lift = 0.0f, .collar = 0.45f, .root_flare = 0.6f, .leaves_from = 0.0f,
		.fork_height = 0.45f, .extra_stem_chance = 0.05f, .gnarl = 0.15f, .kinks = 0.25f, .lean_length = 0.3f, .straighten = 0.9f,
		.moss = 0.35f, .tips = 0.2f, .autumn_colors = { { 0.70f, 0.38f, 0.12f }, { 0.56f, 0.28f, 0.10f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.030f,
	},
	{
		.name = "willow", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 10.0f, .stems = 1, .stem_lean_degrees = 6.0f,
		.levels = 3, .trunk_radius_ratio = 0.035f, .taper = 0.4f, .bend = 0.2f, .crown_start = 0.28f,
		.children = { 8, 7, 9 }, .length_ratio = { 0.6f, 0.5f, 0.8f }, .down_degrees = { 50.0f, 40.0f, 30.0f },
		.down_spread_degrees = 12.0f, .reach = { 0.06f, -0.1f, -0.6f }, .child_radius_ratio = 0.55f, .crown = CROWN_ROUND,
		.child_start = 0.1f, .leaves_per_branch = 14, .leaf_size = 0.1f,
		.twig_scale = 1.2f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f,
		.droop = 0.04f, .tip_lift = 0.0f, .collar = 0.5f, .root_flare = 0.4f, .leaves_from = 0.0f,
		.fork_height = 0.2f, .extra_stem_chance = 0.25f, .gnarl = 0.4f, .kinks = 0.3f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.60f, .tips = 0.30f, .autumn_colors = { { 0.78f, 0.72f, 0.25f }, { 0.62f, 0.55f, 0.18f } }, .autumn = 0.8f, .falls = true,
		.snow_sag = 0.030f,
	},
	{
		// Salcie pletoasa: by the water, its thick limbs arch out and long thin
		// whips hang from them almost to the ground, leafy all along
		.name = "weeping_willow", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 11.0f, .stems = 1,
		.stem_lean_degrees = 5.0f, .levels = 3, .trunk_radius_ratio = 0.04f, .taper = 0.15f, .bend = 0.15f, .crown_start = 0.25f,
		.children = { 7, 6, 10 }, .length_ratio = { 0.55f, 0.55f, 1.6f }, .down_degrees = { 45.0f, 40.0f, 70.0f },
		.down_spread_degrees = 12.0f, .reach = { 0.05f, -0.15f, -2.5f }, .child_radius_ratio = 0.5f, .crown = CROWN_ROUND,
		.child_start = 0.1f, .leaves_per_branch = 30, .leaf_size = 0.15f,
		.twig_scale = 1.0f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f, .twig_meters = 0.6f,
		.droop = 0.06f, .tip_lift = 0.0f, .collar = 0.4f, .root_flare = 0.5f, .leaves_from = 0.0f,
		.fork_height = 0.2f, .extra_stem_chance = 0.2f, .gnarl = 0.35f, .kinks = 0.2f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.60f, .tips = 0.30f, .autumn_colors = { { 0.80f, 0.74f, 0.25f }, { 0.66f, 0.60f, 0.20f } }, .autumn = 0.8f, .falls = true,
		.snow_sag = 0.030f,
	},
	{
		// Salcie capatanata: cut back year after year, a short thick gnarled
		// trunk with a knob for a head and a broom of straight shoots out of it
		.name = "pollard_willow", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 3.0f, .stems = 1,
		.stem_lean_degrees = 8.0f, .levels = 2, .trunk_radius_ratio = 0.1f, .taper = 0.85f, .bend = 0.2f, .crown_start = 0.84f,
		.children = { 34, 10, 0 }, .length_ratio = { 1.0f, 0.22f, 0.0f }, .down_degrees = { 24.0f, 50.0f, 0.0f },
		.down_spread_degrees = 14.0f, .reach = { 0.0f, 0.0f, 0.0f }, .child_radius_ratio = 0.05f, .crown = CROWN_COLUMN,
		.child_start = 0.15f, .leaves_per_branch = 12, .leaf_size = 0.13f,
		.twig_scale = 1.2f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f,
		.droop = 0.01f, .tip_lift = 0.0f, .collar = 0.3f, .root_flare = 0.5f, .leaves_from = 0.0f,
		.fork_height = 0.0f, .extra_stem_chance = 0.0f, .gnarl = 0.6f, .kinks = 0.0f, .gnarl_branches = 0.12f,
		.lean_length = 0.3f, .straighten = 0.8f, .knob = 0.7f,
		.moss = 0.80f, .tips = 0.30f, .autumn_colors = { { 0.78f, 0.72f, 0.25f }, { 0.62f, 0.55f, 0.18f } }, .autumn = 0.8f, .falls = true,
		.snow_sag = 0.010f,
	},
	{
		.name = "bush", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 1.8f, .stems = 6, .stem_lean_degrees = 28.0f,
		.levels = 2, .trunk_radius_ratio = 0.012f, .taper = 0.3f, .bend = 0.6f, .crown_start = 0.2f,
		.children = { 6, 5, 0 }, .length_ratio = { 0.5f, 0.45f, 0.0f }, .down_degrees = { 40.0f, 40.0f, 0.0f },
		.down_spread_degrees = 15.0f, .reach = { 0.1f, 0.05f, 0.0f }, .child_radius_ratio = 0.7f, .crown = CROWN_ROUND,
		.child_start = 0.15f, .leaves_per_branch = 9, .leaf_size = 0.09f,
		.twig_scale = 1.3f, .side_twigs = 2.0f, .tip_twig = true, .twig_flat = 0.0f,
		.droop = 0.03f, .tip_lift = 0.0f, .collar = 0.3f, .root_flare = 0.0f, .leaves_from = 0.0f,
		.fork_height = 0.0f, .extra_stem_chance = 0.3f, .gnarl = 0.3f, .kinks = 0.2f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.00f, .tips = 0.30f, .autumn_colors = { { 0.70f, 0.40f, 0.16f }, { 0.80f, 0.62f, 0.24f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.030f,
	},
	// Conifers: the needles come as twigs; sprigs along the branches too,
	// bigger than the branch they stand for, so the crown closes
	{
		// Molid: a tall cone, the branches hang and turn up at their tips
		.name = "spruce", .alias = "conifer", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 16.0f, .stems = 1,
		.stem_lean_degrees = 1.0f, .levels = 2, .trunk_radius_ratio = 0.02f, .taper = 0.08f, .bend = 0.05f, .crown_start = 0.1f,
		.children = { 50, 14, 0 }, .length_ratio = { 0.28f, 0.32f, 0.0f }, .down_degrees = { 98.0f, 62.0f, 0.0f },
		.down_spread_degrees = 6.0f, .reach = { 0.05f, -0.12f, 0.0f }, .child_radius_ratio = 0.35f, .crown = CROWN_CONE,
		.child_start = 0.05f, .leaves_per_branch = 5, .leaf_size = 0.45f,
		.twig_scale = 1.7f, .side_twigs = 4.0f, .tip_twig = true, .twig_flat = 0.35f, .fruit_hang = FRUIT_DOWN, .fruit_zone = FRUIT_TOP,
		.droop = 0.05f, .tip_lift = 0.5f, .collar = 0.1f, .root_flare = 0.3f, .leaves_from = 0.3f, .trunk_upright = 1.0f,
		.fork_height = 0.4f, .extra_stem_chance = 0.02f, .gnarl = 0.03f, .kinks = 0.0f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.50f, .tips = 1.00f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.070f,
	},
	{
		// Brad: a cone, the branches level in tiers, the sprays flat
		.name = "fir", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 15.0f, .stems = 1, .stem_lean_degrees = 1.0f,
		.levels = 2, .trunk_radius_ratio = 0.022f, .taper = 0.08f, .bend = 0.03f, .crown_start = 0.1f,
		.children = { 45, 12, 0 }, .length_ratio = { 0.3f, 0.3f, 0.0f }, .down_degrees = { 88.0f, 60.0f, 0.0f },
		.down_spread_degrees = 4.0f, .reach = { 0.02f, 0.0f, 0.0f }, .child_radius_ratio = 0.35f, .crown = CROWN_CONE,
		.child_start = 0.05f, .leaves_per_branch = 5, .leaf_size = 0.45f,
		.twig_scale = 1.8f, .side_twigs = 4.0f, .tip_twig = true, .twig_flat = 0.85f, .fruit_hang = FRUIT_UP, .fruit_zone = FRUIT_TOP,
		.droop = 0.02f, .tip_lift = 0.2f, .collar = 0.1f, .root_flare = 0.3f, .leaves_from = 0.25f, .trunk_upright = 1.0f,
		.fork_height = 0.4f, .extra_stem_chance = 0.02f, .gnarl = 0.03f, .kinks = 0.0f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.50f, .tips = 1.00f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.060f,
	},
	{
		// Molid, an old one: a tall narrow ragged cone down to the ground;
		// its boughs bent down and up again at their tips, their twigs
		// hanging from them in curtains; the top ones short and reaching up.
		// Its twig pictures: potop_twig's spruce_bough
		.name = "norway_spruce", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 20.0f, .stems = 1, .stem_lean_degrees = 1.0f,
		.levels = 1, .trunk_radius_ratio = 0.0135f, .taper = 0.15f, .trunk_taper = 0.06f, .bend = 0.05f, .crown_start = 0.08f,
		.children = { 190, 0, 0 }, .length_ratio = { 0.205f, 0.0f, 0.0f }, .down_degrees = { 96.0f, 0.0f, 0.0f },
		.down_spread_degrees = 9.0f, .reach = { 0.0f, 0.0f, 0.0f }, .child_radius_ratio = 0.3f, .crown = CROWN_SPIRE,
		.child_start = 0.05f, .leaves_per_branch = 5, .leaf_size = 0.45f,
		.twig_scale = 1.0f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.35f, .hanging_twigs = 6.0f, .rise_at_top = 45.0f, .uneven = 0.4f,
		.fruit_hang = FRUIT_DOWN, .fruit_zone = FRUIT_TOP,
		.droop = 0.075f, .tip_lift = 0.7f, .collar = 0.1f, .root_flare = 0.5f, .leaves_from = 0.0f, .trunk_upright = 1.0f,
		.fork_height = 0.4f, .extra_stem_chance = 0.0f, .gnarl = 0.05f, .kinks = 0.0f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.50f, .tips = 1.00f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.070f,
	},
	{
		// Brad of whole boughs: the fir's tiers, each bough out of the trunk
		// one picture of a whole bough seen from above (and one under it,
		// add_branch_card), its own atlas of big squares
		.name = "fir_squares", .shape = SHAPE_TREE, .atlas = "fir_branches", .height_meters = 15.0f, .stems = 1, .stem_lean_degrees = 1.0f,
		.levels = 1, .trunk_radius_ratio = 0.022f, .taper = 0.08f, .bend = 0.03f, .crown_start = 0.1f,
		.children = { 90, 0, 0 }, .length_ratio = { 0.24f, 0.0f, 0.0f }, .down_degrees = { 88.0f, 0.0f, 0.0f },
		.down_spread_degrees = 4.0f, .reach = { 0.02f, 0.0f, 0.0f }, .child_radius_ratio = 0.35f, .crown = CROWN_CONE,
		.child_start = 0.05f, .leaves_per_branch = 5, .leaf_size = 0.45f,
		.twig_scale = 1.1f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 1.0f, .branch_cards = true, .fruit_hang = FRUIT_UP, .fruit_zone = FRUIT_TOP,
		.droop = 0.04f, .tip_lift = 0.3f, .collar = 0.1f, .root_flare = 0.3f, .leaves_from = 0.25f, .trunk_upright = 1.0f,
		.fork_height = 0.4f, .extra_stem_chance = 0.02f, .gnarl = 0.03f, .kinks = 0.0f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.50f, .tips = 1.00f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.060f,
	},
	{
		// Pin: a long bare trunk, a high crown of few long branches reaching up
		.name = "pine", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 18.0f, .stems = 1, .stem_lean_degrees = 5.0f,
		.levels = 2, .trunk_radius_ratio = 0.022f, .taper = 0.15f, .bend = 0.15f, .crown_start = 0.55f,
		.children = { 16, 9, 0 }, .length_ratio = { 0.32f, 0.45f, 0.0f }, .down_degrees = { 62.0f, 50.0f, 0.0f },
		.down_spread_degrees = 12.0f, .reach = { 0.1f, 0.08f, 0.0f }, .child_radius_ratio = 0.45f, .crown = CROWN_DOME,
		.child_start = 0.25f, .leaves_per_branch = 5, .leaf_size = 0.45f,
		.twig_scale = 1.6f, .side_twigs = 2.0f, .tip_twig = true, .twig_flat = 0.2f, .fruit_hang = FRUIT_OUT, .fruit_zone = FRUIT_OUTER,
		.droop = 0.01f, .tip_lift = 0.15f, .collar = 0.15f, .root_flare = 0.25f, .leaves_from = 0.0f, .trunk_upright = 0.5f,
		.fork_height = 0.5f, .extra_stem_chance = 0.05f, .gnarl = 0.25f, .kinks = 0.15f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.40f, .tips = 0.80f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.050f,
	},
	{
		// Pin silvestru (Scots pine, Pinus sylvestris): grown up in a stand,
		// a tall straight bare trunk with dead branches under the crown; the
		// crown in its top third, irregular, rounded to flat on top, of few
		// thick crooked branches reaching out and up, their needles in tufts
		// at their ends (the branches bare towards the trunk)
		.name = "scots_pine", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 20.0f, .stems = 1, .stem_lean_degrees = 2.0f,
		.levels = 2, .trunk_radius_ratio = 0.026f, .taper = 0.2f, .trunk_taper = 0.12f, .bend = 0.1f, .crown_start = 0.6f,
		.children = { 11, 7, 0 }, .length_ratio = { 0.42f, 0.45f, 0.0f }, .down_degrees = { 72.0f, 45.0f, 0.0f },
		.down_spread_degrees = 18.0f, .reach = { 0.07f, 0.12f, 0.0f }, .child_radius_ratio = 0.5f, .crown = CROWN_DOME,
		.child_start = 0.4f, .leaves_per_branch = 5, .leaf_size = 0.5f,
		.twig_scale = 1.8f, .side_twigs = 0.7f, .tip_twig = true, .twig_flat = 0.15f, .fruit_hang = FRUIT_OUT, .fruit_zone = FRUIT_OUTER,
		.droop = 0.012f, .tip_lift = 0.35f, .collar = 0.25f, .root_flare = 0.3f, .leaves_from = 0.62f, .trunk_upright = 0.6f, .dead_branches = 24.0f,
		.fork_height = 0.75f, .extra_stem_chance = 0.04f, .gnarl = 0.3f, .kinks = 0.35f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.30f, .tips = 0.70f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.040f,
	},
	{
		// Chiparos de balta (bald cypress, Taxodium distichum), an old one:
		// its foot swollen in ribs (buttresses), knees out of the ground
		// round it; the trunk parting half way up into a few thick crooked
		// limbs reaching up and out, their branches arching over, the finest
		// hanging in curtains of feathery sprays; broad, open, irregular; a
		// conifer that turns rust in the autumn and drops its needles
		.name = "bald_cypress", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 24.0f, .stems = 1, .stem_lean_degrees = 3.0f,
		.levels = 3, .trunk_radius_ratio = 0.035f, .taper = 0.25f, .trunk_taper = 0.08f, .bend = 0.12f, .crown_start = 0.38f,
		.children = { 11, 9, 13 }, .length_ratio = { 0.45f, 0.5f, 0.8f }, .down_degrees = { 50.0f, 50.0f, 65.0f },
		.down_spread_degrees = 14.0f, .reach = { -0.02f, -0.15f, -0.9f }, .child_radius_ratio = 0.62f, .crown = CROWN_ROUND,
		.child_start = 0.15f, .leaves_per_branch = 5, .leaf_size = 0.4f,
		.twig_scale = 1.4f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f, .fruit_hang = FRUIT_DOWN, .fruit_zone = FRUIT_OUTER,
		.droop = 0.05f, .tip_lift = 0.0f, .collar = 0.3f, .root_flare = 0.6f, .leaves_from = 0.3f, .trunk_upright = 0.0f, .stem_rise = 0.5f, .dead_branches = 3.0f,
		.buttress = 1.3f, .buttress_ribs = 9, .buttress_reach = 6.0f, .knees = 30.0f, .knee_reach = 6.0f, .knee_height = 0.9f,
		.fork_height = 0.0f, .extra_stem_chance = 0.0f, .gnarl = 0.35f, .kinks = 0.35f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.50f, .tips = 0.40f, .autumn_colors = { { 0.72f, 0.36f, 0.12f }, { 0.58f, 0.26f, 0.10f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.020f,
	},
	{
		// Tuia: a narrow column, many short branches pointing up
		.name = "thuja", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 5.0f, .stems = 1, .stem_lean_degrees = 1.0f,
		.levels = 2, .trunk_radius_ratio = 0.02f, .taper = 0.1f, .bend = 0.08f, .crown_start = 0.04f,
		.children = { 60, 10, 0 }, .length_ratio = { 0.18f, 0.5f, 0.0f }, .down_degrees = { 35.0f, 30.0f, 0.0f },
		.down_spread_degrees = 8.0f, .reach = { 0.15f, 0.05f, 0.0f }, .child_radius_ratio = 0.4f, .crown = CROWN_COLUMN,
		.child_start = 0.05f, .leaves_per_branch = 5, .leaf_size = 0.3f,
		.twig_scale = 1.6f, .side_twigs = 5.0f, .tip_twig = true, .twig_flat = 0.0f, .fruit_hang = FRUIT_UP, .fruit_zone = FRUIT_TOP,
		.droop = 0.005f, .tip_lift = 0.0f, .collar = 0.05f, .root_flare = 0.1f, .leaves_from = 0.0f, .trunk_upright = 1.0f,
		.fork_height = 0.1f, .extra_stem_chance = 0.1f, .gnarl = 0.05f, .kinks = 0.0f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.20f, .tips = 0.60f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.030f,
	},
	{
		// Ienupar: a few stems out of the ground, a dense narrow shrub
		.name = "juniper", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 3.0f, .stems = 5, .stem_lean_degrees = 12.0f,
		.levels = 2, .trunk_radius_ratio = 0.015f, .taper = 0.2f, .bend = 0.25f, .crown_start = 0.06f,
		.children = { 24, 8, 0 }, .length_ratio = { 0.25f, 0.45f, 0.0f }, .down_degrees = { 45.0f, 45.0f, 0.0f },
		.down_spread_degrees = 12.0f, .reach = { 0.12f, 0.05f, 0.0f }, .child_radius_ratio = 0.5f, .crown = CROWN_COLUMN,
		.child_start = 0.05f, .leaves_per_branch = 5, .leaf_size = 0.2f,
		.twig_scale = 1.5f, .side_twigs = 5.0f, .tip_twig = true, .twig_flat = 0.1f, .fruit_hang = FRUIT_OUT, .fruit_zone = FRUIT_OUTER,
		.droop = 0.01f, .tip_lift = 0.0f, .collar = 0.05f, .root_flare = 0.0f, .leaves_from = 0.0f,
		.fork_height = 0.0f, .extra_stem_chance = 0.3f, .gnarl = 0.3f, .kinks = 0.1f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.00f, .tips = 0.50f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.020f,
	},
	{
		// Taratoare (a creeping shrub: creeping juniper, cranberry, bearberry):
		// many stems out of one middle lying flat on the ground, each its
		// own way, long and wandering, hardly turning up; short side shoots
		// out of them along the ground, their tips lifting a little;
		// foliage all along: a mat a few meters across, ankle high.
		// height_meters is the stems' length (the mat's reach out)
		.name = "creeping", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 2.2f, .stems = 11, .stem_lean_degrees = 64.0f,
		.sprawl = true,
		.levels = 2, .trunk_radius_ratio = 0.008f, .taper = 0.35f, .bend = 0.45f, .crown_start = 0.04f,
		.children = { 16, 6, 0 }, .length_ratio = { 0.32f, 0.4f, 0.0f }, .down_degrees = { 70.0f, 55.0f, 0.0f },
		.down_spread_degrees = 12.0f, .reach = { 0.0f, 0.0f, 0.0f }, .child_radius_ratio = 0.55f, .crown = CROWN_COLUMN,
		.child_start = 0.06f, .leaves_per_branch = 6, .leaf_size = 0.25f,
		.twig_scale = 1.1f, .side_twigs = 3.0f, .tip_twig = true, .twig_flat = 0.6f, .fruit_hang = FRUIT_UP, .fruit_zone = FRUIT_OUTER,
		.droop = 0.02f, .tip_lift = 0.25f, .collar = 0.0f, .root_flare = 0.0f, .leaves_from = 0.05f,
		.fork_height = 0.0f, .extra_stem_chance = 0.4f, .gnarl = 0.25f, .kinks = 0.15f, .lean_length = 0.92f, .straighten = 0.2f, .light_from_below = 1.5f,
		.moss = 0.00f, .tips = 0.50f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.010f,
	},
	{
		// Jneapan (mountain pine, Pinus mugo): many crooked stems out of
		// the ground, lying out low and turning up, few branches, the
		// needles in brushes at their ends: a low dome on the rocks
		.name = "mountain_pine", .shape = SHAPE_TREE, .atlas = "conifers", .height_meters = 1.6f, .stems = 8, .stem_lean_degrees = 66.0f, .sprawl = true,
		.levels = 2, .trunk_radius_ratio = 0.03f, .taper = 0.3f, .bend = 0.55f, .crown_start = 0.3f,
		.children = { 10, 4, 0 }, .length_ratio = { 0.34f, 0.45f, 0.0f }, .down_degrees = { 25.0f, 25.0f, 0.0f },
		.down_spread_degrees = 10.0f, .reach = { 0.25f, 0.15f, 0.0f }, .child_radius_ratio = 0.55f, .crown = CROWN_DOME,
		.child_start = 0.35f, .leaves_per_branch = 6, .leaf_size = 0.5f,
		.twig_scale = 1.5f, .side_twigs = 2.0f, .tip_twig = true, .twig_flat = 0.2f, .fruit_hang = FRUIT_OUT, .fruit_zone = FRUIT_OUTER,
		.droop = 0.01f, .tip_lift = 0.4f, .collar = 0.15f, .root_flare = 0.1f, .leaves_from = 0.4f,
		.fork_height = 0.0f, .extra_stem_chance = 0.3f, .gnarl = 0.2f, .kinks = 0.1f, .lean_length = 0.3f, .straighten = 0.9f,
		.moss = 0.20f, .tips = 0.60f, .autumn_colors = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, .autumn = 0.0f, .falls = false,
		.snow_sag = 0.020f,
	},
	// Fruit trees of the plum's family (Prunus)
	{
		// Cires: tall, a leader up the middle, the branches in tiers, reaching up
		.name = "cherry", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 9.0f, .stems = 1, .stem_lean_degrees = 3.0f,
		.levels = 3, .trunk_radius_ratio = 0.028f, .taper = 0.35f, .bend = 0.14f, .crown_start = 0.3f,
		.children = { 8, 6, 6 }, .length_ratio = { 0.5f, 0.5f, 0.4f }, .down_degrees = { 42.0f, 45.0f, 45.0f },
		.down_spread_degrees = 10.0f, .reach = { 0.05f, 0.02f, 0.0f }, .child_radius_ratio = 0.6f, .crown = CROWN_ROUND,
		.child_start = 0.15f, .leaves_per_branch = 15, .leaf_size = 0.11f,
		.twig_scale = 1.2f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f, .fruit_hang = FRUIT_DOWN, .fruit_zone = FRUIT_OUTER,
		.droop = 0.025f, .tip_lift = 0.0f, .collar = 0.5f, .root_flare = 0.35f, .leaves_from = 0.0f,
		.fork_height = 0.3f, .extra_stem_chance = 0.1f, .gnarl = 0.3f, .kinks = 0.35f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.40f, .tips = 0.25f, .autumn_colors = { { 0.74f, 0.42f, 0.18f }, { 0.86f, 0.66f, 0.26f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.030f,
	},
	{
		// Prun, corcodus: lower, round and dense, thin tangled branches, often two or three stems
		.name = "plum", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 5.5f, .stems = 2, .stem_lean_degrees = 14.0f,
		.levels = 3, .trunk_radius_ratio = 0.03f, .taper = 0.3f, .bend = 0.3f, .crown_start = 0.25f,
		.children = { 7, 7, 6 }, .length_ratio = { 0.6f, 0.5f, 0.45f }, .down_degrees = { 48.0f, 50.0f, 45.0f },
		.down_spread_degrees = 18.0f, .reach = { 0.04f, 0.02f, 0.0f }, .child_radius_ratio = 0.6f, .crown = CROWN_ROUND,
		.child_start = 0.12f, .leaves_per_branch = 16, .leaf_size = 0.08f,
		.twig_scale = 1.2f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f, .fruit_hang = FRUIT_DOWN, .fruit_zone = FRUIT_OUTER,
		.droop = 0.04f, .tip_lift = 0.0f, .collar = 0.5f, .root_flare = 0.3f, .leaves_from = 0.0f,
		.fork_height = 0.15f, .extra_stem_chance = 0.3f, .gnarl = 0.4f, .kinks = 0.5f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.50f, .tips = 0.25f, .autumn_colors = { { 0.62f, 0.44f, 0.20f }, { 0.80f, 0.68f, 0.28f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.030f,
	},
	{
		// Visin: small and dense, its thin branches hanging
		.name = "sour_cherry", .shape = SHAPE_TREE, .atlas = "broadleaved", .height_meters = 4.0f, .stems = 1, .stem_lean_degrees = 6.0f,
		.levels = 3, .trunk_radius_ratio = 0.03f, .taper = 0.3f, .bend = 0.25f, .crown_start = 0.25f,
		.children = { 8, 7, 7 }, .length_ratio = { 0.6f, 0.55f, 0.5f }, .down_degrees = { 55.0f, 50.0f, 45.0f },
		.down_spread_degrees = 15.0f, .reach = { 0.0f, -0.08f, -0.25f }, .child_radius_ratio = 0.55f, .crown = CROWN_ROUND,
		.child_start = 0.12f, .leaves_per_branch = 15, .leaf_size = 0.08f,
		.twig_scale = 1.2f, .side_twigs = 0.0f, .tip_twig = false, .twig_flat = 0.0f, .fruit_hang = FRUIT_DOWN, .fruit_zone = FRUIT_OUTER,
		.droop = 0.08f, .tip_lift = 0.0f, .collar = 0.4f, .root_flare = 0.3f, .leaves_from = 0.0f,
		.fork_height = 0.2f, .extra_stem_chance = 0.2f, .gnarl = 0.35f, .kinks = 0.45f, .lean_length = 0.3f, .straighten = 0.8f,
		.moss = 0.40f, .tips = 0.25f, .autumn_colors = { { 0.72f, 0.38f, 0.16f }, { 0.84f, 0.62f, 0.22f } }, .autumn = 1.0f, .falls = true,
		.snow_sag = 0.040f,
	},
	// Small plants
	{ .name = "tuft", .shape = SHAPE_TUFT, .atlas = "small_plants", .height_meters = 0.35f, .leaf_size = 0.35f, .parts = 7,
		.tips = 0.2f, .autumn_colors = { { 0.70f, 0.60f, 0.30f }, { 0.58f, 0.48f, 0.24f } }, .autumn = 0.7f },
	{ .name = "rosette", .shape = SHAPE_ROSETTE, .atlas = "small_plants", .height_meters = 0.3f, .leaf_size = 0.14f, .parts = 9 },
	{ .name = "fern", .shape = SHAPE_FERN, .atlas = "small_plants", .height_meters = 0.8f, .leaf_size = 0.75f, .parts = 11,
		.tips = 0.2f, .autumn_colors = { { 0.62f, 0.38f, 0.14f }, { 0.50f, 0.30f, 0.12f } }, .autumn = 0.9f },
	{ .name = "flower", .shape = SHAPE_FLOWER, .atlas = "small_plants", .height_meters = 0.45f, .leaf_size = 0.07f, .parts = 3 },
	// Mushrooms: a stem and a cap, as the recipe shapes them (see grow_mushroom)
	{ .name = "mushroom", .shape = SHAPE_MUSHROOM, .atlas = "small_plants", .height_meters = 0.15f, .leaf_size = 0.15f, .parts = 1 },
	// Stumps: no leaves, as the recipe shapes them (see grow_stump)
	{ .name = "stump", .shape = SHAPE_STUMP, .atlas = "small_plants", .height_meters = 0.45f, .leaf_size = 0.5f, .parts = 1, .moss = 0.6f },
	// Logs: fallen trunks, as the recipe shapes them (see grow_log)
	{ .name = "log", .shape = SHAPE_LOG, .atlas = "small_plants", .height_meters = 0.45f, .leaf_size = 0.5f, .parts = 1, .moss = 0.7f },
	// Cacti: ribbed columns, barrels, pads or joints, as the recipe shapes
	// them (see grow_cactus)
	{ .name = "cactus", .shape = SHAPE_CACTUS, .atlas = "small_plants", .height_meters = 1.0f, .leaf_size = 0.05f, .parts = 1 },
	// A palm: its trunk, its crown of fronds (the leaf pictures, the leaf
	// size their length) (see grow_palm)
	{ .name = "palm", .shape = SHAPE_PALM, .atlas = "broadleaved", .height_meters = 10.0f, .leaf_size = 4.0f, .parts = 1 },
};

// ---------------------------------------------------------------------------
// Small helpers

typedef struct
{
	float x, y, z;
} vec3;

static vec3 v3(float x, float y, float z)
{
	vec3 v = { x, y, z };
	return v;
}

static vec3 add(vec3 a, vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static vec3 sub(vec3 a, vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static vec3 scale(vec3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static vec3 cross(vec3 a, vec3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }

static vec3 normalized(vec3 a)
{
	float length = sqrtf(dot(a, a));

	return length > 1e-8f ? scale(a, 1.0f / length) : v3(0.0f, 1.0f, 0.0f);
}

// Any unit vector square to a
static vec3 perpendicular(vec3 a)
{
	return normalized(fabsf(a.y) < 0.9f ? cross(a, v3(0.0f, 1.0f, 0.0f)) : cross(a, v3(1.0f, 0.0f, 0.0f)));
}

// a turned by angle (radians) about the unit axis
static vec3 rotated(vec3 a, vec3 axis, float angle)
{
	float c = cosf(angle);
	float s = sinf(angle);

	return add(add(scale(a, c), scale(cross(axis, a), s)), scale(axis, dot(axis, a) * (1.0f - c)));
}

static uint32_t random_state = 1u;

static float random_unit(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return (float)(random_state >> 8) * (1.0f / 16777216.0f);
}

static float random_between(float low, float high)
{
	return low + (high - low) * random_unit();
}

static int random_index(int count)
{
	int index = (int)(random_unit() * (float)count);

	return index < count ? index : count - 1;
}

static vec3 random_direction(void)
{
	float z = random_between(-1.0f, 1.0f);
	float angle = random_between(0.0f, 2.0f * PI_F);
	float r = sqrtf(fmaxf(1.0f - z * z, 0.0f));

	return v3(r * cosf(angle), z, r * sinf(angle));
}

static void *checked_realloc(void *pointer, size_t size)
{
	pointer = realloc(pointer, size);
	if (pointer == NULL && size > 0)
	{
		plant_error("Out of memory\n");
		exit(1);
	}
	return pointer;
}

static uint8_t *read_file(const char *path, size_t *size_out)
{
	FILE *file = fopen(path, "rb");
	uint8_t *data;
	long size;

	if (file == NULL)
	{
		return NULL;
	}
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	data = checked_realloc(NULL, (size_t)size + 1);
	if (size < 0 || fread(data, 1, (size_t)size, file) != (size_t)size)
	{
		free(data);
		fclose(file);
		return NULL;
	}
	fclose(file);
	data[size] = 0;
	*size_out = (size_t)size;
	return data;
}

// An image as RGBA8 (NULL, after saying why)
static uint8_t *load_image(const char *path, int *width_out, int *height_out)
{
	size_t size = 0;
	uint8_t *bytes = read_file(path, &size);
	int channels = 0;
	uint8_t *pixels;

	if (bytes == NULL)
	{
		plant_error("Cannot read '%s'\n", path);
		return NULL;
	}
	pixels = stbi_load_from_memory(bytes, (int)size, width_out, height_out, &channels, 4);
	free(bytes);
	if (pixels == NULL)
	{
		plant_error("Cannot decode '%s' (PNG and JPEG are read): %s\n", path, stbi_failure_reason());
	}
	return pixels;
}

// What of a picture is there (alpha above a trace): its box, x, y, width,
// height (the whole picture if nothing is), and where its stem is across
// that box (0..1 from the left): the middle of what is there in the
// bottom few rows. Pictures come with empty borders, and a stem off the
// middle; cut to the box, nothing of the atlas goes to the borders, and the
// card is put down with its stem (not its middle) on the branch
static void picture_box(const uint8_t *picture, int width, int height, int box_out[4], float *anchor_out)
{
	const uint8_t threshold = 8;
	int left = width;
	int right = -1;
	int top = height;
	int bottom = -1;
	int bottom_rows;
	double stem_sum = 0.0;
	double stem_weight = 0.0;

	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			if (picture[((size_t)y * (size_t)width + (size_t)x) * 4 + 3] > threshold)
			{
				left = x < left ? x : left;
				right = x > right ? x : right;
				top = y < top ? y : top;
				bottom = y > bottom ? y : bottom;
			}
		}
	}
	if (right < 0)
	{
		box_out[0] = 0;
		box_out[1] = 0;
		box_out[2] = width;
		box_out[3] = height;
		*anchor_out = 0.5f;
		return;
	}
	box_out[0] = left;
	box_out[1] = top;
	box_out[2] = right - left + 1;
	box_out[3] = bottom - top + 1;
	// The stem: the bottom 3% of what is there, weighed by alpha
	bottom_rows = box_out[3] * 3 / 100 > 2 ? box_out[3] * 3 / 100 : 2;
	for (int y = bottom - bottom_rows + 1; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float alpha = (float)picture[((size_t)y * (size_t)width + (size_t)x) * 4 + 3];

			stem_sum += ((double)(x - left) + 0.5) * alpha;
			stem_weight += alpha;
		}
	}
	*anchor_out = stem_weight > 0.0 ? (float)(stem_sum / stem_weight / (double)box_out[2]) : 0.5f;
}

// A box of a picture as a picture of its own (freed with free)
static uint8_t *picture_crop(const uint8_t *picture, int width, const int box[4])
{
	uint8_t *cropped = checked_realloc(NULL, (size_t)box[2] * (size_t)box[3] * 4);

	for (int y = 0; y < box[3]; y++)
	{
		memcpy(&cropped[(size_t)y * (size_t)box[2] * 4], &picture[((size_t)(box[1] + y) * (size_t)width + (size_t)box[0]) * 4],
			(size_t)box[2] * 4);
	}
	return cropped;
}

// ---------------------------------------------------------------------------
// The atlases

typedef enum
{
	CELL_SQUARE,
	CELL_TALL,
	CELL_SMALL,                         // small squares: little flowers' heads and leaves
	CELL_LARGE                          // large squares: what is seen close up (a stump's end, a sunflower's head)
} cell_shape_t;

#define CELL_SHAPES 4

static const char *cell_shape_name(cell_shape_t shape)
{
	return shape == CELL_SQUARE ? "square" : (shape == CELL_TALL ? "tall" : (shape == CELL_SMALL ? "small" : "large"));
}

#define MAX_CELLS 1024

typedef struct
{
	char color[PATH_LENGTH];            // the source picture, as given
	char months[12][PATH_LENGTH];       // a month's own, chosen by hand (empty: found by name)
} cell_sources_t;

typedef struct
{
	char name[64];
	char ini_path[PATH_LENGTH];
	char data_directory[PATH_LENGTH];
	int size;                           // pixels a side
	int square;                         // square cells: pixels a side
	int tall_width;                     // tall cells
	int tall_height;
	int tall_rows;                      // rows of tall cells at the bottom
	int small;                          // small square cells: pixels a side
	int small_rows;                     // rows of them, above the tall ones
	int large;                          // large square cells: pixels a side
	int large_rows;                     // rows of them, above the small ones
	char file_name[PATH_LENGTH];        // relative to data/ (engine/plant_atlas_file.h)
	bool used[CELL_SHAPES][MAX_CELLS];
	bool absent[CELL_SHAPES][MAX_CELLS];   // its picture is not there: the cell left empty (plant_atlas_missing_allowed)
	cell_sources_t cells[CELL_SHAPES][MAX_CELLS];
	// Where each cell's picture went (pixels in the atlas): x, y, width, height
	int placed[CELL_SHAPES][MAX_CELLS][4];
	// Where its stem is across it (0..1 of its width, from the left)
	float anchor[CELL_SHAPES][MAX_CELLS];
	// Its pixels, once built (atlas_build): RGBA8, size x size
	uint8_t *pixels;
	// The cell (of the same shape) each cell shows each month (January
	// first): its months' own pictures, or itself
	int month_cells[CELL_SHAPES][MAX_CELLS][12];
} atlas_t;

static int cell_count(const atlas_t *atlas, cell_shape_t shape)
{
	int tall_band = atlas->tall_rows * atlas->tall_height;
	int small_band = atlas->small_rows * atlas->small;
	int large_band = atlas->large_rows * atlas->large;
	int count;

	if (shape == CELL_SQUARE)
	{
		count = (atlas->size / atlas->square) * ((atlas->size - tall_band - small_band - large_band) / atlas->square);
	}
	else if (shape == CELL_TALL)
	{
		count = (atlas->size / atlas->tall_width) * atlas->tall_rows;
	}
	else if (shape == CELL_SMALL)
	{
		count = atlas->small > 0 ? (atlas->size / atlas->small) * atlas->small_rows : 0;
	}
	else
	{
		count = atlas->large > 0 ? (atlas->size / atlas->large) * atlas->large_rows : 0;
	}
	return count < MAX_CELLS ? count : MAX_CELLS;
}

// A cell's rectangle in the atlas: x, y, width, height. From the top: the
// squares, the large ones, the small ones, the tall ones (the large ones
// taken off the squares' last rows: the squares before stay where they are)
static void cell_rectangle(const atlas_t *atlas, cell_shape_t shape, int index, int out[4])
{
	if (shape == CELL_SQUARE)
	{
		int across = atlas->size / atlas->square;

		out[0] = (index % across) * atlas->square;
		out[1] = (index / across) * atlas->square;
		out[2] = atlas->square;
		out[3] = atlas->square;
	}
	else if (shape == CELL_TALL)
	{
		int across = atlas->size / atlas->tall_width;

		out[0] = (index % across) * atlas->tall_width;
		out[1] = atlas->size - atlas->tall_rows * atlas->tall_height + (index / across) * atlas->tall_height;
		out[2] = atlas->tall_width;
		out[3] = atlas->tall_height;
	}
	else if (shape == CELL_SMALL)
	{
		int across = atlas->size / atlas->small;

		out[0] = (index % across) * atlas->small;
		out[1] = atlas->size - atlas->tall_rows * atlas->tall_height - atlas->small_rows * atlas->small + (index / across) * atlas->small;
		out[2] = atlas->small;
		out[3] = atlas->small;
	}
	else
	{
		int across = atlas->size / atlas->large;

		out[0] = (index % across) * atlas->large;
		out[1] = atlas->size - atlas->tall_rows * atlas->tall_height - atlas->small_rows * atlas->small - atlas->large_rows * atlas->large
			+ (index / across) * atlas->large;
		out[2] = atlas->large;
		out[3] = atlas->large;
	}
}

static char *trimmed(char *text)
{
	char *end;

	while (*text == ' ' || *text == '\t')
	{
		text++;
	}
	end = text + strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
	{
		*--end = '\0';
	}
	return text;
}

static bool file_exists(const char *path)
{
	FILE *file = fopen(path, "rb");

	if (file == NULL)
	{
		return false;
	}
	fclose(file);
	return true;
}

// A month (1..12) written as at the end of a picture's name: "_m3" (0 if
// it is not one)
static int month_of_suffix(const char *suffix)
{
	int month;

	if (suffix[0] != '_' || suffix[1] != 'm' || suffix[2] < '0' || suffix[2] > '9')
	{
		return 0;
	}
	if (suffix[3] != '\0' && (suffix[3] < '0' || suffix[3] > '9' || suffix[4] != '\0'))
	{
		return 0;
	}
	month = atoi(suffix + 2);
	return month >= 1 && month <= 12 ? month : 0;
}

// A picture's name without its extension and its month (twig_m3.png:
// twig), and its extension (.png)
static void picture_stem(const char *path, char *stem_out, size_t stem_size, char *extension_out, size_t extension_size)
{
	const char *slash = strrchr(path, '/');
	const char *dot = strrchr(path, '.');
	size_t length;
	char *underscore;

	if (dot == NULL || (slash != NULL && dot < slash))
	{
		dot = path + strlen(path);
	}
	length = (size_t)(dot - path);
	length = length < stem_size ? length : stem_size - 1;
	memcpy(stem_out, path, length);
	stem_out[length] = '\0';
	snprintf(extension_out, extension_size, "%s", dot);
	underscore = strrchr(stem_out, '_');
	if (underscore != NULL && month_of_suffix(underscore) > 0)
	{
		*underscore = '\0';
	}
}

// What a picture shows each month (January first): a month's own (chosen
// by hand, or found beside it by name); a month without: the picture
// itself if it is a plain one (twig.png: what the months without their own
// show), else (twig_m3.png) the latest one before it round the year
static void resolve_months(const char *color, const char chosen[12][PATH_LENGTH], char sources_out[12][PATH_LENGTH], bool own_out[12])
{
	char stem[PATH_LENGTH];
	char extension[32];
	int own_count = 0;
	bool plain;

	picture_stem(color, stem, sizeof(stem), extension, sizeof(extension));
	// (no month at the end of its name)
	plain = strlen(color) == strlen(stem) + strlen(extension);
	for (int m = 0; m < 12; m++)
	{
		char candidate[PATH_LENGTH + 48];

		own_out[m] = false;
		sources_out[m][0] = '\0';
		if (chosen != NULL && chosen[m][0] != '\0')
		{
			snprintf(sources_out[m], PATH_LENGTH, "%s", chosen[m]);
			own_out[m] = true;
		}
		else
		{
			snprintf(candidate, sizeof(candidate), "%s_m%d%s", stem, m + 1, extension);
			if (file_exists(candidate))
			{
				snprintf(sources_out[m], PATH_LENGTH, "%s", candidate);
				own_out[m] = true;
			}
		}
		own_count += own_out[m] ? 1 : 0;
	}
	for (int m = 0; m < 12; m++)
	{
		if (own_out[m])
		{
			continue;
		}
		if (own_count == 0 || plain)
		{
			snprintf(sources_out[m], PATH_LENGTH, "%s", color);
			continue;
		}
		for (int back = 1; back < 12; back++)
		{
			int before = (m - back + 12) % 12;

			if (own_out[before])
			{
				snprintf(sources_out[m], PATH_LENGTH, "%s", sources_out[before]);
				break;
			}
		}
	}
}

// The .ini (made with the defaults if there is none)
static bool atlas_open(atlas_t *atlas, const char *name, const char *data_directory)
{
	size_t size = 0;
	char *text;
	bool small_given = false;

	memset(atlas, 0, sizeof(*atlas));
	snprintf(atlas->name, sizeof(atlas->name), "%s", name);
	snprintf(atlas->data_directory, sizeof(atlas->data_directory), "%s", data_directory);
	snprintf(atlas->ini_path, sizeof(atlas->ini_path), "%s/textures/%s.ini", data_directory, name);
	atlas->size = 4096;
	atlas->square = strcmp(name, "small_plants") == 0 ? 256 : 512;
	atlas->tall_width = atlas->square / 2;
	atlas->tall_height = atlas->square;
	atlas->tall_rows = strcmp(name, "small_plants") == 0 ? 2 : 1;
	// The small plants' little ones (flowers' heads, mushrooms) in small
	// squares of their own
	atlas->small = 128;
	atlas->small_rows = strcmp(name, "small_plants") == 0 ? 4 : 0;
	// And a row of large ones, for what is seen close up
	atlas->large = 512;
	atlas->large_rows = strcmp(name, "small_plants") == 0 ? 1 : 0;
	// The conifers' sprays are all long: tall cells only
	if (strcmp(name, "conifers") == 0)
	{
		atlas->tall_rows = atlas->size / atlas->tall_height;
	}
	// Whole boughs (fir_squares): a few big squares
	if (strcmp(name, "fir_branches") == 0)
	{
		atlas->size = 2048;
		atlas->square = 1024;
		atlas->tall_width = 512;
		atlas->tall_height = 1024;
		atlas->tall_rows = 0;
	}
	snprintf(atlas->file_name, sizeof(atlas->file_name), "textures/%s.dds", name);
	text = (char *)read_file(atlas->ini_path, &size);
	if (text == NULL)
	{
		return true;
	}
	for (char *line = strtok(text, "\n"); line != NULL; line = strtok(NULL, "\n"))
	{
		char *comment = strchr(line, ';');
		char *equals;
		char *key;
		char *value;
		int index;

		if (comment != NULL)
		{
			*comment = '\0';
		}
		equals = strchr(line, '=');
		if (equals == NULL)
		{
			continue;
		}
		*equals = '\0';
		key = trimmed(line);
		value = trimmed(equals + 1);
		if (strcmp(key, "size") == 0)
		{
			atlas->size = atoi(value);
		}
		else if (strcmp(key, "square") == 0)
		{
			atlas->square = atoi(value);
		}
		else if (strcmp(key, "tall") == 0)
		{
			sscanf(value, "%dx%d", &atlas->tall_width, &atlas->tall_height);
		}
		else if (strcmp(key, "tall_rows") == 0)
		{
			atlas->tall_rows = atoi(value);
		}
		else if (strcmp(key, "small") == 0)
		{
			atlas->small = atoi(value);
		}
		else if (strcmp(key, "small_rows") == 0)
		{
			atlas->small_rows = atoi(value);
			small_given = true;
		}
		else if (strcmp(key, "large") == 0)
		{
			atlas->large = atoi(value);
		}
		else if (strcmp(key, "large_rows") == 0)
		{
			atlas->large_rows = atoi(value);
		}
		else if (strcmp(key, "file") == 0)
		{
			snprintf(atlas->file_name, sizeof(atlas->file_name), "%s", value);
		}
		else if ((sscanf(key, "square%d", &index) == 1 || sscanf(key, "tall%d", &index) == 1 || sscanf(key, "small%d", &index) == 1
				|| sscanf(key, "large%d", &index) == 1)
			&& index >= 0 && index < MAX_CELLS && value[0] != '\0')
		{
			// Its picture, then | m<month> = <picture> for each chosen by hand
			// (anything else after a | is left out: the maps of before)
			cell_shape_t shape = strncmp(key, "square", 6) == 0 ? CELL_SQUARE
				: (strncmp(key, "tall", 4) == 0 ? CELL_TALL : (strncmp(key, "small", 5) == 0 ? CELL_SMALL : CELL_LARGE));
			cell_sources_t *cell = &atlas->cells[shape][index];
			char *part = value;
			bool first = true;

			memset(cell, 0, sizeof(*cell));
			while (part != NULL)
			{
				char *bar = strchr(part, '|');
				char *field;

				if (bar != NULL)
				{
					*bar = '\0';
				}
				field = trimmed(part);
				if (first)
				{
					snprintf(cell->color, sizeof(cell->color), "%s", field);
				}
				else
				{
					int month = 0;
					char *month_equals = strchr(field, '=');

					if (month_equals != NULL && field[0] == 'm' && sscanf(field + 1, "%d", &month) == 1 && month >= 1 && month <= 12)
					{
						snprintf(cell->months[month - 1], PATH_LENGTH, "%s", trimmed(month_equals + 1));
					}
				}
				first = false;
				part = bar != NULL ? bar + 1 : NULL;
			}
			atlas->used[shape][index] = cell->color[0] != '\0';
		}
	}
	free(text);
	// An atlas made before there were small cells: none (its squares stay
	// where they are)
	if (!small_given)
	{
		atlas->small_rows = 0;
	}
	if (atlas->size < 64 || atlas->square < 16 || atlas->tall_width < 8 || atlas->tall_height < 16 || atlas->tall_rows < 0
		|| atlas->small_rows < 0 || (atlas->small_rows > 0 && atlas->small < 8)
		|| atlas->large_rows < 0 || (atlas->large_rows > 0 && atlas->large < 8)
		|| atlas->tall_rows * atlas->tall_height + atlas->small_rows * atlas->small + atlas->large_rows * atlas->large > atlas->size)
	{
		plant_error("'%s': the size and the cells do not fit together\n", atlas->ini_path);
		return false;
	}
	// (the large cells come off the squares' last rows: none of those may
	// be taken)
	for (int i = cell_count(atlas, CELL_SQUARE); i < MAX_CELLS; i++)
	{
		if (atlas->used[CELL_SQUARE][i])
		{
			plant_error("'%s': square%d lies where the large cells are; set large_rows lower\n", atlas->ini_path, i);
			return false;
		}
	}
	return true;
}

static bool atlas_save(const atlas_t *atlas)
{
	FILE *file = fopen(atlas->ini_path, "w");

	if (file == NULL)
	{
		plant_error("Cannot write '%s'\n", atlas->ini_path);
		return false;
	}
	fprintf(file, "; The %s atlas, kept by tools/potop_plant: what is in which cell.\n", atlas->name);
	fprintf(file, "; A cell: its picture, then | m<month> = <picture> for a month's own chosen\n");
	fprintf(file, "; by hand (those named <picture>_m1 .. _m12 beside it are found anyway).\n");
	fprintf(file, "; Take a line out to free its cell; the atlas is made again at the next run.\n");
	fprintf(file, "; Changing the size or the cells moves everything: the plants made before\n");
	fprintf(file, "; then show the wrong pictures until they are made again.\n\n");
	fprintf(file, "size = %d\nsquare = %d\ntall = %dx%d\ntall_rows = %d\n", atlas->size, atlas->square, atlas->tall_width,
		atlas->tall_height, atlas->tall_rows);
	fprintf(file, "small = %d\nsmall_rows = %d\n", atlas->small, atlas->small_rows);
	fprintf(file, "large = %d\nlarge_rows = %d\n", atlas->large, atlas->large_rows);
	fprintf(file, "file = %s\n\n", atlas->file_name);
	for (int shape = 0; shape < CELL_SHAPES; shape++)
	{
		for (int i = 0; i < cell_count(atlas, (cell_shape_t)shape); i++)
		{
			const cell_sources_t *cell = &atlas->cells[shape][i];

			if (!atlas->used[shape][i])
			{
				continue;
			}
			fprintf(file, "%s%d = %s", cell_shape_name((cell_shape_t)shape), i, cell->color);
			for (int m = 0; m < 12; m++)
			{
				if (cell->months[m][0] != '\0')
				{
					fprintf(file, " | m%d = %s", m + 1, cell->months[m]);
				}
			}
			fprintf(file, "\n");
		}
	}
	fclose(file);
	return true;
}

// The cell holding this picture, or a free one of the shape it fits (put
// there; forced_shape: that shape, -1 the one it fits; small: a small one
// rather than a square, if there are any; large: a large one, if there are
// any; chosen: the size the recipe chose, PLANT_CELL_..., moved to a cell of
// that size if it is in another); -1 if the atlas is full. shape_out: the
// cell's shape. Its months chosen by hand: as the picture has them now
static int atlas_place(atlas_t *atlas, const plant_picture_t *picture, int forced_shape, bool small, bool large, int chosen,
	cell_shape_t *shape_out)
{
	int width = 0;
	int height = 0;
	int box[4];
	float anchor;
	uint8_t *pixels;
	cell_shape_t shape;

	for (int s = 0; s < CELL_SHAPES; s++)
	{
		for (int i = 0; i < MAX_CELLS; i++)
		{
			if (atlas->used[s][i] && strcmp(atlas->cells[s][i].color, picture->color) == 0)
			{
				// (asked large, in another: out of there, into a large one;
				// the plants made with it before show the wrong picture until
				// they are made again)
				bool to_large = forced_shape < 0 && large && s != CELL_LARGE && cell_count(atlas, CELL_LARGE) > 0;
				bool to_small = forced_shape < 0 && chosen == PLANT_CELL_SMALL && (s == CELL_SQUARE || s == CELL_LARGE)
					&& cell_count(atlas, CELL_SMALL) > 0;
				bool to_square = forced_shape < 0 && chosen == PLANT_CELL_BIG && (s == CELL_SMALL || s == CELL_LARGE)
					&& cell_count(atlas, CELL_SQUARE) > 0;
				bool to_forced = forced_shape >= 0 && s != forced_shape;

				if (to_large || to_small || to_square || to_forced)
				{
					printf("'%s' moves out of the %s atlas's %s cell %d\n", picture->color, atlas->name, cell_shape_name((cell_shape_t)s), i);
					atlas->used[s][i] = false;
					memset(&atlas->cells[s][i], 0, sizeof(atlas->cells[s][i]));
					continue;
				}
				memcpy(atlas->cells[s][i].months, picture->months, sizeof(picture->months));
				*shape_out = (cell_shape_t)s;
				return i;
			}
		}
	}
	pixels = load_image(picture->color, &width, &height);
	if (pixels == NULL)
	{
		plant_error("Cannot read the picture '%s'\n", picture->color);
		return -1;
	}
	// Its shape as it goes in: what is there of it
	picture_box(pixels, width, height, box, &anchor);
	stbi_image_free(pixels);
	// Long ones (half again as tall as wide) in the tall cells, if there are
	// any; all in the tall ones if there are no square ones (the conifers')
	shape = box[3] >= box[2] * 3 / 2 && atlas->tall_rows > 0 ? CELL_TALL : CELL_SQUARE;
	shape = shape == CELL_SQUARE && cell_count(atlas, CELL_SQUARE) == 0 ? CELL_TALL : shape;
	shape = shape == CELL_SQUARE && small && cell_count(atlas, CELL_SMALL) > 0 ? CELL_SMALL : shape;
	shape = large && cell_count(atlas, CELL_LARGE) > 0 ? CELL_LARGE : shape;
	shape = forced_shape >= 0 ? (cell_shape_t)forced_shape : shape;
	for (int i = 0; i < cell_count(atlas, shape); i++)
	{
		if (!atlas->used[shape][i])
		{
			cell_sources_t *cell = &atlas->cells[shape][i];

			atlas->used[shape][i] = true;
			snprintf(cell->color, sizeof(cell->color), "%s", picture->color);
			memcpy(cell->months, picture->months, sizeof(picture->months));
			printf("'%s' goes in the %s atlas, %s cell %d\n", picture->color, atlas->name, cell_shape_name(shape), i);
			*shape_out = shape;
			return i;
		}
	}
	plant_error("The %s atlas has no free %s cell for '%s' (see %s)\n", atlas->name, cell_shape_name(shape), picture->color,
		atlas->ini_path);
	return -1;
}

// Alpha below this in a picture is taken for none (made pictures come with a
// faint dark haze round what is in them; on the card it would darken the
// cut out edges)
static const int PICTURE_ALPHA_NOISE = 16;

// A picture into a rectangle of the atlas: scaled to fit inside it (kept in
// shape, a margin round it), its bottom middle at the bottom middle (where
// the stem is), averaged down (each atlas texel the mean of the picture's
// texels it covers). Where none of them is there (alpha 0): empty (black,
// bled into later). placed_out: where it went
static void blit_scaled(uint8_t *atlas_pixels, int atlas_size, const int cell[4], const uint8_t *picture, int width, int height,
	int placed_out[4])
{
	int margin = cell[2] / 32 > 2 ? cell[2] / 32 : 2;
	float fit = fminf((float)(cell[2] - 2 * margin) / (float)width, (float)(cell[3] - 2 * margin) / (float)height);
	int out_width = (int)((float)width * fit);
	int out_height = (int)((float)height * fit);
	int x0 = cell[0] + (cell[2] - out_width) / 2;
	int y0 = cell[1] + cell[3] - margin - out_height;

	out_width = out_width < 1 ? 1 : out_width;
	out_height = out_height < 1 ? 1 : out_height;
	for (int y = 0; y < out_height; y++)
	{
		int source_y0 = (int)((float)y / fit);
		int source_y1 = (int)((float)(y + 1) / fit);

		source_y1 = source_y1 > source_y0 ? source_y1 : source_y0 + 1;
		source_y1 = source_y1 < height ? source_y1 : height;
		for (int x = 0; x < out_width; x++)
		{
			int source_x0 = (int)((float)x / fit);
			int source_x1 = (int)((float)(x + 1) / fit);
			float sum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			float weight = 0.0f;
			uint8_t *texel = &atlas_pixels[((size_t)(y0 + y) * (size_t)atlas_size + (size_t)(x0 + x)) * 4];

			source_x1 = source_x1 > source_x0 ? source_x1 : source_x0 + 1;
			source_x1 = source_x1 < width ? source_x1 : width;
			for (int sy = source_y0; sy < source_y1; sy++)
			{
				for (int sx = source_x0; sx < source_x1; sx++)
				{
					const uint8_t *from = &picture[((size_t)sy * (size_t)width + (size_t)sx) * 4];
					// (a faint haze round what is there, as made pictures
					// have it: nothing; the bleeding fills it from the edge)
					float alpha = from[3] >= PICTURE_ALPHA_NOISE ? (float)from[3] / 255.0f : 0.0f;

					// Color weighed by alpha, so the edge does not take the
					// color of what is cut away
					for (int k = 0; k < 3; k++)
					{
						sum[k] += (float)from[k] * alpha;
					}
					sum[3] += alpha * 255.0f;
					weight += alpha;
				}
			}
			{
				float count = (float)((source_x1 - source_x0) * (source_y1 - source_y0));

				for (int k = 0; k < 3; k++)
				{
					texel[k] = weight > 0.0f ? (uint8_t)(sum[k] / weight + 0.5f) : 0;
				}
				texel[3] = (uint8_t)(sum[3] / count + 0.5f);
			}
		}
	}
	placed_out[0] = x0;
	placed_out[1] = y0;
	placed_out[2] = out_width;
	placed_out[3] = out_height;
}

// Transparent texels of a cell take the color of their opaque neighbors,
// spreading out a few texels, so the mipmaps do not darken the edges
static void bleed_cell(uint8_t *pixels, int atlas_size, const int cell[4])
{
	for (int pass = 0; pass < 8; pass++)
	{
		for (int y = cell[1]; y < cell[1] + cell[3]; y++)
		{
			for (int x = cell[0]; x < cell[0] + cell[2]; x++)
			{
				uint8_t *texel = &pixels[((size_t)y * (size_t)atlas_size + (size_t)x) * 4];
				int sum[3] = { 0, 0, 0 };
				int count = 0;

				if (texel[3] > 0 || (texel[0] | texel[1] | texel[2]) != 0)
				{
					continue;
				}
				for (int dy = -1; dy <= 1; dy++)
				{
					for (int dx = -1; dx <= 1; dx++)
					{
						int nx = x + dx;
						int ny = y + dy;
						const uint8_t *neighbor;

						if (nx < cell[0] || ny < cell[1] || nx >= cell[0] + cell[2] || ny >= cell[1] + cell[3])
						{
							continue;
						}
						neighbor = &pixels[((size_t)ny * (size_t)atlas_size + (size_t)nx) * 4];
						if ((neighbor[0] | neighbor[1] | neighbor[2]) != 0)
						{
							sum[0] += neighbor[0];
							sum[1] += neighbor[1];
							sum[2] += neighbor[2];
							count++;
						}
					}
				}
				if (count > 0)
				{
					// 1 instead of 0, so this pass's texels are not taken for
					// empty by the next texel (they spread next pass)
					texel[0] = (uint8_t)(sum[0] / count > 0 ? sum[0] / count : 1);
					texel[1] = (uint8_t)(sum[1] / count > 0 ? sum[1] / count : 1);
					texel[2] = (uint8_t)(sum[2] / count > 0 ? sum[2] / count : 1);
				}
			}
		}
	}
}

// Where a picture's stem is across a box of it (0..1 from the box's left):
// the middle of what is there in the box's bottom few rows
static float stem_anchor(const uint8_t *picture, int width, const int box[4])
{
	int bottom_rows = box[3] * 3 / 100 > 2 ? box[3] * 3 / 100 : 2;
	double stem_sum = 0.0;
	double stem_weight = 0.0;

	for (int y = box[1] + box[3] - bottom_rows; y < box[1] + box[3]; y++)
	{
		for (int x = box[0]; x < box[0] + box[2]; x++)
		{
			float alpha = (float)picture[((size_t)y * (size_t)width + (size_t)x) * 4 + 3];

			stem_sum += ((double)(x - box[0]) + 0.5) * alpha;
			stem_weight += alpha;
		}
	}
	return stem_weight > 0.0 ? (float)(stem_sum / stem_weight / (double)box[2]) : 0.5f;
}

// The cell a picture is in (by its color's path); -1 if none
static int atlas_find(const atlas_t *atlas, const char *color, cell_shape_t *shape_out)
{
	for (int s = 0; s < CELL_SHAPES; s++)
	{
		for (int i = 0; i < MAX_CELLS; i++)
		{
			if (atlas->used[s][i] && strcmp(atlas->cells[s][i].color, color) == 0)
			{
				*shape_out = (cell_shape_t)s;
				return i;
			}
		}
	}
	return -1;
}

// The pictures of other plants that are not there: their cells left empty,
// not an error
static bool missing_allowed;

void plant_atlas_missing_allowed(bool allowed)
{
	missing_allowed = allowed;
}

// The atlas, made again from the cells' pictures. A cell's months are
// pictures in cells of their own (placed with it, atlas_place_months); a
// picture and those it shows in its months (all of one size) are cut to
// the box of what is there in any of them, so that they lie on one
// another exactly on the card; month_cells: each cell's cell for each month
static bool atlas_build(atlas_t *atlas)
{
	size_t texels = (size_t)atlas->size * (size_t)atlas->size;
	typedef struct
	{
		char sources[12][PATH_LENGTH];
		bool own[12];
		int box[4];                     // what is there of its own picture
		int width;
		int height;
		int cut[4];                     // the box it is cut to: its own and its months'
	} cell_build_t;
	cell_build_t *build[CELL_SHAPES] = { NULL, NULL, NULL, NULL };
	bool ok = true;
	int absent_count = 0;

	atlas->pixels = calloc(texels, 4);
	if (atlas->pixels == NULL)
	{
		plant_error("Out of memory for the %s atlas\n", atlas->name);
		return false;
	}
	// Each cell's picture: its size and its box, and its months
	for (int shape = 0; shape < CELL_SHAPES && ok; shape++)
	{
		build[shape] = checked_realloc(NULL, sizeof(cell_build_t) * (size_t)(cell_count(atlas, (cell_shape_t)shape) + 1));
		for (int i = 0; i < cell_count(atlas, (cell_shape_t)shape) && ok; i++)
		{
			cell_build_t *cell = &build[shape][i];
			uint8_t *picture;
			float unused_anchor;

			if (!atlas->used[shape][i])
			{
				continue;
			}
			if (missing_allowed && !file_exists(atlas->cells[shape][i].color))
			{
				atlas->absent[shape][i] = true;
				absent_count++;
				continue;
			}
			resolve_months(atlas->cells[shape][i].color, (const char (*)[PATH_LENGTH])atlas->cells[shape][i].months, cell->sources, cell->own);
			picture = load_image(atlas->cells[shape][i].color, &cell->width, &cell->height);
			if (picture == NULL)
			{
				ok = false;
				break;
			}
			picture_box(picture, cell->width, cell->height, cell->box, &unused_anchor);
			memcpy(cell->cut, cell->box, sizeof(cell->box));
			stbi_image_free(picture);
		}
	}
	if (!ok)
	{
		for (int shape = 0; shape < CELL_SHAPES; shape++)
		{
			free(build[shape]);
		}
		return false;
	}
	if (absent_count > 0)
	{
		printf("The %s atlas: %d pictures it lists are not there, their cells left empty\n", atlas->name, absent_count);
	}
	// Each cell's months: the cells that show them, and the box round all
	// of them, which each of them is cut to
	for (int shape = 0; shape < CELL_SHAPES && ok; shape++)
	{
		for (int i = 0; i < cell_count(atlas, (cell_shape_t)shape) && ok; i++)
		{
			const cell_build_t *cell = &build[shape][i];
			int members[12];
			int around[4];

			if (!atlas->used[shape][i] || atlas->absent[shape][i])
			{
				continue;
			}
			memcpy(around, cell->box, sizeof(around));
			for (int m = 0; m < 12; m++)
			{
				cell_shape_t member_shape;
				int member = atlas_find(atlas, cell->sources[m], &member_shape);

				// Not in the atlas (or of another shape): the cell itself
				members[m] = member >= 0 && member_shape == (cell_shape_t)shape && !atlas->absent[shape][member] ? member : i;
				atlas->month_cells[shape][i][m] = members[m];
				if (members[m] != i)
				{
					const cell_build_t *other = &build[shape][members[m]];
					int right = around[0] + around[2] > other->box[0] + other->box[2] ? around[0] + around[2] : other->box[0] + other->box[2];
					int bottom = around[1] + around[3] > other->box[1] + other->box[3] ? around[1] + around[3] : other->box[1] + other->box[3];

					if (other->width != cell->width || other->height != cell->height)
					{
						plant_error("The months' pictures of '%s' are not all of one size ('%s' is %dx%d, '%s' %dx%d)\n",
							atlas->cells[shape][i].color, atlas->cells[shape][i].color, cell->width, cell->height, cell->sources[m],
							other->width, other->height);
						ok = false;
						break;
					}
					around[0] = around[0] < other->box[0] ? around[0] : other->box[0];
					around[1] = around[1] < other->box[1] ? around[1] : other->box[1];
					around[2] = right - around[0];
					around[3] = bottom - around[1];
				}
			}
			for (int m = 0; m < 12 && ok; m++)
			{
				cell_build_t *member = &build[shape][members[m]];
				int right = member->cut[0] + member->cut[2] > around[0] + around[2] ? member->cut[0] + member->cut[2] : around[0] + around[2];
				int bottom = member->cut[1] + member->cut[3] > around[1] + around[3] ? member->cut[1] + member->cut[3] : around[1] + around[3];

				member->cut[0] = member->cut[0] < around[0] ? member->cut[0] : around[0];
				member->cut[1] = member->cut[1] < around[1] ? member->cut[1] : around[1];
				member->cut[2] = right - member->cut[0];
				member->cut[3] = bottom - member->cut[1];
			}
		}
	}
	// The pictures in, each cut to its box
	for (int shape = 0; shape < CELL_SHAPES && ok; shape++)
	{
		for (int i = 0; i < cell_count(atlas, (cell_shape_t)shape) && ok; i++)
		{
			const cell_build_t *cell = &build[shape][i];
			int width = 0;
			int height = 0;
			uint8_t *picture;
			uint8_t *cropped;
			int rectangle[4];

			if (!atlas->used[shape][i] || atlas->absent[shape][i])
			{
				continue;
			}
			picture = load_image(atlas->cells[shape][i].color, &width, &height);
			if (picture == NULL)
			{
				ok = false;
				break;
			}
			cell_rectangle(atlas, (cell_shape_t)shape, i, rectangle);
			atlas->anchor[shape][i] = stem_anchor(picture, width, cell->cut);
			cropped = picture_crop(picture, width, cell->cut);
			blit_scaled(atlas->pixels, atlas->size, rectangle, cropped, cell->cut[2], cell->cut[3], atlas->placed[shape][i]);
			free(cropped);
			stbi_image_free(picture);
			bleed_cell(atlas->pixels, atlas->size, rectangle);
		}
	}
	for (int shape = 0; shape < CELL_SHAPES; shape++)
	{
		free(build[shape]);
	}
	return ok;
}

// FNV-1a, 64 bits
static uint64_t hash_bytes(uint64_t hash, const uint8_t *bytes, size_t count)
{
	for (size_t i = 0; i < count; i++)
	{
		hash = (hash ^ bytes[i]) * 1099511628211ull;
	}
	return hash;
}

// The next level down: each texel the mean of four, the color weighed by
// alpha (so the cut away does not bleed in)
static uint8_t *level_down(const uint8_t *pixels, int width, int height, int *width_out, int *height_out)
{
	int next_width = width > 1 ? width / 2 : 1;
	int next_height = height > 1 ? height / 2 : 1;
	uint8_t *next = checked_realloc(NULL, (size_t)next_width * (size_t)next_height * 4);

	for (int y = 0; y < next_height; y++)
	{
		for (int x = 0; x < next_width; x++)
		{
			float sum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			float weight = 0.0f;
			uint8_t *texel = &next[((size_t)y * (size_t)next_width + (size_t)x) * 4];

			for (int dy = 0; dy < 2; dy++)
			{
				for (int dx = 0; dx < 2; dx++)
				{
					int sx = x * 2 + dx < width ? x * 2 + dx : width - 1;
					int sy = y * 2 + dy < height ? y * 2 + dy : height - 1;
					const uint8_t *from = &pixels[((size_t)sy * (size_t)width + (size_t)sx) * 4];
					float alpha = (float)from[3] / 255.0f + 1.0f / 1024.0f;

					for (int k = 0; k < 3; k++)
					{
						sum[k] += (float)from[k] * alpha;
					}
					sum[3] += (float)from[3];
					weight += alpha;
				}
			}
			for (int k = 0; k < 3; k++)
			{
				texel[k] = (uint8_t)(sum[k] / weight + 0.5f);
			}
			texel[3] = (uint8_t)(sum[3] / 4.0f + 0.5f);
		}
	}
	*width_out = next_width;
	*height_out = next_height;
	return next;
}

// BC7 encoding, a share of the block rows each thread
typedef struct
{
	const uint8_t *pixels;
	int width;
	int height;
	int first_row;
	int row_count;
	uint8_t *blocks;
} encode_job_t;

static bc7enc_compress_block_params encode_parameters;

static void *encode_rows(void *argument)
{
	const encode_job_t *job = argument;
	int blocks_across = (job->width + 3) / 4;

	for (int by = job->first_row; by < job->first_row + job->row_count; by++)
	{
		for (int bx = 0; bx < blocks_across; bx++)
		{
			uint8_t texels[16 * 4];

			for (int y = 0; y < 4; y++)
			{
				int source_y = by * 4 + y < job->height ? by * 4 + y : job->height - 1;

				for (int x = 0; x < 4; x++)
				{
					int source_x = bx * 4 + x < job->width ? bx * 4 + x : job->width - 1;

					memcpy(&texels[(y * 4 + x) * 4], &job->pixels[((size_t)source_y * (size_t)job->width + (size_t)source_x) * 4], 4);
				}
			}
			bc7enc_compress_block(&job->blocks[((size_t)by * (size_t)blocks_across + (size_t)bx) * 16], texels, &encode_parameters);
		}
	}
	return NULL;
}

static void encode_bc7(const uint8_t *pixels, int width, int height, uint8_t *blocks_out)
{
	static bool initialized = false;
	int rows = (height + 3) / 4;
	long processors = SDL_GetNumLogicalCPUCores();
	int thread_count = processors < 1 ? 1 : (processors > 32 ? 32 : (int)processors);
	pthread_t threads[32];
	encode_job_t jobs[32];
	int started = 0;

	if (!initialized)
	{
		bc7enc_compress_block_init();
		memset(&encode_parameters, 0, sizeof(encode_parameters));
		encode_parameters.m_max_partitions_mode = BC7ENC_MAX_PARTITIONS1;
		encode_parameters.m_try_least_squares = BC7ENC_TRUE;
		encode_parameters.m_mode_partition_estimation_filterbank = BC7ENC_TRUE;
		encode_parameters.m_use_mode5_for_alpha = BC7ENC_TRUE;
		encode_parameters.m_use_mode7_for_alpha = BC7ENC_TRUE;
		for (int k = 0; k < 4; k++)
		{
			encode_parameters.m_weights[k] = 1;
		}
		initialized = true;
	}
	thread_count = thread_count < rows ? thread_count : rows;
	for (int t = 0; t < thread_count; t++)
	{
		jobs[t].pixels = pixels;
		jobs[t].width = width;
		jobs[t].height = height;
		jobs[t].first_row = rows * t / thread_count;
		jobs[t].row_count = rows * (t + 1) / thread_count - jobs[t].first_row;
		jobs[t].blocks = blocks_out;
		if (t > 0 && pthread_create(&threads[t], NULL, encode_rows, &jobs[t]) == 0)
		{
			started |= 1 << t;
		}
		else if (t > 0)
		{
			encode_rows(&jobs[t]);
		}
	}
	encode_rows(&jobs[0]);
	for (int t = 1; t < thread_count; t++)
	{
		if (started & (1 << t))
		{
			pthread_join(threads[t], NULL);
		}
	}
}

static size_t level_bytes(int width, int height)
{
	return (size_t)((width + 3) / 4) * (size_t)((height + 3) / 4) * 16;
}

// Its file (engine/plant_atlas_file.h): written if what it is made from
// changed
static bool atlas_write_file(const atlas_t *atlas)
{
	char path[PATH_LENGTH * 2];
	plant_atlas_file_header_t header;
	uint64_t hash = 14695981039346656037ull;
	int level_count = 1;
	size_t total = 0;
	uint8_t *data;
	size_t offset = 0;
	FILE *file;

	_Static_assert(sizeof(plant_atlas_file_header_t) == 148, "the DDS header with DX10 is 148 bytes");
	hash = hash_bytes(hash, atlas->pixels, (size_t)atlas->size * (size_t)atlas->size * 4);
	snprintf(path, sizeof(path), "%s/%s", atlas->data_directory, atlas->file_name);
	// The same as it is: left alone
	file = fopen(path, "rb");
	if (file != NULL)
	{
		plant_atlas_file_header_t old;
		bool same = fread(&old, sizeof(old), 1, file) == 1 && old.tag == PLANT_ATLAS_TAG && old.hash[0] == (uint32_t)hash
			&& old.hash[1] == (uint32_t)(hash >> 32) && (int)old.width == atlas->size;

		fclose(file);
		if (same)
		{
			return true;
		}
	}
	for (int size = atlas->size; size > 1; size /= 2)
	{
		level_count++;
	}
	for (int k = 0, size = atlas->size; k < level_count; k++, size = size > 1 ? size / 2 : 1)
	{
		total += level_bytes(size, size);
	}
	data = checked_realloc(NULL, total);
	printf("Compressing the %s atlas (%dx%d, BC7)...\n", atlas->name, atlas->size, atlas->size);
	fflush(stdout);
	{
		const uint8_t *level = atlas->pixels;
		uint8_t *owned = NULL;
		int width = atlas->size;
		int height = atlas->size;

		for (int k = 0; k < level_count; k++)
		{
			encode_bc7(level, width, height, data + offset);
			offset += level_bytes(width, height);
			if (k + 1 < level_count)
			{
				uint8_t *next = level_down(level, width, height, &width, &height);

				free(owned);
				owned = next;
				level = next;
			}
		}
		free(owned);
	}
	memset(&header, 0, sizeof(header));
	memcpy(header.magic, "DDS ", 4);
	header.header_size = 124;
	header.flags = 0x1u | 0x2u | 0x4u | 0x1000u | 0x20000u | 0x80000u;
	header.height = (uint32_t)atlas->size;
	header.width = (uint32_t)atlas->size;
	header.linear_size = (uint32_t)level_bytes(atlas->size, atlas->size);
	header.level_count = (uint32_t)level_count;
	header.tag = PLANT_ATLAS_TAG;
	header.hash[0] = (uint32_t)hash;
	header.hash[1] = (uint32_t)(hash >> 32);
	header.format_size = 32;
	header.format_flags = 0x4u;
	memcpy(&header.four_cc, "DX10", 4);
	header.caps = 0x1000u | 0x400000u | 0x8u;
	header.dxgi_format = PLANT_ATLAS_DXGI_BC7_UNORM;
	header.resource_dimension = PLANT_ATLAS_DIMENSION_TEXTURE_2D;
	header.layer_count = 1;
	file = fopen(path, "wb");
	if (file == NULL)
	{
		plant_error("Cannot write '%s'\n", path);
		free(data);
		return false;
	}
	fwrite(&header, sizeof(header), 1, file);
	fwrite(data, 1, total, file);
	fclose(file);
	free(data);
	printf("Wrote %s\n", path);
	return true;
}

// Where in the atlas (0..1) a cell's picture is: u0, v0, u1, v1 (v0 the
// top), and its shape (width over height)
typedef struct
{
	float uv[4];
	float aspect;
	float anchor;                       // where its stem is across it (0..1 from u0)
} cell_place_t;

static cell_place_t atlas_cell_place(const atlas_t *atlas, cell_shape_t shape, int index)
{
	const int *placed = atlas->placed[shape][index];
	float size = (float)atlas->size;
	cell_place_t place;

	place.uv[0] = (float)placed[0] / size;
	place.uv[1] = (float)placed[1] / size;
	place.uv[2] = (float)(placed[0] + placed[2]) / size;
	place.uv[3] = (float)(placed[1] + placed[3]) / size;
	place.aspect = placed[3] > 0 ? (float)placed[2] / (float)placed[3] : 1.0f;
	place.anchor = atlas->anchor[shape][index];
	return place;
}

// ---------------------------------------------------------------------------
// The mesh being built: one set of vertices, a list of triangles per material

typedef struct
{
	object_file_vertex_t *vertices;
	size_t vertex_count;
	size_t vertex_capacity;
	uint32_t *indices[MATERIAL_COUNT];
	size_t index_count[MATERIAL_COUNT];
	size_t index_capacity[MATERIAL_COUNT];
	vec3 minimum;
	vec3 maximum;
	// Each bark triangle's level (a tree's: 1 the trunk's branches, 2 theirs,
	// ...; BARK_LEVEL_STALK fruit stalks), set before it is added: the
	// levels of detail drop them deepest first (finish_lods)
	uint8_t bark_level;
	uint8_t *bark_levels;
	size_t bark_levels_capacity;
	// Each foliage triangle's rank in thinning (0 kept longest), set before
	// it is added: a needle cone's strips ranked so that any first share of
	// them is spread evenly round it (finish_lods)
	uint8_t foliage_rank;
	uint8_t *foliage_ranks;
	size_t foliage_ranks_capacity;
	// Each foliage triangle's twig (its cards crossed: one twig, kept or
	// left out whole by a level of detail of its own, grow_lod), while one
	// is being added (foliage_group_held); else FOLIAGE_NO_GROUP
	uint32_t foliage_group;
	bool foliage_group_held;
	uint32_t *foliage_groups;
	size_t foliage_groups_capacity;
	// What each vertex is on the plant (object_file_plant_vertex_t), one per
	// vertex: the next ones added take plant_along, plant_random and
	// plant_extra (their height and a card's place in the crown are filled
	// in at the end, finish_plant_vertices)
	object_file_plant_vertex_t *plant_vertices;
	float plant_along;
	float plant_random;
	float plant_extra;
	// The snow baked in (OBJECT_FILE_SNOW), one per vertex; NULL: none
	object_file_snow_vertex_t *snow_vertices;
	// Written into the materials (OBJECT_MATERIAL_LODS, _SHUFFLED)
	bool lods[MATERIAL_COUNT];
	bool shuffled[MATERIAL_COUNT];
	uint32_t lod_index_count[MATERIAL_COUNT][3];
	// The wood, branch by branch (plant_bone_t)
	plant_bone_t *bones;
	size_t bone_count;
	size_t bone_capacity;
	bool herb;                         // a herb's (written: its trunk material a browner plain color, its stalks' rings)
	// Written (write_pobj): the levels of detail of their own after each
	// material's own indices, so many each (OBJECT_MATERIAL_LOD_MESHES;
	// index_count the material's own), and their distances
	bool lod_meshes;
	bool leaves_fewer;                 // a small plant's level of detail being grown: its strips' rows only so many of (leaf_rows), all their vertices added all the same
	float leaf_rows;                   // ...this share of them (0: one flat piece)
	bool lod_mesh_of[MATERIAL_COUNT];  // or of that material alone (a tree's wood at half its sides: plant_mesh_t's wood_levels)
	size_t lod_mesh_index_count[MATERIAL_COUNT][3];
	float lod_meters[3];
	float impostor_meters;
	// Written: the foliage at level of detail 2 as triangles (add_leaf_triangles;
	// NULL: none), a material of their own
	uint32_t *leaf_triangle_indices;
	size_t leaf_triangle_index_count;
	size_t leaf_triangle_far_index_count; // after those: level of detail 3's, fewer and larger (0: none)
	// ...and its wood there as prisms (add_far_wood)
	uint32_t *far_wood_indices;
	size_t far_wood_index_count;
	size_t far_trunk_index_count;      // after those: the trunk's alone, level of detail 3's (0: none)
} mesh_t;

#define BARK_LEVEL_STALK 255
#define FOLIAGE_NO_GROUP 0xFFFFFFFFu

// 0..1 from a number, without touching the plant's random sequence (a
// card's own number for the seasons: the shapes stay as the seed grows them)
static float hash_unit(uint32_t value)
{
	value ^= value >> 16;
	value *= 0x7feb352du;
	value ^= value >> 15;
	value *= 0x846ca68bu;
	value ^= value >> 16;
	return (float)(value >> 8) * (1.0f / 16777216.0f);
}

// tangent: the way u grows; bitangent: the way v grows (its sign is kept)
static uint32_t add_vertex(mesh_t *mesh, vec3 position, vec3 normal, vec3 tangent, vec3 bitangent, float u, float v)
{
	object_file_vertex_t *vertex;

	if (mesh->vertex_count == mesh->vertex_capacity)
	{
		mesh->vertex_capacity = mesh->vertex_capacity > 0 ? mesh->vertex_capacity * 2 : 4096;
		mesh->vertices = checked_realloc(mesh->vertices, mesh->vertex_capacity * sizeof(object_file_vertex_t));
		mesh->plant_vertices = checked_realloc(mesh->plant_vertices, mesh->vertex_capacity * sizeof(object_file_plant_vertex_t));
	}
	mesh->plant_vertices[mesh->vertex_count].along = mesh->plant_along;
	mesh->plant_vertices[mesh->vertex_count].height = 0.0f;
	mesh->plant_vertices[mesh->vertex_count].random = mesh->plant_random;
	mesh->plant_vertices[mesh->vertex_count].extra = mesh->plant_extra;
	normal = normalized(normal);
	// The tangent square to the normal (Gram-Schmidt)
	tangent = normalized(sub(tangent, scale(normal, dot(normal, tangent))));
	vertex = &mesh->vertices[mesh->vertex_count];
	memcpy(vertex->position, &position, sizeof(float) * 3);
	memcpy(vertex->normal, &normal, sizeof(float) * 3);
	memcpy(vertex->tangent, &tangent, sizeof(float) * 3);
	vertex->tangent[3] = dot(cross(normal, tangent), bitangent) >= 0.0f ? 1.0f : -1.0f;
	vertex->uv[0] = u;
	vertex->uv[1] = v;
	if (mesh->vertex_count == 0)
	{
		mesh->minimum = position;
		mesh->maximum = position;
	}
	mesh->minimum = v3(fminf(mesh->minimum.x, position.x), fminf(mesh->minimum.y, position.y), fminf(mesh->minimum.z, position.z));
	mesh->maximum = v3(fmaxf(mesh->maximum.x, position.x), fmaxf(mesh->maximum.y, position.y), fmaxf(mesh->maximum.z, position.z));
	return (uint32_t)mesh->vertex_count++;
}

static void add_triangle(mesh_t *mesh, int material, uint32_t a, uint32_t b, uint32_t c)
{
	if (mesh->index_count[material] + 3 > mesh->index_capacity[material])
	{
		mesh->index_capacity[material] = mesh->index_capacity[material] > 0 ? mesh->index_capacity[material] * 2 : 4096;
		mesh->indices[material] = checked_realloc(mesh->indices[material], mesh->index_capacity[material] * sizeof(uint32_t));
	}
	mesh->indices[material][mesh->index_count[material]++] = a;
	mesh->indices[material][mesh->index_count[material]++] = b;
	mesh->indices[material][mesh->index_count[material]++] = c;
	if (material == MATERIAL_BARK)
	{
		size_t triangle = mesh->index_count[material] / 3 - 1;

		if (triangle >= mesh->bark_levels_capacity)
		{
			mesh->bark_levels_capacity = mesh->bark_levels_capacity > 0 ? mesh->bark_levels_capacity * 2 : 4096;
			mesh->bark_levels = checked_realloc(mesh->bark_levels, mesh->bark_levels_capacity);
		}
		mesh->bark_levels[triangle] = mesh->bark_level;
	}
	if (material == MATERIAL_FOLIAGE)
	{
		size_t triangle = mesh->index_count[material] / 3 - 1;

		if (triangle >= mesh->foliage_ranks_capacity)
		{
			mesh->foliage_ranks_capacity = mesh->foliage_ranks_capacity > 0 ? mesh->foliage_ranks_capacity * 2 : 4096;
			mesh->foliage_ranks = checked_realloc(mesh->foliage_ranks, mesh->foliage_ranks_capacity);
		}
		mesh->foliage_ranks[triangle] = mesh->foliage_rank;
		if (triangle >= mesh->foliage_groups_capacity)
		{
			mesh->foliage_groups_capacity = mesh->foliage_groups_capacity > 0 ? mesh->foliage_groups_capacity * 2 : 4096;
			mesh->foliage_groups = checked_realloc(mesh->foliage_groups, mesh->foliage_groups_capacity * sizeof(uint32_t));
		}
		mesh->foliage_groups[triangle] = mesh->foliage_group_held ? mesh->foliage_group : FOLIAGE_NO_GROUP;
	}
}

// The tangent's w is the bitangent's sign; its size is how lit the vertex
// is (object.frag: 1 as it was, less in the shade of a crown; above 1 a
// little brighter). Each card a little lighter or darker than the next, so
// a crown seen from afar shows its clumps rather than one flat green
static void shade_vertices(mesh_t *mesh, uint32_t first, uint32_t count, float shade)
{
	for (uint32_t i = first; i < first + count && i < mesh->vertex_count; i++)
	{
		mesh->vertices[i].tangent[3] *= shade;
	}
}

// A card: a picture of the atlas on a quad, its foot (the picture's stem,
// at the bottom) at base, along its length (bottom to top), across its width; lit
// with normal, not by its own facing (cards lit by their facing look flat
// and flicker as the plant turns: they take the crown's outward direction,
// or the sky's).
//
// The foliage is marked OBJECT_MATERIAL_LIGHTING_NORMALS, so the game lights
// a card's back as its front (a real leaf's back has its normal turned
// round). Each card's front still faces the way its normal does, for an
// older game that turns them round all the same: mirrored to turn it round
// (a leaf mirrored is still a leaf)
static void add_card(mesh_t *mesh, vec3 base, vec3 along, vec3 across, vec3 normal, const cell_place_t *place)
{
	vec3 left;
	vec3 right;
	uint32_t a;
	uint32_t b;
	uint32_t c;
	uint32_t d;
	vec3 down = scale(along, -1.0f);

	if (dot(cross(across, along), normal) < 0.0f)
	{
		across = scale(across, -1.0f);
	}
	// The stem on base, the picture's sides as far from it as they are
	left = scale(across, -place->anchor);
	right = scale(across, 1.0f - place->anchor);
	// Its own number, its foot and its tip (for the seasons, the new growth)
	mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 17u);
	mesh->plant_extra = 0.0f;
	mesh->plant_along = 0.0f;
	a = add_vertex(mesh, add(base, left), normal, across, down, place->uv[0], place->uv[3]);
	b = add_vertex(mesh, add(base, right), normal, across, down, place->uv[2], place->uv[3]);
	mesh->plant_along = 1.0f;
	c = add_vertex(mesh, add(add(base, right), along), normal, across, down, place->uv[2], place->uv[1]);
	d = add_vertex(mesh, add(add(base, left), along), normal, across, down, place->uv[0], place->uv[1]);
	mesh->plant_along = 0.0f;
	add_triangle(mesh, MATERIAL_FOLIAGE, a, b, c);
	add_triangle(mesh, MATERIAL_FOLIAGE, a, c, d);
	shade_vertices(mesh, a, 4, random_between(0.8f, 1.12f));
}

// A card of a picture, its width from the picture's shape
static void add_picture(mesh_t *mesh, vec3 base, vec3 along_unit, vec3 across_unit, float length, vec3 normal, const cell_place_t *place)
{
	add_card(mesh, base, scale(along_unit, length), scale(across_unit, length * place->aspect), normal, place);
}

// A strip of cards along a bent line (a fern's frond): the picture cut in
// as many pieces along its length, each piece on one segment
// The same folded along its middle, a V (fold: its edges up its face's way
// this much of its half width); folded, each piece is two cards, a half
// each side of the middle
// A strip's vertices all of one handedness (the tangent's w +1): the
// foliage's carries its shade in its size (plant.frag takes the size, the
// sign only matters to a normal map, which leaves have none of). Worked out
// at each point (add_vertex) it flipped where an arching strip's way along
// crossed its normal (the crown's, not its face's), and the shade, taken
// after it was blended across a triangle, went through 0 there: a dark band
// across the leaf
static void strip_one_handed(mesh_t *mesh, uint32_t first_vertex)
{
	for (size_t i = first_vertex; i < mesh->vertex_count; i++)
	{
		mesh->vertices[i].tangent[3] = 1.0f;
	}
}

//
// Whether a strip of so many rows has triangles at this one (the first and
// the last always): all of them, or at a level of detail (leaves_fewer)
// that share, evenly
static bool strip_row_kept(const mesh_t *mesh, int row, int count)
{
	int pieces = (int)lroundf((float)(count - 1) * mesh->leaf_rows);

	if (!mesh->leaves_fewer || row == 0 || row == count - 1)
	{
		return true;
	}
	pieces = pieces < 1 ? 1 : pieces;
	for (int j = 1; j < pieces; j++)
	{
		if ((int)lroundf((float)j * (float)(count - 1) / (float)pieces) == row)
		{
			return true;
		}
	}
	return false;
}

static void add_folded_strip(mesh_t *mesh, const vec3 *points, int count, vec3 across_unit, float width, vec3 normal,
	const cell_place_t *place, float fold)
{
	uint32_t previous_left = 0;
	uint32_t previous_right = 0;
	uint32_t previous_middle = 0;
	uint32_t first_vertex = (uint32_t)mesh->vertex_count;
	vec3 side = across_unit;

	// Its face the normal's way, once for all of it (by where it goes on the
	// whole: decided at each point, an arching one flipped over where it
	// turns down, twisted into a bow tie there)
	if (count > 1 && dot(cross(side, sub(points[count - 1], points[0])), normal) < 0.0f)
	{
		side = scale(side, -1.0f);
	}
	if (fold > 0.0f && count > 1)
	{
		vec3 face = normalized(cross(side, sub(points[count - 1], points[0])));
		vec3 lift = scale(face, fminf(fold, 1.0f) * width * 0.5f);

		for (int i = 0; i < count; i++)
		{
			float t = (float)i / (float)(count - 1);
			float v = place->uv[3] + (place->uv[1] - place->uv[3]) * t;
			vec3 along = i + 1 < count ? sub(points[i + 1], points[i]) : sub(points[i], points[i - 1]);
			// (the edges come in a little as they rise: as wide across)
			vec3 half = scale(side, width * 0.5f * sqrtf(fmaxf(1.0f - fminf(fold, 1.0f) * fminf(fold, 1.0f) * 0.5f, 0.3f)));
			uint32_t left;
			uint32_t middle;
			uint32_t right;

			if (i == 0)
			{
				mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 17u);
				mesh->plant_extra = 0.0f;
			}
			mesh->plant_along = t;
			left = add_vertex(mesh, add(sub(points[i], half), lift), normal, side, scale(along, -1.0f), place->uv[0], v);
			middle = add_vertex(mesh, points[i], normal, side, scale(along, -1.0f), (place->uv[0] + place->uv[2]) * 0.5f, v);
			right = add_vertex(mesh, add(add(points[i], half), lift), normal, side, scale(along, -1.0f), place->uv[2], v);
			if (!strip_row_kept(mesh, i, count))
			{
				continue;
			}
			// (one flat piece, edge to edge, its fold gone)
			if (i > 0 && mesh->leaves_fewer && mesh->leaf_rows <= 0.0f)
			{
				add_triangle(mesh, MATERIAL_FOLIAGE, previous_left, previous_right, right);
				add_triangle(mesh, MATERIAL_FOLIAGE, previous_left, right, left);
			}
			else if (i > 0)
			{
				add_triangle(mesh, MATERIAL_FOLIAGE, previous_left, previous_middle, middle);
				add_triangle(mesh, MATERIAL_FOLIAGE, previous_left, middle, left);
				add_triangle(mesh, MATERIAL_FOLIAGE, previous_middle, previous_right, right);
				add_triangle(mesh, MATERIAL_FOLIAGE, previous_middle, right, middle);
			}
			previous_left = left;
			previous_middle = middle;
			previous_right = right;
		}
		strip_one_handed(mesh, first_vertex);
		shade_vertices(mesh, previous_right + 1 - 3 * (uint32_t)count, 3 * (uint32_t)count, random_between(0.85f, 1.1f));
		return;
	}
	for (int i = 0; i < count; i++)
	{
		float t = (float)i / (float)(count - 1);
		float v = place->uv[3] + (place->uv[1] - place->uv[3]) * t;
		vec3 along = i + 1 < count ? sub(points[i + 1], points[i]) : sub(points[i], points[i - 1]);
		vec3 half;
		uint32_t left;
		uint32_t right;

		half = scale(side, width * 0.5f);
		if (i == 0)
		{
			mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 17u);
			mesh->plant_extra = 0.0f;
		}
		mesh->plant_along = t;
		left = add_vertex(mesh, sub(points[i], half), normal, side, scale(along, -1.0f), place->uv[0], v);
		right = add_vertex(mesh, add(points[i], half), normal, side, scale(along, -1.0f), place->uv[2], v);
		if (!strip_row_kept(mesh, i, count))
		{
			continue;
		}
		if (i > 0)
		{
			add_triangle(mesh, MATERIAL_FOLIAGE, previous_left, previous_right, right);
			add_triangle(mesh, MATERIAL_FOLIAGE, previous_left, right, left);
		}
		previous_left = left;
		previous_right = right;
	}
	if (count > 0)
	{
		strip_one_handed(mesh, first_vertex);
		shade_vertices(mesh, previous_right + 1 - 2 * (uint32_t)count, 2 * (uint32_t)count, random_between(0.85f, 1.1f));
	}
}

static void add_strip(mesh_t *mesh, const vec3 *points, int count, vec3 across_unit, float width, vec3 normal, const cell_place_t *place)
{
	add_folded_strip(mesh, points, count, across_unit, width, normal, place, 0.0f);
}

#define CUP_COLUMNS 7

// A leaf along a bent line, cupped across its width: its edges up its
// face's way (cup: this much of its half width at its middle), its rims
// wavy (ruffle: up and down along them as much of its half width), the
// picture across it as on a strip
static void add_cupped_leaf(mesh_t *mesh, const vec3 *points, int count, vec3 across_unit, float width, vec3 normal,
	const cell_place_t *place, float cup, float ruffle)
{
	uint32_t first_vertex = (uint32_t)mesh->vertex_count;
	vec3 side = across_unit;
	vec3 face;
	float phase[2] = { random_between(0.0f, 2.0f * PI_F), random_between(0.0f, 2.0f * PI_F) };
	float waves = random_between(2.5f, 4.0f);

	if (count < 2)
	{
		return;
	}
	if (dot(cross(side, sub(points[count - 1], points[0])), normal) < 0.0f)
	{
		side = scale(side, -1.0f);
	}
	face = normalized(cross(side, sub(points[count - 1], points[0])));
	mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 17u);
	mesh->plant_extra = 0.0f;
	for (int i = 0; i < count; i++)
	{
		float t = (float)i / (float)(count - 1);
		float v = place->uv[3] + (place->uv[1] - place->uv[3]) * t;
		vec3 along = i + 1 < count ? sub(points[i + 1], points[i]) : sub(points[i], points[i - 1]);
		// (cupped most at its middle, less at its foot and tip)
		float cup_here = fminf(fmaxf(cup, 0.0f), 1.0f) * (0.35f + 0.65f * sinf(PI_F * fminf(t * 1.15f, 1.0f)));

		mesh->plant_along = t;
		for (int j = 0; j < CUP_COLUMNS; j++)
		{
			float x = (float)j / (float)(CUP_COLUMNS - 1) * 2.0f - 1.0f;
			float u = place->uv[0] + (place->uv[2] - place->uv[0]) * (x + 1.0f) * 0.5f;
			// (its edges in a little as they rise: about as wide across)
			float out = x * width * 0.5f * (1.0f - 0.25f * cup_here * x * x);
			float lift = cup_here * width * 0.5f * x * x;
			float wave = ruffle * width * 0.5f * 0.25f * x * x * x * x * sinf(phase[x < 0.0f ? 0 : 1] + t * waves * 2.0f * PI_F);
			vec3 point = add(add(points[i], scale(side, out)), scale(face, lift + wave));
			uint32_t vertex = add_vertex(mesh, point, normal, side, scale(along, -1.0f), u, v);

			if (i > 0 && j > 0)
			{
				add_triangle(mesh, MATERIAL_FOLIAGE, vertex - CUP_COLUMNS - 1, vertex - CUP_COLUMNS, vertex);
				add_triangle(mesh, MATERIAL_FOLIAGE, vertex - CUP_COLUMNS - 1, vertex, vertex - 1);
			}
		}
	}
	strip_one_handed(mesh, first_vertex);
	shade_vertices(mesh, first_vertex, (uint32_t)mesh->vertex_count - first_vertex, random_between(0.85f, 1.1f));
}

// ---------------------------------------------------------------------------
// Growing

#define MAX_POINTS 64

typedef struct bough bough_t;

typedef struct
{
	const plant_kind_t *kind;
	mesh_t mesh;
	// The boughs (kind branch_cards), for the snow baked in (bake_snow)
	bough_t *boughs;
	int bough_count;
	int bough_capacity;
	float height;
	float bark_meters;
	float leaf_size;
	cell_place_t leaves[MAX_SOURCES];
	int leaf_count;
	cell_place_t twigs[MAX_SOURCES];
	int twig_count;
	cell_place_t heads[MAX_SOURCES];
	int head_count;
	// Each head's picture from below (name_under.png beside it; a cup's)
	cell_place_t heads_under[MAX_SOURCES];
	bool head_has_under[MAX_SOURCES];
	vec3 crown_center;
	// Twigs and leaves together (--twig-share), leaves along the other branches (--loose-leaves)
	float twig_share;
	float loose_leaves;
	// Fruit (--fruit ...)
	cell_place_t fruits[MAX_SOURCES];
	int fruit_count;
	fruit_shape_t fruit_shape;
	float fruit_length;
	float fruit_width;                  // 0: from the picture
	fruit_hang_t fruit_hang;
	fruit_zone_t fruit_zone;
	float fruit_stalk;
	int cluster_minimum;
	int cluster_maximum;
	float fruit_per_branch;
	bool no_top_leader;                 // the trunk ends at its top (--top-leader 0)
	float twig_arch;                    // curved twigs: their sides bent down this much of their width (0: a little)
	float twig_roll;                    // curved twigs: each turned round its own line up to this much either way (radians; 0: none)
	float twig_density;                 // trees with twigs: twigs a meter along the branches (0: the kind's)
	float twig_size;                    // trees with twigs: every twig this long, meters (0: as long as the branch it stands for)
	float twig_floor;                   // ... but never shorter than this (the finest branches' length, the tree's middling one's)
	float branch_flat;                  // trees: branches out of lying ones only to their sides, level (0: all round them; 1: flat)
	float leader_children;              // trees: the leading branch, and those out of it: this share of the branches others have (1: as many)
	float children_share;               // ... the share of the one growing now (1 but on the leader)
	float twig_gap;                     // trees with twigs: no bare stretch longer than this on a branch (meters; 0: any)
	float fruit_bunch;                  // 0: a cluster's stalks from one point, fanned; above: packed on a short hanging stalk
	float fruit_tip;                    // 0: fruit anywhere on a finest branch's outer part; 1: at its tip
	float fruit_open;                   // bolls: how many of them are open (0..1)
	int fruits_grown;
	// The trunk
	float stem_crown_start;             // a stem's first branches, of its length (a forked one starts higher)
	float trunk_u0;                     // which part of the whole trunk a stem is (forked: the part above the fork)
	float trunk_u1;
	float stem_along;                   // a stem past a fork: its bark this far up (m) at its foot, on from the trunk's
	float trunk_along;                  // the last trunk tube's length (m), as its bark ran
	bool kinked_trunk;
	bool crown_center_set;
	float trunk_taper;                  // a stem's radius at its top, of its foot's
	float trunk_reference;              // the trunk's radius at its foot: a branch's thickness is of this (the moss)
	// The trunk's buttress (kind buttress): add_tube swells the tube it is
	// drawing in ribs while tube_buttress, by these, fading up it over
	// buttress_meters
	bool tube_buttress;
	int rib_count;
	float rib_angle[16];
	float rib_strength[16];
	float buttress_meters;
	float trunk_children;               // its branches, of the kind's (a fork's trunk has its share)
	vec3 trunk_end;                     // where the last trunk grown ends, and heads
	vec3 trunk_end_direction;
	float wind_side;
	vec3 downwind;                      // level
	// A mushroom: its shape and where its texture is in the atlas (the
	// template's places on it: mushroom_uv)
	float frond_angle;                  // ferns: how steep their fronds start (degrees up from level)
	float frond_droop;                  // and how far they arch over (1: much)
	plant_herb_t herb;                  // a small plant's shape, if given (grow_herb)
	plant_mushroom_t mushroom;
	plant_stump_t stump;
	plant_log_t log;
	plant_cactus_t cactus;
	plant_palm_t palm;
	bool stump_wood;                    // the stump's wood inside: the branches' material with its own textures (else the second fruit picture)
	float wood_meters;
	// A water plant's rhizome on the bottom (herb stems_down), its ends:
	// its stems meet it along it
	vec3 rhizome_from;
	vec3 rhizome_to;
	// Leaves lying flat so far (a water lily's pads): each a few millimeters
	// over the last, in turn, so that where they overlap none fights another
	// for the same depth
	int flat_leaves;
	cell_place_t mushroom_place;
	float mushroom_crop[4];             // what of its texture went in the atlas: x, y, width, height (0..1 of it)
	// A level of detail of its own being grown (a recipe's lod1 .. lod3;
	// NULL: the whole plant): add_tube draws the wood with fewer sides and
	// rings, and none of what is thinner than it keeps, as many vertices
	// taken all the same (the rest padding, dropped after), so all that is
	// numbered by the vertices so far comes out as the whole plant's
	const plant_lod_t *lod;
	bool tube_whole;                    // add_tube: this one as the whole plant has it, whatever the level (its layout read after: a knee's top)
	// Its fruit and its flowers at a level of detail (1 ..; 0: whole): with
	// fewer triangles between their vertices, all of these taken all the
	// same (some elsewhere). fruit_hidden: the part now added none at all
	int fruit_level;
	bool fruit_hidden;
	int tube_parent;                    // the branch the tubes now added grow out of: its bone's index + 1 (0: none)
} plant_t;

// A branch as it was grown: its points, and its radius at each
typedef struct
{
	vec3 points[MAX_POINTS];
	vec3 directions[MAX_POINTS];
	float radii[MAX_POINTS];
	int count;
	float length;
} branch_t;

// The snow on a bough (bake_snow): a grid over its card, this many cells
// across it, along it
enum
{
	SNOW_CELLS_ACROSS = 12,
	SNOW_CELLS_ALONG = 24
};

// A bough as grown (kind branch_cards), for the snow baked in
struct bough
{
	branch_t branch;
	float card_length;
	float width;                        // its top card's
	cell_place_t place;                 // the top card's picture
	float top_offset;                   // the top card lifted along its face this far
	float gap;                          // between its two cards
	uint32_t first_vertex;              // its bark's first, then
	uint32_t top_first;                 // its top card's first (a grid: BRANCH_CARD_ALONG + 1 rows of BRANCH_CARD_ACROSS + 1)
	uint32_t vertex_end;                // past its last (the card under, its fruit)
	// The bake's
	float depth[SNOW_CELLS_ALONG][SNOW_CELLS_ACROSS]; // the snow on it at all of the snow (m)
	float load;                         // its own snow (kg)
	float carried;                      // of the one above it, resting on it (kg)
	float drop;                         // how far its tip sags under all of it (m)
	uint32_t snow_first;                // the snow lying on it: its vertices
	uint32_t snow_end;
};

// Where along the branch (0..1) a point is, and its direction there
static void branch_at(const branch_t *branch, float t, vec3 *point_out, vec3 *direction_out, float *radius_out)
{
	float place = t * (float)(branch->count - 1);
	int i = (int)place;
	float f;

	if (i >= branch->count - 1)
	{
		i = branch->count - 2;
	}
	f = place - (float)i;
	*point_out = add(scale(branch->points[i], 1.0f - f), scale(branch->points[i + 1], f));
	*direction_out = normalized(add(scale(branch->directions[i], 1.0f - f), scale(branch->directions[i + 1], f)));
	*radius_out = branch->radii[i] * (1.0f - f) + branch->radii[i + 1] * f;
}

// The light a card takes: out from a point low in the crown (its bottom, on
// the axis), so the leaves under the middle face out sideways rather than
// down at the dark ground; and leaning up towards the sky that lights a
// crown from above
static vec3 crown_normal(const plant_t *plant, vec3 point)
{
	return normalized(add(normalized(sub(point, plant->crown_center)), v3(0.0f, 0.7f, 0.0f)));
}

// How much a buttressed trunk's radius swells at angle round it (of its
// own), height_share of the way down to the ground (1 at it): the ribs
// out, the hollows between them a little in
static float buttress_factor(const plant_t *plant, float angle, float height_share)
{
	float rib = 0.0f;
	float width = 2.0f * PI_F / (float)(plant->rib_count > 0 ? plant->rib_count : 1) * 0.42f;

	for (int j = 0; j < plant->rib_count; j++)
	{
		float apart = remainderf(angle - plant->rib_angle[j], 2.0f * PI_F);

		rib = fmaxf(rib, plant->rib_strength[j] * expf(-(apart / width) * (apart / width)));
	}
	// (the ribs' share falling off faster than the swelling: round low,
	// fluted a little way up, plain higher)
	return 1.0f + plant->kind->buttress * (0.45f * height_share + 0.55f * height_share * height_share * (rib - 0.3f) * 1.6f);
}

// A tube along a branch: a ring at each point, the bark tiled round and
// along
static void add_tube(plant_t *plant, const branch_t *branch, int sides, float base_radius, int material);

// A tube at a level of detail of its own (plant->lod): the whole plant's,
// with at most the level's sides round it and its share of the rings along
// it (the first and the last kept; which are kept at all: grow_lod, after);
// then padding up to as many vertices as the whole plant's has there
// (dropped after: grow_lod),
// so that what is numbered by the vertices so far (each branch's and
// card's own number for the seasons) comes out the same. Its bark runs on
// as the whole one's (along the same points)
static void lod_tube(plant_t *plant, const branch_t *branch, int sides, float base_radius, int material)
{
	const plant_lod_t *lod = plant->lod;
	size_t whole_end = plant->mesh.vertex_count + (size_t)branch->count * (size_t)(sides + 1);
	float along = material == MATERIAL_TRUNK ? plant->stem_along : 0.0f;

	for (int i = 1; i < branch->count; i++)
	{
		along += sqrtf(dot(sub(branch->points[i], branch->points[i - 1]), sub(branch->points[i], branch->points[i - 1])));
	}
	if (branch->count >= 2)
	{
		static branch_t fewer;
		int most_sides = material == MATERIAL_TRUNK && lod->trunk_sides > 0 ? lod->trunk_sides : lod->sides;
		int lod_sides = most_sides > 0 && most_sides < sides ? most_sides : sides;
		float share = lod->segments > 0.0f ? fminf(lod->segments, 1.0f) : 1.0f;
		int rings = (int)lroundf((float)(branch->count - 1) * share) + 1;
		float stem_along = plant->stem_along;

		lod_sides = lod_sides < 3 ? 3 : lod_sides;
		rings = rings < 2 ? 2 : (rings > branch->count ? branch->count : rings);
		fewer.count = rings;
		fewer.length = branch->length;
		for (int j = 0; j < rings; j++)
		{
			int i = (int)lroundf((float)j * (float)(branch->count - 1) / (float)(rings - 1));

			fewer.points[j] = branch->points[i];
			fewer.directions[j] = branch->directions[i];
			fewer.radii[j] = branch->radii[i];
		}
		// (drawn as any tube: the level left aside meanwhile)
		plant->lod = NULL;
		add_tube(plant, &fewer, lod_sides, base_radius, material);
		plant->lod = lod;
		plant->stem_along = stem_along;
	}
	// (its bark as long as the whole one's: a stem past a fork runs on from it)
	if (material == MATERIAL_TRUNK)
	{
		plant->trunk_along = along;
	}
	// The padding: copies of the last vertex (nothing uses them)
	while (plant->mesh.vertex_count < whole_end)
	{
		if (plant->mesh.vertex_count == plant->mesh.vertex_capacity)
		{
			plant->mesh.vertex_capacity = plant->mesh.vertex_capacity > 0 ? plant->mesh.vertex_capacity * 2 : 4096;
			plant->mesh.vertices = checked_realloc(plant->mesh.vertices, plant->mesh.vertex_capacity * sizeof(object_file_vertex_t));
			plant->mesh.plant_vertices = checked_realloc(plant->mesh.plant_vertices,
				plant->mesh.vertex_capacity * sizeof(object_file_plant_vertex_t));
		}
		if (plant->mesh.vertex_count > 0)
		{
			plant->mesh.vertices[plant->mesh.vertex_count] = plant->mesh.vertices[plant->mesh.vertex_count - 1];
			plant->mesh.plant_vertices[plant->mesh.vertex_count] = plant->mesh.plant_vertices[plant->mesh.vertex_count - 1];
		}
		else
		{
			memset(&plant->mesh.vertices[0], 0, sizeof(object_file_vertex_t));
			memset(&plant->mesh.plant_vertices[0], 0, sizeof(object_file_plant_vertex_t));
		}
		plant->mesh.vertex_count++;
	}
}

static void add_tube(plant_t *plant, const branch_t *branch, int sides, float base_radius, int material)
{
	float circumference = 2.0f * PI_F * base_radius;
	int around_repeats = (int)(circumference / plant->bark_meters + 0.5f);
	// A thin one: the bark not squeezed round it whole (stripes, hundreds
	// of times narrower than they are long), but as wide a strip of it as
	// it is round, there and back (mirrored half way, no seam)
	float mirrored_share = circumference / plant->bark_meters < 0.5f ? circumference / plant->bark_meters : 0.0f;
	vec3 side = perpendicular(branch->directions[0]);
	uint32_t first = (uint32_t)plant->mesh.vertex_count;
	// (a stem past a fork: its bark on from the trunk's, no break across
	// where they meet)
	float along = material == MATERIAL_TRUNK ? plant->stem_along : 0.0f;

	// A tree's branch (not its trunk, nor a stalk): mirrored so too, at
	// every ring as wide as it is round there; the bark tiled whole round
	// it at its foot was squeezed across, five times over, where it thins
	bool mirrored_here = material == MATERIAL_BARK && plant->kind->shape == SHAPE_TREE && plant->mesh.bark_level != BARK_LEVEL_STALK;

	around_repeats = around_repeats < 1 ? 1 : around_repeats;
	// For the seasons and the moss: one number per branch, how thick it is
	// (of the trunk's foot), and along it
	plant->mesh.plant_random = hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 91u);
	plant->mesh.plant_extra = plant->trunk_reference > 0.0f ? fminf(base_radius / plant->trunk_reference, 1.0f) : 0.0f;
	// A level of detail of its own: fewer sides and rings, or none of it
	if (plant->lod != NULL && !plant->tube_whole)
	{
		lod_tube(plant, branch, sides, base_radius, material);
		return;
	}
	for (int i = 0; i < branch->count; i++)
	{
		vec3 heading = branch->directions[i];

		plant->mesh.plant_along = branch->count > 1 ? (float)i / (float)(branch->count - 1) : 0.0f;

		// Carried along (parallel transport), so the rings do not twist
		side = normalized(sub(side, scale(heading, dot(side, heading))));
		if (i > 0)
		{
			along += sqrtf(dot(sub(branch->points[i], branch->points[i - 1]), sub(branch->points[i], branch->points[i - 1])));
		}
		for (int k = 0; k <= sides; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)sides;
			vec3 out = rotated(side, heading, angle);
			float radius = branch->radii[i];
			vec3 normal = out;

			if (plant->tube_buttress)
			{
				// (ribs out at the foot: the radius round the ring, and
				// the normal off it as the surface slopes round)
				float height_share = expf(-along / plant->buttress_meters);
				float here = buttress_factor(plant, angle, height_share);
				float slope = (buttress_factor(plant, angle + 0.02f, height_share) - buttress_factor(plant, angle - 0.02f, height_share)) / 0.04f;
				vec3 round_way = cross(heading, out);

				normal = normalized(sub(scale(out, here), scale(round_way, slope)));
				radius *= here;
			}
			if (mirrored_share > 0.0f || mirrored_here)
			{
				// (turning back at a corner, the middle one: with an odd
				// count of sides, halfway round fell inside a face, both its
				// corners the same U, the bark smeared down it in streaks)
				int middle = sides / 2;
				float out_share = k <= middle ? (float)k / (float)middle : (float)(sides - k) / (float)(sides - middle);
				// (the way back: the bark mirrored, its tangent too)
				vec3 tangent = k > middle ? scale(cross(heading, normal), -1.0f) : cross(heading, normal);
				// (a branch's: as wide as it is round here, so not squeezed
				// where it has thinned)
				float share = mirrored_here ? 2.0f * PI_F * branch->radii[i] / plant->bark_meters : mirrored_share;

				add_vertex(&plant->mesh, add(branch->points[i], scale(out, radius)), normal, tangent, heading,
					0.5f * share * out_share, along / plant->bark_meters);
				continue;
			}
			add_vertex(&plant->mesh, add(branch->points[i], scale(out, radius)), normal, cross(heading, normal), heading,
				(float)around_repeats * (float)k / (float)sides, along / plant->bark_meters);
		}
	}
	// The bark's vertices carry their branch's level in the tangent's size
	// (its sign is the bitangent's; the game no longer reads it: it faded a
	// level out before its level of detail dropped it)
	if (material == MATERIAL_BARK)
	{
		float level = plant->mesh.bark_level == BARK_LEVEL_STALK ? 9.0f : (float)(plant->mesh.bark_level > 0 ? plant->mesh.bark_level : 1);

		for (size_t v = first; v < plant->mesh.vertex_count; v++)
		{
			plant->mesh.vertices[v].tangent[3] *= level;
		}
	}
	for (int i = 0; i + 1 < branch->count; i++)
	{
		for (int k = 0; k < sides; k++)
		{
			uint32_t a = first + (uint32_t)(i * (sides + 1) + k);
			uint32_t b = a + 1;
			uint32_t c = a + (uint32_t)(sides + 1);
			uint32_t d = c + 1;

			// Counterclockwise seen from outside
			add_triangle(&plant->mesh, material, a, b, c);
			add_triangle(&plant->mesh, material, b, d, c);
		}
	}
	if (material == MATERIAL_TRUNK)
	{
		plant->trunk_along = along;
	}
	// The branch kept as it is, for its wood (plant_write_wreck)
	if (plant->mesh.bone_count == plant->mesh.bone_capacity)
	{
		size_t capacity = plant->mesh.bone_capacity > 0 ? plant->mesh.bone_capacity * 2 : 64;
		plant_bone_t *bones = realloc(plant->mesh.bones, capacity * sizeof(plant_bone_t));

		if (bones == NULL)
		{
			return;
		}
		plant->mesh.bones = bones;
		plant->mesh.bone_capacity = capacity;
	}
	{
		plant_bone_t *bone = &plant->mesh.bones[plant->mesh.bone_count++];

		bone->count = branch->count < PLANT_BONE_POINTS ? branch->count : PLANT_BONE_POINTS;
		for (int i = 0; i < bone->count; i++)
		{
			bone->points[i][0] = branch->points[i].x;
			bone->points[i][1] = branch->points[i].y;
			bone->points[i][2] = branch->points[i].z;
			bone->radii[i] = branch->radii[i];
		}
		bone->trunk = material == MATERIAL_TRUNK;
		bone->first_vertex = first;
		bone->vertex_end = (uint32_t)plant->mesh.vertex_count;
		bone->parent = plant->tube_parent - 1;
		bone->level = plant->mesh.bark_level;
		bone->radius = base_radius;
	}
}

static float smooth_step(float low, float high, float value)
{
	float t = fminf(fmaxf((value - low) / (high - low), 0.0f), 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

// How a branch is shaped besides its bend and reach (plant_kind_t: droop,
// tip_lift; flare: its foot swelling, the collar or the trunk's roots;
// gnarl, kinks; the trunk's lean and knob)
#define MAX_KINKS 200
#define THINNEST_BRANCH_RADIUS 0.002f

typedef struct
{
	float droop;
	float tip_lift;
	float flare;
	float gnarl;
	float thinnest;                     // its radius no less than this (m; 0: THINNEST_BRANCH_RADIUS)
	// Where the branches out of it leave it (0..1, rising) and round it
	// (radians); trace_shaped_branch turns it away from each by
	// kink_radians and gives each its axis to lean out about (kink_axes)
	int kink_count;
	const float *kink_t;
	const float *kink_azimuth;
	float kink_radians;
	vec3 *kink_axes;
	// The trunk bent by the wind: lean_radians from upright towards
	// lean_toward (level), for lean_length of the whole trunk, then up
	// again (straighten); u0..u1: which part of the whole trunk this is
	// (a forked stem goes on from the trunk below it); part: its own lean
	// out from the others (level, its length the tangent)
	float lean_radians;
	vec3 lean_toward;
	float lean_length;
	float straighten;
	float u0;
	float u1;
	vec3 part;
	float knob;
	// A trunk kept to the way it set out (its random bend and gnarl pulled
	// back, per meter): a conifer's leader grows straight up
	float upright;
	float rise;                         // a crooked trunk's turning up (0: 3)
	bool trunk;
} branch_shape_t;

// Where the wind-bent trunk heads at u (0..1 of the whole trunk)
static vec3 lean_heading(const branch_shape_t *shape, float u)
{
	float rest = 1.0f - shape->lean_length;
	float angle = shape->lean_radians * (1.0f - shape->straighten * smooth_step(shape->lean_length, shape->lean_length + rest * 0.7f, u));

	return normalized(add(v3(sinf(angle) * shape->lean_toward.x, cosf(angle), sinf(angle) * shape->lean_toward.z), shape->part));
}

// A bent, tapering line from start: its points (segments of segment_meters)
static void trace_shaped_branch(branch_t *branch, vec3 start, vec3 direction, float length, float radius, float taper, float bend,
	float reach, float segment_meters, branch_shape_t *shape)
{
	float gnarl = shape != NULL ? shape->gnarl : 0.0f;
	float thinnest = shape != NULL && shape->thinnest > 0.0f ? shape->thinnest : THINNEST_BRANCH_RADIUS;
	int segments;
	vec3 point = start;
	vec3 heading = direction;
	float step;
	// The swelling at its foot fades over a few of its radii
	float flare_meters = fmaxf(radius * 2.5f, 0.01f);
	// Gnarl: a slowly turning push sideways, and the radius swelling and
	// narrowing (each a random walk, smoothed)
	vec3 wander = v3(0.0f, 0.0f, 0.0f);
	float swell = 0.0f;
	int kink = 0;
	bool leaning = shape != NULL && shape->trunk && shape->lean_radians > 0.0f;

	// Crooked ones need more points, or they turn in corners
	segment_meters /= 1.0f + 1.5f * gnarl;
	segments = (int)(length / segment_meters);
	segments = segments < 3 ? 3 : (segments > MAX_POINTS - 1 ? MAX_POINTS - 1 : segments);
	step = length / (float)segments;
	branch->count = segments + 1;
	branch->length = length;
	if (gnarl > 0.0f)
	{
		wander = scale(perpendicular(heading), random_between(-1.0f, 1.0f));
		swell = random_between(-1.0f, 1.0f);
	}
	for (int i = 0; i <= segments; i++)
	{
		float t = (float)i / (float)segments;
		float bow = 0.0f;

		branch->points[i] = point;
		branch->directions[i] = heading;
		branch->radii[i] = fmaxf(radius * (1.0f - (1.0f - taper) * t), thinnest);
		if (shape != NULL)
		{
			branch->radii[i] *= 1.0f + shape->flare * expf(-t * length / flare_meters);
			// A pollard's head: swollen, rounded off on top
			if (shape->knob > 0.0f)
			{
				float top = smooth_step(0.9f, 1.0f, t);

				branch->radii[i] *= (1.0f + shape->knob * smooth_step(0.65f, 0.88f, t)) * sqrtf(fmaxf(1.0f - top * top, 0.0f));
			}
			if (gnarl > 0.0f)
			{
				swell = 0.75f * swell + 0.25f * random_between(-1.6f, 1.6f);
				branch->radii[i] *= 1.0f + 0.3f * gnarl * swell;
			}
			// Down under its weight, more the longer it is and the farther
			// out; its tip up again
			bow = -shape->droop * length * t + shape->tip_lift * smooth_step(0.6f, 1.0f, t);
		}
		if (i == segments)
		{
			break;
		}
		// Bent at random, and up or down
		heading = normalized(add(add(heading, scale(random_direction(), bend * step)), v3(0.0f, (reach + bow) * step, 0.0f)));
		if (gnarl > 0.0f)
		{
			wander = add(scale(wander, 0.8f), scale(random_direction(), 0.45f));
			wander = sub(wander, scale(heading, dot(wander, heading)));
			// A radian and more of wander all along at gnarl 1, however long
			heading = normalized(add(heading, scale(wander, gnarl * 0.7f / sqrtf((float)segments))));
		}
		if (leaning)
		{
			// Kept to its bent path
			heading = normalized(add(scale(heading, 0.4f), scale(lean_heading(shape, shape->u0 + (shape->u1 - shape->u0) * t), 0.6f)));
			// A short crooked stem (a bush's) still wobbles about it
			if (gnarl > 0.0f && length < 3.0f)
			{
				heading = normalized(add(heading, scale(wander, gnarl * 0.6f / sqrtf((float)segments))));
			}
		}
		else if (shape != NULL && shape->trunk && gnarl > 0.0f)
		{
			// A crooked trunk still grows up, on the whole
			heading = normalized(add(heading, v3(0.0f, (shape->rise > 0.0f ? shape->rise : 3.0f) * step / fmaxf(length, 0.5f), 0.0f)));
		}
		if (!leaning && shape != NULL && shape->trunk && shape->upright > 0.0f)
		{
			heading = normalized(add(heading, scale(direction, shape->upright * 1.5f * step)));
		}
		// Turned away from the branches that leave it here
		while (shape != NULL && kink < shape->kink_count && shape->kink_t[kink] <= (float)(i + 1) / (float)segments)
		{
			vec3 axis = rotated(perpendicular(heading), heading, shape->kink_azimuth[kink]);

			shape->kink_axes[kink] = axis;
			if (shape->kink_radians > 0.0f)
			{
				heading = normalized(rotated(heading, axis, -shape->kink_radians * random_between(0.5f, 1.0f)));
			}
			kink++;
		}
		// Never past hanging straight down
		if (heading.y < -0.97f)
		{
			heading = normalized(v3(heading.x, -0.97f, heading.z));
		}
		// Nor into the ground (a weeping willow's whips trail on it)
		if (point.y < 0.3f && heading.y < 0.0f && (shape == NULL || !shape->trunk))
		{
			heading = normalized(v3(heading.x, 0.0f, heading.z));
		}
		point = add(point, scale(heading, step));
	}
	// The axes of those past its end (none, normally)
	for (; shape != NULL && kink < shape->kink_count; kink++)
	{
		shape->kink_axes[kink] = rotated(perpendicular(heading), heading, shape->kink_azimuth[kink]);
	}
}

static void trace_branch(branch_t *branch, vec3 start, vec3 direction, float length, float radius, float taper, float bend,
	float reach, float segment_meters)
{
	trace_shaped_branch(branch, start, direction, length, radius, taper, bend, reach, segment_meters, NULL);
}

// Whether foliage grows at a point (kind's leaves_from): above it, always;
// under it only out at the branches' tips (the light reaches there), less
// and less the farther down
static bool foliage_here(const plant_t *plant, vec3 point)
{
	float from = plant->kind->leaves_from;
	float up;
	float out;
	float above;
	float tip;

	if (from <= 0.0f || plant->kind->shape != SHAPE_TREE)
	{
		return true;
	}
	up = point.y / fmaxf(plant->height, 0.1f);
	// Out from the crown's foot (a leaning trunk's crown is not over its root)
	out = sqrtf((point.x - plant->crown_center.x) * (point.x - plant->crown_center.x)
		+ (point.z - plant->crown_center.z) * (point.z - plant->crown_center.z)) / fmaxf(0.3f * plant->height, 0.05f);
	above = smooth_step(from - 0.04f, from + 0.04f, up);
	tip = smooth_step(0.55f, 0.85f, out) * smooth_step(from - 0.3f, from, up);
	return random_unit() < fmaxf(above, tip);
}

static void add_leaves(plant_t *plant, const branch_t *branch)
{
	int count = plant->kind->leaves_per_branch;

	for (int i = 0; i < count && plant->leaf_count > 0; i++)
	{
		float t = 0.25f + 0.75f * ((float)i + random_unit()) / (float)count;
		vec3 point;
		vec3 direction;
		float radius;
		vec3 out;
		vec3 along;
		vec3 across;

		branch_at(branch, t, &point, &direction, &radius);
		if (!foliage_here(plant, point))
		{
			continue;
		}
		// Out from the branch, round it at random, a little forward
		out = rotated(perpendicular(direction), direction, random_between(0.0f, 2.0f * PI_F));
		along = normalized(add(add(out, scale(direction, 0.6f)), v3(0.0f, random_between(-0.2f, 0.3f), 0.0f)));
		across = normalized(cross(along, random_direction()));
		add_picture(&plant->mesh, add(point, scale(out, radius)), along, across, plant->leaf_size * random_between(0.8f, 1.2f),
			crown_normal(plant, point), &plant->leaves[random_index(plant->leaf_count)]);
	}
}

// ---------------------------------------------------------------------------
// Fruit

// The radius of a fruit's solid at s (0: the end it hangs from or sits on,
// 1: the other), of its half width
static float fruit_profile(fruit_shape_t shape, float s)
{
	float middle = 2.0f * s - 1.0f;

	switch (shape)
	{
		case FRUIT_SPINDLE:
			// Fattest a little nearer the foot, pointed at the far end
			return powf(fmaxf(sinf(PI_F * powf(s, 0.8f)), 0.0f), 0.75f);
		case FRUIT_POD:
			return powf(fmaxf(sinf(PI_F * s), 0.0f), 0.4f);
		case FRUIT_ROD:
		{
			// As thick all along, a round cap at each end (its last 7%)
			float from_end = fminf(s, 1.0f - s) / 0.07f;

			return from_end < 1.0f ? sqrtf(fmaxf(1.0f - (1.0f - from_end) * (1.0f - from_end), 0.0f)) : 1.0f;
		}
		case FRUIT_SPHERE:
		default:
			return sqrtf(fmaxf(1.0f - middle * middle, 0.0f));
	}
}

// A plant up to so high is a small one, its fruit and flowers seen near:
// levels of detail without a recipe's (small_plant_lods), its fruit kept in
// them all
#define SMALL_PLANT_METERS 4.0f
// A fruit shorter than this is not seen at the last level of detail
#define FRUIT_SEEN_METERS 0.04f

// The triangles between a round thing's vertices, rows of sides + 1 of them
// from first on, rings + 1 rows: all, or at a level of detail (fruit_level)
// as many rows and sides as asked for level 1, then a box pointed at both
// ends (long: longer than wide) or two pyramids
static void add_fruit_grid(plant_t *plant, uint32_t first, int rings, int sides, int ring_count, int side_count, bool long_one)
{
	int rows[16];
	int columns[16];

	if (plant->fruit_hidden)
	{
		return;
	}
	if (plant->fruit_level >= 2)
	{
		ring_count = long_one ? 3 : 2;
		side_count = 4;
	}
	if (plant->fruit_level == 0 || ring_count > rings)
	{
		ring_count = rings;
	}
	if (plant->fruit_level == 0 || side_count > sides)
	{
		side_count = sides;
	}
	for (int i = 0; i <= ring_count; i++)
	{
		rows[i] = (int)lroundf((float)(i * rings) / (float)ring_count);
	}
	for (int k = 0; k <= side_count; k++)
	{
		columns[k] = (int)lroundf((float)(k * sides) / (float)side_count);
	}
	for (int i = 0; i < ring_count; i++)
	{
		for (int k = 0; k < side_count; k++)
		{
			uint32_t a = first + (uint32_t)(rows[i] * (sides + 1) + columns[k]);
			uint32_t b = first + (uint32_t)(rows[i] * (sides + 1) + columns[k + 1]);
			uint32_t c = first + (uint32_t)(rows[i + 1] * (sides + 1) + columns[k]);
			uint32_t d = first + (uint32_t)(rows[i + 1] * (sides + 1) + columns[k + 1]);

			// (at a level: none without a surface, where a row is a point)
			if (plant->fruit_level == 0 || i > 0)
			{
				add_triangle(&plant->mesh, MATERIAL_FRUIT, a, b, c);
			}
			if (plant->fruit_level == 0 || i < ring_count - 1)
			{
				add_triangle(&plant->mesh, MATERIAL_FRUIT, b, d, c);
			}
		}
	}
}

// How much thicker a round thing is made at its level of detail, so that
// with its few corners it covers as much
static float fruit_thicker(const plant_t *plant)
{
	return plant->fruit_level >= 2 ? 1.22f : (plant->fruit_level == 1 ? 1.08f : 1.0f);
}

// A ball (an ellipsoid) of a fruit: round middle, up along axis (radius
// up), out along side (radius out), across (radius across), lumpy by
// that share of itself; the picture round it once, its top at the ball's top
static void add_fruit_ball(plant_t *plant, vec3 middle, vec3 axis, vec3 side, float up, float out, float across, float lumpy,
	const cell_place_t *place)
{
	const int rings = 5;
	const int sides = 6;
	float wave[3] = { random_between(0.0f, 6.3f), random_between(0.0f, 6.3f), random_between(0.0f, 6.3f) };
	vec3 other = cross(axis, side);
	uint32_t first = (uint32_t)plant->mesh.vertex_count;

	up *= fruit_thicker(plant);
	out *= fruit_thicker(plant);
	across *= fruit_thicker(plant);

	for (int i = 0; i <= rings; i++)
	{
		// (from its foot up: as fruit bodies go)
		float polar = PI_F * (1.0f - (float)i / (float)rings);
		float v = place->uv[3] + (place->uv[1] - place->uv[3]) * (float)i / (float)rings;

		for (int k = 0; k <= sides; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)sides;
			float sx = sinf(polar) * cosf(angle);
			float sy = cosf(polar);
			float sz = sinf(polar) * sinf(angle);
			// (lumpy: in and out a little, smoothly, its own way)
			float bump = 1.0f + lumpy * sinf(polar) * (sinf(3.0f * sx + wave[0]) * sinf(3.5f * sy + wave[1]) * sinf(3.0f * sz + wave[2])
				+ 0.5f * sinf(7.0f * sx + wave[1]) * sinf(6.0f * sz + wave[2]));
			vec3 point = add(middle, scale(add(add(scale(side, sx * out), scale(other, sz * across)), scale(axis, sy * up)), bump));
			vec3 normal = normalized(add(add(scale(side, sx / out), scale(other, sz / across)), scale(axis, sy / up)));
			float u = place->uv[0] + (place->uv[2] - place->uv[0]) * (float)k / (float)sides;

			add_vertex(&plant->mesh, point, normal, add(scale(side, -sinf(angle)), scale(other, cosf(angle))), axis, u, v);
		}
	}
	add_fruit_grid(plant, first, rings, sides, 3, 4, false);
}

// One of a boll's leaves (an open one's dry valve, a closed one's bract)
// from foot round axis: out at round angle facing (side, other at a right
// angle), leaving the axis at lean (radians), bending out by curl more along
// it, as long as length, spanning half round either side (narrowing to its
// point), a little cupped; both its faces (the picture on both)
static void add_boll_leaf(plant_t *plant, vec3 foot, vec3 axis, vec3 side, float facing, float half, float length, float lean, float curl,
	const cell_place_t *place)
{
	const int rows = 3;
	const int columns = 3;
	vec3 other = cross(axis, side);
	vec3 points[4][3];
	float radial = 0.0f;
	float height = 0.0f;
	uint32_t first;

	for (int i = 0; i <= rows; i++)
	{
		float t = (float)i / (float)rows;
		float angle = lean + curl * t;

		for (int k = 0; k < columns; k++)
		{
			float x = (float)k / (float)(columns - 1) * 2.0f - 1.0f;
			float round = facing + x * half * (1.0f - 0.85f * t * t * t);
			vec3 out = add(scale(side, cosf(round)), scale(other, sinf(round)));
			// (cupped: its edges in towards the axis a little)
			float in = 1.0f - 0.12f * x * x;

			points[i][k] = add(add(foot, scale(axis, height)), scale(out, radial * in));
		}
		radial += sinf(angle) * length / (float)rows;
		height += cosf(angle) * length / (float)rows;
	}
	for (int face = 0; face < 2; face++)
	{
		first = (uint32_t)plant->mesh.vertex_count;
		for (int i = 0; i <= rows; i++)
		{
			float v = place->uv[3] + (place->uv[1] - place->uv[3]) * (float)i / (float)rows;

			for (int k = 0; k < columns; k++)
			{
				vec3 across = sub(points[i][k < columns - 1 ? k + 1 : k], points[i][k > 0 ? k - 1 : k]);
				vec3 along = sub(points[i < rows ? i + 1 : i][k], points[i > 0 ? i - 1 : i][k]);
				vec3 normal = cross(across, along);
				float u = place->uv[0] + (place->uv[2] - place->uv[0]) * (float)k / (float)(columns - 1);

				if (dot(normal, normal) < 1e-14f)
				{
					normal = axis;
				}
				normal = normalized(normal);
				add_vertex(&plant->mesh, points[i][k], face == 0 ? normal : scale(normal, -1.0f), across, along, u, v);
			}
		}
		// (its triangles: at a level of detail two pieces along, one across)
		if (plant->fruit_hidden)
		{
			continue;
		}
		for (int i = 0; i < rows; i += plant->fruit_level > 0 && i == 0 ? 2 : 1)
		{
			int next = plant->fruit_level > 0 && i == 0 ? 2 : i + 1;
			int wide = plant->fruit_level > 0 ? columns - 1 : 1;

			for (int k = 0; k < columns - 1; k += wide)
			{
				uint32_t a = first + (uint32_t)(i * columns + k);
				uint32_t b = a + (uint32_t)wide;
				uint32_t c = first + (uint32_t)(next * columns + k);
				uint32_t d = c + (uint32_t)wide;

				if (face == 0)
				{
					add_triangle(&plant->mesh, MATERIAL_FRUIT, a, b, c);
					add_triangle(&plant->mesh, MATERIAL_FRUIT, b, d, c);
				}
				else
				{
					add_triangle(&plant->mesh, MATERIAL_FRUIT, a, c, b);
					add_triangle(&plant->mesh, MATERIAL_FRUIT, b, c, d);
				}
			}
		}
	}
}

// A cotton boll from foot along axis, length long. Open (as many as
// fruit_open says): its dry valves (four or five, the second picture) spread
// out from its foot, curling back, the lint (the first picture) bulging out
// of them in as many locks, between them, a ball in all about as wide as it
// is long and a half. Closed: an egg of its skin (the third picture),
// pointed at its tip, three bracts (the skin's picture too) up round its foot
static void add_cotton_boll(plant_t *plant, vec3 foot, vec3 axis, float length, float width)
{
	const cell_place_t *lint = &plant->fruits[0];
	const cell_place_t *bur = &plant->fruits[plant->fruit_count > 1 ? 1 : 0];
	const cell_place_t *skin = &plant->fruits[plant->fruit_count > 2 ? 2 : plant->fruit_count - 1];
	vec3 side = perpendicular(axis);
	float turn = random_between(0.0f, 2.0f * PI_F);
	bool hidden = plant->fruit_hidden;

	if (random_unit() < plant->fruit_open)
	{
		int valves = random_unit() < 0.7f ? 4 : 5;
		float step = 2.0f * PI_F / (float)valves;

		// (from its second level of detail on: one lump of lint)
		plant->fruit_hidden = hidden || plant->fruit_level >= 2;
		for (int n = 0; n < valves; n++)
		{
			add_boll_leaf(plant, foot, axis, side, turn + step * (float)n + random_between(-0.1f, 0.1f), step * 0.4f,
				length * random_between(0.7f, 0.85f), random_between(0.75f, 0.95f), random_between(1.1f, 1.6f), bur);
		}
		for (int n = 0; n < valves; n++)
		{
			float round = turn + step * ((float)n + 0.5f) + random_between(-0.1f, 0.1f);
			vec3 out = rotated(side, axis, round);
			float size = length * random_between(0.9f, 1.1f);
			vec3 middle = add(add(foot, scale(axis, size * 0.55f)), scale(out, size * (valves == 4 ? 0.2f : 0.23f)));

			if (plant->fruit_level >= 2)
			{
				plant->fruit_hidden = hidden || n > 0;
				add_fruit_ball(plant, add(foot, scale(axis, size * 0.55f)), axis, out, size * 0.36f, size * 0.46f, size * 0.46f, 0.0f, lint);
				continue;
			}
			// (each lock a soft lump, round, into the next ones)
			add_fruit_ball(plant, middle, axis, out, size * 0.32f, size * 0.33f, size * (valves == 4 ? 0.31f : 0.27f), 0.12f, lint);
		}
		plant->fruit_hidden = hidden;
		return;
	}
	{
		const int rings = 5;
		const int sides = 6;
		float thick = width > 0.0f ? width : length * 0.72f;
		vec3 other = cross(axis, side);
		uint32_t first = (uint32_t)plant->mesh.vertex_count;

		for (int i = 0; i <= rings; i++)
		{
			float t = (float)i / (float)rings;
			// (an egg: fattest low, pointed at its tip)
			float radius = 0.5f * thick * powf(fmaxf(sinf(PI_F * powf(t, 0.75f)), 0.0f), 0.65f) * fruit_thicker(plant);
			float v = skin->uv[3] + (skin->uv[1] - skin->uv[3]) * t;

			for (int k = 0; k <= sides; k++)
			{
				float angle = 2.0f * PI_F * (float)k / (float)sides;
				vec3 out = add(scale(side, cosf(angle)), scale(other, sinf(angle)));
				float u = skin->uv[0] + (skin->uv[2] - skin->uv[0]) * (float)k / (float)sides;

				add_vertex(&plant->mesh, add(add(foot, scale(axis, length * t)), scale(out, radius)), normalized(add(out, scale(axis, 0.6f - 1.2f * t))),
					cross(axis, out), axis, u, v);
			}
		}
		add_fruit_grid(plant, first, rings, sides, 3, 4, false);
		plant->fruit_hidden = hidden || plant->fruit_level >= 2;
		for (int n = 0; n < 3; n++)
		{
			add_boll_leaf(plant, foot, axis, side, turn + 2.0f * PI_F * (float)n / 3.0f, 0.75f, length * random_between(0.6f, 0.75f),
				random_between(0.35f, 0.5f), random_between(0.1f, 0.4f), skin);
		}
		plant->fruit_hidden = hidden;
	}
}

// A fruit from foot along axis: a solid of revolution (a pod: flattened,
// and bent a little), its picture wrapped round it: each ring takes the
// picture's row at its height, as wide as the solid is there, so the
// picture's outline is the solid's (the back shows the picture mirrored).
// A card fruit: two crossed cards
static void add_fruit_body(plant_t *plant, vec3 foot, vec3 axis, float length, float width, bool hanging, bool on_stalk, const cell_place_t *place)
{
	// Small things, but round: about a hundred triangles each (a berry of
	// a few dozen looked a lumpy pentagon)
	const int rings = plant->fruit_shape == FRUIT_SPHERE ? 7 : (plant->fruit_shape == FRUIT_ROD ? 12 : 8);
	const int sides = plant->fruit_shape == FRUIT_SPHERE || plant->fruit_shape == FRUIT_ROD ? 8 : (width < 0.03f ? 5 : 6);
	vec3 side = perpendicular(axis);
	vec3 other = rotated(side, axis, 0.5f * PI_F);
	float flat = plant->fruit_shape == FRUIT_POD ? 0.3f : 1.0f;
	float bow = plant->fruit_shape == FRUIT_POD ? 0.12f * length : 0.0f;
	uint32_t first = (uint32_t)plant->mesh.vertex_count;

	// (one number for all of it, its stalk's if it has one: it shakes in
	// the wind as one, as much as its stalk's end, plant.vert)
	if (!on_stalk)
	{
		plant->mesh.plant_random = hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 53u);
	}
	plant->mesh.plant_along = 1.0f;

	// (too small to be seen that far)
	plant->fruit_hidden = plant->fruit_level >= 3 && length < FRUIT_SEEN_METERS;
	if (plant->fruit_shape == FRUIT_BOLL)
	{
		add_cotton_boll(plant, foot, axis, length, plant->fruit_width);
		plant->fruit_hidden = false;
		return;
	}
	if (plant->fruit_shape == FRUIT_CARD)
	{
		// The cards stand on the foot (foliage: lit as the leaves are); the
	// picture's top at the foot for a hanging one
		vec3 base = hanging ? add(foot, scale(axis, length)) : foot;
		vec3 up = hanging ? scale(axis, -1.0f) : axis;
		vec3 normal = crown_normal(plant, foot);

		add_card(&plant->mesh, base, scale(up, length), scale(side, width), normal, place);
		add_card(&plant->mesh, base, scale(up, length), scale(other, width), normal, place);
		plant->fruit_hidden = false;
		return;
	}
	for (int i = 0; i <= rings; i++)
	{
		// (a sphere's rings evenly round it, not evenly up it: as many
		// near its poles as round its middle; a rod's crowded to its ends,
		// round them)
		float s_value = plant->fruit_shape == FRUIT_SPHERE || plant->fruit_shape == FRUIT_ROD ? 0.5f - 0.5f * cosf(PI_F * (float)i / (float)rings) : (float)i / (float)rings;
		float radius = 0.5f * width * fruit_profile(plant->fruit_shape, s_value) * fruit_thicker(plant);
		float slope = 0.5f * width * (fruit_profile(plant->fruit_shape, fminf(s_value + 0.02f, 1.0f))
			- fruit_profile(plant->fruit_shape, fmaxf(s_value - 0.02f, 0.0f))) / (0.04f * length);
		// The picture's row: from the foot's end of it
		float row = hanging ? place->uv[1] + (place->uv[3] - place->uv[1]) * s_value : place->uv[3] + (place->uv[1] - place->uv[3]) * s_value;
		float spread = width > 0.0f ? radius / (0.5f * width) : 0.0f;
		vec3 center = add(add(foot, scale(axis, length * s_value)), scale(other, bow * sinf(PI_F * s_value)));

		for (int k = 0; k <= sides; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)sides;
			vec3 out = add(scale(side, cosf(angle)), scale(other, sinf(angle) * flat));
			vec3 normal = add(add(scale(side, cosf(angle) * flat), scale(other, sinf(angle))), scale(axis, -slope));
			float across = 0.5f + 0.45f * spread * sinf(angle);

			if (dot(normal, normal) < 1e-8f)
			{
				normal = i == 0 ? scale(axis, -1.0f) : axis;
			}
			add_vertex(&plant->mesh, add(center, scale(out, radius)), normal, cross(axis, out), axis,
				place->uv[0] + (place->uv[2] - place->uv[0]) * across, row);
		}
	}
	add_fruit_grid(plant, first, rings, sides, rings / 2, sides > 6 ? 5 : 4, length > 1.6f * width);
	plant->fruit_hidden = false;
}

// A fruit's stalk: a thin bark tube from a point along a direction
// A fruit's stalk: a thin tube from a point along a direction, the
// fruit's own (its material: it shakes in the wind with the fruit, from
// still at the branch to as much as the fruit at its end, plant.vert),
// colored from the middle of the fruit picture's top (its stalk's end)
// A piece of a fruit stalk, its shaking from along_start to along_end
// (0: still, at the branch; 1: as much as the fruit) with one random
// number (the shaking's own: those of a bunch shake together); this many
// sides round (4 for a twig's small fruit); colored from the picture's
// foot instead (row_at_foot: a fruit standing up on it, its stalk end at
// the picture's bottom)
static void add_fruit_stalk_piece(plant_t *plant, vec3 start, vec3 direction, float length, float radius, const cell_place_t *place,
	float along_start, float along_end, float random_value, int sides, bool row_at_foot)
{
	const int rings = 3;
	vec3 side = perpendicular(direction);
	vec3 other = cross(direction, side);
	float u = 0.5f * (place->uv[0] + place->uv[2]);
	float row = row_at_foot ? place->uv[3] - 0.01f * (place->uv[3] - place->uv[1]) : place->uv[1] + 0.01f * (place->uv[3] - place->uv[1]);
	uint32_t first = (uint32_t)plant->mesh.vertex_count;

	for (int i = 0; i <= rings; i++)
	{
		float t = (float)i / (float)rings;
		// (bending a little down at its end, under the fruit's weight)
		vec3 center = add(start, add(scale(direction, length * t), v3(0.0f, -0.15f * length * t * t, 0.0f)));

		plant->mesh.plant_along = along_start + (along_end - along_start) * t;
		plant->mesh.plant_random = random_value;
		for (int k = 0; k <= sides; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)sides;
			vec3 out = add(scale(side, cosf(angle)), scale(other, sinf(angle)));

			add_vertex(&plant->mesh, add(center, scale(out, radius * (1.0f - 0.3f * t))), out, direction, cross(out, direction), u, row);
		}
	}
	// (its triangles: at the first level of detail one piece of three sides,
	// further off none)
	if (plant->fruit_level == 0)
	{
		add_fruit_grid(plant, first, rings, sides, rings, sides, false);
	}
	else if (plant->fruit_level == 1)
	{
		for (int k = 0; k < 3; k++)
		{
			uint32_t a = first + (uint32_t)(k * sides / 3);
			uint32_t b = first + (uint32_t)((k + 1) * sides / 3);
			uint32_t up = (uint32_t)(rings * (sides + 1));

			add_triangle(&plant->mesh, MATERIAL_FRUIT, a, b, a + up);
			add_triangle(&plant->mesh, MATERIAL_FRUIT, b, b + up, a + up);
		}
	}
	plant->mesh.plant_along = 1.0f;
}

static void add_fruit_stalk(plant_t *plant, vec3 start, vec3 direction, float length, float radius, const cell_place_t *place)
{
	add_fruit_stalk_piece(plant, start, direction, length, radius, place, 0.0f, 1.0f,
		hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 53u), 4, false);
}

// How likely fruit grows at a point of the crown (--fruit-zone)
static float fruit_zone_chance(const plant_t *plant, vec3 point)
{
	float height = fmaxf(plant->height, 0.1f);

	switch (plant->fruit_zone)
	{
		case FRUIT_TOP:
		{
			float up = point.y / height;

			return fminf(fmaxf((up - 0.55f) / 0.2f, 0.0f), 1.0f);
		}
		case FRUIT_OUTER:
		{
			float out = sqrtf((point.x - plant->crown_center.x) * (point.x - plant->crown_center.x)
				+ (point.z - plant->crown_center.z) * (point.z - plant->crown_center.z)) / (0.3f * height);

			return fminf(fmaxf((out - 0.3f) / 0.5f, 0.15f), 1.0f);
		}
		case FRUIT_ALL:
		default:
			return 1.0f;
	}
}

// A bunch of fruit at a point of a branch going along direction: a short
// stalk hanging from it (out along the branch a little, more down as
// bunch says), the fruit round it on their own short stalks, packed
// close, touching, none in another (each tried in a few places round it,
// the first that fits kept, or the one least in the others)
#define BUNCH_MAXIMUM 20

static void add_fruit_bunch(plant_t *plant, vec3 point, vec3 direction, int count)
{
	vec3 centers[BUNCH_MAXIMUM];
	float radii[BUNCH_MAXIMUM];
	float lengths[BUNCH_MAXIMUM];
	float widths[BUNCH_MAXIMUM];
	const cell_place_t *places[BUNCH_MAXIMUM];
	vec3 down = v3(0.0f, -1.0f, 0.0f);
	vec3 axis = normalized(add(scale(down, 0.4f + 0.6f * plant->fruit_bunch), scale(direction, 1.0f - 0.6f * plant->fruit_bunch)));
	float average_radius = 0.0f;
	float axis_length;
	float stalk_radius;
	float random_value = hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 71u);

	count = count > BUNCH_MAXIMUM ? BUNCH_MAXIMUM : count;
	for (int n = 0; n < count; n++)
	{
		float size = random_between(0.85f, 1.15f);

		places[n] = &plant->fruits[random_index(plant->fruit_count)];
		lengths[n] = plant->fruit_length * size;
		widths[n] = (plant->fruit_width > 0.0f ? plant->fruit_width : plant->fruit_length * places[n]->aspect) * size;
		radii[n] = 0.5f * fmaxf(lengths[n], widths[n]);
		average_radius += radii[n] / (float)count;
	}
	// (its axis as long as the fruit need round it, a bit over)
	axis_length = average_radius * (0.5f + 0.45f * (float)count) + plant->fruit_stalk;
	stalk_radius = fmaxf(0.0012f, 0.035f * 2.0f * average_radius);
	add_fruit_stalk_piece(plant, point, axis, axis_length, stalk_radius, places[0], 0.0f, 0.5f, random_value, 4, false);
	for (int n = 0; n < count; n++)
	{
		vec3 best_center = point;
		vec3 best_attach = point;
		float best_overlap = 1e9f;
		// (its own stalk: the bunch's stalk length, short)
		float pedicel = fmaxf(plant->fruit_stalk * 0.6f, radii[n] * 0.4f);

		for (int attempt = 0; attempt < 32; attempt++)
		{
			// (along the axis, the first at its end; round it; out from it)
			float along = n == 0 ? 1.0f : random_between(0.25f, 1.0f);
			vec3 attach = add(point, add(scale(axis, axis_length * along), v3(0.0f, -0.15f * axis_length * along * along, 0.0f)));
			vec3 out = rotated(perpendicular(axis), axis, random_between(0.0f, 2.0f * PI_F));
			// (hanging: out from the axis and down, the end one along it)
			vec3 hang = n == 0 ? normalized(add(axis, scale(down, 0.5f))) : normalized(add(scale(out, 0.9f), scale(down, 0.7f)));
			vec3 center = add(attach, scale(hang, pedicel + radii[n]));
			float overlap = 0.0f;

			for (int m = 0; m < n; m++)
			{
				vec3 apart = sub(center, centers[m]);
				float gap = sqrtf(dot(apart, apart)) - 0.97f * (radii[n] + radii[m]);

				overlap += gap < 0.0f ? -gap : 0.0f;
			}
			if (overlap < best_overlap)
			{
				best_overlap = overlap;
				best_center = center;
				best_attach = attach;
			}
			if (overlap <= 0.0f)
			{
				break;
			}
		}
		centers[n] = best_center;
		{
			vec3 hang = normalized(sub(best_center, best_attach));
			vec3 foot = sub(best_center, scale(hang, lengths[n] * 0.5f));
			vec3 reach = sub(foot, best_attach);
			float reach_length = sqrtf(dot(reach, reach));

			// (its stalk from the axis to its foot: aimed a little above
			// it, for the stalk's droop)
			if (reach_length > 1e-4f)
			{
				vec3 aim = add(reach, v3(0.0f, 0.15f * reach_length, 0.0f));

				add_fruit_stalk_piece(plant, best_attach, normalized(aim), reach_length, stalk_radius * 0.8f, places[n], 0.5f, 1.0f, random_value, 4,
					false);
			}
			plant->mesh.plant_random = random_value;
			add_fruit_body(plant, foot, hang, lengths[n], widths[n], true, true, places[n]);
			plant->fruits_grown++;
		}
	}
}

// A cluster of fruit at a point of a branch going along direction (its
// radius there)
static void add_fruit_cluster(plant_t *plant, vec3 point, vec3 direction, float branch_radius)
{
	int count = plant->cluster_minimum + random_index(plant->cluster_maximum - plant->cluster_minimum + 1);
	float azimuth = random_between(0.0f, 2.0f * PI_F);

	if (plant->fruit_bunch > 0.0f && count > 1)
	{
		add_fruit_bunch(plant, point, direction, count);
		return;
	}
	for (int n = 0; n < count; n++)
	{
		const cell_place_t *place = &plant->fruits[random_index(plant->fruit_count)];
		float size = random_between(0.85f, 1.15f);
		float length = plant->fruit_length * size;
		float width = (plant->fruit_width > 0.0f ? plant->fruit_width : plant->fruit_length * place->aspect) * size;
		// Each of a cluster leans its own way
		vec3 lean = rotated(perpendicular(direction), direction, azimuth + 2.0f * PI_F * (float)n / (float)(count > 0 ? count : 1));
		vec3 axis;
		vec3 foot = point;

		switch (plant->fruit_hang)
		{
			case FRUIT_UP:
				axis = normalized(add(v3(0.0f, 1.0f, 0.0f), scale(lean, count > 1 ? 0.35f : 0.12f)));
				foot = add(point, scale(axis, branch_radius * 0.5f));
				break;
			case FRUIT_OUT:
			{
				vec3 out = rotated(perpendicular(direction), direction, azimuth + 2.0f * PI_F * (float)n / (float)(count > 0 ? count : 1));

				axis = normalized(add(out, scale(direction, 0.4f)));
				foot = add(point, scale(out, branch_radius));
				break;
			}
			case FRUIT_DOWN:
			default:
				axis = normalized(add(v3(0.0f, -1.0f, 0.0f), scale(lean, count > 1 ? 0.45f : 0.15f)));
				break;
		}
		if (plant->fruit_stalk > 0.0f)
		{
			float stalk = plant->fruit_stalk * random_between(0.8f, 1.2f);

			add_fruit_stalk(plant, foot, axis, stalk, fmaxf(0.0012f, 0.04f * width), place);
			foot = add(add(foot, scale(axis, stalk)), v3(0.0f, -0.15f * stalk, 0.0f));
		}
		add_fruit_body(plant, foot, axis, length, width, plant->fruit_hang == FRUIT_DOWN, plant->fruit_stalk > 0.0f, place);
		plant->fruits_grown++;
	}
}

// Fruit on a finest branch or a twig (from start along direction, this
// long): --fruit-per-branch clusters on average, where the zone has them,
// on its outer part
static void fruit_along(plant_t *plant, vec3 start, vec3 direction, float length, float radius)
{
	float expected;
	int count;

	if (plant->fruit_count == 0 || plant->fruit_per_branch <= 0.0f)
	{
		return;
	}
	expected = plant->fruit_per_branch * fruit_zone_chance(plant, add(start, scale(direction, length * 0.7f)));
	count = (int)expected + (random_unit() < expected - floorf(expected) ? 1 : 0);
	for (int i = 0; i < count; i++)
	{
		// (towards its tip as fruit_tip says: at 1, on its last tenth)
		vec3 point = add(start, scale(direction, length * random_between(0.4f + 0.5f * plant->fruit_tip, 0.95f + 0.05f * plant->fruit_tip)));

		if (foliage_here(plant, point))
		{
			add_fruit_cluster(plant, point, direction, radius);
		}
	}
}

// Leaves along a branch that is not a finest one (--loose-leaves): they
// break the outline twigs would leave, and fill the crown's inside
static void add_loose_leaves(plant_t *plant, const branch_t *branch)
{
	int count = (int)(plant->loose_leaves * branch->length + random_unit());

	for (int i = 0; i < count && plant->leaf_count > 0; i++)
	{
		float t = 0.15f + 0.85f * random_unit();
		vec3 point;
		vec3 direction;
		float radius;
		vec3 out;
		vec3 along;

		branch_at(branch, t, &point, &direction, &radius);
		if (!foliage_here(plant, point))
		{
			continue;
		}
		out = rotated(perpendicular(direction), direction, random_between(0.0f, 2.0f * PI_F));
		along = normalized(add(add(out, scale(direction, 0.5f)), v3(0.0f, random_between(-0.2f, 0.3f), 0.0f)));
		add_picture(&plant->mesh, add(point, scale(out, radius)), along, normalized(cross(along, random_direction())),
			plant->leaf_size * random_between(0.8f, 1.2f), crown_normal(plant, point), &plant->leaves[random_index(plant->leaf_count)]);
	}
}

// Its grid: this many quads along it, across it
static const int CURVED_TWIG_ALONG = 4;
static const int CURVED_TWIG_ACROSS = 3;

// A twig as one card (kind twig_curved), a grid: arched across its width
// (its middle up, a fir's spray seen end on), its tip drooping, twisted a
// little along it; so seen edge on it still shows (two crossed cards are
// what a flat one needs for that). Lit with normal, as every card
// A curved twig laid along its branch (add_twig_row sets it, NULL after):
// its middle line the branch's own line from t on (straight on past its
// end), out to one side of it by share of the way along it (the twigs of a
// row to either side in turn), so a hanging whip's twigs hang with it
typedef struct
{
	const branch_t *branch;
	float t;
	float out;
} twig_follow_t;

static twig_follow_t twig_follow;

static void add_curved_twig(mesh_t *mesh, vec3 base, vec3 along_unit, vec3 across_unit, float length, vec3 normal,
	const cell_place_t *place, float twig_arch, float twig_roll)
{
	float width = length * place->aspect;
	vec3 up_face = normalized(cross(along_unit, across_unit));
	// (--twig-arch: how far its sides bend down, of its width; else a
	// little)
	float arch = width * (twig_arch > 0.0f ? twig_arch * random_between(0.8f, 1.2f) : random_between(0.10f, 0.18f));
	float droop = length * random_between(0.08f, 0.2f);
	float twist = random_between(-0.25f, 0.25f);
	uint32_t first = (uint32_t)mesh->vertex_count;
	int columns = CURVED_TWIG_ACROSS + 1;
	vec3 previous_side = across_unit;

	// (its face up: the arch's middle goes up)
	if (up_face.y < 0.0f)
	{
		up_face = scale(up_face, -1.0f);
		across_unit = scale(across_unit, -1.0f);
	}
	// (turned round its own line a little, each its own way: not all of
	// them square to the same look; none asked, no random number taken)
	if (twig_roll > 0.0f)
	{
		float roll = random_between(-twig_roll, twig_roll);

		up_face = rotated(up_face, along_unit, roll);
		across_unit = rotated(across_unit, along_unit, roll);
	}
	mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 17u);
	mesh->plant_extra = 0.0f;
	for (int row = 0; row <= CURVED_TWIG_ALONG; row++)
	{
		float t = (float)row / (float)CURVED_TWIG_ALONG;
		float angle = twist * t;
		vec3 side = rotated(across_unit, along_unit, angle);
		vec3 face = rotated(up_face, along_unit, angle);
		// (the droop grows to its tip; the arch flattens a little there)
		vec3 spine = add(add(base, scale(along_unit, length * t)), v3(0.0f, -droop * t * t, 0.0f));

		if (twig_follow.branch != NULL)
		{
			// (along its branch instead: from where it sits, as far along
			// it as along itself, out to its side more the farther out)
			const branch_t *branch = twig_follow.branch;
			float reach = twig_follow.t + length * t / fmaxf(branch->length, 1e-3f);
			float past = fmaxf(reach - 1.0f, 0.0f) * branch->length;
			vec3 way;
			vec3 out;
			float radius;

			branch_at(branch, fminf(reach, 1.0f), &spine, &way, &radius);
			spine = add(spine, scale(way, past));
			out = cross(v3(0.0f, 1.0f, 0.0f), way);
			out = dot(out, out) > 1e-4f ? normalized(out) : perpendicular(way);
			// (its cross-section turned with the branch's way: across it
			// level, its face up at its foot; on from there the side
			// carried on from the row before, so where the branch hangs
			// past straight down the card does not turn over about itself,
			// a bow tie, but goes on face down)
			side = out;
			if (row == 0)
			{
				if (cross(way, side).y < 0.0f)
				{
					side = scale(side, -1.0f);
				}
			}
			else
			{
				// (the row before's side, square to the way here: turns no
				// more than the branch does, even where it bends sharply
				// towards straight down and level across swings about)
				vec3 carried = sub(previous_side, scale(way, dot(previous_side, way)));

				if (dot(carried, carried) > 1e-4f)
				{
					side = normalized(carried);
				}
				else if (dot(side, previous_side) < 0.0f)
				{
					side = scale(side, -1.0f);
				}
			}
			previous_side = side;
			spine = add(spine, scale(side, twig_follow.out * length * t));
			face = normalized(cross(way, side));
			face = rotated(face, way, angle);
			side = rotated(side, way, angle);
		}

		mesh->plant_along = t;
		for (int column = 0; column < columns; column++)
		{
			float s = (float)column / (float)CURVED_TWIG_ACROSS;
			float from_stem = s - place->anchor;
			float centered = 2.0f * s - 1.0f;
			float lift = arch * (1.0f - centered * centered) * (1.0f - 0.4f * t);
			vec3 position = add(add(spine, scale(side, width * from_stem)), scale(face, lift));

			add_vertex(mesh, position, normal, side, scale(along_unit, -1.0f), place->uv[0] + (place->uv[2] - place->uv[0]) * s,
				place->uv[3] + (place->uv[1] - place->uv[3]) * t);
		}
	}
	mesh->plant_along = 0.0f;
	for (int row = 0; row < CURVED_TWIG_ALONG; row++)
	{
		for (int column = 0; column < CURVED_TWIG_ACROSS; column++)
		{
			uint32_t a = first + (uint32_t)(row * columns + column);
			uint32_t b = a + 1;
			uint32_t c = b + (uint32_t)columns;
			uint32_t d = a + (uint32_t)columns;

			add_triangle(mesh, MATERIAL_FOLIAGE, a, b, c);
			add_triangle(mesh, MATERIAL_FOLIAGE, a, c, d);
		}
	}
	// (of one handedness all over, as a strip: worked out at each vertex it
	// flipped from row to row where the card's way crossed the crown's normal)
	strip_one_handed(mesh, first);
	shade_vertices(mesh, first, (uint32_t)((CURVED_TWIG_ALONG + 1) * columns), random_between(0.8f, 1.12f));
}

// One needle cone (kind brushes): a whorl of needles round a shoot, the
// shoot through its middle: narrow strips (the twig picture: a few needles
// side by side, their feet at the bottom) from the shoot's surface, opening
// forward and out (spread from the shoot's way), needle_length long, all
// round it, so together they make an open cone. Strips, not a skin cut in
// sectors: each keeps its picture's shape (a sector's trapezoid bent every
// needle at its diagonal), and the gaps between them widen outwards as
// between real needles. Each a little off in its angles and length
static void add_needle_cone(plant_t *plant, vec3 foot, vec3 axis, float shoot_radius, float needle_length, float spread, vec3 normal)
{
	int strips = plant->kind->brush_strips;
	vec3 u = rotated(perpendicular(axis), axis, random_between(0.0f, 2.0f * PI_F));
	vec3 w = cross(axis, u);
	int order[32];
	bool taken[32];

	// The order the levels of detail thin them in: each next the farthest
	// round from those before it, so that any first share of them is
	// spread evenly round the shoot (not all gone from one side)
	memset(taken, 0, sizeof(taken));
	order[0] = 0;
	taken[0] = true;
	for (int k = 1; k < strips; k++)
	{
		int best = 0;
		int best_distance = -1;

		for (int i = 0; i < strips; i++)
		{
			int nearest = strips;

			if (taken[i])
			{
				continue;
			}
			for (int j = 0; j < k; j++)
			{
				int apart = abs(i - order[j]);

				apart = apart < strips - apart ? apart : strips - apart;
				nearest = apart < nearest ? apart : nearest;
			}
			if (nearest > best_distance)
			{
				best_distance = nearest;
				best = i;
			}
		}
		order[k] = best;
		taken[best] = true;
	}
	for (int k = 0; k < strips; k++)
	{
		int i = order[k];
		const cell_place_t *place = &plant->twigs[random_index(plant->twig_count)];
		float angle = ((float)i + random_between(-0.3f, 0.3f)) / (float)strips * 2.0f * PI_F;
		vec3 out = add(scale(u, cosf(angle)), scale(w, sinf(angle)));
		float here_spread = spread + random_between(-0.12f, 0.12f);
		float length = needle_length * random_between(0.85f, 1.05f);
		vec3 along = normalized(add(scale(axis, cosf(here_spread)), scale(out, sinf(here_spread))));
		vec3 across = cross(axis, out);

		plant->mesh.foliage_rank = (uint8_t)k;
		add_card(&plant->mesh, add(foot, scale(out, shoot_radius)), scale(along, length), scale(across, length * place->aspect), normal, place);
	}
	plant->mesh.foliage_rank = 0;
}

// One shoot with its needles (kind brushes): a thin bark tube, bare low
// down, its needles in cones along its upper part, those nearer its tip
// pointing more forward (closing round the bud)
static void add_brush(plant_t *plant, vec3 foot, vec3 axis, float length, vec3 normal)
{
	branch_t shoot;
	float radius = fmaxf(length * 0.02f, 0.002f);
	float needle_length = length * 0.32f;
	float needles_from = 0.38f;
	uint8_t level = plant->mesh.bark_level;
	int cones;

	trace_branch(&shoot, foot, axis, length, radius, 0.5f, random_between(0.05f, 0.2f), 0.0f, length / 3.0f);
	plant->mesh.bark_level = BARK_LEVEL_STALK;
	add_tube(plant, &shoot, 4, radius, MATERIAL_BARK);
	plant->mesh.bark_level = level;
	// (a cone each brush_spacing of a needle's length, half by default:
	// gaps between, the shoot showing through, as a pine's)
	cones = (int)ceilf((1.0f - needles_from) * length / (needle_length * plant->kind->brush_spacing));
	cones = cones < 2 ? 2 : (cones > 16 ? 16 : cones);
	for (int i = 0; i < cones; i++)
	{
		float t = needles_from + (0.97f - needles_from) * ((float)i + random_between(0.0f, 0.4f)) / (float)cones;
		float near_tip = (float)i / (float)(cones - 1);
		vec3 point;
		vec3 heading;
		float here_radius;

		branch_at(&shoot, t, &point, &heading, &here_radius);
		add_needle_cone(plant, point, heading, here_radius, needle_length * (1.0f - 0.25f * near_tip * near_tip),
			random_between(0.8f, 1.0f) * (1.0f - 0.4f * near_tip * near_tip), normal);
	}
}

// A twig as a spray of shoots (kind brushes): its leader along it, and
// shoots out of it round about (by the golden angle), the lower longer, all
// turning up at their ends (a pine's candles), each a brush
static void add_brush_twig(plant_t *plant, vec3 start, vec3 direction, float length, vec3 normal)
{
	int shoots = 1 + random_index(3);
	float turn = random_between(0.0f, 2.0f * PI_F);
	vec3 across;

	direction = normalized(add(direction, v3(0.0f, 0.35f, 0.0f)));
	across = perpendicular(direction);
	add_brush(plant, start, direction, length, normal);
	for (int i = 0; i < shoots; i++)
	{
		float t = 0.25f + 0.35f * ((float)i + random_between(0.0f, 0.6f)) / (float)shoots;
		float out_angle = random_between(0.55f, 0.9f);
		vec3 out = rotated(across, direction, turn + (float)i * 2.39996f);
		vec3 heading = normalized(add(add(scale(direction, cosf(out_angle)), scale(out, sinf(out_angle))), v3(0.0f, 0.3f, 0.0f)));

		add_brush(plant, add(start, scale(direction, length * t)), heading, length * random_between(0.5f, 0.68f) * (1.15f - 0.5f * t), normal);
	}
}

static void add_twig_cards(plant_t *plant, vec3 start, vec3 direction, float length);

// A twig: its cards one group (grow_lod keeps them or leaves them out together)
static void add_twig_one(plant_t *plant, vec3 start, vec3 direction, float length)
{
	plant->mesh.foliage_group++;
	plant->mesh.foliage_group_held = true;
	add_twig_cards(plant, start, direction, length);
	plant->mesh.foliage_group_held = false;
}

static void add_twig_cards(plant_t *plant, vec3 start, vec3 direction, float length)
{
	// Two cards crossed, so it shows from every side; the flatter the kind,
	// the more both lie level (a shallow V seen end on), the way fir sprays
	// spread
	float flat = plant->kind->twig_flat;
	vec3 level = v3(direction.x, 0.0f, direction.z);

	// None low down in the shade (leaves_from)
	if (!foliage_here(plant, add(start, scale(direction, length * 0.5f))))
	{
		return;
	}
	vec3 side;
	vec3 other;
	vec3 normal;
	const cell_place_t *place = &plant->twigs[random_index(plant->twig_count)];
	float between;

	if (flat > 0.0f && dot(level, level) > 1e-4f)
	{
		direction = normalized(add(scale(direction, 1.0f - 0.7f * flat), scale(normalized(level), 0.7f * flat)));
		side = rotated(normalized(cross(v3(0.0f, 1.0f, 0.0f), direction)), direction, random_between(-0.3f, 0.3f) * (1.0f - flat));
	}
	else
	{
		side = rotated(perpendicular(direction), direction, random_between(0.0f, PI_F));
	}
	between = (0.5f * PI_F) * (1.0f - flat) + 0.35f * flat;
	other = rotated(side, direction, between);
	length *= plant->kind->twig_scale;
	normal = crown_normal(plant, add(start, scale(direction, length * 0.5f)));
	if (plant->kind->brushes)
	{
		add_brush_twig(plant, start, direction, length, normal);
		fruit_along(plant, start, direction, length * 0.8f, 0.004f);
		return;
	}
	if (plant->kind->twig_curved)
	{
		// One card: of the two, the one lying the flattest
		vec3 side_face = cross(direction, side);
		vec3 other_face = cross(direction, other);

		add_curved_twig(&plant->mesh, start, direction, fabsf(side_face.y) >= fabsf(other_face.y) ? side : other, length, normal, place,
			plant->twig_arch, plant->twig_roll);
	}
	else if (plant->twig_density > 0.0f)
	{
		// (dense twigs, --twig-density: one plane each, lying about level,
		// tilted a little this way or that; the many of them close the
		// crown, no cross needed)
		vec3 across = cross(v3(0.0f, 1.0f, 0.0f), direction);

		across = dot(across, across) > 1e-4f ? normalized(across) : perpendicular(direction);
		across = rotated(across, direction, random_between(-0.4f, 0.4f));
		add_picture(&plant->mesh, start, direction, across, length, normal, place);
	}
	else
	{
		add_picture(&plant->mesh, start, direction, side, length, normal, place);
		add_picture(&plant->mesh, start, direction, other, length, normal, place);
	}
	fruit_along(plant, start, direction, length * 0.8f, 0.004f);
}

// A twig from start along direction, length long before the kind's
// twig_scale (a side twig, a filling one, one at a branch's tip): with
// --twig-size that size instead (a little more or less), whatever
// length it was to have; never shorter than the plant's twig_floor
static void add_twig(plant_t *plant, vec3 start, vec3 direction, float length)
{
	if (plant->twig_size > 0.0f)
	{
		length = plant->twig_size * random_between(0.9f, 1.1f) / plant->kind->twig_scale;
	}
	else if (length < plant->twig_floor)
	{
		// (a short branch's: the leaves the size of the others')
		length = plant->twig_floor * random_between(0.9f, 1.1f);
	}
	add_twig_one(plant, start, direction, length);
}

// The twigs of a finest branch with --twig-size or --twig-density: as
// leaves along it, their feet on it from its foot to near its tip, each
// out along it where it is, to either side in turn a little; as many as
// the density says a meter (else spaced by most of their size); each
// that size (else as long as the space they stand for)
static void add_twig_row(plant_t *plant, const branch_t *branch)
{
	int pieces = plant->twig_density > 0.0f ? (int)lroundf(branch->length * plant->twig_density)
		: (int)ceilf(branch->length / (plant->twig_size * 0.6f));

	pieces = pieces < 1 ? 1 : (pieces > 48 ? 48 : pieces);
	for (int i = 0; i < pieces; i++)
	{
		float t = ((float)i + random_between(0.15f, 0.45f)) / (float)pieces;
		vec3 point;
		vec3 heading;
		float radius;
		vec3 side;
		float size = plant->twig_size > 0.0f ? plant->twig_size * random_between(0.9f, 1.1f)
			: branch->length / (float)pieces * 1.15f * plant->kind->twig_scale;

		branch_at(branch, t, &point, &heading, &radius);
		side = cross(v3(0.0f, 1.0f, 0.0f), heading);
		side = dot(side, side) > 1e-4f ? normalized(side) : perpendicular(heading);
		float out = pieces > 1 ? ((i & 1) != 0 ? 0.35f : -0.35f) * random_between(0.6f, 1.2f) : 0.0f;

		heading = normalized(add(heading, scale(side, out)));
		// (a curved one laid along the branch from here, out to its side)
		twig_follow.branch = branch;
		twig_follow.t = t;
		twig_follow.out = out;
		add_twig_one(plant, point, heading, size / plant->kind->twig_scale);
		twig_follow.branch = NULL;
	}
}

// Its grid: this many quads along a bough, across it
static const int BRANCH_CARD_ALONG = 8;
static const int BRANCH_CARD_ACROSS = 4;
// How far its middle is arched up, of its width
static const float BRANCH_CARD_ARCH = 0.12f;

// Where a bough's card is at t along it (0 its foot .. 1 its end; the card
// card_length long, on the branch and past its tip straight on): the
// point on its middle line, the way it goes, level across it, its face (up)
static void bough_frame(const branch_t *branch, float card_length, float t, vec3 *spine_out, vec3 *direction_out, vec3 *side_out,
	vec3 *face_out)
{
	float along_meters = t * card_length;
	float unused_radius;
	vec3 side;

	if (along_meters <= branch->length || branch->length <= 1e-4f)
	{
		branch_at(branch, branch->length > 1e-4f ? along_meters / branch->length : 0.0f, spine_out, direction_out, &unused_radius);
	}
	else
	{
		*direction_out = branch->directions[branch->count - 1];
		*spine_out = add(branch->points[branch->count - 1], scale(*direction_out, along_meters - branch->length));
	}
	side = cross(v3(0.0f, 1.0f, 0.0f), *direction_out);
	side = dot(side, side) > 1e-4f ? normalized(side) : perpendicular(*direction_out);
	*side_out = side;
	*face_out = normalized(cross(*direction_out, side));
}

// A point of a bough's card at s across it (0 .. 1 of the picture's width,
// its stem at anchor), t along it, lifted along its face by offset; face_out:
// its face there
static vec3 bough_card_point(const branch_t *branch, float card_length, float width, float anchor, float offset, float s, float t,
	vec3 *face_out)
{
	vec3 spine;
	vec3 direction;
	vec3 side;
	vec3 face;
	float centered = 2.0f * s - 1.0f;
	float lift = width * BRANCH_CARD_ARCH * (1.0f - centered * centered) + offset;

	bough_frame(branch, card_length, t, &spine, &direction, &side, &face);
	if (face_out != NULL)
	{
		*face_out = face;
	}
	return add(add(spine, scale(side, width * (s - anchor))), scale(face, lift));
}

// One layer of a bough's card: along the branch from its foot (the
// picture's stem at the trunk) on past its tip (the picture this many
// times as long as the branch), across it level, arched up in its middle;
// lifted along its face by offset (the layer under it: below 0); mirrored:
// the picture turned over (the one under, seen from below)
static void add_branch_card_layer(plant_t *plant, const branch_t *branch, float card_length, const cell_place_t *place, float offset,
	bool mirrored)
{
	mesh_t *mesh = &plant->mesh;
	float width = card_length * place->aspect;
	uint32_t first = (uint32_t)mesh->vertex_count;
	int columns = BRANCH_CARD_ACROSS + 1;

	mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 17u);
	mesh->plant_extra = 0.0f;
	for (int row = 0; row <= BRANCH_CARD_ALONG; row++)
	{
		float t = (float)row / (float)BRANCH_CARD_ALONG;
		vec3 spine;
		vec3 direction;
		vec3 side;
		vec3 face;

		bough_frame(branch, card_length, t, &spine, &direction, &side, &face);
		mesh->plant_along = t;
		for (int column = 0; column < columns; column++)
		{
			float s = (float)column / (float)BRANCH_CARD_ACROSS;
			vec3 position = bough_card_point(branch, card_length, width, place->anchor, offset, s, t, NULL);
			float u = mirrored ? 1.0f - s : s;

			add_vertex(mesh, position, crown_normal(plant, position), side, scale(direction, -1.0f),
				place->uv[0] + (place->uv[2] - place->uv[0]) * u, place->uv[3] + (place->uv[1] - place->uv[3]) * t);
		}
	}
	mesh->plant_along = 0.0f;
	for (int row = 0; row < BRANCH_CARD_ALONG; row++)
	{
		for (int column = 0; column < BRANCH_CARD_ACROSS; column++)
		{
			uint32_t a = first + (uint32_t)(row * columns + column);
			uint32_t b = a + 1;
			uint32_t c = b + (uint32_t)columns;
			uint32_t d = a + (uint32_t)columns;

			add_triangle(mesh, MATERIAL_FOLIAGE, a, b, c);
			add_triangle(mesh, MATERIAL_FOLIAGE, a, c, d);
		}
	}
	shade_vertices(mesh, first, (uint32_t)((BRANCH_CARD_ALONG + 1) * columns), random_between(0.85f, 1.1f));
}

// A bough (kind branch_cards): its bark (seen from under it), and its
// picture along it in two layers a few centimeters apart: one seen from
// above, under it another (the picture turned over, another one if there
// are more), seen from below; between them, seen edge on, the bough has
// some thickness. Kept (plant->boughs) for the snow (bake_snow)
static void add_branch_card(plant_t *plant, const branch_t *branch, int sides, float radius)
{
	float card_length = branch->length * plant->kind->twig_scale;
	int top = random_index(plant->twig_count);
	int under = plant->twig_count > 1 ? (top + 1 + random_index(plant->twig_count - 1)) % plant->twig_count : top;
	float gap = fminf(fmaxf(card_length * 0.015f, 0.02f), 0.06f);
	bough_t *bough;

	plant->mesh.bark_level = 1;
	// A bare one (low in the shade): a dead stub, half as long, not sticking
	// out past the living ones round it
	if (!foliage_here(plant, branch->points[branch->count / 2]))
	{
		branch_t stub = *branch;

		stub.count = stub.count / 2 > 2 ? stub.count / 2 : 2;
		stub.length *= (float)(stub.count - 1) / (float)(branch->count - 1 > 0 ? branch->count - 1 : 1);
		add_tube(plant, &stub, sides, radius, MATERIAL_BARK);
		return;
	}
	if (plant->bough_count == plant->bough_capacity)
	{
		plant->bough_capacity = plant->bough_capacity > 0 ? plant->bough_capacity * 2 : 64;
		plant->boughs = checked_realloc(plant->boughs, sizeof(bough_t) * (size_t)plant->bough_capacity);
	}
	bough = &plant->boughs[plant->bough_count++];
	memset(bough, 0, sizeof(*bough));
	bough->branch = *branch;
	bough->card_length = card_length;
	bough->place = plant->twigs[top];
	bough->width = card_length * bough->place.aspect;
	bough->top_offset = 0.5f * gap;
	bough->gap = gap;
	bough->first_vertex = (uint32_t)plant->mesh.vertex_count;
	add_tube(plant, branch, sides, radius, MATERIAL_BARK);
	bough->top_first = (uint32_t)plant->mesh.vertex_count;
	add_branch_card_layer(plant, branch, card_length, &plant->twigs[top], 0.5f * gap, false);
	add_branch_card_layer(plant, branch, card_length, &plant->twigs[under], -0.5f * gap, true);
	fruit_along(plant, branch->points[branch->count / 2], branch->directions[branch->count / 2], branch->length * 0.5f, 0.004f);
	bough->vertex_end = (uint32_t)plant->mesh.vertex_count;
}

// ---------------------------------------------------------------------------
// The winter's snow baked in (kind branch_cards: whole boughs; object_format.h,
// OBJECT_FILE_SNOW). Snow falls straight down on the tree, a path every
// SNOW_RAY_SPACING: where it meets a bough's top card on its picture (not
// through the gaps between its shoots), most of it stays, the more the
// flatter the card; what is left falls on to the next one down. What each
// bough caught, smoothed (it bridges the gaps), is the snow lying on it, a
// mesh of its own over its card. Each bough sags under its load (and under
// what rests on it from the one above), the more the farther out (as a
// beam held at one end); where its end would go into the snow on the one
// below, it rests on it instead, and that one carries some of its load. A
// few rounds of that, top down, so they settle on one another. Not a
// physical simulation: a model tuned to look right (the sag: SNOW_BEND of a
// bough's length under SNOW_BEND_LOAD kilograms a meter, the kind's
// snow_sag over the fir's 0.06 times that)

static const float SNOW_RAY_SPACING = 0.025f;   // meters between the snow's paths down
static const float SNOW_CATCH = 0.55f;          // of what reaches a card's needles, what stays there
static const float SNOW_DEPTH = 0.13f;          // meters on a bough that caught all that fell on it (in lumps: some more, some less)
static const float SNOW_DENSITY = 150.0f;       // kilograms a cubic meter (fresh, a little settled)
static const float SNOW_BEND_LOAD = 15.0f;      // kilograms a meter of bough under which it sags
static const float SNOW_BEND = 0.3f;            // this much of its length (at its end)
static const float SNOW_MOST_BEND = 0.5f;       // of its length at the most
static const float SNOW_LIFT = 0.008f;          // the snow's foot over its card (meters)
static const float SNOW_CLEARANCE = 0.01f;      // a bough resting on the snow of the one below: this far over it
static const int SNOW_ROUNDS = 4;

// How far along a bough bends (0 its foot .. 1 its end), of how far its end
// does: a beam held at one end under a load all along it; past its end
// (the card goes on) straight on
static float snow_sag_shape(float x)
{
	if (x <= 0.0f)
	{
		return 0.0f;
	}
	if (x <= 1.0f)
	{
		return (6.0f * x * x - 4.0f * x * x * x + x * x * x * x) / 3.0f;
	}
	return 1.0f + (4.0f / 3.0f) * (x - 1.0f);
}

// How far along its branch (0 .. 1, past 1 beyond its tip) a point of a
// bough is, by the branch's chord from its foot
static float bough_along(const bough_t *bough, vec3 point)
{
	vec3 foot = bough->branch.points[0];
	vec3 chord = sub(bough->branch.points[bough->branch.count - 1], foot);
	float length = sqrtf(dot(chord, chord));

	if (length < 1e-4f)
	{
		return 0.0f;
	}
	return fmaxf(dot(sub(point, foot), chord) / (length * length), 0.0f);
}

// Where a point of a bough goes under all of its snow: down by its sag
// there, and in a little towards its foot (it bends, it does not stretch)
static vec3 bough_sag_offset(const bough_t *bough, vec3 point)
{
	float x = bough_along(bough, point);
	float down = bough->drop * snow_sag_shape(x);
	vec3 chord = sub(bough->branch.points[bough->branch.count - 1], bough->branch.points[0]);
	vec3 level = v3(chord.x, 0.0f, chord.z);
	float level_length = sqrtf(dot(level, level));
	float pull = down * down / (2.0f * fmaxf(x * bough->branch.length, 0.3f));
	vec3 offset = v3(0.0f, -down, 0.0f);

	if (level_length > 1e-4f)
	{
		offset = add(offset, scale(level, -fminf(pull, 0.5f * down) / level_length));
	}
	return offset;
}

// The atlas' alpha at u, v (0..1, v from its top)
static float atlas_alpha(const atlas_t *atlas, float u, float v)
{
	int x = (int)(u * (float)atlas->size);
	int y = (int)(v * (float)atlas->size);

	x = x < 0 ? 0 : (x >= atlas->size ? atlas->size - 1 : x);
	y = y < 0 ? 0 : (y >= atlas->size ? atlas->size - 1 : y);
	return (float)atlas->pixels[((size_t)y * (size_t)atlas->size + (size_t)x) * 4 + 3] / 255.0f;
}

// Where a path straight down at x, z meets a bough's top card (its
// vertices as they are, each moved by moved[] if given: index from the
// card's first), the highest place: false if it does not. Its height there,
// and where on the card (s across, t along; 0..1), the atlas there, how
// level the card is there (its face's up, 0..1)
typedef struct
{
	float height;
	float s;
	float t;
	float u;
	float v;
	float level;
} card_hit_t;

static bool bough_card_hit(const mesh_t *mesh, const bough_t *bough, const vec3 *moved, float x, float z, card_hit_t *hit)
{
	int columns = BRANCH_CARD_ACROSS + 1;
	bool found = false;

	for (int row = 0; row < BRANCH_CARD_ALONG; row++)
	{
		for (int column = 0; column < BRANCH_CARD_ACROSS; column++)
		{
			int corner[4] = { row * columns + column, row * columns + column + 1, (row + 1) * columns + column + 1, (row + 1) * columns + column };
			float corner_s[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
			float corner_t[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
			vec3 point[4];

			for (int k = 0; k < 4; k++)
			{
				const float *position = mesh->vertices[bough->top_first + (uint32_t)corner[k]].position;

				point[k] = v3(position[0], position[1], position[2]);
				if (moved != NULL)
				{
					point[k] = add(point[k], moved[corner[k]]);
				}
			}
			for (int half = 0; half < 2; half++)
			{
				int a = 0;
				int b = half == 0 ? 1 : 2;
				int c = half == 0 ? 2 : 3;
				// (barycentric, in x, z)
				float denominator = (point[b].z - point[c].z) * (point[a].x - point[c].x) + (point[c].x - point[b].x) * (point[a].z - point[c].z);
				float wa;
				float wb;
				float wc;
				float height;

				if (fabsf(denominator) < 1e-9f)
				{
					continue;
				}
				wa = ((point[b].z - point[c].z) * (x - point[c].x) + (point[c].x - point[b].x) * (z - point[c].z)) / denominator;
				wb = ((point[c].z - point[a].z) * (x - point[c].x) + (point[a].x - point[c].x) * (z - point[c].z)) / denominator;
				wc = 1.0f - wa - wb;
				if (wa < 0.0f || wb < 0.0f || wc < 0.0f)
				{
					continue;
				}
				height = wa * point[a].y + wb * point[b].y + wc * point[c].y;
				if (!found || height > hit->height)
				{
					const object_file_vertex_t *va = &mesh->vertices[bough->top_first + (uint32_t)corner[a]];
					const object_file_vertex_t *vb = &mesh->vertices[bough->top_first + (uint32_t)corner[b]];
					const object_file_vertex_t *vc = &mesh->vertices[bough->top_first + (uint32_t)corner[c]];
					vec3 face = normalized(cross(sub(point[b], point[a]), sub(point[c], point[a])));

					found = true;
					hit->height = height;
					hit->s = ((float)column + wa * corner_s[a] + wb * corner_s[b] + wc * corner_s[c]) / (float)BRANCH_CARD_ACROSS;
					hit->t = ((float)row + wa * corner_t[a] + wb * corner_t[b] + wc * corner_t[c]) / (float)BRANCH_CARD_ALONG;
					hit->u = wa * va->uv[0] + wb * vb->uv[0] + wc * vc->uv[0];
					hit->v = wa * va->uv[1] + wb * vb->uv[1] + wc * vc->uv[1];
					hit->level = fabsf(face.y);
				}
			}
		}
	}
	return found;
}

// The snow's depth on a bough at s, t (0..1 of its card), between its cells
static float bough_snow_depth(const bough_t *bough, float s, float t)
{
	float x = s * (float)SNOW_CELLS_ACROSS - 0.5f;
	float y = t * (float)SNOW_CELLS_ALONG - 0.5f;
	int x0 = (int)floorf(x);
	int y0 = (int)floorf(y);
	float fx = x - (float)x0;
	float fy = y - (float)y0;
	float sum = 0.0f;

	for (int k = 0; k < 4; k++)
	{
		int cx = x0 + (k & 1);
		int cy = y0 + (k >> 1);
		float weight = ((k & 1) ? fx : 1.0f - fx) * ((k >> 1) ? fy : 1.0f - fy);

		if (cx >= 0 && cy >= 0 && cx < SNOW_CELLS_ACROSS && cy < SNOW_CELLS_ALONG)
		{
			sum += weight * bough->depth[cy][cx];
		}
	}
	return sum;
}

// A bough's box seen from above (its top card's)
static void bough_box(const mesh_t *mesh, const bough_t *bough, float box[4])
{
	uint32_t count = (uint32_t)((BRANCH_CARD_ALONG + 1) * (BRANCH_CARD_ACROSS + 1));

	box[0] = box[2] = mesh->vertices[bough->top_first].position[0];
	box[1] = box[3] = mesh->vertices[bough->top_first].position[2];
	for (uint32_t v = bough->top_first; v < bough->top_first + count; v++)
	{
		box[0] = fminf(box[0], mesh->vertices[v].position[0]);
		box[2] = fmaxf(box[2], mesh->vertices[v].position[0]);
		box[1] = fminf(box[1], mesh->vertices[v].position[2]);
		box[3] = fmaxf(box[3], mesh->vertices[v].position[2]);
	}
}

static const plant_t *sorting_plant;

// Higher feet first
static int compare_bough_heights(const void *a, const void *b)
{
	float height_a = sorting_plant->boughs[*(const int *)a].branch.points[0].y;
	float height_b = sorting_plant->boughs[*(const int *)b].branch.points[0].y;

	return height_a > height_b ? -1 : (height_a < height_b ? 1 : 0);
}

// The snow falling: what each bough catches (its depth grid, its load)
static void snow_fall(plant_t *plant, const atlas_t *atlas, float (*boxes)[4])
{
	mesh_t *mesh = &plant->mesh;
	float minimum_x = mesh->minimum.x;
	float minimum_z = mesh->minimum.z;
	int steps_x = (int)((mesh->maximum.x - mesh->minimum.x) / SNOW_RAY_SPACING) + 1;
	int steps_z = (int)((mesh->maximum.z - mesh->minimum.z) / SNOW_RAY_SPACING) + 1;
	float ray_area = SNOW_RAY_SPACING * SNOW_RAY_SPACING;
	typedef struct
	{
		card_hit_t hit;
		int bough;
	} fall_hit_t;
	fall_hit_t *hits = checked_realloc(NULL, sizeof(fall_hit_t) * (size_t)plant->bough_count);

	for (int iz = 0; iz < steps_z; iz++)
	{
		for (int ix = 0; ix < steps_x; ix++)
		{
			// (a little off the grid: no rows of snow)
			float x = minimum_x + ((float)ix + random_between(0.2f, 0.8f)) * SNOW_RAY_SPACING;
			float z = minimum_z + ((float)iz + random_between(0.2f, 0.8f)) * SNOW_RAY_SPACING;
			int count = 0;
			float left = 1.0f;

			for (int b = 0; b < plant->bough_count; b++)
			{
				card_hit_t hit;

				if (x < boxes[b][0] || x > boxes[b][2] || z < boxes[b][1] || z > boxes[b][3])
				{
					continue;
				}
				if (bough_card_hit(mesh, &plant->boughs[b], NULL, x, z, &hit))
				{
					// (in order, the highest first)
					int k = count++;

					while (k > 0 && hits[k - 1].hit.height < hit.height)
					{
						hits[k] = hits[k - 1];
						k--;
					}
					hits[k].hit = hit;
					hits[k].bough = b;
				}
			}
			for (int k = 0; k < count && left > 0.02f; k++)
			{
				const card_hit_t *hit = &hits[k].hit;
				bough_t *bough = &plant->boughs[hits[k].bough];
				float caught;
				float cx;
				float cy;

				if (atlas_alpha(atlas, hit->u, hit->v) < 0.5f)
				{
					continue;
				}
				// (it slides off what leans)
				caught = left * SNOW_CATCH * smooth_step(0.3f, 0.75f, hit->level);
				left -= caught;
				cx = fminf(fmaxf(hit->s * (float)SNOW_CELLS_ACROSS, 0.0f), (float)SNOW_CELLS_ACROSS - 0.001f);
				cy = fminf(fmaxf(hit->t * (float)SNOW_CELLS_ALONG, 0.0f), (float)SNOW_CELLS_ALONG - 0.001f);
				bough->depth[(int)cy][(int)cx] += caught * ray_area;
			}
		}
	}
	free(hits);
	// What it caught, of each cell's area, smoothed (the snow bridges the
	// gaps between the shoots, rounds off at its edges): its depth; thinner
	// out at the end, where the shoots are thinner
	for (int b = 0; b < plant->bough_count; b++)
	{
		bough_t *bough = &plant->boughs[b];
		float cell_area = (bough->width / (float)SNOW_CELLS_ACROSS) * (bough->card_length / (float)SNOW_CELLS_ALONG);
		static float smoothed[SNOW_CELLS_ALONG][SNOW_CELLS_ACROSS];

		for (int y = 0; y < SNOW_CELLS_ALONG; y++)
		{
			for (int x = 0; x < SNOW_CELLS_ACROSS; x++)
			{
				bough->depth[y][x] = fminf(bough->depth[y][x] / fmaxf(cell_area, 1e-6f), 1.0f);
			}
		}
		for (int pass = 0; pass < 2; pass++)
		{
			for (int y = 0; y < SNOW_CELLS_ALONG; y++)
			{
				for (int x = 0; x < SNOW_CELLS_ACROSS; x++)
				{
					float sum = 0.0f;

					for (int dy = -1; dy <= 1; dy++)
					{
						for (int dx = -1; dx <= 1; dx++)
						{
							int nx = x + dx;
							int ny = y + dy;

							sum += nx >= 0 && ny >= 0 && nx < SNOW_CELLS_ACROSS && ny < SNOW_CELLS_ALONG ? bough->depth[ny][nx] : 0.0f;
						}
					}
					smoothed[y][x] = sum / 9.0f;
				}
			}
			memcpy(bough->depth, smoothed, sizeof(smoothed));
		}
		// Lumps: a little more here, less there (at random, smoothed)
		{
			static float lumps[SNOW_CELLS_ALONG][SNOW_CELLS_ACROSS];

			for (int y = 0; y < SNOW_CELLS_ALONG; y++)
			{
				for (int x = 0; x < SNOW_CELLS_ACROSS; x++)
				{
					smoothed[y][x] = random_between(0.0f, 1.0f);
				}
			}
			for (int y = 0; y < SNOW_CELLS_ALONG; y++)
			{
				for (int x = 0; x < SNOW_CELLS_ACROSS; x++)
				{
					float sum = 0.0f;
					int count = 0;

					for (int dy = -1; dy <= 1; dy++)
					{
						for (int dx = -1; dx <= 1; dx++)
						{
							int nx = x + dx;
							int ny = y + dy;

							if (nx >= 0 && ny >= 0 && nx < SNOW_CELLS_ACROSS && ny < SNOW_CELLS_ALONG)
							{
								sum += smoothed[ny][nx];
								count++;
							}
						}
					}
					lumps[y][x] = 0.55f + 0.9f * sum / (float)count;
				}
			}
			for (int y = 0; y < SNOW_CELLS_ALONG; y++)
			{
				for (int x = 0; x < SNOW_CELLS_ACROSS; x++)
				{
					bough->depth[y][x] *= lumps[y][x];
				}
			}
		}
		bough->load = 0.0f;
		for (int y = 0; y < SNOW_CELLS_ALONG; y++)
		{
			float t = ((float)y + 0.5f) / (float)SNOW_CELLS_ALONG;

			for (int x = 0; x < SNOW_CELLS_ACROSS; x++)
			{
				// (none where too little lies: no thin film all over)
				float covered = smooth_step(0.08f, 0.5f, bough->depth[y][x]);

				bough->depth[y][x] = SNOW_DEPTH * covered * (1.0f - 0.35f * t);
				bough->load += bough->depth[y][x] * cell_area * SNOW_DENSITY;
			}
		}
	}
}

// The snow lying on each bough: a mesh over its top card, as deep as it
// lies, its foot on the card (its own lift per vertex in lifts, from the
// first of them; it grows from nothing with the snow)
static void snow_cover_mesh(plant_t *plant, vec3 **lifts_out, uint32_t *first_out)
{
	mesh_t *mesh = &plant->mesh;
	enum
	{
		NODES_ACROSS = SNOW_CELLS_ACROSS + 1,
		NODES_ALONG = SNOW_CELLS_ALONG + 1
	};
	static vec3 base[NODES_ALONG][NODES_ACROSS];
	static vec3 full[NODES_ALONG][NODES_ACROSS];
	static vec3 faces[NODES_ALONG][NODES_ACROSS];
	static float depths[NODES_ALONG][NODES_ACROSS];
	static int32_t made[NODES_ALONG][NODES_ACROSS];
	vec3 *lifts = NULL;
	size_t lift_capacity = 0;
	uint32_t first = (uint32_t)mesh->vertex_count;

	for (int b = 0; b < plant->bough_count; b++)
	{
		bough_t *bough = &plant->boughs[b];

		bough->snow_first = (uint32_t)mesh->vertex_count;
		for (int row = 0; row < NODES_ALONG; row++)
		{
			for (int column = 0; column < NODES_ACROSS; column++)
			{
				float s = (float)column / (float)SNOW_CELLS_ACROSS;
				float t = (float)row / (float)SNOW_CELLS_ALONG;
				float depth = 0.0f;
				int around = 0;

				for (int k = 0; k < 4; k++)
				{
					int cx = column - 1 + (k & 1);
					int cy = row - 1 + (k >> 1);

					if (cx >= 0 && cy >= 0 && cx < SNOW_CELLS_ACROSS && cy < SNOW_CELLS_ALONG)
					{
						depth += bough->depth[cy][cx];
					}
					around++;
				}
				depths[row][column] = depth / (float)around;
				base[row][column] = bough_card_point(&bough->branch, bough->card_length, bough->width, bough->place.anchor,
					bough->top_offset + SNOW_LIFT, s, t, &faces[row][column]);
				full[row][column] = add(base[row][column], scale(faces[row][column], depths[row][column]));
				made[row][column] = -1;
			}
		}
		mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 29u);
		mesh->plant_extra = 0.0f;
		for (int row = 0; row < SNOW_CELLS_ALONG; row++)
		{
			for (int column = 0; column < SNOW_CELLS_ACROSS; column++)
			{
				int corner_rows[4] = { row, row, row + 1, row + 1 };
				int corner_columns[4] = { column, column + 1, column + 1, column };
				uint32_t index[4];
				bool any = false;

				for (int k = 0; k < 4; k++)
				{
					any |= depths[corner_rows[k]][corner_columns[k]] > 0.003f;
				}
				if (!any)
				{
					continue;
				}
				for (int k = 0; k < 4; k++)
				{
					int r = corner_rows[k];
					int c = corner_columns[k];

					if (made[r][c] < 0)
					{
						// Its normal under all of it (the snow's surface)
						int r0 = r > 0 ? r - 1 : r;
						int r1 = r < NODES_ALONG - 1 ? r + 1 : r;
						int c0 = c > 0 ? c - 1 : c;
						int c1 = c < NODES_ACROSS - 1 ? c + 1 : c;
						vec3 along = sub(full[r1][c], full[r0][c]);
						vec3 across = sub(full[r][c1], full[r][c0]);
						vec3 normal = cross(along, across);
						float s = (float)c / (float)SNOW_CELLS_ACROSS;
						float t = (float)r / (float)SNOW_CELLS_ALONG;

						normal = dot(normal, normal) > 1e-12f ? normalized(normal) : faces[r][c];
						if (normal.y < 0.0f)
						{
							normal = scale(normal, -1.0f);
						}
						// (how deep it is there, of the most: thin at its edges, where the needles show through)
						mesh->plant_along = t;
						mesh->plant_extra = fminf(depths[r][c] / SNOW_DEPTH, 1.0f);
						made[r][c] = (int32_t)add_vertex(mesh, base[r][c], normal, across, scale(along, -1.0f),
							bough->place.uv[0] + (bough->place.uv[2] - bough->place.uv[0]) * s,
							bough->place.uv[3] + (bough->place.uv[1] - bough->place.uv[3]) * t);
						if ((size_t)(made[r][c] - (int32_t)first) >= lift_capacity)
						{
							lift_capacity = lift_capacity > 0 ? lift_capacity * 2 : 4096;
							lifts = checked_realloc(lifts, sizeof(vec3) * lift_capacity);
						}
						lifts[made[r][c] - (int32_t)first] = scale(faces[r][c], depths[r][c]);
					}
					index[k] = (uint32_t)made[r][c];
				}
				// (counterclockwise seen from above)
				add_triangle(mesh, MATERIAL_SNOW, index[0], index[2], index[1]);
				add_triangle(mesh, MATERIAL_SNOW, index[0], index[3], index[2]);
			}
		}
		mesh->plant_along = 0.0f;
		mesh->plant_extra = 0.0f;
		bough->snow_end = (uint32_t)mesh->vertex_count;
	}
	*lifts_out = lifts;
	*first_out = first;
}

// How far each bough's end sags under its snow and what rests on it,
// resting on the one below where it would go into its snow
static void snow_sag(plant_t *plant, const float (*boxes)[4])
{
	mesh_t *mesh = &plant->mesh;
	int *order = checked_realloc(NULL, sizeof(int) * (size_t)plant->bough_count);
	float *carried = checked_realloc(NULL, sizeof(float) * (size_t)plant->bough_count);
	uint32_t card_vertices = (uint32_t)((BRANCH_CARD_ALONG + 1) * (BRANCH_CARD_ACROSS + 1));
	vec3 *moved = checked_realloc(NULL, sizeof(vec3) * card_vertices);
	float bend_scale = plant->kind->snow_sag / 0.06f;
	static const float sample_t[4] = { 0.55f, 0.7f, 0.85f, 1.0f };

	for (int b = 0; b < plant->bough_count; b++)
	{
		order[b] = b;
		plant->boughs[b].carried = 0.0f;
		plant->boughs[b].drop = 0.0f;
	}
	sorting_plant = plant;
	qsort(order, (size_t)plant->bough_count, sizeof(int), compare_bough_heights);
	for (int round = 0; round < SNOW_ROUNDS; round++)
	{
		for (int b = 0; b < plant->bough_count; b++)
		{
			carried[b] = 0.0f;
		}
		for (int k = 0; k < plant->bough_count; k++)
		{
			bough_t *bough = &plant->boughs[order[k]];
			float length = fmaxf(bough->branch.length, 0.3f);
			float per_meter = (bough->load + bough->carried) / length;
			float free_drop = fminf(SNOW_BEND * bend_scale * length * powf(per_meter / SNOW_BEND_LOAD, 0.7f), SNOW_MOST_BEND * length);
			int resting_on = -1;

			bough->drop = free_drop;
			for (int sample = 0; sample < 4; sample++)
			{
				// Its underside's middle there, sagged
				vec3 point = bough_card_point(&bough->branch, bough->card_length, bough->width, bough->place.anchor,
					bough->top_offset - bough->gap, bough->place.anchor, sample_t[sample], NULL);
				float shape = snow_sag_shape(bough_along(bough, point));
				float best_top = -1e9f;
				int best = -1;

				if (shape < 1e-4f)
				{
					continue;
				}
				for (int j = 0; j < plant->bough_count; j++)
				{
					const bough_t *other = &plant->boughs[j];
					// (filled only on a hit; zeroed, the compiler can not see that)
					card_hit_t hit = { 0 };

					if (other == bough || other->branch.points[0].y >= bough->branch.points[0].y
						|| point.x < boxes[j][0] || point.x > boxes[j][2] || point.z < boxes[j][1] || point.z > boxes[j][3])
					{
						continue;
					}
					// (the other one as it sags now)
					for (uint32_t v = 0; v < card_vertices; v++)
					{
						const float *position = mesh->vertices[other->top_first + v].position;

						moved[v] = bough_sag_offset(other, v3(position[0], position[1], position[2]));
					}
					if (bough_card_hit(mesh, other, moved, point.x, point.z, &hit))
					{
						float top = hit.height + bough_snow_depth(other, hit.s, hit.t);

						// (only what is below it, not what it is under)
						if (top < point.y + 0.05f && top > best_top)
						{
							best_top = top;
							best = j;
						}
					}
				}
				if (best >= 0 && point.y - bough->drop * shape < best_top + SNOW_CLEARANCE)
				{
					bough->drop = fmaxf(fminf(bough->drop, (point.y - best_top - SNOW_CLEARANCE) / shape), 0.0f);
					resting_on = best;
				}
			}
			// What it does not carry itself rests on the one under it
			if (resting_on >= 0 && free_drop > 1e-4f)
			{
				carried[resting_on] += 0.6f * (bough->load + bough->carried) * (1.0f - bough->drop / free_drop);
			}
		}
		for (int b = 0; b < plant->bough_count; b++)
		{
			plant->boughs[b].carried = carried[b];
		}
	}
	if (getenv("POTOP_SNOW_DEBUG") != NULL)
	{
		for (int b = 0; b < plant->bough_count; b++)
		{
			const bough_t *bough = &plant->boughs[b];

			printf("bough %2d: foot %.2f m, %.2f m long, load %.1f kg, carried %.1f kg, drop %.3f m\n", b, bough->branch.points[0].y,
				bough->branch.length, bough->load, bough->carried, bough->drop);
		}
	}
	free(moved);
	free(carried);
	free(order);
}

// The snow baked in: falls, lies on the boughs, bends them; where each
// vertex goes under all of it (mesh snow_vertices)
static void bake_snow(plant_t *plant, const atlas_t *atlas)
{
	mesh_t *mesh = &plant->mesh;
	float (*boxes)[4] = checked_realloc(NULL, sizeof(float) * 4 * (size_t)plant->bough_count);
	vec3 *lifts = NULL;
	uint32_t lift_first = 0;
	float lowest = mesh->minimum.y;

	for (int b = 0; b < plant->bough_count; b++)
	{
		bough_box(mesh, &plant->boughs[b], boxes[b]);
	}
	snow_fall(plant, atlas, boxes);
	snow_cover_mesh(plant, &lifts, &lift_first);
	snow_sag(plant, (const float (*)[4])boxes);
	mesh->snow_vertices = checked_realloc(NULL, sizeof(object_file_snow_vertex_t) * mesh->vertex_capacity);
	memset(mesh->snow_vertices, 0, sizeof(object_file_snow_vertex_t) * mesh->vertex_count);
	for (int b = 0; b < plant->bough_count; b++)
	{
		const bough_t *bough = &plant->boughs[b];
		uint32_t ranges[2][2] = { { bough->first_vertex, bough->vertex_end }, { bough->snow_first, bough->snow_end } };

		for (int r = 0; r < 2; r++)
		{
			for (uint32_t v = ranges[r][0]; v < ranges[r][1]; v++)
			{
				const float *position = mesh->vertices[v].position;
				vec3 offset = bough_sag_offset(bough, v3(position[0], position[1], position[2]));
				object_file_snow_vertex_t *snow = &mesh->snow_vertices[v];

				if (r == 1)
				{
					offset = add(offset, lifts[v - lift_first]);
					snow->snow = 1.0f;
				}
				snow->offset[0] = offset.x;
				snow->offset[1] = offset.y;
				snow->offset[2] = offset.z;
				lowest = fminf(lowest, position[1] + offset.y);
			}
		}
	}
	// (its box: down to where the snow takes it)
	mesh->minimum.y = lowest;
	// The snow lying on it: gone at the last level of detail
	mesh->lods[MATERIAL_SNOW] = true;
	mesh->lod_index_count[MATERIAL_SNOW][0] = (uint32_t)mesh->index_count[MATERIAL_SNOW];
	mesh->lod_index_count[MATERIAL_SNOW][1] = (uint32_t)mesh->index_count[MATERIAL_SNOW];
	mesh->lod_index_count[MATERIAL_SNOW][2] = 0;
	free(lifts);
	free(boxes);
}

// A spray of a big spruce: a card from its foot the way it goes, bent down
// over its outer half where it is not hanging already
static void add_spray(plant_t *plant, vec3 foot, vec3 way, vec3 across, float length, float bend, vec3 normal)
{
	const cell_place_t *place = &plant->twigs[random_index(plant->twig_count)];
	vec3 points[3];

	if (bend < 0.05f)
	{
		add_picture(&plant->mesh, foot, way, across, length, normal, place);
		return;
	}
	points[0] = foot;
	points[1] = add(foot, scale(way, length * 0.5f));
	points[2] = add(points[1], scale(normalized(add(way, v3(0.0f, -bend, 0.0f))), length * 0.5f));
	add_strip(&plant->mesh, points, 3, across, length * place->aspect, normal, place);
}

// A big spruce's bough as it grows (kind hanging_twigs): side branches out
// of it, left and right in turn, forward and drooping, the longest a third
// of the way out, each its own thin wood, with sprays along it: hanging from
// it, in turn a little to its one side and to its other, and one on at its
// end. The bough's own last bit has sprays of its own
static void add_hanging_twigs(plant_t *plant, const branch_t *branch)
{
	float per_meter = plant->twig_density > 0.0f ? plant->twig_density : plant->kind->hanging_twigs;
	int count = (int)(branch->length * per_meter + 0.5f);
	float spray = (plant->twig_size > 0.0f ? plant->twig_size : 0.42f) * plant->kind->twig_scale;
	const vec3 up = { 0.0f, 1.0f, 0.0f };

	count = count < 6 ? 6 : (count > 80 ? 80 : count);
	for (int i = 0; i <= count; i++)
	{
		bool last = i == count;
		float t = last ? 0.95f : 0.1f + 0.85f * ((float)i + random_between(0.1f, 0.9f)) / (float)count;
		float hand = i % 2 == 0 ? 1.0f : -1.0f;
		float reach = last ? 0.0f : branch->length * 0.34f * smooth_step(-0.15f, 0.35f, t) * (1.08f - t) * random_between(0.7f, 1.25f);
		vec3 point;
		vec3 heading;
		vec3 side;
		vec3 end;
		vec3 way;
		vec3 normal;
		float radius;

		branch_at(branch, t, &point, &heading, &radius);
		if (!foliage_here(plant, point))
		{
			continue;
		}
		side = cross(up, heading);
		side = dot(side, side) > 0.03f ? normalized(side) : rotated(perpendicular(heading), heading, random_between(0.0f, 2.0f * PI_F));
		normal = normalized(add(crown_normal(plant, point), v3(0.0f, 0.3f, 0.0f)));
		way = last ? heading : normalized(add(add(heading, scale(side, hand * random_between(0.9f, 1.6f))), v3(0.0f, random_between(-0.35f, 0.05f), 0.0f)));
		end = point;
		if (reach > spray * 0.45f)
		{
			// The side branch: two pieces, the second drooping
			branch_t wood = { 0 };
			vec3 droop = normalized(add(way, v3(0.0f, -random_between(0.4f, 0.8f), 0.0f)));
			int sprays = (int)(reach / (spray * 0.27f) + 0.5f);
			vec3 elbow = add(point, scale(way, reach * 0.5f));

			end = add(elbow, scale(droop, reach * 0.5f));
			wood.points[0] = point;
			wood.points[1] = elbow;
			wood.points[2] = end;
			wood.directions[0] = way;
			wood.directions[1] = normalized(add(way, droop));
			wood.directions[2] = droop;
			wood.radii[0] = fminf(0.003f + 0.004f * reach, fmaxf(radius * 0.6f, 0.003f));
			wood.radii[1] = wood.radii[0] * 0.75f;
			wood.radii[2] = wood.radii[0] * 0.45f;
			wood.count = 3;
			wood.length = reach;
			plant->mesh.bark_level = (uint8_t)(plant->kind->levels + 1);
			add_tube(plant, &wood, 3, wood.radii[0], MATERIAL_BARK);
			// (clothed: sprays lying on the wood, one after the other)
			for (int s = 0; s < 2; s++)
			{
				vec3 along = s == 0 ? way : droop;
				vec3 beside = rotated(normalized(cross(up, along)), along, random_between(-0.35f, 0.35f));
				vec3 over = cross(along, beside);

				add_spray(plant, add(add(s == 0 ? point : elbow, scale(over, wood.radii[0] + 0.012f)), scale(along, -0.12f * spray)),
					normalized(add(along, scale(beside, random_between(-0.2f, 0.2f)))), beside, fmaxf(reach * 0.62f, spray * 0.8f), 0.0f, normal);
			}
			for (int s = 0; s < sprays; s++)
			{
				float u = ((float)s + random_between(0.2f, 0.8f)) / (float)sprays;
				vec3 at = u < 0.5f ? add(point, scale(sub(elbow, point), u * 2.0f)) : add(elbow, scale(sub(end, elbow), u * 2.0f - 1.0f));
				vec3 along = u < 0.5f ? way : droop;
				vec3 beside = normalized(cross(up, along));
				float other = s % 2 == 0 ? 1.0f : -1.0f;
				vec3 out = normalized(add(add(scale(along, random_between(0.35f, 0.8f)), scale(beside, other * random_between(0.25f, 0.95f))),
					v3(0.0f, -random_between(0.45f, 1.1f), 0.0f)));
				vec3 across = rotated(normalized(sub(along, scale(out, dot(along, out)))), out, random_between(-0.7f, 0.7f));

				add_spray(plant, at, out, across, spray * random_between(0.7f, 1.15f), 0.0f, normal);
			}
			way = droop;
		}
		// The bough's own wood clothed too, but for its foot
		if (!last && t > 0.3f && i % 2 == 0)
		{
			vec3 beside = rotated(side, heading, random_between(-0.5f, 0.5f));

			add_spray(plant, add(point, scale(up, radius + 0.012f)), normalized(add(add(heading, scale(up, 0.08f)), scale(beside, random_between(-0.35f, 0.35f)))),
				beside, spray * random_between(0.9f, 1.3f), 0.15f, normal);
		}
		// The one on at the end (of the side branch, or of the bough; a short
		// side branch is only this)
		{
			vec3 across = cross(up, way);

			across = dot(across, across) > 1e-3f ? normalized(across) : side;
			across = rotated(across, way, random_between(-0.6f, 0.6f));
			add_spray(plant, end, way, across, spray * random_between(0.85f, 1.25f), last ? 0.1f : random_between(0.3f, 0.7f), normal);
		}
	}
	fruit_along(plant, branch->points[0], normalized(sub(branch->points[branch->count - 1], branch->points[0])), branch->length, 0.004f);
}

// Twigs for a finest branch as grown: one along it (from its foot to its
// end), or, where it is longer than the kind's twig_meters (a willow's
// whips), twigs one after the other along it, each the way it goes there
static void add_twigs_along(plant_t *plant, const branch_t *branch, int sides, float radius)
{
	vec3 foot = branch->points[0];
	vec3 end = branch->points[branch->count - 1];
	vec3 chord = sub(end, foot);
	float chord_length = sqrtf(dot(chord, chord));
	float twig_meters = plant->kind->twig_meters;
	int pieces;

	if (plant->kind->branch_cards)
	{
		add_branch_card(plant, branch, sides, radius);
		return;
	}

	if (plant->twig_size > 0.0f || plant->twig_density > 0.0f || plant->kind->hanging_twigs > 0.0f)
	{
		// (its own wood under them: a row of twigs is not one twig whose
		// stem stands for the branch, they sit on it)
		branch_t whip = *branch;
		// (few segments: at most 8, the twigs hiding most of it; enough
		// for a hanging one to curve smooth)
		int step = (branch->count + 7) / 8;

		step = step < 1 ? 1 : step;
		whip.count = 0;
		for (int i = 0; i < branch->count; i += step)
		{
			whip.points[whip.count] = branch->points[i];
			whip.directions[whip.count] = branch->directions[i];
			whip.radii[whip.count] = branch->radii[i];
			whip.count++;
		}
		if ((branch->count - 1) % step != 0)
		{
			whip.points[whip.count] = branch->points[branch->count - 1];
			whip.directions[whip.count] = branch->directions[branch->count - 1];
			whip.radii[whip.count] = branch->radii[branch->count - 1];
			whip.count++;
		}
		// (thin: a whip, tapering to its tip)
		for (int i = 0; i < whip.count; i++)
		{
			float t = whip.count > 1 ? (float)i / (float)(whip.count - 1) : 0.0f;

			whip.radii[i] = fmaxf(whip.radii[i] * 0.9f * (1.0f - 0.55f * t), 0.002f);
		}
		// (its level its parent's: the levels of detail drop the finest
		// branches first, as their twigs stood for them; these hold twigs)
		plant->mesh.bark_level = (uint8_t)(plant->kind->levels > 1 ? plant->kind->levels - 1 : 1);
		add_tube(plant, &whip, 3, radius * 0.9f, MATERIAL_BARK);
		if (plant->kind->hanging_twigs > 0.0f)
		{
			add_hanging_twigs(plant, branch);
			return;
		}
		add_twig_row(plant, branch);
		return;
	}
	if (twig_meters <= 0.0f || branch->length * plant->kind->twig_scale <= twig_meters * 1.3f)
	{
		add_twig(plant, foot, chord_length > 1e-4f ? scale(chord, 1.0f / chord_length) : branch->directions[0], chord_length);
		return;
	}
	// No bark: the twigs' own stems are the whip (a tube under them would
	// cost more than all of them)
	pieces = (int)ceilf(branch->length / twig_meters);
	pieces = pieces < 2 ? 2 : (pieces > 24 ? 24 : pieces);
	for (int i = 0; i < pieces; i++)
	{
		float t0 = (float)i / (float)pieces;
		float t1 = (float)(i + 1) / (float)pieces;
		vec3 from;
		vec3 to;
		vec3 heading;
		float unused;
		vec3 piece;
		float piece_length;

		branch_at(branch, t0, &from, &heading, &unused);
		branch_at(branch, t1, &to, &heading, &unused);
		piece = sub(to, from);
		piece_length = sqrtf(dot(piece, piece));
		if (piece_length < 1e-4f)
		{
			continue;
		}
		// Each a little longer than its piece, so they overlap (add_twig
		// takes the kind's twig_scale)
		add_twig(plant, from, scale(piece, 1.0f / piece_length), piece_length * 1.15f / plant->kind->twig_scale);
	}
}

// Sprigs along a branch that is not a finest one (conifers: their needles
// grow all along), to either side and forward; and one at its tip
static void add_side_twigs(plant_t *plant, const branch_t *branch, float child_length)
{
	// (--twig-density: that many a meter, else the kind's)
	int count = (int)((plant->twig_density > 0.0f ? plant->twig_density : plant->kind->side_twigs) * branch->length + 0.5f);
	float side_sign = random_unit() < 0.5f ? -1.0f : 1.0f;

	for (int i = 0; i < count; i++)
	{
		float t = 0.1f + 0.85f * ((float)i + random_between(0.2f, 0.8f)) / (float)count;
		vec3 point;
		vec3 heading;
		float radius;
		vec3 out;

		branch_at(branch, t, &point, &heading, &radius);
		// Alternately to the left and the right of the branch, a little at random round it
		out = cross(v3(0.0f, 1.0f, 0.0f), heading);
		out = dot(out, out) > 1e-4f ? normalized(out) : perpendicular(heading);
		out = scale(rotated(out, heading, random_between(-0.6f, 0.6f)), side_sign);
		side_sign = -side_sign;
		add_twig(plant, add(point, scale(out, radius)), normalized(add(out, scale(heading, 0.9f))),
			child_length * (1.0f - 0.5f * t) * random_between(0.7f, 1.0f));
	}
	if (plant->kind->tip_twig)
	{
		vec3 point = branch->points[branch->count - 1];
		vec3 heading = branch->directions[branch->count - 1];

		add_twig(plant, point, heading, child_length * 0.6f);
	}
}

// How long a branch out of the trunk is where it leaves it (t: 0 the foot,
// 1 the top): firs taper to a point, others are widest a little above the
// middle of the crown
static float crown_shape(const plant_t *plant, float t)
{
	float in_crown = fminf(fmaxf((t - plant->kind->crown_start) / (1.0f - plant->kind->crown_start), 0.0f), 1.0f);

	switch (plant->kind->crown)
	{
		case CROWN_CONE:
			return 0.2f + 1.0f * (1.0f - in_crown);
		case CROWN_SPIRE:
			return 0.18f + 0.95f * powf(1.0f - in_crown, 0.62f);
		case CROWN_COLUMN:
			// As wide all the way, rounded off in the top fifth
			return in_crown < 0.8f ? 1.0f - 0.15f * in_crown : 0.88f * sqrtf(fmaxf(1.0f - (in_crown - 0.8f) / 0.2f, 0.0f)) + 0.1f;
		case CROWN_DOME:
			// Widest in the lower middle of the crown, flat on top
			return 0.5f + 0.7f * sinf(PI_F * fminf(in_crown * 0.75f + 0.15f, 1.0f));
		case CROWN_ROUND:
		default:
			return 0.45f + 0.75f * sinf(PI_F * fminf(in_crown * 0.85f + 0.1f, 1.0f));
	}
}

// The dead branches on a stem's bare part under the crown (kind
// dead_branches): out round it by the golden angle, level or hanging a
// little, thin and tapering, most broken short (the lower the shorter:
// dead longer), a stub or two off the longer ones; no foliage. The
// deepest level, so the levels of detail drop them first
static void add_dead_branches(plant_t *plant, const branch_t *stem)
{
	const plant_kind_t *kind = plant->kind;
	float top = fminf(plant->stem_crown_start, 0.97f);
	int count = (int)(kind->dead_branches * top / fmaxf(kind->crown_start, 0.05f) + 0.5f);
	float azimuth = random_between(0.0f, 2.0f * PI_F);
	uint8_t level = plant->mesh.bark_level;

	if (top < 0.08f)
	{
		return;
	}
	plant->mesh.bark_level = (uint8_t)(kind->levels > 0 ? kind->levels : 1);
	for (int i = 0; i < count; i++)
	{
		float t = top * (0.12f + 0.88f * ((float)i + random_between(0.1f, 0.9f)) / (float)count);
		float up_share = t / top;
		vec3 point;
		vec3 heading;
		float stem_radius;
		float length = plant->height * 0.17f * (0.3f + 0.7f * up_share) * (random_unit() < 0.45f ? random_between(0.15f, 0.5f) : random_between(0.6f, 1.0f));
		float radius;
		float down = random_between(80.0f, 105.0f) * PI_F / 180.0f;
		vec3 out;
		vec3 direction;
		branch_t dead;

		azimuth += (GOLDEN_ANGLE_DEGREES + random_between(-25.0f, 25.0f)) * PI_F / 180.0f;
		branch_at(stem, t, &point, &heading, &stem_radius);
		radius = fmaxf(fminf(stem_radius * 0.3f, length * 0.05f), 0.008f);
		out = rotated(perpendicular(heading), heading, azimuth);
		direction = normalized(add(scale(heading, cosf(down)), scale(out, sinf(down))));
		trace_branch(&dead, add(point, scale(out, stem_radius * 0.7f)), direction, length, radius, 0.25f, 0.35f, -0.04f, fmaxf(0.15f, length / 5.0f));
		add_tube(plant, &dead, radius < 0.012f ? 3 : 4, radius, MATERIAL_BARK);
		// (a stub or two off the longer ones)
		if (length > plant->height * 0.05f)
		{
			int stubs = 1 + random_index(2);

			for (int k = 0; k < stubs; k++)
			{
				float along = random_between(0.35f, 0.8f);
				vec3 stub_point;
				vec3 stub_heading;
				float stub_radius;
				vec3 side;
				branch_t stub;

				branch_at(&dead, along, &stub_point, &stub_heading, &stub_radius);
				side = rotated(perpendicular(stub_heading), stub_heading, random_between(0.0f, 2.0f * PI_F));
				side = normalized(add(scale(stub_heading, 0.6f), side));
				trace_branch(&stub, stub_point, side, length * random_between(0.1f, 0.25f), stub_radius * 0.6f, 0.3f, 0.3f, 0.0f, 1.0f);
				add_tube(plant, &stub, 3, stub_radius * 0.6f, MATERIAL_BARK);
			}
		}
	}
	plant->mesh.bark_level = level;
}

// Twigs where a branch would be bare longer than twig_gap (--twig-gap):
// along it from where its branches start (on a stem, where the crown
// does), one wherever no branch of its own leaves it near, to either side
// in turn; as long as its finest branches would be, at most a few gaps
static void fill_bare(plant_t *plant, const branch_t *branch, int level, const float *child_t, int child_count, float twig_length)
{
	float first_t = level == 0 ? plant->stem_crown_start : plant->kind->child_start * 0.5f;
	float step = plant->twig_gap / fmaxf(branch->length, 1e-3f);
	float side_sign = random_unit() < 0.5f ? -1.0f : 1.0f;

	if (first_t >= 0.97f)
	{
		return;
	}
	for (float t = first_t + step * random_between(0.3f, 0.7f); t < 0.97f; t += step * random_between(0.85f, 1.15f))
	{
		bool near_child = false;
		vec3 point;
		vec3 heading;
		float radius;
		vec3 out;

		for (int i = 0; i < child_count; i++)
		{
			near_child = near_child || fabsf(child_t[i] - t) < step * 0.5f;
		}
		if (near_child)
		{
			continue;
		}
		branch_at(branch, t, &point, &heading, &radius);
		out = cross(v3(0.0f, 1.0f, 0.0f), heading);
		out = dot(out, out) > 1e-4f ? normalized(out) : perpendicular(heading);
		out = scale(rotated(out, heading, random_between(-0.8f, 0.8f)), side_sign);
		side_sign = -side_sign;
		add_twig(plant, add(point, scale(out, radius)), normalized(add(out, scale(heading, 0.9f))),
			fminf(twig_length, plant->twig_gap * 3.0f) * random_between(0.7f, 1.0f));
	}
}

// trunk: a trunk's (level 0) lean, its part of the whole trunk, its flare
static void grow_branch_and_children(plant_t *plant, int level, vec3 start, vec3 direction, float length, float radius,
	const branch_shape_t *trunk);

// A branch and all that grows out of it (grow_branch_and_children); the
// tubes added in it are its tube's children (plant->tube_parent), and the
// one it grows out of is so again after
static void grow(plant_t *plant, int level, vec3 start, vec3 direction, float length, float radius, const branch_shape_t *trunk)
{
	int parent = plant->tube_parent;

	grow_branch_and_children(plant, level, start, direction, length, radius, trunk);
	plant->tube_parent = parent;
}

// A conifer's twig near its very top: two cards crossed, along the way it
// goes (not laid level as the others of a flat kind are)
static void add_top_twig(plant_t *plant, vec3 foot, vec3 way, float length)
{
	const cell_place_t *place = &plant->twigs[random_index(plant->twig_count)];
	vec3 across = rotated(perpendicular(way), way, random_between(0.0f, PI_F));
	vec3 normal = crown_normal(plant, add(foot, scale(way, length * 0.5f)));

	plant->mesh.foliage_group++;
	plant->mesh.foliage_group_held = true;
	add_picture(&plant->mesh, foot, way, across, length, normal, place);
	add_picture(&plant->mesh, foot, way, cross(way, across), length, normal, place);
	plant->mesh.foliage_group_held = false;
}

// A small branch near a conifer's top, length long with all its twigs (one
// grown as the others are has twigs of their size on it, and many: the top
// was a flat brush): thin wood bent up a little, twigs out of it to its
// left and right in turn, one on at its end
static void add_top_branch(plant_t *plant, vec3 foot, vec3 way, float length, float twig_length)
{
	branch_t wood = { 0 };
	float wood_length = length - twig_length * 0.75f;
	vec3 end_way = normalized(add(way, v3(0.0f, 0.25f, 0.0f)));
	vec3 beside = cross(v3(0.0f, 1.0f, 0.0f), way);
	int count = (int)(wood_length / (twig_length * 0.2f)) + 2;
	int bark_level = plant->mesh.bark_level;

	beside = dot(beside, beside) > 1e-3f ? normalized(beside) : perpendicular(way);
	wood.count = 3;
	wood.length = wood_length;
	wood.points[0] = foot;
	wood.points[1] = add(foot, scale(way, wood_length * 0.5f));
	wood.points[2] = add(wood.points[1], scale(end_way, wood_length * 0.5f));
	wood.directions[0] = way;
	wood.directions[1] = normalized(add(way, end_way));
	wood.directions[2] = end_way;
	for (int i = 0; i < 3; i++)
	{
		wood.radii[i] = 0.004f + 0.007f * length * (1.0f - 0.4f * (float)i);
	}
	plant->mesh.bark_level = 1;
	add_tube(plant, &wood, 3, wood.radii[0], MATERIAL_BARK);
	plant->mesh.bark_level = (uint8_t)bark_level;
	for (int i = 0; i < count; i++)
	{
		float t = 0.12f + 0.85f * ((float)i + random_between(0.2f, 0.8f)) / (float)count;
		float hand = i % 2 == 0 ? 1.0f : -1.0f;
		vec3 point;
		vec3 heading;
		float radius;

		branch_at(&wood, t, &point, &heading, &radius);
		add_top_twig(plant, point, normalized(add(add(heading, scale(beside, hand * random_between(0.7f, 1.2f))), v3(0.0f, random_between(-0.1f, 0.3f), 0.0f))),
			twig_length * (1.0f - 0.3f * t) * random_between(0.8f, 1.1f));
	}
	add_top_twig(plant, wood.points[2], end_way, twig_length * 0.8f);
}

// A conifer's top (a crown that goes to a point): the trunk on to its tip
// (straight, no collar where it goes on), and round it, from its last
// branch (at last_t of the trunk, foot_length long) to the tip, branches
// shorter and shorter and turned up more and more, the shortest single
// twigs, one straight up at the tip. (Grown as one more branch on its top,
// as other trees', it was a small tree on a bare pole.)
static void grow_pointed_top(plant_t *plant, const branch_t *trunk, float last_t, float foot_length, float tip_length)
{
	const plant_kind_t *kind = plant->kind;
	vec3 end = trunk->points[trunk->count - 1];
	vec3 way = normalized(add(trunk->directions[trunk->count - 1], scale(random_direction(), 0.06f)));
	float end_radius = trunk->radii[trunk->count - 1];
	float bare = (1.0f - last_t) * trunk->length;
	float whole = bare + tip_length;
	// (as long as the kind's own twigs are, or a little shorter; nothing
	// smaller than a hand)
	bool sprays = kind->hanging_twigs > 0.0f;
	float longest_twig = fminf(0.6f, 0.04f * plant->height) * (sprays ? 1.0f : 1.2f);
	float shortest = longest_twig * (sprays ? 0.45f : 0.42f);
	float azimuth = random_between(0.0f, 2.0f * PI_F);
	float down = whole;
	branch_t leader = { 0 };

	leader.count = 4;
	leader.length = tip_length;
	for (int i = 0; i < leader.count; i++)
	{
		float t = (float)i / (float)(leader.count - 1);

		leader.points[i] = add(end, scale(way, tip_length * t));
		leader.directions[i] = way;
		leader.radii[i] = fmaxf(end_radius * (1.0f - t), 0.003f);
	}
	plant->mesh.bark_level = 1;
	add_tube(plant, &leader, end_radius < 0.03f ? 5 : 8, end_radius, MATERIAL_BARK);
	// (down: how far under the tip)
	while (down > shortest * 0.4f)
	{
		float share = down / whole;
		float length = (shortest + fmaxf((sprays ? foot_length : fmaxf(foot_length, 0.09f * plant->height)) - shortest, 0.0f) * share) * random_between(0.85f, 1.15f);
		float out_angle = (24.0f + 44.0f * sqrtf(share) + random_between(-6.0f, 6.0f)) * PI_F / 180.0f;
		vec3 point;
		vec3 heading;
		vec3 out;
		float radius;

		if (down > tip_length)
		{
			branch_at(trunk, 1.0f - (down - tip_length) / trunk->length, &point, &heading, &radius);
		}
		else
		{
			point = add(end, scale(way, tip_length - down));
			heading = way;
			radius = end_radius * down / tip_length;
		}
		azimuth += GOLDEN_ANGLE_DEGREES * PI_F / 180.0f + random_between(-0.25f, 0.25f);
		out = rotated(rotated(heading, perpendicular(heading), out_angle), heading, azimuth);
		if (length > longest_twig * 1.3f && !sprays)
		{
			add_top_branch(plant, point, out, length, longest_twig);
		}
		else if (length > longest_twig * 1.3f)
		{
			plant->children_share = fminf(length / fmaxf(foot_length, 0.01f), 1.0f);
			grow(plant, 1, point, out, length, fminf(radius * 0.5f, length * 0.02f), NULL);
			plant->children_share = 1.0f;
		}
		else
		{
			add_top_twig(plant, point, out, length);
		}
		down -= fmaxf(length * (sprays ? 0.13f : 0.15f), 0.02f);
	}
	add_top_twig(plant, add(end, scale(way, tip_length - shortest * 0.5f)), way, shortest * 1.3f);
}

static void grow_branch_and_children(plant_t *plant, int level, vec3 start, vec3 direction, float length, float radius,
	const branch_shape_t *trunk)
{
	const plant_kind_t *kind = plant->kind;
	branch_t branch;
	// Fewer sides on the thin ones (they are a few pixels wide anyway)
	int sides = level == 0 ? (radius < 0.03f ? 6 : 12) : (radius < 0.012f ? 3 : (radius < 0.03f ? 4 : (level == 1 ? 7 : 5)));
	bool finest = level >= kind->levels || level >= MAX_LEVELS;
	float reach = level > 0 && level <= MAX_LEVELS ? kind->reach[level - 1] : 0.0f;
	branch_shape_t shape;
	int count = finest ? 0 : (level == 0 ? (int)((float)kind->children[0] * plant->trunk_children + 0.5f) : kind->children[level]);

	// (on the leader, and out of it: fewer, at least one)
	if (level > 0 && !finest && plant->children_share < 1.0f && count > 0)
	{
		count = (int)fmaxf(roundf((float)count * plant->children_share), 1.0f);
	}
	float child_t[MAX_KINKS];
	float child_azimuth[MAX_KINKS];
	vec3 child_axis[MAX_KINKS];

	bool twig = finest && plant->twig_count > 0 && (plant->leaf_count == 0 || random_unit() < plant->twig_share);

	if (trunk != NULL)
	{
		shape = *trunk;
	}
	else
	{
		memset(&shape, 0, sizeof(shape));
		shape.flare = level > 0 ? kind->collar : kind->root_flare;
		shape.trunk = level == 0;
	}
	shape.droop = level > 0 ? kind->droop : 0.0f;
	shape.tip_lift = level > 0 ? kind->tip_lift : 0.0f;
	shape.gnarl = kind->gnarl * (level > 0 && kind->gnarl_branches > 0.0f ? kind->gnarl_branches : 1.0f);
	shape.kink_radians = level > 0 || plant->kinked_trunk ? kind->kinks * 0.6f : 0.0f;
	shape.knob = level == 0 ? kind->knob : 0.0f;
	shape.upright = level == 0 ? kind->trunk_upright : 0.0f;
	// (a stem past a fork: its own rise)
	shape.rise = level == 0 && plant->trunk_u0 > 0.0f ? kind->stem_rise : 0.0f;
	shape.thinnest = kind->thinnest_radius;
	// Where the branches out of this one leave it: round it by the golden
	// angle, from where the crown starts (on the trunk) or a little way
	// along (its kinks at the same places)
	{
		float first_t = level == 0 ? plant->stem_crown_start : kind->child_start;
		float azimuth = random_between(0.0f, 2.0f * PI_F);

		count = count < MAX_KINKS ? count : MAX_KINKS;
		for (int i = 0; i < count; i++)
		{
			child_t[i] = first_t + (1.0f - first_t) * ((float)i + random_between(0.1f, 0.9f)) / (float)count;
			azimuth += (GOLDEN_ANGLE_DEGREES + random_between(-15.0f, 15.0f)) * PI_F / 180.0f;
			child_azimuth[i] = azimuth;
		}
	}
	shape.kink_count = count;
	shape.kink_t = child_t;
	shape.kink_azimuth = child_azimuth;
	shape.kink_axes = child_axis;
	// The finest branches: twigs, or (with leaves too, past the twig
	// share) branches with their leaves. A twig lies along the way the
	// branch it stands for grows (bent down, hanging), not the way it
	// leaves its parent
	if (twig)
	{
		trace_shaped_branch(&branch, start, direction, length, radius, kind->taper, kind->bend, reach, fmaxf(0.1f, length / 8.0f), &shape);
		add_twigs_along(plant, &branch, sides, radius);
		return;
	}
	// Short thin branches need fewer segments
	// (a short stem, a bush's: its points closer, so its crooks show)
	trace_shaped_branch(&branch, start, direction, length, radius, level == 0 ? plant->trunk_taper : kind->taper, kind->bend, reach,
		level == 0 ? fminf(0.5f, fmaxf(0.08f, length / 10.0f)) : (finest && fabsf(reach) > 0.5f ? fmaxf(0.15f, length / 14.0f) : fmaxf(0.3f, length / 8.0f)), &shape);
	if (level == 0)
	{
		plant->trunk_end = branch.points[branch.count - 1];
		plant->trunk_end_direction = branch.directions[branch.count - 1];
	}
	plant->mesh.bark_level = (uint8_t)level;
	// (a buttressed trunk's foot: the stem out of the ground, not one out
	// of a fork above it; more sides, for the ribs)
	plant->tube_buttress = level == 0 && kind->buttress > 0.0f && plant->rib_count > 0 && plant->trunk_u0 <= 0.0f;
	if (plant->tube_buttress)
	{
		// (its foot in finer rings, where the ribs swell: each piece there
		// split in four)
		branch_t fine;
		float along = 0.0f;

		fine.count = 0;
		fine.length = branch.length;
		// (as many pieces split as fit: every point of the trunk kept, or
		// it would run straight past its bends, its branches off it)
		int spare = MAX_POINTS - branch.count;

		for (int i = 0; i + 1 < branch.count && fine.count < MAX_POINTS - 1; i++)
		{
			float piece = sqrtf(dot(sub(branch.points[i + 1], branch.points[i]), sub(branch.points[i + 1], branch.points[i])));
			int splits = along < plant->buttress_meters * 1.5f ? 4 : 1;

			splits = splits - 1 > spare ? spare + 1 : splits;
			spare -= splits - 1;

			for (int k = 0; k < splits && fine.count < MAX_POINTS - 1; k++)
			{
				float f = (float)k / (float)splits;

				fine.points[fine.count] = add(scale(branch.points[i], 1.0f - f), scale(branch.points[i + 1], f));
				fine.directions[fine.count] = normalized(add(scale(branch.directions[i], 1.0f - f), scale(branch.directions[i + 1], f)));
				fine.radii[fine.count] = branch.radii[i] * (1.0f - f) + branch.radii[i + 1] * f;
				fine.count++;
			}
			along += piece;
		}
		fine.points[fine.count] = branch.points[branch.count - 1];
		fine.directions[fine.count] = branch.directions[branch.count - 1];
		fine.radii[fine.count] = branch.radii[branch.count - 1];
		fine.count++;
		add_tube(plant, &fine, 40, radius, MATERIAL_TRUNK);
	}
	else
	{
		add_tube(plant, &branch, sides, radius, level == 0 ? MATERIAL_TRUNK : MATERIAL_BARK);
	}
	plant->tube_buttress = false;
	// (what is added from here on grows out of it)
	plant->tube_parent = (int)plant->mesh.bone_count;
	if (level == 0 && kind->dead_branches > 0.0f)
	{
		add_dead_branches(plant, &branch);
	}
	if (level == 0 && !plant->crown_center_set)
	{
		// The light comes out from the crown's foot, on the (first) trunk
		vec3 heading;
		float unused;

		branch_at(&branch, fminf(plant->stem_crown_start, 1.0f), &plant->crown_center, &heading, &unused);
		if (plant->kind->light_from_below > 0.0f)
		{
			// (a mat: from under its middle, so its normals mostly up)
			plant->crown_center = v3(0.0f, plant->crown_center.y - plant->kind->light_from_below * plant->height, 0.0f);
		}
		plant->crown_center_set = true;
	}
	if (finest)
	{
		add_leaves(plant, &branch);
		fruit_along(plant, start, direction, length, radius * 0.5f);
		return;
	}
	if (level > 0 && plant->loose_leaves > 0.0f)
	{
		add_loose_leaves(plant, &branch);
	}
	if (level > 0 && plant->twig_count > 0 && (kind->side_twigs > 0.0f || kind->tip_twig || plant->twig_density > 0.0f))
	{
		add_side_twigs(plant, &branch, length * kind->length_ratio[level]);
	}
	if (plant->twig_gap > 0.0f && plant->twig_count > 0)
	{
		// (as long as a finest branch out of here would be)
		float twig_length = length;

		for (int i = level; i < kind->levels && i < MAX_LEVELS; i++)
		{
			twig_length *= kind->length_ratio[i];
		}
		fill_bare(plant, &branch, level, child_t, count, twig_length);
	}
	// The branches out of this one
	for (int i = 0; i < count; i++)
	{
		float t = child_t[i];
		vec3 point;
		vec3 heading;
		float parent_radius;
		float child_length = length * kind->length_ratio[level] * random_between(0.8f, 1.15f);
		float down = (kind->down_degrees[level] + random_between(-1.0f, 1.0f) * kind->down_spread_degrees) * PI_F / 180.0f;
		vec3 child_direction;

		if (t > 0.97f)
		{
			continue;
		}
		branch_at(&branch, t, &point, &heading, &parent_radius);
		if (level == 0 && kind->uneven > 0.0f)
		{
			child_length *= random_between(1.0f - kind->uneven, 1.0f + 0.5f * kind->uneven);
		}
		if (level == 0 && kind->rise_at_top > 0.0f)
		{
			down -= kind->rise_at_top * t * t * t * PI_F / 180.0f;
		}
		child_length *= level == 0 ? crown_shape(plant, (plant->trunk_u0 + (plant->trunk_u1 - plant->trunk_u0) * t)) : 1.0f - 0.6f * t;
		child_direction = rotated(heading, child_axis[i], down);
		if (plant->branch_flat > 0.0f)
		{
			// (flat: out to the left and the right of a lying branch, in
			// turn, level, lifted a little; not off an upright one)
			vec3 up = v3(0.0f, (i & 1) != 0 ? 1.0f : -1.0f, 0.0f);
			vec3 level_out = normalized(add(rotated(heading, up, down), v3(0.0f, 0.12f, 0.0f)));
			float lying = 1.0f - fabsf(heading.y);

			child_direction = normalized(add(scale(child_direction, 1.0f - plant->branch_flat * lying), scale(level_out, plant->branch_flat * lying)));
		}
		if (plant->wind_side > 0.0f)
		{
			// Short and few on the side the wind comes from
			vec3 level_direction = v3(child_direction.x, 0.0f, child_direction.z);
			float windward = dot(level_direction, level_direction) > 1e-4f
				? fmaxf(-dot(normalized(level_direction), plant->downwind), 0.0f) : 0.0f;

			if (random_unit() < 0.6f * plant->wind_side * windward)
			{
				continue;
			}
			child_length *= 1.0f - 0.7f * plant->wind_side * windward;
		}
		// The swollen foot of a collared branch sits deeper in its parent;
		// a thick one's foot all in it (its end ring, as wide as it is
		// there, not out of its parent's side): as far out as its radius
		// lets it, back past the middle if it must
		{
			float child_radius = fminf(parent_radius * kind->child_radius_ratio, child_length * 0.05f);
			float foot_radius;

			// (its collared foot never wider than its parent there: its end
			// ring would show out of the parent's sides)
			child_radius = fminf(child_radius, 0.8f * parent_radius / (1.0f + fmaxf(kind->collar, 0.0f)));
			foot_radius = child_radius * (1.0f + fminf(kind->collar, 1.0f));
			float depth = fminf(parent_radius * (0.5f - 0.35f * fminf(kind->collar, 1.0f)), fmaxf(parent_radius - foot_radius * 1.15f,
				-0.5f * parent_radius));

			grow(plant, level + 1, add(point, scale(child_direction, depth)), child_direction, child_length, child_radius, NULL);
		}
	}
	// The trunk's top not cut off: it goes on as a branch, as thick as it
	// is there, tapering on and branching as its branches do (a stem only
	// up to a fork has none: the stems go on from it)
	if (level == 0 && !finest && kind->levels > 0 && !plant->no_top_leader && !(shape.u1 > 0.0f && shape.u1 < 0.999f))
	{
		vec3 end = branch.points[branch.count - 1];
		vec3 way = branch.directions[branch.count - 1];
		float end_radius = branch.radii[branch.count - 1];
		// (short: the top's last bit, as long as a branch there would be,
		// at most a tenth of the stem; longer it stood up as a second top)
		float leader_length = fminf(length * kind->length_ratio[0] * crown_shape(plant, 0.97f), length * 0.1f) * random_between(0.8f, 1.1f);

		// (its collared foot a little down in the trunk, bent a little)
		if ((kind->crown == CROWN_CONE || kind->crown == CROWN_SPIRE) && plant->twig_count > 0 && !kind->branch_cards)
		{
			float last_t = 0.0f;

			for (int i = 0; i < count; i++)
			{
				last_t = child_t[i] <= 0.97f && child_t[i] > last_t ? child_t[i] : last_t;
			}
			last_t = fmaxf(last_t, 0.85f);
			grow_pointed_top(plant, &branch, last_t, length * kind->length_ratio[0] * crown_shape(plant, last_t),
				leader_length * (kind->hanging_twigs > 0.0f ? 1.0f : 1.5f));
			return;
		}
		way = normalized(add(way, scale(random_direction(), 0.25f)));
		plant->children_share = plant->leader_children;
		grow(plant, 1, sub(end, scale(way, end_radius * 1.5f)), way, leader_length, end_radius * 0.9f, NULL);
		plant->children_share = 1.0f;
	}
}

// A knee (kind knees): a knobbly cone of wood out of the ground, from
// foot up, height tall, radius wide at its foot, rounded off at its top
static void add_knee(plant_t *plant, vec3 foot, float height, float radius)
{
	branch_t knee;
	vec3 lean = v3(random_between(-0.25f, 0.25f), 1.0f, random_between(-0.25f, 0.25f));
	const int sides = 8;
	uint32_t first = (uint32_t)plant->mesh.vertex_count;
	uint32_t ring;
	uint32_t top;
	vec3 tip;
	vec3 heading;

	trace_branch(&knee, foot, normalized(lean), height, radius, 0.35f, 0.5f, 0.0f, fmaxf(height / 8.0f, 0.02f));
	// (stout: swollen at the ground, a little narrower up it, its top a
	// rounded knob, lumpy all along)
	for (int i = 0; i < knee.count; i++)
	{
		float t = knee.count > 1 ? (float)i / (float)(knee.count - 1) : 0.0f;
		float dome = smooth_step(0.5f, 1.0f, t);

		knee.radii[i] = radius * (1.0f + 0.7f * expf(-t * 5.0f)) * (0.8f + 0.2f * (1.0f - t)) * sqrtf(fmaxf(1.0f - dome * dome, 0.04f))
			* random_between(0.88f, 1.12f);
	}
	plant->mesh.bark_level = 1;
	// (whole at every level: its top is laid on its last ring, by the layout)
	plant->tube_whole = true;
	add_tube(plant, &knee, sides, radius, MATERIAL_TRUNK);
	plant->tube_whole = false;
	// Its top closed: a low dome over its last ring
	ring = first + (uint32_t)((knee.count - 1) * (sides + 1));
	heading = knee.directions[knee.count - 1];
	tip = add(knee.points[knee.count - 1], scale(heading, knee.radii[knee.count - 1] * 0.8f));
	top = add_vertex(&plant->mesh, tip, heading, perpendicular(heading), cross(heading, perpendicular(heading)), 0.5f, 0.0f);
	for (int k = 0; k < sides; k++)
	{
		add_triangle(&plant->mesh, MATERIAL_TRUNK, ring + (uint32_t)k, ring + (uint32_t)k + 1, top);
	}
	plant->mesh.bark_level = 0;
}

// The knees round a trunk (trunk_radius at its foot): out to knee_reach,
// none in the buttress, taller the nearer, in a few loose clusters
static void add_knees(plant_t *plant, float trunk_radius)
{
	const plant_kind_t *kind = plant->kind;
	int count = (int)(kind->knees + 0.5f);
	float near = trunk_radius * (1.0f + kind->buttress) + 0.3f;
	float clusters[4];

	for (int c = 0; c < 4; c++)
	{
		clusters[c] = random_between(0.0f, 2.0f * PI_F);
	}
	for (int i = 0; i < count; i++)
	{
		float azimuth = clusters[i % 4] + random_between(-0.7f, 0.7f);
		float out = near + powf(random_unit(), 0.8f) * fmaxf(kind->knee_reach - near, 0.2f);
		float closeness = 1.0f - (out - near) / fmaxf(kind->knee_reach - near, 0.2f);
		float height = kind->knee_height * random_between(0.25f, 1.0f) * (0.4f + 0.6f * closeness);
		float radius = fmaxf(height * random_between(0.32f, 0.48f), 0.03f);

		add_knee(plant, v3(cosf(azimuth) * out, -0.05f, sinf(azimuth) * out), height + 0.05f, radius);
	}
}

static void grow_tree(plant_t *plant)
{
	const plant_kind_t *kind = plant->kind;
	int stems = kind->stems;
	float fork = kind->fork_height;
	float crown_start = kind->crown_start;
	float trunk_radius = plant->height * kind->trunk_radius_ratio;
	float stem_taper = kind->trunk_taper > 0.0f ? kind->trunk_taper : kind->taper;
	branch_shape_t trunk;

	plant->trunk_reference = trunk_radius;
	// (the buttress's ribs: round the trunk, a little uneven)
	plant->rib_count = kind->buttress > 0.0f ? (kind->buttress_ribs > 16 ? 16 : kind->buttress_ribs) : 0;
	plant->buttress_meters = trunk_radius * fmaxf(kind->buttress_reach, 0.5f);
	for (int j = 0; j < plant->rib_count; j++)
	{
		plant->rib_angle[j] = 2.0f * PI_F * ((float)j + random_between(-0.3f, 0.3f)) / (float)plant->rib_count;
		plant->rib_strength[j] = random_between(0.55f, 1.2f);
	}
	vec3 start = v3(0.0f, -0.05f, 0.0f);
	vec3 fork_direction = v3(0.0f, 1.0f, 0.0f);
	float lean_azimuth = 0.0f;

	if (kind->extra_stem_chance > 0.0f && random_unit() < kind->extra_stem_chance)
	{
		stems++;
	}
	stems = stems < 1 ? 1 : (stems > 12 ? 12 : stems);
	fork = stems > 1 ? fminf(fmaxf(fork, 0.0f), 0.9f) : 0.0f;
	memset(&trunk, 0, sizeof(trunk));
	trunk.trunk = true;
	trunk.flare = kind->root_flare;
	trunk.lean_radians = kind->lean_degrees * PI_F / 180.0f;
	trunk.lean_length = kind->lean_length;
	trunk.straighten = kind->straighten;
	trunk.u1 = 1.0f;
	if (trunk.lean_radians > 0.0f || plant->wind_side > 0.0f)
	{
		lean_azimuth = random_between(0.0f, 2.0f * PI_F);
	}
	trunk.lean_toward = v3(cosf(lean_azimuth), 0.0f, sinf(lean_azimuth));
	// The wind blows the way the trunk leans
	plant->downwind = trunk.lean_toward;
	plant->crown_center = v3(0.0f, plant->height * crown_start, 0.0f);
	plant->crown_center_set = false;
	// A bush's stems turn at the branches out of them, as its branches do
	plant->kinked_trunk = plant->height < 3.0f;
	plant->trunk_taper = stem_taper;
	plant->trunk_children = 1.0f;
	plant->stem_crown_start = crown_start;
	plant->trunk_u0 = 0.0f;
	plant->trunk_u1 = 1.0f;
	if (fork > 0.0f)
	{
		// One trunk up to the fork (with its share of the branches, if the
		// crown starts below it), the stems out of its top
		branch_shape_t base = trunk;
		float top_radius = 1.0f - (1.0f - stem_taper) * fork;

		base.u1 = fork;
		plant->trunk_u1 = fork;
		plant->trunk_taper = top_radius;
		plant->stem_crown_start = crown_start / fork;
		plant->trunk_children = fmaxf(fork - crown_start, 0.0f) / fmaxf(1.0f - crown_start, 0.05f);
		grow(plant, 0, start, trunk.lean_radians > 0.0f ? lean_heading(&trunk, 0.0f) : v3(0.0f, 1.0f, 0.0f), plant->height * fork,
			trunk_radius, &base);
		// (their feet a little down in it: not so far down they lean out
		// past its side by its top, a step)
		start = sub(plant->trunk_end, scale(plant->trunk_end_direction, trunk_radius * top_radius * 0.3f));
		fork_direction = plant->trunk_end_direction;
		plant->stem_along = fmaxf(plant->trunk_along - trunk_radius * top_radius * 0.3f, 0.0f);
		// (each as thick as fills the trunk's top between them, but their
		// feet inside it: no ring of their feet out of it below its top;
		// no flare at their feet, for the same)
		trunk_radius *= top_radius * 1.15f / sqrtf((float)stems);
		trunk.flare = 0.0f;
		trunk.u0 = fork;
		plant->trunk_u0 = fork;
		plant->trunk_u1 = 1.0f;
		plant->trunk_taper = stem_taper / top_radius;
		plant->stem_crown_start = fmaxf((crown_start - fork) / (1.0f - fork), 0.0f);
		plant->trunk_children = fminf((1.0f - fork) / fmaxf(1.0f - crown_start, 0.05f), 1.0f);
	}
	for (int s = 0; s < stems; s++)
	{
		float azimuth = (float)s * GOLDEN_ANGLE_DEGREES * PI_F / 180.0f + random_between(0.0f, 0.5f);
		float spread = (stems > 1 ? (fork > 0.0f ? fmaxf(kind->stem_lean_degrees, 22.0f) : kind->stem_lean_degrees)
			: random_between(0.0f, kind->stem_lean_degrees)) * PI_F / 180.0f;
		vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
		vec3 direction;
		float stem_height = plant->height * (1.0f - fork) * (stems > 1 ? random_between(0.75f, 1.0f) : 1.0f);
		branch_shape_t stem = trunk;

		stem.part = scale(out, tanf(spread));
		if (kind->sprawl && trunk.lean_radians <= 0.0f)
		{
			// (its own lean, its own way: out low, then up)
			stem.lean_radians = spread;
			stem.lean_toward = out;
			stem.part = v3(0.0f, 0.0f, 0.0f);
			direction = lean_heading(&stem, 0.0f);
		}
		else if (trunk.lean_radians > 0.0f)
		{
			direction = lean_heading(&stem, trunk.u0);
		}
		else
		{
			direction = normalized(add(fork_direction, stem.part));
			stem.part = v3(0.0f, 0.0f, 0.0f);
		}
		// Forked: each a little out of the middle, so the two grow out of one
		// (each a little out of the middle, so the two grow out of one)
		grow(plant, 0, fork > 0.0f ? add(start, scale(out, trunk_radius * 0.12f)) : start, direction, stem_height, trunk_radius, &stem);
	}
	plant->stem_along = 0.0f;
	if (kind->knees > 0.0f)
	{
		add_knees(plant, plant->trunk_reference);
	}
}

// The small plants are lit as from the sky: up, a little out from their
// middle
static vec3 low_normal(vec3 point)
{
	return normalized(add(normalized(v3(point.x, 0.0f, point.z)), v3(0.0f, 1.6f, 0.0f)));
}

// A fern's fronds: hardly out at all (a frond as wide and long as theirs,
// leaning out as much as low_normal's, takes the sun much less on the plant's
// far side: dark fronds among bright ones)
static vec3 frond_normal(vec3 out)
{
	return normalized(add(normalized(v3(out.x, 0.0f, out.z)), v3(0.0f, 4.0f, 0.0f)));
}

// Blades in a star, leaning out a little
static void grow_tuft(plant_t *plant)
{
	int count = plant->kind->parts + random_index(3) - 1;

	for (int i = 0; i < count && plant->leaf_count > 0; i++)
	{
		float azimuth = (float)i * PI_F / (float)count + random_between(-0.2f, 0.2f);
		vec3 across = v3(cosf(azimuth), 0.0f, sinf(azimuth));
		vec3 out = v3(-across.z, 0.0f, across.x);
		float lean = random_between(0.05f, 0.35f) * (random_unit() < 0.5f ? -1.0f : 1.0f);
		vec3 along = normalized(add(v3(0.0f, 1.0f, 0.0f), scale(out, lean)));
		vec3 base = add(scale(out, random_between(-0.03f, 0.03f) * plant->height), scale(across, random_between(-0.03f, 0.03f) * plant->height));

		add_picture(&plant->mesh, base, along, across, plant->height * random_between(0.7f, 1.1f), low_normal(add(base, scale(out, 0.1f))),
			&plant->leaves[random_index(plant->leaf_count)]);
	}
}

// A head at a point of a stalk: two cards crossed, its middle there (heads
// up a spike, round the stalk)
static void add_head_around(plant_t *plant, vec3 top, float size)
{
	const cell_place_t *place;
	vec3 side = v3(cosf(random_between(0.0f, PI_F)), 0.0f, sinf(random_between(0.0f, PI_F)));
	vec3 other = v3(-side.z, 0.0f, side.x);
	vec3 up = v3(0.0f, 1.0f, 0.0f);
	vec3 base = sub(top, scale(up, size * 0.5f));

	if (plant->head_count == 0)
	{
		return;
	}
	place = &plant->heads[random_index(plant->head_count)];
	add_picture(&plant->mesh, base, up, side, size, low_normal(top), place);
	add_picture(&plant->mesh, base, up, other, size, low_normal(top), place);
}

// A herb's head on its stalk's top (two cards crossed), on along the way
// the stalk goes there; lit as a fern's fronds (frond_normal): mostly up,
// not dark on the plant's far side
static void add_head_on(plant_t *plant, vec3 top, vec3 way, float size)
{
	const cell_place_t *place;
	vec3 along = normalized(way);
	vec3 flat = v3(cosf(random_between(0.0f, PI_F)), 0.0f, sinf(random_between(0.0f, PI_F)));
	vec3 side = sub(flat, scale(along, dot(flat, along)));
	vec3 other;
	vec3 base;
	vec3 normal = frond_normal(top);

	if (plant->head_count == 0)
	{
		return;
	}
	side = dot(side, side) > 1e-6f ? normalized(side) : v3(1.0f, 0.0f, 0.0f);
	other = normalized(cross(along, side));
	base = sub(top, scale(along, size * 0.1f));
	place = &plant->heads[random_index(plant->head_count)];
	add_picture(&plant->mesh, base, along, side, size, normal, place);
	add_picture(&plant->mesh, base, along, other, size, normal, place);
}

// A head out of a stalk's side (a plume of a panicle): two cards crossed,
// their foot on the stalk, leaning out this far
static void add_head_out(plant_t *plant, vec3 foot, float size, float lean_degrees)
{
	float azimuth = random_between(0.0f, 2.0f * PI_F);
	float lean = fminf(fmaxf(lean_degrees + random_between(-8.0f, 8.0f), 0.0f), 85.0f) * PI_F / 180.0f;
	vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
	vec3 along = normalized(add(scale(out, sinf(lean)), v3(0.0f, cosf(lean), 0.0f)));
	vec3 side = v3(-out.z, 0.0f, out.x);
	vec3 other = normalized(cross(along, side));
	const cell_place_t *place;

	if (plant->head_count == 0)
	{
		return;
	}
	place = &plant->heads[random_index(plant->head_count)];
	// (a little down into the stalk: no gap)
	foot = sub(foot, scale(along, size * 0.04f));
	add_picture(&plant->mesh, foot, along, side, size, low_normal(add(foot, out)), place);
	add_picture(&plant->mesh, foot, along, other, size, low_normal(add(foot, out)), place);
}

// A ring round a stalk at one of its points (a node, where a leaf leaves
// it): a band a little wider than the stalk, this thick, in the trunk
// material (a herb's: a plain browner color); swaying as the stalk does
// (its random number)
static void add_stalk_ring(plant_t *plant, const branch_t *stalk, int point, float thickness, float stalk_random)
{
	// (round a thin stalk, a horsetail's, half as many: as round to see)
	const int sides = stalk->radii[point] < 0.003f ? 6 : 12;
	vec3 center = stalk->points[point];
	vec3 heading = stalk->directions[point];
	vec3 side = perpendicular(heading);
	float radius = stalk->radii[point] * 1.08f + 0.0004f;
	uint32_t first = (uint32_t)plant->mesh.vertex_count;

	plant->mesh.plant_random = stalk_random;
	plant->mesh.plant_along = stalk->count > 1 ? (float)point / (float)(stalk->count - 1) : 0.0f;
	for (int ring = 0; ring < 2; ring++)
	{
		vec3 at = add(center, scale(heading, (ring == 0 ? -0.5f : 0.5f) * thickness));

		for (int k = 0; k <= sides; k++)
		{
			vec3 out = rotated(side, heading, 2.0f * PI_F * (float)k / (float)sides);

			add_vertex(&plant->mesh, add(at, scale(out, radius)), out, cross(heading, out), heading, (float)k / (float)sides, (float)ring);
		}
	}
	for (int k = 0; k < sides; k++)
	{
		uint32_t a = first + (uint32_t)k;
		uint32_t b = a + (uint32_t)sides + 1u;

		add_triangle(&plant->mesh, MATERIAL_TRUNK, a, a + 1, b);
		add_triangle(&plant->mesh, MATERIAL_TRUNK, a + 1, b + 1, b);
	}
}

// A head on top of a stalk: its picture's foot at the stalk's top (a little
// down it, no gap), so the stalk does not show through the flower
static void add_head(plant_t *plant, vec3 top, float size)
{
	add_head_around(plant, add(top, v3(0.0f, size * 0.4f, 0.0f)), size);
}

// A thin stalk up from base: a tube, bending this much at random on its
// way; returns its top
static vec3 add_bent_stalk(plant_t *plant, vec3 base, vec3 direction, float length, float radius, float bend)
{
	branch_t branch;

	trace_branch(&branch, base, direction, length, radius, 0.7f, bend, 0.4f, length / 5.0f);
	add_tube(plant, &branch, 4, radius, MATERIAL_BARK);
	return branch.points[branch.count - 1];
}

// A herb's stalk made wavy (stalk_wave): snaking side to side up it, two
// and a half to four bends of it, uneven (a second, quicker, smaller wave
// on the first), more up it (its foot held), round two ways across it.
// Only a stalk, not the short branches off its top
static void wave_stalk(plant_t *plant, branch_t *branch_out, vec3 direction, float length)
{
	float wave = plant->herb.given && length > 0.3f * plant->height ? fminf(fmaxf(plant->herb.stalk_wave, 0.0f), 0.3f) : 0.0f;

	if (wave > 0.0f && branch_out->count > 2)
	{
		vec3 side = perpendicular(direction);
		vec3 other = normalized(cross(direction, side));
		float turns = random_between(1.3f, 2.0f);
		float quick = random_between(2.0f, 2.6f);
		float phase = random_between(0.0f, 2.0f * PI_F);
		float quick_phase = random_between(0.0f, 2.0f * PI_F);
		float swing = random_between(0.0f, 2.0f * PI_F);
		vec3 way = add(scale(side, cosf(swing)), scale(other, sinf(swing)));
		vec3 aside = add(scale(side, -sinf(swing)), scale(other, cosf(swing)));

		for (int i = 1; i < branch_out->count; i++)
		{
			float t = (float)i / (float)(branch_out->count - 1);
			float angle = phase + t * turns * 2.0f * PI_F;
			float quick_angle = quick_phase + t * turns * quick * 2.0f * PI_F;
			float reach = wave * length * smooth_step(0.0f, 0.15f, t);
			// (each about as far as reach either way: wave its share of the
			// length, at its most)
			float sway = 0.5f * ((sinf(angle) - sinf(phase)) + 0.2f * (sinf(quick_angle) - sinf(quick_phase)));
			float lilt = 0.3f * (cosf(angle * 0.8f) - cosf(phase * 0.8f)) + 0.08f * (cosf(quick_angle * 0.9f) - cosf(quick_phase * 0.9f));

			branch_out->points[i] = add(branch_out->points[i], add(scale(way, sway * reach), scale(aside, lilt * reach)));
		}
		for (int i = 0; i < branch_out->count; i++)
		{
			int before = i > 0 ? i - 1 : 0;
			int after = i < branch_out->count - 1 ? i + 1 : branch_out->count - 1;

			branch_out->directions[i] = normalized(sub(branch_out->points[after], branch_out->points[before]));
		}
	}
}

// A thin stalk as add_bent_stalk grows one, its points kept (where its
// leaves go)
static vec3 add_traced_stalk(plant_t *plant, vec3 base, vec3 direction, float length, float radius, float bend, branch_t *branch_out)
{
	// (its top this share of its foot: a herb's given, else 0.7)
	float taper = plant->herb.given && plant->herb.stalk_taper > 0.0f ? fminf(plant->herb.stalk_taper, 1.0f) : 0.7f;

	// (finer when wavy: its bends smooth)
	bool wavy = plant->herb.given && plant->herb.stalk_wave > 0.0f && length > 0.3f * plant->height;

	trace_branch(branch_out, base, direction, length, radius, taper, bend, 0.4f, wavy ? length / 24.0f : length / 8.0f);
	wave_stalk(plant, branch_out, direction, length);
	// (unseen: a stalk, not the short branches off its top)
	if (!(plant->herb.given && plant->herb.stalk_unseen && length > 0.3f * plant->height))
	{
		add_tube(plant, branch_out, 6, radius, MATERIAL_BARK);
	}
	return branch_out->points[branch_out->count - 1];
}

static vec3 add_stalk(plant_t *plant, vec3 base, vec3 direction, float length, float radius)
{
	return add_bent_stalk(plant, base, direction, length, radius, 0.8f);
}

// A leaf's stalk (petiole): nearly straight, thick where it leaves the plant
// and thinner to the leaf
static vec3 add_petiole(plant_t *plant, vec3 base, vec3 direction, float length, float radius)
{
	branch_t branch;

	trace_branch(&branch, base, direction, length, radius, 0.6f, 0.25f, 0.4f, length / 5.0f);
	// (short and thin, a mugwort's, eighty of them: a prism, straight from
	// end to end; round, they were two thirds of the plant's triangles)
	if (length < 0.04f && radius < 0.002f && branch.count > 2)
	{
		vec3 top = branch.points[branch.count - 1];

		branch.points[1] = top;
		branch.directions[1] = branch.directions[branch.count - 1];
		branch.radii[1] = branch.radii[branch.count - 1];
		branch.count = 2;
		add_tube(plant, &branch, 3, radius, MATERIAL_BARK);
		return top;
	}
	add_tube(plant, &branch, 5, radius, MATERIAL_BARK);
	return branch.points[branch.count - 1];
}

// Leaves lying in a ring on the ground, stalks with heads out of the middle
// (dandelions, plantain)
static void grow_rosette(plant_t *plant)
{
	int count = plant->kind->parts + random_index(4) - 1;
	int stalks = 1 + random_index(3);

	for (int i = 0; i < count && plant->leaf_count > 0; i++)
	{
		float azimuth = (float)i * 2.0f * PI_F / (float)count + random_between(-0.25f, 0.25f);
		vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
		vec3 across = v3(-out.z, 0.0f, out.x);
		vec3 along = normalized(add(out, v3(0.0f, random_between(0.1f, 0.45f), 0.0f)));

		add_picture(&plant->mesh, v3(0.0f, 0.01f, 0.0f), along, across, plant->leaf_size * random_between(0.8f, 1.25f),
			low_normal(out), &plant->leaves[random_index(plant->leaf_count)]);
	}
	for (int s = 0; s < stalks; s++)
	{
		vec3 direction = normalized(add(v3(0.0f, 1.0f, 0.0f), scale(random_direction(), 0.15f)));
		vec3 top = add_stalk(plant, v3(0.0f, 0.0f, 0.0f), direction, plant->height * random_between(0.75f, 1.0f), 0.003f);

		add_head(plant, top, plant->height * 0.22f);
	}
}

// Fronds arching out of the middle: long pictures (the atlas' tall cells)
// on bent strips
static void grow_fern(plant_t *plant)
{
	int count = plant->kind->parts + random_index(5) - 1;

	for (int i = 0; i < count && plant->leaf_count > 0; i++)
	{
		float azimuth = (float)i * 2.0f * PI_F / (float)count + random_between(-0.3f, 0.3f);
		vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
		vec3 across = v3(-out.z, 0.0f, out.x);
		// A shuttlecock: the inner fronds young, shorter and steeper, the
		// outer ones longer, starting lower and arching over more. How
		// steep (the recipe's, give or take), how far it arches over
		// (radians each fifth of it)
		float outer = random_unit();
		float rise = (plant->frond_angle + 12.0f * (1.0f - outer) - 10.0f * outer + random_between(-5.0f, 5.0f)) * PI_F / 180.0f;
		float arch = plant->frond_droop * 0.45f * (0.7f + 0.6f * outer) * random_between(0.85f, 1.15f);
		float length = plant->leaf_size * (0.7f + 0.45f * outer) * random_between(0.9f, 1.1f);
		const cell_place_t *place = &plant->leaves[random_index(plant->leaf_count)];
		vec3 points[6];
		vec3 point = v3(0.0f, 0.0f, 0.0f);
		vec3 heading = normalized(add(scale(out, cosf(rise)), v3(0.0f, sinf(rise), 0.0f)));

		// Up and out, then over: bending down a little more each segment
		for (int k = 0; k < 6; k++)
		{
			points[k] = point;
			point = add(point, scale(heading, length / 5.0f));
			heading = normalized(add(heading, v3(0.0f, -arch, 0.0f)));
		}
		add_strip(&plant->mesh, points, 6, across, length * place->aspect, frond_normal(out), place);
	}
}

// Stalks with a few leaves up them and a head on top
static void grow_flower(plant_t *plant)
{
	int stalks = plant->kind->parts - 1 + random_index(3);

	for (int s = 0; s < stalks; s++)
	{
		vec3 base = v3(random_between(-0.04f, 0.04f), 0.0f, random_between(-0.04f, 0.04f));
		vec3 direction = normalized(add(v3(0.0f, 1.0f, 0.0f), scale(random_direction(), 0.2f)));
		float length = plant->height * random_between(0.7f, 1.0f);
		vec3 top = add_stalk(plant, base, direction, length, 0.0035f);
		int leaves = 2 + random_index(3);

		for (int k = 0; k < leaves && plant->leaf_count > 0; k++)
		{
			float t = random_between(0.1f, 0.6f);
			vec3 at = add(base, scale(sub(top, base), t));
			float azimuth = random_between(0.0f, 2.0f * PI_F);
			vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
			vec3 along = normalized(add(out, v3(0.0f, random_between(0.3f, 0.9f), 0.0f)));

			add_picture(&plant->mesh, at, along, v3(-out.z, 0.0f, out.x), plant->leaf_size * random_between(0.8f, 1.2f), low_normal(out),
				&plant->leaves[random_index(plant->leaf_count)]);
		}
		add_head(plant, top, plant->height * 0.25f);
	}
}


// ---------------------------------------------------------------------------
// Small plants of a shape given (plant_herb_t): leaves round the foot on
// their stalks (petioles), bent strips steeper and smaller inside; flower
// stalks out of the middle with leaves up them and heads on top (or up
// their top part, a spike)

static const plant_kind_t *kind_at(int kind);

void plant_herb_kind_defaults(int kind, plant_herb_t *herb_out)
{
	shape_t shape = kind_at(kind)->shape;

	memset(herb_out, 0, sizeof(*herb_out));
	herb_out->leaves = kind_at(kind)->parts;
	herb_out->leaf_spread = 0.45f;
	herb_out->leaf_rise = 15.0f;
	herb_out->leaf_rise_spread = 10.0f;
	herb_out->stalk_height = 0.87f;
	herb_out->stalk_lean = 9.0f;
	herb_out->stalk_thickness = 0.003f;
	herb_out->head_size = 0.22f;
	herb_out->heads = 1;
	herb_out->head_tilt = 25.0f;
	herb_out->cup_size = 0.35f;
	herb_out->cup_depth = 0.7f;
	if (shape == SHAPE_ROSETTE)
	{
		herb_out->stalks_minimum = 1;
		herb_out->stalks_maximum = 3;
	}
	else if (shape == SHAPE_TUFT)
	{
		herb_out->leaf_spread = 0.3f;
		herb_out->leaf_rise = 78.0f;
		herb_out->leaf_arch = 0.25f;
	}
	else if (shape == SHAPE_FLOWER)
	{
		herb_out->leaves = 0;
		herb_out->stalks_minimum = kind_at(kind)->parts - 1;
		herb_out->stalks_maximum = kind_at(kind)->parts + 1;
		herb_out->stalk_height = 0.85f;
		herb_out->stalk_lean = 11.0f;
		herb_out->stalk_thickness = 0.0035f;
		herb_out->stalk_leaves = 3;
		herb_out->head_size = 0.25f;
	}
}

typedef struct
{
	const char *name;
	const char *kind;
	float leaf_size;
	float height;
	plant_herb_t herb;
	float stalk_color[3];                // sRGB (0: the kind's)
} herb_preset_t;

static const herb_preset_t herb_presets[] =
{
	// Arctium: its first year, a big rosette of heart shaped leaves on long
	// stalks, rising and drooping over, no flower stalk yet
	{ "burdock", "rosette", 0.42f, 0.8f, { .given = true, .leaves = 7, .leaf_spread = 0.3f, .leaf_rise = 38.0f, .leaf_rise_spread = 12.0f,
		.leaf_arch = 0.7f, .leaf_layers = 0.6f, .petiole = 0.22f, .petiole_rise = 55.0f, .stalk_height = 1.0f, .stalk_thickness = 0.004f,
		.head_size = 0.1f, .heads = 1 }, { 0.0f } },
	// Plantago major: broad leaves flat round its foot, thin spikes up
	{ "plantain", "rosette", 0.14f, 0.3f, { .given = true, .leaves = 9, .leaf_spread = 0.35f, .leaf_rise = 12.0f, .leaf_rise_spread = 8.0f,
		.leaf_arch = 0.15f, .leaf_layers = 0.3f, .petiole = 0.035f, .petiole_rise = 20.0f, .stalks_minimum = 2, .stalks_maximum = 5,
		.stalk_height = 1.0f, .stalk_lean = 12.0f, .stalk_thickness = 0.0022f, .head_size = 0.3f, .heads = 1 }, { 0.0f } },
	// Taraxacum: toothed leaves flat on the ground, a few hollow stalks
	{ "dandelion", "rosette", 0.16f, 0.25f, { .given = true, .leaves = 10, .leaf_spread = 0.4f, .leaf_rise = 10.0f, .leaf_rise_spread = 8.0f,
		.leaf_arch = 0.1f, .leaf_layers = 0.2f, .stalks_minimum = 1, .stalks_maximum = 3, .stalk_height = 0.9f, .stalk_lean = 14.0f,
		.stalk_thickness = 0.0025f, .head_size = 0.16f, .heads = 1, .head_shape = PLANT_HEAD_CUP, .head_tilt = 25.0f, .cup_size = 0.35f,
		.cup_depth = 0.7f }, { 0.0f } },
	// Leucanthemum: a few leaves at its foot, slender stalks with a few
	// leaves up them, a head each
	{ "daisy", "flower", 0.06f, 0.4f, { .given = true, .leaves = 6, .leaf_spread = 0.3f, .leaf_rise = 25.0f, .leaf_rise_spread = 10.0f,
		.leaf_arch = 0.2f, .stalks_minimum = 3, .stalks_maximum = 6, .stalk_height = 0.9f, .stalk_lean = 10.0f, .stalk_thickness = 0.0022f,
		.stalk_leaves = 2, .head_size = 0.13f, .heads = 1, .head_shape = PLANT_HEAD_CUP, .head_tilt = 20.0f, .cup_size = 0.3f,
		.cup_depth = 0.6f }, { 0.0f } },
	// Digitalis: a rosette of big leaves, one or two tall stalks with bells
	// all up their top half
	{ "foxglove", "flower", 0.24f, 1.2f, { .given = true, .leaves = 9, .leaf_spread = 0.3f, .leaf_rise = 32.0f, .leaf_rise_spread = 10.0f,
		.leaf_arch = 0.45f, .leaf_layers = 0.5f, .petiole = 0.05f, .petiole_rise = 30.0f, .stalks_minimum = 1, .stalks_maximum = 2,
		.stalk_height = 1.0f, .stalk_lean = 4.0f, .stalk_thickness = 0.006f, .stalk_leaves = 4, .head_size = 0.08f, .heads = 10,
		.head_spike = 0.45f }, { 0.0f } },
	// Helianthus annuus: one tall thick stalk, big heart shaped leaves on
	// stalks all the way up it (smaller up it), one big head facing the side
	{ "sunflower", "flower", 0.42f, 1.8f, { .given = true, .leaves = 0, .stalks_minimum = 1, .stalks_maximum = 1, .stalk_height = 1.0f,
		.stalk_lean = 4.0f, .stalk_thickness = 0.012f, .stalk_leaves = 14, .stalk_leaves_from = 0.08f, .stalk_leaves_to = 0.9f,
		.stalk_leaf_size = 1.0f, .stalk_leaf_taper = 0.5f, .stalk_leaf_rise = 25.0f, .stalk_leaf_arch = 0.3f, .stalk_petiole = 0.15f,
		.stalk_petiole_rise = 40.0f, .stalk_petiole_thickness = 0.006f, .stalk_leaf_droop = 50.0f, .stalk_leaf_spiral = 1,
		.stalk_leaf_scatter = 25.0f, .head_size = 0.16f, .heads = 1, .head_shape = PLANT_HEAD_CUP, .head_tilt = 70.0f,
		.head_tilt_minimum = 45.0f, .cup_size = 0.55f, .cup_depth = 0.3f, .disc_curve = -0.8f, .head_neck = 0.15f,
		.leaf_light = 0.6f, .light_spread = 35.0f, .head_light = 1.0f, .leaf_twist = 15.0f, .leaf_fold = 0.3f }, { 0.44f, 0.56f, 0.24f } },
	// Artemisia vulgaris: a clump of a few tall reddish stalks, cut leaves up
	// their lower half, plumes of tiny heads up their top part
	{ "mugwort", "flower", 0.24f, 1.4f, { .given = true, .leaves = 0, .stalks_minimum = 3, .stalks_maximum = 5, .stalk_height = 1.0f,
		.stalk_lean = 10.0f, .stalk_thickness = 0.0045f, .stalk_leaves = 20, .stalk_leaves_from = 0.03f, .stalk_leaves_to = 0.7f,
		.stalk_leaf_size = 1.0f, .stalk_leaf_taper = 0.5f, .stalk_leaf_rise = 30.0f, .stalk_leaf_arch = 0.25f, .stalk_petiole = 0.015f,
		.stalk_leaf_droop = 30.0f, .stalk_leaf_spiral = 1, .stalk_leaf_scatter = 30.0f, .head_size = 0.17f, .heads = 8, .head_spike = 0.42f,
		.head_lean = 30.0f, .head_shape = PLANT_HEAD_CROSSED, .leaf_light = 0.4f, .light_spread = 60.0f, .leaf_twist = 30.0f,
		.leaf_fold = 0.3f },
		{ 0.45f, 0.33f, 0.28f } },
	// Vaccinium vitis-idaea (lingonberry, merisor): a low mat of runners
	// winding over the ground, leafy sprigs with berries standing up along
	// them; the picture of a sprig its leaf
	{ "lingonberry", "rosette", 0.16f, 0.15f, { .given = true, .leaves = 0, .runners = 7, .runner_length = 0.45f, .runner_forks = 2,
		.runner_wander = 0.7f, .runner_thickness = 0.0018f, .runner_leaves = 9, .runner_leaf_size = 1.0f, .runner_leaf_rise = 55.0f,
		.runner_leaf_turn = 60.0f, .leaf_arch = 0.25f, .stalk_height = 1.0f, .stalk_thickness = 0.002f, .head_size = 0.1f, .heads = 1,
		.leaf_light = 0.3f, .light_spread = 90.0f, .leaf_twist = 25.0f, .leaf_fold = 0.15f }, { 0.42f, 0.30f, 0.22f } },
	// A clump of grass: many blades, upright, their tips bending over
	{ "grass_clump", "tuft", 0.45f, 0.45f, { .given = true, .leaves = 14, .leaf_spread = 0.35f, .leaf_rise = 74.0f, .leaf_rise_spread = 12.0f,
		.leaf_arch = 0.5f, .leaf_layers = 0.4f, .stalk_height = 1.0f, .stalk_thickness = 0.002f, .head_size = 0.2f, .heads = 1 }, { 0.0f } },
};

int plant_herb_preset_count(void)
{
	return (int)(sizeof(herb_presets) / sizeof(herb_presets[0]));
}

const char *plant_herb_preset_name(int preset)
{
	return preset >= 0 && preset < plant_herb_preset_count() ? herb_presets[preset].name : "";
}

const char *plant_herb_preset_kind(int preset)
{
	return preset >= 0 && preset < plant_herb_preset_count() ? herb_presets[preset].kind : "";
}

bool plant_herb_preset(plant_recipe_t *recipe, const char *name)
{
	for (int p = 0; p < plant_herb_preset_count(); p++)
	{
		if (strcmp(herb_presets[p].name, name) == 0)
		{
			snprintf(recipe->kind, sizeof(recipe->kind), "%s", herb_presets[p].kind);
			if (herb_presets[p].stalk_color[0] > 0.0f)
			{
				memcpy(recipe->stalk_color, herb_presets[p].stalk_color, sizeof(recipe->stalk_color));
			}
			else
			{
				recipe->stalk_color[0] = -1.0f;
			}
			recipe->leaf_size = herb_presets[p].leaf_size;
			recipe->height = herb_presets[p].height;
			recipe->herb = herb_presets[p].herb;
			return true;
		}
	}
	return false;
}

static const struct { const char *name; size_t offset; bool whole; } herb_fields[] =
{
	{ "leaves", offsetof(plant_herb_t, leaves), true },
	{ "leaf_spread", offsetof(plant_herb_t, leaf_spread), false },
	{ "leaf_rise", offsetof(plant_herb_t, leaf_rise), false },
	{ "leaf_rise_spread", offsetof(plant_herb_t, leaf_rise_spread), false },
	{ "leaf_arch", offsetof(plant_herb_t, leaf_arch), false },
	{ "leaf_layers", offsetof(plant_herb_t, leaf_layers), false },
	{ "petiole", offsetof(plant_herb_t, petiole), false },
	{ "petiole_rise", offsetof(plant_herb_t, petiole_rise), false },
	{ "petiole_thickness", offsetof(plant_herb_t, petiole_thickness), false },
	{ "clumps", offsetof(plant_herb_t, clumps), true },
	{ "stems_down", offsetof(plant_herb_t, stems_down), false },
	{ "leaf_peltate", offsetof(plant_herb_t, leaf_peltate), true },
	{ "whorls", offsetof(plant_herb_t, whorls), true },
	{ "whorl_branches", offsetof(plant_herb_t, whorl_branches), true },
	{ "whorl_from", offsetof(plant_herb_t, whorl_from), false },
	{ "whorl_length", offsetof(plant_herb_t, whorl_length), false },
	{ "whorl_lean", offsetof(plant_herb_t, whorl_lean), false },
	{ "clump_spread", offsetof(plant_herb_t, clump_spread), false },
	{ "runners", offsetof(plant_herb_t, runners), true },
	{ "runner_length", offsetof(plant_herb_t, runner_length), false },
	{ "runner_forks", offsetof(plant_herb_t, runner_forks), true },
	{ "runner_wander", offsetof(plant_herb_t, runner_wander), false },
	{ "runner_thickness", offsetof(plant_herb_t, runner_thickness), false },
	{ "runner_leaves", offsetof(plant_herb_t, runner_leaves), true },
	{ "runner_leaf_size", offsetof(plant_herb_t, runner_leaf_size), false },
	{ "runner_leaf_rise", offsetof(plant_herb_t, runner_leaf_rise), false },
	{ "runner_leaf_turn", offsetof(plant_herb_t, runner_leaf_turn), false },
	{ "stalks_minimum", offsetof(plant_herb_t, stalks_minimum), true },
	{ "stalks_maximum", offsetof(plant_herb_t, stalks_maximum), true },
	{ "stalk_height", offsetof(plant_herb_t, stalk_height), false },
	{ "stalk_lean", offsetof(plant_herb_t, stalk_lean), false },
	{ "stalk_thickness", offsetof(plant_herb_t, stalk_thickness), false },
	{ "stalk_leaves", offsetof(plant_herb_t, stalk_leaves), true },
	{ "stalk_leaves_from", offsetof(plant_herb_t, stalk_leaves_from), false },
	{ "stalk_leaves_to", offsetof(plant_herb_t, stalk_leaves_to), false },
	{ "stalk_leaf_size", offsetof(plant_herb_t, stalk_leaf_size), false },
	{ "stalk_leaf_taper", offsetof(plant_herb_t, stalk_leaf_taper), false },
	{ "stalk_leaf_rise", offsetof(plant_herb_t, stalk_leaf_rise), false },
	{ "stalk_leaf_arch", offsetof(plant_herb_t, stalk_leaf_arch), false },
	{ "stalk_petiole", offsetof(plant_herb_t, stalk_petiole), false },
	{ "stalk_petiole_rise", offsetof(plant_herb_t, stalk_petiole_rise), false },
	{ "stalk_petiole_thickness", offsetof(plant_herb_t, stalk_petiole_thickness), false },
	{ "stalk_leaf_droop", offsetof(plant_herb_t, stalk_leaf_droop), false },
	{ "stalk_leaf_spiral", offsetof(plant_herb_t, stalk_leaf_spiral), true },
	{ "stalk_leaf_scatter", offsetof(plant_herb_t, stalk_leaf_scatter), false },
	{ "head_size", offsetof(plant_herb_t, head_size), false },
	{ "heads", offsetof(plant_herb_t, heads), true },
	{ "head_spike", offsetof(plant_herb_t, head_spike), false },
	{ "head_lean", offsetof(plant_herb_t, head_lean), false },
	{ "stalk_arch", offsetof(plant_herb_t, stalk_arch), false },
	{ "stalk_wave", offsetof(plant_herb_t, stalk_wave), false },
	{ "stalk_leaves_along", offsetof(plant_herb_t, stalk_leaves_along), true },
	{ "stalk_unseen", offsetof(plant_herb_t, stalk_unseen), true },
	{ "head_branches", offsetof(plant_herb_t, head_branches), true },
	{ "head_branch_from", offsetof(plant_herb_t, head_branch_from), false },
	{ "head_branch_length", offsetof(plant_herb_t, head_branch_length), false },
	{ "head_branch_lean", offsetof(plant_herb_t, head_branch_lean), false },
	{ "head_branches_spiral", offsetof(plant_herb_t, head_branches_spiral), true },
	{ "head_droop", offsetof(plant_herb_t, head_droop), false },
	{ "head_fruit", offsetof(plant_herb_t, head_fruit), false },
	{ "head_shape", offsetof(plant_herb_t, head_shape), true },
	{ "head_tilt", offsetof(plant_herb_t, head_tilt), false },
	{ "head_tilt_minimum", offsetof(plant_herb_t, head_tilt_minimum), false },
	{ "cup_size", offsetof(plant_herb_t, cup_size), false },
	{ "cup_depth", offsetof(plant_herb_t, cup_depth), false },
	{ "disc_curve", offsetof(plant_herb_t, disc_curve), false },
	{ "head_neck", offsetof(plant_herb_t, head_neck), false },
	{ "leaf_light", offsetof(plant_herb_t, leaf_light), false },
	{ "light_spread", offsetof(plant_herb_t, light_spread), false },
	{ "head_light", offsetof(plant_herb_t, head_light), false },
	{ "leaf_twist", offsetof(plant_herb_t, leaf_twist), false },
	{ "leaf_fold", offsetof(plant_herb_t, leaf_fold), false },
	{ "stalk_fruits", offsetof(plant_herb_t, stalk_fruits), true },
	{ "stalk_fruits_at", offsetof(plant_herb_t, stalk_fruits_at), false },
	{ "stalk_fruit_pairs", offsetof(plant_herb_t, stalk_fruit_pairs), true },
	{ "stalk_fruit_lean", offsetof(plant_herb_t, stalk_fruit_lean), false },
	{ "stalk_fruit_top", offsetof(plant_herb_t, stalk_fruit_top), true },
	{ "stalk_fruit_husks", offsetof(plant_herb_t, stalk_fruit_husks), true },
	{ "stalk_leaf_spread", offsetof(plant_herb_t, stalk_leaf_spread), false },
	{ "stalk_leaf_flop", offsetof(plant_herb_t, stalk_leaf_flop), false },
	{ "stalk_taper", offsetof(plant_herb_t, stalk_taper), false },
	{ "stalk_rings", offsetof(plant_herb_t, stalk_rings), false },
	{ "leaf_cup", offsetof(plant_herb_t, leaf_cup), false },
	{ "leaf_ruffle", offsetof(plant_herb_t, leaf_ruffle), false },
	{ "ball", offsetof(plant_herb_t, ball), false },
	{ "ball_leaves", offsetof(plant_herb_t, ball_leaves), true },
	{ "ball_loose", offsetof(plant_herb_t, ball_loose), false },
};

bool plant_herb_set(plant_herb_t *herb, const char *key, const char *value)
{
	for (size_t f = 0; f < sizeof(herb_fields) / sizeof(herb_fields[0]); f++)
	{
		if (strcmp(herb_fields[f].name, key) == 0)
		{
			char *target = (char *)herb + herb_fields[f].offset;

			if (herb_fields[f].whole)
			{
				*(int *)(void *)target = (int)strtol(value, NULL, 10);
			}
			else
			{
				*(float *)(void *)target = strtof(value, NULL);
			}
			herb->given = true;
			return true;
		}
	}
	return false;
}

static void herb_save(FILE *file, const plant_herb_t *herb)
{
	if (!herb->given)
	{
		return;
	}
	for (size_t f = 0; f < sizeof(herb_fields) / sizeof(herb_fields[0]); f++)
	{
		const char *source = (const char *)herb + herb_fields[f].offset;

		if (herb_fields[f].whole)
		{
			fprintf(file, "herb_%s = %d\n", herb_fields[f].name, *(const int *)(const void *)source);
		}
		else
		{
			fprintf(file, "herb_%s = %g\n", herb_fields[f].name, (double)*(const float *)(const void *)source);
		}
	}
}

// The light the plant turns to: the object's +Z, up 45 degrees, give or take
// the spread round (each leaf, each head its own)
static vec3 herb_light(const plant_herb_t *herb)
{
	float spread = fminf(fmaxf(herb->light_spread, 0.0f), 180.0f) * PI_F / 180.0f;
	float azimuth = 0.5f * PI_F + (spread > 0.0f ? random_between(-spread, spread) : 0.0f);
	float level = cosf(PI_F * 0.25f);

	return v3(cosf(azimuth) * level, sinf(PI_F * 0.25f), sinf(azimuth) * level);
}

// A leaf's across, rolled round its middle (heading): its face towards the
// light as far as leaf_light says (never more than 75 degrees), give or
// take leaf_twist at random. Nothing drawn at random when both are 0 (the
// plants of before as they were)
static vec3 herb_leaf_across(const plant_herb_t *herb, vec3 heading, vec3 across)
{
	float roll = 0.0f;
	float most = 75.0f * PI_F / 180.0f;

	if (herb->leaf_light > 0.0f)
	{
		vec3 light = herb_light(herb);
		vec3 face = normalized(cross(across, heading));
		vec3 flat = sub(light, scale(heading, dot(light, heading)));
		float best = atan2f(dot(flat, cross(heading, face)), dot(flat, face));

		roll = fminf(fmaxf(best, -most), most) * fminf(herb->leaf_light, 1.0f);
	}
	if (herb->leaf_twist > 0.0f)
	{
		float twist = fminf(herb->leaf_twist, 90.0f) * PI_F / 180.0f;

		roll += random_between(-twist, twist);
	}
	return roll != 0.0f ? normalized(rotated(across, heading, roll)) : across;
}

// A water plant's stem (herb stems_down): from top down to its rhizome
// (somewhere along it, mostly towards its growing tip): hanging straight down from
// top at first, drifting over to the rhizome lower down, a slow wave
// along it
static void add_water_stem(plant_t *plant, vec3 top, float depth, float radius)
{
	branch_t stem;
	float on_rhizome = random_between(0.15f, 1.0f);
	vec3 rhizome = add(add(scale(plant->rhizome_from, 1.0f - on_rhizome), scale(plant->rhizome_to, on_rhizome)), v3(0.0f, 0.01f, 0.0f));
	float phase = random_between(0.0f, 2.0f * PI_F);
	vec3 wave = v3(cosf(phase), 0.0f, sinf(phase));
	const int count = 10;

	stem.count = count;
	stem.length = 0.0f;
	for (int i = 0; i < count; i++)
	{
		float t = (float)i / (float)(count - 1);
		float drift = powf(t, 1.6f);
		float sway = sinf(PI_F * t) * depth * 0.06f;

		stem.points[i] = v3(top.x + (rhizome.x - top.x) * drift + wave.x * sway, top.y + (rhizome.y - top.y) * t,
			top.z + (rhizome.z - top.z) * drift + wave.z * sway);
		stem.radii[i] = radius;
	}
	for (int i = 0; i < count; i++)
	{
		vec3 from = stem.points[i > 0 ? i - 1 : 0];
		vec3 to = stem.points[i + 1 < count ? i + 1 : count - 1];

		stem.directions[i] = normalized(sub(to, from));
		stem.length += i > 0 ? sqrtf(dot(sub(stem.points[i], stem.points[i - 1]), sub(stem.points[i], stem.points[i - 1]))) : 0.0f;
	}
	add_tube(plant, &stem, 5, radius, MATERIAL_BARK);
}

#define PELTATE_SEGMENTS 16

// How far over the water (or the ground) a leaf lying flat goes: the next
// of eight layers 4 mm apart
static float flat_leaf_lift(plant_t *plant)
{
	return 0.006f + 0.004f * (float)(plant->flat_leaves++ % 8);
}

static void place_round(const cell_place_t *place, float x, float y, float *u_out, float *v_out);

// A round leaf held by its middle (herb leaf_peltate): from its foot near
// the plant's (its stem down to the rhizome from there, stems_down), up its
// stalk, the leaf a shallow dish on top facing up (tipped out a little);
// or (a quarter of them) lying flat on the water by the foot
static void herb_peltate_leaf(plant_t *plant, const plant_herb_t *herb, vec3 out, float size)
{
	const cell_place_t *place = &plant->leaves[random_index(plant->leaf_count)];
	vec3 foot = v3(random_between(-0.04f, 0.04f), 0.0f, random_between(-0.04f, 0.04f));
	bool floating = random_unit() < 0.25f;
	float radius = size * 0.5f;
	float depth = fminf(fmaxf(herb->leaf_cup, 0.0f), 1.0f) * radius * 0.45f;
	float cover = 1.0f / cosf(PI_F / (float)PELTATE_SEGMENTS);
	vec3 top;
	vec3 axis;
	vec3 first;
	vec3 second;
	uint32_t centre;
	uint32_t middle[PELTATE_SEGMENTS + 1];
	uint32_t rim[PELTATE_SEGMENTS + 1];

	if (herb->stems_down > 0.0f)
	{
		add_water_stem(plant, foot, herb->stems_down, 0.004f * size / fmaxf(plant->leaf_size, 0.001f) + 0.002f);
	}
	if (floating)
	{
		// (out on the water, its middle a leaf's width or so off the foot)
		top = add(foot, add(scale(out, radius * random_between(1.5f, 2.2f)), v3(0.0f, flat_leaf_lift(plant), 0.0f)));
		axis = v3(0.0f, 1.0f, 0.0f);
		depth *= 0.15f;
	}
	else
	{
		// (its middle out from the foot one and a half to two of its
		// widths' halves: its neighbors round the foot, and the plant's
		// stalks up the middle, clear of it; its stalk straight to there)
		float height = fmaxf(herb->petiole, 0.05f) * size / fmaxf(plant->leaf_size, 0.001f) * random_between(0.45f, 1.0f);
		vec3 target = add(foot, add(scale(out, radius * random_between(1.5f, 2.0f)), v3(0.0f, height, 0.0f)));
		vec3 direction = normalized(sub(target, foot));
		float length = sqrtf(dot(sub(target, foot), sub(target, foot)));
		float stalk_radius = herb->petiole_thickness > 0.0f ? herb->petiole_thickness * size / fmaxf(plant->leaf_size, 0.001f) : 0.008f * size;
		float tip = random_between(5.0f, 22.0f) * PI_F / 180.0f;

		top = add_petiole(plant, foot, direction, length, fmaxf(0.001f, stalk_radius));
		(void)target;
		axis = normalized(add(scale(v3(0.0f, 1.0f, 0.0f), cosf(tip)), scale(out, sinf(tip))));
	}
	first = normalized(cross(axis, fabsf(axis.x) < 0.9f ? v3(1.0f, 0.0f, 0.0f) : v3(0.0f, 0.0f, 1.0f)));
	second = cross(axis, first);
	plant->mesh.plant_along = 0.0f;
	plant->mesh.plant_random = hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 23u);
	plant->mesh.plant_extra = 0.0f;
	{
		float u;
		float v;

		place_round(place, 0.0f, 0.0f, &u, &v);
		centre = add_vertex(&plant->mesh, top, axis, first, second, u, v);
	}
	for (int k = 0; k <= PELTATE_SEGMENTS; k++)
	{
		float angle = 2.0f * PI_F * (float)k / (float)PELTATE_SEGMENTS;
		vec3 way = add(scale(first, cosf(angle)), scale(second, sinf(angle)));
		// (its rim a little wavy: up and down round it)
		float wave = depth * 0.25f * sinf(angle * 5.0f + (float)plant->mesh.vertex_count);
		float slope = 2.0f * depth / fmaxf(radius, 0.001f);
		float u;
		float v;

		plant->mesh.plant_along = 0.5f;
		place_round(place, cosf(angle) * 0.5f, sinf(angle) * 0.5f, &u, &v);
		middle[k] = add_vertex(&plant->mesh, add(top, add(scale(way, radius * 0.5f), scale(axis, depth * 0.25f))),
			normalized(add(axis, scale(way, -slope * 0.5f))), first, second, u, v);
		plant->mesh.plant_along = 1.0f;
		place_round(place, cosf(angle) * cover, sinf(angle) * cover, &u, &v);
		rim[k] = add_vertex(&plant->mesh, add(top, add(scale(way, radius * cover), scale(axis, depth + wave))),
			normalized(add(axis, scale(way, -slope))), first, second, u, v);
	}
	for (int k = 0; k < PELTATE_SEGMENTS; k++)
	{
		add_triangle(&plant->mesh, MATERIAL_FOLIAGE, centre, middle[k], middle[k + 1]);
		add_triangle(&plant->mesh, MATERIAL_FOLIAGE, middle[k], rim[k], rim[k + 1]);
		add_triangle(&plant->mesh, MATERIAL_FOLIAGE, middle[k], rim[k + 1], middle[k + 1]);
	}
}

// A leaf round the foot: up its stalk, then out along a bent strip
static void herb_leaf(plant_t *plant, const plant_herb_t *herb, float azimuth, float outer)
{
	const cell_place_t *place = &plant->leaves[random_index(plant->leaf_count)];
	vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
	vec3 across = v3(-out.z, 0.0f, out.x);
	float layers = fminf(fmaxf(herb->leaf_layers, 0.0f), 1.0f);
	float size = plant->leaf_size * (1.0f + fminf(fmaxf(herb->leaf_spread, 0.0f), 1.0f) * random_between(-0.5f, 0.5f))
		* (1.0f - 0.45f * layers * (1.0f - outer));
	float rise = fminf(fmaxf(herb->leaf_rise + random_between(-herb->leaf_rise_spread, herb->leaf_rise_spread)
		+ 25.0f * layers * (1.0f - outer), 0.0f), 89.0f) * PI_F / 180.0f;
	float arch = fmaxf(herb->leaf_arch, 0.0f) * 0.45f * (0.7f + 0.6f * outer) * random_between(0.85f, 1.15f);
	vec3 point = v3(random_between(-0.01f, 0.01f) * plant->leaf_size, 0.01f, random_between(-0.01f, 0.01f) * plant->leaf_size);
	vec3 heading = normalized(add(scale(out, cosf(rise)), v3(0.0f, sinf(rise), 0.0f)));
	vec3 points[9];
	bool cupped = herb->leaf_cup > 0.0f || herb->leaf_ruffle > 0.0f;
	bool flat = false;
	int count = cupped ? 9 : 6;

	if (herb->leaf_peltate)
	{
		herb_peltate_leaf(plant, herb, out, size);
		return;
	}
	// (lying flat: level, on a layer of its own, lit straight from above)
	if (rise < 3.0f * PI_F / 180.0f && arch <= 0.0f)
	{
		rise = 0.0f;
		heading = out;
		point.y = flat_leaf_lift(plant);
		flat = true;
	}
	// (round a head: out of its foot, under it, cupping it)
	if (herb->ball > 0.0f)
	{
		point = add(point, scale(out, herb->ball * 0.5f * 0.25f * random_between(0.85f, 1.1f)));
	}

	// Its stalk first (as long as the leaf is big)
	if (herb->petiole > 0.0f)
	{
		float petiole_rise = fminf(fmaxf(herb->petiole_rise + random_between(-8.0f, 8.0f), 0.0f), 89.0f) * PI_F / 180.0f;
		vec3 direction = normalized(add(scale(out, cosf(petiole_rise)), v3(0.0f, sinf(petiole_rise), 0.0f)));
		float length = herb->petiole * size / fmaxf(plant->leaf_size, 0.001f);
		float radius = herb->petiole_thickness > 0.0f ? herb->petiole_thickness * size / fmaxf(plant->leaf_size, 0.001f) : 0.008f * size;

		point = add_petiole(plant, point, direction, length, fmaxf(0.001f, radius));
	}
	across = herb_leaf_across(herb, heading, across);
	for (int k = 0; k < count; k++)
	{
		points[k] = point;
		point = add(point, scale(heading, size / (float)(count - 1)));
		heading = normalized(add(heading, v3(0.0f, -arch * 5.0f / (float)(count - 1), 0.0f)));
	}
	if (herb->stems_down > 0.0f)
	{
		vec3 middle = scale(add(points[(count - 1) / 2], points[count / 2]), 0.5f);

		add_water_stem(plant, sub(middle, v3(0.0f, 0.004f, 0.0f)), herb->stems_down, 0.0025f * size / fmaxf(plant->leaf_size, 0.001f) + 0.001f);
	}
	// (round a head: kept outside it, hugging it, as far out as each is up
	// it, flaring out over it)
	if (herb->ball > 0.0f)
	{
		float wide = herb->ball * 0.5f * 1.06f;
		float high = herb->ball * 0.5f * 0.88f * 1.06f;
		float middle = herb->ball * 0.5f * 0.88f * 1.15f;

		for (int k = 0; k < count; k++)
		{
			float up = (points[k].y - middle) / high;
			float flat = sqrtf(points[k].x * points[k].x + points[k].z * points[k].z);

			if (fabsf(up) < 1.0f)
			{
				float reach = wide * sqrtf(1.0f - up * up);

				if (flat < reach)
				{
					vec3 way = flat > 1e-5f ? v3(points[k].x / flat, 0.0f, points[k].z / flat) : out;

					points[k] = v3(way.x * reach, points[k].y, way.z * reach);
				}
			}
		}
	}
	if (cupped)
	{
		add_cupped_leaf(&plant->mesh, points, count, across, size * place->aspect,
			flat ? v3(0.0f, 1.0f, 0.0f) : low_normal(add(out, v3(0.0f, 0.3f, 0.0f))), place, herb->leaf_cup, herb->leaf_ruffle);
		return;
	}
	add_folded_strip(&plant->mesh, points, 6, across, size * place->aspect, flat ? v3(0.0f, 1.0f, 0.0f) : low_normal(add(out, v3(0.0f, 0.3f, 0.0f))), place,
		fmaxf(herb->leaf_fold, 0.0f));
}

#define HEAD_SEGMENTS 24

// A point of a picture laid round a middle: its cell's middle, out to its
// edges at radius 1
static void place_round(const cell_place_t *place, float x, float y, float *u_out, float *v_out)
{
	*u_out = (place->uv[0] + place->uv[2]) * 0.5f + x * (place->uv[2] - place->uv[0]) * 0.5f;
	*v_out = (place->uv[1] + place->uv[3]) * 0.5f + y * (place->uv[3] - place->uv[1]) * 0.5f;
}

// A flat flower on its stalk's top: the flower from above on a disc (its
// middle up a little, its rim down), and, a cup, a cap of a sphere under
// it with the flower from below (the stalk into its foot)
// A disc's axis: tilted at random between the least and the most, round at
// random, or (head_light) towards the light give or take its spread
static vec3 herb_head_axis(const plant_herb_t *herb)
{
	float most = fminf(fmaxf(herb->head_tilt, 0.0f), 85.0f);
	float tilt = random_between(fminf(fmaxf(herb->head_tilt_minimum, 0.0f), most), most) * PI_F / 180.0f;
	float turn;

	if (herb->head_light > 0.0f)
	{
		vec3 light = herb_light(herb);

		turn = atan2f(light.z, light.x);
	}
	else
	{
		turn = random_between(0.0f, 2.0f * PI_F);
	}
	return normalized(v3(cosf(turn) * sinf(tilt), cosf(tilt), sinf(turn) * sinf(tilt)));
}

static void facing_triangle(mesh_t *mesh, int material, uint32_t a, uint32_t b, uint32_t c, vec3 facing);

// The heads made as a bell, which face on as their stalk goes
static bool head_faces_on(const plant_herb_t *herb)
{
	return herb->head_shape == PLANT_HEAD_BELL || herb->head_shape == PLANT_HEAD_BALL || herb->head_shape == PLANT_HEAD_GOBLET;
}

#define BELL_ROWS 2
#define BELL_SIDES 12

// A bell flower on the stalk's top (a henbane's, a bellflower's): from a
// narrow throat its wall rising, widening, flaring out at its rim; the
// picture inside it (its middle the throat, its rim the picture's edge),
// the one from below outside it, a hair out
static void add_flower_bell(plant_t *plant, const plant_herb_t *herb, const cell_place_t *place, const cell_place_t *under, vec3 top, float size,
	vec3 axis)
{
	vec3 first = normalized(cross(axis, fabsf(axis.x) < 0.9f ? v3(1.0f, 0.0f, 0.0f) : v3(0.0f, 0.0f, 1.0f)));
	vec3 second = cross(axis, first);
	float radius = size * 0.5f;
	float depth = radius * (herb->cup_depth > 0.0f ? fminf(herb->cup_depth, 2.5f) : 1.0f);
	float throat = 0.16f;
	bool goblet = herb->head_shape == PLANT_HEAD_GOBLET;
	// (its rim round the picture's circle, not inside it: the petals' tips
	// not cut off by the polygon's edges)
	float cover = 1.0f / cosf(PI_F / (float)BELL_SIDES);
	uint32_t inside[BELL_ROWS + 1][BELL_SIDES + 1];
	uint32_t outside[BELL_ROWS + 1][BELL_SIDES + 1];
	uint32_t inside_middle;
	uint32_t outside_foot;
	float u;
	float v;

	// (it sways with the stalk it is on: its number the stalk's, the
	// caller's; not shaking on its own as a leaf at a card's tip, the
	// stalk under it does not: plant_vertex.glsl's along)
	plant->mesh.plant_along = 0.0f;
	plant->mesh.plant_extra = 0.0f;
	place_round(place, 0.0f, 0.0f, &u, &v);
	inside_middle = add_vertex(&plant->mesh, add(top, scale(axis, depth * 0.02f)), axis, first, second, u, v);
	place_round(under, 0.0f, 0.0f, &u, &v);
	// (few corners, flat sides: farther out, not to show through the inside)
	outside_foot = add_vertex(&plant->mesh, add(top, scale(axis, plant->fruit_level >= 2 ? -0.08f * radius : 0.0f)), scale(axis, -1.0f), first, second, u, v);
	for (int r = 0; r <= BELL_ROWS; r++)
	{
		// (out along the picture: its throat, then the wall up to the rim)
		float share = (throat + (1.0f - throat) * (float)r / (float)BELL_ROWS) * (r == BELL_ROWS ? cover : 1.0f);
		float up = (float)r / (float)BELL_ROWS;
		// (the wall: rising steeply, then widening, flaring at the rim)
		float out_reach = radius * (throat + (1.0f - throat) * powf(up, 1.7f)) * (r == BELL_ROWS ? cover : 1.0f);
		float height = depth * sinf(up * PI_F * 0.5f) * (1.0f - 0.12f * powf(up, 6.0f));
		float out_slope = radius * (1.0f - throat) * 1.7f * powf(fmaxf(up, 0.01f), 0.7f);
		float height_slope = depth * PI_F * 0.5f * cosf(up * PI_F * 0.5f);

		if (goblet)
		{
			// (round out of its foot, then up, a little in at its rim)
			out_reach = radius * (throat + (0.86f - throat) * sinf(fminf(up * 1.35f, 1.0f) * PI_F * 0.5f)) * (r == BELL_ROWS ? cover : 1.0f);
			height = depth * powf(up, 1.15f);
			out_slope = radius * (r == BELL_ROWS ? 0.05f : 0.8f);
			height_slope = depth;
		}

		for (int k = 0; k <= BELL_SIDES; k++)
		{
			// (from the second level of detail on its rim is a square, the
			// whole picture on it)
			bool square = plant->fruit_level >= 2 && r == BELL_ROWS;
			float angle = 2.0f * PI_F * (float)k / (float)BELL_SIDES + (square ? 0.25f * PI_F : 0.0f);
			float wider = square ? 1.4142f / cover : 1.0f;
			vec3 out = add(scale(first, cosf(angle)), scale(second, sinf(angle)));
			// (the wall's normal, in: up out of the bell; out: away from it)
			vec3 in_normal = normalized(add(scale(out, -height_slope), scale(axis, out_slope)));
			vec3 point = add(top, add(scale(out, out_reach * wider), scale(axis, height)));

			place_round(place, cosf(angle) * share * wider, sinf(angle) * share * wider, &u, &v);
			inside[r][k] = add_vertex(&plant->mesh, point, in_normal, first, second, u, v);
			// (from outside its left is the other side: mirrored)
			place_round(under, cosf(angle) * share * wider, -sinf(angle) * share * wider, &u, &v);
			outside[r][k] = add_vertex(&plant->mesh, add(point, plant->fruit_level >= 2 ? scale(axis, -0.1f * radius) : scale(in_normal, -radius * 0.02f)), scale(in_normal, -1.0f), first, second, u, v);
		}
	}
	// (at a level of detail: without its throat, then four sides alone)
	if (plant->fruit_level > 0)
	{
		int step = plant->fruit_level >= 2 ? BELL_SIDES / 4 : 1;
		int low = plant->fruit_level >= 2 ? BELL_ROWS : 1;

		for (int k = 0; k < BELL_SIDES; k += step)
		{
			float round = 2.0f * PI_F * ((float)k + 0.5f * (float)step) / (float)BELL_SIDES + (plant->fruit_level >= 2 ? 0.25f * PI_F : 0.0f);
			vec3 out = add(scale(first, cosf(round)), scale(second, sinf(round)));

			facing_triangle(&plant->mesh, MATERIAL_FOLIAGE, inside_middle, inside[low][k], inside[low][k + step], axis);
			if (low < BELL_ROWS)
			{
				facing_triangle(&plant->mesh, MATERIAL_FOLIAGE, inside[low][k], inside[low][k + step], inside[BELL_ROWS][k + step], add(axis, scale(out, -0.5f)));
				facing_triangle(&plant->mesh, MATERIAL_FOLIAGE, inside[low][k], inside[BELL_ROWS][k + step], inside[BELL_ROWS][k], add(axis, scale(out, -0.5f)));
			}
			// (its outside: gone at the last)
			if (plant->fruit_level < 3)
			{
				facing_triangle(&plant->mesh, MATERIAL_FRUIT, outside_foot, outside[low][k], outside[low][k + step], add(scale(axis, -1.0f), out));
			}
			if (low < BELL_ROWS)
			{
				facing_triangle(&plant->mesh, MATERIAL_FRUIT, outside[low][k], outside[low][k + step], outside[BELL_ROWS][k + step], add(scale(axis, -0.3f), out));
				facing_triangle(&plant->mesh, MATERIAL_FRUIT, outside[low][k], outside[BELL_ROWS][k + step], outside[BELL_ROWS][k], add(scale(axis, -0.3f), out));
			}
		}
		return;
	}
	for (int k = 0; k < BELL_SIDES; k++)
	{
		vec3 out = add(scale(first, cosf(2.0f * PI_F * ((float)k + 0.5f) / (float)BELL_SIDES)), scale(second, sinf(2.0f * PI_F * ((float)k + 0.5f) / (float)BELL_SIDES)));

		facing_triangle(&plant->mesh, MATERIAL_FOLIAGE, inside_middle, inside[0][k], inside[0][k + 1], axis);
		facing_triangle(&plant->mesh, MATERIAL_FRUIT, outside_foot, outside[0][k], outside[0][k + 1], add(scale(axis, -1.0f), out));
		for (int r = 0; r < BELL_ROWS; r++)
		{
			vec3 in_way = add(axis, scale(out, -0.5f));
			vec3 out_way = add(scale(axis, -0.3f), out);

			facing_triangle(&plant->mesh, MATERIAL_FOLIAGE, inside[r][k], inside[r][k + 1], inside[r + 1][k + 1], in_way);
			facing_triangle(&plant->mesh, MATERIAL_FOLIAGE, inside[r][k], inside[r + 1][k + 1], inside[r + 1][k], in_way);
			facing_triangle(&plant->mesh, MATERIAL_FRUIT, outside[r][k], outside[r][k + 1], outside[r + 1][k + 1], out_way);
			facing_triangle(&plant->mesh, MATERIAL_FRUIT, outside[r][k], outside[r + 1][k + 1], outside[r + 1][k], out_way);
		}
	}
}

#define FLOWER_BALL_ROWS 5
#define FLOWER_BALL_SIDES 10

// A ball of florets on the stalk's top (a clover's head): a little
// flattened, sitting on the stalk; the picture round it, its middle the
// ball's top, out to its edge at the ball's foot (the florets seen from
// above, pointing out all round)
static void add_flower_ball(plant_t *plant, const cell_place_t *place, vec3 top, float size, vec3 axis)
{
	vec3 first = normalized(cross(axis, fabsf(axis.x) < 0.9f ? v3(1.0f, 0.0f, 0.0f) : v3(0.0f, 0.0f, 1.0f)));
	vec3 second = cross(axis, first);
	float radius = size * 0.5f * (plant->fruit_level >= 2 ? 1.12f : 1.0f);
	vec3 middle = add(top, scale(axis, radius * 0.75f));
	uint32_t rows[FLOWER_BALL_ROWS + 1][FLOWER_BALL_SIDES + 1];
	uint32_t pole;
	float u;
	float v;

	plant->mesh.plant_along = 0.0f;
	plant->mesh.plant_extra = 0.0f;
	place_round(place, 0.0f, 0.0f, &u, &v);
	pole = add_vertex(&plant->mesh, add(middle, scale(axis, radius * 0.9f)), axis, first, second, u, v);
	for (int r = 0; r <= FLOWER_BALL_ROWS; r++)
	{
		// (down from the top: the last row a little short of the foot,
		// over the stalk)
		float polar = PI_F * 0.92f * (float)(r + 1) / (float)(FLOWER_BALL_ROWS + 1);
		float share = polar / PI_F;

		for (int k = 0; k <= FLOWER_BALL_SIDES; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)FLOWER_BALL_SIDES;
			vec3 out = add(scale(first, cosf(angle)), scale(second, sinf(angle)));
			// (lit as a fluffy ball, not a hard one: its normals mostly up,
			// a little out; a hard ball's turned from the sun round its
			// waist, past what the sky and the ground's bounce lit: a dark
			// band all round it)
			vec3 normal = normalized(add(scale(add(scale(out, sinf(polar)), scale(axis, cosf(polar))), 0.45f), axis));
			vec3 point = add(middle, add(scale(out, sinf(polar) * radius), scale(axis, cosf(polar) * radius * 0.9f)));

			// (its tangents its own: the picture's ways laid onto the ball
			// there; the ball's own first and second do not lie on it
			// round its sides, and its normal map lit a dark band there)
			vec3 along_u = sub(first, scale(normal, dot(first, normal)));
			vec3 along_v;

			along_u = dot(along_u, along_u) > 1e-4f ? normalized(along_u) : normalized(sub(second, scale(normal, dot(second, normal))));
			along_v = normalized(cross(normal, along_u));
			if (dot(along_v, second) < 0.0f)
			{
				along_v = scale(along_v, -1.0f);
			}
			place_round(place, cosf(angle) * share, sinf(angle) * share, &u, &v);
			rows[r][k] = add_vertex(&plant->mesh, point, normal, along_u, along_v, u, v);
		}
	}
	if (plant->fruit_level > 0)
	{
		// (at a level of detail: five sides and three rows, then four and
		// two)
		int side_count = plant->fruit_level >= 2 ? 4 : 5;
		int kept_rows[3] = { plant->fruit_level >= 2 ? 2 : 1, plant->fruit_level >= 2 ? FLOWER_BALL_ROWS : 3, FLOWER_BALL_ROWS };
		int row_count = plant->fruit_level >= 2 ? 2 : 3;

		for (int n = 0; n < side_count; n++)
		{
			int k = (int)lroundf((float)(n * FLOWER_BALL_SIDES) / (float)side_count);
			int next = (int)lroundf((float)((n + 1) * FLOWER_BALL_SIDES) / (float)side_count);
			float round = PI_F * (float)(k + next) / (float)FLOWER_BALL_SIDES;
			vec3 out = add(scale(first, cosf(round)), scale(second, sinf(round)));

			facing_triangle(&plant->mesh, MATERIAL_FRUIT, pole, rows[kept_rows[0]][k], rows[kept_rows[0]][next], axis);
			for (int r = 0; r + 1 < row_count; r++)
			{
				const uint32_t *upper = rows[kept_rows[r]];
				const uint32_t *lower = rows[kept_rows[r + 1]];

				facing_triangle(&plant->mesh, MATERIAL_FRUIT, upper[k], upper[next], lower[next], out);
				facing_triangle(&plant->mesh, MATERIAL_FRUIT, upper[k], lower[next], lower[k], out);
			}
		}
		return;
	}
	for (int k = 0; k < FLOWER_BALL_SIDES; k++)
	{
		facing_triangle(&plant->mesh, MATERIAL_FRUIT, pole, rows[0][k], rows[0][k + 1], axis);
		for (int r = 0; r < FLOWER_BALL_ROWS; r++)
		{
			vec3 out = add(scale(first, cosf(2.0f * PI_F * ((float)k + 0.5f) / (float)FLOWER_BALL_SIDES)), scale(second, sinf(2.0f * PI_F * ((float)k + 0.5f) / (float)FLOWER_BALL_SIDES)));

			facing_triangle(&plant->mesh, MATERIAL_FRUIT, rows[r][k], rows[r][k + 1], rows[r + 1][k + 1], out);
			facing_triangle(&plant->mesh, MATERIAL_FRUIT, rows[r][k], rows[r + 1][k + 1], rows[r + 1][k], out);
		}
	}
}

static void add_flower_disc(plant_t *plant, const plant_herb_t *herb, vec3 top, float size, int head, const vec3 *axis_given)
{
	const cell_place_t *place = &plant->heads[head];
	bool cup = herb->head_shape == PLANT_HEAD_CUP;
	// Under it: its own picture from below, else the leaves' green middle
	const cell_place_t *under = plant->head_has_under[head] ? &plant->heads_under[head] : (plant->leaf_count > 0 ? &plant->leaves[0] : place);
	// (the cup is the middle of the flower from below: as far out on its
	// picture as it is of the disc)
	float under_scale = plant->head_has_under[head] ? fminf(fmaxf(herb->cup_size, 0.05f), 1.0f) : 0.15f;
	vec3 axis = axis_given != NULL ? *axis_given : herb_head_axis(herb);
	vec3 first = normalized(cross(axis, fabsf(axis.x) < 0.9f ? v3(1.0f, 0.0f, 0.0f) : v3(0.0f, 0.0f, 1.0f)));
	vec3 second = cross(axis, first);
	float radius = size * 0.5f;

	if (herb->head_shape == PLANT_HEAD_BELL || herb->head_shape == PLANT_HEAD_GOBLET)
	{
		add_flower_bell(plant, herb, place, plant->head_has_under[head] ? &plant->heads_under[head] : under, top, size, axis);
		return;
	}
	if (herb->head_shape == PLANT_HEAD_BALL)
	{
		add_flower_ball(plant, place, top, size, axis);
		return;
	}
	float cup_radius = radius * fminf(fmaxf(herb->cup_size, 0.05f), 1.0f);
	float depth = cup_radius * fminf(fmaxf(herb->cup_depth, 0.05f), 2.0f);
	// (the sphere the cup is of: its radius, how far round from its foot)
	float sphere = (cup_radius * cup_radius + depth * depth) / (2.0f * depth);
	float reach = asinf(fminf(cup_radius / sphere, 1.0f));
	// The disc's top: its height over its plane out along it (0 its middle,
	// 1 its rim), its rim a little down and its middle up as much as it is
	// domed (below 0: hollow, its middle under its rim)
	float dome = radius * (0.16f + 0.3f * fminf(fmaxf(herb->disc_curve, -1.0f), 1.0f));
	float rim_height = -radius * 0.08f;
	// (its ring between them where the cup meets it)
	float ring = cup ? fminf(fmaxf(herb->cup_size, 0.2f), 0.8f) : 0.5f;
	float ring_height = rim_height + dome * (1.0f - ring * ring);
	float centre_height = rim_height + dome;
	// Its plane: the cup's rim just under its top there; or, a disc alone,
	// its middle over the stalk's top
	vec3 disc = cup ? add(top, scale(axis, depth - ring_height + radius * 0.01f))
		: add(top, scale(axis, fmaxf(size * 0.03f, radius * 0.02f - centre_height)));
	// (its rim round the picture's circle, not inside it: a polygon's edges
	// between its corners cut in by this much, and with them the petals'
	// tips)
	// (at a level of detail: half the corners and no ring, then a square,
	// the whole picture on it)
	bool square = plant->fruit_level >= 2;
	int step = plant->fruit_level == 0 ? 1 : (square ? HEAD_SEGMENTS / 4 : 2);
	float cover = square ? 1.4142f : 1.0f / cosf(PI_F * (float)step / (float)HEAD_SEGMENTS);
	uint32_t centre;
	uint32_t rim[HEAD_SEGMENTS + 1];
	uint32_t middle[HEAD_SEGMENTS + 1];

	reach = depth > sphere ? PI_F - reach : reach;
	// (it sways with the stalk it is on: its number the stalk's, the
	// caller's; not shaking on its own as a leaf at a card's tip, the
	// stalk under it does not: plant_vertex.glsl's along)
	plant->mesh.plant_along = 0.0f;
	plant->mesh.plant_extra = 0.0f;
	// The disc: its middle, a ring halfway, its rim (cut out: the petals)
	{
		float u;
		float v;

		place_round(place, 0.0f, 0.0f, &u, &v);
		centre = add_vertex(&plant->mesh, add(disc, scale(axis, centre_height)), axis, first, second, u, v);
	}
	for (int k = 0; k <= HEAD_SEGMENTS; k++)
	{
		float angle = 2.0f * PI_F * (float)k / (float)HEAD_SEGMENTS;
		vec3 out = add(scale(first, cosf(angle)), scale(second, sinf(angle)));
		// (its slope there: out from a dome, in to a hollow's middle)
		float slope = 1.6f * dome / fmaxf(radius, 0.0001f);
		float u;
		float v;

		place_round(place, cosf(angle) * ring, sinf(angle) * ring, &u, &v);
		middle[k] = add_vertex(&plant->mesh, add(disc, add(scale(out, radius * ring), scale(axis, ring_height))),
			normalized(add(axis, scale(out, slope * ring))), first, second, u, v);
		if (square)
		{
			angle += 0.25f * PI_F;
			out = add(scale(first, cosf(angle)), scale(second, sinf(angle)));
		}
		place_round(place, cosf(angle) * cover, sinf(angle) * cover, &u, &v);
		rim[k] = add_vertex(&plant->mesh, add(disc, add(scale(out, radius * cover), scale(axis, rim_height))),
			normalized(add(axis, scale(out, slope))), first, second, u, v);
	}
	for (int k = 0; k < HEAD_SEGMENTS; k += step)
	{
		if (plant->fruit_level > 0)
		{
			add_triangle(&plant->mesh, MATERIAL_FOLIAGE, centre, rim[k], rim[k + step]);
			continue;
		}
		add_triangle(&plant->mesh, MATERIAL_FOLIAGE, centre, middle[k], middle[k + 1]);
		add_triangle(&plant->mesh, MATERIAL_FOLIAGE, middle[k], rim[k], rim[k + 1]);
		add_triangle(&plant->mesh, MATERIAL_FOLIAGE, middle[k], rim[k + 1], middle[k + 1]);
	}
	if (!cup)
	{
		return;
	}
	// The cup: from its foot (the stalk's top) round to the disc, the
	// flower from below on it as seen from below
	{
		vec3 sphere_middle = add(top, scale(axis, sphere));
		// (at a level of detail the disc goes straight from its middle to
		// its rim, lower than its dome: the cup as much lower under it)
		float lower = plant->fruit_level > 0 ? fmaxf(dome, 0.0f) * ring * (1.0f - ring) + radius * 0.03f : 0.0f;
		// (gone at the last level, a deep one, a burdock's, kept: it is what
		// one sees of the flower)
		bool cup_kept = plant->fruit_level < 3 || (cup_radius > radius * 0.6f && depth > cup_radius * 0.5f);
		uint32_t rows[3][HEAD_SEGMENTS + 1];
		uint32_t foot;
		float u;
		float v;

		place_round(under, 0.0f, 0.0f, &u, &v);
		foot = add_vertex(&plant->mesh, top, scale(axis, -1.0f), first, second, u, v);
		for (int r = 0; r < 3; r++)
		{
			float round_angle = reach * (float)(r + 1) / 3.0f;

			for (int k = 0; k <= HEAD_SEGMENTS; k++)
			{
				float angle = 2.0f * PI_F * (float)k / (float)HEAD_SEGMENTS;
				vec3 out = add(scale(first, cosf(angle)), scale(second, sinf(angle)));
				vec3 normal = add(scale(axis, -cosf(round_angle)), scale(out, sinf(round_angle)));
				vec3 point = add(add(sphere_middle, scale(normal, sphere)), scale(axis, -lower * (float)(r + 1) / 3.0f));
				float across = sphere * sinf(round_angle) / cup_radius * under_scale;

				// (from below its left is the other side: mirrored)
				place_round(under, cosf(angle) * across, -sinf(angle) * across, &u, &v);
				rows[r][k] = add_vertex(&plant->mesh, point, normal, first, second, u, v);
			}
		}
		// (at a level of detail: six sides and two rows, then four sides,
		// one row; gone at the last)
		if (plant->fruit_level > 0)
		{
			int cup_step = plant->fruit_level >= 2 ? HEAD_SEGMENTS / 4 : HEAD_SEGMENTS / 6;
			int low = plant->fruit_level >= 2 ? 2 : 1;

			for (int k = 0; k < HEAD_SEGMENTS && cup_kept; k += cup_step)
			{
				add_triangle(&plant->mesh, MATERIAL_FRUIT, foot, rows[low][k + cup_step], rows[low][k]);
				if (low < 2)
				{
					add_triangle(&plant->mesh, MATERIAL_FRUIT, rows[low][k], rows[low][k + cup_step], rows[2][k + cup_step]);
					add_triangle(&plant->mesh, MATERIAL_FRUIT, rows[low][k], rows[2][k + cup_step], rows[2][k]);
				}
			}
			return;
		}
		for (int k = 0; k < HEAD_SEGMENTS; k++)
		{
			add_triangle(&plant->mesh, MATERIAL_FRUIT, foot, rows[0][k + 1], rows[0][k]);
			for (int r = 0; r + 1 < 3; r++)
			{
				add_triangle(&plant->mesh, MATERIAL_FRUIT, rows[r][k], rows[r][k + 1], rows[r + 1][k + 1]);
				add_triangle(&plant->mesh, MATERIAL_FRUIT, rows[r][k], rows[r + 1][k + 1], rows[r + 1][k]);
			}
		}
	}
}

// A leaf up a stalk, at a point of it: out (on its own stalk), along a
// bent strip; low: 1 the lowest of them .. 0 the topmost (they droop more
// the lower they are)
static void stalk_leaf(plant_t *plant, const plant_herb_t *herb, vec3 at, float azimuth, float size, float low)
{
	const cell_place_t *place = &plant->leaves[random_index(plant->leaf_count)];
	vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
	vec3 across = v3(-out.z, 0.0f, out.x);
	float droop = fminf(fmaxf(herb->stalk_leaf_droop, 0.0f), 120.0f) * fminf(fmaxf(low, 0.0f), 1.0f);
	float spread = fminf(fmaxf(herb->stalk_leaf_spread, 0.0f), 1.0f);
	float flop = fminf(fmaxf(herb->stalk_leaf_flop, 0.0f), 1.0f);
	float rise = fminf(fmaxf((herb->stalk_leaf_rise > 0.0f ? herb->stalk_leaf_rise : 30.0f) - droop + random_between(-8.0f, 8.0f)
		+ spread * random_between(-20.0f, 20.0f), -80.0f), 89.0f) * PI_F / 180.0f;
	float arch = fmaxf(herb->stalk_leaf_arch, 0.0f) * 0.45f * random_between(0.85f, 1.15f) * (1.0f + spread * random_between(-0.5f, 0.5f));
	vec3 heading = normalized(add(scale(out, cosf(rise)), v3(0.0f, sinf(rise), 0.0f)));
	vec3 point = at;
	// (finer where it flops over: it bends hard near its tip)
	int count = flop > 0.0f ? 33 : 6;
	vec3 points[33];

	size *= 1.0f + spread * random_between(-0.33f, 0.33f);
	if (herb->stalk_petiole > 0.0f)
	{
		float petiole_rise = fminf(fmaxf((herb->stalk_petiole_rise > 0.0f ? herb->stalk_petiole_rise : 37.0f) - droop * 0.5f
			+ random_between(-6.0f, 6.0f), -60.0f), 89.0f) * PI_F / 180.0f;
		vec3 direction = normalized(add(scale(out, cosf(petiole_rise)), v3(0.0f, sinf(petiole_rise), 0.0f)));
		float radius = herb->stalk_petiole_thickness > 0.0f ? herb->stalk_petiole_thickness * size / fmaxf(plant->leaf_size, 0.001f)
			: 0.006f * size;

		point = add_petiole(plant, point, direction, herb->stalk_petiole * size / fmaxf(plant->leaf_size, 0.001f), fmaxf(0.001f, radius));
	}
	across = herb_leaf_across(herb, heading, across);
	for (int k = 0; k < count; k++)
	{
		// (flopping: little arch near its foot, the most near its tip; as
		// much in all as even, at the 5 steps of before. Its heading then
		// an angle in the upright plane through it, turned down by each
		// step's bend: on past straight down, curling back under)
		float share = (float)k / (float)(count - 1);
		float bend = arch * 5.0f / (float)(count - 1) * ((1.0f - flop) + flop * 2.5f * share * sqrtf(share));

		points[k] = point;
		point = add(point, scale(heading, size / (float)(count - 1)));
		if (flop > 0.0f)
		{
			rise -= bend;
			heading = normalized(add(scale(out, cosf(rise)), v3(0.0f, sinf(rise), 0.0f)));
		}
		else
		{
			heading = normalized(add(heading, v3(0.0f, -bend, 0.0f)));
		}
	}
	add_folded_strip(&plant->mesh, points, count, across, size * place->aspect, low_normal(add(out, v3(0.0f, 0.3f, 0.0f))), place,
		fmaxf(herb->leaf_fold, 0.0f));
}

// A leaf (or a sprig) out of a runner: at a point of it, out from its way
// (heading, level) to a side, rising, along a bent strip
static void runner_leaf(plant_t *plant, const plant_herb_t *herb, vec3 at, vec3 way, float size)
{
	const cell_place_t *place = &plant->leaves[random_index(plant->leaf_count)];
	float turn_most = (herb->runner_leaf_turn > 0.0f ? herb->runner_leaf_turn : 50.0f) * PI_F / 180.0f;
	float turn = random_between(0.3f, 1.0f) * turn_most * (random_unit() < 0.5f ? -1.0f : 1.0f);
	vec3 out = normalized(rotated(normalized(v3(way.x, 0.0f, way.z)), v3(0.0f, 1.0f, 0.0f), turn));
	vec3 across = normalized(v3(-out.z, 0.0f, out.x));
	float rise = fminf(fmaxf((herb->runner_leaf_rise > 0.0f ? herb->runner_leaf_rise : 35.0f) + random_between(-12.0f, 12.0f), 0.0f), 89.0f)
		* PI_F / 180.0f;
	float arch = fmaxf(herb->leaf_arch, 0.0f) * 0.45f * random_between(0.85f, 1.15f);
	vec3 heading = normalized(add(scale(out, cosf(rise)), v3(0.0f, sinf(rise), 0.0f)));
	vec3 point = at;
	vec3 points[6];

	across = herb_leaf_across(herb, heading, across);
	for (int k = 0; k < 6; k++)
	{
		points[k] = point;
		point = add(point, scale(heading, size / 5.0f));
		heading = normalized(add(heading, v3(0.0f, -arch, 0.0f)));
	}
	add_folded_strip(&plant->mesh, points, 6, across, size * place->aspect, low_normal(add(out, v3(0.0f, 0.3f, 0.0f))), place,
		fmaxf(herb->leaf_fold, 0.0f));
}

// A runner: a thin stem winding along the ground from start (its way at
// first: heading), just over it (now and then a little up), its leaves up
// along it; forks of it, shorter, turning off to the sides
static void grow_runner(plant_t *plant, const plant_herb_t *herb, vec3 start, float heading, float length, int forks, float leaves)
{
	branch_t runner;
	float wander = fminf(fmaxf(herb->runner_wander, 0.0f), 1.0f);
	float radius = fmaxf(herb->runner_thickness > 0.0f ? herb->runner_thickness : 0.002f, 0.0005f);
	int pieces = (int)fminf(fmaxf(length / 0.05f, 4.0f), (float)(MAX_POINTS - 1));
	float piece = length / (float)pieces;
	vec3 point = start;
	int count = (int)(leaves + random_unit());

	runner.count = pieces + 1;
	runner.length = length;
	for (int i = 0; i <= pieces; i++)
	{
		float t = (float)i / (float)pieces;
		vec3 way = v3(cosf(heading), 0.0f, sinf(heading));

		runner.points[i] = point;
		runner.directions[i] = way;
		runner.radii[i] = radius * (1.0f - 0.5f * t);
		heading += random_between(-1.0f, 1.0f) * wander * 0.6f;
		point = add(point, scale(way, piece));
		point.y = radius + fmaxf(0.0f, random_between(-0.5f, 1.0f)) * 0.01f * (1.0f - t);
	}
	for (int i = 1; i <= pieces; i++)
	{
		runner.directions[i] = normalized(sub(runner.points[i], runner.points[i - 1]));
	}
	runner.directions[0] = runner.directions[1];
	add_tube(plant, &runner, 4, radius, MATERIAL_BARK);
	// Its leaves, from a little out of its foot to its tip, smaller there
	for (int k = 0; k < count && plant->leaf_count > 0; k++)
	{
		float t = 0.05f + 0.95f * ((float)k + random_unit()) / (float)count;
		int at = (int)(t * (float)pieces + 0.5f);
		float size = plant->leaf_size * (herb->runner_leaf_size > 0.0f ? herb->runner_leaf_size : 1.0f) * random_between(0.8f, 1.15f)
			* (1.0f - 0.45f * t);

		runner_leaf(plant, herb, runner.points[at], runner.directions[at], size);
	}
	// Its forks: off to a side somewhere along it, about as long as is left
	// of it
	for (int f = 0; f < forks; f++)
	{
		float t = random_between(0.25f, 0.7f);
		int at = (int)(t * (float)pieces + 0.5f);
		float side = random_unit() < 0.5f ? -1.0f : 1.0f;
		float way = atan2f(runner.directions[at].z, runner.directions[at].x) + side * random_between(0.4f, 0.9f);
		float rest = length * (1.0f - t) * random_between(0.7f, 1.0f);

		grow_runner(plant, herb, runner.points[at], way, rest, forks - 1 - f > 0 ? 1 : 0, leaves * rest / fmaxf(length, 0.001f));
	}
}

#define BALL_ROWS 9
#define BALL_COLUMNS 7

// A point of the head (an upright ellipsoid round middle, radius wide and
// high): polar angle from its top, round angle, out from it this much more
// than its surface (1: on it); and its normal there
static vec3 ball_point(vec3 middle, float wide, float high, float polar, float round, float out, vec3 *normal_out)
{
	vec3 direction = v3(sinf(polar) * cosf(round), cosf(polar), sinf(polar) * sinf(round));

	if (normal_out != NULL)
	{
		*normal_out = normalized(v3(direction.x / wide, direction.y / high, direction.z / wide));
	}
	return add(middle, v3(direction.x * wide * out, direction.y * high * out, direction.z * wide * out));
}

// One of the head's leaves wrapped round it: its foot low on it, up over it
// to its tip at polar tip (from its top), round from round - half to round
// + half, out over the surface by out (more at its tip by lift: standing off
// it), the picture's foot at its foot. Lit by the head's own normals (a
// ball, not the crown's); still in the wind
static void add_ball_leaf(plant_t *plant, vec3 middle, float wide, float high, float round, float half, float foot, float tip, float out,
	float lift, const cell_place_t *place)
{
	mesh_t *mesh = &plant->mesh;
	uint32_t first_vertex = (uint32_t)mesh->vertex_count;
	float curl = random_between(-0.12f, 0.12f);

	mesh->plant_random = hash_unit((uint32_t)mesh->vertex_count * 2654435761u + 23u);
	mesh->plant_extra = 0.0f;
	mesh->plant_along = 0.0f;
	for (int i = 0; i < BALL_ROWS; i++)
	{
		float s = (float)i / (float)(BALL_ROWS - 1);
		float polar = foot + (tip - foot) * s;
		float v = place->uv[3] + (place->uv[1] - place->uv[3]) * s;
		float off = out + lift * s * s;

		for (int j = 0; j < BALL_COLUMNS; j++)
		{
			float x = (float)j / (float)(BALL_COLUMNS - 1) * 2.0f - 1.0f;
			float u = place->uv[0] + (place->uv[2] - place->uv[0]) * (x + 1.0f) * 0.5f;
			// (its round angle: as wide as the picture, a little skewed
			// round as it goes up; its edges a little off the surface)
			float angle = round + x * half + curl * s;
			float edge = off + 0.03f * x * x * s;
			vec3 normal;
			vec3 point = ball_point(middle, wide, high, polar, angle, edge, &normal);
			vec3 east = v3(-sinf(angle), 0.0f, cosf(angle));
			vec3 down = sub(ball_point(middle, wide, high, polar + 0.05f, angle, edge, NULL), point);
			uint32_t vertex = add_vertex(mesh, point, normal, east, down, u, v);

			if (i > 0 && j > 0)
			{
				add_triangle(mesh, MATERIAL_FOLIAGE, vertex - BALL_COLUMNS - 1, vertex - BALL_COLUMNS, vertex);
				add_triangle(mesh, MATERIAL_FOLIAGE, vertex - BALL_COLUMNS - 1, vertex, vertex - 1);
			}
		}
	}
	strip_one_handed(mesh, first_vertex);
	shade_vertices(mesh, first_vertex, (uint32_t)mesh->vertex_count - first_vertex, random_between(0.9f, 1.1f));
}

// A cabbage's head on its foot: a ball (its core: the middle of a head
// leaf's picture on it, nothing of its rim) and its leaves round it, by the
// golden angle, the inner ones (the first) tight and over its top, the
// outer ones (the last) ending lower, standing off it
static void add_cabbage_head(plant_t *plant, const plant_herb_t *herb)
{
	const cell_place_t *pictures = plant->head_count > 0 ? plant->heads : plant->leaves;
	int picture_count = plant->head_count > 0 ? plant->head_count : plant->leaf_count;
	float wide = herb->ball * 0.5f;
	float high = wide * 0.88f;
	// (on its short stem, a little over the ground, the outer leaves under it)
	vec3 middle = v3(0.0f, high * 1.15f, 0.0f);
	int count = herb->ball_leaves > 0 ? herb->ball_leaves : 10;
	float loose = fminf(fmaxf(herb->ball_loose, 0.0f), 1.0f);
	float turn = random_between(0.0f, 2.0f * PI_F);

	if (picture_count <= 0)
	{
		return;
	}
	// The core
	{
		const cell_place_t *place = &pictures[0];
		int rings = 6;
		int segments = 10;
		uint32_t first_vertex = (uint32_t)plant->mesh.vertex_count;

		plant->mesh.plant_random = hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 31u);
		plant->mesh.plant_extra = 0.0f;
		plant->mesh.plant_along = 0.0f;
		for (int r = 0; r <= rings; r++)
		{
			float polar = PI_F * (float)r / (float)rings;

			for (int k = 0; k <= segments; k++)
			{
				float angle = 2.0f * PI_F * (float)k / (float)segments;
				vec3 normal;
				vec3 point = ball_point(middle, wide, high, polar, angle, 0.97f, &normal);
				float u;
				float v;

				// (a patch of the picture's green beside its midrib, low on
				// it: none of its white, none of its rim)
				place_round(place, 0.4f + 0.12f * sinf(polar) * cosf(angle), 0.1f + 0.2f * cosf(polar), &u, &v);
				add_vertex(&plant->mesh, point, normal, v3(-sinf(angle), 0.0f, cosf(angle)), v3(0.0f, -1.0f, 0.0f), u, v);
				if (r > 0 && k > 0)
				{
					uint32_t vertex = (uint32_t)plant->mesh.vertex_count - 1;

					add_triangle(&plant->mesh, MATERIAL_FOLIAGE, vertex - (uint32_t)segments - 2, vertex, vertex - (uint32_t)segments - 1);
					add_triangle(&plant->mesh, MATERIAL_FOLIAGE, vertex - (uint32_t)segments - 2, vertex - 1, vertex);
				}
			}
		}
		strip_one_handed(&plant->mesh, first_vertex);
	}
	for (int i = 0; i < count; i++)
	{
		float outer = count > 1 ? (float)i / (float)(count - 1) : 1.0f;
		float round = turn + (float)i * GOLDEN_ANGLE_DEGREES * PI_F / 180.0f + random_between(-0.15f, 0.15f);
		float half = random_between(0.75f, 1.0f) * (0.85f + 0.3f * outer);
		float foot = random_between(2.45f, 2.75f);
		float tip = (0.08f + 0.85f * outer * outer) + random_between(-0.08f, 0.12f);
		float out = 1.0f + 0.012f + 0.05f * outer;
		float lift = loose * (0.06f + 0.4f * outer * outer) * random_between(0.7f, 1.2f);

		add_ball_leaf(plant, middle, wide, high, round, half, foot, fmaxf(tip, 0.02f), out, lift, &pictures[random_index(picture_count)]);
	}
}

static void grow_herb_once(plant_t *plant)
{
	const plant_herb_t *herb = &plant->herb;
	int count = herb->leaves > 2 ? herb->leaves + random_index(3) - 1 : herb->leaves;
	int stalk_minimum = herb->stalks_minimum < 0 ? 0 : herb->stalks_minimum;
	int stalk_maximum = herb->stalks_maximum < stalk_minimum ? stalk_minimum : herb->stalks_maximum;
	int stalks = stalk_minimum + random_index(stalk_maximum - stalk_minimum + 1);

	// A water plant's rhizome first: a thick crooked root along the bottom,
	// under the plant's middle, its stems all from it
	if (herb->stems_down > 0.0f)
	{
		float heading = random_between(0.0f, 2.0f * PI_F);
		float length = 0.3f * random_between(0.8f, 1.2f);
		vec3 way = v3(cosf(heading), 0.0f, sinf(heading));
		branch_t rhizome;

		plant->rhizome_from = v3(-way.x * length * 0.6f, -herb->stems_down, -way.z * length * 0.6f);
		plant->rhizome_to = v3(way.x * length * 0.4f, -herb->stems_down + 0.02f, way.z * length * 0.4f);
		trace_branch(&rhizome, plant->rhizome_from, normalized(sub(plant->rhizome_to, plant->rhizome_from)), length, 0.022f, 0.3f, 0.2f, 0.9f, length / 6.0f);
		plant->rhizome_to = rhizome.points[rhizome.count - 1];
		add_tube(plant, &rhizome, 7, 0.022f, MATERIAL_BARK);
	}
	for (int i = 0; i < count && plant->leaf_count > 0; i++)
	{
		float azimuth = (float)i * 2.0f * PI_F / (float)count + random_between(-0.25f, 0.25f);

		herb_leaf(plant, herb, azimuth, random_unit());
	}
	if (herb->ball > 0.0f)
	{
		add_cabbage_head(plant, herb);
	}
	// Its runners along the ground, round its foot
	for (int r = 0; r < herb->runners; r++)
	{
		float azimuth = (float)r * 2.0f * PI_F / (float)herb->runners + random_between(-0.3f, 0.3f);
		float length = fmaxf(herb->runner_length, 0.05f) * random_between(0.8f, 1.2f);
		int forks = herb->runner_forks < 0 ? 0 : (herb->runner_forks > 4 ? 4 : herb->runner_forks);

		// (out of a little patch round its foot, not one point: no star)
		float reach = random_unit() * fmaxf(herb->runner_length, 0.05f) * 0.15f;
		float place = random_between(0.0f, 2.0f * PI_F);

		grow_runner(plant, herb, v3(cosf(place) * reach, 0.0f, sinf(place) * reach), azimuth, length, forks, (float)herb->runner_leaves);
	}
	// (the stalks arching over: their ways out spread round from here)
	float stalks_turn = random_between(0.0f, 2.0f * PI_F);

	for (int s = 0; s < stalks; s++)
	{
		// One out of the very middle; several a little apart round it (as
		// thick as they are, not a fixed few centimeters: a small plant's
		// would stand off to one side of its leaves)
		float apart = stalks > 1 ? fmaxf(herb->stalk_thickness, 0.0005f) * 2.5f : 0.0f;
		vec3 base = v3(random_between(-apart, apart), 0.0f, random_between(-apart, apart));
		vec3 tilt = scale(random_direction(), tanf(fminf(fmaxf(herb->stalk_lean, 0.0f), 80.0f) * PI_F / 180.0f) * random_unit());
		vec3 direction = normalized(add(v3(0.0f, 1.0f, 0.0f), v3(tilt.x, 0.0f, tilt.z)));
		float length = plant->height * fmaxf(herb->stalk_height, 0.05f) * random_between(0.8f, 1.05f);
		// (as crooked as it leans: an upright one straight, its head over
		// its foot)
		branch_t stalk;
		float stalk_random = 0.0f;
		float bend = 0.1f + 0.7f * fminf(fmaxf(herb->stalk_lean, 0.0f) / 20.0f, 1.0f);
		bool disc_head = herb->head_shape != PLANT_HEAD_CROSSED && plant->head_count > 0;
		// Its disc's tilt chosen first where the stalk bends into it or it
		// faces the light (else as it always was: when the disc is made)
		bool axis_first = disc_head && (herb->head_neck > 0.0f || herb->head_light > 0.0f);
		vec3 axis = v3(0.0f, 1.0f, 0.0f);
		vec3 top;
		int heads = herb->heads < 1 ? 1 : herb->heads;
		// Arching over: each its own way out round the plant (spread evenly,
		// a little at random), leaning that way from its foot, bending
		// further over it up the stalk
		float arch = fminf(fmaxf(herb->stalk_arch, 0.0f), 1.0f);
		vec3 arch_out = v3(1.0f, 0.0f, 0.0f);

		if (arch > 0.0f)
		{
			float azimuth = stalks_turn + 2.0f * PI_F * ((float)s + random_between(-0.3f, 0.3f)) / (float)stalks;
			float lean = fminf(fmaxf(herb->stalk_lean, 0.0f), 80.0f) * PI_F / 180.0f * random_between(0.5f, 1.0f);

			arch_out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
			direction = normalized(add(v3(0.0f, cosf(lean), 0.0f), scale(arch_out, sinf(lean))));
			base = add(base, scale(arch_out, apart));
		}

		if (axis_first)
		{
			axis = herb_head_axis(herb);
		}
		if ((disc_head && herb->head_neck > 0.0f) || arch > 0.0f)
		{
			// Its top part bending over into the disc's tilt (finer, to bend
			// smoothly): each piece's heading turned further towards it
			float neck = disc_head ? fminf(herb->head_neck, 0.5f) : 0.0f;
			int start;

			trace_branch(&stalk, base, direction, length, fmaxf(herb->stalk_thickness, 0.0005f), 0.7f, bend * (arch > 0.0f ? 0.4f : 1.0f), 0.4f,
				herb->stalk_wave > 0.0f ? length / 24.0f : length / 20.0f);
			// (arched: each piece turned out further, the more up it, so it
			// curves over smoothly)
			if (arch > 0.0f)
			{
				vec3 before = stalk.points[0];

				for (int i = 1; i < stalk.count; i++)
				{
					float share = (float)i / (float)(stalk.count - 1);
					float over = arch * 1.35f * powf(share, 1.5f);
					vec3 grown = stalk.points[i];
					float piece = sqrtf(dot(sub(grown, before), sub(grown, before)));
					vec3 heading = normalized(add(scale(normalized(sub(grown, before)), cosf(over)), scale(arch_out, sinf(over))));

					before = grown;
					stalk.directions[i] = heading;
					stalk.points[i] = add(stalk.points[i - 1], scale(heading, piece));
				}
			}
			wave_stalk(plant, &stalk, direction, length);
			start = neck > 0.0f ? (int)((float)(stalk.count - 1) * (1.0f - neck)) : stalk.count;
			start = start < 1 ? 1 : start;
			{
				vec3 before = stalk.points[start - 1];

				for (int i = start; i < stalk.count; i++)
				{
					float share = (float)(i - start + 1) / (float)(stalk.count - start);
					float turn = share * share * (3.0f - 2.0f * share);
					vec3 grown = stalk.points[i];
					float piece = sqrtf(dot(sub(grown, before), sub(grown, before)));
					vec3 heading = normalized(add(scale(normalized(sub(grown, before)), 1.0f - turn), scale(axis, turn)));

					before = grown;
					stalk.directions[i] = heading;
					stalk.points[i] = add(stalk.points[i - 1], scale(heading, piece));
				}
			}
			if (!herb->stalk_unseen)
			{
				add_tube(plant, &stalk, 6, fmaxf(herb->stalk_thickness, 0.0005f), MATERIAL_BARK);
			}
			top = stalk.points[stalk.count - 1];
			stalk_random = plant->mesh.plant_random;
		}
		else
		{
			top = add_traced_stalk(plant, base, direction, length, fmaxf(herb->stalk_thickness, 0.0005f), bend, &stalk);
			stalk_random = plant->mesh.plant_random;
		}
		if (herb->stems_down > 0.0f)
		{
			add_water_stem(plant, base, herb->stems_down, fmaxf(herb->stalk_thickness, 0.0005f));
		}

		// Its leaves up it: between from and to, one after the other (round
		// it by the golden angle, or at random), smaller up it
		{
			bool given_range = herb->stalk_leaves_from > 0.0f || herb->stalk_leaves_to > 0.0f;
			float from = given_range ? fminf(fmaxf(herb->stalk_leaves_from, 0.0f), 1.0f) : 0.1f;
			float to = given_range ? fminf(fmaxf(herb->stalk_leaves_to, from), 1.0f) : 0.6f;
			float turn = random_between(0.0f, 2.0f * PI_F);

			for (int k = 0; k < herb->stalk_leaves && plant->leaf_count > 0; k++)
			{
				float share = herb->stalk_leaves > 1 ? (float)k / (float)(herb->stalk_leaves - 1) : 0.5f;
				float t = herb->stalk_leaf_spiral ? from + (to - from) * share + random_between(-0.02f, 0.02f) : random_between(from, to);
				int point = (int)(fminf(fmaxf(t, 0.0f), 1.0f) * (float)(stalk.count - 1) + 0.5f);
				float scatter = fminf(fmaxf(herb->stalk_leaf_scatter, 0.0f), 180.0f) * PI_F / 180.0f;
				// (two rows: each the other side of the stalk from the one
				// under it)
				float step = herb->stalk_leaf_spiral == 2 ? PI_F : GOLDEN_ANGLE_DEGREES * PI_F / 180.0f;
				float azimuth = (herb->stalk_leaf_spiral ? turn + (float)k * step : random_between(0.0f, 2.0f * PI_F))
					+ random_between(-scatter, scatter);
				float up = herb->stalk_leaf_spiral ? share : (t - from) / fmaxf(to - from, 0.01f);
				float size = plant->leaf_size * (herb->stalk_leaf_size > 0.0f ? herb->stalk_leaf_size : 0.55f) * random_between(0.85f, 1.15f)
					* (1.0f - fminf(fmaxf(herb->stalk_leaf_taper, 0.0f), 1.0f) * up);

				if (size > plant->leaf_size * 0.03f && herb->stalk_leaves_along)
				{
					// Laid along it: two crossed, their feet on it, up it as it
					// goes there
					vec3 way = normalized(stalk.directions[point]);
					vec3 flat_out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
					vec3 out = sub(flat_out, scale(way, dot(flat_out, way)));
					const cell_place_t *place = &plant->leaves[random_index(plant->leaf_count)];

					out = dot(out, out) > 1e-6f ? normalized(out) : perpendicular(way);
					// (a strip along its points from there, as long as the
					// picture: bending as it bends)
					{
						vec3 strip[12];
						int count = 1;
						float gone = 0.0f;

						strip[0] = stalk.points[point];
						for (int i = point + 1; i < stalk.count && count < 12; i++)
						{
							vec3 step = sub(stalk.points[i], stalk.points[i - 1]);
							float piece = sqrtf(dot(step, step));

							if (gone + piece >= size)
							{
								strip[count++] = add(stalk.points[i - 1], scale(step, (size - gone) / fmaxf(piece, 1e-6f)));
								break;
							}
							strip[count++] = stalk.points[i];
							gone += piece;
						}
						for (int c = 0; c < 2 && count > 1; c++)
						{
							vec3 across = c == 0 ? out : normalized(cross(way, out));
							vec3 facing = normalized(add(cross(across, way), v3(0.0f, 0.5f, 0.0f)));

							add_strip(&plant->mesh, strip, count, across, size * place->aspect, facing, place);
						}
					}
				}
				else if (size > plant->leaf_size * 0.03f)
				{
					stalk_leaf(plant, herb, stalk.points[point], azimuth, size, 1.0f - up);
					if (herb->stalk_rings > 0.0f)
					{
						add_stalk_ring(plant, &stalk, point, herb->stalk_rings / 1000.0f, stalk_random);
					}
				}
			}
			// Its fruit out of its side (a maize's cobs), where a leaf
			// leaves it: the top one at stalk_fruits_at, each under it a
			// tenth of the stalk lower, the other side; and one on its top
			// (stalk_fruit_top), upright
			for (int f = herb->stalk_fruit_top ? -1 : 0; f < herb->stalk_fruits && plant->fruit_count > 0; f++)
			{
				const cell_place_t *place = &plant->fruits[random_index(plant->fruit_count)];
				bool on_top = f < 0;
				// (in pairs: both of one at one height, opposite, each
				// pair a quarter round from the last)
				int level = herb->stalk_fruit_pairs && f >= 0 ? f / 2 : f;
				float at = on_top ? 1.0f : (herb->stalk_fruits_at > 0.0f ? herb->stalk_fruits_at : 0.55f) - 0.1f * (float)level + random_between(-0.02f, 0.02f);
				int point = (int)(fminf(fmaxf(at, 0.0f), 1.0f) * (float)(stalk.count - 1) + 0.5f);
				float azimuth = turn + (herb->stalk_fruit_pairs && f >= 0 ? (float)(f & 1) * PI_F + (float)level * 0.5f * PI_F : (float)f * PI_F)
					+ random_between(-0.4f, 0.4f);
				float lean = on_top ? random_between(0.0f, 6.0f) * PI_F / 180.0f
					: fminf(fmaxf((herb->stalk_fruit_lean > 0.0f ? herb->stalk_fruit_lean : 25.0f) + random_between(-5.0f, 5.0f), 0.0f), 175.0f) * PI_F / 180.0f;
				vec3 way = stalk.directions[point];
				vec3 out = normalized(sub(v3(cosf(azimuth), 0.0f, sinf(azimuth)), scale(way, dot(v3(cosf(azimuth), 0.0f, sinf(azimuth)), way))));
				vec3 axis = normalized(add(scale(way, cosf(lean)), scale(out, sinf(lean))));
				float size = random_between(0.9f, 1.1f) * (on_top ? 1.0f : 1.0f - 0.15f * (float)f);
				float length = plant->fruit_length * size;
				float width = (plant->fruit_width > 0.0f ? plant->fruit_width : plant->fruit_length * place->aspect) * size;
				vec3 foot = on_top ? stalk.points[point] : add(stalk.points[point], scale(out, stalk.radii[point]));

				// (a rod round the stalk, a cattail's spike: on it, along it,
				// the stalk through its middle)
				if (plant->fruit_shape == FRUIT_ROD && !on_top)
				{
					axis = normalized(way);
					foot = stalk.points[point];
				}
				size_t first_vertex = plant->mesh.vertex_count;

				if (plant->fruit_stalk > 0.0f)
				{
					float shank = plant->fruit_stalk * random_between(0.8f, 1.2f);

					// (round, thin, green: colored from the picture's foot, the
					// shank's end of a fruit standing on it)
					add_fruit_stalk_piece(plant, foot, axis, shank, fmaxf(0.0012f, 0.12f * width), place, 0.0f, 1.0f,
						hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 53u), 12, true);
					foot = add(foot, scale(axis, shank));
				}
				else
				{
					// (the shank's thickness of it alone: no stalk to sway on)
					plant->mesh.plant_random = hash_unit((uint32_t)plant->mesh.vertex_count * 2654435761u + 53u);
				}
				add_fruit_body(plant, foot, axis, length, width, false, plant->fruit_stalk > 0.0f, place);
				plant->fruits_grown++;
				// (held fast to the stalk, a cob: it sways with it, it does
				// not shake on its own as a twig's fruit, plant.vert's along)
				for (size_t i = first_vertex; i < plant->mesh.vertex_count; i++)
				{
					plant->mesh.plant_vertices[i].along = 0.0f;
				}
				// Its husk: leaves from its foot round it, up past its tip,
				// their tops bent away from it
				for (int k = 0; k < herb->stalk_fruit_husks && plant->leaf_count > 0; k++)
				{
					const cell_place_t *leaf = &plant->leaves[random_index(plant->leaf_count)];
					float round = 2.0f * PI_F * ((float)k + random_between(-0.2f, 0.2f)) / (float)herb->stalk_fruit_husks;
					vec3 side = perpendicular(axis);
					vec3 away = normalized(rotated(side, axis, round));
					vec3 across = normalized(cross(axis, away));
					float husk_length = length * random_between(1.1f, 1.3f);
					vec3 points[6];

					for (int i = 0; i < 6; i++)
					{
						float share = (float)i / 5.0f;
						// (hugging the cob over its fat part, standing off it
						// towards its tip, then bent away)
						float off = 0.5f * width * (0.35f + 0.6f * sinf(PI_F * fminf(share * 1.2f, 1.0f))) + width * 0.9f * share * share * share;

						points[i] = add(add(foot, scale(axis, husk_length * share)), scale(away, off));
					}
					add_folded_strip(&plant->mesh, points, 6, across, width * random_between(0.55f, 0.7f), away, leaf, 0.4f);
				}
			}
		}
		// Its head on top; or heads up its top part, smaller up it
		for (int h = 0; h < heads; h++)
		{
			float t = heads > 1 ? 1.0f - fminf(fmaxf(herb->head_spike, 0.0f), 1.0f) * (float)h / (float)(heads - 1) : 1.0f;
			vec3 at = add(base, scale(sub(top, base), t));

			float size = plant->height * fmaxf(herb->head_size, 0.01f) * (heads > 1 ? 0.75f + 0.5f * (1.0f - t) : 1.0f);

			// (the top one on the stalk's top, a disc or cards; the others round
			// it; swaying with the stalk; a bell facing on as the stalk goes)
			plant->mesh.plant_random = stalk_random;
			if (h == 0 && disc_head)
			{
				vec3 on_way = normalized(stalk.directions[stalk.count - 1]);

				add_flower_disc(plant, herb, at, size, random_index(plant->head_count),
					axis_first ? &axis : (head_faces_on(herb) ? &on_way : NULL));
			}
			else if (h == 0)
			{
				add_head_on(plant, at, stalk.directions[stalk.count - 1], size);
			}
			else if (disc_head)
			{
				// A disc (or a bell) on the stalk as it grew, round it in a
				// spiral (each the golden angle on from the one over it),
				// facing out from it, head_lean degrees from its way (0: 60)
				// (between the stalk's points: as many heads as it has points
				// or more)
				float along_stalk = fminf(fmaxf(t, 0.0f), 1.0f) * (float)(stalk.count - 1);
				int point = (int)fminf(floorf(along_stalk), (float)(stalk.count > 1 ? stalk.count - 2 : 0));
				int next = stalk.count > 1 ? point + 1 : point;
				float between = fminf(fmaxf(along_stalk - (float)point, 0.0f), 1.0f);
				vec3 on_stalk = add(scale(stalk.points[point], 1.0f - between), scale(stalk.points[next], between));
				vec3 way = normalized(add(scale(stalk.directions[point], 1.0f - between), scale(stalk.directions[next], between)));
				float azimuth = stalk_random * 37.0f + 2.39996f * (float)h + random_between(-0.25f, 0.25f);
				vec3 flat_out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
				vec3 out = sub(flat_out, scale(way, dot(flat_out, way)));
				float lean = fminf(fmaxf(herb->head_lean > 0.0f ? herb->head_lean : 60.0f, 0.0f), 120.0f) * PI_F / 180.0f * random_between(0.9f, 1.1f);
				vec3 facing;

				out = dot(out, out) > 1e-6f ? normalized(out) : v3(1.0f, 0.0f, 0.0f);
				facing = normalized(add(scale(way, cosf(lean)), scale(out, sinf(lean))));
				add_flower_disc(plant, herb, add(on_stalk, scale(out, fmaxf(herb->stalk_thickness, 0.0005f) * 1.2f)), size * random_between(0.85f, 1.05f),
					random_index(plant->head_count), &facing);
			}
			else if (herb->head_lean > 0.0f)
			{
				// (on the stalk as it grew, not the line from its foot to its top)
				int point = (int)(fminf(fmaxf(t, 0.0f), 1.0f) * (float)(stalk.count - 1) + 0.5f);

				add_head_out(plant, stalk.points[point], size, herb->head_lean);
			}
			else
			{
				add_head_around(plant, at, size);
			}
		}
		// Whorls of thin branches up it (a horsetail's), a sheath at each
		// node
		if (herb->whorls > 0 && plant->leaf_count > 0)
		{
			int whorls = herb->whorls > 40 ? 40 : herb->whorls;
			int per_whorl = herb->whorl_branches > 0 ? (herb->whorl_branches > 24 ? 24 : herb->whorl_branches) : 10;
			float from = herb->whorl_from > 0.0f ? fminf(herb->whorl_from, 0.95f) : 0.15f;
			float reach = herb->whorl_length > 0.0f ? herb->whorl_length : 0.12f;
			float lean = fminf(fmaxf(herb->whorl_lean > 0.0f ? herb->whorl_lean : 45.0f, 5.0f), 120.0f) * PI_F / 180.0f;

			for (int w = 0; w < whorls; w++)
			{
				float share = ((float)w + 0.5f) / (float)whorls;
				float t = from + (0.97f - from) * share;
				int point = (int)(fminf(fmaxf(t, 0.0f), 1.0f) * (float)(stalk.count - 1) + 0.5f);
				vec3 way = normalized(stalk.directions[point]);
				float length = reach * (1.0f - 0.65f * share) * random_between(0.85f, 1.1f);
				float turn = random_between(0.0f, 2.0f * PI_F);
				vec3 flat = perpendicular(way);
				vec3 other = normalized(cross(way, flat));

				add_stalk_ring(plant, &stalk, point, fmaxf(herb->stalk_thickness, 0.0005f) * 0.8f, stalk_random);
				for (int b = 0; b < per_whorl; b++)
				{
					const cell_place_t *place = &plant->leaves[random_index(plant->leaf_count)];
					float azimuth = turn + 2.0f * PI_F * (float)b / (float)per_whorl + random_between(-0.15f, 0.15f);
					vec3 out = add(scale(flat, cosf(azimuth)), scale(other, sinf(azimuth)));
					float tilt = lean * random_between(0.85f, 1.15f);
					vec3 heading = normalized(add(scale(way, cosf(tilt)), scale(out, sinf(tilt))));
					vec3 across = normalized(cross(heading, way));
					vec3 points[3];

					points[0] = add(stalk.points[point], scale(out, stalk.radii[point]));
					points[1] = add(points[0], scale(heading, length * 0.5f));
					// (its outer half bending down a little, more for the
					// long low ones)
					points[2] = add(points[1], scale(normalized(add(heading, v3(0.0f, -0.35f - 0.3f * (1.0f - share), 0.0f))), length * 0.5f));
					add_folded_strip(&plant->mesh, points, 3, dot(across, across) > 1e-6f ? across : flat, length * place->aspect,
						frond_normal(out), place, 0.0f);
				}
			}
		}
		// Branches out of its top part, a head on each: in pairs facing
		// each other (each pair turned a quarter from the one under it),
		// or (spiral) one at a time, each turned on by the golden angle;
		// leaning out, shorter up the stalk, their heads a little smaller
		if (herb->head_branches > 0 && plant->head_count > 0)
		{
			int branches = herb->head_branches > 48 ? 48 : herb->head_branches;
			bool spiral = herb->head_branches_spiral != 0;
			float from = herb->head_branch_from > 0.0f ? fminf(herb->head_branch_from, 0.98f) : 0.8f;
			float reach = herb->head_branch_length > 0.0f ? herb->head_branch_length : 0.2f;
			float lean = fminf(fmaxf(herb->head_branch_lean > 0.0f ? herb->head_branch_lean : 35.0f, 0.0f), 85.0f) * PI_F / 180.0f;
			float turn = random_between(0.0f, 2.0f * PI_F);

			for (int b = 0; b < branches; b++)
			{
				int pair = spiral ? b : b / 2;
				int pairs = spiral ? branches : (branches + 1) / 2;
				// (under the heads along the top, if there are: a branch
				// out of one of those heads looked like a stalk out of a
				// flower)
				float spike_from = heads > 1 ? 1.0f - fminf(fmaxf(herb->head_spike, 0.0f), 1.0f) - 0.03f : 0.97f;
				float last = spike_from > from + 0.05f ? spike_from : 0.97f;
				float t = from + (last - from) * (pairs > 1 ? (float)pair / (float)(pairs - 1) : 0.0f) + random_between(-0.01f, 0.01f);
				int point = (int)(fminf(fmaxf(t, 0.0f), 1.0f) * (float)(stalk.count - 1) + 0.5f);
				// (where along the stalk exactly, between its points: not
				// all snapped to the few points it has, in tiers)
				float exact = fminf(fmaxf(t, 0.0f), 1.0f) * (float)(stalk.count - 1);
				int below = (int)exact < stalk.count - 1 ? (int)exact : stalk.count - 2;
				vec3 foot = below >= 0 ? add(stalk.points[below], scale(sub(stalk.points[below + 1], stalk.points[below]), exact - (float)below))
					: stalk.points[point];
				float azimuth = spiral ? turn + (float)b * 2.39996f + random_between(-0.2f, 0.2f)
					: turn + (float)pair * 0.5f * PI_F + (float)(b % 2) * PI_F + random_between(-0.3f, 0.3f);
				vec3 way = stalk.directions[point];
				vec3 flat_out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
				vec3 out = normalized(sub(flat_out, scale(way, dot(flat_out, way))));
				float this_lean = lean * random_between(0.85f, 1.15f);
				vec3 heading = normalized(add(scale(way, cosf(this_lean)), scale(out, sinf(this_lean))));
				float branch_length = length * reach * (1.0f - 0.45f * (pairs > 1 ? (float)pair / (float)(pairs - 1) : 0.0f)) * random_between(0.85f, 1.15f);
				branch_t branch;
				vec3 tip = add_traced_stalk(plant, foot, heading, branch_length, fmaxf(herb->stalk_thickness, 0.0005f) * 0.55f, bend, &branch);
				float size = plant->height * fmaxf(herb->head_size, 0.01f) * random_between(0.7f, 0.9f);
				// (a bell facing on as its branch goes, out from the stalk,
				// turned down by head_droop; a disc as the herb's heads face)
				vec3 on_way = normalized(branch.directions[branch.count - 1]);

				if (herb->head_droop > 0.0f)
				{
					// (turned down in the plane of its way and the way down)
					float droop = fminf(herb->head_droop, 180.0f) * PI_F / 180.0f;
					vec3 down = v3(0.0f, -1.0f, 0.0f);
					vec3 aside = sub(down, scale(on_way, dot(down, on_way)));

					aside = dot(aside, aside) > 1e-6f ? normalized(aside) : v3(1.0f, 0.0f, 0.0f);
					on_way = normalized(add(scale(on_way, cosf(droop)), scale(aside, sinf(droop))));
				}
				// A fruit in the flower's stead: hanging from the branch's tip
				if (herb->head_fruit > 0.0f && plant->fruit_count > 0 && random_unit() < herb->head_fruit)
				{
					const cell_place_t *place = &plant->fruits[random_index(plant->fruit_count)];
					float fruit_size = random_between(0.9f, 1.1f);
					float fruit_length = plant->fruit_length * fruit_size;
					float fruit_width = (plant->fruit_width > 0.0f ? plant->fruit_width : plant->fruit_length * place->aspect) * fruit_size;
					size_t first_vertex = plant->mesh.vertex_count;

					add_fruit_body(plant, tip, normalized(add(v3(0.0f, -1.0f, 0.0f), scale(on_way, 0.3f))), fruit_length, fruit_width, true, false, place);
					plant->fruits_grown++;
					// (held fast to its branch: swaying with it, not shaking)
					for (size_t i = first_vertex; i < plant->mesh.vertex_count; i++)
					{
						plant->mesh.plant_vertices[i].along = 0.0f;
					}
				}
				else if (disc_head)
				{
					add_flower_disc(plant, herb, tip, size, random_index(plant->head_count),
						head_faces_on(herb) ? &on_way : NULL);
				}
				else
				{
					add_head(plant, tip, size);
				}
			}
		}
	}
}

// A herb: once, or (herb clumps) grown again round the first one, each
// further one smaller, moved out to its place once grown (its vertices,
// its stalks' bones)
static void grow_herb(plant_t *plant)
{
	const int clumps = plant->herb.clumps > 1 ? (plant->herb.clumps < 64 ? plant->herb.clumps : 64) : 1;
	const float spread = plant->herb.clump_spread > 0.0f ? plant->herb.clump_spread : 0.5f;
	const float height = plant->height;
	const float leaf_size = plant->leaf_size;
	float placed_x[64];
	float placed_z[64];

	for (int c = 0; c < clumps; c++)
	{
		size_t first_vertex = plant->mesh.vertex_count;
		size_t first_bone = plant->mesh.bone_count;
		float x = 0.0f;
		float z = 0.0f;

		if (c > 0)
		{
			// Somewhere in the patch, not on top of one already there (the
			// farthest from them of a few tries)
			float best = -1.0f;

			for (int attempt = 0; attempt < 8; attempt++)
			{
				float angle = random_between(0.0f, 2.0f * PI_F);
				float reach = spread * sqrtf(random_between(0.05f, 1.0f));
				float try_x = cosf(angle) * reach;
				float try_z = sinf(angle) * reach;
				float nearest = 1e9f;

				for (int other = 0; other < c; other++)
				{
					float dx = try_x - placed_x[other];
					float dz = try_z - placed_z[other];

					nearest = fminf(nearest, dx * dx + dz * dz);
				}
				if (nearest > best)
				{
					best = nearest;
					x = try_x;
					z = try_z;
				}
			}
			plant->height = height * random_between(0.65f, 0.95f);
			plant->leaf_size = leaf_size * (plant->height / height);
		}
		placed_x[c] = x;
		placed_z[c] = z;
		grow_herb_once(plant);
		if (c == 0)
		{
			continue;
		}
		for (size_t v = first_vertex; v < plant->mesh.vertex_count; v++)
		{
			object_file_vertex_t *vertex = &plant->mesh.vertices[v];

			vertex->position[0] += x;
			vertex->position[2] += z;
			plant->mesh.minimum.x = fminf(plant->mesh.minimum.x, vertex->position[0]);
			plant->mesh.minimum.z = fminf(plant->mesh.minimum.z, vertex->position[2]);
			plant->mesh.maximum.x = fmaxf(plant->mesh.maximum.x, vertex->position[0]);
			plant->mesh.maximum.z = fmaxf(plant->mesh.maximum.z, vertex->position[2]);
		}
		for (size_t b = first_bone; b < plant->mesh.bone_count; b++)
		{
			for (int i = 0; i < plant->mesh.bones[b].count; i++)
			{
				plant->mesh.bones[b].points[i][0] += x;
				plant->mesh.bones[b].points[i][2] += z;
			}
		}
	}
	plant->height = height;
	plant->leaf_size = leaf_size;
}

// ---------------------------------------------------------------------------
// Mushrooms
//
// Made here, of the recipe's shape (plant_mushroom_t): a stem, a tube along
// an arc (bent towards the cap, a bulb at its foot, a skirt round it), and a
// cap, a solid of revolution of a profile (a cone or a dome, a funnel, a bump
// in its middle, its rim bent and wavy), the gills under it. Their texture is
// laid out as the template (plant_mushroom_template): the cap from above, the
// gills from below, the skirt, the stem round, each in its own place on it
// (MUSHROOM_CAP_ ...); without a picture, one made from the recipe's colors.

#define MUSHROOM_STEM_SIDES 10
#define MUSHROOM_CAP_SIDES 16
#define MUSHROOM_TEXTURE_SIZE 512

// The template's places (0..1 of the picture, its first row the top): the
// cap a circle, the gills a circle, the skirt and the stem bands (round them
// across, the band's left edge meeting its right)
static const float MUSHROOM_CAP_CIRCLE[3] = { 0.30f, 0.30f, 0.28f };      // middle x, y, radius
static const float MUSHROOM_GILLS_CIRCLE[3] = { 0.80f, 0.19f, 0.17f };
static const float MUSHROOM_RING_BAND[4] = { 0.62f, 0.40f, 0.98f, 0.58f };  // left, top, right, bottom
static const float MUSHROOM_STEM_BAND[4] = { 0.02f, 0.63f, 0.98f, 0.98f };

// The presets: what common mushrooms look like (all of a mushroom's
// height; colors sRGB)
typedef struct
{
	const char *name;
	plant_mushroom_t mushroom;
} mushroom_preset_t;

static const mushroom_preset_t mushroom_presets[] =
{
	// Amanita muscaria: a red dome, white warts, white gills, a skirt, a bulb
	{ "fly_agaric", {
		.stem_thickness = 0.07f, .stem_taper = 0.8f, .stem_bulb = 0.6f, .stem_bend = 0.15f,
		.ring_height = 0.6f, .ring_width = 0.8f, .ring_droop = 0.6f,
		.cap_width = 0.42f, .cap_height = 0.26f, .cap_dome = 0.8f, .cap_curl = 0.2f, .cap_wave = 0.3f,
		.cap_color = { 0.80f, 0.10f, 0.06f }, .cap_rim_color = { 0.90f, 0.38f, 0.12f }, .cap_center_color = { 0.75f, 0.08f, 0.05f },
		.cap_center = 0.2f, .spots = 0.7f, .spot_size = 0.5f, .spot_color = { 0.95f, 0.93f, 0.84f },
		.gills_color = { 0.94f, 0.91f, 0.82f }, .stem_color = { 0.93f, 0.91f, 0.85f }, .stem_pattern_color = { 0.85f, 0.83f, 0.76f },
		.stem_bands = 0.15f } },
	// Boletus edulis: a brown bun, paler at its rim, pores, a fat club of a
	// stem with a white net up it
	{ "porcini", {
		.stem_thickness = 0.14f, .stem_taper = 0.65f, .stem_bulb = 0.6f, .stem_bend = 0.05f,
		.cap_width = 0.45f, .cap_height = 0.3f, .cap_dome = 1.0f, .cap_curl = 0.15f, .cap_wave = 0.12f, .underside = PLANT_MUSHROOM_PORES,
		.cap_color = { 0.45f, 0.27f, 0.13f }, .cap_rim_color = { 0.62f, 0.45f, 0.28f }, .cap_center_color = { 0.40f, 0.24f, 0.11f },
		.cap_center = 0.5f, .spot_color = { 0.5f, 0.3f, 0.15f },
		.gills_color = { 0.86f, 0.84f, 0.62f }, .stem_color = { 0.88f, 0.84f, 0.72f }, .stem_pattern_color = { 0.97f, 0.96f, 0.92f },
		.stem_net = 0.6f } },
	// Cantharellus cibarius: an egg yellow funnel, its rim wavy, ridges
	// running down a stem that widens up into it
	{ "chanterelle", {
		.stem_thickness = 0.06f, .stem_taper = 1.8f, .stem_bend = 0.15f,
		.cap_width = 0.36f, .cap_height = 0.18f, .cap_dome = 0.5f, .cap_funnel = 0.9f, .cap_curl = 0.15f, .cap_wave = 0.7f,
		.underside = PLANT_MUSHROOM_RIDGES,
		.cap_color = { 0.96f, 0.66f, 0.12f }, .cap_rim_color = { 0.98f, 0.74f, 0.25f }, .cap_center_color = { 0.93f, 0.62f, 0.12f },
		.cap_center = 0.3f, .spot_color = { 0.9f, 0.6f, 0.1f },
		.gills_color = { 0.96f, 0.68f, 0.18f }, .stem_color = { 0.95f, 0.70f, 0.22f }, .stem_pattern_color = { 0.93f, 0.64f, 0.16f } } },
	// Macrolepiota procera: tall, thin, its broad flat cap pale with brown
	// scales in rings and a dark bump, a snakeskin stem, a skirt, a bulb
	{ "parasol", {
		.stem_length = 0.85f, .stem_thickness = 0.03f, .stem_taper = 0.75f, .stem_bulb = 1.0f, .stem_bend = 0.08f,
		.ring_height = 0.8f, .ring_width = 1.4f, .ring_droop = 0.25f,
		.cap_width = 0.42f, .cap_height = 0.09f, .cap_dome = 0.6f, .cap_umbo = 0.8f, .cap_curl = 0.2f, .cap_wave = 0.25f,
		.cap_color = { 0.86f, 0.80f, 0.70f }, .cap_rim_color = { 0.90f, 0.86f, 0.78f }, .cap_center_color = { 0.42f, 0.30f, 0.20f },
		.cap_center = 0.25f, .scales = 0.8f, .spot_color = { 0.50f, 0.37f, 0.26f },
		.gills_color = { 0.95f, 0.93f, 0.88f }, .stem_color = { 0.85f, 0.80f, 0.72f }, .stem_pattern_color = { 0.50f, 0.38f, 0.28f },
		.stem_bands = 0.8f } },
	// Armillaria mellea: in clumps on wood, honey colored, dark scales in
	// its middle, a skirt, bent stems
	{ "honey_fungus", {
		.stem_thickness = 0.05f, .stem_taper = 1.0f, .stem_bulb = 0.2f, .stem_bend = 0.45f,
		.ring_height = 0.75f, .ring_width = 0.6f, .ring_droop = 0.5f,
		.cap_width = 0.38f, .cap_height = 0.14f, .cap_dome = 0.6f, .cap_funnel = 0.1f, .cap_umbo = 0.3f, .cap_curl = 0.1f, .cap_wave = 0.35f,
		.cap_color = { 0.72f, 0.52f, 0.24f }, .cap_rim_color = { 0.82f, 0.66f, 0.36f }, .cap_center_color = { 0.42f, 0.28f, 0.14f },
		.cap_center = 0.35f, .scales = 0.4f, .spot_color = { 0.38f, 0.25f, 0.12f },
		.gills_color = { 0.90f, 0.84f, 0.70f }, .stem_color = { 0.78f, 0.62f, 0.38f }, .stem_pattern_color = { 0.55f, 0.40f, 0.22f },
		.stem_bands = 0.2f } },
	// Agaricus campestris: white, a dome flattening, pinkish brown gills,
	// a thin skirt
	{ "field_mushroom", {
		.stem_thickness = 0.09f, .stem_taper = 0.9f, .stem_bulb = 0.1f, .stem_bend = 0.05f,
		.ring_height = 0.6f, .ring_width = 0.5f, .ring_droop = 0.4f,
		.cap_width = 0.5f, .cap_height = 0.22f, .cap_dome = 0.9f, .cap_curl = 0.35f, .cap_wave = 0.1f,
		.cap_color = { 0.95f, 0.93f, 0.89f }, .cap_rim_color = { 0.96f, 0.95f, 0.92f }, .cap_center_color = { 0.88f, 0.84f, 0.78f },
		.cap_center = 0.2f, .streaks = 0.15f, .spot_color = { 0.85f, 0.8f, 0.74f },
		.gills_color = { 0.62f, 0.38f, 0.30f }, .stem_color = { 0.95f, 0.94f, 0.90f }, .stem_pattern_color = { 0.9f, 0.88f, 0.84f } } },
	// Amanita phalloides: olive green, streaked, white gills, a skirt, its
	// foot in a cup (deadly)
	{ "death_cap", {
		.stem_thickness = 0.065f, .stem_taper = 0.75f, .stem_bulb = 0.4f, .stem_volva = 0.8f, .stem_bend = 0.08f,
		.ring_height = 0.75f, .ring_width = 0.8f, .ring_droop = 0.7f,
		.cap_width = 0.42f, .cap_height = 0.18f, .cap_dome = 0.75f, .cap_curl = 0.05f, .cap_wave = 0.1f,
		.cap_color = { 0.62f, 0.64f, 0.38f }, .cap_rim_color = { 0.78f, 0.78f, 0.55f }, .cap_center_color = { 0.50f, 0.52f, 0.28f },
		.cap_center = 0.3f, .streaks = 0.6f, .spot_color = { 0.9f, 0.9f, 0.85f },
		.gills_color = { 0.96f, 0.95f, 0.90f }, .stem_color = { 0.93f, 0.93f, 0.88f }, .stem_pattern_color = { 0.75f, 0.77f, 0.60f },
		.stem_bands = 0.2f } },
	// Russula: a bright smooth cap, flattening and dipping, white gills and stem
	{ "russula", {
		.stem_length = 0.55f, .stem_thickness = 0.1f, .stem_taper = 0.95f, .stem_bend = 0.05f,
		.cap_width = 0.48f, .cap_height = 0.14f, .cap_dome = 0.7f, .cap_funnel = 0.35f, .cap_curl = -0.1f, .cap_wave = 0.2f,
		.cap_color = { 0.78f, 0.12f, 0.18f }, .cap_rim_color = { 0.86f, 0.30f, 0.32f }, .cap_center_color = { 0.55f, 0.07f, 0.12f },
		.cap_center = 0.3f, .spot_color = { 0.9f, 0.85f, 0.8f },
		.gills_color = { 0.97f, 0.95f, 0.88f }, .stem_color = { 0.96f, 0.95f, 0.92f }, .stem_pattern_color = { 0.9f, 0.88f, 0.84f } } },
	// Lactarius deliciosus: orange, rings of darker orange round its dip,
	// orange gills, its stem pitted
	{ "saffron_milk_cap", {
		.stem_length = 0.45f, .stem_thickness = 0.09f, .stem_taper = 0.9f, .stem_bend = 0.08f,
		.cap_width = 0.48f, .cap_height = 0.16f, .cap_dome = 0.5f, .cap_funnel = 0.6f, .cap_curl = 0.25f, .cap_wave = 0.25f,
		.cap_color = { 0.90f, 0.48f, 0.20f }, .cap_rim_color = { 0.92f, 0.55f, 0.28f }, .cap_center_color = { 0.75f, 0.36f, 0.14f },
		.cap_center = 0.15f, .zones = 0.8f, .spot_color = { 0.7f, 0.35f, 0.12f },
		.gills_color = { 0.92f, 0.50f, 0.22f }, .stem_color = { 0.90f, 0.55f, 0.28f }, .stem_pattern_color = { 0.82f, 0.40f, 0.16f },
		.stem_net = 0.25f } },
	// Coprinus comatus: a tall white bell round its stem, shaggy scales,
	// its gills going black
	{ "shaggy_ink_cap", {
		.stem_thickness = 0.05f, .stem_taper = 0.85f, .stem_bulb = 0.1f, .stem_bend = 0.05f,
		.ring_height = 0.3f, .ring_width = 0.4f, .ring_droop = 0.2f,
		.cap_width = 0.17f, .cap_height = 0.65f, .cap_dome = 1.0f, .cap_wave = 0.1f,
		.cap_color = { 0.95f, 0.94f, 0.90f }, .cap_rim_color = { 0.80f, 0.76f, 0.72f }, .cap_center_color = { 0.70f, 0.60f, 0.48f },
		.cap_center = 0.15f, .scales = 0.9f, .spot_color = { 0.86f, 0.80f, 0.70f },
		.gills_color = { 0.30f, 0.25f, 0.25f }, .stem_color = { 0.96f, 0.95f, 0.92f }, .stem_pattern_color = { 0.9f, 0.88f, 0.84f } } },
	// Lycoperdon: a pale ball on a short thick foot, warty
	{ "puffball", {
		.stem_length = 0.3f, .stem_thickness = 0.25f, .stem_taper = 1.3f,
		.cap_width = 0.48f, .cap_height = 0.5f, .cap_dome = 1.0f, .cap_curl = 0.7f, .cap_wave = 0.05f,
		.cap_color = { 0.95f, 0.94f, 0.90f }, .cap_rim_color = { 0.92f, 0.90f, 0.85f }, .cap_center_color = { 0.90f, 0.87f, 0.80f },
		.cap_center = 0.3f, .spots = 1.0f, .spot_size = 0.12f, .spot_color = { 0.84f, 0.82f, 0.75f },
		.gills_color = { 0.92f, 0.90f, 0.85f }, .stem_color = { 0.94f, 0.92f, 0.87f }, .stem_pattern_color = { 0.88f, 0.86f, 0.8f } } },
};

int plant_mushroom_preset_count(void)
{
	return (int)(sizeof(mushroom_presets) / sizeof(mushroom_presets[0]));
}

const char *plant_mushroom_preset_name(int preset)
{
	return preset >= 0 && preset < plant_mushroom_preset_count() ? mushroom_presets[preset].name : "";
}

bool plant_mushroom_preset(plant_mushroom_t *mushroom, const char *name)
{
	for (int i = 0; i < plant_mushroom_preset_count(); i++)
	{
		if (strcmp(mushroom_presets[i].name, name) == 0)
		{
			// (its size the one chosen: a preset is a shape)
			float size = mushroom->size;

			*mushroom = mushroom_presets[i].mushroom;
			mushroom->size = size;
			return true;
		}
	}
	return false;
}

void plant_mushroom_defaults(plant_mushroom_t *mushroom)
{
	*mushroom = mushroom_presets[0].mushroom;
}

// A recipe's key for a mushroom's shape or colors: true if it was one
static bool mushroom_key(plant_mushroom_t *mushroom, const char *key, const char *value)
{
	static const struct { const char *name; size_t offset; } numbers[] =
	{
		{ "size", offsetof(plant_mushroom_t, size) },
		{ "stem_length", offsetof(plant_mushroom_t, stem_length) }, { "stem_thickness", offsetof(plant_mushroom_t, stem_thickness) },
		{ "stem_taper", offsetof(plant_mushroom_t, stem_taper) }, { "stem_bulb", offsetof(plant_mushroom_t, stem_bulb) },
		{ "stem_volva", offsetof(plant_mushroom_t, stem_volva) }, { "stem_bend", offsetof(plant_mushroom_t, stem_bend) },
		{ "ring_height", offsetof(plant_mushroom_t, ring_height) }, { "ring_width", offsetof(plant_mushroom_t, ring_width) },
		{ "ring_droop", offsetof(plant_mushroom_t, ring_droop) }, { "cap_width", offsetof(plant_mushroom_t, cap_width) },
		{ "cap_height", offsetof(plant_mushroom_t, cap_height) }, { "cap_dome", offsetof(plant_mushroom_t, cap_dome) },
		{ "cap_funnel", offsetof(plant_mushroom_t, cap_funnel) }, { "cap_umbo", offsetof(plant_mushroom_t, cap_umbo) },
		{ "cap_curl", offsetof(plant_mushroom_t, cap_curl) }, { "cap_wave", offsetof(plant_mushroom_t, cap_wave) },
		{ "cap_center", offsetof(plant_mushroom_t, cap_center) }, { "spots", offsetof(plant_mushroom_t, spots) },
		{ "scales", offsetof(plant_mushroom_t, scales) }, { "streaks", offsetof(plant_mushroom_t, streaks) },
		{ "zones", offsetof(plant_mushroom_t, zones) }, { "stem_net", offsetof(plant_mushroom_t, stem_net) },
		{ "spot_size", offsetof(plant_mushroom_t, spot_size) },
		{ "stem_bands", offsetof(plant_mushroom_t, stem_bands) },
	};
	static const struct { const char *name; size_t offset; } colors[] =
	{
		{ "cap_color", offsetof(plant_mushroom_t, cap_color) }, { "cap_rim_color", offsetof(plant_mushroom_t, cap_rim_color) },
		{ "cap_center_color", offsetof(plant_mushroom_t, cap_center_color) }, { "spot_color", offsetof(plant_mushroom_t, spot_color) },
		{ "gills_color", offsetof(plant_mushroom_t, gills_color) }, { "stem_color", offsetof(plant_mushroom_t, stem_color) },
		{ "stem_pattern_color", offsetof(plant_mushroom_t, stem_pattern_color) },
	};
	static const char *const undersides[3] = { "gills", "pores", "ridges" };

	if (strcmp(key, "preset") == 0)
	{
		return plant_mushroom_preset(mushroom, value);
	}
	if (strcmp(key, "underside") == 0)
	{
		for (int i = 0; i < 3; i++)
		{
			if (strcmp(value, undersides[i]) == 0)
			{
				mushroom->underside = i;
				return true;
			}
		}
		return false;
	}
	for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++)
	{
		if (strcmp(key, numbers[i].name) == 0)
		{
			*(float *)((char *)mushroom + numbers[i].offset) = strtof(value, NULL);
			return true;
		}
	}
	for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++)
	{
		float *color = (float *)((char *)mushroom + colors[i].offset);

		if (strcmp(key, colors[i].name) == 0)
		{
			sscanf(value, "%f, %f, %f", &color[0], &color[1], &color[2]);
			return true;
		}
	}
	return false;
}

bool plant_mushroom_set(plant_mushroom_t *mushroom, const char *key, const char *value)
{
	return mushroom_key(mushroom, key, value);
}

static void save_color(FILE *file, const char *key, const float color[3])
{
	fprintf(file, "%s = %g, %g, %g\n", key, (double)color[0], (double)color[1], (double)color[2]);
}

static void mushroom_save(FILE *file, const plant_mushroom_t *mushroom)
{
	static const char *const undersides[3] = { "gills", "pores", "ridges" };

	fprintf(file, "size = %g\n", (double)(mushroom->size > 0.0f ? mushroom->size : 1.0f));
	fprintf(file, "stem_length = %g\nstem_thickness = %g\nstem_taper = %g\nstem_bulb = %g\nstem_volva = %g\nstem_bend = %g\n",
		(double)mushroom->stem_length, (double)mushroom->stem_thickness, (double)mushroom->stem_taper, (double)mushroom->stem_bulb,
		(double)mushroom->stem_volva, (double)mushroom->stem_bend);
	fprintf(file, "ring_height = %g\nring_width = %g\nring_droop = %g\n", (double)mushroom->ring_height, (double)mushroom->ring_width,
		(double)mushroom->ring_droop);
	fprintf(file, "cap_width = %g\ncap_height = %g\ncap_dome = %g\ncap_funnel = %g\ncap_umbo = %g\ncap_curl = %g\ncap_wave = %g\n",
		(double)mushroom->cap_width, (double)mushroom->cap_height, (double)mushroom->cap_dome, (double)mushroom->cap_funnel,
		(double)mushroom->cap_umbo, (double)mushroom->cap_curl, (double)mushroom->cap_wave);
	fprintf(file, "underside = %s\n", undersides[mushroom->underside >= 0 && mushroom->underside < 3 ? mushroom->underside : 0]);
	save_color(file, "cap_color", mushroom->cap_color);
	save_color(file, "cap_rim_color", mushroom->cap_rim_color);
	save_color(file, "cap_center_color", mushroom->cap_center_color);
	fprintf(file, "cap_center = %g\nspots = %g\nspot_size = %g\nscales = %g\nstreaks = %g\nzones = %g\n", (double)mushroom->cap_center,
		(double)mushroom->spots, (double)mushroom->spot_size, (double)mushroom->scales, (double)mushroom->streaks, (double)mushroom->zones);
	save_color(file, "spot_color", mushroom->spot_color);
	save_color(file, "gills_color", mushroom->gills_color);
	save_color(file, "stem_color", mushroom->stem_color);
	save_color(file, "stem_pattern_color", mushroom->stem_pattern_color);
	fprintf(file, "stem_net = %g\nstem_bands = %g\n", (double)mushroom->stem_net, (double)mushroom->stem_bands);
}

// A mushroom's texture: the recipe's first leaf picture, else the one made
// from its colors (data/mushrooms/<its object's name>_colors.png)
static void mushroom_texture_path(const plant_recipe_t *recipe, const char *data_directory, char *out, size_t out_size)
{
	const char *slash;
	const char *dot;
	const char *name;
	int length;

	if (recipe->leaves.count > 0)
	{
		snprintf(out, out_size, "%s", recipe->leaves.pictures[0].color);
		return;
	}
	slash = strrchr(recipe->output, '/');
	name = slash != NULL ? slash + 1 : recipe->output;
	dot = strrchr(name, '.');
	length = dot != NULL ? (int)(dot - name) : (int)strlen(name);
	if (length == 0)
	{
		name = "mushroom";
		length = 8;
	}
	snprintf(out, out_size, "%s/mushrooms/%.*s_colors.png", data_directory, length, name);
}

// What of a texture the atlas keeps (what is there of it, on alpha): x, y,
// width, height, 0..1 of it
static void mushroom_texture_crop(const char *path, float crop_out[4])
{
	int width = 0;
	int height = 0;
	uint8_t *pixels = load_image(path, &width, &height);
	int box[4];
	float anchor;

	crop_out[0] = 0.0f;
	crop_out[1] = 0.0f;
	crop_out[2] = 1.0f;
	crop_out[3] = 1.0f;
	if (pixels == NULL || width <= 0 || height <= 0)
	{
		return;
	}
	picture_box(pixels, width, height, box, &anchor);
	stbi_image_free(pixels);
	crop_out[0] = (float)box[0] / (float)width;
	crop_out[1] = (float)box[1] / (float)height;
	crop_out[2] = (float)box[2] / (float)width;
	crop_out[3] = (float)box[3] / (float)height;
}

// A place on the template (0..1, its first row the top) in the atlas
static void mushroom_uv(const plant_t *plant, float x, float y, float *u_out, float *v_out)
{
	const cell_place_t *place = &plant->mushroom_place;
	float across = fminf(fmaxf((x - plant->mushroom_crop[0]) / fmaxf(plant->mushroom_crop[2], 1e-4f), 0.0f), 1.0f);
	float down = fminf(fmaxf((y - plant->mushroom_crop[1]) / fmaxf(plant->mushroom_crop[3], 1e-4f), 0.0f), 1.0f);

	*u_out = place->uv[0] + (place->uv[2] - place->uv[0]) * across;
	*v_out = place->uv[1] + (place->uv[3] - place->uv[1]) * down;
}

// Smooth value noise on the picture (0..1), for the texture made here
static float mushroom_noise(float x, float y, uint32_t seed)
{
	int cell_x = (int)floorf(x);
	int cell_y = (int)floorf(y);
	float fraction_x = x - (float)cell_x;
	float fraction_y = y - (float)cell_y;
	float weight_x = fraction_x * fraction_x * (3.0f - 2.0f * fraction_x);
	float weight_y = fraction_y * fraction_y * (3.0f - 2.0f * fraction_y);
	float corner[4];

	for (int k = 0; k < 4; k++)
	{
		uint32_t value = (uint32_t)(cell_x + (k & 1)) * 73856093u ^ (uint32_t)(cell_y + (k >> 1)) * 19349663u ^ seed * 83492791u;

		corner[k] = hash_unit(value);
	}
	return (corner[0] * (1.0f - weight_x) + corner[1] * weight_x) * (1.0f - weight_y) + (corner[2] * (1.0f - weight_x) + corner[3] * weight_x)
		* weight_y;
}

static void mix_color(const float a[3], const float b[3], float t, float out[3])
{
	for (int k = 0; k < 3; k++)
	{
		out[k] = a[k] + (b[k] - a[k]) * t;
	}
}

// The cap's texture at a place (t: out from its middle, 0..1): its colors
// out to its rim, its streaks, rings, scales and warts
static void mushroom_cap_texel(const plant_mushroom_t *mushroom, float px, float py, float t, float (*spot)[4], int spot_count, float color[3])
{
	float angle = atan2f(py - MUSHROOM_CAP_CIRCLE[1], px - MUSHROOM_CAP_CIRCLE[0]);
	float round = (angle + PI_F) / (2.0f * PI_F);
	float grain = mushroom_noise(px * 90.0f, py * 90.0f, 1u) * 0.6f + mushroom_noise(px * 23.0f, py * 23.0f, 2u) * 0.4f;
	float middle[3];

	mix_color(mushroom->cap_center_color, mushroom->cap_color, smooth_step(0.0f, 0.08f + 0.85f * fminf(fmaxf(mushroom->cap_center, 0.0f), 1.0f), t),
		middle);
	mix_color(middle, mushroom->cap_rim_color, smooth_step(0.55f, 1.0f, t), color);
	// Rings of the middle's color round it
	if (mushroom->zones > 0.0f)
	{
		float ring = 0.5f + 0.5f * sinf(t * 30.0f + 2.0f * mushroom_noise(round * 7.0f, t * 3.0f, 12u));

		mix_color(color, mushroom->cap_center_color, fminf(mushroom->zones, 1.0f) * 0.6f * ring * ring * smooth_step(0.12f, 0.3f, t), color);
	}
	// Fine streaks out from the middle
	if (mushroom->streaks > 0.0f)
	{
		float fibril = mushroom_noise(round * 260.0f, t * 5.0f, 11u) * 0.7f + mushroom_noise(round * 90.0f, t * 2.0f, 13u) * 0.3f;
		float dark = fminf(mushroom->streaks, 1.0f) * 0.35f * (fibril - 0.45f) * 2.0f * smooth_step(0.08f, 0.6f, t);

		for (int k = 0; k < 3; k++)
		{
			color[k] *= 1.0f - dark;
		}
	}
	for (int k = 0; k < 3; k++)
	{
		color[k] *= 0.92f + 0.16f * grain;
	}
	// Scales in rings round it: more of them the farther out, each a ragged
	// patch, a little apart
	if (mushroom->scales > 0.0f && t < 0.97f)
	{
		const int rings = 8;
		int ring = (int)(t * (float)rings);
		int count = 5 + ring * 4;
		float offset = (float)ring * 0.37f;
		int sector = (int)floorf(round * (float)count + offset);
		float along = t * (float)rings - (float)ring;
		float across = round * (float)count + offset - (float)sector;
		uint32_t cell = (uint32_t)(ring * 131 + (sector % count + count) % count);

		if (ring >= 1 && hash_unit(cell * 2246822519u + 7u) < fminf(mushroom->scales, 1.0f))
		{
			float dx = (across - 0.5f) / 0.46f;
			float dy = (along - 0.45f) / 0.4f;
			float ragged = 0.75f + 0.35f * mushroom_noise(across * 6.0f + (float)cell, along * 6.0f, 15u);

			if (dx * dx + dy * dy < ragged * ragged)
			{
				float shade = 0.85f + 0.2f * mushroom_noise(px * 160.0f, py * 160.0f, 9u);

				for (int k = 0; k < 3; k++)
				{
					color[k] = mushroom->spot_color[k] * shade;
				}
			}
		}
	}
	// Warts
	for (int i = 0; i < spot_count; i++)
	{
		float dx = px - spot[i][0];
		float dy = py - spot[i][1];
		float distance = sqrtf(dx * dx + dy * dy);
		float ragged;

		if (distance > spot[i][2] * 1.4f)
		{
			continue;
		}
		ragged = spot[i][2] * (0.8f + 0.4f * mushroom_noise(atan2f(dy, dx) * 1.6f + spot[i][3] * 3.1f, spot[i][3], 7u));
		if (distance < ragged)
		{
			float shade = 0.85f + 0.15f * mushroom_noise(px * 200.0f, py * 200.0f, 9u);

			for (int k = 0; k < 3; k++)
			{
				color[k] = mushroom->spot_color[k] * shade;
			}
		}
	}
}

// Under the cap (t: out from its middle): gills, pores or ridges; the
// stem's stub in its middle, the cap's rim round it
static void mushroom_underside_texel(const plant_mushroom_t *mushroom, float px, float py, float t, float color[3])
{
	float angle = atan2f(py - MUSHROOM_GILLS_CIRCLE[1], px - MUSHROOM_GILLS_CIRCLE[0]);
	float round = (angle + PI_F) / (2.0f * PI_F);
	float shade = 1.0f;

	memcpy(color, mushroom->gills_color, sizeof(float) * 3);
	if (mushroom->underside == PLANT_MUSHROOM_PORES)
	{
		// A sponge: little round holes, a little dark
		float grid_x = px * (float)MUSHROOM_TEXTURE_SIZE / 3.4f;
		float grid_y = py * (float)MUSHROOM_TEXTURE_SIZE / 3.4f;
		int cell_x = (int)floorf(grid_x);
		int cell_y = (int)floorf(grid_y);
		float nearest = 9.0f;

		for (int dy = -1; dy <= 1; dy++)
		{
			for (int dx = -1; dx <= 1; dx++)
			{
				uint32_t cell = (uint32_t)(cell_x + dx) * 73856093u ^ (uint32_t)(cell_y + dy) * 19349663u;
				float hole_x = (float)(cell_x + dx) + 0.2f + 0.6f * hash_unit(cell);
				float hole_y = (float)(cell_y + dy) + 0.2f + 0.6f * hash_unit(cell * 3u + 1u);

				nearest = fminf(nearest, hypotf(grid_x - hole_x, grid_y - hole_y));
			}
		}
		shade = 0.72f + 0.28f * smooth_step(0.18f, 0.42f, nearest);
	}
	else if (mushroom->underside == PLANT_MUSHROOM_RIDGES)
	{
		// Low ridges, forking, wavy
		float lines = cosf((round * 26.0f + 0.9f * mushroom_noise(t * 4.0f, round * 9.0f, 17u)) * 2.0f * PI_F * (t > 0.6f ? 2.0f : 1.0f));

		shade = 0.8f + 0.2f * smooth_step(-0.3f, 0.8f, lines);
	}
	else
	{
		// Thin gills, short ones between the long ones out towards the rim
		float count = t > 0.55f ? 72.0f : 36.0f;
		float lines = 0.5f + 0.5f * cosf(round * count * 2.0f * PI_F);

		shade = 0.76f + 0.24f * smooth_step(0.15f, 0.85f, lines) * smooth_step(0.15f, 0.25f, t);
	}
	for (int k = 0; k < 3; k++)
	{
		color[k] *= shade * (0.94f + 0.06f * mushroom_noise(px * 120.0f, py * 120.0f, 3u));
	}
	if (t < 0.16f)
	{
		memcpy(color, mushroom->stem_color, sizeof(float) * 3);
	}
	if (t > 0.95f)
	{
		memcpy(color, mushroom->cap_rim_color, sizeof(float) * 3);
	}
}

// The stem (round: 0..1 round it, along: 0 its foot .. 1 its top): fibers
// along it, its net, its bands, the ridges running down onto it
static void mushroom_stem_texel(const plant_mushroom_t *mushroom, float round, float along, bool in_stem, float color[3])
{
	float fibers = mushroom_noise(round * 150.0f, along * 6.0f, 5u);

	memcpy(color, mushroom->stem_color, sizeof(float) * 3);
	if (in_stem)
	{
		// A net over its upper part (each round the stem the same at both edges)
		if (mushroom->stem_net > 0.0f)
		{
			float grid_x = round * 22.0f;
			float grid_y = along * 16.0f;
			float wobble_x = grid_x + 0.3f * mushroom_noise(grid_x, grid_y, 19u);
			float wobble_y = grid_y + 0.3f * mushroom_noise(grid_x + 5.0f, grid_y, 21u);
			float edge = fminf(fminf(wobble_x - floorf(wobble_x), 1.0f - (wobble_x - floorf(wobble_x))),
				fminf(wobble_y - floorf(wobble_y), 1.0f - (wobble_y - floorf(wobble_y))));
			float net = (1.0f - smooth_step(0.06f, 0.14f, edge)) * smooth_step(0.3f, 0.55f, along);

			mix_color(color, mushroom->stem_pattern_color, fminf(mushroom->stem_net, 1.0f) * net, color);
		}
		// Zigzag bands down it (none at its top)
		if (mushroom->stem_bands > 0.0f)
		{
			float phase = along * 15.0f + 0.18f * sinf(round * 2.0f * PI_F * 9.0f) + 0.4f * mushroom_noise(round * 18.0f, along * 9.0f, 23u);
			float band = 1.0f - smooth_step(0.25f, 0.45f, phase - floorf(phase));
			float broken = smooth_step(0.35f, 0.6f, mushroom_noise(round * 30.0f, along * 40.0f, 25u));

			mix_color(color, mushroom->stem_pattern_color, fminf(mushroom->stem_bands, 1.0f) * 0.85f * band * broken
				* (1.0f - smooth_step(0.75f, 0.9f, along)), color);
		}
		// The ridges running down onto it
		if (mushroom->underside == PLANT_MUSHROOM_RIDGES)
		{
			float lines = 0.5f + 0.5f * cosf(round * 2.0f * PI_F * 22.0f + 2.0f * mushroom_noise(along * 5.0f, round * 8.0f, 27u));

			for (int k = 0; k < 3; k++)
			{
				color[k] *= 1.0f - 0.18f * (1.0f - lines) * smooth_step(0.7f, 0.95f, along);
			}
		}
	}
	for (int k = 0; k < 3; k++)
	{
		color[k] *= (0.9f + 0.1f * fibers) * (1.0f - 0.18f * (in_stem ? 1.0f - smooth_step(0.0f, 0.12f, along) : 0.0f));
	}
}

// stb's writer into a file (it is built without one of its own)
static void write_to_file(void *file, void *data, int size)
{
	fwrite(data, 1, (size_t)size, (FILE *)file);
}

// The texture made from a mushroom's colors (or, template: the template:
// each place flat colored, outlined), written to path
static bool mushroom_make_texture(const plant_mushroom_t *mushroom, const char *path, bool template)
{
	enum { SPOTS = 640 };
	const int size = MUSHROOM_TEXTURE_SIZE;
	uint8_t *pixels = checked_realloc(NULL, (size_t)size * (size_t)size * 4);
	static float spot[SPOTS][4];                   // x, y, radius, its own number
	// (as many as they cover alike: more of them the smaller they are)
	float spot_size = mushroom->spot_size > 0.0f ? fminf(mushroom->spot_size, 1.0f) : 0.5f;
	float many = fminf(fmaxf(powf(0.5f / spot_size, 1.5f), 1.0f), (float)SPOTS / 120.0f);
	int spot_count = template ? 0 : (int)(fminf(fmaxf(mushroom->spots, 0.0f), 1.0f) * 120.0f * many + 0.5f);
	bool ok;

	// Spread over the cap, a little apart (smaller to its rim)
	for (int i = 0; i < spot_count; i++)
	{
		float t = sqrtf(hash_unit((uint32_t)i * 2654435761u + 17u)) * 0.9f;
		float angle = hash_unit((uint32_t)i * 40503u + 911u) * 2.0f * PI_F;

		spot[i][0] = MUSHROOM_CAP_CIRCLE[0] + cosf(angle) * t * MUSHROOM_CAP_CIRCLE[2];
		spot[i][1] = MUSHROOM_CAP_CIRCLE[1] + sinf(angle) * t * MUSHROOM_CAP_CIRCLE[2];
		spot[i][2] = (0.010f + 0.020f * hash_unit((uint32_t)i * 9176u + 3u)) * (1.0f - 0.45f * t)
			* 2.0f * (mushroom->spot_size > 0.0f ? fminf(mushroom->spot_size, 1.0f) : 0.5f);
		spot[i][3] = (float)i;
	}
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float px = ((float)x + 0.5f) / (float)size;
			float py = ((float)y + 0.5f) / (float)size;
			float cap_t = hypotf(px - MUSHROOM_CAP_CIRCLE[0], py - MUSHROOM_CAP_CIRCLE[1]) / MUSHROOM_CAP_CIRCLE[2];
			float gills_t = hypotf(px - MUSHROOM_GILLS_CIRCLE[0], py - MUSHROOM_GILLS_CIRCLE[1]) / MUSHROOM_GILLS_CIRCLE[2];
			bool in_ring = px >= MUSHROOM_RING_BAND[0] && px <= MUSHROOM_RING_BAND[2] && py >= MUSHROOM_RING_BAND[1] && py <= MUSHROOM_RING_BAND[3];
			bool in_stem = px >= MUSHROOM_STEM_BAND[0] && px <= MUSHROOM_STEM_BAND[2] && py >= MUSHROOM_STEM_BAND[1] && py <= MUSHROOM_STEM_BAND[3];
			float grain = mushroom_noise(px * 90.0f, py * 90.0f, 1u) * 0.6f + mushroom_noise(px * 23.0f, py * 23.0f, 2u) * 0.4f;
			float color[3];
			uint8_t *out = &pixels[((size_t)y * (size_t)size + (size_t)x) * 4];

			if (template)
			{
				static const float cap[3] = { 0.86f, 0.24f, 0.20f };
				static const float gills[3] = { 0.90f, 0.86f, 0.70f };
				static const float ring[3] = { 0.59f, 0.75f, 0.90f };
				static const float stem[3] = { 0.70f, 0.90f, 0.63f };
				static const float none[3] = { 0.5f, 0.5f, 0.5f };
				float edge = 3.0f / (float)size;
				bool outline = fabsf(cap_t - 1.0f) * MUSHROOM_CAP_CIRCLE[2] < edge || fabsf(gills_t - 1.0f) * MUSHROOM_GILLS_CIRCLE[2] < edge;

				memcpy(color, cap_t <= 1.0f ? cap : (gills_t <= 1.0f ? gills : (in_ring ? ring : (in_stem ? stem : none))), sizeof(color));
				// (the gills' middle: where the stem meets them)
				if (gills_t <= 0.16f)
				{
					memcpy(color, stem, sizeof(color));
				}
				outline = outline || ((in_ring || in_stem) && (fabsf(px - (in_ring ? MUSHROOM_RING_BAND[0] : MUSHROOM_STEM_BAND[0])) < edge
					|| fabsf(px - (in_ring ? MUSHROOM_RING_BAND[2] : MUSHROOM_STEM_BAND[2])) < edge
					|| fabsf(py - (in_ring ? MUSHROOM_RING_BAND[1] : MUSHROOM_STEM_BAND[1])) < edge
					|| fabsf(py - (in_ring ? MUSHROOM_RING_BAND[3] : MUSHROOM_STEM_BAND[3])) < edge));
				if (outline)
				{
					color[0] = color[1] = color[2] = 0.05f;
				}
			}
			else if (cap_t <= 1.02f)
			{
				mushroom_cap_texel(mushroom, px, py, cap_t, spot, spot_count, color);
			}
			else if (gills_t <= 1.02f)
			{
				mushroom_underside_texel(mushroom, px, py, gills_t, color);
			}
			else if (in_ring)
			{
				// Folds down the skirt (and the cup round the foot)
				memcpy(color, mushroom->stem_color, sizeof(color));
				for (int k = 0; k < 3; k++)
				{
					color[k] *= 0.86f + 0.1f * (0.5f + 0.5f * sinf(px * 260.0f)) + 0.04f * grain;
				}
			}
			else
			{
				// The stem (and round it all, so the atlas' levels blend into it)
				float along = in_stem ? (MUSHROOM_STEM_BAND[3] - py) / (MUSHROOM_STEM_BAND[3] - MUSHROOM_STEM_BAND[1]) : 0.5f;
				float round = (px - MUSHROOM_STEM_BAND[0]) / (MUSHROOM_STEM_BAND[2] - MUSHROOM_STEM_BAND[0]);

				mushroom_stem_texel(mushroom, in_stem ? round : 0.5f, along, in_stem, color);
			}
			for (int k = 0; k < 3; k++)
			{
				float value = fminf(fmaxf(color[k], 0.0f), 1.0f);

				out[k] = (uint8_t)(value * 255.0f + 0.5f);
			}
			out[3] = 255;
		}
	}
	// (its folder, if there is none)
	tool_make_folders(path);
	{
		FILE *file = fopen(path, "wb");

		ok = file != NULL && stbi_write_png_to_func(write_to_file, file, size, size, 4, pixels, size * 4) != 0;
		if (file != NULL)
		{
			ok = fclose(file) == 0 && ok;
		}
	}
	free(pixels);
	if (!ok)
	{
		plant_error("Cannot write '%s'\n", path);
	}
	return ok;
}

bool plant_mushroom_template(const char *path)
{
	plant_mushroom_t mushroom;

	plant_mushroom_defaults(&mushroom);
	return mushroom_make_texture(&mushroom, path, true);
}

// A surface of a mushroom: rows of points round it (columns + 1 each, the
// last the first again, for the texture's seam), their places on the
// template; its normals from the points, facing out (away from each row's
// middle: out_way 1; -1 in) and up along the axis as up says (+: up, -:
// down, 0: out)
static void mushroom_surface(plant_t *plant, const vec3 *points, const float (*places)[2], int rows, int columns, const vec3 *middles,
	vec3 axis, float out_way, float up)
{
	uint32_t first = (uint32_t)plant->mesh.vertex_count;
	int stride = columns + 1;

	for (int r = 0; r < rows; r++)
	{
		for (int c = 0; c <= columns; c++)
		{
			vec3 point = points[r * stride + c];
			vec3 around = sub(points[r * stride + (c + 1) % columns], points[r * stride + (c + columns - 1) % columns]);
			vec3 along = sub(points[(r + 1 < rows ? r + 1 : r) * stride + c], points[(r > 0 ? r - 1 : r) * stride + c]);

			// A row that is one point (the cap's middle): the next row's
			// way round it, as the surface goes there
			if (dot(around, around) < 1e-14f && r + 1 < rows)
			{
				int next = r + 1;

				around = sub(points[next * stride + (c + 1) % columns], points[next * stride + (c + columns - 1) % columns]);
			}
			vec3 out = sub(point, middles[r]);
			vec3 expected;
			vec3 normal = cross(around, along);
			float u;
			float v;

			out = sub(out, scale(axis, dot(out, axis)));
			expected = add(dot(out, out) > 1e-12f ? scale(normalized(out), out_way) : v3(0.0f, 0.0f, 0.0f), scale(axis, up));
			expected = dot(expected, expected) > 1e-8f ? normalized(expected) : axis;
			if (dot(normal, normal) < 1e-14f)
			{
				normal = expected;
			}
			normal = normalized(normal);
			if (dot(normal, expected) < 0.0f)
			{
				normal = scale(normal, -1.0f);
			}
			mushroom_uv(plant, places[r * stride + c][0], places[r * stride + c][1], &u, &v);
			add_vertex(&plant->mesh, point, normal, dot(around, around) > 1e-14f ? normalized(around) : perpendicular(axis), axis, u, v);
		}
	}
	for (int r = 0; r + 1 < rows; r++)
	{
		for (int c = 0; c < columns; c++)
		{
			uint32_t quad[4] = { first + (uint32_t)(r * stride + c), first + (uint32_t)(r * stride + c + 1),
				first + (uint32_t)((r + 1) * stride + c), first + (uint32_t)((r + 1) * stride + c + 1) };
			uint32_t triangles[2][3] = { { quad[0], quad[1], quad[2] }, { quad[1], quad[3], quad[2] } };

			for (int t = 0; t < 2; t++)
			{
				const object_file_vertex_t *a = &plant->mesh.vertices[triangles[t][0]];
				const object_file_vertex_t *b = &plant->mesh.vertices[triangles[t][1]];
				const object_file_vertex_t *corner = &plant->mesh.vertices[triangles[t][2]];
				vec3 pa = v3(a->position[0], a->position[1], a->position[2]);
				vec3 face = cross(sub(v3(b->position[0], b->position[1], b->position[2]), pa),
					sub(v3(corner->position[0], corner->position[1], corner->position[2]), pa));
				vec3 normals = v3(a->normal[0] + b->normal[0] + corner->normal[0], a->normal[1] + b->normal[1] + corner->normal[1],
					a->normal[2] + b->normal[2] + corner->normal[2]);

				// (none where a row is a point: the cap's middle)
				if (dot(face, face) < 1e-18f)
				{
					continue;
				}
				// Its front the way its normals face
				if (dot(face, normals) < 0.0f)
				{
					add_triangle(&plant->mesh, MATERIAL_FRUIT, triangles[t][0], triangles[t][2], triangles[t][1]);
				}
				else
				{
					add_triangle(&plant->mesh, MATERIAL_FRUIT, triangles[t][0], triangles[t][1], triangles[t][2]);
				}
			}
		}
	}
}

// The cap's top at t (0 its middle .. 1 its rim), of its height: a cone or a
// dome, a funnel, a bump, the rim bent
static float mushroom_cap_top(const plant_mushroom_t *mushroom, float t)
{
	float dome = fminf(fmaxf(mushroom->cap_dome, 0.0f), 1.0f);
	float funnel = fminf(fmaxf(mushroom->cap_funnel, 0.0f), 1.0f);
	// (the cone's tip rounded off: no nipple on it)
	float cone = (sqrtf(1.04f) - sqrtf(t * t + 0.04f)) / (sqrtf(1.04f) - 0.2f);
	float shape = cone * (1.0f - dome) + sqrtf(fmaxf(1.0f - t * t, 0.0f)) * dome;
	float rim = smooth_step(0.65f, 1.0f, t);

	shape = shape * (1.0f - funnel) + powf(t, 1.4f) * funnel;
	shape += fminf(fmaxf(mushroom->cap_umbo, 0.0f), 1.0f) * 0.35f * expf(-(t / 0.2f) * (t / 0.2f));
	// (the rim bent by as much of the cap's width as its height: a flat
	// cap's too)
	shape -= mushroom->cap_curl * 0.4f * rim * rim * fmaxf(1.0f, 0.6f * mushroom->cap_width / fmaxf(mushroom->cap_height, 0.01f));
	return shape;
}

// How thick the cap is at t, of its height (thick in its middle, thin at its rim)
static float mushroom_cap_flesh(const plant_mushroom_t *mushroom, float t)
{
	return (0.07f + 0.4f * (1.0f - t)) * (1.0f - 0.5f * fminf(fmaxf(mushroom->cap_funnel, 0.0f), 1.0f));
}

// How far out the cap is at t, round its rim as wavy as there (the middle
// round: the stem meets it there)
static float mushroom_cap_radius(float radius, float rim_radius, float t)
{
	return t * (radius + (rim_radius - radius) * smooth_step(0.4f, 1.0f, t));
}

// The stem's arc: where it is s along it (0 its foot .. 1 its top), and its way there
static void mushroom_stem_at(vec3 foot, vec3 axis, vec3 towards, float length, float bend, float s, vec3 *point_out, vec3 *heading_out)
{
	float angle = bend * s;

	if (fabsf(bend) < 1e-4f)
	{
		*point_out = add(foot, scale(axis, length * s));
	}
	else
	{
		*point_out = add(foot, add(scale(axis, length * sinf(angle) / bend), scale(towards, length * (1.0f - cosf(angle)) / bend)));
	}
	*heading_out = normalized(add(scale(axis, cosf(angle)), scale(towards, sinf(angle))));
}

// One mushroom from foot up axis, height tall (as the recipe's, a little of
// its own)
static void add_mushroom(plant_t *plant, vec3 foot, vec3 axis, float height)
{
	enum { STEM_ROWS = 8, CAP_TOP_ROWS = 8, UNDER_ROWS = 4, RING_ROWS = 3 };
	static const float stem_rows[STEM_ROWS] = { 0.0f, 0.06f, 0.15f, 0.3f, 0.5f, 0.7f, 0.88f, 1.0f };
	static const float top_rows[CAP_TOP_ROWS] = { 0.0f, 0.18f, 0.36f, 0.54f, 0.7f, 0.84f, 0.94f, 1.0f };
	const plant_mushroom_t *mushroom = &plant->mushroom;
	float stem_radius = fmaxf(mushroom->stem_thickness, 0.005f) * height;
	float taper = fminf(fmaxf(mushroom->stem_taper, 0.1f), 3.0f);
	float cap_radius = fmaxf(mushroom->cap_width, 0.02f) * height * random_between(0.9f, 1.1f);
	float cap_height = fmaxf(mushroom->cap_height, 0.01f) * height;
	float length = mushroom->stem_length > 0.0f ? mushroom->stem_length * height : fmaxf(height - 0.7f * cap_height, 0.2f * height);
	float bend = fmaxf(mushroom->stem_bend, 0.0f) * 0.8f * random_between(0.6f, 1.2f);
	float wave = fminf(fmaxf(mushroom->cap_wave, 0.0f), 1.0f);
	float phases[3] = { random_between(0.0f, 6.3f), random_between(0.0f, 6.3f), random_between(0.0f, 6.3f) };
	float towards_angle = random_between(0.0f, 2.0f * PI_F);
	vec3 towards = sub(v3(cosf(towards_angle), 0.0f, sinf(towards_angle)), scale(axis, dot(axis, v3(cosf(towards_angle), 0.0f,
		sinf(towards_angle)))));
	vec3 side;
	vec3 points[(UNDER_ROWS > CAP_TOP_ROWS ? UNDER_ROWS : CAP_TOP_ROWS) * (MUSHROOM_CAP_SIDES + 1)];
	float places[(UNDER_ROWS > CAP_TOP_ROWS ? UNDER_ROWS : CAP_TOP_ROWS) * (MUSHROOM_CAP_SIDES + 1)][2];
	vec3 middles[CAP_TOP_ROWS];
	vec3 stem_top;
	vec3 stem_heading;

	towards = dot(towards, towards) > 1e-8f ? normalized(towards) : perpendicular(axis);
	side = normalized(cross(towards, axis));
	// The stem: round its arc, swollen at its foot (its radius at its middle
	// stem_thickness), its foot a little in the ground
	foot = sub(foot, scale(axis, 0.03f * height));
	{
		vec3 stem_points[STEM_ROWS * (MUSHROOM_STEM_SIDES + 1)];
		float stem_places[STEM_ROWS * (MUSHROOM_STEM_SIDES + 1)][2];
		vec3 stem_middles[STEM_ROWS];

		for (int r = 0; r < STEM_ROWS; r++)
		{
			float s = stem_rows[r];
			float bulb = 1.0f - smooth_step(0.0f, 0.3f, s);
			float radius = stem_radius * 2.0f / (1.0f + taper) * (1.0f + (taper - 1.0f) * s) * (1.0f + fmaxf(mushroom->stem_bulb, 0.0f) * bulb * bulb);
			vec3 point;
			vec3 heading;
			vec3 across;

			mushroom_stem_at(foot, axis, towards, length, bend, s, &point, &heading);
			across = normalized(cross(side, heading));
			stem_middles[r] = point;
			for (int c = 0; c <= MUSHROOM_STEM_SIDES; c++)
			{
				float angle = 2.0f * PI_F * (float)c / (float)MUSHROOM_STEM_SIDES;
				int index = r * (MUSHROOM_STEM_SIDES + 1) + c;

				stem_points[index] = add(point, scale(add(scale(across, cosf(angle)), scale(side, sinf(angle))), radius));
				stem_places[index][0] = MUSHROOM_STEM_BAND[0] + (MUSHROOM_STEM_BAND[2] - MUSHROOM_STEM_BAND[0]) * (float)c / (float)MUSHROOM_STEM_SIDES;
				stem_places[index][1] = MUSHROOM_STEM_BAND[3] + (MUSHROOM_STEM_BAND[1] - MUSHROOM_STEM_BAND[3]) * s;
			}
		}
		mushroom_surface(plant, stem_points, (const float (*)[2])stem_places, STEM_ROWS, MUSHROOM_STEM_SIDES, stem_middles, axis, 1.0f, 0.0f);
	}
	// The cup round its foot: out from it and up, both its sides
	if (mushroom->stem_volva > 0.0f)
	{
		float volva = fminf(mushroom->stem_volva, 1.0f);
		float radius = stem_radius * 2.0f / (1.0f + taper) * (1.0f + fmaxf(mushroom->stem_bulb, 0.0f));
		vec3 cup_points[RING_ROWS * (MUSHROOM_STEM_SIDES + 1)];
		float cup_places[RING_ROWS * (MUSHROOM_STEM_SIDES + 1)][2];
		vec3 cup_middles[RING_ROWS];
		vec3 point;
		vec3 heading;
		vec3 across;

		mushroom_stem_at(foot, axis, towards, length, bend, 0.02f, &point, &heading);
		across = normalized(cross(side, heading));
		for (int r = 0; r < RING_ROWS; r++)
		{
			float out_share = (float)r / (float)(RING_ROWS - 1);
			float out = radius * (1.02f + 0.45f * volva * out_share);

			cup_middles[r] = add(point, scale(heading, length * 0.16f * volva * powf(out_share, 0.8f)));
			for (int c = 0; c <= MUSHROOM_STEM_SIDES; c++)
			{
				float angle = 2.0f * PI_F * (float)c / (float)MUSHROOM_STEM_SIDES;
				float torn = 1.0f + 0.12f * sinf(5.0f * angle + phases[1]) * out_share;
				int index = r * (MUSHROOM_STEM_SIDES + 1) + c;

				cup_points[index] = add(cup_middles[r], scale(add(scale(across, cosf(angle)), scale(side, sinf(angle))), out * torn));
				cup_places[index][0] = MUSHROOM_RING_BAND[0] + (MUSHROOM_RING_BAND[2] - MUSHROOM_RING_BAND[0]) * (float)c / (float)MUSHROOM_STEM_SIDES;
				cup_places[index][1] = MUSHROOM_RING_BAND[3] + (MUSHROOM_RING_BAND[1] - MUSHROOM_RING_BAND[3]) * out_share;
			}
		}
		mushroom_surface(plant, cup_points, (const float (*)[2])cup_places, RING_ROWS, MUSHROOM_STEM_SIDES, cup_middles, heading, 1.0f, -0.3f);
		mushroom_surface(plant, cup_points, (const float (*)[2])cup_places, RING_ROWS, MUSHROOM_STEM_SIDES, cup_middles, heading, -1.0f, 0.3f);
	}
	// The skirt round it: out from it and hanging, both its sides
	if (mushroom->ring_height > 0.0f && mushroom->ring_width > 0.0f)
	{
		float s = fminf(mushroom->ring_height, 0.97f);
		float radius = stem_radius * 2.0f / (1.0f + taper) * (1.0f + (taper - 1.0f) * s);
		vec3 ring_points[RING_ROWS * (MUSHROOM_STEM_SIDES + 1)];
		float ring_places[RING_ROWS * (MUSHROOM_STEM_SIDES + 1)][2];
		vec3 ring_middles[RING_ROWS];
		vec3 point;
		vec3 heading;
		vec3 across;

		mushroom_stem_at(foot, axis, towards, length, bend, s, &point, &heading);
		across = normalized(cross(side, heading));
		for (int r = 0; r < RING_ROWS; r++)
		{
			float out_share = (float)r / (float)(RING_ROWS - 1);
			float out = radius * (1.02f + fminf(mushroom->ring_width, 3.0f) * out_share);
			float drop = fminf(fmaxf(mushroom->ring_droop, 0.0f), 1.5f) * radius * mushroom->ring_width * 1.3f * powf(out_share, 1.5f);

			ring_middles[r] = sub(point, scale(heading, drop));
			for (int c = 0; c <= MUSHROOM_STEM_SIDES; c++)
			{
				float angle = 2.0f * PI_F * (float)c / (float)MUSHROOM_STEM_SIDES;
				float wobble = 1.0f + 0.08f * sinf(6.0f * angle + phases[0]) * out_share;
				int index = r * (MUSHROOM_STEM_SIDES + 1) + c;

				ring_points[index] = add(ring_middles[r], scale(add(scale(across, cosf(angle)), scale(side, sinf(angle))), out * wobble));
				ring_places[index][0] = MUSHROOM_RING_BAND[0] + (MUSHROOM_RING_BAND[2] - MUSHROOM_RING_BAND[0]) * (float)c / (float)MUSHROOM_STEM_SIDES;
				ring_places[index][1] = MUSHROOM_RING_BAND[1] + (MUSHROOM_RING_BAND[3] - MUSHROOM_RING_BAND[1]) * out_share;
			}
		}
		mushroom_surface(plant, ring_points, (const float (*)[2])ring_places, RING_ROWS, MUSHROOM_STEM_SIDES, ring_middles, heading, 0.3f, 1.0f);
		mushroom_surface(plant, ring_points, (const float (*)[2])ring_places, RING_ROWS, MUSHROOM_STEM_SIDES, ring_middles, heading, -0.3f, -1.0f);
	}
	// The cap on its top, the way it ends (a little of its own), its
	// underside's middle where the stem ends
	mushroom_stem_at(foot, axis, towards, length, bend, 1.0f, &stem_top, &stem_heading);
	{
		vec3 cap_axis = stem_heading;
		vec3 cap_across = normalized(cross(side, cap_axis));
		vec3 cap_side = normalized(cross(cap_axis, cap_across));
		float top_radius = stem_radius * 2.0f * taper / (1.0f + taper);
		// (the gills in to just inside the stem's top: they meet it there,
		// the stem ends at them, nothing of it in the cap)
		float inner = fminf(fmaxf(top_radius * 0.95f / cap_radius, 0.03f), 0.6f);
		float lift = mushroom_cap_top(mushroom, inner) - mushroom_cap_flesh(mushroom, inner);
		vec3 origin = sub(stem_top, scale(cap_axis, lift * cap_height));
		// (from the rim, 1, in to the stem, 0)
		static const float under_rows[UNDER_ROWS] = { 1.0f, 0.66f, 0.33f, 0.0f };
		float rim_radius[MUSHROOM_CAP_SIDES + 1];
		float rim_rise[MUSHROOM_CAP_SIDES + 1];

		for (int c = 0; c <= MUSHROOM_CAP_SIDES; c++)
		{
			float angle = 2.0f * PI_F * (float)(c % MUSHROOM_CAP_SIDES) / (float)MUSHROOM_CAP_SIDES;

			rim_radius[c] = cap_radius * (1.0f + wave * (0.06f * sinf(5.0f * angle + phases[0]) + 0.035f * sinf(9.0f * angle + phases[1])));
			rim_rise[c] = wave * 0.06f * cap_height * sinf(7.0f * angle + phases[2]);
		}
		// Its top
		for (int r = 0; r < CAP_TOP_ROWS; r++)
		{
			float t = top_rows[r];

			middles[r] = add(origin, scale(cap_axis, mushroom_cap_top(mushroom, t) * cap_height));
			for (int c = 0; c <= MUSHROOM_CAP_SIDES; c++)
			{
				float angle = 2.0f * PI_F * (float)c / (float)MUSHROOM_CAP_SIDES;
				vec3 out = add(scale(cap_across, cosf(angle)), scale(cap_side, sinf(angle)));
				int index = r * (MUSHROOM_CAP_SIDES + 1) + c;

				points[index] = add(add(middles[r], scale(cap_axis, rim_rise[c] * t * t)), scale(out, mushroom_cap_radius(cap_radius, rim_radius[c], t)));
				places[index][0] = MUSHROOM_CAP_CIRCLE[0] + MUSHROOM_CAP_CIRCLE[2] * 0.97f * t * cosf(angle);
				places[index][1] = MUSHROOM_CAP_CIRCLE[1] + MUSHROOM_CAP_CIRCLE[2] * 0.97f * t * sinf(angle);
			}
		}
		mushroom_surface(plant, points, (const float (*)[2])places, CAP_TOP_ROWS, MUSHROOM_CAP_SIDES, middles, cap_axis, 1.0f, 1.5f);
		// Its rim: the top's edge down to the underside's
		for (int r = 0; r < 2; r++)
		{
			float rise = mushroom_cap_top(mushroom, 1.0f) - (r == 1 ? mushroom_cap_flesh(mushroom, 1.0f) : 0.0f);

			middles[r] = add(origin, scale(cap_axis, rise * cap_height));
			for (int c = 0; c <= MUSHROOM_CAP_SIDES; c++)
			{
				float angle = 2.0f * PI_F * (float)c / (float)MUSHROOM_CAP_SIDES;
				vec3 out = add(scale(cap_across, cosf(angle)), scale(cap_side, sinf(angle)));
				int index = r * (MUSHROOM_CAP_SIDES + 1) + c;
				float ring = r == 0 ? 0.97f : 1.0f;

				points[index] = add(add(middles[r], scale(cap_axis, rim_rise[c])), scale(out, rim_radius[c]));
				places[index][0] = MUSHROOM_CAP_CIRCLE[0] + MUSHROOM_CAP_CIRCLE[2] * ring * cosf(angle);
				places[index][1] = MUSHROOM_CAP_CIRCLE[1] + MUSHROOM_CAP_CIRCLE[2] * ring * sinf(angle);
			}
		}
		mushroom_surface(plant, points, (const float (*)[2])places, 2, MUSHROOM_CAP_SIDES, middles, cap_axis, 1.0f, 0.0f);
		// Its underside, the gills: from the rim in to the stem (seen from
		// below: the gills' picture mirrored)
		for (int r = 0; r < UNDER_ROWS; r++)
		{
			float t = inner + (1.0f - inner) * under_rows[r];
			middles[r] = add(origin, scale(cap_axis, (mushroom_cap_top(mushroom, t) - mushroom_cap_flesh(mushroom, t)) * cap_height));
			for (int c = 0; c <= MUSHROOM_CAP_SIDES; c++)
			{
				float angle = 2.0f * PI_F * (float)c / (float)MUSHROOM_CAP_SIDES;
				vec3 out = add(scale(cap_across, cosf(angle)), scale(cap_side, sinf(angle)));
				int index = r * (MUSHROOM_CAP_SIDES + 1) + c;

				points[index] = add(add(middles[r], scale(cap_axis, rim_rise[c] * t * t)), scale(out, mushroom_cap_radius(cap_radius, rim_radius[c], t)));
				places[index][0] = MUSHROOM_GILLS_CIRCLE[0] - MUSHROOM_GILLS_CIRCLE[2] * 0.97f * t * cosf(angle);
				places[index][1] = MUSHROOM_GILLS_CIRCLE[1] + MUSHROOM_GILLS_CIRCLE[2] * 0.97f * t * sinf(angle);
			}
		}
		mushroom_surface(plant, points, (const float (*)[2])places, UNDER_ROWS, MUSHROOM_CAP_SIDES, middles, cap_axis, 1.0f, -3.0f);
	}
}

// A few mushrooms together (the recipe's cluster: --fruit-cluster), the
// first the biggest, upright in the middle, the others smaller round it,
// leaning out a little
// ---------------------------------------------------------------------------
// Stumps

static const struct { const char *name; size_t offset; bool whole; } stump_fields[] =
{
	{ "sawn", offsetof(plant_stump_t, sawn), true },
	{ "radius", offsetof(plant_stump_t, radius), false },
	{ "flare", offsetof(plant_stump_t, flare), false },
	{ "roots", offsetof(plant_stump_t, roots), true },
	{ "root_reach", offsetof(plant_stump_t, root_reach), false },
	{ "jagged", offsetof(plant_stump_t, jagged), false },
	{ "hollow", offsetof(plant_stump_t, hollow), false },
	{ "furrows", offsetof(plant_stump_t, furrows), false },
	{ "lean", offsetof(plant_stump_t, lean), false },
	{ "slant", offsetof(plant_stump_t, slant), false },
};

bool plant_stump_set(plant_stump_t *stump, const char *key, const char *value)
{
	for (size_t f = 0; f < sizeof(stump_fields) / sizeof(stump_fields[0]); f++)
	{
		if (strcmp(stump_fields[f].name, key) == 0)
		{
			char *target = (char *)stump + stump_fields[f].offset;

			if (stump_fields[f].whole)
			{
				*(int *)(void *)target = (int)strtol(value, NULL, 10);
			}
			else
			{
				*(float *)(void *)target = strtof(value, NULL);
			}
			stump->given = true;
			return true;
		}
	}
	return false;
}

static void stump_save(FILE *file, const plant_stump_t *stump)
{
	if (!stump->given)
	{
		return;
	}
	for (size_t f = 0; f < sizeof(stump_fields) / sizeof(stump_fields[0]); f++)
	{
		const char *source = (const char *)stump + stump_fields[f].offset;

		if (stump_fields[f].whole)
		{
			fprintf(file, "stump_%s = %d\n", stump_fields[f].name, *(const int *)(const void *)source);
		}
		else
		{
			fprintf(file, "stump_%s = %g\n", stump_fields[f].name, (double)*(const float *)(const void *)source);
		}
	}
}

#define STUMP_SIDES 128
#define STUMP_RINGS 32
#define STUMP_MAX_ROOTS 12
#define STUMP_MAX_SPIKES 20
#define STUMP_FLOOR_RINGS 10

// Where a stump is and what it is like, worked out once (grow_stump)
typedef struct
{
	float height;
	float radius;
	float flare;
	float furrows;
	float lean_x;                      // its middle's shift per meter up (its lean)
	float lean_z;
	int lobe_count;                    // the ribs at its foot (over its roots)
	float lobe_angle[STUMP_MAX_ROOTS];
	float lobe_size[STUMP_MAX_ROOTS];
	uint32_t seed;
} stump_shape_t;

// Its middle at height y
static vec3 stump_middle(const stump_shape_t *shape, float y)
{
	return v3(shape->lean_x * y, y, shape->lean_z * y);
}

// How far out its bark is round angle at height y: round, a little
// uneven, ridged down it (the furrows), swelling at its foot in ribs
static float stump_radius(const stump_shape_t *shape, float angle, float y)
{
	float c = cosf(angle);
	float s = sinf(angle);
	// (lumps and bulges, big and smaller: not a lathe's work)
	float lump = mushroom_noise(c * 1.1f + 7.0f, s * 1.1f + y * 1.5f, shape->seed) - 0.5f;
	float bulge = mushroom_noise(c * 2.6f + 17.0f, s * 2.6f + y * 4.0f, shape->seed + 9u) - 0.5f;
	// (the bark in relief: ridges up it, sharp topped, broken across now
	// and then; finer roughness on them)
	float ridge_noise = mushroom_noise(c * 4.5f + y * 0.6f + 31.0f, s * 4.5f - y * 0.4f, shape->seed + 1u);
	float ridge = 1.0f - fabsf(ridge_noise - 0.5f) * 2.0f;
	float broken = mushroom_noise(c * 9.0f + 3.0f, s * 9.0f + y * 14.0f, shape->seed + 10u) - 0.5f;
	float rough = mushroom_noise(c * 20.0f + y * 9.0f, s * 20.0f - y * 7.0f, shape->seed + 11u) - 0.5f;
	float foot = expf(-fmaxf(y, 0.0f) / (0.12f * shape->height + 0.05f));
	float ribs = 0.0f;

	for (int n = 0; n < shape->lobe_count; n++)
	{
		float off = cosf(angle - shape->lobe_angle[n]);

		ribs += shape->lobe_size[n] * powf(fmaxf(off, 0.0f), 10.0f);
	}
	return shape->radius * (1.0f + 0.2f * lump + 0.08f * bulge)
		* (1.0f + shape->furrows * (0.06f * ridge * ridge - 0.03f + 0.025f * broken * ridge + 0.012f * rough))
		* (1.0f + shape->flare * foot * (0.15f + 1.0f * ribs));
}

// The normal of a grid of points (rows up, columns round, the last column
// the first again) at row i, column k, turned to point away from inward
// (a point it should face away from: its axis's at that height)
static vec3 grid_normal(vec3 grid[][STUMP_SIDES + 1], int rows, int i, int k, bool outward, vec3 inward_point)
{
	vec3 round_way = sub(grid[i][k < STUMP_SIDES ? k + 1 : 1], grid[i][k > 0 ? k - 1 : STUMP_SIDES - 1]);
	vec3 up_way = sub(grid[i < rows ? i + 1 : i][k], grid[i > 0 ? i - 1 : i][k]);
	vec3 normal = cross(round_way, up_way);
	vec3 away = sub(grid[i][k], inward_point);

	if (dot(normal, normal) < 1e-14f)
	{
		normal = away;
	}
	if ((dot(normal, away) < 0.0f) == outward)
	{
		normal = scale(normal, -1.0f);
	}
	return normalized(normal);
}

// A grid's quads: rows up, columns round; facing out (or in)
static void grid_triangles(plant_t *plant, int material, uint32_t first, int rows, bool outward)
{
	for (int i = 0; i < rows; i++)
	{
		for (int k = 0; k < STUMP_SIDES; k++)
		{
			uint32_t a = first + (uint32_t)(i * (STUMP_SIDES + 1) + k);
			uint32_t b = a + 1;
			uint32_t c = a + (uint32_t)(STUMP_SIDES + 1);
			uint32_t d = c + 1;

			if (outward)
			{
				add_triangle(&plant->mesh, material, a, c, b);
				add_triangle(&plant->mesh, material, b, c, d);
			}
			else
			{
				add_triangle(&plant->mesh, material, a, b, c);
				add_triangle(&plant->mesh, material, b, d, c);
			}
		}
	}
}

// A disc (a fan of rings) over a ring of points round middle, facing up:
// its picture place round its middle out to reach of it at the ring (0.94:
// the end's bark at its rim; less, only the wood inside it)
static void stump_disc(plant_t *plant, vec3 middle, const vec3 *ring, const cell_place_t *place, vec3 normal, float reach)
{
	const float shares[3] = { 0.34f, 0.67f, 1.0f };
	uint32_t center;
	uint32_t first;
	float u;
	float v;

	place_round(place, 0.0f, 0.0f, &u, &v);
	center = add_vertex(&plant->mesh, middle, normal, v3(1.0f, 0.0f, 0.0f), v3(0.0f, 0.0f, 1.0f), u, v);
	first = (uint32_t)plant->mesh.vertex_count;
	for (int j = 0; j < 3; j++)
	{
		for (int k = 0; k <= STUMP_SIDES; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)STUMP_SIDES;
			vec3 point = add(middle, scale(sub(ring[k], middle), shares[j]));

			place_round(place, reach * shares[j] * cosf(angle), reach * shares[j] * sinf(angle), &u, &v);
			add_vertex(&plant->mesh, point, normal, v3(1.0f, 0.0f, 0.0f), v3(0.0f, 0.0f, 1.0f), u, v);
		}
	}
	for (int k = 0; k < STUMP_SIDES; k++)
	{
		add_triangle(&plant->mesh, MATERIAL_FRUIT, center, first + (uint32_t)k + 1, first + (uint32_t)k);
	}
	for (int j = 0; j < 2; j++)
	{
		for (int k = 0; k < STUMP_SIDES; k++)
		{
			uint32_t a = first + (uint32_t)(j * (STUMP_SIDES + 1) + k);
			uint32_t b = a + 1;
			uint32_t c = a + (uint32_t)(STUMP_SIDES + 1);
			uint32_t d = c + 1;

			add_triangle(&plant->mesh, MATERIAL_FRUIT, a, b, c);
			add_triangle(&plant->mesh, MATERIAL_FRUIT, b, d, c);
		}
	}
}

// A floor across a ring of points round middle, a little lower in its
// middle and rough (bumps: how high its lumps stand; 0: flat), its rim the
// ring's own: the wood's textures from above (tiling, tile meters) on the
// branches' material, or (place) a picture once across on the fruit's
static void stump_floor(plant_t *plant, vec3 floor_points[][STUMP_SIDES + 1], vec3 middle, const vec3 *ring, const cell_place_t *place, float tile,
	float bumps, uint32_t seed)
{
	int material = place != NULL ? MATERIAL_FRUIT : MATERIAL_BARK;
	uint32_t first;
	uint32_t center;

	for (int j = 1; j <= STUMP_FLOOR_RINGS; j++)
	{
		float share = (float)j / (float)STUMP_FLOOR_RINGS;

		for (int k = 0; k <= STUMP_SIDES; k++)
		{
			vec3 point = add(middle, scale(sub(ring[k], middle), share));
			// (lumps and splinter stubs, none at the rim: it meets the wall)
			float lump = mushroom_noise(point.x * 18.0f + 5.0f, point.z * 18.0f, seed) - 0.5f;
			float fine = mushroom_noise(point.x * 70.0f, point.z * 25.0f + 9.0f, seed + 1u) - 0.5f;
			float rim = 1.0f - powf(share, 6.0f);

			if (k == STUMP_SIDES)
			{
				point = floor_points[j][0];
			}
			else if (j < STUMP_FLOOR_RINGS)
			{
				point.y += bumps * rim * (lump + 0.5f * fine) - bumps * 0.6f * (1.0f - share * share);
			}
			floor_points[j][k] = point;
		}
	}
	for (int k = 0; k <= STUMP_SIDES; k++)
	{
		floor_points[0][k] = add(middle, v3(0.0f, -bumps * 0.6f, 0.0f));
	}
	// The vertices: the normal from the neighbours, the picture from above
	{
		float u;
		float v;
		vec3 normal = v3(0.0f, 1.0f, 0.0f);

		if (place != NULL)
		{
			place_round(place, 0.0f, 0.0f, &u, &v);
		}
		else
		{
			u = floor_points[0][0].x / tile;
			v = floor_points[0][0].z / tile;
		}
		center = add_vertex(&plant->mesh, floor_points[0][0], normal, v3(1.0f, 0.0f, 0.0f), v3(0.0f, 0.0f, 1.0f), u, v);
	}
	first = (uint32_t)plant->mesh.vertex_count;
	for (int j = 1; j <= STUMP_FLOOR_RINGS; j++)
	{
		float share = (float)j / (float)STUMP_FLOOR_RINGS;

		for (int k = 0; k <= STUMP_SIDES; k++)
		{
			vec3 point = floor_points[j][k];
			vec3 round_way = sub(floor_points[j][k < STUMP_SIDES ? k + 1 : 1], floor_points[j][k > 0 ? k - 1 : STUMP_SIDES - 1]);
			vec3 out_way = sub(floor_points[j < STUMP_FLOOR_RINGS ? j + 1 : j][k], floor_points[j - 1][k]);
			vec3 normal = cross(round_way, out_way);
			float u;
			float v;

			if (normal.y < 0.0f)
			{
				normal = scale(normal, -1.0f);
			}
			if (dot(normal, normal) < 1e-14f)
			{
				normal = v3(0.0f, 1.0f, 0.0f);
			}
			if (place != NULL)
			{
				float angle = 2.0f * PI_F * (float)k / (float)STUMP_SIDES;

				place_round(place, 0.94f * share * cosf(angle), 0.94f * share * sinf(angle), &u, &v);
			}
			else
			{
				u = point.x / tile;
				v = point.z / tile;
			}
			add_vertex(&plant->mesh, point, normal, v3(1.0f, 0.0f, 0.0f), v3(0.0f, 0.0f, 1.0f), u, v);
		}
	}
	for (int k = 0; k < STUMP_SIDES; k++)
	{
		add_triangle(&plant->mesh, material, center, first + (uint32_t)k + 1, first + (uint32_t)k);
	}
	for (int j = 0; j < STUMP_FLOOR_RINGS - 1; j++)
	{
		for (int k = 0; k < STUMP_SIDES; k++)
		{
			uint32_t a = first + (uint32_t)(j * (STUMP_SIDES + 1) + k);
			uint32_t b = a + 1;
			uint32_t c = a + (uint32_t)(STUMP_SIDES + 1);
			uint32_t d = c + 1;

			add_triangle(&plant->mesh, material, a, b, c);
			add_triangle(&plant->mesh, material, b, d, c);
		}
	}
}

// A stump: its bark round it from a little under the ground up to its top
// (the recipe's bark), swelling in ribs at its foot over its roots (bark
// tubes out over the ground, down into it at their ends). Sawn: its top
// flat (a little slanted), its end's picture on it, the bark's edge in it.
// Broken: its top jagged, splinters standing up round it; hollow, the
// wood's picture down its inside to a rotten bottom (its end's picture),
// a thin wall of it across between the bark and the hollow at the top;
// else a broken top, lower in its middle, of the wood
static void grow_stump(plant_t *plant)
{
	const plant_stump_t *stump = &plant->stump;
	stump_shape_t shape;
	bool sawn = stump->sawn != 0;
	float jagged = sawn ? 0.0f : fminf(fmaxf(stump->jagged, 0.0f), 0.9f);
	float hollow = sawn ? 0.0f : fminf(fmaxf(stump->hollow, 0.0f), 0.9f);
	int root_count = stump->roots < 0 ? 0 : (stump->roots > STUMP_MAX_ROOTS ? STUMP_MAX_ROOTS : stump->roots);
	float reach = stump->root_reach > 0.0f ? fminf(stump->root_reach, 8.0f) : 2.0f;
	float slant = stump->slant > 0.0f ? fminf(stump->slant, 1.0f) : 0.08f;
	float slant_turn = random_between(0.0f, 2.0f * PI_F);
	const cell_place_t *end_place = plant->fruit_count > 0 ? &plant->fruits[0] : NULL;
	const cell_place_t *wood_place = plant->fruit_count > 1 ? &plant->fruits[1] : end_place;
	static vec3 grid[STUMP_RINGS + 1][STUMP_SIDES + 1];
	static vec3 inner[STUMP_RINGS + 1][STUMP_SIDES + 1];
	static vec3 floor_points[STUMP_FLOOR_RINGS + 1][STUMP_SIDES + 1];
	float top[STUMP_SIDES + 1];
	float bottom_y = -0.06f;
	int spike_count = 8 + random_index(8);
	float spike_angle[STUMP_MAX_SPIKES];
	float spike_height[STUMP_MAX_SPIKES];
	float spike_width[STUMP_MAX_SPIKES];

	memset(&shape, 0, sizeof(shape));
	shape.height = plant->height;
	shape.radius = stump->radius > 0.0f ? fminf(stump->radius, 3.0f) : 0.25f;
	shape.flare = fminf(fmaxf(stump->flare, 0.0f), 1.5f);
	shape.furrows = fminf(fmaxf(stump->furrows, 0.0f), 1.0f);
	shape.seed = (uint32_t)(random_unit() * 1000000.0f);
	{
		float lean = fminf(fmaxf(stump->lean, 0.0f), 45.0f) * PI_F / 180.0f;
		float lean_turn = random_between(0.0f, 2.0f * PI_F);

		shape.lean_x = tanf(lean) * cosf(lean_turn);
		shape.lean_z = tanf(lean) * sinf(lean_turn);
	}
	// The ribs at its foot: over its roots, or (none) a few of their own
	shape.lobe_count = root_count > 0 ? root_count : 5;
	{
		float turn = random_between(0.0f, 2.0f * PI_F);

		for (int n = 0; n < shape.lobe_count; n++)
		{
			shape.lobe_angle[n] = turn + 2.0f * PI_F * ((float)n + random_between(-0.3f, 0.3f)) / (float)shape.lobe_count;
			shape.lobe_size[n] = random_between(0.6f, 1.2f);
		}
	}
	for (int m = 0; m < spike_count; m++)
	{
		spike_angle[m] = random_between(0.0f, 2.0f * PI_F);
		// (splinters: a few big and tall, of their own widths, most of them
		// small; bunched to one side more than round evenly)
		spike_height[m] = m < 3 ? random_between(0.6f, 1.0f) : powf(random_unit(), 1.6f) * 0.7f;
		spike_width[m] = m < 3 ? random_between(6.0f, 40.0f) : random_between(40.0f, 400.0f);
		if (m > 0 && random_unit() < 0.6f)
		{
			spike_angle[m] = spike_angle[0] + random_between(-1.2f, 1.2f);
		}
	}
	plant->trunk_reference = shape.radius;
	plant->mesh.plant_random = hash_unit(shape.seed);
	plant->mesh.plant_extra = 1.0f;
	plant->mesh.plant_along = 0.0f;
	// Its top round it: level (sawn: a little slanted) or jagged
	for (int k = 0; k <= STUMP_SIDES; k++)
	{
		float angle = 2.0f * PI_F * (float)(k % STUMP_SIDES) / (float)STUMP_SIDES;

		if (sawn)
		{
			top[k] = shape.height + slant * stump_radius(&shape, angle, shape.height) * cosf(angle - slant_turn);
		}
		else
		{
			float spikes = 0.0f;

			for (int m = 0; m < spike_count; m++)
			{
				spikes = fmaxf(spikes, spike_height[m] * powf(fmaxf(cosf(angle - spike_angle[m]), 0.0f), spike_width[m]));
			}
			// (the break's line ragged: fibres torn at their own heights)
			spikes += 0.2f * (mushroom_noise(cosf(angle) * 4.0f + 3.0f, sinf(angle) * 4.0f, shape.seed + 2u) - 0.5f);
			spikes += 0.12f * fabsf(mushroom_noise(cosf(angle) * 22.0f + 7.0f, sinf(angle) * 22.0f, shape.seed + 5u) - 0.5f) * 2.0f;
			spikes += 0.05f * (hash_unit((uint32_t)k * 2654435761u + shape.seed) - 0.5f);
			top[k] = shape.height * (1.0f - jagged * (1.0f - fminf(fmaxf(spikes, 0.0f), 1.0f)));
		}
	}
	// The bark: the grid's points, then its vertices (the rows closer
	// together low down, where it swells)
	for (int i = 0; i <= STUMP_RINGS; i++)
	{
		float t = powf((float)i / (float)STUMP_RINGS, 1.35f);

		for (int k = 0; k <= STUMP_SIDES; k++)
		{
			float angle = 2.0f * PI_F * (float)(k % STUMP_SIDES) / (float)STUMP_SIDES;
			float y = bottom_y + t * (top[k] - bottom_y);
			float r = stump_radius(&shape, angle, y);

			grid[i][k] = add(stump_middle(&shape, y), v3(cosf(angle) * r, 0.0f, sinf(angle) * r));
		}
	}
	{
		uint32_t first = (uint32_t)plant->mesh.vertex_count;
		float circumference = 2.0f * PI_F * shape.radius;
		int around_repeats = (int)(circumference / plant->bark_meters + 0.5f);
		float along[STUMP_SIDES + 1];

		around_repeats = around_repeats < 1 ? 1 : around_repeats;
		memset(along, 0, sizeof(along));
		for (int i = 0; i <= STUMP_RINGS; i++)
		{
			for (int k = 0; k <= STUMP_SIDES; k++)
			{
				vec3 normal = grid_normal(grid, STUMP_RINGS, i, k, true, stump_middle(&shape, grid[i][k].y));
				vec3 round_way = sub(grid[i][k < STUMP_SIDES ? k + 1 : 1], grid[i][k > 0 ? k - 1 : STUMP_SIDES - 1]);

				if (i > 0)
				{
					vec3 step = sub(grid[i][k], grid[i - 1][k]);

					along[k] += sqrtf(dot(step, step));
				}
				// (the moss goes by its thickness: most low down)
				plant->mesh.plant_extra = 1.0f - 0.5f * smooth_step(0.0f, 0.5f * shape.height + 0.1f, grid[i][k].y);
				add_vertex(&plant->mesh, grid[i][k], normal, round_way, v3(0.0f, 1.0f, 0.0f), (float)around_repeats * (float)k / (float)STUMP_SIDES,
					along[k] / plant->bark_meters);
				// (darker low down: damp, earthy)
				shade_vertices(&plant->mesh, (uint32_t)plant->mesh.vertex_count - 1u, 1u, 0.6f + 0.4f * smooth_step(-0.02f, 0.18f, grid[i][k].y));
			}
		}
		plant->mesh.plant_extra = 1.0f;
		grid_triangles(plant, MATERIAL_TRUNK, first, STUMP_RINGS, true);
	}
	if (end_place != NULL && sawn)
	{
		// The cut: flat across the top ring, slanted with it
		vec3 middle = stump_middle(&shape, shape.height);
		vec3 normal = normalized(v3(-slant * cosf(slant_turn), 1.0f, -slant * sinf(slant_turn)));

		stump_disc(plant, middle, grid[STUMP_RINGS], end_place, normal, 0.94f);
	}
	else if (!sawn && (wood_place != NULL || plant->stump_wood))
	{
		// (the wood: its own textures, tiling, on the branches' material;
		// else the second fruit picture, once round)
		int wood_material = plant->stump_wood ? MATERIAL_BARK : MATERIAL_FRUIT;
		float wood_tile = plant->wood_meters;
		const int inner_rings = 16;
		float lowest = shape.height;
		// (solid: a thin shell of splinters round a broken core just under
		// the lowest of its top, the core's face the end's picture; hollow:
		// the shell its rotten wall, down to a bottom further in)
		float shell = hollow > 0.0f ? hollow : 0.76f;
		float hollow_bottom;

		for (int k = 0; k <= STUMP_SIDES; k++)
		{
			lowest = fminf(lowest, top[k]);
		}
		hollow_bottom = hollow > 0.0f ? shape.height * random_between(0.15f, 0.35f) : lowest - 0.02f - shape.radius * 0.06f;
		{
			// The hollow: its wall down from the top's ring (a little in
			// from the bark: the wall's thickness) to its bottom
			for (int i = 0; i <= inner_rings; i++)
			{
				float t = (float)i / (float)inner_rings;

				for (int k = 0; k <= STUMP_SIDES; k++)
				{
					float angle = 2.0f * PI_F * (float)(k % STUMP_SIDES) / (float)STUMP_SIDES;
					float y = top[k] - 0.01f + t * (hollow_bottom - top[k] + 0.01f);
					// (grooves down it along the fibres, torn)
					float groove = 1.0f - fabsf(mushroom_noise(cosf(angle) * 14.0f + 2.0f, sinf(angle) * 14.0f + y * 1.5f, shape.seed + 12u) - 0.5f) * 2.0f;
					float r = stump_radius(&shape, angle, y) * shell * (1.0f + (hollow > 0.0f ? 0.25f : 0.06f)
						* (mushroom_noise(cosf(angle) * 2.0f + y * 3.0f, sinf(angle) * 2.0f, shape.seed + 3u) - 0.5f)) * (1.0f + 0.05f * groove * groove);

					// (rows from the bottom up, as the bark's)
					inner[inner_rings - i][k] = add(stump_middle(&shape, y), v3(cosf(angle) * r, 0.0f, sinf(angle) * r));
				}
			}
			{
				uint32_t first = (uint32_t)plant->mesh.vertex_count;

				for (int i = 0; i <= inner_rings; i++)
				{
					for (int k = 0; k <= STUMP_SIDES; k++)
					{
						vec3 normal = grid_normal(inner, inner_rings, i, k, false, stump_middle(&shape, inner[i][k].y));
						float u;
						float v;

						if (plant->stump_wood)
						{
							// (round it in meters, its fibers up it)
							u = 2.0f * PI_F * shape.radius * shell * (float)k / (float)STUMP_SIDES / wood_tile;
							v = inner[i][k].y / wood_tile;
						}
						else
						{
							u = wood_place->uv[0] + (wood_place->uv[2] - wood_place->uv[0]) * (float)k / (float)STUMP_SIDES;
							v = wood_place->uv[3] + (wood_place->uv[1] - wood_place->uv[3]) * (float)i / (float)inner_rings;
						}

						add_vertex(&plant->mesh, inner[i][k], normal, v3(-sinf(2.0f * PI_F * (float)k / (float)STUMP_SIDES), 0.0f,
							cosf(2.0f * PI_F * (float)k / (float)STUMP_SIDES)), v3(0.0f, 1.0f, 0.0f), u, v);
					}
				}
				grid_triangles(plant, wood_material, first, inner_rings, false);
			}
			// The wall across at the top: the bark's lip first (its own
			// thickness, broken a little lower than the wood, the bark's
			// textures), then the wood from it in to the hollow
			{
				vec3 lip[STUMP_SIDES + 1];
				float bark_thickness = fminf(0.025f, shape.radius * 0.08f);
				// (the picture along the break by how far along it, up and
				// down the splinters' sides too, and across it by the wall's
				// width: never stretched where it runs steep)
				float ring_length[STUMP_SIDES + 1];

				ring_length[0] = 0.0f;
				for (int k = 1; k <= STUMP_SIDES; k++)
				{
					vec3 step = sub(grid[STUMP_RINGS][k], grid[STUMP_RINGS][k - 1]);

					ring_length[k] = ring_length[k - 1] + sqrtf(dot(step, step));
				}

				for (int k = 0; k <= STUMP_SIDES; k++)
				{
					vec3 in_way = sub(inner[inner_rings][k], grid[STUMP_RINGS][k]);
					float in_length = sqrtf(dot(in_way, in_way));
					float share = in_length > 1e-5f ? fminf(bark_thickness / in_length, 0.45f) : 0.0f;

					lip[k] = add(grid[STUMP_RINGS][k], scale(in_way, share));
					lip[k].y -= 0.006f + 0.006f * hash_unit((uint32_t)k * 747796405u + shape.seed);
				}
				for (int strip = 0; strip < 2; strip++)
				{
					uint32_t first = (uint32_t)plant->mesh.vertex_count;
					int material = strip == 0 ? MATERIAL_TRUNK : wood_material;

					for (int j = 0; j < 2; j++)
					{
						for (int k = 0; k <= STUMP_SIDES; k++)
						{
							vec3 from = strip == 0 ? grid[STUMP_RINGS][k] : lip[k];
							vec3 to = strip == 0 ? lip[k] : inner[inner_rings][k];
							vec3 point = j == 0 ? from : to;
							vec3 across = sub(to, from);
							vec3 round_way = sub(grid[STUMP_RINGS][k < STUMP_SIDES ? k + 1 : 1], grid[STUMP_RINGS][k > 0 ? k - 1 : STUMP_SIDES - 1]);
							vec3 normal = cross(across, round_way);
							float u;
							float v;

							if (strip == 0 || plant->stump_wood)
							{
								float tile = strip == 0 ? plant->bark_meters : wood_tile;
								float width = (float)j * sqrtf(dot(across, across));

								u = ring_length[k] / tile;
								v = ((float)strip * 0.37f + width) / tile;
							}
							else
							{
								u = wood_place->uv[0] + (wood_place->uv[2] - wood_place->uv[0]) * (float)k / (float)STUMP_SIDES;
								v = wood_place->uv[1] + (wood_place->uv[3] - wood_place->uv[1]) * 0.25f * (float)j;
							}
							if (dot(normal, normal) < 1e-14f)
							{
								normal = v3(0.0f, 1.0f, 0.0f);
							}
							if (normal.y < 0.0f)
							{
								normal = scale(normal, -1.0f);
							}
							add_vertex(&plant->mesh, point, normalized(normal), round_way, across, u, v);
						}
					}
					for (int k = 0; k < STUMP_SIDES; k++)
					{
						uint32_t a = first + (uint32_t)k;
						uint32_t b = a + 1;
						uint32_t c = a + (uint32_t)(STUMP_SIDES + 1);
						uint32_t d = c + 1;

						add_triangle(&plant->mesh, material, a, c, b);
						add_triangle(&plant->mesh, material, b, c, d);
					}
				}
			}
			// Its bottom (solid: the broken core): rough, of the wood (or the
			// end's picture, without the wood's textures)
			if (plant->stump_wood)
			{
				stump_floor(plant, floor_points, stump_middle(&shape, hollow_bottom), inner[0], NULL, wood_tile, shape.radius * 0.12f,
					shape.seed + 7u);
			}
			else if (end_place != NULL)
			{
				stump_disc(plant, stump_middle(&shape, hollow_bottom), inner[0], end_place, v3(0.0f, 1.0f, 0.0f), 0.84f * shell);
			}
		}
	}
	// The roots: flat, wide, half under the ground; out of the ribs at its
	// foot (starting in them, as thick as they are), wandering out and
	// thinning, knobbly, down into the ground at their ends
	for (int n = 0; n < root_count; n++)
	{
		const int root_rings = 18;
		const int root_sides = 12;
		float size = shape.lobe_size[n];
		float angle = shape.lobe_angle[n];
		float length = shape.radius * reach * random_between(0.7f, 1.2f) * size;
		float thick = shape.radius * 0.42f * size;
		vec3 centers[18];
		vec3 ways[18];
		float widths[18];
		float heights[18];
		float along = 0.0f;
		uint32_t first = (uint32_t)plant->mesh.vertex_count;
		int around_repeats = (int)fmaxf(roundf(2.0f * PI_F * thick / plant->bark_meters), 1.0f);

		for (int i = 0; i < root_rings; i++)
		{
			float t = (float)i / (float)(root_rings - 1);
			float turn = angle + 0.45f * (mushroom_noise(t * 2.5f, (float)n * 5.0f, shape.seed + 4u) - 0.5f) * t;
			float out = shape.radius * 0.35f + length * t;
			float knob = 1.0f + 0.12f * (mushroom_noise(t * 9.0f + (float)n * 3.0f, 2.0f, shape.seed + 13u) - 0.5f);

			widths[i] = fmaxf(thick * (1.0f - 0.85f * powf(t, 0.75f)), 0.01f) * knob;
			heights[i] = widths[i] * (0.55f - 0.15f * t);
			// (its middle at the ground or a little over it near the trunk,
			// sinking under it as it goes: half buried)
			centers[i] = v3(cosf(turn) * out, heights[i] * (0.5f - 1.6f * t) + thick * 0.35f * powf(1.0f - t, 3.0f) - 0.03f * t * t, sinf(turn) * out);
		}
		for (int i = 0; i < root_rings; i++)
		{
			ways[i] = normalized(sub(centers[i < root_rings - 1 ? i + 1 : i], centers[i > 0 ? i - 1 : i]));
		}
		for (int i = 0; i < root_rings; i++)
		{
			vec3 side_way = normalized(cross(v3(0.0f, 1.0f, 0.0f), ways[i]));
			vec3 up_way = normalized(cross(ways[i], side_way));

			if (i > 0)
			{
				along += sqrtf(dot(sub(centers[i], centers[i - 1]), sub(centers[i], centers[i - 1])));
			}
			for (int k = 0; k <= root_sides; k++)
			{
				float a = 2.0f * PI_F * (float)k / (float)root_sides;
				vec3 point = add(centers[i], add(scale(side_way, cosf(a) * widths[i]), scale(up_way, sinf(a) * heights[i])));
				vec3 normal = normalized(add(scale(side_way, cosf(a) / widths[i]), scale(up_way, sinf(a) / heights[i])));
				vec3 round_way = add(scale(side_way, -sinf(a)), scale(up_way, cosf(a)));

				plant->mesh.plant_extra = 1.0f;
				add_vertex(&plant->mesh, point, normal, round_way, ways[i], (float)around_repeats * (float)k / (float)root_sides, along / plant->bark_meters);
				shade_vertices(&plant->mesh, (uint32_t)plant->mesh.vertex_count - 1u, 1u, 0.6f + 0.4f * smooth_step(-0.02f, 0.12f, point.y));
			}
		}
		for (int i = 0; i < root_rings - 1; i++)
		{
			for (int k = 0; k < root_sides; k++)
			{
				uint32_t a = first + (uint32_t)(i * (root_sides + 1) + k);
				uint32_t b = a + 1;
				uint32_t c = a + (uint32_t)(root_sides + 1);
				uint32_t d = c + 1;

				// (round from the side over the top: facing out)
				add_triangle(&plant->mesh, MATERIAL_TRUNK, a, b, c);
				add_triangle(&plant->mesh, MATERIAL_TRUNK, b, d, c);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Logs (the kind log): a fallen trunk lying on the ground

static const struct { const char *name; size_t offset; bool whole; } log_fields[] =
{
	{ "length", offsetof(plant_log_t, length), false },
	{ "radius", offsetof(plant_log_t, radius), false },
	{ "taper", offsetof(plant_log_t, taper), false },
	{ "bend", offsetof(plant_log_t, bend), false },
	{ "base", offsetof(plant_log_t, base), true },
	{ "tip", offsetof(plant_log_t, tip), true },
	{ "jagged", offsetof(plant_log_t, jagged), false },
	{ "hollow", offsetof(plant_log_t, hollow), false },
	{ "stubs", offsetof(plant_log_t, stubs), true },
	{ "stub_length", offsetof(plant_log_t, stub_length), false },
	{ "branches", offsetof(plant_log_t, branches), true },
	{ "branch_length", offsetof(plant_log_t, branch_length), false },
	{ "bark_loss", offsetof(plant_log_t, bark_loss), false },
	{ "furrows", offsetof(plant_log_t, furrows), false },
	{ "sink", offsetof(plant_log_t, sink), false },
};

bool plant_log_set(plant_log_t *log, const char *key, const char *value)
{
	for (size_t f = 0; f < sizeof(log_fields) / sizeof(log_fields[0]); f++)
	{
		if (strcmp(log_fields[f].name, key) == 0)
		{
			char *target = (char *)log + log_fields[f].offset;

			if (log_fields[f].whole)
			{
				*(int *)(void *)target = (int)strtol(value, NULL, 10);
			}
			else
			{
				*(float *)(void *)target = strtof(value, NULL);
			}
			log->given = true;
			return true;
		}
	}
	return false;
}

static void log_save(FILE *file, const plant_log_t *log)
{
	if (!log->given)
	{
		return;
	}
	for (size_t f = 0; f < sizeof(log_fields) / sizeof(log_fields[0]); f++)
	{
		const char *source = (const char *)log + log_fields[f].offset;

		if (log_fields[f].whole)
		{
			fprintf(file, "log_%s = %d\n", log_fields[f].name, *(const int *)(const void *)source);
		}
		else
		{
			fprintf(file, "log_%s = %g\n", log_fields[f].name, (double)*(const float *)(const void *)source);
		}
	}
}

static const struct
{
	const char *name;
	size_t offset;
	bool whole;
} cactus_fields[] =
{
	{ "form", offsetof(plant_cactus_t, form), true },
	{ "stems", offsetof(plant_cactus_t, stems), true },
	{ "stem_lean", offsetof(plant_cactus_t, stem_lean), false },
	{ "stem_curve", offsetof(plant_cactus_t, stem_curve), false },
	{ "radius", offsetof(plant_cactus_t, radius), false },
	{ "ribs", offsetof(plant_cactus_t, ribs), true },
	{ "rib_depth", offsetof(plant_cactus_t, rib_depth), false },
	{ "arms", offsetof(plant_cactus_t, arms), true },
	{ "arm_from", offsetof(plant_cactus_t, arm_from), false },
	{ "arm_length", offsetof(plant_cactus_t, arm_length), false },
	{ "arm_radius", offsetof(plant_cactus_t, arm_radius), false },
	{ "levels", offsetof(plant_cactus_t, levels), true },
	{ "children", offsetof(plant_cactus_t, children), true },
	{ "segment_length", offsetof(plant_cactus_t, segment_length), false },
	{ "segment_width", offsetof(plant_cactus_t, segment_width), false },
	{ "segment_thickness", offsetof(plant_cactus_t, segment_thickness), false },
	{ "spine_size", offsetof(plant_cactus_t, spine_size), false },
	{ "spine_spacing", offsetof(plant_cactus_t, spine_spacing), false },
	{ "spines_standing", offsetof(plant_cactus_t, spines_standing), true },
	{ "tubercles", offsetof(plant_cactus_t, tubercles), false },
	{ "flowers", offsetof(plant_cactus_t, flowers), true },
	{ "flowers_along", offsetof(plant_cactus_t, flowers_along), true },
	{ "flower_size", offsetof(plant_cactus_t, flower_size), false },
	{ "fruits", offsetof(plant_cactus_t, fruits), true },
	{ "fruit_size", offsetof(plant_cactus_t, fruit_size), false },
};

bool plant_cactus_set(plant_cactus_t *cactus, const char *key, const char *value)
{
	for (size_t f = 0; f < sizeof(cactus_fields) / sizeof(cactus_fields[0]); f++)
	{
		if (strcmp(cactus_fields[f].name, key) == 0)
		{
			char *target = (char *)cactus + cactus_fields[f].offset;

			if (cactus_fields[f].whole)
			{
				*(int *)(void *)target = (int)strtol(value, NULL, 10);
			}
			else
			{
				*(float *)(void *)target = strtof(value, NULL);
			}
			cactus->given = true;
			return true;
		}
	}
	return false;
}

static void cactus_save(FILE *file, const plant_cactus_t *cactus)
{
	if (!cactus->given)
	{
		return;
	}
	for (size_t f = 0; f < sizeof(cactus_fields) / sizeof(cactus_fields[0]); f++)
	{
		const char *source = (const char *)cactus + cactus_fields[f].offset;

		if (cactus_fields[f].whole)
		{
			fprintf(file, "cactus_%s = %d\n", cactus_fields[f].name, *(const int *)(const void *)source);
		}
		else
		{
			fprintf(file, "cactus_%s = %g\n", cactus_fields[f].name, (double)*(const float *)(const void *)source);
		}
	}
}

#define CACTUS_MAX_RINGS 96
#define CACTUS_MAX_SIDES 96
#define CACTUS_MAX_SPOTS 256

// Where a cactus's flowers and fruit may go: a point on it and the way
// out of it there
typedef struct
{
	vec3 points[CACTUS_MAX_SPOTS];
	vec3 ways[CACTUS_MAX_SPOTS];
	int count;
} cactus_spots_t;

static void cactus_spot(cactus_spots_t *spots, vec3 point, vec3 way)
{
	if (spots->count < CACTUS_MAX_SPOTS)
	{
		spots->points[spots->count] = point;
		spots->ways[spots->count] = normalized(way);
		spots->count++;
	}
	else
	{
		// (full: one of them, at random, given up for it)
		int index = random_index(CACTUS_MAX_SPOTS);

		spots->points[index] = point;
		spots->ways[index] = normalized(way);
	}
}

// A ribbed body along a path (a column, a barrel, an arm, a joint): round
// each point its ring, the ribs out and the valleys in between; its foot and
// its top closed where their radii are none (a point there). Its skin the
// bark (one rib across the picture, the crest its middle, the length
// bark_meters up it); spine cards on the crests every spine_spacing; the
// crests near its top, its top's way, the flowers' spots
static void cactus_body(plant_t *plant, const vec3 *points, const float *radii, int count, int ribs, float rib_depth, cactus_spots_t *top_spots)
{
	const plant_cactus_t *cactus = &plant->cactus;
	static vec3 grid[CACTUS_MAX_RINGS][CACTUS_MAX_SIDES + 1];
	static vec3 sides_out[CACTUS_MAX_RINGS][CACTUS_MAX_SIDES + 1];
	static uint32_t indices[CACTUS_MAX_RINGS][CACTUS_MAX_SIDES + 1];
	vec3 directions[CACTUS_MAX_RINGS];
	vec3 side;
	float along[CACTUS_MAX_RINGS];
	// (many ribs: a crest and a valley each, sharp as a saguaro's are; few:
	// rounded, four sides each)
	float tubercles = fminf(fmaxf(cactus->tubercles, 0.0f), 1.0f);
	int per_rib = (ribs >= 12 && radii[count / 2 > 0 ? count / 2 : 0] < 0.15f) || tubercles > 0.0f ? 2 : 4;
	int sides = ribs * per_rib;
	float spine_size = cactus->spine_size;
	float spine_spacing = cactus->spine_spacing > 0.0f ? cactus->spine_spacing : 0.05f;
	float next_spines[CACTUS_MAX_SIDES];

	count = count < CACTUS_MAX_RINGS ? count : CACTUS_MAX_RINGS;
	if (sides > CACTUS_MAX_SIDES)
	{
		per_rib = CACTUS_MAX_SIDES / ribs > 0 ? CACTUS_MAX_SIDES / ribs : 1;
		sides = ribs * per_rib;
	}
	if (count < 2)
	{
		return;
	}
	for (int i = 0; i < count; i++)
	{
		vec3 from = points[i > 0 ? i - 1 : 0];
		vec3 to = points[i + 1 < count ? i + 1 : count - 1];

		directions[i] = normalized(sub(to, from));
		along[i] = i == 0 ? 0.0f : along[i - 1] + sqrtf(dot(sub(points[i], points[i - 1]), sub(points[i], points[i - 1])));
	}
	// The ribs' rings, their sides carried along the path (no twist); the
	// ribs wandering a little round it as they go up, not ruled straight
	side = perpendicular(directions[0]);
	{
		float wander_phase = random_between(0.0f, 2.0f * PI_F);
		float wander = 0.35f / (float)ribs;

		for (int i = 0; i < count; i++)
		{
			vec3 other;
			float twist = wander * sinf(along[i] * 1.7f + wander_phase) + 0.5f * wander * sinf(along[i] * 4.1f + 2.0f * wander_phase);

			side = normalized(sub(side, scale(directions[i], dot(side, directions[i]))));
			other = cross(directions[i], side);
			for (int k = 0; k <= sides; k++)
			{
				float angle = 2.0f * PI_F * (float)k / (float)sides + twist * 2.0f * PI_F;
			// (a rib's crest at every fourth side, its valley halfway)
				float rib = 0.5f - 0.5f * cosf((angle - twist * 2.0f * PI_F) * (float)ribs);
				// (the crests sharper, the valleys wider: pleats, not a
				// wave)
				float pleat = powf(rib, 0.6f);
				float radius = radii[i] * (1.0f - rib_depth * pleat);

				// (knobs up each crest, every spine_spacing, rib to rib a
				// half step apart: a cholla's tubercles, a spine cluster
				// on each)
				if (tubercles > 0.0f)
				{
					int rib_index = (int)floorf((float)k / (float)per_rib + 0.5f);
					float knob = 0.5f + 0.5f * cosf(2.0f * PI_F * (along[i] / spine_spacing + 0.5f * (float)(rib_index & 1)));

					radius *= 1.0f + tubercles * 0.6f * (1.0f - pleat) * (knob - 0.5f);
				}
				vec3 out = add(scale(side, cosf(angle)), scale(other, sinf(angle)));

				sides_out[i][k] = out;
				grid[i][k] = add(points[i], scale(out, radius));
			}
		}
	}
	plant->mesh.plant_along = 0.0f;
	plant->mesh.plant_extra = 0.0f;
	for (int i = 0; i < count; i++)
	{
		for (int k = 0; k <= sides; k++)
		{
			int left = k > 0 ? k - 1 : sides - 1;
			int right = k < sides ? k + 1 : 1;
			vec3 around = sub(grid[i][right], grid[i][left]);
			vec3 up = sub(grid[i + 1 < count ? i + 1 : i][k], grid[i > 0 ? i - 1 : i][k]);
			vec3 normal = cross(around, up);

			// (at a closed end the ring is a point: the way out of the
			// path there, and along it at the very ends)
			if (dot(normal, normal) < 1e-12f || radii[i] < 1e-4f)
			{
				normal = i == 0 ? scale(directions[0], -1.0f) : (i == count - 1 ? directions[count - 1] : sides_out[i][k]);
			}
			normal = normalized(normal);
			if (dot(normal, sides_out[i][k]) < 0.0f && radii[i] >= 1e-4f)
			{
				normal = scale(normal, -1.0f);
			}
			indices[i][k] = add_vertex(&plant->mesh, grid[i][k], normal, normalized(around), directions[i], (float)ribs * (float)k / (float)sides + 0.5f,
				along[i] / plant->bark_meters);
		}
	}
	for (int i = 0; i + 1 < count; i++)
	{
		for (int k = 0; k < sides; k++)
		{
			vec3 out = sides_out[i][k];

			if (radii[i] >= 1e-4f || radii[i + 1] >= 1e-4f)
			{
				facing_triangle(&plant->mesh, MATERIAL_TRUNK, indices[i][k], indices[i][k + 1], indices[i + 1][k + 1], out);
				facing_triangle(&plant->mesh, MATERIAL_TRUNK, indices[i][k], indices[i + 1][k + 1], indices[i + 1][k], out);
			}
		}
	}
	// The spine clusters: cards flat on the crests, a little out
	for (int k = 0; k < sides; k++)
	{
		// (on the knobs' tops, if it has knobs)
		next_spines[k] = tubercles > 0.0f ? spine_spacing * (1.0f + 0.5f * (float)((int)floorf((float)k / (float)per_rib + 0.5f) & 1))
			: random_between(0.0f, spine_spacing);
	}
	if (spine_size > 0.0f && plant->leaf_count > 0)
	{
		for (int i = 1; i + 1 < count; i++)
		{
			for (int k = 0; k < sides; k += per_rib)
			{
				vec3 out;
				vec3 across;
				const cell_place_t *place;

				if (along[i] < next_spines[k] || radii[i] < spine_size * 0.5f)
				{
					continue;
				}
				next_spines[k] = tubercles > 0.0f ? next_spines[k] + spine_spacing : along[i] + spine_spacing * random_between(0.85f, 1.15f);
				out = normalized(sub(grid[i][k], points[i]));
				across = normalized(cross(out, directions[i]));
				place = &plant->leaves[random_index(plant->leaf_count)];
				if (cactus->spines_standing)
				{
					// (two cards crossed, standing out of it from their
					// feet: the spines fan out from the picture's foot)
					vec3 lit = normalized(add(out, v3(0.0f, 0.6f, 0.0f)));

					add_picture(&plant->mesh, sub(grid[i][k], scale(out, spine_size * 0.05f)), out, directions[i], spine_size, lit, place);
					add_picture(&plant->mesh, sub(grid[i][k], scale(out, spine_size * 0.05f)), out, across, spine_size, lit, place);
				}
				else
				{
					add_picture(&plant->mesh, add(grid[i][k], add(scale(out, spine_size * 0.15f), scale(directions[i], -spine_size * 0.5f))), directions[i], across,
						spine_size, out, place);
				}
			}
		}
	}
	// Its flower spots: round the crests near its top, facing out and up;
	// or (flowers_along) on its crests from a third up it
	if (top_spots != NULL && cactus->flowers_along && along[count - 1] > 0.0f)
	{
		for (int i = 1; i < count; i += 2)
		{
			if (along[i] < along[count - 1] * 0.3f || radii[i] < 1e-4f)
			{
				continue;
			}
			for (int k = 0; k < sides; k += per_rib * 2)
			{
				cactus_spot(top_spots, grid[i][k], add(sides_out[i][k], scale(directions[i], 0.5f)));
			}
		}
	}
	else if (top_spots != NULL)
	{
		for (int i = count - 1; i >= 0 && along[count - 1] - along[i] < fmaxf(radii[0], 0.04f) * 1.2f; i--)
		{
			for (int k = 0; k < sides; k += per_rib)
			{
				if (radii[i] > 1e-4f)
				{
					cactus_spot(top_spots, grid[i][k], add(sides_out[i][k], scale(directions[count - 1], 1.2f)));
				}
			}
		}
	}
}

// A column's (or an arm's) rings: from foot up its path, a little round at
// its foot, its top a dome
static int cactus_column_rings(vec3 foot, vec3 way, float length, float radius, float bend, vec3 *points, float *radii, vec3 bow)
{
	// (a ring every radius: its girth changes up it)
	int body = (int)fminf(fmaxf(length / fmaxf(radius, 0.01f), 4.0f), 48.0f);
	const int dome = 6;
	vec3 sway = scale(perpendicular(way), bend * length);
	int count = 0;
	float bulge_phase = random_between(0.0f, 2.0f * PI_F);

	for (int i = 0; i <= body; i++)
	{
		float t = (float)i / (float)body;
		// (bowed: out from the foot over its lowest third, then on up)
		float bowing = 1.0f - powf(1.0f - fminf(t / 0.35f, 1.0f), 2.0f);
		vec3 point = add(add(add(foot, scale(way, (length - radius) * t)), scale(sway, t * t)), scale(bow, bowing));

		points[count] = point;
		// (a little narrower at the foot, where it sits; fullest a third up,
		// narrowing slowly to its top; a slow swell and pinch along it,
		// the wet years and the dry)
		radii[count] = radius * (0.86f + 0.14f * smooth_step(0.0f, 0.12f, t)) * (1.04f - 0.14f * smooth_step(0.3f, 1.0f, t))
			* (1.0f + 0.035f * sinf(t * length * 2.3f + bulge_phase));
		count++;
	}
	{
		vec3 top = points[count - 1];
		vec3 top_way = normalized(add(way, scale(sway, 2.0f / fmaxf(length, 0.01f))));
		float top_radius = radii[count - 1];

		for (int i = 1; i <= dome; i++)
		{
			float angle = 0.5f * PI_F * (float)i / (float)dome;

			// (a blunt dome, a little pointed)
			points[count] = add(top, scale(top_way, top_radius * powf(sinf(angle), 0.8f) * 1.05f));
			radii[count] = i == dome ? 0.0f : top_radius * cosf(angle);
			count++;
		}
	}
	return count;
}

// A pad (a prickly pear's): a flattened oval from foot along way, its
// faces across normal; its skin the bark laid flat over both faces. Its
// rim's top half, the next pads' and the flowers' spots
static void cactus_pad(plant_t *plant, vec3 foot, vec3 way, vec3 normal, float length, float width, float thickness, int level, cactus_spots_t *spots)
{
	const plant_cactus_t *cactus = &plant->cactus;
	const int around = 14;
	const int across_rows = 4;
	vec3 side = normalized(cross(normal, way));
	vec3 middle = add(foot, scale(way, length * 0.5f));
	float half_length = length * 0.5f;
	float half_width = width * 0.5f;
	float half_thickness = thickness * 0.5f;
	uint32_t rows[7][19];
	int levels = cactus->levels > 0 ? cactus->levels : 3;
	int children_most = cactus->children > 0 ? cactus->children : 3;

	plant->mesh.plant_along = 0.0f;
	plant->mesh.plant_extra = 0.0f;
	for (int r = 0; r <= across_rows; r++)
	{
		// (from one face's middle over the rim to the other's)
		float lift = -0.5f * PI_F + PI_F * (float)r / (float)across_rows;

		for (int k = 0; k <= around; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)around;
			// (an egg: its foot narrower, its top round)
			float narrow = 1.0f - 0.25f * smooth_step(0.0f, 1.0f, -cosf(angle));
			float x = sinf(angle) * cosf(lift) * half_width * narrow;
			float y = cosf(angle) * cosf(lift) * half_length;
			float z = sinf(lift) * half_thickness;
			vec3 point = add(middle, add(add(scale(side, x), scale(way, y)), scale(normal, z)));
			vec3 out = normalized(add(add(scale(side, x / (half_width * half_width * narrow)), scale(way, y / (half_length * half_length))),
				scale(normal, z / (half_thickness * half_thickness))));

			rows[r][k] = add_vertex(&plant->mesh, point, out, side, way, x / plant->bark_meters, y / plant->bark_meters);
		}
	}
	for (int r = 0; r < across_rows; r++)
	{
		for (int k = 0; k < around; k++)
		{
			vec3 out = add(scale(normal, sinf(-0.5f * PI_F + PI_F * ((float)r + 0.5f) / (float)across_rows)),
				add(scale(side, sinf(2.0f * PI_F * ((float)k + 0.5f) / (float)around)), scale(way, cosf(2.0f * PI_F * ((float)k + 0.5f) / (float)around))));

			facing_triangle(&plant->mesh, MATERIAL_TRUNK, rows[r][k], rows[r][k + 1], rows[r + 1][k + 1], out);
			facing_triangle(&plant->mesh, MATERIAL_TRUNK, rows[r][k], rows[r + 1][k + 1], rows[r + 1][k], out);
		}
	}
	// Its rim's top: the flowers' and fruit's spots (on the last pads), or
	// the next pads
	if (level + 1 >= levels)
	{
		// (three spots apart along its top: a flower and a fruit side by
		// side, not one in the other)
		for (int n = 0; n < 3; n++)
		{
			float angle = (float)(n - 1) * 0.85f + random_between(-0.1f, 0.1f);
			vec3 rim_way = normalized(add(scale(way, cosf(angle)), scale(side, sinf(angle))));

			cactus_spot(spots, add(middle, add(scale(way, cosf(angle) * half_length * 0.97f), scale(side, sinf(angle) * half_width * 0.97f))),
				add(rim_way, v3(0.0f, 0.6f, 0.0f)));
		}
		return;
	}
	{
		int children = 1 + random_index(children_most);
		// (spread along its rim, each in its own share of it, the first
		// fork the widest: not one pad in another)
		float reach = level == 0 ? 1.35f : 1.15f;

		for (int c = 0; c < children; c++)
		{
			float angle = children > 1 ? -reach + 2.0f * reach * ((float)c + random_between(0.3f, 0.7f)) / (float)children : random_between(-0.4f, 0.4f);
			vec3 attach = add(middle, add(scale(way, cosf(angle) * half_length * 0.9f), scale(side, sinf(angle) * half_width * 0.9f)));
			vec3 child_way = normalized(add(add(scale(way, cosf(angle)), scale(side, sinf(angle))), v3(0.0f, 0.35f, 0.0f)));
			// (its face turned from its parent's, but not across it)
			float turn = random_between(-0.9f, 0.9f);
			vec3 child_side = normalized(cross(child_way, normal));
			vec3 child_normal = normalized(add(scale(normalized(sub(normal, scale(child_way, dot(normal, child_way)))), cosf(turn)), scale(child_side, sinf(turn))));
			float shrink = random_between(0.75f, 1.0f);

			cactus_pad(plant, sub(attach, scale(child_way, length * shrink * 0.06f)), child_way, child_normal, length * shrink, width * shrink, thickness * shrink,
				level + 1, spots);
		}
	}
}

// A joint (a cholla's) and the ones out of its tip, levels deep
static void cactus_joint(plant_t *plant, vec3 foot, vec3 way, float length, float radius, int level, cactus_spots_t *spots)
{
	const plant_cactus_t *cactus = &plant->cactus;
	int levels = cactus->levels > 0 ? cactus->levels : 3;
	int children_most = cactus->children > 0 ? cactus->children : 3;
	int ribs = cactus->ribs > 0 ? cactus->ribs : 8;
	vec3 points[40];
	float radii[40];
	int count = 0;
	// (knobbed: a ring each half knob, so the knobs show)
	int rings = cactus->tubercles > 0.0f ? (int)fminf(fmaxf(length / ((cactus->spine_spacing > 0.0f ? cactus->spine_spacing : 0.05f) * 0.5f), 6.0f), 36.0f) : 6;
	// (a little bowed, up: not a ruled tube)
	vec3 bow = normalized(sub(v3(0.0f, 1.0f, 0.0f), scale(way, way.y)));

	if (fabsf(way.y) > 0.98f)
	{
		bow = perpendicular(way);
	}
	// (round at both ends, narrower where it joins: a sausage, its foot
	// sunk in its parent)
	for (int i = 0; i <= rings; i++)
	{
		float t = (float)i / (float)rings;
		float end = fminf(t, 1.0f - t) / 0.17f;

		points[count] = add(add(foot, scale(way, length * t)), scale(bow, length * 0.08f * sinf(PI_F * t)));
		radii[count] = i == 0 || i == rings ? 0.0f
			: radius * sqrtf(fminf(fmaxf(end * (2.0f - fminf(end, 1.0f)), 0.0f), 1.0f)) * (0.85f + 0.15f * sinf(PI_F * fminf(t * 1.5f, 1.0f)));
		count++;
	}
	cactus_body(plant, points, radii, count, ribs, cactus->rib_depth > 0.0f ? cactus->rib_depth : 0.15f, NULL);
	if (level + 1 >= levels)
	{
		cactus_spot(spots, add(foot, scale(way, length)), way);
		return;
	}
	{
		// (forking, low down at least in two: a little tree of joints)
		int children = level < 2 ? 2 + random_index(children_most > 1 ? children_most - 1 : 1) : 1 + random_index(children_most);

		float first_turn = random_between(0.0f, 2.0f * PI_F);

		for (int c = 0; c < children; c++)
		{
			// (out of its side near its tip, wide, each its own way round
			// it, then a little up: a cholla spreads)
			float spread = random_between(0.8f, 1.35f);
			float turn = first_turn + 2.0f * PI_F * ((float)c + random_between(-0.2f, 0.2f)) / (float)children;
			vec3 side = perpendicular(way);
			vec3 other = cross(way, side);
			vec3 out = add(scale(side, cosf(turn)), scale(other, sinf(turn)));
			vec3 child_way = normalized(add(add(scale(way, cosf(spread)), scale(out, sinf(spread))), v3(0.0f, 0.35f, 0.0f)));
			float at = c == 0 ? 0.92f : random_between(0.55f, 0.9f);

			cactus_joint(plant, add(foot, add(scale(way, length * at), scale(out, radius * 0.3f))), child_way, length * random_between(0.7f, 1.0f),
				radius * random_between(0.85f, 1.0f), level + 1, spots);
		}
	}
}

// ---------------------------------------------------------------------------
// Palms (kind palm, plant_palm_t): a tall bare trunk, a crown of long
// fronds on top, dead ones hanging under it, bunches of fruit

static const struct
{
	const char *name;
	size_t offset;
	bool whole;
} palm_fields[] =
{
	{ "trunks", offsetof(plant_palm_t, trunks), true },
	{ "trunk_lean", offsetof(plant_palm_t, trunk_lean), false },
	{ "trunk_curve", offsetof(plant_palm_t, trunk_curve), false },
	{ "trunk_radius", offsetof(plant_palm_t, trunk_radius), false },
	{ "fronds", offsetof(plant_palm_t, fronds), true },
	{ "frond_length", offsetof(plant_palm_t, frond_length), false },
	{ "frond_rise", offsetof(plant_palm_t, frond_rise), false },
	{ "frond_rise_lowest", offsetof(plant_palm_t, frond_rise_lowest), false },
	{ "frond_droop", offsetof(plant_palm_t, frond_droop), false },
	{ "frond_fold", offsetof(plant_palm_t, frond_fold), false },
	{ "dead_fronds", offsetof(plant_palm_t, dead_fronds), true },
	{ "fruit_bunches", offsetof(plant_palm_t, fruit_bunches), true },
	{ "fruit_size", offsetof(plant_palm_t, fruit_size), false },
};

bool plant_palm_set(plant_palm_t *palm, const char *key, const char *value)
{
	for (size_t f = 0; f < sizeof(palm_fields) / sizeof(palm_fields[0]); f++)
	{
		if (strcmp(palm_fields[f].name, key) == 0)
		{
			char *target = (char *)palm + palm_fields[f].offset;

			if (palm_fields[f].whole)
			{
				*(int *)(void *)target = (int)strtol(value, NULL, 10);
			}
			else
			{
				*(float *)(void *)target = strtof(value, NULL);
			}
			palm->given = true;
			return true;
		}
	}
	return false;
}

static void palm_save(FILE *file, const plant_palm_t *palm)
{
	if (!palm->given)
	{
		return;
	}
	for (size_t f = 0; f < sizeof(palm_fields) / sizeof(palm_fields[0]); f++)
	{
		const char *source = (const char *)palm + palm_fields[f].offset;

		if (palm_fields[f].whole)
		{
			fprintf(file, "palm_%s = %d\n", palm_fields[f].name, *(const int *)(const void *)source);
		}
		else
		{
			fprintf(file, "palm_%s = %g\n", palm_fields[f].name, (double)*(const float *)(const void *)source);
		}
	}
}

#define PALM_FROND_POINTS 9

// One frond out of the crown at foot: out that way (level), rising so
// many radians, arching over by arch a piece, as long; a folded strip of a
// leaf picture
static void palm_frond(plant_t *plant, vec3 foot, vec3 out, float rise, float arch, float length, float fold, const cell_place_t *place)
{
	vec3 points[PALM_FROND_POINTS];
	vec3 point = foot;
	vec3 heading = normalized(add(scale(out, cosf(rise)), v3(0.0f, sinf(rise), 0.0f)));
	vec3 across = v3(-out.z, 0.0f, out.x);

	for (int k = 0; k < PALM_FROND_POINTS; k++)
	{
		points[k] = point;
		point = add(point, scale(heading, length / (float)(PALM_FROND_POINTS - 1)));
		// (bending down more out along it: the rachis stiff at its foot)
		heading = normalized(add(heading, v3(0.0f, -arch * (0.4f + 1.2f * (float)k / (float)(PALM_FROND_POINTS - 1)), 0.0f)));
	}
	add_folded_strip(&plant->mesh, points, PALM_FROND_POINTS, across, length * place->aspect, frond_normal(out), place, fold);
}

// A palm: its trunks (the first the tallest, the others offshoots round
// its foot), each with a crown of fronds on top: spiralling round (the
// golden angle), the oldest lowest, longest, near level or drooping, the
// youngest steep in the middle; on the tallest the dead fronds hanging
// down under the crown and the bunches of fruit
static void grow_palm(plant_t *plant)
{
	const plant_palm_t *palm = &plant->palm;
	int trunks = palm->trunks > 1 ? (palm->trunks < 8 ? palm->trunks : 8) : 1;
	float base_radius = palm->trunk_radius > 0.0f ? palm->trunk_radius : 0.25f;
	float frond_length = palm->frond_length > 0.0f ? palm->frond_length : plant->leaf_size;
	float rise_top = (palm->frond_rise > 0.0f ? palm->frond_rise : 70.0f) * PI_F / 180.0f;
	float rise_lowest = (palm->frond_rise_lowest != 0.0f ? palm->frond_rise_lowest : -30.0f) * PI_F / 180.0f;
	float droop = palm->frond_droop > 0.0f ? fminf(palm->frond_droop, 1.0f) : 0.5f;
	float fold = palm->frond_fold > 0.0f ? fminf(palm->frond_fold, 1.0f) : 0.25f;
	float trunks_turn = random_between(0.0f, 2.0f * PI_F);

	plant->trunk_reference = base_radius;
	for (int t = 0; t < trunks; t++)
	{
		bool main = t == 0;
		float share = main ? 1.0f : random_between(0.3f, 0.75f);
		float azimuth = trunks_turn + 2.0f * PI_F * (float)t / (float)(trunks > 1 ? trunks - 1 : 1) + random_between(-0.4f, 0.4f);
		vec3 away = v3(cosf(azimuth), 0.0f, sinf(azimuth));
		float lean = ((palm->trunk_lean > 0.0f ? palm->trunk_lean : 4.0f) * (main ? 1.0f : 2.0f) + (main ? 0.0f : random_between(6.0f, 20.0f))) * PI_F / 180.0f;
		vec3 direction = normalized(add(scale(v3(0.0f, 1.0f, 0.0f), cosf(lean)), scale(away, sinf(lean))));
		float radius = base_radius * (main ? 1.0f : 0.5f + 0.3f * share);
		float height = fmaxf(plant->height - frond_length * 0.3f, 0.5f) * share;
		vec3 foot = main ? v3(0.0f, 0.0f, 0.0f) : scale(away, base_radius * 1.3f + radius);
		float curve = fminf(fmaxf(palm->trunk_curve, 0.0f), 0.3f) * height * random_between(0.8f, 1.2f);
		vec3 bow = normalized(add(away, scale(v3(-away.z, 0.0f, away.x), random_between(-0.6f, 0.6f))));
		branch_t trunk;
		vec3 top;
		vec3 way;

		trace_branch(&trunk, foot, direction, height, radius, 0.8f, 0.05f, 0.4f, height / 18.0f);
		// Bowed: leaning out at its foot, righting itself up it; its very
		// foot swelling (its roots' mass)
		for (int i = 0; i < trunk.count; i++)
		{
			float along = trunk.count > 1 ? (float)i / (float)(trunk.count - 1) : 0.0f;

			trunk.points[i] = add(trunk.points[i], scale(bow, curve * sinf(0.5f * PI_F * along)));
			trunk.radii[i] *= 1.0f + 0.3f * (1.0f - smooth_step(0.0f, fminf(0.4f / fmaxf(height, 0.5f), 0.5f), along));
		}
		for (int i = 0; i < trunk.count; i++)
		{
			int before = i > 0 ? i - 1 : 0;
			int after = i < trunk.count - 1 ? i + 1 : trunk.count - 1;

			trunk.directions[i] = normalized(sub(trunk.points[after], trunk.points[before]));
		}
		add_tube(plant, &trunk, 12, radius, MATERIAL_BARK);
		top = trunk.points[trunk.count - 1];
		way = trunk.directions[trunk.count - 1];

		// The crown
		if (plant->leaf_count > 0)
		{
			int fronds = (int)((float)(palm->fronds > 0 ? palm->fronds : 40) * (main ? 1.0f : 0.5f + 0.4f * share));
			float length_here = frond_length * (main ? 1.0f : 0.6f + 0.4f * share);
			float turn = random_between(0.0f, 2.0f * PI_F);

			for (int f = 0; f < fronds; f++)
			{
				// (rank: 0 the oldest, lowest .. 1 the youngest, in the middle)
				float rank = fronds > 1 ? (float)f / (float)(fronds - 1) : 1.0f;
				float frond_azimuth = turn + (float)f * 2.39996f + random_between(-0.15f, 0.15f);
				vec3 out = v3(cosf(frond_azimuth), 0.0f, sinf(frond_azimuth));
				vec3 frond_foot = add(sub(top, scale(way, radius * 2.5f * (1.0f - rank))), scale(out, radius * 0.6f * (1.0f - rank)));
				float rise = rise_lowest + (rise_top - rise_lowest) * powf(rank, 0.9f) + random_between(-0.12f, 0.12f);
				float arch = droop * 0.14f * (0.35f + 1.4f * (1.0f - rank)) * random_between(0.8f, 1.2f);
				float length = length_here * (0.65f + 0.4f * (1.0f - rank)) * random_between(0.9f, 1.1f);

				palm_frond(plant, frond_foot, out, rise, arch, length, fold, &plant->leaves[random_index(plant->leaf_count)]);
			}
		}
		if (!main)
		{
			continue;
		}
		// The dead fronds, hanging down against the trunk under the crown
		for (int d = 0; d < palm->dead_fronds && plant->head_count > 0; d++)
		{
			float frond_azimuth = random_between(0.0f, 2.0f * PI_F);
			vec3 out = v3(cosf(frond_azimuth), 0.0f, sinf(frond_azimuth));
			vec3 frond_foot = add(sub(top, scale(way, radius * random_between(2.5f, 4.0f))), scale(out, radius * 0.8f));
			float rise = random_between(-80.0f, -60.0f) * PI_F / 180.0f;

			palm_frond(plant, frond_foot, out, rise, 0.01f, frond_length * random_between(0.6f, 0.85f), fold * 0.5f,
				&plant->heads[random_index(plant->head_count)]);
		}
		// The bunches of fruit: out from among the lowest fronds, arching
		// out and hanging (two cards crossed)
		for (int b = 0; b < palm->fruit_bunches && plant->twig_count > 0; b++)
		{
			float bunch_azimuth = 2.0f * PI_F * ((float)b + random_between(-0.3f, 0.3f)) / (float)palm->fruit_bunches;
			vec3 out = v3(cosf(bunch_azimuth), 0.0f, sinf(bunch_azimuth));
			vec3 bunch_foot = add(sub(top, scale(way, radius * 1.8f)), scale(out, radius * 1.1f));
			vec3 along = normalized(add(scale(out, 0.45f), v3(0.0f, -1.0f, 0.0f)));
			const cell_place_t *place = &plant->twigs[random_index(plant->twig_count)];
			float size = (palm->fruit_size > 0.0f ? palm->fruit_size : 0.8f) * random_between(0.85f, 1.15f);

			for (int c = 0; c < 2; c++)
			{
				vec3 across = c == 0 ? v3(-out.z, 0.0f, out.x) : normalized(cross(along, v3(-out.z, 0.0f, out.x)));

				add_picture(&plant->mesh, bunch_foot, along, across, size, normalized(add(out, v3(0.0f, 0.5f, 0.0f))), place);
			}
		}
	}
}

// A cactus (kind cactus): columns (and their arms), barrels, pads or joints
// out of its foot; flowers and fruit on its spots
static void grow_cactus(plant_t *plant)
{
	const plant_cactus_t *cactus = &plant->cactus;
	int stems = cactus->stems > 0 ? cactus->stems : 1;
	float lean = (cactus->stem_lean > 0.0f ? cactus->stem_lean : 8.0f) * PI_F / 180.0f;
	float radius = cactus->radius > 0.0f ? cactus->radius : 0.15f;
	int ribs = cactus->ribs > 0 ? cactus->ribs : 12;
	float rib_depth = cactus->rib_depth > 0.0f ? fminf(cactus->rib_depth, 0.5f) : 0.12f;
	static cactus_spots_t spots;
	static vec3 points[CACTUS_MAX_RINGS];
	static float radii[CACTUS_MAX_RINGS];

	spots.count = 0;
	float first_turn = random_between(0.0f, 2.0f * PI_F);

	for (int s = 0; s < stems; s++)
	{
		// (more than one: each its own way round the foot)
		float turn = stems > 1 ? first_turn + 2.0f * PI_F * ((float)s + random_between(-0.2f, 0.2f)) / (float)stems : random_between(0.0f, 2.0f * PI_F);
		vec3 out = v3(cosf(turn), 0.0f, sinf(turn));
		// (more than one: round the foot, leaning out from it)
		float spread = stems > 1 ? random_between(0.4f, 1.0f) : 0.0f;
		vec3 foot = scale(out, stems > 1 ? radius * 1.6f * spread * sqrtf((float)stems) * 0.5f : 0.0f);
		vec3 way = normalized(add(v3(0.0f, 1.0f, 0.0f), scale(out, tanf(lean * (stems > 1 ? spread : random_between(0.0f, 0.5f))))));
		float height = plant->height * (stems > 1 && s > 0 ? random_between(0.6f, 1.0f) : 1.0f);

		switch (cactus->form)
		{
			case PLANT_CACTUS_BARREL:
			{
				// A barrel: fat, round-shouldered, its top a low dome
				int count = 0;
				const int rings = 14;
				float own_radius = radius * (s > 0 ? random_between(0.6f, 1.0f) : 1.0f);
				float own_height = fmaxf(height, own_radius * 0.8f);

				for (int i = 0; i <= rings; i++)
				{
					float t = (float)i / (float)rings;
					// (its shoulders round from 0.6 up, to a point on top)
					float shoulder = smooth_step(0.0f, 1.0f, (t - 0.55f) / 0.45f);
					float r = own_radius * (0.85f + 0.15f * sinf(PI_F * fminf(t / 0.6f, 1.0f) * 0.5f)) * sqrtf(fmaxf(1.0f - shoulder * shoulder, 0.0f));

					points[count] = add(foot, scale(way, own_height * (t < 0.55f ? t : 0.55f + (t - 0.55f) * 0.7f)));
					radii[count] = i == rings ? 0.0f : r;
					count++;
				}
				cactus_body(plant, points, radii, count, ribs, rib_depth, &spots);
				break;
			}
			case PLANT_CACTUS_PADS:
			{
				float length = cactus->segment_length > 0.0f ? cactus->segment_length : 0.3f;
				float width = cactus->segment_width > 0.0f ? cactus->segment_width : 0.2f;
				float thickness = cactus->segment_thickness > 0.0f ? cactus->segment_thickness : 0.03f;
				vec3 normal = normalized(cross(way, perpendicular(way)));

				// (its foot a little into the ground)
				cactus_pad(plant, sub(foot, scale(way, length * 0.12f)), way, normal, length, width, thickness, 0, &spots);
				break;
			}
			case PLANT_CACTUS_JOINTS:
			{
				float length = cactus->segment_length > 0.0f ? cactus->segment_length : 0.3f;
				float joint_radius = cactus->segment_width > 0.0f ? cactus->segment_width : 0.03f;

				// (the trunk: a thicker, longer joint)
				cactus_joint(plant, sub(foot, v3(0.0f, length * 0.1f, 0.0f)), way, fmaxf(length * 1.4f, height * 0.35f), joint_radius * 1.3f, 0, &spots);
				break;
			}
			default:
			{
				// A column; its arms out of its side, out, an elbow, up
				// (bowing out from the foot, then up: an organ pipe's)
				float curve = fminf(fmaxf(cactus->stem_curve, 0.0f), 1.0f);
				vec3 bow = scale(out, curve * height * 0.22f * (stems > 1 ? spread : 0.0f));
				vec3 rise_way = curve > 0.0f ? normalized(add(scale(way, 1.0f - curve), scale(v3(0.0f, 1.0f, 0.0f), curve))) : way;
				int count = cactus_column_rings(foot, rise_way, height, radius * (s > 0 ? random_between(0.8f, 1.0f) : 1.0f), random_between(-0.04f, 0.04f), points,
					radii, bow);
				int arms = s == 0 ? cactus->arms : 0;
				float arm_from = cactus->arm_from > 0.0f ? cactus->arm_from : 0.35f;
				float arm_length = (cactus->arm_length > 0.0f ? cactus->arm_length : 0.35f) * height;
				float arm_radius = radius * (cactus->arm_radius > 0.0f ? cactus->arm_radius : 0.7f);

				cactus_body(plant, points, radii, count, ribs, rib_depth, &spots);
				for (int a = 0; a < arms; a++)
				{
					// (spread up the column, each in its own stretch of it)
					float at = arm_from + (0.75f - arm_from) * ((float)a + random_between(0.1f, 0.9f)) / (float)arms;
					float arm_turn = turn + 2.0f * PI_F * (float)a / (float)arms + random_between(-0.5f, 0.5f);
					vec3 arm_out = v3(cosf(arm_turn), 0.0f, sinf(arm_turn));
					vec3 start = add(foot, scale(way, height * at));
					float elbow = radius * random_between(3.0f, 4.4f);
					int arm_count = 0;
					static vec3 arm_points[CACTUS_MAX_RINGS];
					static float arm_radii[CACTUS_MAX_RINGS];
					const int bend_rings = 16;

					// (out of the column's middle, sagging a little at first,
					// then round and up: a saguaro's elbow; thicker where it
					// leaves the column)
					for (int i = 0; i <= bend_rings; i++)
					{
						float t = (float)i / (float)bend_rings;
						float angle = 0.5f * PI_F * t;
						float sag = -0.35f * elbow * sinf(PI_F * fminf(t * 1.6f, 1.0f));

						arm_points[arm_count] = add(start, add(scale(arm_out, elbow * sinf(angle)), v3(0.0f, elbow * (1.0f - cosf(angle)) * 0.9f + sag, 0.0f)));
						arm_radii[arm_count] = arm_radius * (1.0f + 0.25f * (1.0f - smooth_step(0.0f, 0.5f, t)));
						arm_count++;
					}
					{
						vec3 rise_foot = arm_points[arm_count - 1];
						int rise_count = cactus_column_rings(rise_foot, v3(0.0f, 1.0f, 0.0f), arm_length * random_between(0.7f, 1.1f), arm_radius, 0.0f,
							arm_points + arm_count, arm_radii + arm_count, v3(0.0f, 0.0f, 0.0f));

						// (its first ring the elbow's last again: dropped)
						for (int i = arm_count; i + 1 < arm_count + rise_count; i++)
						{
							arm_points[i] = arm_points[i + 1];
							arm_radii[i] = arm_radii[i + 1];
						}
						arm_count += rise_count - 1;
					}
					cactus_body(plant, arm_points, arm_radii, arm_count, ribs, rib_depth, &spots);
				}
				break;
			}
		}
	}
	// Flowers and fruit on its spots, none twice
	{
		int flowers = plant->head_count > 0 ? cactus->flowers : 0;
		int fruits = plant->fruit_count > 0 ? cactus->fruits : 0;
		float flower_size = cactus->flower_size > 0.0f ? cactus->flower_size : 0.06f;
		float fruit_size = cactus->fruit_size > 0.0f ? cactus->fruit_size : 0.05f;
		plant_herb_t flower_shape;

		memset(&flower_shape, 0, sizeof(flower_shape));
		flower_shape.head_shape = PLANT_HEAD_CUP;
		flower_shape.cup_size = 0.35f;
		flower_shape.cup_depth = 0.9f;
		flower_shape.disc_curve = -0.35f;
		for (int n = 0; n < flowers + fruits && spots.count > 0; n++)
		{
			int index = random_index(spots.count);
			vec3 point = spots.points[index];
			vec3 way = spots.ways[index];

			spots.points[index] = spots.points[spots.count - 1];
			spots.ways[index] = spots.ways[spots.count - 1];
			spots.count--;
			if (n < flowers)
			{
				add_flower_disc(plant, &flower_shape, point, flower_size * random_between(0.85f, 1.1f), random_index(plant->head_count), &way);
			}
			else
			{
				add_fruit_body(plant, sub(point, scale(way, fruit_size * 0.1f)), way, fruit_size * random_between(0.85f, 1.1f), fruit_size * 0.6f, false, false,
					&plant->fruits[random_index(plant->fruit_count)]);
				plant->fruits_grown++;
			}
		}
	}
}

#define LOG_SIDES 48
#define LOG_MAX_RINGS 160
#define LOG_MAX_LIMBS 24
#define LOG_MAX_BUMPS (LOG_MAX_LIMBS * 2 + 4)
#define LOG_MAX_SPIKES 14
#define LOG_TUBE_SIDES 12
#define LOG_TUBE_RINGS 18
#define LOG_INNER_RINGS 14

// Where a log is and what it is like, worked out once (grow_log): along it
// in meters from its foot, round it by angle (a quarter turn: its top)
typedef struct
{
	float length;
	float radius;
	float taper;
	float bend;
	float furrows;
	float sink;
	float start;                       // x of its foot (it lies along x, its middle over the origin)
	float oval_turn;
	uint32_t seed;
	// (swellings on it: the collars round its limbs, burls)
	int bump_count;
	float bump_along[LOG_MAX_BUMPS];
	float bump_angle[LOG_MAX_BUMPS];
	float bump_size[LOG_MAX_BUMPS];    // meters out
	float bump_reach[LOG_MAX_BUMPS];   // meters
} log_shape_t;

// A broken end's or a limb's broken tip's splinters round it
typedef struct
{
	int count;
	float angle[LOG_MAX_SPIKES];
	float height[LOG_MAX_SPIKES];
	float width[LOG_MAX_SPIKES];
	uint32_t seed;
} log_spikes_t;

static void log_spikes_make(log_spikes_t *spikes, int count)
{
	spikes->count = count > LOG_MAX_SPIKES ? LOG_MAX_SPIKES : count;
	spikes->seed = (uint32_t)(random_unit() * 1000000.0f);
	for (int m = 0; m < spikes->count; m++)
	{
		// (a few big and tall ones, bunched to a side, most of them small)
		spikes->angle[m] = random_between(0.0f, 2.0f * PI_F);
		spikes->height[m] = m < 2 ? random_between(0.7f, 1.0f) : powf(random_unit(), 1.5f) * 0.75f;
		spikes->width[m] = m < 2 ? random_between(4.0f, 24.0f) : random_between(30.0f, 300.0f);
		if (m > 0 && random_unit() < 0.6f)
		{
			spikes->angle[m] = spikes->angle[0] + random_between(-1.1f, 1.1f);
		}
	}
}

// How far out its splinters stand at angle (0..1: 1 a splinter's top)
static float log_spikes_at(const log_spikes_t *spikes, float angle, int column)
{
	float height = 0.0f;

	for (int m = 0; m < spikes->count; m++)
	{
		height = fmaxf(height, spikes->height[m] * powf(fmaxf(cosf(angle - spikes->angle[m]), 0.0f), spikes->width[m]));
	}
	// (the break's line ragged: fibres torn at their own lengths)
	height += 0.2f * (mushroom_noise(cosf(angle) * 4.0f + 3.0f, sinf(angle) * 4.0f, spikes->seed) - 0.5f);
	height += 0.12f * fabsf(mushroom_noise(cosf(angle) * 22.0f + 7.0f, sinf(angle) * 22.0f, spikes->seed + 1u) - 0.5f) * 2.0f;
	height += 0.05f * (hash_unit((uint32_t)column * 2654435761u + spikes->seed) - 0.5f);
	return fminf(fmaxf(height, 0.0f), 1.0f);
}

// Its radius along it without the lumps: tapering to its tip, swelling at
// its foot
static float log_axis_radius(const log_shape_t *shape, float along)
{
	float share = fminf(fmaxf(along / shape->length, 0.0f), 1.0f);

	// (swelling and narrowing a little along it, as it grew)
	float swell = 1.0f + 0.16f * (mushroom_noise(share * 3.0f + 1.0f, 7.0f, shape->seed + 33u) - 0.5f);

	return shape->radius * (1.0f - (1.0f - shape->taper) * share) * swell * (1.0f + 0.22f * expf(-fmaxf(along, 0.0f) / (1.6f * shape->radius)));
}

// Its middle along it: crooked a little (bends, a kink), lying on the
// ground (sunk into it a little)
static vec3 log_middle(const log_shape_t *shape, float along)
{
	float share = along / shape->length;
	float side = shape->bend * shape->length * 0.09f * ((mushroom_noise(share * 1.6f + 3.0f, 1.0f, shape->seed + 30u) - 0.5f) * 2.0f
		+ 0.4f * (mushroom_noise(share * 4.5f, 5.0f, shape->seed + 31u) - 0.5f));
	float rise = shape->bend * shape->length * 0.02f * (mushroom_noise(share * 2.2f, 9.0f, shape->seed + 32u) - 0.5f);

	return v3(shape->start + along, log_axis_radius(shape, along) * (1.0f - shape->sink) + fmaxf(rise, 0.0f), side);
}

// Its frame along it: along its way, level across it, up
static void log_frame(const log_shape_t *shape, float along, vec3 *way, vec3 *side, vec3 *up)
{
	float step = 0.02f;

	*way = normalized(sub(log_middle(shape, along + step), log_middle(shape, along - step)));
	*side = normalized(cross(*way, v3(0.0f, 1.0f, 0.0f)));
	*up = normalized(cross(*side, *way));
}

// How far out its bark is round angle along it: a little oval, lumps and
// bulges, ridges of bark along it (broken across now and then), the
// swellings round its limbs and its burls
static float log_radius(const log_shape_t *shape, float angle, float along)
{
	float c = cosf(angle);
	float s = sinf(angle);
	float axis = log_axis_radius(shape, along);
	float lump = mushroom_noise(c * 1.1f + 7.0f, s * 1.1f + along * 0.9f, shape->seed) - 0.5f;
	float bulge = mushroom_noise(c * 2.6f + 17.0f, s * 2.6f + along * 2.4f, shape->seed + 9u) - 0.5f;
	float ridge_noise = mushroom_noise(c * 4.5f + along * 0.25f + 31.0f, s * 4.5f - along * 0.2f, shape->seed + 1u);
	float ridge = 1.0f - fabsf(ridge_noise - 0.5f) * 2.0f;
	float broken = mushroom_noise(c * 9.0f + 3.0f, s * 9.0f + along * 10.0f, shape->seed + 10u) - 0.5f;
	float rough = mushroom_noise(c * 20.0f + along * 6.0f, s * 20.0f - along * 5.0f, shape->seed + 11u) - 0.5f;
	float r = axis * (1.0f + 0.16f * lump + 0.07f * bulge) * (1.0f + 0.07f * cosf(2.0f * (angle - shape->oval_turn)))
		* (1.0f + shape->furrows * (0.06f * ridge * ridge - 0.03f + 0.025f * broken * ridge + 0.012f * rough));

	for (int n = 0; n < shape->bump_count; n++)
	{
		float off = atan2f(sinf(angle - shape->bump_angle[n]), cosf(angle - shape->bump_angle[n])) * axis;
		float gap = along - shape->bump_along[n];
		float reach = shape->bump_reach[n];

		r += shape->bump_size[n] * expf(-(off * off + gap * gap * 0.6f) / (reach * reach));
	}
	return r;
}

// A point round it: at angle along it, share of its radius out
static vec3 log_point(const log_shape_t *shape, float angle, float along, float share)
{
	vec3 way;
	vec3 side;
	vec3 up;
	float r = log_radius(shape, angle, along) * share;

	log_frame(shape, along, &way, &side, &up);
	return add(log_middle(shape, along), add(scale(side, cosf(angle) * r), scale(up, sinf(angle) * r)));
}

// A triangle facing a way (its corners turned round if they face the other)
static void facing_triangle(mesh_t *mesh, int material, uint32_t a, uint32_t b, uint32_t c, vec3 facing)
{
	vec3 pa = v3(mesh->vertices[a].position[0], mesh->vertices[a].position[1], mesh->vertices[a].position[2]);
	vec3 pb = v3(mesh->vertices[b].position[0], mesh->vertices[b].position[1], mesh->vertices[b].position[2]);
	vec3 pc = v3(mesh->vertices[c].position[0], mesh->vertices[c].position[1], mesh->vertices[c].position[2]);

	if (dot(cross(sub(pb, pa), sub(pc, pa)), facing) < 0.0f)
	{
		add_triangle(mesh, material, a, c, b);
	}
	else
	{
		add_triangle(mesh, material, a, b, c);
	}
}

// What the bare wood is drawn with: the wood's textures on the branches'
// material (tiling, meters), else its picture (once across, by shares), else
// the bark
typedef struct
{
	int material;
	float tile;
	const cell_place_t *place;
} log_wood_t;

static void log_wood_uv(const log_wood_t *wood, float u_meters, float v_meters, float u_share, float v_share, float *u, float *v)
{
	if (wood->place != NULL)
	{
		*u = wood->place->uv[0] + (wood->place->uv[2] - wood->place->uv[0]) * fminf(fmaxf(u_share, 0.0f), 1.0f);
		*v = wood->place->uv[1] + (wood->place->uv[3] - wood->place->uv[1]) * fminf(fmaxf(v_share, 0.0f), 1.0f);
	}
	else
	{
		*u = u_meters / wood->tile;
		*v = v_meters / wood->tile;
	}
}

// A disc across a ring (columns round, the last the first again) round
// middle, facing a way: its picture round it (place: out to reach of it at
// the ring), else the wood's textures across it
static void log_disc(plant_t *plant, vec3 middle, const vec3 *ring, int sides, const cell_place_t *place, const log_wood_t *wood, vec3 facing,
	float reach)
{
	const float shares[3] = { 0.34f, 0.67f, 1.0f };
	int material = place != NULL ? MATERIAL_FRUIT : wood->material;
	vec3 across = normalized(cross(facing, fabsf(facing.y) < 0.9f ? v3(0.0f, 1.0f, 0.0f) : v3(1.0f, 0.0f, 0.0f)));
	vec3 over = normalized(cross(facing, across));
	uint32_t center;
	uint32_t first;
	float u;
	float v;

	if (place != NULL)
	{
		place_round(place, 0.0f, 0.0f, &u, &v);
	}
	else
	{
		log_wood_uv(wood, dot(middle, across), dot(middle, over), 0.5f, 0.5f, &u, &v);
	}
	center = add_vertex(&plant->mesh, middle, facing, across, over, u, v);
	first = (uint32_t)plant->mesh.vertex_count;
	for (int j = 0; j < 3; j++)
	{
		for (int k = 0; k <= sides; k++)
		{
			float angle = 2.0f * PI_F * (float)k / (float)sides;
			vec3 point = add(middle, scale(sub(ring[k], middle), shares[j]));

			if (place != NULL)
			{
				place_round(place, reach * shares[j] * cosf(angle), reach * shares[j] * sinf(angle), &u, &v);
			}
			else
			{
				log_wood_uv(wood, dot(point, across), dot(point, over), 0.5f + 0.5f * shares[j] * cosf(angle), 0.5f + 0.5f * shares[j] * sinf(angle),
					&u, &v);
			}
			add_vertex(&plant->mesh, point, facing, across, over, u, v);
		}
	}
	for (int k = 0; k < sides; k++)
	{
		facing_triangle(&plant->mesh, material, center, first + (uint32_t)k, first + (uint32_t)k + 1, facing);
	}
	for (int j = 0; j < 2; j++)
	{
		for (int k = 0; k < sides; k++)
		{
			uint32_t a = first + (uint32_t)(j * (sides + 1) + k);
			uint32_t b = a + 1;
			uint32_t c = a + (uint32_t)(sides + 1);
			uint32_t d = c + 1;

			facing_triangle(&plant->mesh, material, a, b, c, facing);
			facing_triangle(&plant->mesh, material, b, d, c, facing);
		}
	}
}

// A limb: a tube of bark out of the log from inside it (base), its way
// out, swelling in a collar where it leaves the trunk, thinning, lumpy,
// drooping (long ones resting on the ground where they reach it), its tip
// broken off in splinters, the wood bare there. Forked: a thinner one out
// of it halfway
static void log_limb(plant_t *plant, const log_wood_t *wood, const cell_place_t *end_place, vec3 base, vec3 way, float inside, float length,
	float radius, bool droops, int forks)
{
	static vec3 ring_points[LOG_TUBE_RINGS + 1][LOG_TUBE_SIDES + 1];
	int rings = droops ? LOG_TUBE_RINGS : 9;
	float total = inside + length;
	uint32_t seed = (uint32_t)(random_unit() * 1000000.0f);
	log_spikes_t spikes;
	float ends[LOG_TUBE_SIDES + 1];
	vec3 middles[LOG_TUBE_RINGS + 1];
	float lowest_end = 1.0f;
	vec3 wander = normalized(cross(way, v3(0.0f, 1.0f, 0.0f)));
	uint32_t first = (uint32_t)plant->mesh.vertex_count;
	int around_repeats = (int)fmaxf(roundf(2.0f * PI_F * radius / plant->bark_meters), 1.0f);

	if (dot(wander, wander) < 0.5f)
	{
		wander = v3(1.0f, 0.0f, 0.0f);
	}
	log_spikes_make(&spikes, 3 + random_index(4));
	for (int k = 0; k <= LOG_TUBE_SIDES; k++)
	{
		float angle = 2.0f * PI_F * (float)(k % LOG_TUBE_SIDES) / (float)LOG_TUBE_SIDES;
		// (how far short of its full length its splinters stop)
		float short_by = fminf(radius * (droops ? 2.5f : 1.4f) / total, 0.3f) * (1.0f - log_spikes_at(&spikes, angle, k));

		ends[k] = 1.0f - short_by;
		lowest_end = fminf(lowest_end, ends[k]);
	}
	// Its middle out: drooping and wandering, not under the ground
	for (int i = 0; i <= rings; i++)
	{
		float t = (float)i / (float)rings;
		float out = total * t;
		vec3 point = add(base, scale(way, out));

		if (droops)
		{
			point = add(point, v3(0.0f, -0.18f * length * t * t, 0.0f));
			point = add(point, scale(wander, 0.08f * length * (mushroom_noise(t * 2.5f, 3.0f, seed) - 0.5f) * t));
		}
		point.y = fmaxf(point.y, radius * 0.6f);
		middles[i] = point;
	}
	for (int i = 0; i <= rings; i++)
	{
		for (int k = 0; k <= LOG_TUBE_SIDES; k++)
		{
			float angle = 2.0f * PI_F * (float)(k % LOG_TUBE_SIDES) / (float)LOG_TUBE_SIDES;
			float t = (float)i / (float)rings * ends[k];
			float exact = t * (float)rings;
			int below = (int)fminf(floorf(exact), (float)(rings - 1));
			vec3 middle = add(middles[below], scale(sub(middles[below + 1], middles[below]), exact - (float)below));
			vec3 tangent = normalized(sub(middles[below + 1], middles[below]));
			vec3 side = normalized(cross(tangent, fabsf(tangent.y) < 0.95f ? v3(0.0f, 1.0f, 0.0f) : v3(1.0f, 0.0f, 0.0f)));
			vec3 up = normalized(cross(side, tangent));
			float out = total * t;
			// (a collar where it leaves the trunk, thinning, lumpy)
			float collar = 1.0f + 0.55f * expf(-fmaxf(out - inside, 0.0f) / (radius * 1.3f));
			float r = radius * (1.0f - (droops ? 0.55f : 0.25f) * t) * collar
				* (1.0f + 0.12f * (mushroom_noise(cosf(angle) * 1.8f + t * 6.0f, sinf(angle) * 1.8f, seed + 1u) - 0.5f));

			ring_points[i][k] = add(middle, add(scale(side, cosf(angle) * r), scale(up, sinf(angle) * r)));
		}
	}
	{
		float along[LOG_TUBE_SIDES + 1];

		memset(along, 0, sizeof(along));
		for (int i = 0; i <= rings; i++)
		{
			for (int k = 0; k <= LOG_TUBE_SIDES; k++)
			{
				int next = k < LOG_TUBE_SIDES ? k + 1 : 1;
				int last = k > 0 ? k - 1 : LOG_TUBE_SIDES - 1;
				int above = i < rings ? i + 1 : i;
				int under = i > 0 ? i - 1 : i;
				vec3 round_way = sub(ring_points[i][next], ring_points[i][last]);
				vec3 out_way = sub(ring_points[above][k], ring_points[under][k]);
				vec3 normal = cross(out_way, round_way);
				float t = (float)i / (float)rings;
				vec3 middle = middles[(int)fminf(roundf(t * ends[k] * (float)rings), (float)rings)];

				if (dot(normal, sub(ring_points[i][k], middle)) < 0.0f)
				{
					normal = scale(normal, -1.0f);
				}
				if (i > 0)
				{
					along[k] += sqrtf(dot(sub(ring_points[i][k], ring_points[i - 1][k]), sub(ring_points[i][k], ring_points[i - 1][k])));
				}
				plant->mesh.plant_extra = 0.8f;
				add_vertex(&plant->mesh, ring_points[i][k], normal, round_way, out_way, (float)around_repeats * (float)k / (float)LOG_TUBE_SIDES,
					along[k] / plant->bark_meters);
				shade_vertices(&plant->mesh, (uint32_t)plant->mesh.vertex_count - 1u, 1u, 0.65f + 0.35f * smooth_step(0.0f, 0.15f, ring_points[i][k].y));
			}
		}
		for (int i = 0; i < rings; i++)
		{
			for (int k = 0; k < LOG_TUBE_SIDES; k++)
			{
				uint32_t a = first + (uint32_t)(i * (LOG_TUBE_SIDES + 1) + k);
				uint32_t b = a + 1;
				uint32_t c = a + (uint32_t)(LOG_TUBE_SIDES + 1);
				uint32_t d = c + 1;
				vec3 out = normalized(sub(ring_points[i][k], middles[i]));

				facing_triangle(&plant->mesh, MATERIAL_TRUNK, a, c, b, out);
				facing_triangle(&plant->mesh, MATERIAL_TRUNK, b, c, d, out);
			}
		}
	}
	// Its broken tip: the end's picture across it (its rings), a little back in
	{
		float exact = lowest_end * (float)rings - 0.3f;
		int below = (int)fminf(fmaxf(floorf(exact), 0.0f), (float)(rings - 1));
		vec3 middle = add(middles[below], scale(sub(middles[below + 1], middles[below]), exact - (float)below));
		vec3 facing = normalized(sub(middles[rings], middles[rings - 1]));

		log_disc(plant, middle, ring_points[rings], LOG_TUBE_SIDES, end_place, wood, facing, 0.8f);
	}
	// A fork out of it: thinner, shorter, turned off its way
	if (forks > 0)
	{
		float t = random_between(0.4f, 0.6f);
		int at = (int)(t * (float)rings);
		vec3 off = normalized(add(cross(way, v3(0.0f, 1.0f, 0.0f)), v3(0.0f, random_between(0.2f, 0.6f), 0.0f)));
		vec3 fork_way;

		if (random_unit() < 0.5f)
		{
			off.x = -off.x;
			off.z = -off.z;
		}
		fork_way = normalized(add(way, scale(off, random_between(0.6f, 1.0f))));
		log_limb(plant, wood, end_place, middles[at], fork_way, radius * 0.6f, length * random_between(0.35f, 0.55f), radius * 0.5f, droops, forks - 1);
	}
}

// A log: its bark along it from foot to tip, round and lumpy, crooked a
// little, lying on the ground (sunk into it a little, moss on its top);
// its foot and its tip each sawn across (the end's picture on it, a little
// slanted) or broken off (splinters, the bark's lip, the wood in to a core
// with the end's picture: hollow, its wood far in to a rotten floor); bark
// fallen off in patches (the wood bare under it, the bark's edge round
// them); limbs broken off short along it (out of its top and sides, a
// collar round each), longer dead branches forked
static void grow_log(plant_t *plant)
{
	const plant_log_t *log = &plant->log;
	log_shape_t shape;
	const cell_place_t *end_place = plant->fruit_count > 0 ? &plant->fruits[0] : NULL;
	const cell_place_t *wood_place = plant->fruit_count > 1 ? &plant->fruits[1] : NULL;
	log_wood_t wood;
	static vec3 grid[LOG_MAX_RINGS + 1][LOG_SIDES + 1];
	static vec3 normals[LOG_MAX_RINGS + 1][LOG_SIDES + 1];
	static float alongs[LOG_MAX_RINGS + 1][LOG_SIDES + 1];
	static bool bare[LOG_MAX_RINGS][LOG_SIDES];
	float ends[2][LOG_SIDES + 1];
	int rings;
	bool broken[2];
	float jagged;
	float hollow;
	float bark_loss;
	float bark_thickness;
	int stub_count;
	int branch_count;
	int limb_count;
	float limb_along[LOG_MAX_LIMBS];
	float limb_angle[LOG_MAX_LIMBS];
	float limb_radius[LOG_MAX_LIMBS];
	float limb_length[LOG_MAX_LIMBS];
	float limb_tilt[LOG_MAX_LIMBS];
	log_spikes_t spikes[2];
	uint32_t bark_first;
	uint32_t wood_first = 0;

	memset(&shape, 0, sizeof(shape));
	shape.length = log->length > 0.0f ? fminf(log->length, 20.0f) : 3.0f;
	shape.radius = log->radius > 0.0f ? fminf(log->radius, 2.0f) : 0.22f;
	shape.taper = log->taper > 0.0f ? fminf(log->taper, 1.0f) : 0.6f;
	shape.bend = fminf(fmaxf(log->bend, 0.0f), 1.0f);
	shape.furrows = fminf(fmaxf(log->furrows, 0.0f), 1.0f);
	shape.sink = log->sink > 0.0f ? fminf(log->sink, 0.6f) : 0.12f;
	shape.start = -0.5f * shape.length;
	shape.oval_turn = random_between(0.0f, PI_F);
	shape.seed = (uint32_t)(random_unit() * 1000000.0f);
	broken[0] = log->base != 0;
	broken[1] = log->tip != 0;
	jagged = log->jagged > 0.0f ? fminf(log->jagged, 4.0f) : 1.5f;
	hollow = fminf(fmaxf(log->hollow, 0.0f), 0.9f);
	bark_thickness = fminf(0.025f, shape.radius * 0.08f);
	wood.material = plant->stump_wood ? MATERIAL_BARK : (wood_place != NULL ? MATERIAL_FRUIT : MATERIAL_TRUNK);
	wood.tile = plant->stump_wood ? plant->wood_meters : plant->bark_meters;
	wood.place = plant->stump_wood ? NULL : wood_place;
	// (bark falls off only where the wood has textures of its own to show)
	bark_loss = plant->stump_wood ? fminf(fmaxf(log->bark_loss, 0.0f), 1.0f) : 0.0f;
	plant->height = 2.0f * shape.radius;
	plant->trunk_reference = shape.radius;
	plant->mesh.plant_random = hash_unit(shape.seed);
	plant->mesh.plant_along = 0.0f;
	// Its limbs: where along it, round it (its top and sides, none under it:
	// broken off against the ground), how thick, how long, how far they
	// lean towards its tip; a collar round each on the trunk
	stub_count = log->stubs < 0 ? 0 : (log->stubs > LOG_MAX_LIMBS ? LOG_MAX_LIMBS : log->stubs);
	branch_count = log->branches < 0 ? 0 : (log->branches > 6 ? 6 : log->branches);
	limb_count = stub_count + branch_count > LOG_MAX_LIMBS ? LOG_MAX_LIMBS : stub_count + branch_count;
	for (int n = 0; n < limb_count; n++)
	{
		bool branch = n >= limb_count - branch_count;

		limb_along[n] = random_between(0.18f, 0.94f) * shape.length;
		limb_angle[n] = random_between(-0.4f, PI_F + 0.4f);
		limb_radius[n] = log_axis_radius(&shape, limb_along[n]) * (branch ? random_between(0.24f, 0.36f) : random_between(0.2f, 0.42f));
		limb_length[n] = branch ? (log->branch_length > 0.0f ? log->branch_length : 1.0f) * random_between(0.7f, 1.3f)
			: (log->stub_length > 0.0f ? log->stub_length : 0.25f) * random_between(0.4f, 1.3f);
		limb_tilt[n] = random_between(0.3f, 0.9f);
		if (shape.bump_count < LOG_MAX_BUMPS)
		{
			shape.bump_along[shape.bump_count] = limb_along[n] + limb_radius[n] * 0.4f;
			shape.bump_angle[shape.bump_count] = limb_angle[n];
			shape.bump_size[shape.bump_count] = limb_radius[n] * 0.5f;
			shape.bump_reach[shape.bump_count++] = limb_radius[n] * 1.7f;
		}
	}
	// (burls, and the knots of limbs long gone)
	for (int n = 0, count = 1 + random_index(3); n < count && shape.bump_count < LOG_MAX_BUMPS; n++)
	{
		shape.bump_along[shape.bump_count] = random_between(0.1f, 0.9f) * shape.length;
		shape.bump_angle[shape.bump_count] = random_between(0.0f, 2.0f * PI_F);
		shape.bump_size[shape.bump_count] = shape.radius * random_between(0.04f, 0.12f);
		shape.bump_reach[shape.bump_count++] = shape.radius * random_between(0.25f, 0.6f);
	}
	// Its ends round it: sawn, a little slanted; broken, splinters
	for (int e = 0; e < 2; e++)
	{
		float slant = random_between(0.03f, 0.15f);
		float slant_turn = random_between(0.0f, 2.0f * PI_F);
		float sign = e == 0 ? 1.0f : -1.0f;
		float at = e == 0 ? 0.0f : shape.length;

		log_spikes_make(&spikes[e], 6 + random_index(8));
		for (int k = 0; k <= LOG_SIDES; k++)
		{
			float angle = 2.0f * PI_F * (float)(k % LOG_SIDES) / (float)LOG_SIDES;

			if (broken[e])
			{
				ends[e][k] = at + sign * jagged * shape.radius * (1.0f - log_spikes_at(&spikes[e], angle, k));
			}
			else
			{
				ends[e][k] = at + sign * slant * shape.radius * (1.0f + cosf(angle - slant_turn));
			}
		}
	}
	// The bark: its points along it
	rings = (int)(shape.length / 0.035f);
	rings = rings < 24 ? 24 : (rings > LOG_MAX_RINGS ? LOG_MAX_RINGS : rings);
	for (int i = 0; i <= rings; i++)
	{
		float t = (float)i / (float)rings;

		for (int k = 0; k <= LOG_SIDES; k++)
		{
			float angle = 2.0f * PI_F * (float)(k % LOG_SIDES) / (float)LOG_SIDES;
			float along = ends[0][k] + t * (ends[1][k] - ends[0][k]);

			alongs[i][k] = along;
			grid[i][k] = log_point(&shape, angle, along, 1.0f);
		}
	}
	for (int i = 0; i <= rings; i++)
	{
		for (int k = 0; k <= LOG_SIDES; k++)
		{
			int next = k < LOG_SIDES ? k + 1 : 1;
			int last = k > 0 ? k - 1 : LOG_SIDES - 1;
			vec3 round_way = sub(grid[i][next], grid[i][last]);
			vec3 along_way = sub(grid[i < rings ? i + 1 : i][k], grid[i > 0 ? i - 1 : i][k]);
			vec3 normal = cross(round_way, along_way);
			vec3 away = sub(grid[i][k], log_middle(&shape, alongs[i][k]));

			if (dot(normal, away) < 0.0f)
			{
				normal = scale(normal, -1.0f);
			}
			normals[i][k] = dot(normal, normal) > 1e-14f ? normalized(normal) : normalized(away);
		}
	}
	// Where its bark has fallen off: patches, more of them over its top,
	// none at its very ends (the bark's lip goes round those)
	memset(bare, 0, sizeof(bare));
	if (bark_loss > 0.0f)
	{
		for (int i = 1; i < rings - 1; i++)
		{
			for (int k = 0; k < LOG_SIDES; k++)
			{
				float angle = 2.0f * PI_F * ((float)k + 0.5f) / (float)LOG_SIDES;
				float along = 0.5f * (alongs[i][k] + alongs[i + 1][k]);
				float c = cosf(angle);
				float s = sinf(angle);
				float patches = 0.6f * mushroom_noise(c * 1.8f + along * 0.15f, s * 1.8f + along * 0.8f, shape.seed + 20u)
					+ 0.3f * mushroom_noise(c * 5.0f + 11.0f, s * 5.0f + along * 2.6f, shape.seed + 21u)
					+ 0.1f * mushroom_noise(c * 14.0f + 5.0f, s * 14.0f + along * 7.0f, shape.seed + 22u);

				bare[i][k] = patches + 0.08f * s > 0.78f - 0.56f * bark_loss;
			}
		}
	}
	// The bark's vertices: round it in repeats of the bark, along it in
	// meters; moss over its top, darker where it lies on the ground
	{
		float circumference = 2.0f * PI_F * shape.radius;
		int around_repeats = (int)fmaxf(roundf(circumference / plant->bark_meters), 1.0f);

		bark_first = (uint32_t)plant->mesh.vertex_count;
		for (int i = 0; i <= rings; i++)
		{
			for (int k = 0; k <= LOG_SIDES; k++)
			{
				int next = k < LOG_SIDES ? k + 1 : 1;
				int last = k > 0 ? k - 1 : LOG_SIDES - 1;
				vec3 round_way = sub(grid[i][next], grid[i][last]);
				float up_share = sinf(2.0f * PI_F * (float)(k % LOG_SIDES) / (float)LOG_SIDES);

				plant->mesh.plant_extra = 0.55f + 0.45f * smooth_step(0.0f, 0.9f, up_share);
				add_vertex(&plant->mesh, grid[i][k], normals[i][k], round_way, v3(1.0f, 0.0f, 0.0f), (float)around_repeats * (float)k / (float)LOG_SIDES,
					alongs[i][k] / plant->bark_meters);
				shade_vertices(&plant->mesh, (uint32_t)plant->mesh.vertex_count - 1u, 1u, 0.55f + 0.45f * smooth_step(0.0f, 0.2f, grid[i][k].y));
			}
		}
		// (the bare wood: a little in, under the bark's thickness)
		if (bark_loss > 0.0f)
		{
			wood_first = (uint32_t)plant->mesh.vertex_count;
			for (int i = 0; i <= rings; i++)
			{
				for (int k = 0; k <= LOG_SIDES; k++)
				{
					int next = k < LOG_SIDES ? k + 1 : 1;
					int last = k > 0 ? k - 1 : LOG_SIDES - 1;
					vec3 round_way = sub(grid[i][next], grid[i][last]);
					float angle = 2.0f * PI_F * (float)k / (float)LOG_SIDES;
					float u;
					float v;

					log_wood_uv(&wood, angle * log_axis_radius(&shape, alongs[i][k]), alongs[i][k], 0.0f, 0.0f, &u, &v);
					plant->mesh.plant_extra = 0.3f;
					add_vertex(&plant->mesh, sub(grid[i][k], scale(normals[i][k], bark_thickness)), normals[i][k], round_way, v3(1.0f, 0.0f, 0.0f), u, v);
					shade_vertices(&plant->mesh, (uint32_t)plant->mesh.vertex_count - 1u, 1u, 0.6f + 0.4f * smooth_step(0.0f, 0.2f, grid[i][k].y));
				}
			}
		}
		plant->mesh.plant_extra = 1.0f;
		for (int i = 0; i < rings; i++)
		{
			for (int k = 0; k < LOG_SIDES; k++)
			{
				uint32_t first = bare[i][k] ? wood_first : bark_first;
				int material = bare[i][k] ? wood.material : MATERIAL_TRUNK;
				uint32_t a = first + (uint32_t)(i * (LOG_SIDES + 1) + k);
				uint32_t b = a + 1;
				uint32_t c = a + (uint32_t)(LOG_SIDES + 1);
				uint32_t d = c + 1;

				facing_triangle(&plant->mesh, material, a, b, c, normals[i][k]);
				facing_triangle(&plant->mesh, material, b, d, c, normals[i][k]);
			}
		}
		// The bark's edge round the bare patches: from the bark down to the
		// wood, facing into the patch
		for (int i = 1; i < rings - 1; i++)
		{
			for (int k = 0; k < LOG_SIDES; k++)
			{
				const int steps[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

				if (!bare[i][k])
				{
					continue;
				}
				for (int n = 0; n < 4; n++)
				{
					int ni = i + steps[n][0];
					int nk = (k + steps[n][1] + LOG_SIDES) % LOG_SIDES;
					int edge_a[2];
					int edge_b[2];
					vec3 inside;
					vec3 middle;
					uint32_t first = (uint32_t)plant->mesh.vertex_count;
					float length;

					if (bare[ni][nk])
					{
						continue;
					}
					// (the shared edge's two grid points)
					if (steps[n][0] != 0)
					{
						int row = steps[n][0] > 0 ? i + 1 : i;

						edge_a[0] = row;
						edge_a[1] = k;
						edge_b[0] = row;
						edge_b[1] = k + 1;
					}
					else
					{
						int column = steps[n][1] > 0 ? k + 1 : k;

						edge_a[0] = i;
						edge_a[1] = column;
						edge_b[0] = i + 1;
						edge_b[1] = column;
					}
					inside = scale(add(add(grid[i][k], grid[i + 1][k]), add(grid[i][k + 1], grid[i + 1][k + 1])), 0.25f);
					middle = scale(add(grid[edge_a[0]][edge_a[1]], grid[edge_b[0]][edge_b[1]]), 0.5f);
					length = sqrtf(dot(sub(grid[edge_a[0]][edge_a[1]], grid[edge_b[0]][edge_b[1]]), sub(grid[edge_a[0]][edge_a[1]], grid[edge_b[0]][edge_b[1]])));
					{
						vec3 facing = normalized(sub(inside, middle));
						vec3 edge_way = sub(grid[edge_b[0]][edge_b[1]], grid[edge_a[0]][edge_a[1]]);
						vec3 outward = normals[edge_a[0]][edge_a[1]];
						float offset = hash_unit((uint32_t)(i * 131 + k * 7 + n)) * 4.0f;

						for (int j = 0; j < 2; j++)
						{
							int (*corner)[2] = j == 0 ? &edge_a : &edge_b;
							vec3 outer = grid[(*corner)[0]][(*corner)[1]];
							vec3 inner = sub(outer, scale(normals[(*corner)[0]][(*corner)[1]], bark_thickness));

							add_vertex(&plant->mesh, outer, facing, edge_way, outward, offset + (float)j * length / plant->bark_meters, 0.0f);
							add_vertex(&plant->mesh, inner, facing, edge_way, outward, offset + (float)j * length / plant->bark_meters,
								bark_thickness / plant->bark_meters);
							shade_vertices(&plant->mesh, (uint32_t)plant->mesh.vertex_count - 2u, 2u, 0.75f);
						}
						facing_triangle(&plant->mesh, MATERIAL_TRUNK, first, first + 1, first + 2, facing);
						facing_triangle(&plant->mesh, MATERIAL_TRUNK, first + 1, first + 3, first + 2, facing);
					}
				}
			}
		}
	}
	// Its ends
	for (int e = 0; e < 2; e++)
	{
		int row = e == 0 ? 0 : rings;
		float sign = e == 0 ? -1.0f : 1.0f;
		vec3 ring[LOG_SIDES + 1];
		float middle_along = 0.0f;

		for (int k = 0; k <= LOG_SIDES; k++)
		{
			ring[k] = grid[row][k];
		}
		for (int k = 0; k < LOG_SIDES; k++)
		{
			middle_along += ends[e][k] / (float)LOG_SIDES;
		}
		if (!broken[e])
		{
			// Sawn: the end's picture across its ring (else the wood)
			vec3 middle = v3(0.0f, 0.0f, 0.0f);
			vec3 facing = v3(0.0f, 0.0f, 0.0f);

			for (int k = 0; k < LOG_SIDES; k++)
			{
				middle = add(middle, scale(ring[k], 1.0f / (float)LOG_SIDES));
			}
			for (int k = 0; k < LOG_SIDES; k++)
			{
				facing = add(facing, cross(sub(ring[k], middle), sub(ring[k + 1], middle)));
			}
			{
				vec3 way;
				vec3 side;
				vec3 up;

				log_frame(&shape, middle_along, &way, &side, &up);
				facing = dot(facing, way) * sign < 0.0f ? scale(facing, -1.0f) : facing;
				facing = normalized(facing);
			}
			log_disc(plant, middle, ring, LOG_SIDES, end_place, &wood, facing, 0.94f);
			continue;
		}
		// Broken: the bark's lip in a little, the wood across to the shell
		// (a thin wall of splinters, or a hollow's), down it to its core
		{
			static vec3 inner[LOG_INNER_RINGS + 1][LOG_SIDES + 1];
			vec3 lip[LOG_SIDES + 1];
			float ring_length[LOG_SIDES + 1];
			float shell = hollow > 0.0f && e == 0 ? hollow : 0.76f;
			float deepest = e == 0 ? -1e9f : 1e9f;
			float core;
			vec3 way;
			vec3 side;
			vec3 up;

			for (int k = 0; k < LOG_SIDES; k++)
			{
				deepest = e == 0 ? fmaxf(deepest, ends[e][k]) : fminf(deepest, ends[e][k]);
			}
			core = hollow > 0.0f && e == 0 ? deepest + shape.length * random_between(0.15f, 0.3f) : deepest - sign * (0.02f + shape.radius * 0.08f);
			log_frame(&shape, core, &way, &side, &up);
			for (int j = 0; j <= LOG_INNER_RINGS; j++)
			{
				float t = (float)j / (float)LOG_INNER_RINGS;

				for (int k = 0; k <= LOG_SIDES; k++)
				{
					float angle = 2.0f * PI_F * (float)(k % LOG_SIDES) / (float)LOG_SIDES;
					float along = ends[e][k] + t * (core - ends[e][k]);
					// (grooves along it with the fibres, torn)
					float groove = 1.0f - fabsf(mushroom_noise(cosf(angle) * 14.0f + 2.0f, sinf(angle) * 14.0f + along * 1.5f, shape.seed + 12u) - 0.5f) * 2.0f;
					float share = shell * (1.0f + (hollow > 0.0f && e == 0 ? 0.2f : 0.05f)
						* (mushroom_noise(cosf(angle) * 2.0f + along * 3.0f, sinf(angle) * 2.0f, shape.seed + 3u) - 0.5f)) * (1.0f + 0.05f * groove * groove);

					inner[j][k] = log_point(&shape, angle, along, share);
				}
			}
			ring_length[0] = 0.0f;
			for (int k = 1; k <= LOG_SIDES; k++)
			{
				ring_length[k] = ring_length[k - 1] + sqrtf(dot(sub(ring[k], ring[k - 1]), sub(ring[k], ring[k - 1])));
			}
			for (int k = 0; k <= LOG_SIDES; k++)
			{
				vec3 in_way = sub(inner[0][k], ring[k]);
				float in_length = sqrtf(dot(in_way, in_way));
				float share = in_length > 1e-5f ? fminf(bark_thickness / in_length, 0.45f) : 0.0f;

				lip[k] = add(add(ring[k], scale(in_way, share)), scale(way, -sign * (0.006f + 0.006f * hash_unit((uint32_t)k * 747796405u + shape.seed))));
			}
			// The lip (the bark's) and the wood across from it to the shell
			for (int strip = 0; strip < 2; strip++)
			{
				uint32_t first = (uint32_t)plant->mesh.vertex_count;
				int material = strip == 0 ? MATERIAL_TRUNK : wood.material;

				for (int j = 0; j < 2; j++)
				{
					for (int k = 0; k <= LOG_SIDES; k++)
					{
						vec3 from = strip == 0 ? ring[k] : lip[k];
						vec3 to = strip == 0 ? lip[k] : inner[0][k];
						vec3 across = sub(to, from);
						vec3 round_way = sub(ring[k < LOG_SIDES ? k + 1 : 1], ring[k > 0 ? k - 1 : LOG_SIDES - 1]);
						vec3 normal = cross(across, round_way);
						float width = (float)j * sqrtf(dot(across, across));
						float u;
						float v;

						if (dot(normal, way) * sign < 0.0f)
						{
							normal = scale(normal, -1.0f);
						}
						if (dot(normal, normal) < 1e-14f)
						{
							normal = scale(way, sign);
						}
						if (strip == 0)
						{
							u = ring_length[k] / plant->bark_meters;
							v = width / plant->bark_meters;
						}
						else
						{
							log_wood_uv(&wood, ring_length[k], 0.37f + width, (float)k / (float)LOG_SIDES, 0.25f * (float)j, &u, &v);
						}
						plant->mesh.plant_extra = 0.4f;
						add_vertex(&plant->mesh, j == 0 ? from : to, normalized(normal), round_way, across, u, v);
					}
				}
				for (int k = 0; k < LOG_SIDES; k++)
				{
					uint32_t a = first + (uint32_t)k;
					uint32_t b = a + 1;
					uint32_t c = a + (uint32_t)(LOG_SIDES + 1);
					uint32_t d = c + 1;
					vec3 facing = scale(way, sign);

					facing_triangle(&plant->mesh, material, a, c, b, facing);
					facing_triangle(&plant->mesh, material, b, c, d, facing);
				}
			}
			// The shell's inside down to the core, facing in
			{
				uint32_t first = (uint32_t)plant->mesh.vertex_count;
				float shell_round = 2.0f * PI_F * shape.radius * shell;

				for (int j = 0; j <= LOG_INNER_RINGS; j++)
				{
					for (int k = 0; k <= LOG_SIDES; k++)
					{
						int next = k < LOG_SIDES ? k + 1 : 1;
						int last = k > 0 ? k - 1 : LOG_SIDES - 1;
						float along = ends[e][k] + (float)j / (float)LOG_INNER_RINGS * (core - ends[e][k]);
						vec3 round_way = sub(inner[j][next], inner[j][last]);
						vec3 along_way = sub(inner[j < LOG_INNER_RINGS ? j + 1 : j][k], inner[j > 0 ? j - 1 : j][k]);
						vec3 normal = cross(round_way, along_way);
						vec3 toward = sub(log_middle(&shape, along), inner[j][k]);
						float u;
						float v;

						if (dot(normal, toward) < 0.0f)
						{
							normal = scale(normal, -1.0f);
						}
						log_wood_uv(&wood, shell_round * (float)k / (float)LOG_SIDES, along, (float)k / (float)LOG_SIDES,
							(float)j / (float)LOG_INNER_RINGS, &u, &v);
						plant->mesh.plant_extra = 0.2f;
						add_vertex(&plant->mesh, inner[j][k], normalized(normal), round_way, along_way, u, v);
						shade_vertices(&plant->mesh, (uint32_t)plant->mesh.vertex_count - 1u, 1u,
							1.0f - 0.45f * (float)j / (float)LOG_INNER_RINGS * (hollow > 0.0f && e == 0 ? 1.0f : 0.3f));
					}
				}
				for (int j = 0; j < LOG_INNER_RINGS; j++)
				{
					for (int k = 0; k < LOG_SIDES; k++)
					{
						uint32_t a = first + (uint32_t)(j * (LOG_SIDES + 1) + k);
						uint32_t b = a + 1;
						uint32_t c = a + (uint32_t)(LOG_SIDES + 1);
						uint32_t d = c + 1;
						float along = ends[e][k] + ((float)j + 0.5f) / (float)LOG_INNER_RINGS * (core - ends[e][k]);
						vec3 toward = sub(log_middle(&shape, along), inner[j][k]);

						facing_triangle(&plant->mesh, wood.material, a, b, c, toward);
						facing_triangle(&plant->mesh, wood.material, b, d, c, toward);
					}
				}
			}
			// The core (or the hollow's floor): the end's picture
			{
				vec3 middle = log_middle(&shape, core);

				plant->mesh.plant_extra = 0.2f;
				log_disc(plant, middle, inner[LOG_INNER_RINGS], LOG_SIDES, end_place, &wood, scale(way, sign), 0.84f * shell);
			}
		}
	}
	plant->mesh.plant_extra = 1.0f;
	// The limbs: out of the trunk from inside it, leaning towards its tip
	for (int n = 0; n < limb_count; n++)
	{
		bool branch = n >= limb_count - branch_count;
		vec3 way;
		vec3 side;
		vec3 up;
		vec3 out;
		vec3 base;
		float trunk_radius = log_radius(&shape, limb_angle[n], limb_along[n]);

		log_frame(&shape, limb_along[n], &way, &side, &up);
		out = add(scale(side, cosf(limb_angle[n])), scale(up, sinf(limb_angle[n])));
		base = add(log_middle(&shape, limb_along[n]), scale(out, trunk_radius * 0.5f));
		log_limb(plant, &wood, end_place, base, normalized(add(scale(out, cosf(limb_tilt[n])), scale(way, sinf(limb_tilt[n])))),
			trunk_radius * 0.5f, limb_length[n], limb_radius[n], branch, branch ? 1 : 0);
	}
}

static void grow_mushroom(plant_t *plant)
{
	int count = plant->cluster_minimum + random_index(plant->cluster_maximum - plant->cluster_minimum + 1);
	// (all of them bigger or smaller: the recipe's size)
	float scale_all = plant->mushroom.size > 0.0f ? fminf(plant->mushroom.size, 20.0f) : 1.0f;

	for (int m = 0; m < count; m++)
	{
		float size = m == 0 ? 1.0f : random_between(0.5f, 0.95f);
		float azimuth = random_between(0.0f, 2.0f * PI_F);
		vec3 out = v3(cosf(azimuth), 0.0f, sinf(azimuth));
		// (their caps not in one another: as far apart as they are wide,
		// a little more or less)
		float distance = m == 0 ? 0.0f : plant->height * fmaxf(plant->mushroom.cap_width, 0.05f) * (1.0f + size) * random_between(0.8f, 1.2f);
		float lean = m == 0 ? random_between(0.0f, 0.08f) : random_between(0.08f, 0.3f);
		vec3 axis = normalized(add(v3(0.0f, 1.0f, 0.0f), scale(out, lean)));

		add_mushroom(plant, scale(out, distance * scale_all), axis, plant->height * size * scale_all);
	}
}

// ---------------------------------------------------------------------------
// .pobj out

// A file's name relative to the data directory (as the game names it);
// false if it is not under it
// The part of path under the data directory: as given ("data/textures/x.png"
// under "data"), or named from the data directory ("textures/x.png"), or
// else as the files really are (an absolute path from a dialog,
// "../data/...", a link), each made absolute
static bool data_relative_as_given(const char *path, const char *directory_given, char *out, size_t out_size)
{
	char directory[PATH_LENGTH];
	size_t length;

	snprintf(directory, sizeof(directory), "%s", directory_given);
	length = strlen(directory);
	while (length > 0 && directory[length - 1] == '/')
	{
		directory[--length] = '\0';
	}
	while (path[0] == '.' && path[1] == '/')
	{
		path += 2;
	}
	if (length == 0 || strncmp(path, directory, length) != 0 || path[length] != '/')
	{
		return false;
	}
	snprintf(out, out_size, "%s", path + length + 1);
	return true;
}

static bool data_relative(const char *path, const char *data_directory, char *out, size_t out_size)
{
	char real_path[4096];
	char real_directory[4096];

	if (data_relative_as_given(path, data_directory, out, out_size))
	{
		return true;
	}
	// Named as the game names it, under the data directory ("textures/bark.png")
	{
		char under[PATH_LENGTH * 2];
		FILE *file;

		snprintf(under, sizeof(under), "%s/%s", data_directory, path);
		file = path[0] != '/' ? fopen(under, "rb") : NULL;
		if (file != NULL)
		{
			fclose(file);
			snprintf(out, out_size, "%s", path);
			return true;
		}
	}
	return tool_real_path(path, real_path, sizeof(real_path)) && tool_real_path(data_directory, real_directory, sizeof(real_directory))
		&& data_relative_as_given(real_path, real_directory, out, out_size);
}

typedef struct
{
	char names[8][PATH_LENGTH];         // the texture files named (relative to data/)
	int count;
} references_t;

static int add_reference(references_t *references, const char *name)
{
	for (int i = 0; i < references->count; i++)
	{
		if (strcmp(references->names[i], name) == 0)
		{
			return i;
		}
	}
	snprintf(references->names[references->count], PATH_LENGTH, "%s", name);
	return references->count++;
}

static bool write_pobj(const char *path, const mesh_t *mesh, const references_t *references, const int material_textures[MATERIAL_COUNT][3],
	const float bark_color[3], const object_file_plant_material_t *plant_materials, const object_file_month_cell_t *month_cells,
	int month_cell_count, bool still, bool solid_wood)
{
	static const char *const names[MATERIAL_COUNT] = { "trunk", "bark", "foliage", "fruit", OBJECT_FILE_SNOW_MATERIAL };
	object_file_header_t header;
	FILE *file = fopen(path, "wb");
	uint32_t offset = 0;
	uint32_t material_count = 0;

	if (file == NULL)
	{
		plant_error("Cannot write '%s'\n", path);
		return false;
	}
	memset(&header, 0, sizeof(header));
	memcpy(header.magic, OBJECT_FILE_MAGIC, 4);
	header.version = OBJECT_FILE_VERSION;
	header.vertex_count = (uint32_t)mesh->vertex_count;
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		header.index_count += (uint32_t)mesh->index_count[m];
		material_count += mesh->index_count[m] > 0 ? 1u : 0u;
		for (int k = 0; k < 3 && (mesh->lod_meshes || mesh->lod_mesh_of[m]) && mesh->index_count[m] > 0; k++)
		{
			header.index_count += (uint32_t)mesh->lod_mesh_index_count[m][k];
		}
	}
	if (mesh->leaf_triangle_index_count + mesh->leaf_triangle_far_index_count > 0)
	{
		header.index_count += (uint32_t)(mesh->leaf_triangle_index_count + mesh->leaf_triangle_far_index_count);
		material_count++;
	}
	if (mesh->far_wood_index_count + mesh->far_trunk_index_count > 0)
	{
		header.index_count += (uint32_t)(mesh->far_wood_index_count + mesh->far_trunk_index_count);
		material_count++;
	}
	header.material_count = material_count;
	header.texture_count = (uint32_t)references->count;
	memcpy(header.bounds_minimum, &mesh->minimum, sizeof(float) * 3);
	memcpy(header.bounds_maximum, &mesh->maximum, sizeof(float) * 3);
	// A plant: what each vertex is on it, and its materials through the seasons
	header.flags = mesh->plant_vertices != NULL && plant_materials != NULL ? OBJECT_FILE_PLANT : 0u;
	header.flags |= still ? OBJECT_FILE_STILL : 0u;
	header.flags |= (header.flags & OBJECT_FILE_PLANT) && mesh->snow_vertices != NULL ? OBJECT_FILE_SNOW : 0u;
	header.month_cell_count = (header.flags & OBJECT_FILE_PLANT) ? (uint32_t)month_cell_count : 0u;
	// (its levels' and its picture's distances, where its recipe gave them)
	header.flags |= (mesh->lod_meshes && mesh->lod_meters[0] > 0.0f) || mesh->impostor_meters > 0.0f ? OBJECT_FILE_LOD_METERS : 0u;
	fwrite(&header, sizeof(header), 1, file);
	fwrite(mesh->vertices, sizeof(object_file_vertex_t), mesh->vertex_count, file);
	if (header.flags & OBJECT_FILE_PLANT)
	{
		fwrite(mesh->plant_vertices, sizeof(object_file_plant_vertex_t), mesh->vertex_count, file);
		if (header.flags & OBJECT_FILE_SNOW)
		{
			fwrite(mesh->snow_vertices, sizeof(object_file_snow_vertex_t), mesh->vertex_count, file);
		}
	}
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		size_t written = mesh->index_count[m];

		for (int k = 0; k < 3 && (mesh->lod_meshes || mesh->lod_mesh_of[m]) && mesh->index_count[m] > 0; k++)
		{
			written += mesh->lod_mesh_index_count[m][k];
		}
		fwrite(mesh->indices[m], sizeof(uint32_t), written, file);
	}
	fwrite(mesh->leaf_triangle_indices, sizeof(uint32_t), mesh->leaf_triangle_index_count + mesh->leaf_triangle_far_index_count, file);
	fwrite(mesh->far_wood_indices, sizeof(uint32_t), mesh->far_wood_index_count + mesh->far_trunk_index_count, file);
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		object_file_material_t material;

		if (mesh->index_count[m] == 0)
		{
			continue;
		}
		memset(&material, 0, sizeof(material));
		snprintf(material.name, sizeof(material.name), "%s", names[m]);
		// (a mushroom: a solid, its faces the right way round; no cut out
		// card that would shake in the wind or fall in the autumn)
		material.flags = m == MATERIAL_FOLIAGE ? OBJECT_MATERIAL_ALPHA_TESTED | OBJECT_MATERIAL_DOUBLE_SIDED | OBJECT_MATERIAL_LIGHTING_NORMALS
			: (m == MATERIAL_FRUIT && still ? OBJECT_MATERIAL_PASSABLE
			: (m == MATERIAL_FRUIT ? OBJECT_MATERIAL_ALPHA_TESTED | OBJECT_MATERIAL_DOUBLE_SIDED | OBJECT_MATERIAL_PASSABLE
			: ((m == MATERIAL_BARK && !solid_wood) || m == MATERIAL_SNOW ? OBJECT_MATERIAL_PASSABLE : 0u)));
		material.flags |= (mesh->lods[m] ? OBJECT_MATERIAL_LODS : 0u) | (mesh->shuffled[m] ? OBJECT_MATERIAL_SHUFFLED : 0u);
		memcpy(material.lod_index_count, mesh->lod_index_count[m], sizeof(material.lod_index_count));
		material.index_offset = offset;
		material.index_count = (uint32_t)mesh->index_count[m];
		offset += material.index_count;
		// (its levels' own meshes after its own)
		if (mesh->lod_meshes || mesh->lod_mesh_of[m])
		{
			// (not shuffled: the game would thin each level's foliage out
			// again, from its first cards, as the old way's whole one)
			material.flags &= ~OBJECT_MATERIAL_SHUFFLED;
			material.flags |= OBJECT_MATERIAL_LODS | OBJECT_MATERIAL_LOD_MESHES;
			for (int k = 0; k < 3; k++)
			{
				material.lod_index_count[k] = (uint32_t)mesh->lod_mesh_index_count[m][k];
				offset += material.lod_index_count[k];
			}
		}
		for (int k = 0; k < 4; k++)
		{
			material.base_color[k] = 1.0f;
		}
		// Without a texture of its own, the bark is a plain color (a herb's
		// trunk material, its stalks' rings, browner: towards a dry tan)
		if (m != MATERIAL_FOLIAGE && m != MATERIAL_FRUIT && m != MATERIAL_SNOW && material_textures[m][0] < 0)
		{
			memcpy(material.base_color, bark_color, sizeof(float) * 3);
			if (m == MATERIAL_TRUNK && mesh->herb)
			{
				const float tan_color[3] = { 0.55f, 0.42f, 0.22f };

				for (int k = 0; k < 3; k++)
				{
					material.base_color[k] = bark_color[k] * 0.4f + tan_color[k] * 0.6f;
				}
			}
		}
		material.metallic = 1.0f;
		material.roughness = 1.0f;
		material.normal_scale = 1.0f;
		material.occlusion_strength = 1.0f;
		material.alpha_cutoff = 0.5f;
		material.base_color_texture = material_textures[m][0];
		material.normal_texture = material_textures[m][1];
		material.orm_texture = material_textures[m][2];
		material.emissive_texture = -1;
		if (material_textures[m][2] < 0)
		{
			// No arm map: rough, not metal (the factors alone)
			material.metallic = 0.0f;
			material.roughness = 0.9f;
		}
		fwrite(&material, sizeof(material), 1, file);
	}
	// The levels 2 and 3 of their own of the leaves, then of the wood
	for (int which = 0; which < 2; which++)
	{
		bool wood = which == 1;
		size_t index_count = wood ? mesh->far_wood_index_count : mesh->leaf_triangle_index_count;
		size_t far_index_count = wood ? mesh->far_trunk_index_count : mesh->leaf_triangle_far_index_count;
		object_file_material_t material;

		if (index_count + far_index_count == 0)
		{
			continue;
		}
		memset(&material, 0, sizeof(material));
		snprintf(material.name, sizeof(material.name), "%s", wood ? OBJECT_FILE_FAR_WOOD_MATERIAL : OBJECT_FILE_LEAF_TRIANGLES_MATERIAL);
		material.flags = OBJECT_MATERIAL_PASSABLE | OBJECT_MATERIAL_LODS | OBJECT_MATERIAL_LOD_MESHES
			| (wood ? 0u : OBJECT_MATERIAL_DOUBLE_SIDED | OBJECT_MATERIAL_LIGHTING_NORMALS);
		material.index_offset = offset;
		material.lod_index_count[1] = (uint32_t)index_count;
		material.lod_index_count[2] = (uint32_t)far_index_count;
		offset += (uint32_t)(index_count + far_index_count);
		for (int k = 0; k < 4; k++)
		{
			material.base_color[k] = 1.0f;
		}
		material.roughness = 0.9f;
		material.normal_scale = 1.0f;
		material.occlusion_strength = 1.0f;
		material.alpha_cutoff = 0.5f;
		material.base_color_texture = material_textures[wood ? MATERIAL_TRUNK : MATERIAL_FOLIAGE][0];
		material.normal_texture = -1;
		material.orm_texture = -1;
		material.emissive_texture = -1;
		if (wood && material.base_color_texture < 0)
		{
			memcpy(material.base_color, bark_color, sizeof(float) * 3);
		}
		fwrite(&material, sizeof(material), 1, file);
	}
	for (int m = 0; m < MATERIAL_COUNT && (header.flags & OBJECT_FILE_PLANT); m++)
	{
		if (mesh->index_count[m] > 0)
		{
			fwrite(&plant_materials[m], sizeof(object_file_plant_material_t), 1, file);
		}
	}
	if (mesh->leaf_triangle_index_count + mesh->leaf_triangle_far_index_count > 0 && (header.flags & OBJECT_FILE_PLANT))
	{
		fwrite(&plant_materials[MATERIAL_FOLIAGE], sizeof(object_file_plant_material_t), 1, file);
	}
	if (mesh->far_wood_index_count + mesh->far_trunk_index_count > 0 && (header.flags & OBJECT_FILE_PLANT))
	{
		fwrite(&plant_materials[MATERIAL_TRUNK], sizeof(object_file_plant_material_t), 1, file);
	}
	if (header.month_cell_count > 0)
	{
		fwrite(month_cells, sizeof(object_file_month_cell_t), header.month_cell_count, file);
	}
	for (int t = 0; t < references->count; t++)
	{
		object_file_texture_t texture;
		size_t length = strlen(references->names[t]) + 1;
		size_t padded = (length + 3) & ~(size_t)3;
		char name[PATH_LENGTH + 4];

		memset(&texture, 0, sizeof(texture));
		texture.kind = OBJECT_TEXTURE_REFERENCE;
		texture.compressed_size = (uint32_t)padded;
		memset(name, 0, sizeof(name));
		memcpy(name, references->names[t], length);
		fwrite(&texture, sizeof(texture), 1, file);
		fwrite(name, 1, padded, file);
	}
	if (header.flags & OBJECT_FILE_LOD_METERS)
	{
		object_file_lod_meters_t lod_meters;

		memset(&lod_meters, 0, sizeof(lod_meters));
		if (mesh->lod_meshes)
		{
			memcpy(lod_meters.level_meters, mesh->lod_meters, sizeof(lod_meters.level_meters));
		}
		lod_meters.impostor_meters = mesh->impostor_meters;
		fwrite(&lod_meters, sizeof(lod_meters), 1, file);
	}
	fclose(file);
	return true;
}

// The foliage deep in a crown is in the shade of the rest: darker the
// nearer the trunk it is, of how far the crown reaches out at its height,
// and a little darker low down. Only the foliage's vertices

// A material's triangles in the order of their branches' levels (counting,
// so each level keeps its order); level k + 1 of detail keeps the levels up
// to deepest - 1 - k
static void sort_by_level(mesh_t *mesh, int material, const uint8_t *levels, int deepest)
{
	size_t triangles = mesh->index_count[material] / 3;
	size_t level_count[256];
	size_t start[256];
	size_t running = 0;
	uint32_t *sorted;

	if (triangles == 0 || levels == NULL)
	{
		return;
	}
	memset(level_count, 0, sizeof(level_count));
	for (size_t t = 0; t < triangles; t++)
	{
		level_count[levels[t]]++;
	}
	sorted = checked_realloc(NULL, triangles * 3 * sizeof(uint32_t));
	for (int l = 0; l < 256; l++)
	{
		start[l] = running;
		running += level_count[l];
	}
	for (size_t t = 0; t < triangles; t++)
	{
		memcpy(&sorted[start[levels[t]]++ * 3], &mesh->indices[material][t * 3], 3 * sizeof(uint32_t));
	}
	memcpy(mesh->indices[material], sorted, triangles * 3 * sizeof(uint32_t));
	free(sorted);
	for (int k = 0; k < 3; k++)
	{
		size_t kept = 0;

		for (int l = 0; l <= deepest - 1 - k; l++)
		{
			kept += level_count[l];
		}
		mesh->lod_index_count[material][k] = (uint32_t)(kept * 3);
	}
	mesh->lods[material] = true;
}

// A tree's levels of detail (OBJECT_MATERIAL_LODS): its bark's triangles in
// the order of their levels, the trunk's branches first, so that the first
// part of them is the tree without its finest branches (those that hold the
// twigs and the leaves, and the fruit's stalks), a smaller part without the
// next ones too, and none; its foliage in a random order (whole cards), so
// any first part of it is the crown thinned out evenly; its fruit gone
// after the first level
static void finish_lods(mesh_t *mesh)
{
	size_t triangles = mesh->index_count[MATERIAL_BARK] / 3;
	int deepest = 0;

	for (size_t t = 0; t < triangles; t++)
	{
		if (mesh->bark_levels[t] != BARK_LEVEL_STALK && mesh->bark_levels[t] > deepest)
		{
			deepest = mesh->bark_levels[t];
		}
	}
	sort_by_level(mesh, MATERIAL_BARK, mesh->bark_levels, deepest);
	// The foliage's cards shuffled (each card is six indices in a row)
	{
		size_t cards = mesh->index_count[MATERIAL_FOLIAGE] / 6;
		uint32_t *indices = mesh->indices[MATERIAL_FOLIAGE];
		uint8_t *vertex_ranks = NULL;

		// The ranks (needle cones' strips) by vertex, before the shuffle
		// moves the triangles away from theirs
		if (mesh->foliage_ranks != NULL)
		{
			bool any = false;

			vertex_ranks = calloc(mesh->vertex_count > 0 ? mesh->vertex_count : 1, 1);
			for (size_t t = 0; t < mesh->index_count[MATERIAL_FOLIAGE] / 3; t++)
			{
				vertex_ranks[indices[t * 3]] = mesh->foliage_ranks[t];
				any = any || mesh->foliage_ranks[t] != 0;
			}
			if (!any)
			{
				free(vertex_ranks);
				vertex_ranks = NULL;
			}
		}
		if (cards > 1 && mesh->index_count[MATERIAL_FOLIAGE] % 6 == 0)
		{
			// Whole cards shuffled: a curved twig is many quads sharing
			// vertices (one card), a flat picture one quad. A quad starts a
			// new card when it uses no vertex up to the highest one seen so
			// far (each card's vertices come after the one before's)
			size_t *unit_start = checked_realloc(NULL, sizeof(size_t) * (cards + 1));
			size_t *order;
			uint32_t *shuffled;
			size_t units = 0;
			size_t at = 0;
			uint32_t highest = 0;

			for (size_t c = 0; c < cards; c++)
			{
				uint32_t lowest = indices[c * 6];
				uint32_t top = indices[c * 6];

				for (int k = 1; k < 6; k++)
				{
					lowest = indices[c * 6 + k] < lowest ? indices[c * 6 + k] : lowest;
					top = indices[c * 6 + k] > top ? indices[c * 6 + k] : top;
				}
				if (c == 0 || lowest > highest)
				{
					unit_start[units++] = c;
				}
				highest = c == 0 || top > highest ? top : highest;
			}
			unit_start[units] = cards;
			order = checked_realloc(NULL, sizeof(size_t) * units);
			shuffled = checked_realloc(NULL, sizeof(uint32_t) * cards * 6);
			for (size_t u = 0; u < units; u++)
			{
				order[u] = u;
			}
			for (size_t u = units - 1; u > 0; u--)
			{
				size_t other = (size_t)(random_unit() * (float)(u + 1));
				size_t swap;

				other = other > u ? u : other;
				swap = order[u];
				order[u] = order[other];
				order[other] = swap;
			}
			for (size_t u = 0; u < units; u++)
			{
				size_t first = unit_start[order[u]];
				size_t count = unit_start[order[u] + 1] - first;

				memcpy(&shuffled[at * 6], &indices[first * 6], count * 6 * sizeof(uint32_t));
				at += count;
			}
			memcpy(indices, shuffled, sizeof(uint32_t) * cards * 6);
			free(shuffled);
			free(order);
			free(unit_start);
			mesh->shuffled[MATERIAL_FOLIAGE] = true;
			// Ranked cards (needle cones' strips): by their ranks, still
			// shuffled within each, so that a first share keeps every
			// cone, thinned evenly round it
			if (vertex_ranks != NULL)
			{
				size_t rank_count[256];
				size_t start[256];
				size_t running = 0;
				uint8_t *card_ranks = checked_realloc(NULL, cards);
				uint32_t *sorted = checked_realloc(NULL, cards * 6 * sizeof(uint32_t));

				memset(rank_count, 0, sizeof(rank_count));
				// (each card its own vertices: its rank by its first one's)
				for (size_t c = 0; c < cards; c++)
				{
					card_ranks[c] = vertex_ranks[indices[c * 6]];
				}
				for (size_t c = 0; c < cards; c++)
				{
					rank_count[card_ranks[c]]++;
				}
				for (int r = 0; r < 256; r++)
				{
					start[r] = running;
					running += rank_count[r];
				}
				for (size_t c = 0; c < cards; c++)
				{
					memcpy(&sorted[start[card_ranks[c]]++ * 6], &indices[c * 6], 6 * sizeof(uint32_t));
				}
				memcpy(indices, sorted, cards * 6 * sizeof(uint32_t));
				free(sorted);
				free(card_ranks);
			}
		}
		free(vertex_ranks);
	}
	if (mesh->index_count[MATERIAL_FRUIT] > 0)
	{
		mesh->lods[MATERIAL_FRUIT] = true;
		mesh->lod_index_count[MATERIAL_FRUIT][0] = (uint32_t)mesh->index_count[MATERIAL_FRUIT];
	}
}

#define SHADE_BANDS 24

// The crown's own shade, by the crown as it grew: how much of the sky each
// leaf sees through the rest of the plant, and which way most of it lies.
// The plant's triangles are spread into a grid of cells (so much leaf and
// bark, by area, in each: a crown seen from afar is a haze of leaves, not
// cards), and from each foliage vertex rays go out all round through it,
// each losing by what it crosses. What gets out, the higher rays counting
// for more (the sky is above, the ground gives little back), is the sky
// the leaf sees; the rays that got out, added up, point to its open side.
// (The same every time a plant is grown: nothing random in it.)
#define CROWN_GRID_CELLS 40             // along the plant's longest side
#define CROWN_RAYS 32
#define CROWN_EXTINCTION 0.3f           // what a ray loses crossing leaves: per square meter of them in a cubic meter, a meter (cards half empty, turned every way)
#define CROWN_BARK_WEIGHT 2.0f          // wood is not half empty
#define CROWN_SHADE_FLOOR 0.25f         // the darkest leaf's share of the light (the most open one's: 1)
#define CROWN_OPEN_SIDE 2.5f            // a leaf's normal: this much towards its open side (by how one-sided the open is, 0..0.5 or so)...
#define CROWN_OPEN_UP 0.35f             // ...and this much up

typedef struct
{
	int cells[3];
	float cell_meters;
	vec3 corner;
	float *area;                       // square meters of leaf and bark in each cell
} crown_grid_t;

static float crown_grid_at(const crown_grid_t *grid, vec3 point)
{
	float x = (point.x - grid->corner.x) / grid->cell_meters - 0.5f;
	float y = (point.y - grid->corner.y) / grid->cell_meters - 0.5f;
	float z = (point.z - grid->corner.z) / grid->cell_meters - 0.5f;
	int x0 = (int)floorf(x);
	int y0 = (int)floorf(y);
	int z0 = (int)floorf(z);
	float fx = x - (float)x0;
	float fy = y - (float)y0;
	float fz = z - (float)z0;
	float sum = 0.0f;

	for (int corner = 0; corner < 8; corner++)
	{
		int cx = x0 + (corner & 1);
		int cy = y0 + ((corner >> 1) & 1);
		int cz = z0 + ((corner >> 2) & 1);
		float weight = ((corner & 1) != 0 ? fx : 1.0f - fx) * (((corner >> 1) & 1) != 0 ? fy : 1.0f - fy) * (((corner >> 2) & 1) != 0 ? fz : 1.0f - fz);

		if (cx >= 0 && cy >= 0 && cz >= 0 && cx < grid->cells[0] && cy < grid->cells[1] && cz < grid->cells[2])
		{
			sum += weight * grid->area[((size_t)cz * (size_t)grid->cells[1] + (size_t)cy) * (size_t)grid->cells[0] + (size_t)cx];
		}
	}
	return sum;
}

// (the radical inverse of index in base: points spread evenly, the same
// every time the plant is grown)
static float crown_spread(unsigned index, unsigned base)
{
	float result = 0.0f;
	float fraction = 1.0f / (float)base;

	while (index > 0)
	{
		result += fraction * (float)(index % base);
		index /= base;
		fraction /= (float)base;
	}
	return result;
}

// sky: 0..1 for each foliage vertex (1: the most open of them); open: the
// normal it is to be lit by. false: no memory (nothing filled)
static bool occlude_crown(const mesh_t *mesh, const bool *foliage, float *sky, vec3 *open)
{
	crown_grid_t grid;
	vec3 size = sub(mesh->maximum, mesh->minimum);
	float longest = fmaxf(fmaxf(size.x, size.y), fmaxf(size.z, 1e-3f));
	vec3 rays[CROWN_RAYS];
	float ray_weights[CROWN_RAYS];
	float weight_sum = 0.0f;
	float most = 0.0f;
	size_t cell_count;

	grid.cell_meters = longest / (float)CROWN_GRID_CELLS;
	grid.corner = sub(mesh->minimum, v3(grid.cell_meters, grid.cell_meters, grid.cell_meters));
	grid.cells[0] = (int)ceilf(size.x / grid.cell_meters) + 2;
	grid.cells[1] = (int)ceilf(size.y / grid.cell_meters) + 2;
	grid.cells[2] = (int)ceilf(size.z / grid.cell_meters) + 2;
	cell_count = (size_t)grid.cells[0] * (size_t)grid.cells[1] * (size_t)grid.cells[2];
	grid.area = calloc(cell_count, sizeof(float));
	if (grid.area == NULL)
	{
		return false;
	}
	// The triangles' area into the cells: points spread over each, as many
	// as it is large
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		float weight = m == MATERIAL_BARK ? CROWN_BARK_WEIGHT : 1.0f;

		for (size_t i = 0; i + 2 < mesh->index_count[m]; i += 3)
		{
			const float *pa = mesh->vertices[mesh->indices[m][i]].position;
			const float *pb = mesh->vertices[mesh->indices[m][i + 1]].position;
			const float *pc = mesh->vertices[mesh->indices[m][i + 2]].position;
			vec3 a = v3(pa[0], pa[1], pa[2]);
			vec3 ab = sub(v3(pb[0], pb[1], pb[2]), a);
			vec3 ac = sub(v3(pc[0], pc[1], pc[2]), a);
			vec3 normal = cross(ab, ac);
			float area = 0.5f * sqrtf(dot(normal, normal));
			int points = (int)ceilf(area / (0.5f * grid.cell_meters * grid.cell_meters));

			points = points < 1 ? 1 : (points > 256 ? 256 : points);
			for (int k = 0; k < points; k++)
			{
				float u = crown_spread((unsigned)k + 1u, 2u);
				float v = crown_spread((unsigned)k + 1u, 3u);
				vec3 point;
				int cx;
				int cy;
				int cz;

				if (u + v > 1.0f)
				{
					u = 1.0f - u;
					v = 1.0f - v;
				}
				point = add(a, add(scale(ab, u), scale(ac, v)));
				cx = (int)((point.x - grid.corner.x) / grid.cell_meters);
				cy = (int)((point.y - grid.corner.y) / grid.cell_meters);
				cz = (int)((point.z - grid.corner.z) / grid.cell_meters);
				if (cx >= 0 && cy >= 0 && cz >= 0 && cx < grid.cells[0] && cy < grid.cells[1] && cz < grid.cells[2])
				{
					grid.area[((size_t)cz * (size_t)grid.cells[1] + (size_t)cy) * (size_t)grid.cells[0] + (size_t)cx] += weight * area / (float)points;
				}
			}
		}
	}
	// The rays: evenly all round, the higher ones weighing more
	for (int r = 0; r < CROWN_RAYS; r++)
	{
		float height = 1.0f - 2.0f * ((float)r + 0.5f) / (float)CROWN_RAYS;
		float around = 2.399963f * (float)r;
		float flat = sqrtf(fmaxf(1.0f - height * height, 0.0f));

		rays[r] = v3(cosf(around) * flat, height, sinf(around) * flat);
		ray_weights[r] = 0.25f + 0.75f * (0.5f + 0.5f * height);
		weight_sum += ray_weights[r];
	}
	{
		float step = 0.75f * grid.cell_meters;
		// (what a step loses: the area in a cell over its volume, times
		// the step)
		float loss = CROWN_EXTINCTION * step / (grid.cell_meters * grid.cell_meters * grid.cell_meters);
		int steps = (int)(2.0f * (float)(CROWN_GRID_CELLS + 2) / 0.75f);

		for (size_t i = 0; i < mesh->vertex_count; i++)
		{
			const float *p = mesh->vertices[i].position;
			vec3 from = v3(p[0], p[1], p[2]);
			vec3 opening = v3(0.0f, 0.0f, 0.0f);
			float seen = 0.0f;
			float all_out = 0.0f;

			if (!foliage[i])
			{
				continue;
			}
			for (int r = 0; r < CROWN_RAYS; r++)
			{
				float crossed = 0.0f;
				float got_out;

				// (from a cell away: not through the leaf's own card)
				for (int k = 0; k < steps && crossed < 8.0f; k++)
				{
					vec3 point = add(from, scale(rays[r], grid.cell_meters + ((float)k + 0.5f) * step));

					if (point.x < grid.corner.x || point.y < grid.corner.y || point.z < grid.corner.z
						|| point.x > grid.corner.x + (float)grid.cells[0] * grid.cell_meters
						|| point.y > grid.corner.y + (float)grid.cells[1] * grid.cell_meters
						|| point.z > grid.corner.z + (float)grid.cells[2] * grid.cell_meters)
					{
						break;
					}
					crossed += loss * crown_grid_at(&grid, point);
				}
				got_out = expf(-crossed);
				seen += ray_weights[r] * got_out;
				opening = add(opening, scale(rays[r], got_out));
				all_out += got_out;
			}
			// (which side is the more open, whatever the height: the rays
			// that got out, over how much did; none where it is as open,
			// or as shut, all round)
			opening = scale(opening, 1.0f / fmaxf(all_out, 1e-4f));
			sky[i] = seen / weight_sum;
			most = fmaxf(most, sky[i]);
			// The normal the sun lights it by: towards the open side, and
			// up (a leaf deep inside, or in a thin crown: mostly up)
			open[i] = normalized(add(scale(opening, CROWN_OPEN_SIDE), v3(0.0f, CROWN_OPEN_UP, 0.0f)));
		}
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		if (foliage[i])
		{
			sky[i] = most > 1e-6f ? fminf(sky[i] / most, 1.0f) : 1.0f;
		}
	}
	free(grid.area);
	return true;
}

static void shade_crown(mesh_t *mesh)
{
	float reach[SHADE_BANDS];
	// Each band's middle (a leaning tree's crown is not over its foot)
	float middle_x[SHADE_BANDS];
	float middle_z[SHADE_BANDS];
	float middle_count[SHADE_BANDS];
	float bottom = mesh->minimum.y;
	float height = fmaxf(mesh->maximum.y - mesh->minimum.y, 1e-3f);
	bool *foliage = calloc(mesh->vertex_count > 0 ? mesh->vertex_count : 1, sizeof(bool));
	// (occlude_crown's: the sky each foliage vertex sees, the way to it)
	float *sky = calloc(mesh->vertex_count > 0 ? mesh->vertex_count : 1, sizeof(float));
	vec3 *open = calloc(mesh->vertex_count > 0 ? mesh->vertex_count : 1, sizeof(vec3));
	bool occluded;

	if (foliage == NULL || sky == NULL || open == NULL)
	{
		free(foliage);
		free(sky);
		free(open);
		return;
	}
	for (size_t i = 0; i < mesh->index_count[MATERIAL_FOLIAGE]; i++)
	{
		foliage[mesh->indices[MATERIAL_FOLIAGE][i]] = true;
	}
	occluded = occlude_crown(mesh, foliage, sky, open);
	for (int b = 0; b < SHADE_BANDS; b++)
	{
		reach[b] = 0.0f;
		middle_x[b] = 0.0f;
		middle_z[b] = 0.0f;
		middle_count[b] = 0.0f;
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		const float *p = mesh->vertices[i].position;
		int band = (int)((p[1] - bottom) / height * (float)SHADE_BANDS);

		if (foliage[i])
		{
			band = band < 0 ? 0 : (band >= SHADE_BANDS ? SHADE_BANDS - 1 : band);
			middle_x[band] += p[0];
			middle_z[band] += p[2];
			middle_count[band] += 1.0f;
		}
	}
	for (int b = 0; b < SHADE_BANDS; b++)
	{
		middle_x[b] = middle_count[b] > 0.0f ? middle_x[b] / middle_count[b] : 0.0f;
		middle_z[b] = middle_count[b] > 0.0f ? middle_z[b] / middle_count[b] : 0.0f;
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		const float *p = mesh->vertices[i].position;
		int band = (int)((p[1] - bottom) / height * (float)SHADE_BANDS);

		if (foliage[i])
		{
			float dx;
			float dz;

			band = band < 0 ? 0 : (band >= SHADE_BANDS ? SHADE_BANDS - 1 : band);
			dx = p[0] - middle_x[band];
			dz = p[2] - middle_z[band];
			reach[band] = fmaxf(reach[band], sqrtf(dx * dx + dz * dz));
		}
	}
	// Smoothed over the bands next to each (a thin band would be all "outside")
	{
		float smoothed[SHADE_BANDS];

		for (int b = 0; b < SHADE_BANDS; b++)
		{
			smoothed[b] = reach[b];
			if (b > 0)
			{
				smoothed[b] = fmaxf(smoothed[b], reach[b - 1]);
			}
			if (b + 1 < SHADE_BANDS)
			{
				smoothed[b] = fmaxf(smoothed[b], reach[b + 1]);
			}
		}
		memcpy(reach, smoothed, sizeof(reach));
	}
	{
		float lowest = 1e30f;
		float highest = -1e30f;

		for (size_t i = 0; i < mesh->vertex_count; i++)
		{
			if (foliage[i])
			{
				lowest = fminf(lowest, mesh->vertices[i].position[1]);
				highest = fmaxf(highest, mesh->vertices[i].position[1]);
			}
		}
		for (size_t i = 0; i < mesh->vertex_count; i++)
		{
			const float *p = mesh->vertices[i].position;
			int band = (int)((p[1] - bottom) / height * (float)SHADE_BANDS);
			float out;
			float up;

			if (!foliage[i])
			{
				continue;
			}
			band = band < 0 ? 0 : (band >= SHADE_BANDS ? SHADE_BANDS - 1 : band);
			{
				float dx = p[0] - middle_x[band];
				float dz = p[2] - middle_z[band];

				out = reach[band] > 1e-3f ? fminf(sqrtf(dx * dx + dz * dz) / reach[band], 1.0f) : 1.0f;
			}
			up = highest > lowest ? (p[1] - lowest) / (highest - lowest) : 1.0f;
			// How far out in the crown, for the seasons (the outside turns first)
			mesh->plant_vertices[i].extra = out;
			(void)up;
			if (occluded)
			{
				// Lit by the sky it sees (the tangent's size: the game's
				// shade), and its normal the way to the open: the sun
				// lights the crown by its shape, not as a ball. The tangent
				// kept square to it
				vec3 tangent = v3(mesh->vertices[i].tangent[0], mesh->vertices[i].tangent[1], mesh->vertices[i].tangent[2]);

				tangent = sub(tangent, scale(open[i], dot(open[i], tangent)));
				if (dot(tangent, tangent) > 1e-8f)
				{
					tangent = normalized(tangent);
					memcpy(mesh->vertices[i].tangent, &tangent, sizeof(float) * 3);
				}
				memcpy(mesh->vertices[i].normal, &open[i], sizeof(float) * 3);
				mesh->vertices[i].tangent[3] *= CROWN_SHADE_FLOOR + (1.0f - CROWN_SHADE_FLOOR) * sky[i];
			}
			else
			{
				// (no memory for the grid: by how far in and how low)
				mesh->vertices[i].tangent[3] *= (1.0f - 0.55f * (1.0f - out)) * (1.0f - 0.15f * (1.0f - up));
			}
		}
	}
	free(foliage);
	free(sky);
	free(open);
}

// ---------------------------------------------------------------------------

// The public side (plant_grow.h)

int plant_kind_count(void)
{
	return (int)(sizeof(kinds) / sizeof(kinds[0]));
}

static const plant_kind_t *kind_at(int kind)
{
	return &kinds[kind >= 0 && kind < plant_kind_count() ? kind : 0];
}

const char *plant_kind_name(int kind) { return kind_at(kind)->name; }
bool plant_kind_is_tree(int kind) { return kind_at(kind)->shape == SHAPE_TREE; }
bool plant_kind_is_small(int kind)
{
	return kind_at(kind)->shape == SHAPE_TUFT || kind_at(kind)->shape == SHAPE_ROSETTE || kind_at(kind)->shape == SHAPE_FLOWER
		|| kind_at(kind)->shape == SHAPE_PALM;
}
bool plant_kind_is_mushroom(int kind) { return kind_at(kind)->shape == SHAPE_MUSHROOM; }
bool plant_kind_is_stump(int kind) { return shape_is_dead_wood(kind_at(kind)->shape); }
bool plant_kind_is_log(int kind) { return kind_at(kind)->shape == SHAPE_LOG; }
bool plant_kind_is_cactus(int kind) { return kind_at(kind)->shape == SHAPE_CACTUS; }
bool plant_kind_is_palm(int kind) { return kind_at(kind)->shape == SHAPE_PALM; }
float plant_kind_height(int kind) { return kind_at(kind)->height_meters; }
float plant_kind_leaf_size(int kind) { return kind_at(kind)->leaf_size; }

void plant_kind_wind(int kind, float height, float leaf_size, float wind_out[3])
{
	shape_t shape = kind_at(kind)->shape;

	// Trees: the crown moves in a fair wind, the trunk hardly; a bush (a
	// tree under a few meters) stands still but in a storm; the small ones
	// (grass, ferns, flowers, rosettes) hardly bend but in a strong wind,
	// their leaves only stir a little (a centimeter at most: a fern's or a
	// blade's "leaf" is all of it)
	if (shape == SHAPE_TREE)
	{
		bool bush = height < 4.0f;

		wind_out[0] = (bush ? 0.06f : 0.07f) * height;
		wind_out[1] = 0.15f * leaf_size;
		wind_out[2] = bush ? 0.6f : 0.35f;
	}
	else if (shape == SHAPE_PALM)
	{
		// (its trunk bends little; its fronds' tips shake)
		wind_out[0] = 0.03f * height;
		wind_out[1] = 0.05f;
		wind_out[2] = 0.4f;
	}
	else if (shape == SHAPE_TUFT || shape == SHAPE_FLOWER || shape == SHAPE_ROSETTE || shape == SHAPE_FERN)
	{
		float sway = shape == SHAPE_TUFT ? 0.15f : (shape == SHAPE_FLOWER ? 0.12f : (shape == SHAPE_FERN ? 0.08f : 0.05f));
		float stiffness = shape == SHAPE_TUFT ? 0.45f : (shape == SHAPE_FLOWER ? 0.45f : (shape == SHAPE_FERN ? 0.55f : 0.6f));

		wind_out[0] = sway * height;
		wind_out[1] = fminf((shape == SHAPE_FLOWER ? 0.04f : 0.02f) * leaf_size, 0.01f);
		wind_out[2] = stiffness;
	}
	else
	{
		wind_out[0] = 0.0f;
		wind_out[1] = 0.0f;
		wind_out[2] = 0.0f;
	}
}

bool plant_kind_grows_whole(int kind)
{
	shape_t shape = kind_at(kind)->shape;

	return shape == SHAPE_TUFT || shape == SHAPE_ROSETTE || shape == SHAPE_FLOWER || shape == SHAPE_FERN;
}

void plant_recipe_set_height(plant_recipe_t *recipe, int kind, float height)
{
	float before = recipe->height > 0.0f ? recipe->height : plant_kind_height(kind);
	float after = height > 0.0f ? height : plant_kind_height(kind);
	float times = after / fmaxf(before, 1e-4f);
	plant_herb_t *herb = &recipe->herb;

	recipe->height = height;
	if (!plant_kind_grows_whole(kind) || times == 1.0f)
	{
		return;
	}
	// (what is left at 0, its usual meters: given from now on)
	recipe->leaf_size = (recipe->leaf_size > 0.0f ? recipe->leaf_size : plant_kind_leaf_size(kind)) * times;
	if (herb->given)
	{
		if (herb->clumps > 1)
		{
			herb->clump_spread = (herb->clump_spread > 0.0f ? herb->clump_spread : 0.5f) * times;
		}
		if (herb->whorls > 0)
		{
			herb->whorl_length = (herb->whorl_length > 0.0f ? herb->whorl_length : 0.12f) * times;
		}
		herb->petiole *= times;
		herb->petiole_thickness *= times;
		herb->runner_length *= times;
		herb->runner_thickness *= times;
		herb->stalk_thickness *= times;
		herb->stalk_petiole *= times;
		herb->stalk_petiole_thickness *= times;
		herb->stalk_rings *= times;
		herb->ball *= times;
	}
	if (recipe->fruit.count > 0)
	{
		recipe->fruit_length *= times;
		recipe->fruit_width *= times;
		recipe->fruit_stalk *= times;
	}
	// (the same stalks gone at its levels of detail)
	for (int level = 0; level < recipe->lod_count; level++)
	{
		recipe->lods[level].thinnest_meters *= times;
	}
}

void plant_recipe_wind(const plant_recipe_t *recipe, int kind, float height, float leaf_size, float wind_out[3])
{
	plant_kind_wind(kind, height, leaf_size, wind_out);
	if (recipe->sway >= 0.0f)
	{
		wind_out[0] = recipe->sway;
	}
	if (recipe->flutter >= 0.0f)
	{
		wind_out[1] = recipe->flutter;
	}
	if (recipe->stiffness >= 0.0f)
	{
		wind_out[2] = fminf(recipe->stiffness, 1.0f);
	}
}
int plant_kind_leaves_per_branch(int kind) { return kind_at(kind)->leaves_per_branch; }
int plant_kind_levels(int kind) { return kind_at(kind)->levels; }
float plant_kind_twig_scale(int kind) { return kind_at(kind)->twig_scale; }
float plant_kind_twig_meters(int kind) { return kind_at(kind)->twig_meters; }
plant_fruit_hang_t plant_kind_fruit_hang(int kind) { return kind_at(kind)->fruit_hang; }
plant_fruit_zone_t plant_kind_fruit_zone(int kind) { return kind_at(kind)->fruit_zone; }
float plant_kind_crown_start(int kind) { return kind_at(kind)->crown_start; }
float plant_kind_leaves_from(int kind) { return kind_at(kind)->leaves_from; }
float plant_kind_dead_branches(int kind) { return kind_at(kind)->dead_branches; }
float plant_kind_buttress(int kind) { return kind_at(kind)->buttress; }
float plant_kind_knees(int kind) { return kind_at(kind)->knees; }
float plant_kind_knee_reach(int kind) { return kind_at(kind)->knee_reach > 0.0f ? kind_at(kind)->knee_reach : 4.0f; }
float plant_kind_knee_height(int kind) { return kind_at(kind)->knee_height > 0.0f ? kind_at(kind)->knee_height : 0.5f; }
float plant_kind_trunk_upright(int kind) { return kind_at(kind)->trunk_upright; }
float plant_kind_light_from_below(int kind) { return kind_at(kind)->light_from_below; }
float plant_kind_droop(int kind) { return kind_at(kind)->droop; }
float plant_kind_trunk_thickness(int kind) { return kind_at(kind)->trunk_radius_ratio; }
float plant_kind_trunk_taper(int kind) { return kind_at(kind)->trunk_taper > 0.0f ? kind_at(kind)->trunk_taper : kind_at(kind)->taper; }
float plant_kind_branch_thickness(int kind) { return kind_at(kind)->child_radius_ratio; }
float plant_kind_branch_taper(int kind) { return kind_at(kind)->taper; }
float plant_kind_thinnest_branch(int kind) { return kind_at(kind)->thinnest_radius > 0.0f ? kind_at(kind)->thinnest_radius : THINNEST_BRANCH_RADIUS; }
float plant_kind_tip_lift(int kind) { return kind_at(kind)->tip_lift; }
float plant_kind_collar(int kind) { return kind_at(kind)->collar; }
float plant_kind_root_flare(int kind) { return kind_at(kind)->root_flare; }
int plant_kind_stems(int kind) { return kind_at(kind)->stems; }
float plant_kind_fork_height(int kind) { return kind_at(kind)->fork_height; }
float plant_kind_extra_stem_chance(int kind) { return kind_at(kind)->extra_stem_chance; }
float plant_kind_gnarl(int kind) { return kind_at(kind)->gnarl; }
float plant_kind_kinks(int kind) { return kind_at(kind)->kinks; }
float plant_kind_lean_degrees(int kind) { return kind_at(kind)->lean_degrees; }
float plant_kind_lean_length(int kind) { return kind_at(kind)->lean_length; }
float plant_kind_straighten(int kind) { return kind_at(kind)->straighten; }
float plant_kind_wind_side(int kind) { return kind_at(kind)->wind_side; }
float plant_kind_moss(int kind) { return kind_at(kind)->moss; }
float plant_kind_tips(int kind) { return kind_at(kind)->tips; }
float plant_kind_autumn(int kind) { return kind_at(kind)->autumn; }
int plant_kind_autumn_first_month(int kind) { return kind_at(kind)->autumn_first_month > 0 ? kind_at(kind)->autumn_first_month : 10; }
int plant_kind_autumn_last_month(int kind) { return kind_at(kind)->autumn_last_month > 0 ? kind_at(kind)->autumn_last_month : 11; }
int plant_kind_leaves_month(int kind) { return kind_at(kind)->leaves_month > 0 ? kind_at(kind)->leaves_month : 4; }
float plant_kind_snow_sag(int kind) { return kind_at(kind)->snow_sag; }
bool plant_kind_falls(int kind) { return kind_at(kind)->falls; }

void plant_kind_autumn_colors(int kind, float colors_out[2][3])
{
	memcpy(colors_out, kind_at(kind)->autumn_colors, sizeof(kind_at(kind)->autumn_colors));
}

int plant_kind_branches(int kind, int level)
{
	return level >= 0 && level < MAX_LEVELS ? kind_at(kind)->children[level] : 0;
}

int plant_kind_find(const char *name)
{
	for (int k = 0; k < plant_kind_count(); k++)
	{
		if (strcmp(kinds[k].name, name) == 0 || (kinds[k].alias != NULL && strcmp(kinds[k].alias, name) == 0))
		{
			return k;
		}
	}
	return -1;
}

// ---------------------------------------------------------------------------
// Recipes

void plant_lod_defaults(plant_lod_t *lod)
{
	memset(lod, 0, sizeof(*lod));
	lod->branch_levels = 9;
	lod->segments = 1.0f;
	lod->foliage = 1.0f;
	lod->card_scale = 1.0f;
	lod->leaf_rows = 1.0f;
}

// A level of detail of its own from its recipe line: named numbers,
// commas between them ("distance 35, levels 3, thinnest 0.025, sides 5,
// trunk_sides 6, segments 0.5, foliage 0.6, card_scale 1.25"); those not named as they
// were
static void parse_lod(plant_lod_t *lod, const char *value)
{
	char line[512];
	char *cursor = line;

	snprintf(line, sizeof(line), "%s", value);
	while (*cursor != '\0')
	{
		char name[32];
		float number;
		int taken = 0;

		while (*cursor == ' ' || *cursor == ',' || *cursor == '\t')
		{
			cursor++;
		}
		if (*cursor == '\0' || sscanf(cursor, "%31s %f%n", name, &number, &taken) != 2)
		{
			break;
		}
		cursor += taken;
		if (strcmp(name, "distance") == 0) { lod->distance_meters = fmaxf(number, 0.0f); }
		else if (strcmp(name, "levels") == 0) { lod->branch_levels = (int)number < 0 ? 0 : (int)number; }
		else if (strcmp(name, "thinnest") == 0) { lod->thinnest_meters = fmaxf(number, 0.0f); }
		else if (strcmp(name, "sides") == 0) { lod->sides = (int)number < 0 ? 0 : (int)number; }
		else if (strcmp(name, "trunk_sides") == 0) { lod->trunk_sides = (int)number < 0 ? 0 : (int)number; }
		else if (strcmp(name, "segments") == 0) { lod->segments = fminf(fmaxf(number, 0.0f), 1.0f); }
		else if (strcmp(name, "foliage") == 0) { lod->foliage = fminf(fmaxf(number, 0.0f), 1.0f); }
		else if (strcmp(name, "card_scale") == 0) { lod->card_scale = fminf(fmaxf(number, 0.1f), 5.0f); }
		else if (strcmp(name, "leaf_rows") == 0) { lod->leaf_rows = fminf(fmaxf(number, 0.0f), 1.0f); }
	}
}

void plant_parse_leaf_triangles(plant_recipe_t *recipe, int level, const char *value)
{
	char *end = NULL;
	long count = strtol(value, &end, 10);
	float scale = *end == ',' ? strtof(end + 1, NULL) : 0.0f;

	recipe->leaf_triangles[level - 2] = count < 0 ? 0 : (count > PLANT_LEAF_TRIANGLES_MOST ? PLANT_LEAF_TRIANGLES_MOST : (int)count);
	if (scale > 0.0f)
	{
		recipe->leaf_triangles_scale[level - 2] = fminf(scale, 10.0f);
	}
}

void plant_recipe_defaults(plant_recipe_t *recipe)
{
	memset(recipe, 0, sizeof(*recipe));
	snprintf(recipe->kind, sizeof(recipe->kind), "oak");
	recipe->seed = 1;
	recipe->bark_meters = 1.5f;
	recipe->wood_meters = 0.5f;
	recipe->stalk_color[0] = -1.0f;
	recipe->leaves_per_branch = -1;
	recipe->twig_share = 0.7f;
	recipe->curved_twigs = false;
	recipe->no_top_leader = false;
	recipe->brushes = false;
	recipe->brush_strips = 10;
	recipe->brush_spacing = 0.5f;
	recipe->snow_bake = false;
	recipe->fruit_shape = PLANT_FRUIT_SPHERE;
	recipe->fruit_length = 0.03f;
	recipe->fruit_open = 0.6f;
	recipe->fruit_hang = PLANT_FRUIT_KINDS;
	recipe->fruit_zone = PLANT_FRUIT_KINDS;
	recipe->cluster_minimum = 1;
	recipe->cluster_maximum = 1;
	recipe->fruit_per_branch = 1.0f;
	recipe->crown_start = -1.0f;
	recipe->leaves_from = -1.0f;
	recipe->dead_branches = -1.0f;
	recipe->buttress = -1.0f;
	recipe->knees = -1.0f;
	recipe->knee_reach = -1.0f;
	recipe->knee_height = -1.0f;
	recipe->trunk_upright = -1.0f;
	recipe->light_from_below = -1.0f;
	recipe->droop = -1.0f;
	recipe->trunk_thickness = -1.0f;
	recipe->trunk_taper = -1.0f;
	recipe->branch_thickness = -1.0f;
	recipe->branch_taper = -1.0f;
	recipe->thinnest_branch = -1.0f;
	plant_mushroom_defaults(&recipe->mushroom);
	recipe->frond_angle = -1.0f;
	recipe->frond_droop = -1.0f;
	recipe->tip_lift = -1.0f;
	recipe->collar = -1.0f;
	recipe->root_flare = -1.0f;
	recipe->stems = -1;
	recipe->twig_meters = -1.0f;
	recipe->fork_height = -1.0f;
	recipe->extra_stem_chance = -1.0f;
	recipe->gnarl = -1.0f;
	recipe->kinks = -1.0f;
	recipe->lean_degrees = -1.0f;
	recipe->lean_length = -1.0f;
	recipe->straighten = -1.0f;
	recipe->wind_side = -1.0f;
	recipe->moss = -1.0f;
	recipe->tips = -1.0f;
	recipe->autumn_colors[0][0] = -1.0f;
	recipe->autumn = -1.0f;
	recipe->falls = -1;
	recipe->autumn_first_month = 0;
	recipe->autumn_last_month = 0;
	recipe->leaves_month = 0;
	recipe->snow_sag = -1.0f;
	recipe->leaf_triangles_scale[0] = 1.3f;
	recipe->leaf_triangles_scale[1] = 1.1f;
	recipe->sway = -1.0f;
	recipe->flutter = -1.0f;
	recipe->leader_children = 1.0f;
	for (int level = 0; level < PLANT_LOD_LEVELS; level++)
	{
		plant_lod_defaults(&recipe->lods[level]);
	}
	recipe->stiffness = -1.0f;
}

bool plant_pictures_add(plant_pictures_t *pictures, const char *color)
{
	plant_picture_t *picture;

	if (pictures->count >= PLANT_MAX_PICTURES || color == NULL || color[0] == '\0')
	{
		return false;
	}
	picture = &pictures->pictures[pictures->count++];
	memset(picture, 0, sizeof(*picture));
	snprintf(picture->color, sizeof(picture->color), "%s", color);
	return true;
}

void plant_picture_months(const plant_picture_t *picture, char sources_out[12][PLANT_PATH_LENGTH], bool own_out[12])
{
	resolve_months(picture->color, (const char (*)[PATH_LENGTH])picture->months, sources_out, own_out);
}

void plant_pictures_remove(plant_pictures_t *pictures, int index)
{
	if (index < 0 || index >= pictures->count)
	{
		return;
	}
	memmove(&pictures->pictures[index], &pictures->pictures[index + 1], sizeof(plant_picture_t) * (size_t)(pictures->count - index - 1));
	pictures->count--;
}

static const char *const fruit_shape_names[] = { "sphere", "spindle", "pod", "card", "boll", "rod" };
static const char *const fruit_hang_names[] = { "down", "up", "out" };
static const char *const fruit_zone_names[] = { "outer", "top", "all" };

static int name_index(const char *const *names, int count, const char *name)
{
	for (int i = 0; i < count; i++)
	{
		if (strcmp(names[i], name) == 0)
		{
			return i;
		}
	}
	return -1;
}

// "a | b | c" into a picture's three paths
static void split_picture(char *value, char out[3][PLANT_PATH_LENGTH])
{
	char *part = value;

	for (int k = 0; k < 3; k++)
	{
		char *bar = part != NULL ? strchr(part, '|') : NULL;

		if (bar != NULL)
		{
			*bar = '\0';
		}
		snprintf(out[k], PLANT_PATH_LENGTH, "%s", part != NULL ? trimmed(part) : "");
		part = bar != NULL ? bar + 1 : NULL;
	}
}

bool plant_recipe_load(plant_recipe_t *recipe, const char *path)
{
	size_t size = 0;
	char *text = (char *)read_file(path, &size);
	char *line;
	char *next;
	int line_number = 0;

	if (text == NULL)
	{
		plant_error("Cannot read the recipe '%s'\n", path);
		return false;
	}
	plant_recipe_defaults(recipe);
	for (line = text; line != NULL; line = next)
	{
		char *end = strchr(line, '\n');
		char *comment;
		char *equals;
		char *key;
		char *value;

		next = end != NULL ? end + 1 : NULL;
		if (end != NULL)
		{
			*end = '\0';
		}
		line_number++;
		comment = strchr(line, ';');
		if (comment != NULL)
		{
			*comment = '\0';
		}
		equals = strchr(line, '=');
		if (equals == NULL)
		{
			continue;
		}
		*equals = '\0';
		key = trimmed(line);
		value = trimmed(equals + 1);
		if (strcmp(key, "kind") == 0) { snprintf(recipe->kind, sizeof(recipe->kind), "%s", value); }
		else if (strcmp(key, "seed") == 0) { recipe->seed = (unsigned)strtoul(value, NULL, 10); }
		else if (strcmp(key, "height") == 0) { recipe->height = strtof(value, NULL); }
		else if (strcmp(key, "atlas") == 0) { snprintf(recipe->atlas, sizeof(recipe->atlas), "%s", value); }
		else if (strcmp(key, "output") == 0) { snprintf(recipe->output, sizeof(recipe->output), "%s", value); }
		else if (strcmp(key, "bark") == 0) { split_picture(value, recipe->bark); }
		else if (strcmp(key, "wood") == 0) { split_picture(value, recipe->wood); }
		else if (strcmp(key, "wood_meters") == 0) { recipe->wood_meters = fmaxf(strtof(value, NULL), 0.05f); }
		else if (strcmp(key, "bark_meters") == 0) { recipe->bark_meters = fmaxf(strtof(value, NULL), 0.05f); }
		else if (strcmp(key, "leaf") == 0 || strcmp(key, "twig") == 0 || strcmp(key, "head") == 0 || strcmp(key, "fruit") == 0)
		{
			// The picture, then | m<month> = <picture> for each month's own
			// chosen by hand (anything else after a |: the maps of before, left out)
			plant_pictures_t *list = key[0] == 'l' ? &recipe->leaves : (key[0] == 't' ? &recipe->twigs
				: (key[0] == 'h' ? &recipe->heads : &recipe->fruit));
			char *part = value;
			bool first = true;

			while (part != NULL)
			{
				char *bar = strchr(part, '|');
				char *field;

				if (bar != NULL)
				{
					*bar = '\0';
				}
				field = trimmed(part);
				if (first)
				{
					if (!plant_pictures_add(list, field))
					{
						break;
					}
				}
				else
				{
					int month = 0;
					char *month_equals = strchr(field, '=');

					if (month_equals != NULL && field[0] == 'm' && sscanf(field + 1, "%d", &month) == 1 && month >= 1 && month <= 12)
					{
						snprintf(list->pictures[list->count - 1].months[month - 1], PLANT_PATH_LENGTH, "%s", trimmed(month_equals + 1));
					}
					else if (strcmp(field, "small") == 0)
					{
						list->pictures[list->count - 1].cell_size = PLANT_CELL_SMALL;
					}
					else if (strcmp(field, "big") == 0)
					{
						list->pictures[list->count - 1].cell_size = PLANT_CELL_BIG;
					}
					else if (strcmp(field, "large") == 0)
					{
						list->pictures[list->count - 1].cell_size = PLANT_CELL_LARGE;
					}

				}
				first = false;
				part = bar != NULL ? bar + 1 : NULL;
			}
		}
		else if (strcmp(key, "leaf_size") == 0) { recipe->leaf_size = strtof(value, NULL); }
		else if (strcmp(key, "leaves_per_branch") == 0) { recipe->leaves_per_branch = (int)strtol(value, NULL, 10); }
		else if (strcmp(key, "branches") == 0)
		{
			char *cursor = value;

			recipe->branch_levels = 0;
			while (*cursor != '\0' && recipe->branch_levels < MAX_LEVELS)
			{
				char *after;
				long number = strtol(cursor, &after, 10);

				if (after == cursor)
				{
					break;
				}
				recipe->branches[recipe->branch_levels++] = (int)number;
				cursor = after;
				while (*cursor == ',' || *cursor == ' ')
				{
					cursor++;
				}
			}
		}
		else if (strcmp(key, "branch_length") == 0)
		{
			// (the trunk's branches, then those out of them, ...: "0.8, 0.5")
			char *cursor = value;

			recipe->branch_length = strtof(cursor, &cursor);
			for (int level = 1; level < PLANT_MAX_LEVELS; level++)
			{
				char *after;
				float number;

				while (*cursor == ',' || *cursor == ' ')
				{
					cursor++;
				}
				number = strtof(cursor, &after);
				if (after == cursor)
				{
					break;
				}
				recipe->branch_lengths[level] = number;
				cursor = after;
			}
		}
		else if (strcmp(key, "twig_scale") == 0) { recipe->twig_scale = strtof(value, NULL); }
		else if (strcmp(key, "twig_share") == 0) { recipe->twig_share = strtof(value, NULL); }
		else if (strcmp(key, "twig_gap") == 0) { recipe->twig_gap = strtof(value, NULL); }
		else if (strcmp(key, "branch_flat") == 0) { recipe->branch_flat = strtof(value, NULL); }
		else if (strcmp(key, "leader_children") == 0) { recipe->leader_children = strtof(value, NULL); }
		else if (strncmp(key, "lod", 3) == 0 && key[3] >= '1' && key[3] < '1' + PLANT_LOD_LEVELS && key[4] == '\0')
		{
			int level = key[3] - '1';

			parse_lod(&recipe->lods[level], value);
			recipe->lod_count = level + 1 > recipe->lod_count ? level + 1 : recipe->lod_count;
		}
		else if (strcmp(key, "lod2_leaf_triangles") == 0 || strcmp(key, "lod3_leaf_triangles") == 0)
		{
			plant_parse_leaf_triangles(recipe, key[3] - '0', value);
		}
		else if (strcmp(key, "impostor") == 0) { recipe->impostor_meters = fmaxf(strtof(value, NULL), 0.0f); }
		else if (strcmp(key, "twig_size") == 0) { recipe->twig_size = strtof(value, NULL); }
		else if (strcmp(key, "twig_density") == 0) { recipe->twig_density = strtof(value, NULL); }
		else if (strcmp(key, "twig_arch") == 0) { recipe->twig_arch = strtof(value, NULL); }
		else if (strcmp(key, "twig_roll_degrees") == 0) { recipe->twig_roll_degrees = fmaxf(strtof(value, NULL), 0.0f); }
		else if (strcmp(key, "loose_leaves") == 0) { recipe->loose_leaves = strtof(value, NULL); }
		else if (strcmp(key, "fruit_shape") == 0)
		{
			int index = name_index(fruit_shape_names, 6, value);

			recipe->fruit_shape = index >= 0 ? (plant_fruit_shape_t)index : PLANT_FRUIT_SPHERE;
		}
		else if (strcmp(key, "fruit_size") == 0)
		{
			char *comma = strchr(value, ',');

			recipe->fruit_length = strtof(value, NULL);
			recipe->fruit_width = comma != NULL ? strtof(comma + 1, NULL) : 0.0f;
		}
		else if (strcmp(key, "fruit_hang") == 0) { recipe->fruit_hang = name_index(fruit_hang_names, 3, value); }
		else if (strcmp(key, "fruit_zone") == 0) { recipe->fruit_zone = name_index(fruit_zone_names, 3, value); }
		else if (strcmp(key, "fruit_stalk") == 0) { recipe->fruit_stalk = strtof(value, NULL); }
		else if (strcmp(key, "fruit_cluster") == 0)
		{
			char *comma = strchr(value, ',');

			recipe->cluster_minimum = (int)strtol(value, NULL, 10);
			recipe->cluster_maximum = comma != NULL ? (int)strtol(comma + 1, NULL, 10) : recipe->cluster_minimum;
		}
		else if (strcmp(key, "fruit_per_branch") == 0) { recipe->fruit_per_branch = strtof(value, NULL); }
		else if (strcmp(key, "fruit_bunch") == 0) { recipe->fruit_bunch = strtof(value, NULL); }
		else if (strcmp(key, "fruit_tip") == 0) { recipe->fruit_tip = strtof(value, NULL); }
		else if (strcmp(key, "fruit_open") == 0) { recipe->fruit_open = strtof(value, NULL); }
		else if (strcmp(key, "crown_start") == 0) { recipe->crown_start = strtof(value, NULL); }
		else if (strcmp(key, "leaves_from") == 0) { recipe->leaves_from = strtof(value, NULL); }
		else if (strcmp(key, "dead_branches") == 0) { recipe->dead_branches = strtof(value, NULL); }
		else if (strcmp(key, "buttress") == 0) { recipe->buttress = strtof(value, NULL); }
		else if (strcmp(key, "knees") == 0) { recipe->knees = strtof(value, NULL); }
		else if (strcmp(key, "knee_reach") == 0) { recipe->knee_reach = strtof(value, NULL); }
		else if (strcmp(key, "knee_height") == 0) { recipe->knee_height = strtof(value, NULL); }
		else if (strcmp(key, "trunk_upright") == 0) { recipe->trunk_upright = strtof(value, NULL); }
		else if (strcmp(key, "light_from_below") == 0) { recipe->light_from_below = strtof(value, NULL); }
		else if (strcmp(key, "droop") == 0) { recipe->droop = strtof(value, NULL); }
		else if (strcmp(key, "trunk_thickness") == 0) { recipe->trunk_thickness = strtof(value, NULL); }
		else if (strcmp(key, "trunk_taper") == 0) { recipe->trunk_taper = strtof(value, NULL); }
		else if (strcmp(key, "branch_thickness") == 0) { recipe->branch_thickness = strtof(value, NULL); }
		else if (strcmp(key, "branch_taper") == 0) { recipe->branch_taper = strtof(value, NULL); }
		else if (strcmp(key, "thinnest_branch") == 0) { recipe->thinnest_branch = strtof(value, NULL); }
		else if (strcmp(key, "frond_angle") == 0) { recipe->frond_angle = strtof(value, NULL); }
		else if (strcmp(key, "frond_droop") == 0) { recipe->frond_droop = strtof(value, NULL); }
		else if (mushroom_key(&recipe->mushroom, key, value)) { }
		else if (strncmp(key, "herb_", 5) == 0 && plant_herb_set(&recipe->herb, key + 5, value)) { }
		else if (strncmp(key, "stump_", 6) == 0 && plant_stump_set(&recipe->stump, key + 6, value)) { }
		else if (strncmp(key, "log_", 4) == 0 && plant_log_set(&recipe->log, key + 4, value)) { }
		else if (strncmp(key, "cactus_", 7) == 0 && plant_cactus_set(&recipe->cactus, key + 7, value)) { }
		else if (strncmp(key, "palm_", 5) == 0 && plant_palm_set(&recipe->palm, key + 5, value)) { }
		else if (strcmp(key, "tip_lift") == 0) { recipe->tip_lift = strtof(value, NULL); }
		else if (strcmp(key, "collar") == 0) { recipe->collar = strtof(value, NULL); }
		else if (strcmp(key, "root_flare") == 0) { recipe->root_flare = strtof(value, NULL); }
		else if (strcmp(key, "stems") == 0) { recipe->stems = atoi(value); }
		else if (strcmp(key, "twig_length") == 0) { recipe->twig_meters = strtof(value, NULL); }
		else if (strcmp(key, "curved_twigs") == 0) { recipe->curved_twigs = atoi(value) != 0; }
		else if (strcmp(key, "top_leader") == 0) { recipe->no_top_leader = atoi(value) == 0; }
		else if (strcmp(key, "brushes") == 0) { recipe->brushes = atoi(value) != 0; }
		else if (strcmp(key, "brush_strips") == 0) { recipe->brush_strips = atoi(value); }
		else if (strcmp(key, "brush_spacing") == 0) { recipe->brush_spacing = strtof(value, NULL); }
		else if (strcmp(key, "snow_bake") == 0) { recipe->snow_bake = atoi(value) != 0; }
		else if (strcmp(key, "fork_height") == 0) { recipe->fork_height = strtof(value, NULL); }
		else if (strcmp(key, "extra_stem_chance") == 0) { recipe->extra_stem_chance = strtof(value, NULL); }
		else if (strcmp(key, "gnarl") == 0) { recipe->gnarl = strtof(value, NULL); }
		else if (strcmp(key, "kinks") == 0) { recipe->kinks = strtof(value, NULL); }
		else if (strcmp(key, "lean_degrees") == 0) { recipe->lean_degrees = strtof(value, NULL); }
		else if (strcmp(key, "lean_length") == 0) { recipe->lean_length = strtof(value, NULL); }
		else if (strcmp(key, "straighten") == 0) { recipe->straighten = strtof(value, NULL); }
		else if (strcmp(key, "wind_side") == 0) { recipe->wind_side = strtof(value, NULL); }
		else if (strcmp(key, "moss") == 0) { recipe->moss = strtof(value, NULL); }
		else if (strcmp(key, "tips") == 0) { recipe->tips = strtof(value, NULL); }
		else if (strcmp(key, "autumn") == 0) { recipe->autumn = strtof(value, NULL); }
		else if (strcmp(key, "falls") == 0) { recipe->falls = atoi(value); }
		else if (strcmp(key, "autumn_months") == 0)
		{
			int first = 0;
			int last = 0;

			if (sscanf(value, "%d , %d", &first, &last) == 2)
			{
				recipe->autumn_first_month = first >= 1 && first <= 12 ? first : 0;
				recipe->autumn_last_month = last >= 1 && last <= 12 ? last : 0;
			}
		}
		else if (strcmp(key, "leaves_month") == 0)
		{
			int month = atoi(value);

			recipe->leaves_month = month >= 1 && month <= 12 ? month : 0;
		}
		else if (strcmp(key, "snow_sag") == 0) { recipe->snow_sag = strtof(value, NULL); }
		else if (strcmp(key, "sway") == 0) { recipe->sway = strtof(value, NULL); }
		else if (strcmp(key, "flutter") == 0) { recipe->flutter = strtof(value, NULL); }
		else if (strcmp(key, "stiffness") == 0) { recipe->stiffness = strtof(value, NULL); }
		else if (strcmp(key, "snow_cover") == 0 || strcmp(key, "snow_thickness") == 0 || strcmp(key, "snow_width") == 0
			|| strcmp(key, "snow_length") == 0 || strcmp(key, "snow_from_radius") == 0)
		{
			// The snow's pillows of before: gone
		}
		else if (strcmp(key, "autumn_colors") == 0)
		{
			float c[6] = { -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

			if (sscanf(value, "%f, %f, %f, %f, %f, %f", &c[0], &c[1], &c[2], &c[3], &c[4], &c[5]) == 6)
			{
				memcpy(recipe->autumn_colors, c, sizeof(c));
			}
		}
		else if (strcmp(key, "stalk_color") == 0)
		{
			float c[3] = { -1.0f, 0.0f, 0.0f };

			if (sscanf(value, "%f, %f, %f", &c[0], &c[1], &c[2]) == 3)
			{
				memcpy(recipe->stalk_color, c, sizeof(c));
			}
		}
		else
		{
			fprintf(stderr, "%s:%d: no setting '%s' (left out)\n", path, line_number, key);
		}
	}
	free(text);
	return true;
}

static void save_pictures(FILE *file, const char *key, const plant_pictures_t *pictures)
{
	for (int i = 0; i < pictures->count; i++)
	{
		const plant_picture_t *picture = &pictures->pictures[i];

		fprintf(file, "%s = %s", key, picture->color);
		if (picture->cell_size != PLANT_CELL_AS_KIND)
		{
			fprintf(file, " | %s", picture->cell_size == PLANT_CELL_SMALL ? "small" : (picture->cell_size == PLANT_CELL_LARGE ? "large" : "big"));
		}

		for (int m = 0; m < 12; m++)
		{
			if (picture->months[m][0] != '\0')
			{
				fprintf(file, " | m%d = %s", m + 1, picture->months[m]);
			}
		}
		fprintf(file, "\n");
	}
}

bool plant_recipe_save(const plant_recipe_t *recipe, const char *path)
{
	FILE *file = fopen(path, "w");

	if (file == NULL)
	{
		plant_error("Cannot write the recipe '%s'\n", path);
		return false;
	}
	fprintf(file, "; A plant's recipe (tools/potop_plant --recipe, tools/plant_editor). Paths as seen from\n");
	fprintf(file, "; the project's directory; 0 (-1 for leaves_per_branch and the crown's and the trunk's shape: crown_start\n");
	fprintf(file, "; to wind_side; kind for fruit_hang and fruit_zone; nothing for branches) leaves a\n");
	fprintf(file, "; setting to the kind.\n\n");
	fprintf(file, "kind = %s\nseed = %u\nheight = %g\n", recipe->kind, recipe->seed, (double)recipe->height);
	fprintf(file, "output = %s\natlas = %s\n\n", recipe->output, recipe->atlas);
	if (recipe->bark[0][0] != '\0')
	{
		fprintf(file, "bark = %s", recipe->bark[0]);
		if (recipe->bark[1][0] != '\0' || recipe->bark[2][0] != '\0')
		{
			fprintf(file, " | %s", recipe->bark[1]);
		}
		if (recipe->bark[2][0] != '\0')
		{
			fprintf(file, " | %s", recipe->bark[2]);
		}
		fprintf(file, "\n");
	}
	fprintf(file, "bark_meters = %g\n", (double)recipe->bark_meters);
	if (recipe->wood[0][0] != '\0')
	{
		fprintf(file, "wood = %s", recipe->wood[0]);
		for (int k = 1; k < 3; k++)
		{
			if (recipe->wood[k][0] != '\0')
			{
				fprintf(file, " | %s", recipe->wood[k]);
			}
		}
		fprintf(file, "\nwood_meters = %g\n", (double)recipe->wood_meters);
	}
	if (recipe->stalk_color[0] >= 0.0f)
	{
		fprintf(file, "stalk_color = %g, %g, %g\n", (double)recipe->stalk_color[0], (double)recipe->stalk_color[1], (double)recipe->stalk_color[2]);
	}
	save_pictures(file, "leaf", &recipe->leaves);
	save_pictures(file, "twig", &recipe->twigs);
	save_pictures(file, "head", &recipe->heads);
	save_pictures(file, "fruit", &recipe->fruit);
	fprintf(file, "\nleaf_size = %g\nleaves_per_branch = %d\nbranches =", (double)recipe->leaf_size, recipe->leaves_per_branch);
	for (int i = 0; i < recipe->branch_levels; i++)
	{
		fprintf(file, "%s %d", i > 0 ? "," : "", recipe->branches[i]);
	}
	{
		// (the other levels only if any is given)
		int last = 0;

		for (int level = 1; level < PLANT_MAX_LEVELS; level++)
		{
			last = recipe->branch_lengths[level] > 0.0f ? level : last;
		}
		fprintf(file, "\nbranch_length = %g", (double)recipe->branch_length);
		for (int level = 1; level <= last; level++)
		{
			fprintf(file, ", %g", (double)(recipe->branch_lengths[level] > 0.0f ? recipe->branch_lengths[level] : 1.0f));
		}
	}
	fprintf(file, "\ntwig_scale = %g\ntwig_share = %g\nloose_leaves = %g\n", (double)recipe->twig_scale, (double)recipe->twig_share,
		(double)recipe->loose_leaves);
	if (recipe->twig_gap > 0.0f)
	{
		fprintf(file, "twig_gap = %g\n", (double)recipe->twig_gap);
	}
	if (recipe->branch_flat > 0.0f)
	{
		fprintf(file, "branch_flat = %g\n", (double)recipe->branch_flat);
	}
	for (int level = 0; level < recipe->lod_count && level < PLANT_LOD_LEVELS; level++)
	{
		const plant_lod_t *lod = &recipe->lods[level];

		fprintf(file, "lod%d = distance %g, levels %d, thinnest %g, sides %d, trunk_sides %d, segments %g, foliage %g, card_scale %g",
			level + 1,
			(double)lod->distance_meters, lod->branch_levels, (double)lod->thinnest_meters, lod->sides, lod->trunk_sides, (double)lod->segments,
			(double)lod->foliage, (double)lod->card_scale);
		// (a small plant's alone)
		if (lod->leaf_rows < 1.0f)
		{
			fprintf(file, ", leaf_rows %g", (double)lod->leaf_rows);
		}
		fprintf(file, "\n");
	}
	for (int k = 0; k < 2; k++)
	{
		if (recipe->leaf_triangles[k] > 0)
		{
			fprintf(file, "lod%d_leaf_triangles = %d, %g\n", k + 2, recipe->leaf_triangles[k], (double)recipe->leaf_triangles_scale[k]);
		}
	}
	if (recipe->impostor_meters > 0.0f)
	{
		fprintf(file, "impostor = %g\n", (double)recipe->impostor_meters);
	}
	if (recipe->leader_children != 1.0f)
	{
		fprintf(file, "leader_children = %g\n", (double)recipe->leader_children);
	}
	if (recipe->twig_size > 0.0f)
	{
		fprintf(file, "twig_size = %g\n", (double)recipe->twig_size);
	}
	if (recipe->twig_density > 0.0f)
	{
		fprintf(file, "twig_density = %g\n", (double)recipe->twig_density);
	}
	if (recipe->twig_roll_degrees > 0.0f)
	{
		fprintf(file, "twig_roll_degrees = %g\n", (double)recipe->twig_roll_degrees);
	}
	if (recipe->twig_arch > 0.0f)
	{
		fprintf(file, "twig_arch = %g\n", (double)recipe->twig_arch);
	}
	fprintf(file, "crown_start = %g\nleaves_from = %g\ndroop = %g\ntip_lift = %g\ncollar = %g\nroot_flare = %g\n",
		(double)recipe->crown_start, (double)recipe->leaves_from, (double)recipe->droop, (double)recipe->tip_lift, (double)recipe->collar,
		(double)recipe->root_flare);
	fprintf(file, "twig_length = %g\n", (double)recipe->twig_meters);
	fprintf(file, "curved_twigs = %d\n", recipe->curved_twigs ? 1 : 0);
	fprintf(file, "top_leader = %d\n", recipe->no_top_leader ? 0 : 1);
	fprintf(file, "brushes = %d\n", recipe->brushes ? 1 : 0);
	fprintf(file, "brush_strips = %d\nbrush_spacing = %g\n", recipe->brush_strips, (double)recipe->brush_spacing);
	fprintf(file, "dead_branches = %g\ntrunk_upright = %g\nlight_from_below = %g\n", (double)recipe->dead_branches, (double)recipe->trunk_upright,
		(double)recipe->light_from_below);
	if (recipe->buttress >= 0.0f || recipe->knees >= 0.0f || recipe->knee_reach >= 0.0f || recipe->knee_height >= 0.0f)
	{
		fprintf(file, "buttress = %g\nknees = %g\nknee_reach = %g\nknee_height = %g\n", (double)recipe->buttress, (double)recipe->knees,
			(double)recipe->knee_reach, (double)recipe->knee_height);
	}
	fprintf(file, "snow_bake = %d\n", recipe->snow_bake ? 1 : 0);
	fprintf(file, "trunk_thickness = %g\ntrunk_taper = %g\nbranch_thickness = %g\nbranch_taper = %g\nthinnest_branch = %g\n",
		(double)recipe->trunk_thickness, (double)recipe->trunk_taper, (double)recipe->branch_thickness, (double)recipe->branch_taper,
		(double)recipe->thinnest_branch);
	fprintf(file, "frond_angle = %g\nfrond_droop = %g\n", (double)recipe->frond_angle, (double)recipe->frond_droop);
	mushroom_save(file, &recipe->mushroom);
	herb_save(file, &recipe->herb);
	stump_save(file, &recipe->stump);
	log_save(file, &recipe->log);
	cactus_save(file, &recipe->cactus);
	palm_save(file, &recipe->palm);
	fprintf(file, "stems = %d\nfork_height = %g\nextra_stem_chance = %g\ngnarl = %g\nkinks = %g\n", recipe->stems,
		(double)recipe->fork_height, (double)recipe->extra_stem_chance, (double)recipe->gnarl, (double)recipe->kinks);
	fprintf(file, "lean_degrees = %g\nlean_length = %g\nstraighten = %g\nwind_side = %g\n", (double)recipe->lean_degrees,
		(double)recipe->lean_length, (double)recipe->straighten, (double)recipe->wind_side);
	fprintf(file, "moss = %g\ntips = %g\nautumn = %g\nfalls = %d\n", (double)recipe->moss, (double)recipe->tips, (double)recipe->autumn,
		recipe->falls);
	if (recipe->autumn_first_month > 0 && recipe->autumn_last_month > 0)
	{
		fprintf(file, "autumn_months = %d, %d\n", recipe->autumn_first_month, recipe->autumn_last_month);
	}
	if (recipe->leaves_month > 0)
	{
		fprintf(file, "leaves_month = %d\n", recipe->leaves_month);
	}
	fprintf(file, "snow_sag = %g\n", (double)recipe->snow_sag);
	fprintf(file, "sway = %g\nflutter = %g\nstiffness = %g\n", (double)recipe->sway, (double)recipe->flutter, (double)recipe->stiffness);
	if (recipe->autumn_colors[0][0] >= 0.0f)
	{
		fprintf(file, "autumn_colors = %g, %g, %g, %g, %g, %g\n", (double)recipe->autumn_colors[0][0], (double)recipe->autumn_colors[0][1],
			(double)recipe->autumn_colors[0][2], (double)recipe->autumn_colors[1][0], (double)recipe->autumn_colors[1][1],
			(double)recipe->autumn_colors[1][2]);
	}
	fprintf(file, "\nfruit_shape = %s\nfruit_size = %g, %g\nfruit_hang = %s\nfruit_zone = %s\nfruit_stalk = %g\n",
		fruit_shape_names[recipe->fruit_shape >= 0 && recipe->fruit_shape < 6 ? recipe->fruit_shape : 0], (double)recipe->fruit_length,
		(double)recipe->fruit_width, recipe->fruit_hang >= 0 && recipe->fruit_hang < 3 ? fruit_hang_names[recipe->fruit_hang] : "kind",
		recipe->fruit_zone >= 0 && recipe->fruit_zone < 3 ? fruit_zone_names[recipe->fruit_zone] : "kind", (double)recipe->fruit_stalk);
	fprintf(file, "fruit_cluster = %d, %d\nfruit_per_branch = %g\n", recipe->cluster_minimum, recipe->cluster_maximum,
		(double)recipe->fruit_per_branch);
	fprintf(file, "fruit_bunch = %g\nfruit_tip = %g\nfruit_open = %g\n", (double)recipe->fruit_bunch, (double)recipe->fruit_tip,
		(double)recipe->fruit_open);
	fclose(file);
	return true;
}

// ---------------------------------------------------------------------------
// The atlas

struct plant_atlas
{
	atlas_t atlas;
};

// The pictures in the atlas, each with its months' own (in cells of their
// own, of its shape)
// (small_by_kind: in the small cells unless chosen otherwise, if not long)
// A head's picture from below: name_under.png beside name.png
static void under_picture(const char *color, char *out, size_t out_size)
{
	char stem[PATH_LENGTH];
	char extension[32];

	picture_stem(color, stem, sizeof(stem), extension, sizeof(extension));
	snprintf(out, out_size, "%s_under%s", stem, extension);
}

static bool place_pictures(atlas_t *atlas, const plant_pictures_t *pictures, bool small_by_kind)
{
	for (int i = 0; i < pictures->count; i++)
	{
		const plant_picture_t *picture = &pictures->pictures[i];
		char sources[12][PATH_LENGTH];
		bool own[12];
		cell_shape_t shape;
		cell_shape_t unused_shape;

		bool small = picture->cell_size == PLANT_CELL_SMALL || (picture->cell_size == PLANT_CELL_AS_KIND && small_by_kind);
		bool large = picture->cell_size == PLANT_CELL_LARGE;

		// (the plant's own must be there, though the atlas may list it)
		if (!file_exists(picture->color))
		{
			plant_error("Cannot read the picture '%s'\n", picture->color);
			return false;
		}
		if (atlas_place(atlas, picture, -1, small, large, picture->cell_size, &shape) < 0)
		{
			return false;
		}
		// (a flower's from below, if there is one: in the same sort of cell)
		{
			plant_picture_t under;

			memset(&under, 0, sizeof(under));
			under_picture(picture->color, under.color, sizeof(under.color));
			under.cell_size = picture->cell_size;
			if (file_exists(under.color)
				&& atlas_place(atlas, &under, -1, small, large, picture->cell_size, &unused_shape) < 0)
			{
				return false;
			}
		}
		resolve_months(picture->color, (const char (*)[PATH_LENGTH])picture->months, sources, own);
		for (int m = 0; m < 12; m++)
		{
			plant_picture_t month;

			if (!own[m] || strcmp(sources[m], picture->color) == 0 || (missing_allowed && !file_exists(sources[m])))
			{
				continue;
			}
			memset(&month, 0, sizeof(month));
			snprintf(month.color, sizeof(month.color), "%s", sources[m]);
			// (in a cell of the same shape as its picture's: moved there
			// if it is in another)
			if (atlas_place(atlas, &month, (int)shape, false, false, PLANT_CELL_AS_KIND, &unused_shape) < 0)
			{
				return false;
			}
		}
	}
	return true;
}

plant_atlas_t *plant_atlas_prepare(const plant_recipe_t *recipe, const char *data_directory)
{
	plant_atlas_t *result;
	int kind = plant_kind_find(recipe->kind);
	bool small_leaves;
	static plant_pictures_t mushroom_pictures;

	if (kind < 0)
	{
		plant_error("No kind '%s'\n", recipe->kind);
		return NULL;
	}
	// The small plants' little leaves go in the small cells
	{
		float leaf_size = recipe->leaf_size > 0.0f ? recipe->leaf_size : kinds[kind].leaf_size;

		small_leaves = kinds[kind].shape != SHAPE_TREE && kinds[kind].shape != SHAPE_MUSHROOM && !shape_is_dead_wood(kinds[kind].shape) && leaf_size <= 0.1f;
	}
	result = calloc(1, sizeof(plant_atlas_t));
	if (result == NULL)
	{
		plant_error("Out of memory\n");
		return NULL;
	}
	// A mushroom's texture: its picture (as data/mushrooms/mushroom_template.png
	// lays it out), else one made from its colors
	memset(&mushroom_pictures, 0, sizeof(mushroom_pictures));
	if (kinds[kind].shape == SHAPE_MUSHROOM)
	{
		mushroom_pictures.count = 1;
		mushroom_pictures.pictures[0].cell_size = recipe->leaves.count > 0 ? recipe->leaves.pictures[0].cell_size : PLANT_CELL_AS_KIND;
		mushroom_texture_path(recipe, data_directory, mushroom_pictures.pictures[0].color, sizeof(mushroom_pictures.pictures[0].color));
		if (recipe->leaves.count == 0 && !mushroom_make_texture(&recipe->mushroom, mushroom_pictures.pictures[0].color, false))
		{
			plant_atlas_free(result);
			return NULL;
		}
	}
	if (!atlas_open(&result->atlas, recipe->atlas[0] != '\0' ? recipe->atlas : kinds[kind].atlas, data_directory)
		|| !place_pictures(&result->atlas, kinds[kind].shape == SHAPE_MUSHROOM ? &mushroom_pictures : &recipe->leaves, small_leaves)
		|| !place_pictures(&result->atlas, &recipe->twigs, false)
		|| !place_pictures(&result->atlas, &recipe->heads, kinds[kind].shape != SHAPE_TREE)
		|| !place_pictures(&result->atlas, &recipe->fruit, false)
		|| !atlas_build(&result->atlas))
	{
		plant_atlas_free(result);
		return NULL;
	}
	return result;
}

int plant_atlas_size(const plant_atlas_t *atlas) { return atlas->atlas.size; }
const uint8_t *plant_atlas_pixels(const plant_atlas_t *atlas) { return atlas->atlas.pixels; }
const char *plant_atlas_name(const plant_atlas_t *atlas) { return atlas->atlas.name; }

bool plant_atlas_write(plant_atlas_t *atlas)
{
	return atlas_save(&atlas->atlas) && atlas_write_file(&atlas->atlas);
}

void plant_atlas_free(plant_atlas_t *atlas)
{
	if (atlas == NULL)
	{
		return;
	}
	free(atlas->atlas.pixels);
	free(atlas);
}

// ---------------------------------------------------------------------------
// Growing one

static bool find_places(const atlas_t *atlas, const plant_pictures_t *pictures, cell_place_t *places, int *count_out)
{
	for (int i = 0; i < pictures->count; i++)
	{
		cell_shape_t shape;
		int cell = atlas_find(atlas, pictures->pictures[i].color, &shape);

		if (cell < 0)
		{
			plant_error("'%s' is not in the %s atlas (prepare it again)\n", pictures->pictures[i].color, atlas->name);
			return false;
		}
		places[i] = atlas_cell_place(atlas, shape, cell);
	}
	*count_out = pictures->count;
	return true;
}

// The heads' pictures from below, where there are some
static bool find_under_places(const atlas_t *atlas, const plant_pictures_t *pictures, plant_t *plant)
{
	for (int i = 0; i < pictures->count && i < MAX_SOURCES; i++)
	{
		char under[PATH_LENGTH + 16];
		cell_shape_t shape;
		int cell;

		under_picture(pictures->pictures[i].color, under, sizeof(under));
		cell = atlas_find(atlas, under, &shape);
		plant->head_has_under[i] = cell >= 0;
		if (cell >= 0)
		{
			plant->heads_under[i] = atlas_cell_place(atlas, shape, cell);
		}
	}
	return true;
}

// The cells of the plant's pictures that show others in some months
// (object_file_month_cell_t): where each is, and how far each month's is
static bool find_month_cells(const atlas_t *atlas, const plant_recipe_t *recipe, plant_mesh_t *mesh_out)
{
	const plant_pictures_t *lists[4] = { &recipe->leaves, &recipe->twigs, &recipe->heads, &recipe->fruit };
	float size = (float)atlas->size;

	mesh_out->month_cell_count = 0;
	for (int l = 0; l < 4; l++)
	{
		for (int p = 0; p < lists[l]->count; p++)
		{
			cell_shape_t shape;
			int cell = atlas_find(atlas, lists[l]->pictures[p].color, &shape);
			int rectangle[4];
			bool changes = false;
			bool listed = false;
			object_file_month_cell_t *entry;

			if (cell < 0)
			{
				continue;
			}
			for (int m = 0; m < 12; m++)
			{
				changes = changes || atlas->month_cells[shape][cell][m] != cell;
			}
			cell_rectangle(atlas, shape, cell, rectangle);
			for (int e = 0; e < mesh_out->month_cell_count; e++)
			{
				listed = listed || (mesh_out->month_cells[e].cell[0] == (float)rectangle[0] / size
					&& mesh_out->month_cells[e].cell[1] == (float)rectangle[1] / size);
			}
			if (!changes || listed)
			{
				continue;
			}
			if (mesh_out->month_cell_count >= PLANT_MAX_MONTH_CELLS)
			{
				plant_error("More than %d pictures with months of their own in one plant\n", PLANT_MAX_MONTH_CELLS);
				return false;
			}
			entry = &mesh_out->month_cells[mesh_out->month_cell_count++];
			entry->cell[0] = (float)rectangle[0] / size;
			entry->cell[1] = (float)rectangle[1] / size;
			entry->cell[2] = (float)(rectangle[0] + rectangle[2]) / size;
			entry->cell[3] = (float)(rectangle[1] + rectangle[3]) / size;
			for (int m = 0; m < 12; m++)
			{
				int other[4];

				cell_rectangle(atlas, shape, atlas->month_cells[shape][cell][m], other);
				entry->month_offsets[m][0] = (float)(other[0] - rectangle[0]) / size;
				entry->month_offsets[m][1] = (float)(other[1] - rectangle[1]) / size;
			}
		}
	}
	return true;
}

// The plant grown from its seed: the whole of it, or (plant->lod) a level
// of detail of its own, grown the same way from the same seed
static void grow_from_seed(plant_t *plant, const plant_recipe_t *recipe)
{
	random_state = recipe->seed * 2654435761u + 0x9e3779b9u;
	random_state = random_state != 0 ? random_state : 1u;
	plant->height = recipe->height > 0.0f ? recipe->height : plant->kind->height_meters * random_between(0.85f, 1.15f);
	// A twig is a picture of so many leaves of the leaf's own size: on the
	// short branches (the crown's top, near a branch's tip) not shrunk to
	// fit them, they would show leaves a fraction of the others'. As long
	// as a middling finest branch, then, at least: the trunk's height down
	// the levels' length ratios (three quarters: the crown's outline and
	// the branches' own tips make them shorter than that, most of them)
	{
		float floor_length = plant->height;

		for (int k = 0; k < plant->kind->levels && k < MAX_LEVELS; k++)
		{
			floor_length *= plant->kind->length_ratio[k];
		}
		// (not where twigs go one after the other along a long branch, a
		// weeping willow's whips: each is as long as its piece of it, and
		// as long as the whole whip they would hide the tree)
		plant->twig_floor = plant->kind->twig_meters > 0.0f ? 0.0f : floor_length * 0.75f;
	}
	plant->leaf_size = recipe->leaf_size > 0.0f ? recipe->leaf_size : plant->kind->leaf_size;
	plant->frond_angle = recipe->frond_angle >= 0.0f ? fminf(recipe->frond_angle, 89.0f) : 58.0f;
	plant->frond_droop = recipe->frond_droop >= 0.0f ? fminf(recipe->frond_droop, 3.0f) : 0.7f;
	plant->herb = recipe->herb;
	plant->stump = recipe->stump;
	plant->log = recipe->log;
	plant->cactus = recipe->cactus;
	plant->palm = recipe->palm;
	plant->stump_wood = recipe->wood[0][0] != '\0';
	plant->wood_meters = fmaxf(recipe->wood_meters, 0.05f);
	switch (plant->kind->shape)
	{
		case SHAPE_TREE: grow_tree(plant); break;
		case SHAPE_TUFT: if (recipe->herb.given) { grow_herb(plant); } else { grow_tuft(plant); } break;
		case SHAPE_ROSETTE: if (recipe->herb.given) { grow_herb(plant); } else { grow_rosette(plant); } break;
		case SHAPE_FERN: grow_fern(plant); break;
		case SHAPE_FLOWER: if (recipe->herb.given) { grow_herb(plant); } else { grow_flower(plant); } break;
		case SHAPE_MUSHROOM: grow_mushroom(plant); break;
		case SHAPE_STUMP: grow_stump(plant); break;
		case SHAPE_LOG: grow_log(plant); break;
		case SHAPE_CACTUS: grow_cactus(plant); break;
		case SHAPE_PALM: grow_palm(plant); break;
	}
}

// Cards in another order: each next one the farthest from all those before
// it (the first in the order stays), so that any first part of them is
// spread evenly over the plant. middles: the first card's middle, stride
// bytes from one card's to the next one's
static void spread_cards(size_t card_count, uint32_t *order, const vec3 *middles, size_t stride)
{
	float *nearest = checked_realloc(NULL, sizeof(float) * (card_count > 0 ? card_count : 1));

	for (size_t c = 0; c < card_count; c++)
	{
		nearest[c] = 1e30f;
	}
	for (size_t at = 0; at + 1 < card_count; at++)
	{
		vec3 last = *(const vec3 *)((const char *)middles + stride * order[at]);
		size_t farthest = at + 1;
		uint32_t swap;

		for (size_t c = at + 1; c < card_count; c++)
		{
			vec3 middle = *(const vec3 *)((const char *)middles + stride * order[c]);
			float x = middle.x - last.x;
			float y = middle.y - last.y;
			float z = middle.z - last.z;

			nearest[order[c]] = fminf(nearest[order[c]], x * x + y * y + z * z);
			farthest = nearest[order[c]] > nearest[order[farthest]] ? c : farthest;
		}
		swap = order[at + 1];
		order[at + 1] = order[farthest];
		order[farthest] = swap;
	}
	free(nearest);
}

// Whether a triangle is painted with that picture of the atlas
static bool uv_in_place(const mesh_t *mesh, const uint32_t *corners, const cell_place_t *place)
{
	float u = (mesh->vertices[corners[0]].uv[0] + mesh->vertices[corners[1]].uv[0] + mesh->vertices[corners[2]].uv[0]) / 3.0f;
	float v = (mesh->vertices[corners[0]].uv[1] + mesh->vertices[corners[1]].uv[1] + mesh->vertices[corners[2]].uv[1]) / 3.0f;

	return u > place->uv[0] && u < place->uv[2] && v > place->uv[1] && v < place->uv[3];
}

// The middle of a leaf's row that a vertex of it is in (those as far along
// it, halfway between the farthest two): corners, its triangles'
static vec3 leaf_row_middle(const plant_mesh_t *whole, const uint32_t *corners, size_t corner_count, uint32_t vertex)
{
	float along = whole->plant_vertices[vertex].along;
	const float *here = whole->vertices[vertex].position;
	vec3 own = v3(here[0], here[1], here[2]);
	vec3 farthest[2] = { own, own };

	// (the farthest from it, then the farthest from that one)
	for (int pass = 0; pass < 2; pass++)
	{
		vec3 from = pass == 0 ? own : farthest[0];
		float most = -1.0f;

		for (size_t i = 0; i < corner_count; i++)
		{
			const float *place = whole->vertices[corners[i]].position;
			vec3 away = sub(v3(place[0], place[1], place[2]), from);

			if (fabsf(whole->plant_vertices[corners[i]].along - along) < 0.004f && dot(away, away) > most)
			{
				most = dot(away, away);
				farthest[pass] = v3(place[0], place[1], place[2]);
			}
		}
	}
	return scale(add(farthest[0], farthest[1]), 0.5f);
}

// A small plant's foliage at a level of detail of its own: its leaves (each
// all the triangles in a row that share vertices), the level's share of
// them, spread evenly over it, those of a farther level some of a nearer
// one's; each kept one larger from its foot (it stays on its stem), a blade
// (much longer than wide: grass) only wider, or a tuft grows out into spikes
// taller than the plant. Its flowers all kept, as they are: they are its color
static void thin_small_plant(plant_t *grown, const plant_lod_t *lod, const plant_mesh_t *whole)
{
	typedef struct
	{
		size_t first;                      // its triangles
		size_t end;
		bool head;
		bool kept;
		vec3 middle;
	} leaf_t;
	mesh_t *mesh = &grown->mesh;
	uint32_t *indices = mesh->indices[MATERIAL_FOLIAGE];
	size_t triangles = mesh->index_count[MATERIAL_FOLIAGE] / 3;
	leaf_t *leaves = checked_realloc(NULL, sizeof(leaf_t) * (triangles > 0 ? triangles : 1));
	// (those that are no flower, numbered in a row: which leaf, its middle)
	uint32_t *thinned = checked_realloc(NULL, sizeof(uint32_t) * (triangles > 0 ? triangles : 1));
	uint32_t *order = checked_realloc(NULL, sizeof(uint32_t) * (triangles > 0 ? triangles : 1));
	vec3 *middles = checked_realloc(NULL, sizeof(vec3) * (triangles > 0 ? triangles : 1));
	size_t leaf_count = 0;
	size_t order_count = 0;
	size_t keep_count;
	size_t written = 0;
	uint32_t highest = 0;

	for (size_t t = 0; t < triangles; t++)
	{
		const uint32_t *corners = &indices[t * 3];
		uint32_t lowest = corners[0];
		leaf_t *leaf;

		for (int k = 1; k < 3; k++)
		{
			lowest = corners[k] < lowest ? corners[k] : lowest;
		}
		if (t == 0 || lowest > highest)
		{
			leaf = &leaves[leaf_count++];
			memset(leaf, 0, sizeof(*leaf));
			leaf->first = t;
			for (int h = 0; h < grown->head_count; h++)
			{
				leaf->head = leaf->head || uv_in_place(mesh, corners, &grown->heads[h])
					|| (grown->head_has_under[h] && uv_in_place(mesh, corners, &grown->heads_under[h]));
			}
		}
		leaf = &leaves[leaf_count - 1];
		leaf->end = t + 1;
		for (int k = 0; k < 3; k++)
		{
			const float *place = whole->vertices[corners[k]].position;

			highest = corners[k] > highest ? corners[k] : highest;
			leaf->middle = add(leaf->middle, v3(place[0], place[1], place[2]));
		}
	}
	for (size_t l = 0; l < leaf_count; l++)
	{
		leaves[l].middle = scale(leaves[l].middle, 1.0f / (float)((leaves[l].end - leaves[l].first) * 3));
		leaves[l].kept = leaves[l].head;
		if (!leaves[l].head)
		{
			thinned[order_count] = (uint32_t)l;
			middles[order_count] = leaves[l].middle;
			order[order_count] = (uint32_t)order_count;
			order_count++;
		}
	}
	if (order_count > 0)
	{
		spread_cards(order_count, order, middles, sizeof(vec3));
	}
	keep_count = (size_t)lroundf((float)order_count * fminf(fmaxf(lod->foliage, 0.0f), 1.0f));
	for (size_t c = 0; c < keep_count; c++)
	{
		leaves[thinned[order[c]]].kept = true;
	}
	for (size_t l = 0; l < leaf_count; l++)
	{
		const leaf_t *leaf = &leaves[l];
		float size = lod->card_scale > 0.0f ? lod->card_scale : 1.0f;
		float least_along = 2.0f;
		vec3 foot = v3(0.0f, 0.0f, 0.0f);
		int feet = 0;
		const uint32_t *corners = &indices[leaf->first * 3];
		size_t corner_count = (leaf->end - leaf->first) * 3;
		float widest = 0.0f;
		float longest = 0.0f;
		bool blade;

		if (!leaf->kept)
		{
			continue;
		}
		// (a flower: where its level of detail has it)
		if (leaf->head)
		{
			memmove(&indices[written], &indices[leaf->first * 3], (leaf->end - leaf->first) * 3 * sizeof(uint32_t));
			written += (leaf->end - leaf->first) * 3;
			continue;
		}
		for (size_t i = leaf->first * 3; i < leaf->end * 3; i++)
		{
			least_along = fminf(least_along, whole->plant_vertices[indices[i]].along);
		}
		for (size_t i = leaf->first * 3; i < leaf->end * 3; i++)
		{
			const float *place = whole->vertices[indices[i]].position;

			if (whole->plant_vertices[indices[i]].along <= least_along + 0.02f)
			{
				foot = add(foot, v3(place[0], place[1], place[2]));
				feet++;
			}
		}
		foot = scale(foot, 1.0f / (float)(feet > 0 ? feet : 1));
		for (size_t i = 0; i < corner_count; i++)
		{
			vec3 middle = leaf_row_middle(whole, corners, corner_count, corners[i]);
			const float *place = whole->vertices[corners[i]].position;
			vec3 out = sub(v3(place[0], place[1], place[2]), middle);
			vec3 up = sub(middle, foot);

			widest = fmaxf(widest, 2.0f * sqrtf(dot(out, out)));
			longest = fmaxf(longest, sqrtf(dot(up, up)));
		}
		// (a palm's frond too: its crown no larger)
		blade = widest < 0.2f * longest || grown->kind->shape == SHAPE_PALM;
		// (from the whole plant's place: a vertex many triangles use, the
		// same each time)
		for (size_t i = leaf->first * 3; i < leaf->end * 3; i++)
		{
			const float *place = whole->vertices[indices[i]].position;
			float *to = mesh->vertices[indices[i]].position;
			vec3 from = blade ? leaf_row_middle(whole, corners, corner_count, indices[i]) : foot;

			to[0] = from.x + (place[0] - from.x) * size;
			to[1] = from.y + (place[1] - from.y) * size;
			to[2] = from.z + (place[2] - from.z) * size;
		}
		memmove(&indices[written], &indices[leaf->first * 3], (leaf->end - leaf->first) * 3 * sizeof(uint32_t));
		written += (leaf->end - leaf->first) * 3;
	}
	mesh->index_count[MATERIAL_FOLIAGE] = written;
	free(leaves);
	free(thinned);
	free(order);
	free(middles);
}

// A level of detail of its own (a recipe's lod1 .., level 0 ..): the tree
// grown again from before (as it was before it grew) at that level
// (lod_tube: its wood), then of it: the bark's branches up to the level's
// levels (the fruit's stalks and the fruit at the first level alone, no
// snow), the level's share of the foliage's cards (whole ones, the same
// at every level: each by its own number, so a farther level's are some
// of a nearer one's), each kept one that much larger from near its tip; only
// the vertices used, in mesh_out->lod_meshes[level]. Its vertices are
// numbered as the whole plant's (lod_tube's padding): its foliage and fruit
// are the whole plant's own, lit as they are in its crown. The cards kept
// are spread evenly over it, not the most open ones: with those alone its
// middle goes empty, and it gets lighter with every level
static void grow_lod(const plant_t *before, const plant_recipe_t *recipe, int level, plant_mesh_t *mesh_out)
{
	static plant_t grown;
	const plant_lod_t *lod = &recipe->lods[level];
	mesh_t *mesh = &grown.mesh;
	uint32_t *remap;
	size_t used = 0;
	float bottom = mesh_out->minimum[1];
	float span = fmaxf(mesh_out->maximum[1] - bottom, 1e-3f);

	bool small = before->kind->shape != SHAPE_TREE;

	grown = *before;
	grown.lod = lod;
	grown.fruit_level = level + 1;
	mesh->leaves_fewer = small;
	mesh->leaf_rows = lod->leaf_rows;
	grow_from_seed(&grown, recipe);
	free(grown.boughs);
	grown.boughs = NULL;
	// The wood: a branch kept where it is of a level kept and no thinner
	// than the level keeps, or where anything grows out of it that is kept
	// (cut from the tips in: never a piece in the air); the trunk always;
	// a fruit's stalks at the first level alone. Its bark's triangles
	// those of its vertices (each branch's own, in order)
	{
		bool *kept_bones = checked_realloc(NULL, sizeof(bool) * (mesh->bone_count > 0 ? mesh->bone_count : 1));
		int32_t *vertex_bones = checked_realloc(NULL, sizeof(int32_t) * (mesh->vertex_count > 0 ? mesh->vertex_count : 1));

		for (size_t b = 0; b < mesh->bone_count; b++)
		{
			const plant_bone_t *bone = &mesh->bones[b];

			// (a small plant's stems have no levels: by their thickness
			// alone, its leaves' stalks the first to go)
			if (small)
			{
				kept_bones[b] = bone->radius >= lod->thinnest_meters;
			}
			else if (bone->trunk && bone->level == 0)
			{
				kept_bones[b] = true;
			}
			else if (bone->level == BARK_LEVEL_STALK)
			{
				kept_bones[b] = level == 0;
			}
			else
			{
				kept_bones[b] = (int)bone->level <= lod->branch_levels && bone->radius >= lod->thinnest_meters;
			}
		}
		// (children come after their branch: from the last back, a kept
		// one keeps its branch)
		for (size_t b = mesh->bone_count; b-- > 0;)
		{
			int parent = mesh->bones[b].parent;

			if (kept_bones[b] && parent >= 0 && (size_t)parent < b)
			{
				kept_bones[parent] = true;
			}
		}
		for (size_t v = 0; v < mesh->vertex_count; v++)
		{
			vertex_bones[v] = -1;
		}
		for (size_t b = 0; b < mesh->bone_count; b++)
		{
			for (uint32_t v = mesh->bones[b].first_vertex; v < mesh->bones[b].vertex_end && v < mesh->vertex_count; v++)
			{
				vertex_bones[v] = (int32_t)b;
			}
		}
		for (int m = 0; m < MATERIAL_COUNT; m++)
		{
			size_t kept = 0;

			if (m != MATERIAL_BARK && m != MATERIAL_TRUNK)
			{
				continue;
			}
			for (size_t t = 0; t < mesh->index_count[m] / 3; t++)
			{
				uint32_t v = mesh->indices[m][t * 3];
				int32_t bone = v < mesh->vertex_count ? vertex_bones[v] : -1;

				if (bone < 0 || kept_bones[bone])
				{
					memmove(&mesh->indices[m][kept * 3], &mesh->indices[m][t * 3], 3 * sizeof(uint32_t));
					kept++;
				}
			}
			mesh->index_count[m] = kept * 3;
		}
		free(kept_bones);
		free(vertex_bones);
	}
	// (a small plant's fruit, a tomato's, a cotton's, is most of what one
	// sees of it: kept, of fewer triangles, add_fruit_grid; a tree's gone
	// from the second level on)
	if (level > 0 && !small && grown.height > SMALL_PLANT_METERS)
	{
		mesh->index_count[MATERIAL_FRUIT] = 0;
	}
	mesh->index_count[MATERIAL_SNOW] = 0;
	// The foliage's cards: whole twigs (a curved twig is many quads, one
	// card: a quad starts a new one when it uses no vertex up to the
	// highest so far, as finish_lods tells them; a twig's crossed cards
	// one), the level's share of them kept: the most open one first (the one
	// the whole tree's crown lights the most: shade_crown), then each the
	// farthest from those before it (spread_cards), the crown as thick all
	// over. The same order at every level: a farther level's are some of a
	// nearer one's. Each kept one larger from near its tip (card_scale),
	// where the whole tree has it: into the crown, its outline kept
	if (small)
	{
		thin_small_plant(&grown, lod, mesh_out);
	}
	else
	{
		typedef struct
		{
			size_t first_quad;
			size_t end_quad;
			float openness;
			uint32_t order;
			vec3 middle;                   // where the whole plant has it
		} lod_card_t;
		size_t quads = mesh->index_count[MATERIAL_FOLIAGE] / 6;
		uint32_t *indices = mesh->indices[MATERIAL_FOLIAGE];
		float share = fminf(fmaxf(lod->foliage, 0.0f), 1.0f);
		lod_card_t *cards = checked_realloc(NULL, sizeof(lod_card_t) * (quads > 0 ? quads : 1));
		uint32_t *by_openness = checked_realloc(NULL, sizeof(uint32_t) * (quads > 0 ? quads : 1));
		bool *keep = checked_realloc(NULL, sizeof(bool) * (quads > 0 ? quads : 1));
		uint32_t *kept_indices = checked_realloc(NULL, sizeof(uint32_t) * (quads > 0 ? quads * 6 : 1));
		size_t card_count = 0;
		size_t kept = 0;
		uint32_t highest = 0;
		size_t quad = 0;

		while (quad < quads)
		{
			lod_card_t *card = &cards[card_count];
			float openness_sum = 0.0f;
			vec3 middle_sum = v3(0.0f, 0.0f, 0.0f);
			int counted = 0;

			card->first_quad = quad;
			do
			{
				for (int k = 0; k < 6; k++)
				{
					uint32_t v = indices[quad * 6 + k];

					highest = (quad == card->first_quad && k == 0 && card_count == 0) || v > highest ? v : highest;
				}
				quad++;
				if (quad < quads)
				{
					uint32_t next_lowest = indices[quad * 6];
					// (a new card, unless of the same twig: its cards crossed)
					uint32_t group = mesh->foliage_groups != NULL ? mesh->foliage_groups[(quad - 1) * 2] : FOLIAGE_NO_GROUP;
					uint32_t next_group = mesh->foliage_groups != NULL ? mesh->foliage_groups[quad * 2] : FOLIAGE_NO_GROUP;

					for (int k = 1; k < 6; k++)
					{
						next_lowest = indices[quad * 6 + k] < next_lowest ? indices[quad * 6 + k] : next_lowest;
					}
					if (next_lowest > highest && (group == FOLIAGE_NO_GROUP || next_group != group))
					{
						break;
					}
				}
			}
			while (quad < quads);
			card->end_quad = quad;
			// How open: the whole tree's shade on it (its tangent's size,
			// as lit, over this one's, as grown), and how far out
			for (size_t i = card->first_quad * 6; i < card->end_quad * 6; i++)
			{
				uint32_t v = indices[i];

				if (v < mesh_out->vertex_count && v < mesh->vertex_count && fabsf(mesh->vertices[v].tangent[3]) > 1e-6f)
				{
					openness_sum += mesh_out->vertices[v].tangent[3] / mesh->vertices[v].tangent[3] + 0.25f * mesh_out->plant_vertices[v].extra;
					middle_sum = add(middle_sum, v3(mesh_out->vertices[v].position[0], mesh_out->vertices[v].position[1], mesh_out->vertices[v].position[2]));
					counted++;
				}
			}
			card->openness = counted > 0 ? openness_sum / (float)counted : 0.0f;
			card->middle = scale(middle_sum, 1.0f / (float)(counted > 0 ? counted : 1));
			card->order = (uint32_t)card_count;
			by_openness[card_count] = (uint32_t)card_count;
			card_count++;
		}
		// The most open first (insertion by halves: a sort, stable, the
		// cards' order breaking ties)
		for (size_t width = 1; width < card_count; width *= 2)
		{
			uint32_t *merged = checked_realloc(NULL, sizeof(uint32_t) * card_count);

			for (size_t from = 0; from < card_count; from += 2 * width)
			{
				size_t middle = from + width < card_count ? from + width : card_count;
				size_t end = from + 2 * width < card_count ? from + 2 * width : card_count;
				size_t left = from;
				size_t right = middle;
				size_t at = from;

				while (left < middle || right < end)
				{
					bool take_left = right >= end || (left < middle && cards[by_openness[left]].openness >= cards[by_openness[right]].openness);

					merged[at++] = take_left ? by_openness[left++] : by_openness[right++];
				}
			}
			memcpy(by_openness, merged, sizeof(uint32_t) * card_count);
			free(merged);
		}
		if (card_count > 0)
		{
			spread_cards(card_count, by_openness, &cards[0].middle, sizeof(lod_card_t));
		}
		{
			size_t keep_count = (size_t)lroundf((float)card_count * share);

			for (size_t c = 0; c < card_count; c++)
			{
				keep[by_openness[c]] = c < keep_count;
			}
		}
		for (size_t c = 0; c < card_count; c++)
		{
			size_t unit_at = kept * 6;
			size_t unit_end;

			if (!keep[c])
			{
				continue;
			}
			memcpy(&kept_indices[kept * 6], &indices[cards[c].first_quad * 6], (cards[c].end_quad - cards[c].first_quad) * 6 * sizeof(uint32_t));
			kept += cards[c].end_quad - cards[c].first_quad;
			unit_end = kept * 6;
			// Where the whole tree has it (lit in its crown), larger from
			// its foot (its vertices nearest the branch: the least along
			// it); only the card's own vertices, those its quads use
			{
				float card_scale = lod->card_scale > 0.0f ? lod->card_scale : 1.0f;
				float least_along = 2.0f;
				vec3 foot = v3(0.0f, 0.0f, 0.0f);
				int feet = 0;
				bool inside = true;

				for (size_t i = unit_at; i < unit_end; i++)
				{
					inside = inside && kept_indices[i] < mesh_out->vertex_count && kept_indices[i] < mesh->vertex_count;
				}
				if (!inside)
				{
					continue;
				}
				for (size_t i = unit_at; i < unit_end; i++)
				{
					least_along = fminf(least_along, mesh_out->plant_vertices[kept_indices[i]].along);
				}
				for (size_t i = unit_at; i < unit_end; i++)
				{
					uint32_t v = kept_indices[i];

					if (mesh_out->plant_vertices[v].along <= least_along + 0.02f)
					{
						foot = add(foot, v3(mesh_out->vertices[v].position[0], mesh_out->vertices[v].position[1], mesh_out->vertices[v].position[2]));
						feet++;
					}
				}
				foot = scale(foot, 1.0f / (float)(feet > 0 ? feet : 1));
				// (from near its tip, into the crown, not out of it: the outline
				// stays)
				{
					float most_along = -1.0f;
					vec3 tip = v3(0.0f, 0.0f, 0.0f);
					int tips = 0;

					for (size_t i = unit_at; i < unit_end; i++)
					{
						most_along = fmaxf(most_along, mesh_out->plant_vertices[kept_indices[i]].along);
					}
					for (size_t i = unit_at; i < unit_end; i++)
					{
						uint32_t v = kept_indices[i];

						if (mesh_out->plant_vertices[v].along >= most_along - 0.02f)
						{
							tip = add(tip, v3(mesh_out->vertices[v].position[0], mesh_out->vertices[v].position[1], mesh_out->vertices[v].position[2]));
							tips++;
						}
					}
					tip = scale(tip, 1.0f / (float)(tips > 0 ? tips : 1));
					foot = add(scale(foot, 0.15f), scale(tip, 0.85f));
				}
				// (a vertex used by many of its quads: the same each time)
				for (size_t i = unit_at; i < unit_end; i++)
				{
					uint32_t v = kept_indices[i];
					const float *whole = mesh_out->vertices[v].position;

					mesh->vertices[v].position[0] = foot.x + (whole[0] - foot.x) * card_scale;
					mesh->vertices[v].position[1] = foot.y + (whole[1] - foot.y) * card_scale;
					mesh->vertices[v].position[2] = foot.z + (whole[2] - foot.z) * card_scale;
				}
			}
		}
		memcpy(indices, kept_indices, kept * 6 * sizeof(uint32_t));
		mesh->index_count[MATERIAL_FOLIAGE] = kept * 6;
		free(cards);
		free(by_openness);
		free(keep);
		free(kept_indices);
	}
	// Only the vertices used, numbered anew; the foliage's and the fruit's
	// the whole plant's (lit in its crown; the foliage's places as just
	// made larger), the wood's its own, their heights on the whole plant's
	remap = checked_realloc(NULL, sizeof(uint32_t) * (mesh->vertex_count > 0 ? mesh->vertex_count : 1));
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		remap[v] = UINT32_MAX;
	}
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		for (size_t i = 0; i < mesh->index_count[m]; i++)
		{
			uint32_t v = mesh->indices[m][i];

			if (v < mesh->vertex_count && remap[v] == UINT32_MAX)
			{
				remap[v] = (uint32_t)used++;
			}
		}
	}
	mesh_out->lod_meshes[level].vertices = checked_realloc(NULL, sizeof(object_file_vertex_t) * (used > 0 ? used : 1));
	mesh_out->lod_meshes[level].plant_vertices = checked_realloc(NULL, sizeof(object_file_plant_vertex_t) * (used > 0 ? used : 1));
	mesh_out->lod_meshes[level].vertex_count = used;
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		bool whole_plants = m == MATERIAL_FOLIAGE || m == MATERIAL_FRUIT;
		uint32_t *indices = checked_realloc(NULL, sizeof(uint32_t) * (mesh->index_count[m] > 0 ? mesh->index_count[m] : 1));

		for (size_t i = 0; i < mesh->index_count[m]; i++)
		{
			uint32_t v = mesh->indices[m][i];
			uint32_t to = remap[v];

			indices[i] = to;
			if (whole_plants && v < mesh_out->vertex_count)
			{
				// (a card's place this level's: made larger)
				mesh_out->lod_meshes[level].vertices[to] = mesh_out->vertices[v];
				// (a fruit's or a flower's corners too: moved out, a flower's
				// another place of its picture)
				memcpy(mesh_out->lod_meshes[level].vertices[to].position, mesh->vertices[v].position, sizeof(float) * 3);
				memcpy(mesh_out->lod_meshes[level].vertices[to].uv, mesh->vertices[v].uv, sizeof(mesh->vertices[v].uv));
				mesh_out->lod_meshes[level].plant_vertices[to] = mesh_out->plant_vertices[v];
			}
			else
			{
				mesh_out->lod_meshes[level].vertices[to] = mesh->vertices[v];
				mesh_out->lod_meshes[level].plant_vertices[to] = mesh->plant_vertices[v];
				mesh_out->lod_meshes[level].plant_vertices[to].height = fminf(fmaxf((mesh->vertices[v].position[1] - bottom) / span, 0.0f), 1.0f);
			}
		}
		mesh_out->lod_meshes[level].indices[m] = indices;
		mesh_out->lod_meshes[level].index_count[m] = mesh->index_count[m];
	}
	mesh_out->lod_meshes[level].distance_meters = lod->distance_meters;
	free(remap);
	free(mesh->vertices);
	free(mesh->plant_vertices);
	free(mesh->snow_vertices);
	free(mesh->bark_levels);
	free(mesh->foliage_ranks);
	free(mesh->foliage_groups);
	free(mesh->bones);
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		free(mesh->indices[m]);
	}
	memset(mesh, 0, sizeof(*mesh));
}

static void halve_wood(plant_mesh_t *mesh);

// A bush, a low creeping shrub, a young tree (up to so high), its recipe
// giving no levels of detail: levels of their own all the same, by its size
// on screen (no distances: SMALL_PLANT_METERS). Fewer cards at each, those that are left larger,
// so that they cover about as much; its wood of fewer sides, its finest
// branches gone from the second on
static void small_plant_lods(plant_recipe_t *recipe, int branch_levels)
{
	static const float foliage[PLANT_LOD_LEVELS] = { 0.75f, 0.5f, 0.3f };
	static const float card_scale[PLANT_LOD_LEVELS] = { 1.1f, 1.28f, 1.55f };
	static const int sides[PLANT_LOD_LEVELS] = { 4, 3, 3 };
	static const int trunk_sides[PLANT_LOD_LEVELS] = { 6, 4, 3 };
	static const float segments[PLANT_LOD_LEVELS] = { 0.6f, 0.4f, 0.3f };

	for (int k = 0; k < PLANT_LOD_LEVELS; k++)
	{
		plant_lod_t *lod = &recipe->lods[k];

		plant_lod_defaults(lod);
		lod->distance_meters = 0.0f;
		lod->branch_levels = branch_levels - k > 1 ? branch_levels - k : 1;
		lod->sides = sides[k];
		lod->trunk_sides = trunk_sides[k];
		lod->segments = segments[k];
		lod->foliage = foliage[k];
		lod->card_scale = card_scale[k];
	}
	recipe->lod_count = PLANT_LOD_LEVELS;
}

// A palm's, its recipe giving none, two, by its size on screen too: its
// fronds of fewer pieces, then fewer of them, wider; its trunk of fewer
// sides and rings
static void palm_lods(plant_recipe_t *recipe)
{
	static const float leaf_rows[2] = { 0.5f, 0.25f };
	static const float foliage[2] = { 1.0f, 0.65f };
	static const float card_scale[2] = { 1.0f, 1.3f };
	static const int sides[2] = { 8, 5 };
	static const float segments[2] = { 0.5f, 0.25f };

	for (int k = 0; k < 2; k++)
	{
		plant_lod_t *lod = &recipe->lods[k];

		plant_lod_defaults(lod);
		lod->distance_meters = 0.0f;
		lod->sides = sides[k];
		lod->segments = segments[k];
		lod->leaf_rows = leaf_rows[k];
		lod->foliage = foliage[k];
		lod->card_scale = card_scale[k];
	}
	recipe->lod_count = 2;
}
static void simplify_solid(plant_mesh_t *mesh, const cell_place_t *spines, int spine_places, int spine_cards);

bool plant_grow(const plant_recipe_t *recipe, const plant_atlas_t *atlas, plant_mesh_t *mesh_out)
{
	static plant_t plant;
	static plant_kind_t kind;
	int kind_index = plant_kind_find(recipe->kind);

	memset(mesh_out, 0, sizeof(*mesh_out));
	if (kind_index < 0)
	{
		plant_error("No kind '%s'\n", recipe->kind);
		return false;
	}
	memset(&plant, 0, sizeof(plant));
	kind = kinds[kind_index];
	// What the recipe changes in the kind
	if (recipe->leaves_per_branch >= 0)
	{
		kind.leaves_per_branch = recipe->leaves_per_branch < 200 ? recipe->leaves_per_branch : 200;
	}
	// More levels than the kind has: the new ones as the last of its own,
	// a little shorter (a bush's wood down to its fine shoots, no twig
	// pictures needed)
	for (int k = kind.levels; k < recipe->branch_levels && k < MAX_LEVELS && kind.shape == SHAPE_TREE; k++)
	{
		if (kind.length_ratio[k] <= 0.0f)
		{
			kind.length_ratio[k] = kind.length_ratio[k - 1] * 0.8f;
		}
		if (kind.down_degrees[k] <= 0.0f)
		{
			kind.down_degrees[k] = kind.down_degrees[k - 1];
		}
		if (kind.reach[k] == 0.0f)
		{
			kind.reach[k] = kind.reach[k - 1];
		}
		kind.levels = k + 1;
	}
	for (int k = 0; k < recipe->branch_levels && k < kind.levels; k++)
	{
		kind.children[k] = recipe->branches[k] < 0 ? 0 : (recipe->branches[k] < MAX_KINKS ? recipe->branches[k] : MAX_KINKS);
	}
	if (recipe->branch_length > 0.0f)
	{
		kind.length_ratio[0] *= fminf(recipe->branch_length, 4.0f);
	}
	for (int level = 1; level < PLANT_MAX_LEVELS && level < MAX_LEVELS; level++)
	{
		if (recipe->branch_lengths[level] > 0.0f)
		{
			kind.length_ratio[level] *= fminf(recipe->branch_lengths[level], 4.0f);
		}
	}
	if (recipe->twig_meters >= 0.0f)
	{
		kind.twig_meters = fminf(recipe->twig_meters, 10.0f);
	}
	if (recipe->twig_scale > 0.0f)
	{
		kind.twig_scale = fminf(recipe->twig_scale, 5.0f);
	}
	// (a test, for now the fir's alone)
	kind.twig_curved = recipe->curved_twigs;
	kind.brushes = kind.brushes || recipe->brushes;
	kind.brush_strips = recipe->brush_strips < 3 ? 3 : (recipe->brush_strips > 32 ? 32 : recipe->brush_strips);
	kind.brush_spacing = fminf(fmaxf(recipe->brush_spacing, 0.1f), 2.0f);
	// Below 0: the kind's
	if (recipe->crown_start >= 0.0f)
	{
		kind.crown_start = fminf(recipe->crown_start, 0.95f);
	}
	if (recipe->light_from_below >= 0.0f)
	{
		kind.light_from_below = fminf(recipe->light_from_below, 10.0f);
	}
	if (recipe->trunk_upright >= 0.0f)
	{
		kind.trunk_upright = fminf(recipe->trunk_upright, 3.0f);
	}
	if (recipe->dead_branches >= 0.0f)
	{
		kind.dead_branches = fminf(recipe->dead_branches, 60.0f);
	}
	if (recipe->buttress >= 0.0f)
	{
		kind.buttress = fminf(recipe->buttress, 4.0f);
		kind.buttress_ribs = kind.buttress_ribs > 0 ? kind.buttress_ribs : 8;
		kind.buttress_reach = kind.buttress_reach > 0.0f ? kind.buttress_reach : 6.0f;
	}
	if (recipe->knees >= 0.0f)
	{
		kind.knees = fminf(recipe->knees, 200.0f);
	}
	if (recipe->knee_reach >= 0.0f)
	{
		kind.knee_reach = fminf(recipe->knee_reach, 30.0f);
	}
	if (recipe->knee_height >= 0.0f)
	{
		kind.knee_height = fminf(recipe->knee_height, 5.0f);
	}
	kind.knee_reach = kind.knee_reach > 0.0f ? kind.knee_reach : 4.0f;
	kind.knee_height = kind.knee_height > 0.0f ? kind.knee_height : 0.5f;
	if (recipe->leaves_from >= 0.0f)
	{
		kind.leaves_from = fminf(recipe->leaves_from, 0.95f);
	}
	if (recipe->droop >= 0.0f)
	{
		kind.droop = fminf(recipe->droop, 1.0f);
	}
	if (recipe->tip_lift >= 0.0f)
	{
		kind.tip_lift = fminf(recipe->tip_lift, 5.0f);
	}
	// The thickness (the trunk's taper from the kind's own, or its
	// branches', before the branches' is changed)
	kind.trunk_taper = recipe->trunk_taper >= 0.0f ? fminf(fmaxf(recipe->trunk_taper, 0.01f), 1.0f)
		: (kind.trunk_taper > 0.0f ? kind.trunk_taper : kind.taper);
	if (recipe->trunk_thickness >= 0.0f)
	{
		kind.trunk_radius_ratio = fminf(fmaxf(recipe->trunk_thickness, 0.001f), 0.3f);
	}
	if (recipe->branch_thickness >= 0.0f)
	{
		kind.child_radius_ratio = fminf(fmaxf(recipe->branch_thickness, 0.01f), 1.0f);
	}
	if (recipe->branch_taper >= 0.0f)
	{
		kind.taper = fminf(fmaxf(recipe->branch_taper, 0.01f), 1.0f);
	}
	if (recipe->thinnest_branch >= 0.0f)
	{
		kind.thinnest_radius = fminf(fmaxf(recipe->thinnest_branch, 0.0005f), 0.2f);
	}
	if (recipe->collar >= 0.0f)
	{
		kind.collar = fminf(recipe->collar, 3.0f);
	}
	if (recipe->root_flare >= 0.0f)
	{
		kind.root_flare = fminf(recipe->root_flare, 3.0f);
	}
	if (recipe->stems >= 1)
	{
		kind.stems = recipe->stems < 12 ? recipe->stems : 12;
	}
	if (recipe->fork_height >= 0.0f)
	{
		kind.fork_height = fminf(recipe->fork_height, 0.9f);
	}
	if (recipe->extra_stem_chance >= 0.0f)
	{
		kind.extra_stem_chance = fminf(recipe->extra_stem_chance, 1.0f);
	}
	if (recipe->gnarl >= 0.0f)
	{
		kind.gnarl = fminf(recipe->gnarl, 3.0f);
	}
	if (recipe->kinks >= 0.0f)
	{
		kind.kinks = fminf(recipe->kinks, 2.0f);
	}
	if (recipe->lean_degrees >= 0.0f)
	{
		kind.lean_degrees = fminf(recipe->lean_degrees, 88.0f);
	}
	if (recipe->lean_length >= 0.0f)
	{
		kind.lean_length = fminf(recipe->lean_length, 1.0f);
	}
	if (recipe->straighten >= 0.0f)
	{
		kind.straighten = fminf(recipe->straighten, 1.0f);
	}
	if (recipe->wind_side >= 0.0f)
	{
		kind.wind_side = fminf(recipe->wind_side, 1.0f);
	}
	if (recipe->moss >= 0.0f)
	{
		kind.moss = fminf(recipe->moss, 1.0f);
	}
	if (recipe->tips >= 0.0f)
	{
		kind.tips = fminf(recipe->tips, 2.0f);
	}
	if (recipe->autumn_colors[0][0] >= 0.0f)
	{
		memcpy(kind.autumn_colors, recipe->autumn_colors, sizeof(kind.autumn_colors));
	}
	if (recipe->autumn >= 0.0f)
	{
		kind.autumn = fminf(recipe->autumn, 1.0f);
	}
	if (recipe->falls >= 0)
	{
		kind.falls = recipe->falls != 0;
	}
	if (recipe->autumn_first_month > 0 && recipe->autumn_last_month > 0)
	{
		kind.autumn_first_month = recipe->autumn_first_month;
		kind.autumn_last_month = recipe->autumn_last_month;
	}
	if (recipe->leaves_month > 0)
	{
		kind.leaves_month = recipe->leaves_month;
	}
	if (recipe->snow_sag >= 0.0f)
	{
		kind.snow_sag = fminf(recipe->snow_sag, 0.5f);
	}
	plant.kind = &kind;
	plant.wind_side = kind.wind_side;
	plant.bark_meters = fmaxf(recipe->bark_meters, 0.05f);
	plant.twig_share = fminf(fmaxf(recipe->twig_share, 0.0f), 1.0f);
	plant.no_top_leader = recipe->no_top_leader;
	plant.twig_arch = recipe->twig_arch > 0.0f ? fminf(recipe->twig_arch, 1.0f) : 0.0f;
	plant.twig_roll = fminf(fmaxf(recipe->twig_roll_degrees, 0.0f), 90.0f) * PI_F / 180.0f;
	plant.twig_density = recipe->twig_density > 0.0f ? fminf(recipe->twig_density, 200.0f) : 0.0f;
	plant.twig_size = recipe->twig_size > 0.0f ? fminf(fmaxf(recipe->twig_size, 0.01f), 5.0f) : 0.0f;
	plant.branch_flat = fminf(fmaxf(recipe->branch_flat, 0.0f), 1.0f);
	plant.leader_children = fminf(fmaxf(recipe->leader_children, 0.0f), 1.0f);
	plant.children_share = 1.0f;
	plant.twig_gap = recipe->twig_gap > 0.0f ? fmaxf(recipe->twig_gap, 0.02f) : 0.0f;
	plant.loose_leaves = fminf(fmaxf(recipe->loose_leaves, 0.0f), 100.0f);
	plant.fruit_shape = recipe->fruit_shape >= PLANT_FRUIT_SPHERE && recipe->fruit_shape <= PLANT_FRUIT_ROD ? recipe->fruit_shape
		: PLANT_FRUIT_SPHERE;
	plant.fruit_length = fminf(fmaxf(recipe->fruit_length, 0.002f), 2.0f);
	plant.fruit_width = recipe->fruit_width > 0.0f ? fminf(fmaxf(recipe->fruit_width, 0.002f), 2.0f) : 0.0f;
	plant.fruit_hang = recipe->fruit_hang >= 0 && recipe->fruit_hang <= PLANT_FRUIT_OUT ? (fruit_hang_t)recipe->fruit_hang : kind.fruit_hang;
	plant.fruit_zone = recipe->fruit_zone >= 0 && recipe->fruit_zone <= PLANT_FRUIT_ALL ? (fruit_zone_t)recipe->fruit_zone : kind.fruit_zone;
	plant.fruit_stalk = fminf(fmaxf(recipe->fruit_stalk, 0.0f), 2.0f);
	plant.cluster_minimum = recipe->cluster_minimum < 1 ? 1 : (recipe->cluster_minimum > 20 ? 20 : recipe->cluster_minimum);
	plant.cluster_maximum = recipe->cluster_maximum < plant.cluster_minimum ? plant.cluster_minimum
		: (recipe->cluster_maximum > 20 ? 20 : recipe->cluster_maximum);
	plant.fruit_per_branch = fminf(fmaxf(recipe->fruit_per_branch, 0.0f), 50.0f);
	plant.fruit_bunch = fminf(fmaxf(recipe->fruit_bunch, 0.0f), 1.0f);
	plant.fruit_tip = fminf(fmaxf(recipe->fruit_tip, 0.0f), 1.0f);
	plant.fruit_open = fminf(fmaxf(recipe->fruit_open, 0.0f), 1.0f);
	// (a bare tree or bush, dead: no leaves wanted, none given)
	bool bare = kind.shape == SHAPE_TREE && kind.leaves_per_branch == 0 && recipe->leaves.count == 0 && recipe->twigs.count == 0;

	if (recipe->leaves.count == 0 && recipe->twigs.count == 0 && kind.shape != SHAPE_MUSHROOM && !shape_is_dead_wood(kind.shape) && !bare)
	{
		plant_error("A plant needs leaves (or twigs, for trees; or leaves per branch 0, a bare one)\n");
		return false;
	}
	if ((kind.shape != SHAPE_MUSHROOM && !shape_is_dead_wood(kind.shape) && !bare && !find_places(&atlas->atlas, &recipe->leaves, plant.leaves, &plant.leaf_count))
		|| !find_places(&atlas->atlas, &recipe->twigs, plant.twigs, &plant.twig_count)
		|| !find_places(&atlas->atlas, &recipe->heads, plant.heads, &plant.head_count)
		|| !find_under_places(&atlas->atlas, &recipe->heads, &plant)
		|| !find_places(&atlas->atlas, &recipe->fruit, plant.fruits, &plant.fruit_count)
		|| !find_month_cells(&atlas->atlas, recipe, mesh_out))
	{
		return false;
	}
	if (kind.shape != SHAPE_TREE)
	{
		// Twigs are for trees (and a palm's bunches of fruit); fruit too,
		// but for the herbs' fruit up their stalks (plant_herb_t's
		// stalk_fruits) or on their heads' branches (head_fruit)
		if (kind.shape != SHAPE_PALM)
		{
			plant.twig_count = 0;
		}
		if (!shape_is_dead_wood(kind.shape)
			&& kind.shape != SHAPE_CACTUS
			&& (!recipe->herb.given || (recipe->herb.stalk_fruits <= 0 && recipe->herb.stalk_fruit_top == 0 && recipe->herb.head_fruit <= 0.0f)))
		{
			plant.fruit_count = 0;
		}
	}
	// A mushroom's texture: where it is in the atlas, and what of it is
	// there (the atlas keeps what is there of a picture: on alpha, maybe not
	// all of it)
	if (kind.shape == SHAPE_MUSHROOM)
	{
		char texture[PATH_LENGTH];
		cell_shape_t shape;
		int cell;

		plant.mushroom = recipe->mushroom;
		mushroom_texture_path(recipe, atlas->atlas.data_directory, texture, sizeof(texture));
		cell = atlas_find(&atlas->atlas, texture, &shape);
		if (cell < 0)
		{
			plant_error("'%s' is not in the %s atlas (prepare it again)\n", texture, atlas->atlas.name);
			return false;
		}
		plant.mushroom_place = atlas_cell_place(&atlas->atlas, shape, cell);
		mushroom_texture_crop(texture, plant.mushroom_crop);
	}
	// (kept as it is before it grows: its levels of detail of their own
	// grow from it again)
	static plant_t before_growing;

	before_growing = plant;
	grow_from_seed(&plant, recipe);
	// The winter's snow baked in (whole boughs), before the levels of detail
	// shuffle the foliage
	if (kind.shape == SHAPE_TREE && kind.branch_cards && recipe->snow_bake && plant.bough_count > 0 && atlas->atlas.pixels != NULL)
	{
		bake_snow(&plant, &atlas->atlas);
	}
	free(plant.boughs);
	plant.boughs = NULL;
	plant.bough_count = 0;
	plant.bough_capacity = 0;
	if (plant.mesh.vertex_count == 0)
	{
		plant_error("Nothing grew (no leaves or heads for this kind?)\n");
		free(plant.mesh.snow_vertices);
		free(plant.mesh.bark_levels);
		free(plant.mesh.foliage_ranks);
		free(plant.mesh.foliage_groups);
		free(plant.mesh.plant_vertices);
		for (int m = 0; m < MATERIAL_COUNT; m++)
		{
			free(plant.mesh.indices[m]);
		}
		free(plant.mesh.vertices);
		return false;
	}
	if (kind.shape == SHAPE_TREE)
	{
		shade_crown(&plant.mesh);
		finish_lods(&plant.mesh);
	}
	else if (plant.mesh.index_count[MATERIAL_FRUIT] > 0 && kind.shape != SHAPE_MUSHROOM && !shape_is_dead_wood(kind.shape))
	{
		// A small plant's flowers' cups: gone far away (the discs stay)
		plant.mesh.lods[MATERIAL_FRUIT] = true;
		plant.mesh.lod_index_count[MATERIAL_FRUIT][0] = (uint32_t)plant.mesh.index_count[MATERIAL_FRUIT];
		plant.mesh.lod_index_count[MATERIAL_FRUIT][1] = (uint32_t)plant.mesh.index_count[MATERIAL_FRUIT];
		plant.mesh.lod_index_count[MATERIAL_FRUIT][2] = 0;
	}
	free(plant.mesh.bark_levels);
	plant.mesh.bark_levels = NULL;
	free(plant.mesh.foliage_ranks);
	plant.mesh.foliage_ranks = NULL;
	free(plant.mesh.foliage_groups);
	plant.mesh.foliage_groups = NULL;
	// Each vertex's height on the plant (0 its foot .. 1 its top)
	{
		float bottom = plant.mesh.minimum.y;
		float span = fmaxf(plant.mesh.maximum.y - bottom, 1e-3f);

		for (size_t v = 0; v < plant.mesh.vertex_count; v++)
		{
			plant.mesh.plant_vertices[v].height = fminf(fmaxf((plant.mesh.vertices[v].position[1] - bottom) / span, 0.0f), 1.0f);
		}
	}
	mesh_out->plant_vertices = plant.mesh.plant_vertices;
	mesh_out->snow_vertices = plant.mesh.snow_vertices;
	// The materials through the seasons (colors linear, as the shaders take them)
	memset(mesh_out->plant_materials, 0, sizeof(mesh_out->plant_materials));
	mesh_out->plant_materials[MATERIAL_TRUNK].moss = kind.moss;
	mesh_out->plant_materials[MATERIAL_BARK].moss = kind.moss;
	for (int c = 0; c < 2; c++)
	{
		for (int k = 0; k < 3; k++)
		{
			mesh_out->plant_materials[MATERIAL_FOLIAGE].autumn_colors[c][k] = powf(fmaxf(kind.autumn_colors[c][k], 0.0f), 2.2f);
		}
	}
	mesh_out->plant_materials[MATERIAL_FOLIAGE].autumn = kind.autumn;
	mesh_out->plant_materials[MATERIAL_FOLIAGE].falls = kind.falls ? 1.0f : 0.0f;
	mesh_out->plant_materials[MATERIAL_FOLIAGE].tips = kind.tips;
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		// (the snow baked in: its own sag, none besides)
		mesh_out->plant_materials[m].sag = plant.mesh.snow_vertices != NULL ? 0.0f : kind.snow_sag;
		mesh_out->plant_materials[m].autumn_first_month = (float)(kind.autumn_first_month > 0 ? kind.autumn_first_month : 10);
		mesh_out->plant_materials[m].autumn_last_month = (float)(kind.autumn_last_month > 0 ? kind.autumn_last_month : 11);
		mesh_out->plant_materials[m].leaves_month = (float)(kind.leaves_month > 0 ? kind.leaves_month : 4);
	}
	// The wind in it (the same in all its materials)
	plant_recipe_wind(recipe, kind_index, plant.mesh.maximum.y - plant.mesh.minimum.y, plant.leaf_size, mesh_out->wind);
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		mesh_out->plant_materials[m].wind_given = 1.0f;
		mesh_out->plant_materials[m].sway = mesh_out->wind[0];
		mesh_out->plant_materials[m].flutter = mesh_out->wind[1];
		mesh_out->plant_materials[m].stiffness = mesh_out->wind[2];
	}
	mesh_out->vertices = plant.mesh.vertices;
	mesh_out->vertex_count = plant.mesh.vertex_count;
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		mesh_out->indices[m] = plant.mesh.indices[m];
		mesh_out->index_count[m] = plant.mesh.index_count[m];
	}
	memcpy(mesh_out->minimum, &plant.mesh.minimum, sizeof(float) * 3);
	memcpy(mesh_out->maximum, &plant.mesh.maximum, sizeof(float) * 3);
	mesh_out->height = plant.height;
	mesh_out->fruit_count = plant.fruits_grown;
	mesh_out->bones = plant.mesh.bones;
	mesh_out->bone_count = plant.mesh.bone_count;
	mesh_out->tree = kind.shape == SHAPE_TREE;
	mesh_out->still = kind.shape == SHAPE_MUSHROOM || kind.shape == SHAPE_CACTUS || shape_is_dead_wood(kind.shape);
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		mesh_out->lods[m] = plant.mesh.lods[m];
		mesh_out->shuffled[m] = plant.mesh.shuffled[m];
		memcpy(mesh_out->lod_index_count[m], plant.mesh.lod_index_count[m], sizeof(mesh_out->lod_index_count[m]));
	}
	// Its levels of detail of their own (a tree's, as its recipe gives
	// them): grown again from the same seed, each with less of it. Fewer
	// given than three: the last given stands for the rest too (never
	// reached: so far off it is its picture), the shadows' coarsest
	// included
	if (recipe->lod_count == 0 && (kind.shape == SHAPE_PALM || (kind.shape == SHAPE_TREE && plant.height <= SMALL_PLANT_METERS)))
	{
		static plant_recipe_t with_levels;

		with_levels = *recipe;
		if (kind.shape == SHAPE_PALM)
		{
			palm_lods(&with_levels);
		}
		else
		{
			small_plant_lods(&with_levels, kind.levels);
		}
		for (int level = 0; level < with_levels.lod_count; level++)
		{
			grow_lod(&before_growing, &with_levels, level, mesh_out);
		}
		mesh_out->lod_mesh_count = with_levels.lod_count;
		mesh_out->lods_by_size = true;
	}
	else if ((kind.shape == SHAPE_TREE || kind.shape == SHAPE_TUFT || kind.shape == SHAPE_ROSETTE || kind.shape == SHAPE_FLOWER
		|| kind.shape == SHAPE_PALM) && recipe->lod_count > 0)
	{
		int given = recipe->lod_count < PLANT_LOD_LEVELS ? recipe->lod_count : PLANT_LOD_LEVELS;

		for (int level = 0; level < given; level++)
		{
			grow_lod(&before_growing, recipe, level, mesh_out);
		}
		mesh_out->lod_mesh_count = given;
	}
	// None: its wood at those levels with half its sides
	else if (kind.shape == SHAPE_TREE)
	{
		halve_wood(mesh_out);
	}
	else if (shape_is_dead_wood(kind.shape))
	{
		simplify_solid(mesh_out, NULL, 0, 0);
	}
	else if (kind.shape == SHAPE_CACTUS)
	{
		simplify_solid(mesh_out, plant.leaves, plant.leaf_count, plant.cactus.spines_standing ? 2 : 1);
	}
	mesh_out->impostor_meters = recipe->impostor_meters > 0.0f ? recipe->impostor_meters : 0.0f;
	return true;
}

// The columns of a tube of so many sides that its levels of detail keep
// (columns_out: sides / 2 + 3 at most; its first, its last, the same place
// round it, and its middle, where a branch's bark turns back: add_tube);
// how many sides that leaves, three at least
static int half_sides(int sides, uint32_t *columns_out)
{
	int middle = sides / 2;
	int rest = sides - middle;
	int before = (middle + 1) / 2;
	int after = (rest + 1) / 2;
	int count = 0;

	before = before + after < 3 && middle >= 2 ? 2 : before;
	if (before + after < 3)
	{
		return 0;
	}
	for (int j = 0; j < before; j++)
	{
		columns_out[count++] = (uint32_t)((j * middle + before / 2) / before);
	}
	for (int j = 0; j <= after; j++)
	{
		columns_out[count++] = (uint32_t)(middle + (j * rest + after / 2) / after);
	}
	return count - 1;
}

// A tree's wood at levels of detail 1 to 3: what they keep of its triangles
// (lod_index_count; all of a trunk's), each tube (a bone's) with half its
// sides round, of its own vertices; what is no tube as it is
static void halve_wood(plant_mesh_t *mesh)
{
	int32_t *vertex_bones = checked_realloc(NULL, sizeof(int32_t) * (mesh->vertex_count > 0 ? mesh->vertex_count : 1));
	int8_t *drawn = checked_realloc(NULL, mesh->bone_count > 0 ? mesh->bone_count : 1);

	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		vertex_bones[v] = -1;
	}
	for (size_t b = 0; b < mesh->bone_count; b++)
	{
		for (uint32_t v = mesh->bones[b].first_vertex; v < mesh->bones[b].vertex_end && v < mesh->vertex_count; v++)
		{
			vertex_bones[v] = (int32_t)b;
		}
	}
	for (int m = PLANT_MATERIAL_TRUNK; m <= PLANT_MATERIAL_BARK; m++)
	{
		size_t written = 0;

		if (mesh->index_count[m] == 0)
		{
			continue;
		}
		mesh->wood_levels[m] = checked_realloc(NULL, sizeof(uint32_t) * mesh->index_count[m] * 3);
		for (int level = 0; level < 3; level++)
		{
			size_t kept = mesh->lods[m] ? mesh->lod_index_count[m][level] : mesh->index_count[m];
			size_t before = written;

			// (0: not met yet, 1: halved, -1: as it is)
			memset(drawn, 0, mesh->bone_count);
			for (size_t t = 0; t + 2 < kept; t += 3)
			{
				const uint32_t *corners = &mesh->indices[m][t];
				int32_t b = vertex_bones[corners[0]];
				bool of_tube = b >= 0 && vertex_bones[corners[1]] == b && vertex_bones[corners[2]] == b;

				if (of_tube && drawn[b] == 0)
				{
					const plant_bone_t *bone = &mesh->bones[b];
					// (its first triangle tells how it is laid out: add_tube)
					uint32_t first = bone->first_vertex;
					uint32_t round = corners[2] > first ? corners[2] - first : 0;
					uint32_t vertices = bone->vertex_end - first;
					uint32_t columns[64];
					int sides = 0;

					if (corners[0] == first && corners[1] == first + 1 && round >= 5 && round <= 100 && vertices % round == 0)
					{
						sides = half_sides((int)round - 1, columns);
					}
					drawn[b] = sides >= 3 ? 1 : -1;
					for (uint32_t ring = 0; sides >= 3 && ring + 1 < vertices / round; ring++)
					{
						for (int k = 0; k < sides; k++)
						{
							uint32_t near_ring = first + ring * round;
							uint32_t quad[6] = { near_ring + columns[k], near_ring + columns[k + 1], near_ring + round + columns[k],
								near_ring + columns[k + 1], near_ring + round + columns[k + 1], near_ring + round + columns[k] };

							memcpy(&mesh->wood_levels[m][written], quad, sizeof(quad));
							written += 6;
						}
					}
				}
				if (!of_tube || drawn[b] < 0)
				{
					memcpy(&mesh->wood_levels[m][written], corners, sizeof(uint32_t) * 3);
					written += 3;
				}
			}
			mesh->wood_level_count[m][level] = written - before;
		}
	}
	free(vertex_bones);
	free(drawn);
}

// How many of a cactus's spines a level of detail keeps (0..1): by how many
// pixels long one is there (1000 and more of them on a tall one, each two
// cards, a pixel or two)
static float spines_kept(float pixels, int level)
{
	static const float level_share[3] = { 1.0f, 0.8f, 0.6f };

	return pixels < 1.0f ? 0.0f : fminf(fmaxf(pixels / 10.0f, 0.3f), 1.0f) * level_share[level];
}

// Whether a foliage triangle's picture is one of a cactus's spines
static bool is_spine(const plant_mesh_t *mesh, const uint32_t *corners, const cell_place_t *spines, int spine_places)
{
	float u = 0.0f;
	float v = 0.0f;

	for (int k = 0; k < 3; k++)
	{
		u += mesh->vertices[corners[k]].uv[0] / 3.0f;
		v += mesh->vertices[corners[k]].uv[1] / 3.0f;
	}
	for (int p = 0; p < spine_places; p++)
	{
		if (u > spines[p].uv[0] && u < spines[p].uv[2] && v > spines[p].uv[1] && v < spines[p].uv[3])
		{
			return true;
		}
	}
	return false;
}

// The levels of detail of what is no tree but a solid: a stump, a log, a
// cactus (spines: the places in the atlas of its spines' pictures,
// spine_cards: how many cards each spine is). Each the whole
// simplified, as far as is not seen from where the game takes it up (its
// size on screen there: objects.c, lod_base_pixels; its size as
// objects_update_types takes it), all its materials together (no gaps where
// they meet). A cactus's spines apart: thinned out; its flowers' cups gone
// at level 3
static void simplify_solid(plant_mesh_t *mesh, const cell_place_t *spines, int spine_places, int spine_cards)
{
	static const float level_pixels[3] = { 300.0f, 120.0f, 50.0f };
	static const float texture_slip[3] = { 0.4f, 10.0f, 20.0f };
	bool cactus = spine_places > 0;
	// (how many pixels off its surface may be; a cactus's arms and pads are
	// thin: far away, as far off as a stump's bark may go they went to
	// nothing)
	static const float pixels_off[3] = { 0.7f, 0.7f, 0.7f };
	static const float cactus_pixels_off[3] = { 0.7f, 0.45f, 0.25f };
	const float *most_pixels_off = cactus ? cactus_pixels_off : pixels_off;
	size_t total = 0;
	size_t written[MATERIAL_COUNT] = { 0 };
	float radius = 0.0f;
	float size;
	uint32_t *indices;
	uint8_t *materials;
	uint32_t *own_indices;
	uint8_t *own_materials;
	size_t own_total;

	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		radius = fmaxf(radius, hypotf(mesh->vertices[v].position[0], mesh->vertices[v].position[2]));
	}
	size = fmaxf(mesh->maximum[1] - mesh->minimum[1], 1.6f * radius);
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		total += mesh->index_count[m];
		mesh->wood_levels[m] = mesh->index_count[m] > 0 ? checked_realloc(NULL, sizeof(uint32_t) * mesh->index_count[m] * 3) : NULL;
	}
	indices = checked_realloc(NULL, sizeof(uint32_t) * (total > 0 ? total : 1));
	materials = checked_realloc(NULL, total > 0 ? total : 1);
	total = 0;
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		for (size_t t = 0; t + 2 < mesh->index_count[m]; t += 3)
		{
			if (cactus && m == MATERIAL_FOLIAGE && is_spine(mesh, &mesh->indices[m][t], spines, spine_places))
			{
				continue;
			}
			memcpy(&indices[total], &mesh->indices[m][t], sizeof(uint32_t) * 3);
			materials[total / 3] = (uint8_t)m;
			total += 3;
		}
	}
	total /= 3;
	own_indices = checked_realloc(NULL, sizeof(uint32_t) * (total * 3 + 1));
	own_materials = checked_realloc(NULL, total + 1);
	memcpy(own_indices, indices, sizeof(uint32_t) * total * 3);
	memcpy(own_materials, materials, total);
	own_total = total;
	for (int level = 0; level < 3; level++)
	{
		memcpy(indices, own_indices, sizeof(uint32_t) * own_total * 3);
		memcpy(materials, own_materials, own_total);
		total = mesh_simplify(mesh->vertices, mesh->vertex_count, indices, materials, own_total, most_pixels_off[level] * size / level_pixels[level],
			texture_slip[level]);
		for (size_t t = 0; t < total; t++)
		{
			int m = materials[t];

			if (cactus && m == MATERIAL_FRUIT && level == 2)
			{
				continue;
			}
			memcpy(&mesh->wood_levels[m][written[m]], &indices[t * 3], sizeof(uint32_t) * 3);
			written[m] += 3;
			mesh->wood_level_count[m][level] += 3;
		}
		// (its spines' cards, two triangles each)
		for (size_t c = 0, card_number = 0; cactus && (c + 1) * 6 <= mesh->index_count[MATERIAL_FOLIAGE]; c++)
		{
			const uint32_t *card = &mesh->indices[MATERIAL_FOLIAGE][c * 6];
			const float *across[2];
			float longest = 0.0f;
			size_t spine;
			float kept;

			if (!is_spine(mesh, card, spines, spine_places))
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				across[0] = mesh->vertices[card[k]].position;
				across[1] = mesh->vertices[card[(k + 1) % 3]].position;
				longest = fmaxf(longest, sqrtf(powf(across[0][0] - across[1][0], 2.0f) + powf(across[0][1] - across[1][1], 2.0f)
					+ powf(across[0][2] - across[1][2], 2.0f)));
			}
			// (the same ones at every level that keeps them; the diagonal
			// is longer than the picture's side by half)
			spine = card_number / (size_t)(spine_cards > 0 ? spine_cards : 1);
			kept = spines_kept(longest / 1.4f / size * level_pixels[level], level);
			// (crossed cards, standing out all over a cholla: they are what
			// is seen of it, its colour; one of the two for each far away,
			// nearly all of them)
			if (spine_cards > 1)
			{
				kept = level == 0 ? 1.0f : (card_number % (size_t)spine_cards == spine % (size_t)spine_cards ? (level == 1 ? 1.0f : 0.8f) : 0.0f);
			}
			card_number++;
			if (hash_unit((uint32_t)spine * 2654435761u + 17u) < kept)
			{
				memcpy(&mesh->wood_levels[MATERIAL_FOLIAGE][written[MATERIAL_FOLIAGE]], card, sizeof(uint32_t) * 6);
				written[MATERIAL_FOLIAGE] += 6;
				mesh->wood_level_count[MATERIAL_FOLIAGE][level] += 6;
			}
		}
	}
	free(indices);
	free(materials);
	free(own_indices);
	free(own_materials);
}

void plant_mesh_free(plant_mesh_t *mesh)
{
	for (int level = 0; level < PLANT_LOD_LEVELS; level++)
	{
		free(mesh->lod_meshes[level].vertices);
		free(mesh->lod_meshes[level].plant_vertices);
		for (int m = 0; m < MATERIAL_COUNT; m++)
		{
			free(mesh->lod_meshes[level].indices[m]);
		}
	}
	free(mesh->bones);
	free(mesh->vertices);
	free(mesh->plant_vertices);
	free(mesh->snow_vertices);
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		free(mesh->indices[m]);
		free(mesh->wood_levels[m]);
	}
	memset(mesh, 0, sizeof(*mesh));
}

// A bark picture from outside the data directory: copied to its textures
// (the game finds them only there), unless one of that name is there
// already that is not the same. name_out: as the game names it
static bool bark_into_data(const char *path, const char *data_directory, char *name_out, size_t name_size)
{
	const char *slash = strrchr(path, '/');
	const char *base = slash != NULL ? slash + 1 : path;
	char target[PATH_LENGTH * 2];
	size_t size = 0;
	size_t there_size = 0;
	uint8_t *bytes = read_file(path, &size);
	uint8_t *there;
	bool ok = true;

	if (bytes == NULL)
	{
		plant_error("Cannot read the bark '%s'\n", path);
		return false;
	}
	snprintf(target, sizeof(target), "%s/textures/%s", data_directory, base);
	there = read_file(target, &there_size);
	if (there != NULL && (there_size != size || memcmp(there, bytes, size) != 0))
	{
		plant_error("The bark '%s' is not under '%s/', and '%s' (where it would go) is another picture: copy it there yourself\n", path,
			data_directory, target);
		ok = false;
	}
	else if (there == NULL)
	{
		FILE *file = fopen(target, "wb");

		ok = file != NULL && fwrite(bytes, 1, size, file) == size;
		ok = file != NULL && fclose(file) == 0 && ok;
		if (ok)
		{
			printf("Copied the bark to %s (the game finds textures there)\n", target);
		}
		else
		{
			plant_error("Cannot copy the bark to '%s'\n", target);
		}
	}
	free(there);
	free(bytes);
	snprintf(name_out, name_size, "textures/%s", base);
	return ok;
}

// Without a bark picture: a tree's brown, a small plant's green (the factor
// on a white texel: as sRGB)
static const float plain_bark[3] = { 0.30f, 0.21f, 0.14f };
static const float plain_stalk[3] = { 0.22f, 0.38f, 0.12f };

void plant_stalk_color(const plant_recipe_t *recipe, int kind, float color_out[3])
{
	if (recipe->stalk_color[0] >= 0.0f)
	{
		memcpy(color_out, recipe->stalk_color, sizeof(float) * 3);
		return;
	}
	memcpy(color_out, kind >= 0 && plant_kind_is_tree(kind) ? plain_bark : plain_stalk, sizeof(float) * 3);
}

// Nothing left of a material at a level of detail (0 to 2: levels 1 to 3)
static void empty_level(mesh_t *mesh, int m, int level)
{
	if (mesh->lod_meshes || mesh->lod_mesh_of[m])
	{
		size_t before = mesh->index_count[m];
		size_t after = 0;

		for (int k = 0; k < 3; k++)
		{
			before += k < level ? mesh->lod_mesh_index_count[m][k] : 0;
			after += k > level ? mesh->lod_mesh_index_count[m][k] : 0;
		}
		if (after > 0)
		{
			memmove(&mesh->indices[m][before], &mesh->indices[m][before + mesh->lod_mesh_index_count[m][level]], sizeof(uint32_t) * after);
		}
		mesh->lod_mesh_index_count[m][level] = 0;
		return;
	}
	for (int k = 0; k < 3 && !mesh->lods[m]; k++)
	{
		mesh->lod_index_count[m][k] = (uint32_t)mesh->index_count[m];
	}
	mesh->lod_index_count[m][level] = 0;
	mesh->lods[m] = true;
}

bool plant_picture_albedo(const char *path, float *albedo_out)
{
	int width = 0;
	int height = 0;
	uint8_t *pixels = load_image(path, &width, &height);
	double sum = 0.0;
	size_t count = 0;

	*albedo_out = 0.0f;
	if (pixels == NULL)
	{
		plant_error("Cannot read the picture '%s'\n", path);
		return false;
	}
	for (size_t i = 0; i < (size_t)width * (size_t)height; i++)
	{
		const uint8_t *pixel = &pixels[i * 4];

		if (pixel[3] < 128)
		{
			continue;
		}
		sum += 0.2126 * pow(pixel[0] / 255.0, 2.2) + 0.7152 * pow(pixel[1] / 255.0, 2.2) + 0.0722 * pow(pixel[2] / 255.0, 2.2);
		count++;
	}
	stbi_image_free(pixels);
	*albedo_out = count > 0 ? (float)(sum / (double)count) : 0.0f;
	return true;
}

// How far round its place on the card a triangle's colour is taken (meters):
// about a pixel there, where these are drawn (a tree of 12 m 120 pixels
// high); wider, all of them are the leaves' mean and the crown is flat
#define LEAF_COLOR_METERS 0.08f
// How much the gaps between the leaves count in it (the atlas's colours go
// on a little into them, then black): the cards' picture's smaller levels
// have them in, and darken by it
#define LEAF_COLOR_GAPS 0.5f
// Whether the atlas's texel at u, v is there (not cut out)
static bool leaf_texel(const atlas_t *atlas, float u, float v)
{
	int x = (int)floorf(u * (float)atlas->size);
	int y = (int)floorf(v * (float)atlas->size);

	x = x < 0 ? 0 : (x >= atlas->size ? atlas->size - 1 : x);
	y = y < 0 ? 0 : (y >= atlas->size ? atlas->size - 1 : y);
	return atlas->pixels[((size_t)y * (size_t)atlas->size + (size_t)x) * 4 + 3] >= 128;
}

// A place in a triangle, even over it: its three corners' shares
static void random_in_triangle(float shares[3])
{
	float a = random_unit();
	float b = random_unit();

	if (a + b > 1.0f)
	{
		a = 1.0f - a;
		b = 1.0f - b;
	}
	shares[0] = 1.0f - a - b;
	shares[1] = a;
	shares[2] = b;
}

// The atlas's colour round a place of it, so many texels each way: the mean
// of the leaves there, the twigs between them and, less, the gaps
// (LEAF_COLOR_GAPS; the leaves' alone was a fifth lighter than the cards), as the picture's smaller levels have
// it (the mean of the sRGB values; linear out). False: nothing there, or
// for the most part wood (redder than it is green)
static bool leaf_color_round(const atlas_t *atlas, const float uv[2], int reach, float color_out[3])
{
	int middle_x = (int)floorf(uv[0] * (float)atlas->size);
	int middle_y = (int)floorf(uv[1] * (float)atlas->size);
	// (no more than some 16 x 16 of them looked at)
	int step = reach / 8 > 1 ? reach / 8 : 1;
	int leaves = 0;
	float total = 0.0f;

	memset(color_out, 0, sizeof(float) * 3);
	for (int y = middle_y - reach; y <= middle_y + reach; y += step)
	{
		for (int x = middle_x - reach; x <= middle_x + reach; x += step)
		{
			const uint8_t *texel;

			if (x < 0 || y < 0 || x >= atlas->size || y >= atlas->size)
			{
				continue;
			}
			texel = &atlas->pixels[((size_t)y * (size_t)atlas->size + (size_t)x) * 4];
			float weight = texel[3] >= 128 ? 1.0f : LEAF_COLOR_GAPS;

			for (int k = 0; k < 3; k++)
			{
				color_out[k] += (float)texel[k] / 255.0f * weight;
			}
			total += weight;
			leaves += texel[3] >= 128 ? 1 : 0;
		}
	}
	for (int k = 0; k < 3 && leaves > 0; k++)
	{
		color_out[k] = powf(color_out[k] / total, 2.2f);
	}
	return leaves > 0 && color_out[1] > color_out[0];
}

// A colour (linear) as the far foliage's and wood's vertices have it: as a
// picture's (sRGB), -1..1, in the tangent's three (plant_far_packed.vert):
// neither has a normal map to need one
static void far_color_to_tangent(const float color[3], float tangent_out[4])
{
	for (int k = 0; k < 3; k++)
	{
		tangent_out[k] = powf(fminf(fmaxf(color[k], 0.0f), 1.0f), 1.0f / 2.2f) * 2.0f - 1.0f;
	}
}

// The foliage at a level of detail (1: level 2, 2: level 3, fewer and
// larger ones) as triangles of the leaves' colour
// (the recipe's leaf_triangles), in place of its cards there. Each stands
// where a leaf is on a card, lying about as the card does; all of them
// alike in area, and in all as much as the cards' leaves (their area, less
// what is cut out of them): the crown is as thick as it was. Lit as the
// card there. Each of one colour, in its vertices (no texture is read for
// it): that of a small patch of the card's picture where it stands, so they
// differ as much as the picture does. (All of the
// leaves' mean, the crown was flat beside the cards' speckled one)
static bool add_leaf_triangles(mesh_t *mesh, int level, int wanted, float thicker, bool quiet, const atlas_t *atlas, object_file_vertex_t **vertices_out,
	object_file_plant_vertex_t **plant_vertices_out, object_file_snow_vertex_t **snow_vertices_out)
{
	enum { COVER_TRIES = 48, PLACE_TRIES = 64, COLOR_TRIES = 12 };
	size_t first = 0;
	size_t count = mesh->index_count[MATERIAL_FOLIAGE];
	size_t source_vertices = mesh->vertex_count;
	size_t index_first = level == 1 ? 0 : mesh->leaf_triangle_index_count;
	uint32_t *cards;
	float *reached;
	float total = 0.0f;
	float size;
	size_t at = 0;

	if (mesh->lod_meshes)
	{
		first = count;
		for (int k = 0; k < level; k++)
		{
			first += mesh->lod_mesh_index_count[MATERIAL_FOLIAGE][k];
		}
		count = mesh->lod_mesh_index_count[MATERIAL_FOLIAGE][level];
	}
	if (wanted <= 0 || count < 3 || mesh->plant_vertices == NULL || atlas->pixels == NULL)
	{
		return false;
	}
	count /= 3;
	cards = &mesh->indices[MATERIAL_FOLIAGE][first];
	reached = checked_realloc(NULL, sizeof(float) * count);
	random_state = 0x9E3779B9u;
	// How much leaf each of the cards' triangles has
	for (size_t t = 0; t < count; t++)
	{
		const object_file_vertex_t *corners[3];
		vec3 places[3];
		float covered = 0.0f;

		for (int k = 0; k < 3; k++)
		{
			corners[k] = &mesh->vertices[cards[t * 3 + (size_t)k]];
			places[k] = v3(corners[k]->position[0], corners[k]->position[1], corners[k]->position[2]);
		}
		for (int i = 0; i < COVER_TRIES; i++)
		{
			float shares[3];

			random_in_triangle(shares);
			if (leaf_texel(atlas, corners[0]->uv[0] * shares[0] + corners[1]->uv[0] * shares[1] + corners[2]->uv[0] * shares[2],
				corners[0]->uv[1] * shares[0] + corners[1]->uv[1] * shares[1] + corners[2]->uv[1] * shares[2]))
			{
				covered += 1.0f;
			}
		}
		{
			vec3 across = cross(sub(places[1], places[0]), sub(places[2], places[0]));

			total += 0.5f * sqrtf(dot(across, across)) * covered / (float)COVER_TRIES;
		}
		reached[t] = total;
	}
	if (total <= 0.0f)
	{
		free(reached);
		return false;
	}
	*vertices_out = checked_realloc(NULL, sizeof(object_file_vertex_t) * (source_vertices + (size_t)wanted * 3));
	*plant_vertices_out = checked_realloc(NULL, sizeof(object_file_plant_vertex_t) * (source_vertices + (size_t)wanted * 3));
	memcpy(*vertices_out, mesh->vertices, sizeof(object_file_vertex_t) * source_vertices);
	memcpy(*plant_vertices_out, mesh->plant_vertices, sizeof(object_file_plant_vertex_t) * source_vertices);
	if (mesh->snow_vertices != NULL)
	{
		*snow_vertices_out = calloc(source_vertices + (size_t)wanted * 3, sizeof(object_file_snow_vertex_t));
		memcpy(*snow_vertices_out, mesh->snow_vertices, sizeof(object_file_snow_vertex_t) * source_vertices);
	}
	mesh->leaf_triangle_indices = checked_realloc(mesh->leaf_triangle_indices, sizeof(uint32_t) * (index_first + (size_t)wanted * 3));
	// (a little more than the cards have: far away their alpha is kept up,
	// plant_body.glsl, and they look the thicker for it)
	total *= thicker;
	for (size_t t = 0; t < count; t++)
	{
		reached[t] *= thicker;
	}
	// (an even sided triangle's side, of its area)
	size = sqrtf(total / (float)wanted * 4.0f / sqrtf(3.0f));
	for (int n = 0; n < wanted; n++)
	{
		// (evenly over all the leaf there is: every card its share)
		float mark = ((float)n + random_unit()) / (float)wanted * total;
		const object_file_vertex_t *corners[3];
		const object_file_plant_vertex_t *plants[3];
		float shares[3];
		vec3 place = v3(0.0f, 0.0f, 0.0f);
		vec3 edges[2];
		vec3 along;
		vec3 other;
		vec3 facing;
		vec3 places[3];
		float corner_shares[3][3];
		float color[3] = { 0.0f, 0.0f, 0.0f };
		int reach_texels;
		float turn = random_unit() * 2.0f * PI_F;
		float stretch = random_between(0.8f, 1.25f);
		float middle_uv[2] = { 0.0f, 0.0f };

		while (at + 1 < count && reached[at] < mark)
		{
			at++;
		}
		for (int k = 0; k < 3; k++)
		{
			corners[k] = &mesh->vertices[cards[at * 3 + (size_t)k]];
			plants[k] = &mesh->plant_vertices[cards[at * 3 + (size_t)k]];
		}
		// Where: a leaf of the card's
		for (int i = 0; i < PLACE_TRIES; i++)
		{
			random_in_triangle(shares);
			if (leaf_texel(atlas, corners[0]->uv[0] * shares[0] + corners[1]->uv[0] * shares[1] + corners[2]->uv[0] * shares[2],
				corners[0]->uv[1] * shares[0] + corners[1]->uv[1] * shares[1] + corners[2]->uv[1] * shares[2]))
			{
				break;
			}
		}
		for (int k = 0; k < 3; k++)
		{
			place = add(place, scale(v3(corners[k]->position[0], corners[k]->position[1], corners[k]->position[2]), shares[k]));
			middle_uv[0] += corners[k]->uv[0] * shares[k];
			middle_uv[1] += corners[k]->uv[1] * shares[k];
		}
		// Which way: the card's face, tilted some (many on one card do not
		// lie in one sheet), turned round any way
		along = sub(v3(corners[1]->position[0], corners[1]->position[1], corners[1]->position[2]),
			v3(corners[0]->position[0], corners[0]->position[1], corners[0]->position[2]));
		other = sub(v3(corners[2]->position[0], corners[2]->position[1], corners[2]->position[2]),
			v3(corners[0]->position[0], corners[0]->position[1], corners[0]->position[2]));
		edges[0] = along;
		edges[1] = other;
		facing = normalized(cross(along, other));
		facing = normalized(add(facing, v3(random_between(-0.5f, 0.5f), random_between(-0.5f, 0.5f), random_between(-0.5f, 0.5f))));
		along = normalized(cross(facing, fabsf(facing.y) < 0.9f ? v3(0.0f, 1.0f, 0.0f) : v3(1.0f, 0.0f, 0.0f)));
		other = cross(facing, along);
		// Its corners: where they are, and the place of each on the card (its
		// foot on the card's sheet, over the card's edge too)
		for (int k = 0; k < 3; k++)
		{
			float angle = turn + (float)k * 2.0f * PI_F / 3.0f;
			// (as far from its middle as the area asks)
			float reach = size / sqrtf(3.0f);
			vec3 from;
			float aa = dot(edges[0], edges[0]);
			float ab = dot(edges[0], edges[1]);
			float bb = dot(edges[1], edges[1]);
			float determinant = fmaxf(aa * bb - ab * ab, 1e-12f);

			places[k] = add(place, add(scale(along, cosf(angle) * reach * stretch), scale(other, sinf(angle) * reach / stretch)));
			from = sub(places[k], v3(corners[0]->position[0], corners[0]->position[1], corners[0]->position[2]));
			corner_shares[k][1] = (dot(from, edges[0]) * bb - dot(from, edges[1]) * ab) / determinant;
			corner_shares[k][2] = (dot(from, edges[1]) * aa - dot(from, edges[0]) * ab) / determinant;
			corner_shares[k][0] = 1.0f - corner_shares[k][1] - corner_shares[k][2];
		}
		// Its colour: the leaf's round its place on the card; where that is
		// a twig's bare wood, round another place of the card's
		{
			vec3 card = cross(edges[0], edges[1]);
			float card_uv = fabsf((corners[1]->uv[0] - corners[0]->uv[0]) * (corners[2]->uv[1] - corners[0]->uv[1])
				- (corners[2]->uv[0] - corners[0]->uv[0]) * (corners[1]->uv[1] - corners[0]->uv[1]));
			float place_uv[2] = { middle_uv[0], middle_uv[1] };

			reach_texels = (int)(LEAF_COLOR_METERS * (level == 1 ? 1.0f : 2.0f) * (float)atlas->size * sqrtf(card_uv / fmaxf(sqrtf(dot(card, card)), 1e-9f)) + 0.5f);
			for (int i = 0; i < COLOR_TRIES && !leaf_color_round(atlas, place_uv, reach_texels, color); i++)
			{
				random_in_triangle(shares);
				for (int c = 0; c < 2; c++)
				{
					place_uv[c] = corners[0]->uv[c] * shares[0] + corners[1]->uv[c] * shares[1] + corners[2]->uv[c] * shares[2];
				}
			}
		}
		for (int k = 0; k < 3; k++)
		{
			size_t to = source_vertices + (size_t)n * 3 + (size_t)k;
			object_file_vertex_t *vertex = &(*vertices_out)[to];
			object_file_plant_vertex_t *plant = &(*plant_vertices_out)[to];
			vec3 corner = places[k];
			vec3 normal = v3(0.0f, 0.0f, 0.0f);
			float sum = 0.0f;

			// (what the card says there, no further than its own corners)
			for (int c = 0; c < 3; c++)
			{
				shares[c] = fminf(fmaxf(corner_shares[k][c], 0.0f), 1.0f);
				sum += shares[c];
			}
			for (int c = 0; c < 3; c++)
			{
				shares[c] /= fmaxf(sum, 1e-6f);
				normal = add(normal, scale(v3(corners[c]->normal[0], corners[c]->normal[1], corners[c]->normal[2]), shares[c]));
			}
			*vertex = *corners[0];
			// (within the plant's box, which the game goes by)
			vertex->position[0] = fminf(fmaxf(corner.x, mesh->minimum.x), mesh->maximum.x);
			vertex->position[1] = fminf(fmaxf(corner.y, mesh->minimum.y), mesh->maximum.y);
			vertex->position[2] = fminf(fmaxf(corner.z, mesh->minimum.z), mesh->maximum.z);
			normal = normalized(normal);
			memcpy(vertex->normal, &normal, sizeof(float) * 3);
			far_color_to_tangent(color, vertex->tangent);
			// (how deep in the crown: the tangent's sign and size)
			vertex->tangent[3] = 0.0f;
			plant->along = 0.0f;
			plant->height = 0.0f;
			plant->extra = 0.0f;
			plant->random = plants[0]->random;
			for (int c = 0; c < 3; c++)
			{
				vertex->tangent[3] += fabsf(corners[c]->tangent[3]) * shares[c];
				plant->along += plants[c]->along * shares[c];
				plant->height += plants[c]->height * shares[c];
				plant->extra += plants[c]->extra * shares[c];
			}
			memcpy(vertex->uv, middle_uv, sizeof(middle_uv));
			mesh->leaf_triangle_indices[index_first + (size_t)(n * 3 + k)] = (uint32_t)to;
		}
	}
	*(level == 1 ? &mesh->leaf_triangle_index_count : &mesh->leaf_triangle_far_index_count) = (size_t)wanted * 3;
	mesh->vertices = *vertices_out;
	mesh->plant_vertices = *plant_vertices_out;
	mesh->snow_vertices = *snow_vertices_out;
	mesh->vertex_count = source_vertices + (size_t)wanted * 3;
	if (!quiet)
	{
		printf("Level of detail %d's leaves: %d triangles of %.0f cm in place of %zu cut out ones (%.1f square meters of leaf)\n", level + 1, wanted,
			(double)(size * 100.0f), count, (double)total);
	}
	// The cards gone from that level
	empty_level(mesh, MATERIAL_FOLIAGE, level);
	free(reached);
	return true;
}

#define FAR_TRUNK_SIDES 6
#define FAR_BRANCH_SIDES 4
// A ring left out where the wood without it is off by no more than this
// share of the piece's radius at its foot (and no less than these meters)
#define FAR_WOOD_OFF_SHARE 0.35f
#define FAR_WOOD_OFF_METERS 0.05f

// A ring of a branch's bark: its middle, how thick it is there, and one of
// its vertices (what the vertex is on the plant)
typedef struct
{
	vec3 middle;
	float radius;
	uint32_t vertex;
} far_ring_t;

// The rings of a branch as grown (its foot's flare and all), by its bark's
// vertices, at most PLANT_BONE_POINTS; the count
static int far_wood_rings(const plant_mesh_t *plant, const plant_bone_t *bone, far_ring_t *rings_out)
{
	uint32_t vertices = bone->vertex_end - bone->first_vertex;
	uint32_t around = bone->count > 0 ? vertices / (uint32_t)bone->count : 0;

	// (longer than the bone keeps points: its points as they are)
	if (bone->count < 2 || bone->vertex_end > plant->vertex_count)
	{
		return 0;
	}
	if (around < 4 || around * (uint32_t)bone->count != vertices || bone->count >= PLANT_BONE_POINTS)
	{
		for (int i = 0; i < bone->count; i++)
		{
			rings_out[i].middle = v3(bone->points[i][0], bone->points[i][1], bone->points[i][2]);
			rings_out[i].radius = bone->radii[i];
			rings_out[i].vertex = bone->first_vertex + (uint32_t)((uint64_t)vertices * (uint32_t)i / (uint32_t)bone->count);
		}
		return bone->count;
	}
	for (int i = 0; i < bone->count; i++)
	{
		uint32_t first = bone->first_vertex + (uint32_t)i * around;
		// (the last vertex round is the first again, its seam)
		uint32_t own = around - 1;
		vec3 middle = v3(0.0f, 0.0f, 0.0f);
		float radius = 0.0f;

		for (uint32_t v = first; v < first + own; v++)
		{
			const float *at = plant->vertices[v].position;

			middle = add(middle, scale(v3(at[0], at[1], at[2]), 1.0f / (float)own));
		}
		for (uint32_t v = first; v < first + own; v++)
		{
			const float *at = plant->vertices[v].position;
			vec3 away = sub(v3(at[0], at[1], at[2]), middle);

			radius += sqrtf(dot(away, away)) / (float)own;
		}
		rings_out[i].middle = middle;
		rings_out[i].radius = radius;
		rings_out[i].vertex = first;
	}
	return bone->count;
}

// The rings between two kept that the wood needs (Douglas and Peucker's
// way: the one furthest off kept, then each side looked at)
static void keep_far_rings(const far_ring_t *rings, int first, int last, float most_off, bool *kept)
{
	vec3 way = sub(rings[last].middle, rings[first].middle);
	float length_squared = fmaxf(dot(way, way), 1e-9f);
	float furthest = most_off;
	int worst = -1;

	for (int i = first + 1; i < last; i++)
	{
		vec3 from = sub(rings[i].middle, rings[first].middle);
		float t = fminf(fmaxf(dot(from, way) / length_squared, 0.0f), 1.0f);
		vec3 away = sub(from, scale(way, t));
		float thinner = rings[i].radius - (rings[first].radius + (rings[last].radius - rings[first].radius) * t);
		float off = fmaxf(sqrtf(dot(away, away)), fabsf(thinner));

		if (off > furthest)
		{
			furthest = off;
			worst = i;
		}
	}
	if (worst > 0)
	{
		kept[worst] = true;
		keep_far_rings(rings, first, worst, most_off, kept);
		keep_far_rings(rings, worst, last, most_off, kept);
	}
}

// The bark's picture's mean (as its smallest level has it; linear), one colour for all the far wood;
// without one, the wood's plain colour
static void bark_mean_color(const char *path, const float plain[3], float color_out[3])
{
	int width = 0;
	int height = 0;
	uint8_t *pixels = path[0] != '\0' ? load_image(path, &width, &height) : NULL;
	double sums[3] = { 0.0, 0.0, 0.0 };
	size_t count = (size_t)width * (size_t)height;

	for (int k = 0; k < 3; k++)
	{
		color_out[k] = powf(plain[k], 2.2f);
	}
	if (pixels != NULL && count > 0)
	{
		for (size_t i = 0; i < count; i++)
		{
			for (int k = 0; k < 3; k++)
			{
				sums[k] += (double)pixels[i * 4 + (size_t)k] / 255.0;
			}
		}
		for (int k = 0; k < 3; k++)
		{
			color_out[k] = powf((float)(sums[k] / (double)count), 2.2f);
		}
	}
	stbi_image_free(pixels);
}

// The wood at the levels of detail whose leaves are triangles, as prisms: the trunk (its stems, its
// knees) and the branches that grow out of it, no others; as few rings as
// they need, lit smoothly round, all of one colour; level 3's the trunk
// alone. In place of all its bark there
static bool add_far_wood(mesh_t *mesh, const plant_mesh_t *plant, bool quiet, const char *bark_path, const float plain[3], object_file_vertex_t **vertices_out,
	object_file_plant_vertex_t **plant_vertices_out, object_file_snow_vertex_t **snow_vertices_out)
{
	size_t most = plant->bone_count * PLANT_BONE_POINTS * FAR_TRUNK_SIDES;
	size_t vertex_count = mesh->vertex_count;
	size_t index_count = 0;
	int trunks = 0;
	int branches = 0;
	float color[3];
	uint32_t *trunk_indices;
	size_t trunk_index_count = 0;

	if (plant->bones == NULL || plant->bone_count == 0 || mesh->plant_vertices == NULL)
	{
		return false;
	}
	bark_mean_color(bark_path, plain, color);
	*vertices_out = checked_realloc(NULL, sizeof(object_file_vertex_t) * (vertex_count + most));
	*plant_vertices_out = checked_realloc(NULL, sizeof(object_file_plant_vertex_t) * (vertex_count + most));
	memcpy(*vertices_out, mesh->vertices, sizeof(object_file_vertex_t) * vertex_count);
	memcpy(*plant_vertices_out, mesh->plant_vertices, sizeof(object_file_plant_vertex_t) * vertex_count);
	// (twice the room: the trunk's again after them all)
	mesh->far_wood_indices = checked_realloc(NULL, sizeof(uint32_t) * most * 12);
	trunk_indices = checked_realloc(NULL, sizeof(uint32_t) * most * 6);
	for (size_t b = 0; b < plant->bone_count; b++)
	{
		const plant_bone_t *bone = &plant->bones[b];
		bool of_trunk = bone->parent >= 0 && (size_t)bone->parent < plant->bone_count && plant->bones[bone->parent].trunk;
		int sides = bone->trunk ? FAR_TRUNK_SIDES : FAR_BRANCH_SIDES;
		far_ring_t rings[PLANT_BONE_POINTS];
		bool kept[PLANT_BONE_POINTS] = { false };
		int ring_count;
		vec3 across = v3(1.0f, 0.0f, 0.0f);
		uint32_t before = 0;
		bool any = false;
		// (as wide, seen from anywhere, as the round it stands for)
		float wider = PI_F / ((float)sides * sinf(PI_F / (float)sides));

		if (!bone->trunk && (!of_trunk || bone->level == BARK_LEVEL_STALK))
		{
			continue;
		}
		ring_count = far_wood_rings(plant, bone, rings);
		if (ring_count < 2)
		{
			continue;
		}
		kept[0] = true;
		kept[ring_count - 1] = true;
		keep_far_rings(rings, 0, ring_count - 1, fmaxf(FAR_WOOD_OFF_SHARE * bone->radius, FAR_WOOD_OFF_METERS), kept);
		for (int i = 0; i < ring_count; i++)
		{
			int previous = i;
			int next = i;
			vec3 heading;
			uint32_t first = (uint32_t)vertex_count;

			if (!kept[i])
			{
				continue;
			}
			while (previous > 0 && !kept[--previous])
			{
			}
			while (next < ring_count - 1 && !kept[++next])
			{
			}
			// (square to the way the wood goes on through it, turned as the
			// ring before was, as little as may be)
			heading = normalized(sub(rings[next].middle, rings[previous].middle));
			across = sub(across, scale(heading, dot(across, heading)));
			if (dot(across, across) < 1e-4f)
			{
				across = cross(heading, fabsf(heading.z) < 0.9f ? v3(0.0f, 0.0f, 1.0f) : v3(0.0f, 1.0f, 0.0f));
			}
			across = normalized(across);
			for (int k = 0; k < sides; k++)
			{
				float angle = 2.0f * PI_F * (float)k / (float)sides;
				vec3 out = add(scale(across, cosf(angle)), scale(cross(heading, across), sinf(angle)));
				vec3 place = add(rings[i].middle, scale(out, rings[i].radius * wider));
				object_file_vertex_t *vertex = &(*vertices_out)[vertex_count];

				memset(vertex, 0, sizeof(*vertex));
				// (within the plant's box, which the game goes by)
				vertex->position[0] = fminf(fmaxf(place.x, mesh->minimum.x), mesh->maximum.x);
				vertex->position[1] = fminf(fmaxf(place.y, mesh->minimum.y), mesh->maximum.y);
				vertex->position[2] = fminf(fmaxf(place.z, mesh->minimum.z), mesh->maximum.z);
				memcpy(vertex->normal, &out, sizeof(float) * 3);
				far_color_to_tangent(color, vertex->tangent);
				vertex->tangent[3] = 1.0f;
				vertex->uv[0] = 0.5f;
				vertex->uv[1] = 0.5f;
				(*plant_vertices_out)[vertex_count] = plant->plant_vertices[rings[i].vertex];
				vertex_count++;
			}
			for (int k = 0; any && k < sides; k++)
			{
				uint32_t beside = (uint32_t)((k + 1) % sides);
				uint32_t corners[6] = { before + (uint32_t)k, before + beside, first + (uint32_t)k, before + beside, first + beside, first + (uint32_t)k };

				memcpy(&mesh->far_wood_indices[index_count], corners, sizeof(corners));
				index_count += 6;
				if (bone->trunk)
				{
					memcpy(&trunk_indices[trunk_index_count], corners, sizeof(corners));
					trunk_index_count += 6;
				}
			}
			before = first;
			any = true;
		}
		trunks += bone->trunk ? 1 : 0;
		branches += bone->trunk ? 0 : 1;
	}
	if (mesh->snow_vertices != NULL)
	{
		*snow_vertices_out = calloc(vertex_count, sizeof(object_file_snow_vertex_t));
		memcpy(*snow_vertices_out, mesh->snow_vertices, sizeof(object_file_snow_vertex_t) * mesh->vertex_count);
		mesh->snow_vertices = *snow_vertices_out;
	}
	mesh->vertices = *vertices_out;
	mesh->plant_vertices = *plant_vertices_out;
	mesh->vertex_count = vertex_count;
	mesh->far_wood_index_count = index_count;
	// (level 3: the trunk alone, under its triangles)
	if (mesh->leaf_triangle_far_index_count > 0)
	{
		memcpy(&mesh->far_wood_indices[index_count], trunk_indices, sizeof(uint32_t) * trunk_index_count);
		mesh->far_trunk_index_count = trunk_index_count;
	}
	// (level 2 its cards: its bark too, then)
	if (mesh->leaf_triangle_index_count == 0)
	{
		memmove(mesh->far_wood_indices, trunk_indices, sizeof(uint32_t) * trunk_index_count);
		mesh->far_wood_index_count = 0;
	}
	free(trunk_indices);
	// The bark gone from the levels that have their own
	for (int level = 1; level < 3; level++)
	{
		if ((level == 1 ? mesh->far_wood_index_count : mesh->far_trunk_index_count) > 0)
		{
			empty_level(mesh, MATERIAL_TRUNK, level);
			empty_level(mesh, MATERIAL_BARK, level);
		}
	}
	if (index_count == 0)
	{
		return false;
	}
	if (!quiet && mesh->far_wood_index_count == 0)
	{
		printf("Level of detail 3's wood: %zu triangles, the trunk's prism\n", mesh->far_trunk_index_count / 3);
	}
	else if (!quiet)
	{
		printf("Level of detail 2's wood: %zu triangles, prisms (%d trunk%s and %d branches out of it); level 3's: %zu, the trunk\n",
			mesh->far_wood_index_count / 3, trunks, trunks == 1 ? "" : "s", branches, mesh->far_trunk_index_count / 3);
	}
	return true;
}

// What a mesh_t made of a plant for writing holds of its own (freed after):
// the levels' of their own, the triangles' of each level, the prisms'
typedef struct
{
	object_file_vertex_t *vertices[4];
	object_file_plant_vertex_t *plant_vertices[4];
	object_file_snow_vertex_t *snow_vertices[4];
	uint32_t *indices[MATERIAL_COUNT];
} written_parts_t;

// The plant as it is written: its own mesh, its levels of detail of their
// own, its far leaves' triangles and wood
static void inner_from_plant(const plant_mesh_t *mesh, const plant_recipe_t *recipe, const plant_atlas_t *atlas, bool quiet, mesh_t *inner,
	written_parts_t *parts)
{
	memset(inner, 0, sizeof(*inner));
	memset(parts, 0, sizeof(*parts));
	inner->vertices = mesh->vertices;
	inner->vertex_count = mesh->vertex_count;
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		inner->indices[m] = mesh->indices[m];
		inner->index_count[m] = mesh->index_count[m];
		inner->lods[m] = mesh->lods[m];
		inner->shuffled[m] = mesh->shuffled[m];
		memcpy(inner->lod_index_count[m], mesh->lod_index_count[m], sizeof(inner->lod_index_count[m]));
	}
	memcpy(&inner->minimum, mesh->minimum, sizeof(float) * 3);
	memcpy(&inner->maximum, mesh->maximum, sizeof(float) * 3);
	inner->plant_vertices = mesh->plant_vertices;
	inner->herb = !mesh->tree;
	inner->snow_vertices = mesh->snow_vertices;
	inner->impostor_meters = mesh->impostor_meters;
	// Its levels of detail of their own: their vertices after the whole
	// plant's, each material's indices after its own (write_pobj); fewer
	// given than three, the last given stands for the rest
	if (mesh->lod_mesh_count > 0)
	{
		size_t vertex_count = mesh->vertex_count;
		size_t level_first[PLANT_LOD_LEVELS];
		float least_meters = 0.0f;

		for (int level = 0; level < mesh->lod_mesh_count; level++)
		{
			level_first[level] = vertex_count;
			vertex_count += mesh->lod_meshes[level].vertex_count;
		}
		parts->vertices[0] = checked_realloc(NULL, sizeof(object_file_vertex_t) * vertex_count);
		parts->plant_vertices[0] = checked_realloc(NULL, sizeof(object_file_plant_vertex_t) * vertex_count);
		memcpy(parts->vertices[0], mesh->vertices, sizeof(object_file_vertex_t) * mesh->vertex_count);
		memcpy(parts->plant_vertices[0], mesh->plant_vertices, sizeof(object_file_plant_vertex_t) * mesh->vertex_count);
		if (mesh->snow_vertices != NULL)
		{
			// (the levels' own: no snow moves them)
			parts->snow_vertices[0] = calloc(vertex_count, sizeof(object_file_snow_vertex_t));
			memcpy(parts->snow_vertices[0], mesh->snow_vertices, sizeof(object_file_snow_vertex_t) * mesh->vertex_count);
			inner->snow_vertices = parts->snow_vertices[0];
		}
		for (int level = 0; level < mesh->lod_mesh_count; level++)
		{
			memcpy(&parts->vertices[0][level_first[level]], mesh->lod_meshes[level].vertices,
				sizeof(object_file_vertex_t) * mesh->lod_meshes[level].vertex_count);
			memcpy(&parts->plant_vertices[0][level_first[level]], mesh->lod_meshes[level].plant_vertices,
				sizeof(object_file_plant_vertex_t) * mesh->lod_meshes[level].vertex_count);
		}
		for (int m = 0; m < MATERIAL_COUNT; m++)
		{
			size_t count = mesh->index_count[m];
			size_t at = mesh->index_count[m];

			for (int k = 0; k < 3; k++)
			{
				int level = k < mesh->lod_mesh_count || mesh->lod_mesh_count < 1 ? k : mesh->lod_mesh_count - 1;

				count += mesh->lod_meshes[level].index_count[m];
			}
			parts->indices[m] = checked_realloc(NULL, sizeof(uint32_t) * (count > 0 ? count : 1));
			memcpy(parts->indices[m], mesh->indices[m], sizeof(uint32_t) * mesh->index_count[m]);
			for (int k = 0; k < 3; k++)
			{
				int level = k < mesh->lod_mesh_count || mesh->lod_mesh_count < 1 ? k : mesh->lod_mesh_count - 1;

				for (size_t i = 0; i < mesh->lod_meshes[level].index_count[m]; i++)
				{
					parts->indices[m][at++] = (uint32_t)level_first[level] + mesh->lod_meshes[level].indices[m][i];
				}
				inner->lod_mesh_index_count[m][k] = mesh->lod_meshes[level].index_count[m];
			}
			inner->indices[m] = parts->indices[m];
		}
		for (int k = 0; k < 3; k++)
		{
			// (each no nearer than the one before; those not given: never)
			float meters = k < mesh->lod_mesh_count ? mesh->lod_meshes[k].distance_meters : 1e9f;

			least_meters = fmaxf(least_meters, fmaxf(meters, 0.01f));
			inner->lod_meters[k] = mesh->lods_by_size ? 0.0f : least_meters;
		}
		inner->vertices = parts->vertices[0];
		inner->vertex_count = vertex_count;
		inner->plant_vertices = parts->plant_vertices[0];
		inner->lod_meshes = true;
	}
	// (no levels of its own: its wood's, of half the sides)
	for (int m = 0; m < MATERIAL_COUNT && !inner->lod_meshes; m++)
	{
		size_t count = mesh->wood_level_count[m][0] + mesh->wood_level_count[m][1] + mesh->wood_level_count[m][2];

		if (mesh->wood_levels[m] == NULL)
		{
			continue;
		}
		parts->indices[m] = checked_realloc(NULL, sizeof(uint32_t) * (mesh->index_count[m] + count));
		memcpy(parts->indices[m], mesh->indices[m], sizeof(uint32_t) * mesh->index_count[m]);
		memcpy(&parts->indices[m][mesh->index_count[m]], mesh->wood_levels[m], sizeof(uint32_t) * count);
		memcpy(inner->lod_mesh_index_count[m], mesh->wood_level_count[m], sizeof(inner->lod_mesh_index_count[m]));
		inner->indices[m] = parts->indices[m];
		inner->lod_mesh_of[m] = true;
	}
	// (the far leaves as triangles, where asked)
	if (mesh->tree && (recipe->leaf_triangles[0] > 0 || recipe->leaf_triangles[1] > 0))
	{
		for (int k = 0; k < 2; k++)
		{
			add_leaf_triangles(inner, k + 1, recipe->leaf_triangles[k], recipe->leaf_triangles_scale[k], quiet, &atlas->atlas, &parts->vertices[k + 1],
				&parts->plant_vertices[k + 1], &parts->snow_vertices[k + 1]);
		}
		if (inner->leaf_triangle_index_count + inner->leaf_triangle_far_index_count > 0)
		{
			add_far_wood(inner, mesh, quiet, recipe->bark[0], recipe->stalk_color[0] >= 0.0f ? recipe->stalk_color : plain_bark, &parts->vertices[3],
				&parts->plant_vertices[3], &parts->snow_vertices[3]);
		}
	}
}

static void free_written_parts(mesh_t *inner, written_parts_t *parts)
{
	for (int k = 0; k < 4; k++)
	{
		free(parts->vertices[k]);
		free(parts->plant_vertices[k]);
		free(parts->snow_vertices[k]);
	}
	for (int m = 0; m < MATERIAL_COUNT; m++)
	{
		free(parts->indices[m]);
	}
	free(inner->leaf_triangle_indices);
	free(inner->far_wood_indices);
}

// A colour as add_leaf_triangles and add_far_wood wrote it into a tangent
// (sRGB), into the palette's place of that number; the uv of its middle
static void palette_put(uint8_t *palette, size_t place, const float tangent[4], float uv_out[2])
{
	size_t x = place % PLANT_FAR_PALETTE_SIZE;
	size_t y = place / PLANT_FAR_PALETTE_SIZE;

	for (int k = 0; k < 3; k++)
	{
		palette[(y * PLANT_FAR_PALETTE_SIZE + x) * 4 + (size_t)k] = (uint8_t)(fminf(fmaxf(tangent[k] * 0.5f + 0.5f, 0.0f), 1.0f) * 255.0f + 0.5f);
	}
	palette[(y * PLANT_FAR_PALETTE_SIZE + x) * 4 + 3] = 255;
	uv_out[0] = ((float)x + 0.5f) / (float)PLANT_FAR_PALETTE_SIZE;
	uv_out[1] = ((float)y + 0.5f) / (float)PLANT_FAR_PALETTE_SIZE;
}

bool plant_far_level(const plant_mesh_t *mesh, const plant_recipe_t *recipe, const plant_atlas_t *atlas, int level, plant_mesh_t *far_out,
	uint8_t *palette_out)
{
	mesh_t inner;
	written_parts_t parts;
	plant_recipe_t of_level = *recipe;
	const uint32_t *leaves;
	const uint32_t *wood;
	size_t leaf_count;
	size_t wood_count;

	memset(far_out, 0, sizeof(*far_out));
	if (level < 2 || level > 3 || !mesh->tree || recipe->leaf_triangles[level - 2] <= 0)
	{
		return false;
	}
	of_level.leaf_triangles[3 - level] = 0;
	inner_from_plant(mesh, &of_level, atlas, true, &inner, &parts);
	leaves = inner.leaf_triangle_indices;
	wood = inner.far_wood_indices;
	leaf_count = level == 2 ? inner.leaf_triangle_index_count : inner.leaf_triangle_far_index_count;
	wood_count = level == 2 ? inner.far_wood_index_count : inner.far_trunk_index_count;
	if (leaf_count == 0)
	{
		free_written_parts(&inner, &parts);
		return false;
	}
	far_out->vertex_count = leaf_count + wood_count;
	far_out->vertices = checked_realloc(NULL, sizeof(object_file_vertex_t) * far_out->vertex_count);
	far_out->plant_vertices = checked_realloc(NULL, sizeof(object_file_plant_vertex_t) * far_out->vertex_count);
	memset(palette_out, 255, PLANT_FAR_PALETTE_SIZE * PLANT_FAR_PALETTE_SIZE * 4);
	for (int which = 0; which < 2; which++)
	{
		int m = which == 0 ? MATERIAL_FOLIAGE : MATERIAL_TRUNK;
		size_t count = which == 0 ? leaf_count : wood_count;
		size_t base = which == 0 ? 0 : leaf_count;

		far_out->index_count[m] = count;
		far_out->indices[m] = checked_realloc(NULL, sizeof(uint32_t) * (count > 0 ? count : 1));
		for (size_t i = 0; i < count; i++)
		{
			uint32_t from = which == 0 ? leaves[i] : wood[i];
			object_file_vertex_t *vertex = &far_out->vertices[base + i];

			*vertex = inner.vertices[from];
			far_out->plant_vertices[base + i] = inner.plant_vertices[from];
			// (all the wood is of one colour: the place after the leaves')
			palette_put(palette_out, which == 0 ? i / 3 : leaf_count / 3, inner.vertices[from].tangent, vertex->uv);
			vertex->tangent[0] = 1.0f;
			vertex->tangent[1] = 0.0f;
			vertex->tangent[2] = 0.0f;
			far_out->indices[m][i] = (uint32_t)(base + i);
		}
	}
	memcpy(far_out->minimum, mesh->minimum, sizeof(far_out->minimum));
	memcpy(far_out->maximum, mesh->maximum, sizeof(far_out->maximum));
	memcpy(far_out->plant_materials, mesh->plant_materials, sizeof(far_out->plant_materials));
	memcpy(far_out->wind, mesh->wind, sizeof(far_out->wind));
	far_out->height = mesh->height;
	far_out->tree = true;
	free_written_parts(&inner, &parts);
	return true;
}

bool plant_write(const char *path, const plant_mesh_t *mesh, const plant_recipe_t *recipe, const plant_atlas_t *atlas,
	const char *data_directory)
{
	static references_t references;
	int material_textures[MATERIAL_COUNT][3];
	mesh_t inner;
	written_parts_t parts;

	memset(&references, 0, sizeof(references));
	if (path == NULL || strlen(path) < 6 || strcmp(path + strlen(path) - 5, ".pobj") != 0)
	{
		plant_error("Where it goes must end in .pobj ('%s')\n", path != NULL ? path : "");
		return false;
	}
	// What the object names: the bark as given (under data/), the atlas
	for (int k = 0; k < 3; k++)
	{
		char name[PATH_LENGTH];

		material_textures[MATERIAL_BARK][k] = -1;
		if (recipe->bark[k][0] != '\0')
		{
			if (!data_relative(recipe->bark[k], data_directory, name, sizeof(name))
				&& !bark_into_data(recipe->bark[k], data_directory, name, sizeof(name)))
			{
				return false;
			}
			material_textures[MATERIAL_BARK][k] = add_reference(&references, name);
		}
		material_textures[MATERIAL_TRUNK][k] = material_textures[MATERIAL_BARK][k];
	}
	// A stump's bare wood inside: the branches' material (it has none), its
	// own textures
	if (recipe->wood[0][0] != '\0')
	{
		for (int k = 0; k < 3; k++)
		{
			char name[PATH_LENGTH];

			material_textures[MATERIAL_BARK][k] = -1;
			if (recipe->wood[k][0] != '\0')
			{
				if (!data_relative(recipe->wood[k], data_directory, name, sizeof(name))
					&& !bark_into_data(recipe->wood[k], data_directory, name, sizeof(name)))
				{
					return false;
				}
				material_textures[MATERIAL_BARK][k] = add_reference(&references, name);
			}
		}
	}
	// The atlas, no maps of its own
	material_textures[MATERIAL_FOLIAGE][0] = add_reference(&references, atlas->atlas.file_name);
	material_textures[MATERIAL_FOLIAGE][1] = -1;
	material_textures[MATERIAL_FOLIAGE][2] = -1;
	for (int k = 0; k < 3; k++)
	{
		material_textures[MATERIAL_FRUIT][k] = material_textures[MATERIAL_FOLIAGE][k];
		// (the snow on the boughs: the atlas, for the edges of the boughs under it)
		material_textures[MATERIAL_SNOW][k] = material_textures[MATERIAL_FOLIAGE][k];
	}
	inner_from_plant(mesh, recipe, atlas, false, &inner, &parts);
	bool written = write_pobj(path, &inner, &references, material_textures,
		recipe->stalk_color[0] >= 0.0f ? recipe->stalk_color : (mesh->tree ? plain_bark : plain_stalk), mesh->plant_materials,
		mesh->month_cells, mesh->month_cell_count, mesh->still, plant_kind_find(recipe->kind) >= 0 && plant_kind_is_log(plant_kind_find(recipe->kind)));

	free_written_parts(&inner, &parts);
	return written;
}

// ---------------------------------------------------------------------------
// The wood as a wreck (plant_write_wreck)

#define WRECK_PIECES_MAX_WRITTEN 2048  // a wreck model's most (engine/wreck.h, WRECK_PIECES_MAX)
#define WRECK_LEAVES_MAX_WRITTEN 1500
#define FELLING_METERS 2.5f            // the trunk is in short logs up to this high

typedef struct
{
	vec3 start;
	vec3 end;
	float radius_start;
	float radius_end;
	int bone;
	// Where it meets the next log of its branch and the one before (or, a
	// branch's first, where it comes out of the one it grows from): the
	// mesh parts there, its caps lie there. The wood under it stops a
	// little short of where it meets the next (start, end)
	vec3 joint_start;
	vec3 joint_end;
} wreck_log_t;

static vec3 bone_point(const plant_bone_t *bone, int i)
{
	return v3(bone->points[i][0], bone->points[i][1], bone->points[i][2]);
}

// How far a point is from a log's axis (and the log's radius there)
static float distance_to_log(const wreck_log_t *log, vec3 point, float *radius_out)
{
	vec3 axis = sub(log->end, log->start);
	float length_squared = dot(axis, axis);
	float t = length_squared > 1e-12f ? fminf(fmaxf(dot(sub(point, log->start), axis) / length_squared, 0.0f), 1.0f) : 0.0f;
	vec3 apart = sub(point, add(log->start, scale(axis, t)));

	if (radius_out != NULL)
	{
		*radius_out = log->radius_start * (1.0f - t) + log->radius_end * t;
	}
	return sqrtf(dot(apart, apart));
}

// The log a branch grows out of: the nearest of another branch about as
// thick or thicker (else the nearest of another); -1 if there is none
static int parent_log(const wreck_log_t *logs, int log_count, int child)
{
	int parent = -1;
	float nearest = 1e30f;

	for (int pass = 0; pass < 2 && parent < 0; pass++)
	{
		for (int other = 0; other < log_count; other++)
		{
			float apart;

			if (logs[other].bone == logs[child].bone
				|| (pass == 0 && fmaxf(logs[other].radius_start, logs[other].radius_end) < 0.7f * logs[child].radius_start))
			{
				continue;
			}
			apart = distance_to_log(&logs[other], logs[child].start, NULL);
			if (apart < nearest)
			{
				nearest = apart;
				parent = other;
			}
		}
	}
	return parent;
}

// The turn that lays a log's own x along a direction (x y z w)
static void turn_x_to(vec3 direction, float turn[4])
{
	float w = 1.0f + direction.x;

	if (w < 1e-5f)
	{
		turn[0] = 0.0f;
		turn[1] = 1.0f;
		turn[2] = 0.0f;
		turn[3] = 0.0f;
		return;
	}
	turn[0] = 0.0f;
	turn[1] = -direction.z;
	turn[2] = direction.y;
	turn[3] = w;
	{
		float length = sqrtf(turn[1] * turn[1] + turn[2] * turn[2] + turn[3] * turn[3]);

		turn[1] /= length;
		turn[2] /= length;
		turn[3] /= length;
	}
}

// The .wmesh beside a .wreck (side_projects/common/wreck_skin.h reads it),
// all little endian:
//   "WMSH", u32 version (4), u32 vertex count, u32 how many materials (2),
//   then each one's u32 index count and char[128] picture (a file name
//   beside it): the wood's, then the foliage's
//   then the vertices: f32 position[3], normal[3], uv[2], u32 log (the
//   piece holding it, numbered as in the .wreck), u32 partner (a cap's: the
//   log on the other side of it, the cap drawn only once the two are
//   apart; 0xffffffff for the rest), f32 tangent[4], plant[4], snow[4]
//   (the plant's own, as its .pobj has them: the game draws what stands of
//   the tree as the plant it was)
//   then the indices, u32: the wood's triangles, then the foliage's
//   (Versions 1 and 2 had the two counts, then the two pictures; version 1
//   no partner; versions 1 to 3 no tangent, plant or snow)
#define WMESH_PICTURE_NAME 128
#define CAP_SIDES 24
#define END_GRAIN_SIZE 512             // the end grain's picture (NAME_end.png), pixels a side
#define END_GRAIN_RIM 0.47f            // where its bark is: this far from its middle (of its side)

typedef struct
{
	float position[3];
	float normal[3];
	float uv[2];
	uint32_t piece;
	uint32_t partner;                  // a cap's: the log on the other side of it (shown only once they part); else WMESH_NONE
	float tangent[4];                  // the plant's own (object_file_vertex_t)
	float plant[4];                    // object_file_plant_vertex_t
	float snow[4];                     // object_file_snow_vertex_t
} wmesh_vertex_t;

#define WMESH_NONE 0xffffffffu

// The atlas at half its size, each texel the four's colour weighted by
// how much of each is there (no dark fringes round the leaves)
static uint8_t *half_atlas(const uint8_t *pixels, int size)
{
	int half = size / 2;
	uint8_t *out = malloc((size_t)half * (size_t)half * 4);

	if (out == NULL)
	{
		return NULL;
	}
	for (int y = 0; y < half; y++)
	{
		for (int x = 0; x < half; x++)
		{
			float color[3] = { 0.0f, 0.0f, 0.0f };
			float alpha = 0.0f;
			uint8_t *texel = &out[((size_t)y * (size_t)half + (size_t)x) * 4];

			for (int k = 0; k < 4; k++)
			{
				const uint8_t *from = &pixels[(((size_t)(2 * y + k / 2)) * (size_t)size + (size_t)(2 * x + k % 2)) * 4];
				float weight = (float)from[3] / 255.0f;

				for (int c = 0; c < 3; c++)
				{
					color[c] += (float)from[c] * weight;
				}
				alpha += weight;
			}
			for (int c = 0; c < 3; c++)
			{
				texel[c] = (uint8_t)(alpha > 0.0f ? color[c] / alpha : 0.0f);
			}
			texel[3] = (uint8_t)(alpha / 4.0f * 255.0f + 0.5f);
		}
	}
	return out;
}

// The end grain's picture (a cap's, NAME_end.png): a log's end sawn
// across, END_GRAIN_SIZE a side; the bark round it at END_GRAIN_RIM of
// the side from its middle, the year rings inside, wobbling a little, a
// darker heart, a few cracks out from the pith. Made, not painted
static float grain_hash(int x, int y, uint32_t seed)
{
	uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;

	h = (h ^ (h >> 13)) * 1274126177u;
	return (float)((h ^ (h >> 16)) & 0xffffffu) / 16777216.0f;
}

// Smooth noise, 0..1, a cell a unit
static float grain_noise(float x, float y, uint32_t seed)
{
	int cell_x = (int)floorf(x);
	int cell_y = (int)floorf(y);
	float fx = x - (float)cell_x;
	float fy = y - (float)cell_y;
	float sx = fx * fx * (3.0f - 2.0f * fx);
	float sy = fy * fy * (3.0f - 2.0f * fy);
	float top = grain_hash(cell_x, cell_y, seed) + (grain_hash(cell_x + 1, cell_y, seed) - grain_hash(cell_x, cell_y, seed)) * sx;
	float bottom = grain_hash(cell_x, cell_y + 1, seed) + (grain_hash(cell_x + 1, cell_y + 1, seed) - grain_hash(cell_x, cell_y + 1, seed)) * sx;

	return top + (bottom - top) * sy;
}

static float grain_smoothstep(float low, float high, float value)
{
	float t = fminf(fmaxf((value - low) / (high - low), 0.0f), 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

static bool write_end_grain(const char *path, uint32_t seed)
{
	const int size = END_GRAIN_SIZE;
	const float heart[3] = { 0.52f, 0.34f, 0.20f };
	const float sapwood[3] = { 0.80f, 0.64f, 0.44f };
	const float inner_bark[3] = { 0.42f, 0.27f, 0.16f };
	const float bark[3] = { 0.22f, 0.15f, 0.10f };
	uint8_t *pixels = malloc((size_t)size * (size_t)size * 4);
	int ring_count = 16 + (int)(seed % 7u);
	int crack_count = 3 + (int)(seed % 3u);
	float crack_angles[6];
	float crack_lengths[6];
	FILE *file;
	bool written;

	if (pixels == NULL)
	{
		return false;
	}
	for (int c = 0; c < crack_count; c++)
	{
		crack_angles[c] = (grain_hash(c, 7, seed) * 2.0f - 1.0f) * PI_F;
		crack_lengths[c] = 0.25f + 0.6f * grain_hash(c, 11, seed);
	}
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float dx = ((float)x + 0.5f) / (float)size - 0.5f;
			float dy = ((float)y + 0.5f) / (float)size - 0.5f;
			float r = sqrtf(dx * dx + dy * dy) / END_GRAIN_RIM;
			float angle = atan2f(dy, dx);
			// (round the rings, wobbling: smooth all the way round)
			float wobble = grain_noise(cosf(angle) * 2.5f + 7.0f, sinf(angle) * 2.5f + 7.0f, seed) - 0.5f;
			float fine = grain_noise((float)x * 0.08f, (float)y * 0.08f, seed + 1u) - 0.5f;
			float speck = grain_hash(x, y, seed + 2u) - 0.5f;
			float rings = r * (1.0f + 0.08f * wobble) + 0.01f * fine;
			float color[3];
			uint8_t *pixel = &pixels[((size_t)y * (size_t)size + (size_t)x) * 4];

			if (r > 1.0f)
			{
				// The bark, rough
				float rough = 0.75f + 0.5f * grain_noise((float)x * 0.15f, (float)y * 0.15f, seed + 3u);

				for (int k = 0; k < 3; k++)
				{
					color[k] = bark[k] * rough;
				}
			}
			else if (r > 0.95f)
			{
				for (int k = 0; k < 3; k++)
				{
					color[k] = inner_bark[k] * (0.9f + 0.2f * fine);
				}
			}
			else
			{
				// The year rings: each a light early wood, then a darker
				// late band; the heart darker than the sapwood round it
				float phase = rings * (float)ring_count - floorf(rings * (float)ring_count);
				float late = grain_smoothstep(0.72f, 0.92f, phase) * (1.0f - grain_smoothstep(0.96f, 1.0f, phase));
				float outer = grain_smoothstep(0.55f, 0.75f, r + 0.05f * wobble);
				float shade = (1.0f - 0.3f * late) * (1.0f + 0.08f * fine + 0.05f * speck);

				for (int k = 0; k < 3; k++)
				{
					color[k] = (heart[k] + (sapwood[k] - heart[k]) * outer) * shade;
				}
				// (the pith, dark)
				if (r < 0.03f)
				{
					for (int k = 0; k < 3; k++)
					{
						color[k] *= 0.6f;
					}
				}
				// The cracks out from the pith, thin, closing as they go
				for (int c = 0; c < crack_count; c++)
				{
					float apart = fabsf(remainderf(angle - crack_angles[c] - 0.04f * wobble, 2.0f * PI_F));
					float width = 2.5f * (1.0f - r / crack_lengths[c]);
					float across = apart * r * END_GRAIN_RIM * (float)size;

					if (r > 0.04f && r < crack_lengths[c] && across < width)
					{
						for (int k = 0; k < 3; k++)
						{
							color[k] *= 0.4f;
						}
					}
				}
			}
			for (int k = 0; k < 3; k++)
			{
				float value = fminf(fmaxf(color[k], 0.0f), 1.0f);

				pixel[k] = (uint8_t)(value * 255.0f + 0.5f);
			}
			pixel[3] = 255;
		}
	}
	file = fopen(path, "wb");
	written = file != NULL && stbi_write_png_to_func(write_to_file, file, size, size, 4, pixels, size * 4) != 0;
	if (file != NULL)
	{
		fclose(file);
	}
	free(pixels);
	return written;
}

// path with its extension (from the last dot) made another
static void beside(const char *path, const char *ending, char *out, size_t out_size)
{
	const char *dot = strrchr(path, '.');
	const char *slash = strrchr(path, '/');
	int stem = (dot != NULL && (slash == NULL || dot > slash)) ? (int)(dot - path) : (int)strlen(path);

	snprintf(out, out_size, "%.*s%s", stem, path, ending);
}

static const char *file_name(const char *path)
{
	const char *slash = strrchr(path, '/');

	return slash != NULL ? slash + 1 : path;
}

// The nearest log to a point, of one branch if it has any (bone; -1: of
// all)
static int nearest_log(const wreck_log_t *logs, int log_count, int bone, vec3 point)
{
	float nearest = 1e30f;
	int holder = 0;

	for (int pass = bone >= 0 ? 0 : 1; pass < 2 && nearest >= 1e30f; pass++)
	{
		for (int l = 0; l < log_count; l++)
		{
			float apart;

			if (pass == 0 && logs[l].bone != bone)
			{
				continue;
			}
			apart = distance_to_log(&logs[l], point, NULL);
			if (apart < nearest)
			{
				nearest = apart;
				holder = l;
			}
		}
	}
	return holder;
}

// What holds each branch of the plant: where a branch thick enough to be
// in logs is, its own logs; a thinner one (and its bark and leaves) goes
// with the log of what it grows out of, where it grows out of it, up to
// a branch that has logs (else the nearest log to it)
typedef struct
{
	int parent;                        // the branch it grows out of (-1: none, from the ground)
	int parent_point;                  // where on it (its point)
	bool has_logs;
	float minimum[3];                  // its box, widened by its radius
	float maximum[3];
	int holder;                        // a thin one's log (-1: not worked out yet)
} bone_link_t;

static bool box_near(const bone_link_t *link, vec3 point, float reach)
{
	return point.x >= link->minimum[0] - reach && point.x <= link->maximum[0] + reach && point.y >= link->minimum[1] - reach
		&& point.y <= link->maximum[1] + reach && point.z >= link->minimum[2] - reach && point.z <= link->maximum[2] + reach;
}

// The nearest point of the branches to a point (of those at least so
// thick there, and not one): which branch, which of its points; how far
static float nearest_bone_point(const plant_mesh_t *mesh, const bone_link_t *links, vec3 point, int skipped, float thickest_below,
	float reach, int *bone_out, int *point_out)
{
	float nearest = 1e30f;

	*bone_out = -1;
	*point_out = 0;
	for (size_t o = 0; o < mesh->bone_count; o++)
	{
		const plant_bone_t *other = &mesh->bones[o];

		if ((int)o == skipped || !box_near(&links[o], point, reach))
		{
			continue;
		}
		for (int i = 0; i < other->count; i++)
		{
			vec3 apart = sub(point, bone_point(other, i));
			float distance = sqrtf(dot(apart, apart));

			if (other->radii[i] >= thickest_below && distance < nearest)
			{
				nearest = distance;
				*bone_out = (int)o;
				*point_out = i;
			}
		}
	}
	return nearest;
}

static int bone_holder(const plant_mesh_t *mesh, bone_link_t *links, const int *bone_first_log, const wreck_log_t *logs, int log_count,
	int bone, int point, int depth)
{
	bone_link_t *link = &links[bone];

	if (link->has_logs)
	{
		return nearest_log(logs, log_count, bone, bone_point(&mesh->bones[bone], point));
	}
	if (link->holder < 0)
	{
		link->holder = link->parent >= 0 && depth < 64
			? bone_holder(mesh, links, bone_first_log, logs, log_count, link->parent, link->parent_point, depth + 1)
			: nearest_log(logs, log_count, -1, bone_point(&mesh->bones[bone], 0));
	}
	return link->holder;
}

static uint32_t card_root(uint32_t *parents, uint32_t v)
{
	while (parents[v] != v)
	{
		parents[v] = parents[parents[v]];
		v = parents[v];
	}
	return v;
}

// Where a log parts at one of its ends (0 its start, 1 its end) from the
// log on the other side: that log (-1: none, nothing parts there), the
// plane's point (the joint, not the wood's end, which stops short) and its
// normal, away from the log; between two logs of a branch the same plane
// for both, square to both halfway
static int log_joint(const wreck_log_t *logs, const int *log_parents, int log_count, int l, int end, vec3 *point, vec3 *out)
{
	const wreck_log_t *log = &logs[l];
	vec3 axis = normalized(sub(log->end, log->start));

	if (end == 1)
	{
		if (l + 1 >= log_count || logs[l + 1].bone != log->bone)
		{
			return -1;
		}
		*point = log->joint_end;
		*out = normalized(add(axis, normalized(sub(logs[l + 1].end, logs[l + 1].start))));
		return l + 1;
	}
	if (l > 0 && logs[l - 1].bone == log->bone)
	{
		*point = log->joint_start;
		*out = scale(normalized(add(axis, normalized(sub(logs[l - 1].end, logs[l - 1].start)))), -1.0f);
		return l - 1;
	}
	if (log_parents[l] >= 0)
	{
		*point = log->joint_start;
		*out = scale(axis, -1.0f);
		return log_parents[l];
	}
	return -1;
}

// The plant's mesh beside its wreck, each triangle held by a log: the
// bark's by the nearest log of its own branch to its middle (or the
// nearest of all, where its branch is too thin to have any), a card of
// foliage (its triangles that share corners) whole by the nearest log to
// its middle. A corner of triangles held by different logs is one vertex
// for each, so they part cleanly when the logs do
static bool write_wmesh(const char *wreck_path, const plant_mesh_t *mesh, const plant_recipe_t *recipe, const plant_atlas_t *atlas,
	const wreck_log_t *logs, const int *log_parents, int log_count)
{
	const uint32_t *lists[2][2] = { { mesh->indices[MATERIAL_TRUNK], mesh->indices[MATERIAL_BARK] },
		{ mesh->indices[MATERIAL_FOLIAGE], mesh->indices[MATERIAL_FRUIT] } };
	const size_t list_counts[2][2] = { { mesh->index_count[MATERIAL_TRUNK], mesh->index_count[MATERIAL_BARK] },
		{ mesh->index_count[MATERIAL_FOLIAGE], mesh->index_count[MATERIAL_FRUIT] } };
	char mesh_path[PATH_LENGTH * 2];
	char bark_path[PATH_LENGTH * 2];
	char foliage_path[PATH_LENGTH * 2];
	char end_path[PATH_LENGTH * 2];
	char names[3][WMESH_PICTURE_NAME];
	uint32_t index_counts[3];
	uint32_t header[3];
	uint32_t *cap_indices = NULL;
	size_t cap_count = 0;
	size_t index_total = list_counts[0][0] + list_counts[0][1] + list_counts[1][0] + list_counts[1][1];
	size_t vertex_capacity = mesh->vertex_count + index_total;
	wmesh_vertex_t *vertices = calloc(vertex_capacity, sizeof(wmesh_vertex_t));
	uint32_t *indices = malloc(index_total * sizeof(uint32_t));
	int *vertex_bone = malloc(mesh->vertex_count * sizeof(int));
	uint32_t *parents = malloc(mesh->vertex_count * sizeof(uint32_t));
	int *card_piece = malloc(mesh->vertex_count * sizeof(int));
	float *card_sums = calloc(mesh->vertex_count * 4, sizeof(float));
	int *first_copy = malloc(mesh->vertex_count * sizeof(int));
	int *next_copy = malloc(vertex_capacity * sizeof(int));
	size_t vertex_count = 0;
	size_t vertex_capacity_now = vertex_capacity;
	size_t written_indices = 0;
	bone_link_t *links = NULL;
	FILE *file;
	bool written = vertices != NULL && indices != NULL && vertex_bone != NULL && parents != NULL && card_piece != NULL && card_sums != NULL
		&& first_copy != NULL && next_copy != NULL;

	if (!written)
	{
		goto done;
	}
	beside(wreck_path, ".wmesh", mesh_path, sizeof(mesh_path));
	beside(wreck_path, "_bark.png", bark_path, sizeof(bark_path));
	beside(wreck_path, "_foliage.png", foliage_path, sizeof(foliage_path));
	beside(wreck_path, "_end.png", end_path, sizeof(end_path));
	// Which branch each vertex of bark is on; the foliage's cards (the
	// corners that triangles share, joined) and their middles
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		vertex_bone[v] = -1;
		parents[v] = (uint32_t)v;
		card_piece[v] = -1;
		first_copy[v] = -1;
	}
	for (size_t b = 0; b < mesh->bone_count; b++)
	{
		for (uint32_t v = mesh->bones[b].first_vertex; v < mesh->bones[b].vertex_end && v < mesh->vertex_count; v++)
		{
			vertex_bone[v] = (int)b;
		}
	}
	// Each branch's box, whether it has logs, and what it grows out of
	links = calloc(mesh->bone_count > 0 ? mesh->bone_count : 1, sizeof(bone_link_t));
	if (links == NULL)
	{
		written = false;
		goto done;
	}
	for (size_t b = 0; b < mesh->bone_count; b++)
	{
		const plant_bone_t *bone = &mesh->bones[b];

		links[b].holder = -1;
		for (int k = 0; k < 3; k++)
		{
			links[b].minimum[k] = 1e30f;
			links[b].maximum[k] = -1e30f;
		}
		for (int i = 0; i < bone->count; i++)
		{
			for (int k = 0; k < 3; k++)
			{
				links[b].minimum[k] = fminf(links[b].minimum[k], bone->points[i][k] - bone->radii[i]);
				links[b].maximum[k] = fmaxf(links[b].maximum[k], bone->points[i][k] + bone->radii[i]);
			}
		}
	}
	for (int l = 0; l < log_count; l++)
	{
		links[logs[l].bone].has_logs = true;
	}
	for (size_t b = 0; b < mesh->bone_count; b++)
	{
		const plant_bone_t *bone = &mesh->bones[b];
		float apart;

		links[b].parent = -1;
		if (bone->count == 0 || (bone->trunk && bone->points[0][1] < 0.25f))
		{
			continue;
		}
		apart = nearest_bone_point(mesh, links, bone_point(bone, 0), (int)b, bone->radii[0] * 0.9f, 0.3f, &links[b].parent,
			&links[b].parent_point);
		if (apart > 0.3f + bone->radii[0])
		{
			links[b].parent = -1;
		}
	}
	for (int k = 0; k < 2; k++)
	{
		for (size_t i = 0; i + 2 < list_counts[1][k]; i += 3)
		{
			uint32_t a = card_root(parents, lists[1][k][i]);

			for (int c = 1; c < 3; c++)
			{
				uint32_t other = card_root(parents, lists[1][k][i + (size_t)c]);

				if (other != a)
				{
					parents[other] = a;
				}
			}
		}
	}
	for (int k = 0; k < 2; k++)
	{
		for (size_t i = 0; i < list_counts[1][k]; i++)
		{
			uint32_t v = lists[1][k][i];
			float *sum = &card_sums[card_root(parents, v) * 4];

			sum[0] += mesh->vertices[v].position[0];
			sum[1] += mesh->vertices[v].position[1];
			sum[2] += mesh->vertices[v].position[2];
			sum[3] += 1.0f;
		}
	}
	// Each triangle's log, and its corners as the vertices of that log
	for (int sort = 0; sort < 2; sort++)
	{
		index_counts[sort] = 0;
		for (int k = 0; k < 2; k++)
		{
			for (size_t i = 0; i + 2 < list_counts[sort][k]; i += 3)
			{
				const uint32_t *corner = &lists[sort][k][i];
				int piece;

				if (sort == 0)
				{
					vec3 middle = v3(0.0f, 0.0f, 0.0f);

					for (int c = 0; c < 3; c++)
					{
						const float *position = mesh->vertices[corner[c]].position;

						middle = add(middle, scale(v3(position[0], position[1], position[2]), 1.0f / 3.0f));
					}
					int bone = vertex_bone[corner[0]];

					piece = bone >= 0 && !links[bone].has_logs ? bone_holder(mesh, links, NULL, logs, log_count, bone, 0, 0)
						: nearest_log(logs, log_count, bone, middle);
				}
				else
				{
					uint32_t root = card_root(parents, corner[0]);

					if (card_piece[root] < 0)
					{
						const float *sum = &card_sums[root * 4];

						vec3 middle = v3(sum[0] / sum[3], sum[1] / sum[3], sum[2] / sum[3]);
						int bone;
						int point;

						// (with the branch nearest to it: a twig's card goes
						// with its twig's branch, not with whatever log is
						// nearest)
						nearest_bone_point(mesh, links, middle, -1, 0.0f, 1.0f, &bone, &point);
						card_piece[root] = bone >= 0 ? bone_holder(mesh, links, NULL, logs, log_count, bone, point, 0)
							: nearest_log(logs, log_count, -1, middle);
					}
					piece = card_piece[root];
				}
				for (int c = 0; c < 3; c++)
				{
					uint32_t v = corner[c];
					int copy = first_copy[v];

					while (copy >= 0 && vertices[copy].piece != (uint32_t)piece)
					{
						copy = next_copy[copy];
					}
					if (copy < 0)
					{
						copy = (int)vertex_count++;
						memcpy(vertices[copy].position, mesh->vertices[v].position, sizeof(float) * 3);
						memcpy(vertices[copy].normal, mesh->vertices[v].normal, sizeof(float) * 3);
						memcpy(vertices[copy].uv, mesh->vertices[v].uv, sizeof(float) * 2);
						memcpy(vertices[copy].tangent, mesh->vertices[v].tangent, sizeof(float) * 4);
						if (mesh->plant_vertices != NULL)
						{
							memcpy(vertices[copy].plant, &mesh->plant_vertices[v], sizeof(float) * 4);
						}
						if (mesh->snow_vertices != NULL)
						{
							memcpy(vertices[copy].snow, &mesh->snow_vertices[v], sizeof(float) * 4);
						}
						vertices[copy].piece = (uint32_t)piece;
						vertices[copy].partner = WMESH_NONE;
						next_copy[copy] = first_copy[v];
						first_copy[v] = copy;
					}
					indices[written_indices++] = (uint32_t)copy;
				}
				index_counts[sort] += 3;
			}
		}
	}
	// The wood cut clean where one log meets the next (log_joint): a
	// triangle across that plane cut in two there, each side with its log
	// (else the bark goes on past the cap, ragged, by whatever triangles
	// were nearer the other log; the cap would lie inside it)
	{
		size_t wood_capacity = (size_t)index_counts[0] * 2 + 3;
		uint32_t *wood = malloc(wood_capacity * sizeof(uint32_t));
		size_t wood_count = 0;

		if (wood == NULL)
		{
			written = false;
			goto done;
		}
		for (uint32_t i = 0; i + 2 < index_counts[0]; i += 3)
		{
			uint32_t corner[3] = { indices[i], indices[i + 1], indices[i + 2] };
			int piece = (int)vertices[corner[0]].piece;
			int neighbor = -1;
			float sides[3];

			// (which of its ends it goes past, if either: the plane where
			// it meets the next log of its branch, or the one before, or
			// what it grows out of)
			for (int end = 1; end >= 0 && neighbor < 0; end--)
			{
				vec3 point;
				vec3 out;
				int other = log_joint(logs, log_parents, log_count, piece, end, &point, &out);
				bool any_out = false;

				if (other < 0)
				{
					continue;
				}
				for (int c = 0; c < 3; c++)
				{
					const float *p = vertices[corner[c]].position;

					sides[c] = dot(sub(v3(p[0], p[1], p[2]), point), out);
					any_out = any_out || sides[c] > 0.0f;
				}
				if (any_out)
				{
					neighbor = other;
				}
			}
			if (vertex_count + 12 > vertex_capacity_now || wood_count + 9 > wood_capacity)
			{
				size_t grown_vertices = vertex_capacity_now * 2;
				wmesh_vertex_t *grown = realloc(vertices, grown_vertices * sizeof(wmesh_vertex_t));
				uint32_t *grown_wood = realloc(wood, wood_capacity * 2 * sizeof(uint32_t));

				if (grown == NULL || grown_wood == NULL)
				{
					vertices = grown != NULL ? grown : vertices;
					free(grown_wood != NULL ? grown_wood : wood);
					written = false;
					goto done;
				}
				vertices = grown;
				vertex_capacity_now = grown_vertices;
				wood = grown_wood;
				wood_capacity *= 2;
			}
			if (neighbor < 0)
			{
				wood[wood_count++] = corner[0];
				wood[wood_count++] = corner[1];
				wood[wood_count++] = corner[2];
				continue;
			}
			// (all past it: the neighbor's, its corners copied for it; else
			// cut in two, each side's corners and the points where its
			// edges cross, a fan each)
			{
				uint32_t polygons[2][5];
				int sizes[2] = { 0, 0 };

				for (int c = 0; c < 3; c++)
				{
					int next = (c + 1) % 3;
					int side = sides[c] > 0.0f ? 1 : 0;
					wmesh_vertex_t copy = vertices[corner[c]];

					copy.piece = (uint32_t)(side == 1 ? neighbor : piece);
					if (side == 0)
					{
						polygons[0][sizes[0]++] = corner[c];
					}
					else
					{
						vertices[vertex_count] = copy;
						polygons[1][sizes[1]++] = (uint32_t)vertex_count++;
					}
					if ((sides[c] > 0.0f) != (sides[next] > 0.0f))
					{
						float t = sides[c] / (sides[c] - sides[next]);
						const wmesh_vertex_t *from = &vertices[corner[c]];
						const wmesh_vertex_t *to = &vertices[corner[next]];
						wmesh_vertex_t middle = *from;
						float length;

						for (int k = 0; k < 3; k++)
						{
							middle.position[k] = from->position[k] + (to->position[k] - from->position[k]) * t;
							middle.normal[k] = from->normal[k] + (to->normal[k] - from->normal[k]) * t;
						}
						for (int k = 0; k < 4; k++)
						{
							middle.tangent[k] = from->tangent[k] + (to->tangent[k] - from->tangent[k]) * t;
							middle.plant[k] = from->plant[k] + (to->plant[k] - from->plant[k]) * t;
							middle.snow[k] = from->snow[k] + (to->snow[k] - from->snow[k]) * t;
						}
						middle.uv[0] = from->uv[0] + (to->uv[0] - from->uv[0]) * t;
						middle.uv[1] = from->uv[1] + (to->uv[1] - from->uv[1]) * t;
						length = sqrtf(middle.normal[0] * middle.normal[0] + middle.normal[1] * middle.normal[1] + middle.normal[2] * middle.normal[2]);
						for (int k = 0; k < 3 && length > 1e-6f; k++)
						{
							middle.normal[k] /= length;
						}
						middle.piece = (uint32_t)piece;
						middle.partner = WMESH_NONE;
						vertices[vertex_count] = middle;
						polygons[0][sizes[0]++] = (uint32_t)vertex_count++;
						middle.piece = (uint32_t)neighbor;
						vertices[vertex_count] = middle;
						polygons[1][sizes[1]++] = (uint32_t)vertex_count++;
					}
				}
				for (int side = 0; side < 2; side++)
				{
					for (int k = 1; k + 1 < sizes[side]; k++)
					{
						wood[wood_count++] = polygons[side][0];
						wood[wood_count++] = polygons[side][k];
						wood[wood_count++] = polygons[side][k + 1];
					}
				}
			}
		}
		// (the foliage's after the wood's again)
		{
			uint32_t *joined = malloc((wood_count + index_counts[1] + 1) * sizeof(uint32_t));

			if (joined == NULL)
			{
				free(wood);
				written = false;
				goto done;
			}
			memcpy(joined, wood, wood_count * sizeof(uint32_t));
			memcpy(joined + wood_count, indices + index_counts[0], index_counts[1] * sizeof(uint32_t));
			free(wood);
			free(indices);
			indices = joined;
			index_counts[0] = (uint32_t)wood_count;
			written_indices = wood_count + index_counts[1];
		}
	}
	// A cap on each end of each log where it can part from another, so a
	// log that comes away is not hollow: drawn only once the two logs are
	// apart (it would show through the bark where a branch bends). Cut
	// clean across, as a saw cuts: its rim the bark's own round that end
	// (the farthest of the log's branch's bark from its axis there, each
	// way round), its picture the end grain (NAME_end.png), a material of
	// its own
	{
		size_t cap_vertices = (size_t)log_count * 2 * (CAP_SIDES + 1);
		wmesh_vertex_t *grown = realloc(vertices, (vertex_count + cap_vertices) * sizeof(wmesh_vertex_t));

		cap_indices = malloc(((size_t)log_count * 2 * CAP_SIDES * 3 + 1) * sizeof(uint32_t));
		if (grown == NULL || cap_indices == NULL)
		{
			vertices = grown != NULL ? grown : vertices;
			written = false;
			goto done;
		}
		vertices = grown;
		for (int l = 0; l < log_count; l++)
		{
			const wreck_log_t *log = &logs[l];

			for (int end = 0; end < 2; end++)
			{
				// (the log on the other side of this end and the plane where
				// they meet: log_joint; none: no cap, nothing parts there)
				vec3 middle;
				vec3 out;
				int partner = log_joint(logs, log_parents, log_count, l, end, &middle, &out);
				vec3 axis = out;
				vec3 side = perpendicular(axis);
				vec3 other = cross(axis, side);
				float log_radius = end == 0 ? log->radius_start : log->radius_end;
				float reach = fmaxf(3.0f * fmaxf(log->radius_start, log->radius_end), 0.15f);
				float rim[CAP_SIDES];
				float widest = 0.0f;
				uint32_t first = (uint32_t)vertex_count;

				if (partner < 0)
				{
					continue;
				}
				// The rim: where the bark of the log's branch crosses the cut
				// (its triangles' edges through the plane), each way round
				// the farthest from the axis (a branch's bark is a tube
				// round it; the trunk's foot flares)
				for (int k = 0; k < CAP_SIDES; k++)
				{
					rim[k] = 0.0f;
				}
				for (int list = 0; list < 2; list++)
				{
					for (size_t i = 0; i + 2 < list_counts[0][list]; i += 3)
					{
						const uint32_t *corner = &lists[0][list][i];

						if (vertex_bone[corner[0]] != log->bone)
						{
							continue;
						}
						for (int e = 0; e < 3; e++)
						{
							const float *p = mesh->vertices[corner[e]].position;
							const float *q = mesh->vertices[corner[(e + 1) % 3]].position;
							vec3 from = sub(v3(p[0], p[1], p[2]), middle);
							vec3 to = sub(v3(q[0], q[1], q[2]), middle);
							float from_along = dot(from, axis);
							float to_along = dot(to, axis);
							vec3 across;
							float distance;
							float angle;
							int k;

							if ((from_along <= 0.0f) == (to_along <= 0.0f))
							{
								continue;
							}
							across = add(from, scale(sub(to, from), from_along / (from_along - to_along)));
							across = sub(across, scale(axis, dot(across, axis)));
							distance = sqrtf(dot(across, across));
							// (the same branch crossing the plane again far off,
							// bending back: not this end's)
							if (distance > reach)
							{
								continue;
							}
							angle = atan2f(dot(across, other), dot(across, side));
							k = (int)floorf((angle + PI_F) / (2.0f * PI_F) * (float)CAP_SIDES);
							k = k < 0 ? 0 : (k >= CAP_SIDES ? CAP_SIDES - 1 : k);
							rim[k] = fmaxf(rim[k], distance);
						}
					}
				}
				// (those no bark fell in: from the nearest either side; none
				// at all: the log's own)
				for (int k = 0; k < CAP_SIDES; k++)
				{
					widest = fmaxf(widest, rim[k]);
				}
				for (int k = 0; k < CAP_SIDES; k++)
				{
					if (widest <= 0.0f)
					{
						rim[k] = log_radius;
						continue;
					}
					for (int step = 1; rim[k] <= 0.0f && step < CAP_SIDES; step++)
					{
						float before = rim[(k - step + CAP_SIDES) % CAP_SIDES];
						float after = rim[(k + step) % CAP_SIDES];

						rim[k] = before > 0.0f && after > 0.0f ? 0.5f * (before + after) : fmaxf(before, after);
					}
				}
				for (int k = 0; k < CAP_SIDES; k++)
				{
					widest = fmaxf(widest, rim[k]);
				}
				for (int k = 0; k <= CAP_SIDES; k++)
				{
					wmesh_vertex_t *vertex = &vertices[vertex_count++];
					vec3 place = middle;
					float u = 0.5f;
					float v = 0.5f;

					if (k > 0)
					{
						// (a bin's middle; a hair past the bark, so no gap
						// shows round it)
						float angle = -PI_F + 2.0f * PI_F * ((float)(k - 1) + 0.5f) / (float)CAP_SIDES;
						float radius = rim[k - 1] * 1.01f;

						place = add(middle, add(scale(side, radius * cosf(angle)), scale(other, radius * sinf(angle))));
						// (the picture's rim, its bark, on the cap's widest)
						u += END_GRAIN_RIM * cosf(angle) * radius / (widest * 1.01f);
						v += END_GRAIN_RIM * sinf(angle) * radius / (widest * 1.01f);
					}
					vertex->position[0] = place.x;
					vertex->position[1] = place.y;
					vertex->position[2] = place.z;
					vertex->normal[0] = out.x;
					vertex->normal[1] = out.y;
					vertex->normal[2] = out.z;
					vertex->uv[0] = u;
					vertex->uv[1] = v;
					vertex->tangent[0] = side.x;
					vertex->tangent[1] = side.y;
					vertex->tangent[2] = side.z;
					vertex->tangent[3] = 1.0f;
					memset(vertex->plant, 0, sizeof(vertex->plant));
					vertex->plant[1] = mesh->height > 0.0f ? fminf(fmaxf((place.y - mesh->minimum[1]) / mesh->height, 0.0f), 1.0f) : 0.0f;
					vertex->plant[3] = 1.0f;
					memset(vertex->snow, 0, sizeof(vertex->snow));
					vertex->piece = (uint32_t)l;
					vertex->partner = (uint32_t)partner;
				}
				for (int k = 0; k < CAP_SIDES; k++)
				{
					uint32_t a = first + 1 + (uint32_t)k;
					uint32_t b = first + 1 + (uint32_t)((k + 1) % CAP_SIDES);

					// (counterclockwise seen from outside: round its normal)
					cap_indices[cap_count++] = first;
					cap_indices[cap_count++] = a;
					cap_indices[cap_count++] = b;
				}
			}
		}
	}
	// The end grain's picture
	if (written && !write_end_grain(end_path, recipe->seed))
	{
		plant_error("Cannot write '%s'\n", end_path);
		written = false;
	}
	// The pictures: the bark as it is, the atlas at half its size
	{
		size_t size = 0;
		uint8_t *bytes = read_file(recipe->bark[0], &size);
		FILE *bark_file = bytes != NULL ? fopen(bark_path, "wb") : NULL;

		if (bark_file == NULL || fwrite(bytes, 1, size, bark_file) != size)
		{
			plant_error("Cannot copy the bark '%s' to '%s'\n", recipe->bark[0], bark_path);
			written = false;
		}
		if (bark_file != NULL)
		{
			fclose(bark_file);
		}
		free(bytes);
	}
	if (written && atlas != NULL)
	{
		uint8_t *half = half_atlas(plant_atlas_pixels(atlas), plant_atlas_size(atlas));
		FILE *picture = half != NULL ? fopen(foliage_path, "wb") : NULL;
		bool picture_written = picture != NULL && stbi_write_png_to_func(write_to_file, picture, plant_atlas_size(atlas) / 2,
			plant_atlas_size(atlas) / 2, 4, half, plant_atlas_size(atlas) / 2 * 4) != 0;

		if (picture != NULL)
		{
			fclose(picture);
		}
		if (!picture_written)
		{
			plant_error("Cannot write '%s'\n", foliage_path);
			written = false;
		}
		free(half);
	}
	file = written ? fopen(mesh_path, "wb") : NULL;
	if (file == NULL)
	{
		if (written)
		{
			plant_error("Cannot write '%s'\n", mesh_path);
		}
		written = false;
		goto done;
	}
	memset(names, 0, sizeof(names));
	snprintf(names[0], WMESH_PICTURE_NAME, "%s", file_name(bark_path));
	snprintf(names[1], WMESH_PICTURE_NAME, "%s", file_name(foliage_path));
	snprintf(names[2], WMESH_PICTURE_NAME, "%s", file_name(end_path));
	index_counts[2] = (uint32_t)cap_count;
	header[0] = 4;
	header[1] = (uint32_t)vertex_count;
	header[2] = 3;
	written = fwrite("WMSH", 1, 4, file) == 4 && fwrite(header, sizeof(uint32_t), 3, file) == 3;
	for (int m = 0; m < 3 && written; m++)
	{
		written = fwrite(&index_counts[m], sizeof(uint32_t), 1, file) == 1 && fwrite(names[m], 1, WMESH_PICTURE_NAME, file) == WMESH_PICTURE_NAME;
	}
	written = written && fwrite(vertices, sizeof(wmesh_vertex_t), vertex_count, file) == vertex_count
		&& fwrite(indices, sizeof(uint32_t), written_indices, file) == written_indices
		&& fwrite(cap_indices, sizeof(uint32_t), cap_count, file) == cap_count;
	fclose(file);
	if (!written)
	{
		plant_error("Cannot write '%s'\n", mesh_path);
		goto done;
	}
	printf("Wrote %s: %zu vertices, %u wood, %u foliage and %u end triangles (and its pictures)\n", mesh_path, vertex_count,
		index_counts[0] / 3, index_counts[1] / 3, index_counts[2] / 3);
done:
	free(cap_indices);
	free(links);
	free(vertices);
	free(indices);
	free(vertex_bone);
	free(parents);
	free(card_piece);
	free(card_sums);
	free(first_copy);
	free(next_copy);
	return written;
}

bool plant_write_wreck(const char *path, const plant_mesh_t *mesh, const plant_recipe_t *recipe, const plant_atlas_t *atlas,
	float thinnest_radius, float segment_meters)
{
	static wreck_log_t logs[WRECK_PIECES_MAX_WRITTEN];
	static int log_parents[WRECK_PIECES_MAX_WRITTEN];
	static int bone_first_log[1 << 16];
	int log_count = 0;
	int link_count = 0;
	int leaf_count = 0;
	bool full = false;
	size_t bones = mesh->bone_count < (size_t)(1 << 16) ? mesh->bone_count : (size_t)(1 << 16);
	FILE *file;

	// The logs: each branch thick enough cut along its points, about
	// segment_meters a log (shorter where it is thin), up to where it gets
	// thinner than thinnest_radius
	for (size_t b = 0; b < bones && !full; b++)
	{
		const plant_bone_t *bone = &mesh->bones[b];
		int start = 0;
		float length = 0.0f;

		bone_first_log[b] = -1;
		if (bone->count < 2 || bone->radii[0] < thinnest_radius)
		{
			continue;
		}
		for (int i = 1; i < bone->count; i++)
		{
			float target = fminf(segment_meters, fmaxf(0.4f, 30.0f * bone->radii[start]));
			// (the trunk's foot, up to where it would be felled, in short
			// logs: a cut there takes out a short one, and the tree tips
			// over instead of dropping metres onto the ground first)
			if (bone->trunk && bone->points[start][1] < FELLING_METERS)
			{
				target = fminf(target, 0.6f);
			}
			bool thin_after = i + 1 >= bone->count || bone->radii[i] < thinnest_radius;
			vec3 step = sub(bone_point(bone, i), bone_point(bone, i - 1));

			length += sqrtf(dot(step, step));
			if (length < target && !thin_after)
			{
				continue;
			}
			if (length >= 0.05f)
			{
				wreck_log_t *log;

				if (log_count == WRECK_PIECES_MAX_WRITTEN)
				{
					full = true;
					break;
				}
				log = &logs[log_count];
				log->start = bone_point(bone, start);
				log->end = bone_point(bone, i);
				log->radius_start = bone->radii[start];
				log->radius_end = fmaxf(bone->radii[i], 0.002f);
				log->bone = (int)b;
				if (bone_first_log[b] < 0)
				{
					bone_first_log[b] = log_count;
				}
				log_count++;
			}
			start = i;
			length = 0.0f;
			if (bone->radii[i] < thinnest_radius)
			{
				break;
			}
		}
	}
	if (log_count == 0)
	{
		plant_error("No wood as thick as %.3f m to write\n", (double)thinnest_radius);
		return false;
	}
	if (full)
	{
		fprintf(stderr, "More than %d logs: the thinner branches left out (a bigger --wreck-thinnest or --wreck-segment)\n",
			WRECK_PIECES_MAX_WRITTEN);
	}
	for (int l = 0; l < log_count; l++)
	{
		logs[l].joint_start = logs[l].start;
		logs[l].joint_end = logs[l].end;
	}
	// Each log a little shorter at an end it shares with the next of its
	// branch (a quarter of its radius, at most a tenth of its length): where
	// the branch bends, two logs' ends would be in one place, and pushed
	// apart hard once the link between them breaks. (The mesh is the same:
	// only the wood under it)
	for (int l = 0; l + 1 < log_count; l++)
	{
		if (logs[l + 1].bone == logs[l].bone)
		{
			vec3 axis = sub(logs[l].end, logs[l].start);
			vec3 next_axis = sub(logs[l + 1].end, logs[l + 1].start);
			float length = sqrtf(dot(axis, axis));
			float next_length = sqrtf(dot(next_axis, next_axis));
			float cut = fminf(0.25f * logs[l].radius_end, 0.1f * length);
			float next_cut = fminf(0.25f * logs[l + 1].radius_start, 0.1f * next_length);

			logs[l].end = sub(logs[l].end, scale(axis, cut / length));
			logs[l + 1].start = add(logs[l + 1].start, scale(next_axis, next_cut / next_length));
		}
	}
	// A branch's first log starts where it comes out of the one it grows
	// from, not inside it at the axis: two pieces in one place push each
	// other apart hard once a link between them breaks
	for (int l = 0; l < log_count; l++)
	{
		wreck_log_t *log = &logs[l];
		int parent;

		if ((l > 0 && logs[l - 1].bone == log->bone) || (log->start.y < 0.25f && mesh->bones[log->bone].trunk))
		{
			log_parents[l] = -1;
			continue;
		}
		parent = parent_log(logs, log_count, l);
		log_parents[l] = parent;
		if (parent < 0)
		{
			continue;
		}
		for (float t = 0.0f; t <= 0.8f; t += 0.02f)
		{
			vec3 point = add(scale(log->start, 1.0f - t), scale(log->end, t));
			float parent_radius;
			float apart = distance_to_log(&logs[parent], point, &parent_radius);

			if (apart >= parent_radius * 1.02f || t > 0.79f)
			{
				log->radius_start = log->radius_start * (1.0f - t) + log->radius_end * t;
				log->start = point;
				log->joint_start = point;
				break;
			}
		}
	}
	file = fopen(path, "w");
	if (file == NULL)
	{
		plant_error("Cannot write '%s'\n", path);
		return false;
	}
	fprintf(file, "; A plant's wood as a wreck (tools/potop_plant --wreck): its branches thicker than %.3f m\n"
		"; in tapering logs, one wood along each (fiber), each grown from a thicker one (knot), rooted in\n"
		"; the ground (fiber); its foliage as leaves held by the logs. The origin: the plant's foot\n\n[pieces]\n",
		(double)thinnest_radius);
	for (int l = 0; l < log_count; l++)
	{
		const wreck_log_t *log = &logs[l];
		vec3 axis = sub(log->end, log->start);
		float length = sqrtf(dot(axis, axis));
		vec3 middle = scale(add(log->start, log->end), 0.5f);
		float turn[4];

		turn_x_to(scale(axis, 1.0f / length), turn);
		fprintf(file, "log = wood, %.4f %.4f %.4f, %.5f %.5f %.5f %.5f, %.4f %.4f %.4f\n", (double)middle.x, (double)middle.y, (double)middle.z,
			(double)turn[0], (double)turn[1], (double)turn[2], (double)turn[3], (double)log->radius_start, (double)log->radius_end,
			(double)(0.5f * length));
	}
	fprintf(file, "\n[links]\n");
	for (int l = 0; l < log_count; l++)
	{
		const wreck_log_t *log = &logs[l];

		if (l > 0 && logs[l - 1].bone == log->bone)
		{
			// One wood along the branch
			vec3 joint = scale(add(log->start, logs[l - 1].end), 0.5f);

			fprintf(file, "link = %d, %d, fiber, %.4f %.4f %.4f\n", l - 1, l, (double)joint.x, (double)joint.y, (double)joint.z);
			link_count++;
			continue;
		}
		// A branch's foot: on the ground, rooted; else grown out of the
		// nearest log of another branch about as thick or thicker
		{
			int parent = log_parents[l];

			if (parent >= 0)
			{
				fprintf(file, "link = %d, %d, knot, %.4f %.4f %.4f\n", parent, l, (double)log->start.x, (double)log->start.y, (double)log->start.z);
			}
			else
			{
				fprintf(file, "link = %d, -1, fiber, %.4f %.4f %.4f\n", l, (double)log->start.x, (double)log->start.y, (double)log->start.z);
			}
			link_count++;
		}
	}
	// The foliage: a leaf for every so many of its triangles, at its middle,
	// as big as about a quarter of its longest side, held by the nearest log
	{
		size_t triangles = mesh->index_count[MATERIAL_FOLIAGE] / 3;
		size_t stride = triangles / WRECK_LEAVES_MAX_WRITTEN + 1;

		if (triangles > 0)
		{
			fprintf(file, "\n[leaves]\n");
		}
		for (size_t t = 0; t < triangles; t += stride)
		{
			const uint32_t *corner = &mesh->indices[MATERIAL_FOLIAGE][t * 3];
			vec3 points[3];
			vec3 middle = v3(0.0f, 0.0f, 0.0f);
			float longest = 0.0f;
			float nearest = 1e30f;
			int holder = 0;
			uint32_t hash = (uint32_t)t * 2654435761u;
			float shade = 0.8f + 0.4f * (float)(hash >> 24) / 255.0f;

			for (int k = 0; k < 3; k++)
			{
				const float *position = mesh->vertices[corner[k]].position;

				points[k] = v3(position[0], position[1], position[2]);
				middle = add(middle, scale(points[k], 1.0f / 3.0f));
			}
			for (int k = 0; k < 3; k++)
			{
				vec3 side = sub(points[(k + 1) % 3], points[k]);

				longest = fmaxf(longest, sqrtf(dot(side, side)));
			}
			for (int l = 0; l < log_count; l++)
			{
				float apart = distance_to_log(&logs[l], middle, NULL);

				if (apart < nearest)
				{
					nearest = apart;
					holder = l;
				}
			}
			fprintf(file, "leaf = %d, %.4f %.4f %.4f, %.3f, %02x%02x%02x\n", holder, (double)middle.x, (double)middle.y, (double)middle.z,
				(double)fminf(fmaxf(0.25f * longest, 0.04f), 0.25f), (unsigned int)fminf(0x5a * shade, 255.0f),
				(unsigned int)fminf(0x84 * shade, 255.0f), (unsigned int)fminf(0x38 * shade, 255.0f));
			leaf_count++;
		}
	}
	fclose(file);
	printf("Wrote %s: %d logs, %d links, %d leaves\n", path, log_count, link_count, leaf_count);
	return write_wmesh(path, mesh, recipe, atlas, logs, log_parents, log_count);
}
