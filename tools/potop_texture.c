// potop_texture: makes the ground's textures (data/materials.ini) from
// nothing: a color, its normal map and its height, tiling by construction
// (every noise in it repeats over the picture), at any size. A desktop tool:
// it is not part of the game and never ships with it.
//
//   potop_texture [options] KIND NAME
//
// writes data/textures/NAME.png, NAME_normal.png (green up the picture,
// OpenGL's) and NAME_height.png. Kinds:
//   sand    wind ripples (two sets of them crossing, their crests winding,
//           breaking off, fading out in patches), grains of several minerals
//           (most of them quartz and feldspar, a few dark heavy ones gathered
//           in the troughs), coarser grains, bits of shell
//   clay    dry clay cracked into plates (big cracks and finer ones inside
//           them, the plates' edges curling up), its crust's fine grit, a
//           few grains and pebbles on it
//   rock    a weathered stone face: broken into facets and blocks along
//           fractures, chipped, its minerals speckled, stained in streaks,
//           dark in its cracks (a cliff's, the bare rock's)
//   dirt    bare earth: crumbs and clods, small stones, bits of dead plants
//   red_earth  dirt's, red brown: the US Southwest's red soil, between the
//           desert and the woods
//   mud     clay soaked (materials.ini's wet_texture for clay): smooth, its
//           cracks closed where the clay of the same seed has them, ripple
//           marks, drops' pits, puddles
//   grass   grass from above: blades in tufts, leaning together in patches,
//           dead ones under the living, soil and thatch between
//   stone   granite's massive stone without lichen: a rock's up close
//   basalt_face  a rock's (the props', triplanar; 4 m): basalt columns' face,
//           weathered gray-buff, fine grained, gas bubbles' pits,
//           olivine specks, rust (and NAME_height.png, NAME_arm.png)
//   sandstone_face  a rock's (the props', triplanar; 4 m): arches', hoodoos'
//           sandstone, red to orange, bleached patches, desert varnish
//           streaks, no beds, gentle relief (and NAME_height.png, NAME_arm.png)
//   granite_face  a rock's (the props', triplanar; 8 m): massive granite, no
//           joints (the rock's own shape has them): its crystals, broad
//           tones, the weather's runs down it, flakes off its skin, short
//           fine cracks (and NAME_height.png, NAME_arm.png)
//           (materials.ini: under a macro_texture of beds)
//   relief  a rock face's big shapes (96 m: gullies, buttresses, ribs), only
//           its normals and height: materials.ini's relief
//   needles a conifer's litter: needles layer on layer (the old gray, the
//           new rust), a cone here and there, humus between
//   leaves  a broadleaved wood's: beech, oak, maple, linden and hornbeam
//           leaves, the rotten ones dark under last year's, twigs, acorns,
//           humus between
//   trampled  earth pressed flat round houses and along paths, dead grass
//           pressed into it
//   earth   a meadow's bare earth: clods and crumbs, pale dust and damp
//           hollows, broken stones as those that lie about on it (up to seven
//           centimeters: bigger ones are the engine's scatter_stones)
//   turf    the same earth (the same seed: the same places) under tall grass:
//           short blades trodden and lying every way, living and dead, moss
//   arid    a dry land's red earth: sandy, crusted and cracked in places,
//           broken sandstone and basalt lying loose on it
//   road_dirt  a cart road's earth: beaten hard and fine, dust over it, grit
//           and small stones pressed in flush; no big patches, no direction
//           (the ruts and the worn spots are the terrain's shader's)
//   pebbles the scattered stones' own (30 cm, 256 pixels): NAME_granite,
//           NAME_limestone, NAME_sandstone, NAME_basalt, NAME_schist and
//           NAME_mossy, grain, pits and bands alone; pebble_granite and so
//           on: one of them
//   snow    soft drifts, wind crust, and NAME_mask.png: where it settles
//           first (patches, then all of it)
//   drystone  a dry stone wall's face (a wooden church's footing): field
//           stones of every size, no courses, river stones and limestone,
//           lichen, earth in the joints; NAME_height.png (its relief, for the
//           house generator to push its footing out by) and NAME_arm.png
//   coursed a coursed stone wall: limestone roughly squared, in courses,
//           thin ones two to a course here and there, hammered faces,
//           pitched edges, lime mortar (and NAME_height.png, NAME_arm.png)
//   weatherboard  old boards across the picture, each one's waney lower
//           edge over the next: the grain round its knots, checks, hand
//           made nails and their rust, lichen along the edges, mold (and
//           NAME_height.png, NAME_arm.png; --color: the wood's)
//   timber  one face of old wood (a beam's, a log's): fibers along it,
//           lighter and darker bands, knots, long checks, a worm's holes
//           (and NAME_height.png, NAME_arm.png; --color: the wood's)
//   planks  an old floor's planks down the picture: several widths, butt
//           joints, gaps with dirt in them, weathered gray wood full of
//           checks, square forged nails (and NAME_height.png, NAME_arm.png)
//   old_timber  a beam's face weathered for a lifetime: gray, its
//           hard wood standing up in fine ridges, drying cracks along the
//           grain, silver and brown by turns (--splinters)
//   bark_cypress  a bald cypress's bark, wrapping round a trunk (across
//           the picture round it, down it up the trunk): long thin strips
//           torn at their edges and ends, shingled over one another, ocher
//           and red brown splinters in the grooves between, gray faces
//           flaking in sheets, some pale, the inner bark's salmon red where
//           a piece came off, a little moss (--moss) (and NAME_height.png,
//           NAME_arm.png)
//   bark_plane  a plane tree's bark (Platanus): a patchwork of smooth young
//           bark, olive gray, blue white, cream, orange where a plate has
//           just fallen, thin mauve brown sheets on it and gray to nearly
//           black flaking scales on those; moss and lichen (--moss)
//   terracotta  fired clay, a roof tile's own (each tile cuts its piece
//           out of it): the kiln's red, patches burnt darker or fired pale,
//           the sand's grain, pinholes, a faint white bloom of lime and soot
//           in the low places (and NAME_height.png, NAME_arm.png)
//   slate   a riven roof slate's face (each slate cuts its piece out of
//           it): flat but for shallow steps where a layer broke off, their
//           edges paler, a faint grain, blue gray going green or purple in
//           patches, weathered duller, rusty pyrite specks, pale lichen
//           (--moss) (and NAME_height.png, NAME_arm.png)
//   bark_pine  a pine's bark, wrapping round a trunk: plates like islands
//           up it, mauve gray, flaked to the orange and rust under it,
//           their rims in thin layers; wide crumbly olive gray furrows
//   bark_spruce  a Norway spruce's bark: thin rounded scales, many deep,
//           gray brown, red brown where some fell, a little lichen
//   bark_willow  a willow's bark, wrapping round a trunk (1.5 m): thick rough
//           ridges crossing one another, gray brown and olive, orange brown
//           fibers between them (and NAME_height.png, NAME_arm.png)
//   bark_cherry  a cherry's bark, wrapping round a trunk (1 m): red brown,
//           drawn out across it, long tan lenticels across, skin curling off
//           in bands, broken olive gray patches up it (and NAME_height.png,
//           NAME_arm.png)
//   bark_thuja  a thuja's bark, wrapping round a trunk (1 m): long flat
//           strips up it, gray, mauve and olive, thin red brown furrows
//           between them running into one another; pink where a sheet came
//           off (and NAME_height.png, NAME_arm.png)
//   bark_dead  a dead broadleaf's bark (a stump's, a fallen log's),
//           wrapping round a trunk: thick ridges up it parted by deep dark
//           furrows, small flakes on them, weathered brown, fallen off in
//           long patches to the bare wood (its fibers up it, split), moss
//           in the furrows and over the wet patches, pale lichen (--moss:
//           how much moss) (and NAME_height.png, NAME_arm.png)
//   rotten_wood  wood gone to brown rot (a broken stump's splinters, its
//           hollow): its fibers up the picture, split along them, broken
//           across into little blocks (the rot's cubes), each its own brown,
//           their edges dried paler, dark in the cracks, threads of white
//           fungus here and there, moss in patches (--moss) (and
//           NAME_height.png, NAME_arm.png)
//   batten  board and batten: wide hewn boards down the picture (the
//           adze's scoops across them), battens nailed over some joints,
//           round headed nails; old dark wood (--boards: a board's width)
//   plaster, plaster_salmon, plaster_sage, plaster_ochre, plaster_blue,
//   plaster_cream, plaster_pink  a house's plastered wall, limewashed: each
//           color its own wall, with its own cracks, stains, trowel marks and
//           flakes gone (2.6 m; as the houses take them: --house
//           plaster_pink house_plaster_pink)
//   roof_shingle_dark  a roof of old split shingles, near black: rows of
//           them, each row's ends over the next, splits, broken ends, lichen
//           (3.5 m; --house roof_shingle_dark house_roof_shingle_dark)
//   roof_shingle  the same of big shingles, silver gray and amber, their
//           thick ends split and torn (1.95 m)
//   clay_daub  clay and straw smeared by hand over woven rods: the fingers'
//           sweeps, dry cracks, straw, the last of a limewash, holes down
//           to the rods (2 m; --house clay_daub clay_daub)
//   hewn_log_dark  a hewn log's face, the grain across the picture: the ax's
//           long scoops, dark, their crests rubbed gray (2.7 m; --house
//           hewn_log_dark hewn_log_dark)
//   forged_iron  iron drawn out under the hammer: its dents, the black
//           scale split along the bar, rust, gray where the scale is off
//           (0.5 m; --house forged_iron forged_iron)
//   carved_oak  a worked oak board's face, the grain up the picture: rings,
//           pores in dark dashes along them, knots, drying checks (0.6 m;
//           --house carved_oak carved_oak)
//   log_bark  a log peeled in haste, lying across the picture: spruce bark
//           left on it in long strips, its brown bast round them, the wood
//           weathered (1.5 m; --house log_bark house_log_bark)
//   earth_floor  a house's floor of beaten earth: trodden smooth and dusty in
//           places, fine crumbs and a few small stones between, the broom's
//           and the boots' faint sweeps (2 m; --house earth_floor smithy_floor)
//   board_wall  a barn's upright boards gone gray, a dark gap between each two,
//           two rows of nails, their rust running up the picture (a wall has
//           it upside down) (1.2 m; --house board_wall house_board_wall)
//   ceiling_boards  a ceiling's sawn boards, close together, brown and gray
//           ones mixed: the saw's arcs across them, butt joints, small round
//           nails (2 m; --house ceiling_boards board_ceiling)
//   lauze   a roof of split stone slabs, rows of them down the picture, each
//           row over the next one's heads: their broken edges, steps and
//           creases in their faces (3.5 m; --house lauze house_roof_lauze)
//   field_stone  one worn field stone's face: fine grained, dented, hairline
//           cracks, pits, lichen's rosettes (--moss: how many) (0.8 m;
//           --house field_stone field_stone)
//   rusty_iron  iron left out in the rain: crusts of rust, orange to dark
//           brown, blistered and flaking, the last of the dark iron between
//           (0.5 m; --house rusty_iron rusty_iron)
//   sailcloth  a mill sail's old canvas: woven thread by thread, lengths of it
//           sewn together, patched, stained, worn, thin in places (1.68 m;
//           --house sailcloth mill_sail_canvas)
//   hay     a heap of hay and straw: stalks lying every way over one another,
//           their joints, thin curled grass between, an ear here and there
//           (1.4 m; --house hay hay)
//   hay_locks  the same stalks raked down in locks, cut out by the picture's
//           alpha: a haystack's outside (tools/potop_prop, kind haystack), a
//           row of thick ones over a row of thin (1 m; --house hay_locks hay_locks)
//   dung    a dung heap: clods pressed one on another, chopped straw and
//           fibers matted in between, the wet ones darker and glossier
//           (1.3 m; --house dung dung)
//   corn    a crib's corn: husked ears heaped every way, their kernels in
//           rows, stalks, silk (2.2 m; --house corn tile_corn)
//   granite_stone  granite in the hand: a split block's crystals (1 m;
//           --house granite_stone granite)
//   slate_roof  a whole roof of slates in courses, riven, their corners
//           broken away in shells (2 m; --house slate_roof house_roof_slate)
//   smithy  a forge's old chimney: field stones and thin bricks built in
//           round them, a rough crust, smoke (2.5 m; --house smithy
//           smithy_chimney)
//
// Options:
//   --data DIR         the game's data directory (data)
//   --size N           pixels per side (2048)
//   --house            named and put as the houses' recipes want them:
//                      DIR/props/textures/NAME_color.png, _normal, _arm
//   --meters M         how much ground the picture covers (materials.ini's
//                      tiling_meters should say the same; sand 2, clay 3,
//                      rock 4, dirt 2)
//   --seed N           which one (1)
//   --color R,G,B      its color on the whole (sRGB 0..1; each kind its own)
//   --grain MM         sand: its grains' size (millimeters; 1)
//   --ripples M        sand: the ripples' spacing (meters; 0.11; 0: none)
//   --ripple-height M  sand: their height (meters; 0.008)
//   --plates M         clay: the big plates' size (meters; 0.35)
//   --boards M         weatherboard: what shows of each board (meters; 0.2);
//                      planks: a plank's width (meters; 0.33); batten: a
//                      board's, joint to joint (meters; 0.24)
//   --splinters A      old_timber: how much is lifted beside its cracks (0..1; 0.5)
//   --soot A           smithy: how much soot (0..1; 1)
//   --stones A         smithy: the share of field stones among the bricks
//                      (0..1; 0.48)
//   --smear A          smithy: how much mortar is smeared over the faces
//                      (0..1; 1)
//   --moss A           rock, granite: how much moss or lichen; weatherboard:
//                      how much lichen (0..1; each kind its own)
//   --baked-light A    how much of the light is baked into the color, as a
//                      photograph has it (0..1; 0.4: the game lights the
//                      normals as well)

// (M_PI: POSIX)
#define _DEFAULT_SOURCE
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image_write.h"

#define PI_F 3.14159265358979f

typedef struct
{
	int size;
	float meters;
	bool meters_given;
	uint32_t seed;
	float color[3];
	bool color_given;
	float grain_millimeters;
	float ripple_spacing;
	float ripple_height;
	float plate_meters;
	float board_meters;                // weatherboard: what shows of each board; planks: a plank's width (meters; 0: the kind's)
	float baked_light;                 // how much of the light is in the color (0..1)
	float moss;                        // rock, granite: how much moss or lichen (0..1; below 0: the kind's)
	float puddles;                     // wet_*: the share of it under standing water (0..1)
	float splinters;                   // old_timber: how much is lifted beside its cracks (0..1; below 0: the kind's)
	float soot;                        // smithy: how much soot (0..1; below 0: the kind's)
	float stones;                      // smithy: the share of field stones among the bricks (0..1; below 0: the kind's)
	float smear;                       // smithy: how much mortar is smeared over the faces (0..1; below 0: the kind's)
	bool write_height;                 // NAME_height.png as well (a relief's always)
} texture_settings_t;

// What a texture is made in: its height (meters) and its color (sRGB 0..1)
// at each pixel
typedef struct
{
	int size;
	float meters;
	float *height;
	float *color;
	float *roughness;                  // 0 a mirror .. 1 matte
	float *mask;                       // an overlay's (snow): in what order it shows (NAME_mask.png; NULL: none)
	float *metal;                      // how much bare metal it is, 0..1 (the _arm's blue; NULL: none of it)
	float *alpha;                      // what of it is there, 0..1 (the color's fourth channel; NULL: all of it, three channels)
} field_t;

// ---------------------------------------------------------------------------
// Hashes and noise that repeat over the picture (u, v 0..1 across it)

static uint32_t hash_u32(uint32_t value)
{
	value ^= value >> 16;
	value *= 0x7feb352du;
	value ^= value >> 15;
	value *= 0x846ca68bu;
	value ^= value >> 16;
	return value;
}

static uint32_t hash_cell(int x, int y, uint32_t seed)
{
	return hash_u32((uint32_t)x * 0x9E3779B1u ^ hash_u32((uint32_t)y * 0x85EBCA77u ^ seed));
}

static float hash_unit(int x, int y, uint32_t seed)
{
	return (float)(hash_cell(x, y, seed) & 0xFFFFFFu) / 16777215.0f;
}

static int wrap_index(int value, int period)
{
	return ((value % period) + period) % period;
}

static float fade_curve(float t)
{
	return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static float clamp_unit(float value)
{
	return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

static float smooth_step(float edge0, float edge1, float value)
{
	float t = clamp_unit((value - edge0) / (edge1 - edge0));

	return t * t * (3.0f - 2.0f * t);
}

static float mix_float(float a, float b, float t)
{
	return a + (b - a) * t;
}

// Gradient noise at a point in cells, repeating every period cells: about
// -1..1
static float cell_noise(float px, float py, int period, uint32_t seed)
{
	int ix = (int)floorf(px);
	int iy = (int)floorf(py);
	float fx = px - (float)ix;
	float fy = py - (float)iy;
	float dots[4];

	for (int k = 0; k < 4; k++)
	{
		int cx = ix + (k & 1);
		int cy = iy + (k >> 1);
		float angle = hash_unit(wrap_index(cx, period), wrap_index(cy, period), seed) * 2.0f * PI_F;

		dots[k] = cosf(angle) * (fx - (float)(k & 1)) + sinf(angle) * (fy - (float)(k >> 1));
	}
	{
		float u = fade_curve(fx);
		float v = fade_curve(fy);
		float top = dots[0] + (dots[1] - dots[0]) * u;
		float bottom = dots[2] + (dots[3] - dots[2]) * u;

		return (top + (bottom - top) * v) * 1.4f;
	}
}

// The same on the picture, period cells across it; every other octave on a
// lattice turned 45 degrees (still repeating over the picture: u + v and
// v - u move by whole periods when u or v does), so no octave lines up with
// the picture's axes and no grid shows
static float tiling_noise(float u, float v, int period, int turned, uint32_t seed)
{
	if (turned)
	{
		return cell_noise((u + v) * (float)period, (v - u) * (float)period, period, seed);
	}
	return cell_noise(u * (float)period, v * (float)period, period, seed);
}

// Octaves from period cells up, each twice as fine: about -1..1
static float tiling_fractal(float u, float v, int period, int octaves, float falloff, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 1.0f;
	float total = 0.0f;

	for (int o = 0; o < octaves; o++)
	{
		sum += amplitude * tiling_noise(u, v, period << o, (o + (int)(seed & 1u)) & 1, seed + (uint32_t)o * 7919u);
		total += amplitude;
		amplitude *= falloff;
	}
	return sum / total;
}

// Cells (Voronoi) repeating over the picture, cells across it: the nearest
// point's distance (in cells), the next one's, the nearest's cell and where
// the point is from its middle (in cells)
typedef struct
{
	float nearest;
	float second;
	int cell_x;
	int cell_y;
	float from_x;
	float from_y;
} cells_t;

static cells_t tiling_cells(float u, float v, int cells, float jitter, uint32_t seed)
{
	float cx = u * (float)cells;
	float cy = v * (float)cells;
	int ix = (int)floorf(cx);
	int iy = (int)floorf(cy);
	cells_t result = { 1e9f, 1e9f, 0, 0, 0.0f, 0.0f };

	for (int dy = -1; dy <= 1; dy++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			int gx = wrap_index(ix + dx, cells);
			int gy = wrap_index(iy + dy, cells);
			float px = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * jitter;
			float py = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * jitter;
			float ox = cx - px;
			float oy = cy - py;
			float distance = sqrtf(ox * ox + oy * oy);

			if (distance < result.nearest)
			{
				result.second = result.nearest;
				result.nearest = distance;
				result.cell_x = gx;
				result.cell_y = gy;
				result.from_x = ox;
				result.from_y = oy;
			}
			else if (distance < result.second)
			{
				result.second = distance;
			}
		}
	}
	return result;
}

// How far a point is from its cell's edge (in cells): the distance to the
// nearest border between it and a neighbor (not F2 - F1: that is not a
// distance, and makes cracks of uneven width)
static float tiling_cell_edge(float u, float v, int cells, float jitter, uint32_t seed, int *cell_x_out, int *cell_y_out)
{
	float cx = u * (float)cells;
	float cy = v * (float)cells;
	int ix = (int)floorf(cx);
	int iy = (int)floorf(cy);
	float best = 1e9f;
	float best_x = 0.0f;
	float best_y = 0.0f;
	int best_cell[2] = { 0, 0 };
	float edge = 1e9f;

	for (int dy = -1; dy <= 1; dy++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			int gx = wrap_index(ix + dx, cells);
			int gy = wrap_index(iy + dy, cells);
			float px = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * jitter;
			float py = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * jitter;
			float d = (cx - px) * (cx - px) + (cy - py) * (cy - py);

			if (d < best)
			{
				best = d;
				best_x = px;
				best_y = py;
				best_cell[0] = gx;
				best_cell[1] = gy;
			}
		}
	}
	for (int dy = -2; dy <= 2; dy++)
	{
		for (int dx = -2; dx <= 2; dx++)
		{
			int gx = wrap_index(ix + dx, cells);
			int gy = wrap_index(iy + dy, cells);
			float px = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * jitter;
			float py = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * jitter;
			float mx = (best_x + px) * 0.5f;
			float my = (best_y + py) * 0.5f;
			float nx = px - best_x;
			float ny = py - best_y;
			float length = sqrtf(nx * nx + ny * ny);

			if (length < 1e-5f)
			{
				continue;
			}
			edge = fminf(edge, ((mx - cx) * nx + (my - cy) * ny) / length);
		}
	}
	if (cell_x_out != NULL)
	{
		*cell_x_out = best_cell[0];
		*cell_y_out = best_cell[1];
	}
	return edge;
}

// ---------------------------------------------------------------------------
// Working on the whole field

static bool field_create(field_t *field, int size, float meters)
{
	field->size = size;
	field->meters = meters;
	field->height = calloc((size_t)size * (size_t)size, sizeof(float));
	field->color = calloc((size_t)size * (size_t)size * 3, sizeof(float));
	field->roughness = calloc((size_t)size * (size_t)size, sizeof(float));
	field->mask = NULL;
	field->metal = NULL;
	field->alpha = NULL;
	if (field->height == NULL || field->color == NULL || field->roughness == NULL)
	{
		free(field->height);
		free(field->color);
		free(field->roughness);
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	return true;
}

static void field_destroy(field_t *field)
{
	free(field->height);
	free(field->color);
	free(field->roughness);
	free(field->mask);
	free(field->metal);
	free(field->alpha);
}

// The whole field's roughness one value (each kind's ground, before its
// pebbles, puddles and moss)
static void fill_roughness(field_t *field, float roughness)
{
	for (int i = 0; i < field->size * field->size; i++)
	{
		field->roughness[i] = roughness;
	}
}

// A blur, wrapping round (a few passes of 1 4 6 4 1 each way: near a
// Gaussian, round, no box's squares)
static void blur_wrapping(float *values, int size, int passes)
{
	for (int p = 0; p < passes; p++)
	{
#pragma omp parallel for schedule(static)
		for (int y = 0; y < size; y++)
		{
			float row[8192];

			for (int x = 0; x < size; x++)
			{
				const float *r = &values[y * size];

				row[x] = (r[wrap_index(x - 2, size)] + 4.0f * r[wrap_index(x - 1, size)] + 6.0f * r[x] + 4.0f * r[wrap_index(x + 1, size)]
					+ r[wrap_index(x + 2, size)]) / 16.0f;
			}
			memcpy(&values[y * size], row, (size_t)size * sizeof(float));
		}
#pragma omp parallel for schedule(static)
		for (int x = 0; x < size; x++)
		{
			float column[8192];

			for (int y = 0; y < size; y++)
			{
				column[y] = (values[wrap_index(y - 2, size) * size + x] + 4.0f * values[wrap_index(y - 1, size) * size + x]
					+ 6.0f * values[y * size + x] + 4.0f * values[wrap_index(y + 1, size) * size + x]
					+ values[wrap_index(y + 2, size) * size + x]) / 16.0f;
			}
			for (int y = 0; y < size; y++)
			{
				values[y * size + x] = column[y];
			}
		}
	}
}

// The shade where the light does not reach, in hollows under their
// surroundings (a photograph's albedo has it: the game lights only the
// normals, which are smoother than the small relief): darker by how far a
// pixel is under its neighbors' average, of depth
static void shade_hollows(field_t *field, int passes, float depth, float strength)
{
	int size = field->size;
	float *around = malloc((size_t)size * (size_t)size * sizeof(float));

	if (around == NULL)
	{
		return;
	}
	memcpy(around, field->height, (size_t)size * (size_t)size * sizeof(float));
	blur_wrapping(around, size, passes);
#pragma omp parallel for schedule(static)
	for (int i = 0; i < size * size; i++)
	{
		float under = fmaxf(around[i] - field->height[i], 0.0f) / fmaxf(depth, 1e-6f);
		float light = 1.0f - strength * (1.0f - expf(-under));

		for (int k = 0; k < 3; k++)
		{
			field->color[i * 3 + k] *= light;
		}
	}
	free(around);
}

// On the whole as light as the color asked for (each channel's average)
static void match_average(field_t *field, const float color[3])
{
	int size = field->size;
	double sums[3] = { 0.0, 0.0, 0.0 };

	for (int i = 0; i < size * size; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			sums[k] += field->color[i * 3 + k];
		}
	}
	for (int k = 0; k < 3; k++)
	{
		float gain = color[k] / fmaxf((float)(sums[k] / ((double)size * (double)size)), 1e-4f);

		for (int i = 0; i < size * size; i++)
		{
			field->color[i * 3 + k] *= gain;
		}
	}
}

// Some of the light baked in, as a photograph has it: the relief lit from
// up the picture's left, low (amount: 0 none .. 1 all of it; the game
// lights the normals too, so only a part)
static void bake_light(field_t *field, float amount)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float light[3] = { -0.5f, -0.5f, 0.71f };
	float flat = light[2];

	if (amount <= 0.0f)
	{
		return;
	}
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float slope_x = (field->height[y * size + wrap_index(x + 1, size)] - field->height[y * size + wrap_index(x - 1, size)])
				/ (2.0f * pixel_meters);
			float slope_y = (field->height[wrap_index(y + 1, size) * size + x] - field->height[wrap_index(y - 1, size) * size + x])
				/ (2.0f * pixel_meters);
			// (down the picture is +y here: the light from up it, -y)
			float nx = -slope_x;
			float ny = -slope_y;
			float length = sqrtf(nx * nx + ny * ny + 1.0f);
			float lambert = fmaxf((nx * light[0] + ny * light[1] + light[2]) / length, 0.0f);
			float shade = 1.0f + amount * (lambert / flat - 1.0f);
			int index = y * size + x;

			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] *= shade;
			}
		}
	}
}

// Lit as a photograph's small things are: from up the picture's left, a
// little above; for a dome's point (from its middle, of its radius)
static float dome_light(float from_x, float from_y)
{
	float across = fminf(from_x * from_x + from_y * from_y, 1.0f);
	float up = sqrtf(1.0f - across);

	return fmaxf(-0.45f * from_x - 0.45f * from_y + 0.77f * up, 0.0f);
}

// A small round thing (a grain, a pebble) laid on the field: an ellipse at
// x, y (pixels), its radii (pixels), turned; its edge smoothed over a pixel;
// its dome rising height (meters) over what is under it (it settles a
// little into it: sink, of its height); its color lit as dome_light says
// (contrast: how much)
static void splat_dome(field_t *field, float x, float y, float radius_x, float radius_y, float angle, float height, float sink,
	const float color[3], float contrast, float roughness)
{
	int size = field->size;
	float reach = fmaxf(radius_x, radius_y) + 1.5f;
	float c = cosf(angle);
	float s = sinf(angle);
	float base = 0.0f;

	// What it lies on: the field's height under its middle
	base = field->height[wrap_index((int)y, size) * size + wrap_index((int)x, size)];
	for (int py = (int)floorf(y - reach); py <= (int)ceilf(y + reach); py++)
	{
		for (int px = (int)floorf(x - reach); px <= (int)ceilf(x + reach); px++)
		{
			float dx = (float)px + 0.5f - x;
			float dy = (float)py + 0.5f - y;
			float along = (dx * c + dy * s) / radius_x;
			float across = (-dx * s + dy * c) / radius_y;
			float distance = sqrtf(along * along + across * across);
			float cover = clamp_unit((1.0f - distance) * fminf(radius_x, radius_y) + 0.5f);
			int index = wrap_index(py, size) * size + wrap_index(px, size);
			float top;
			float lit;

			if (cover <= 0.0f)
			{
				continue;
			}
			// (its own light: the direction in the picture, not turned)
			{
				float fx = dx / fmaxf(radius_x, radius_y);
				float fy = dy / fmaxf(radius_x, radius_y);

				lit = 1.0f - contrast * 0.5f + contrast * dome_light(fx, fy) * 0.75f;
			}
			top = base + height * (sqrtf(fmaxf(1.0f - distance * distance, 0.0f)) - sink);
			field->height[index] = mix_float(field->height[index], fmaxf(field->height[index], top), cover);
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = mix_float(field->color[index * 3 + k], color[k] * lit, cover);
			}
			field->roughness[index] = mix_float(field->roughness[index], roughness, cover);
		}
	}
}

// ---------------------------------------------------------------------------
// Writing

static uint8_t to_byte(float value)
{
	float scaled = value * 255.0f + 0.5f;

	return (uint8_t)(scaled < 0.0f ? 0.0f : (scaled > 255.0f ? 255.0f : scaled));
}

static void write_to_file(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, (FILE *)context);
}

static bool write_png(const char *path, int size, int channels, const uint8_t *pixels)
{
	FILE *file = fopen(path, "wb");
	bool ok;

	if (file == NULL)
	{
		fprintf(stderr, "potop_texture: cannot write '%s'\n", path);
		return false;
	}
	ok = stbi_write_png_to_func(write_to_file, file, size, size, channels, pixels, size * channels) != 0;
	ok = fclose(file) == 0 && ok;
	if (!ok)
	{
		fprintf(stderr, "potop_texture: cannot write '%s'\n", path);
		return false;
	}
	printf("%s\n", path);
	return true;
}

// (for_model: not a terrain's: DIR/props/textures/NAME_color.png, _normal,
// _arm, as the houses' recipes name them)
static bool write_field(const field_t *field, const char *data_directory, const char *name, bool write_height, bool write_roughness, bool write_arm,
	bool for_model)
{
	const char *folder = for_model ? "props/textures" : "textures";
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	uint8_t *pixels = malloc((size_t)size * (size_t)size * 4);
	char path[1024];
	bool ok = true;
	float lowest = 1e9f;
	float highest = -1e9f;

	if (pixels == NULL)
	{
		return false;
	}
	// The color
	{
		int channels = field->alpha != NULL ? 4 : 3;

		for (int i = 0; i < size * size; i++)
		{
			for (int k = 0; k < 3; k++)
			{
				pixels[i * channels + k] = to_byte(field->color[i * 3 + k]);
			}
			if (field->alpha != NULL)
			{
				pixels[i * 4 + 3] = to_byte(field->alpha[i]);
			}
		}
		snprintf(path, sizeof(path), "%s/%s/%s%s.png", data_directory, folder, name, for_model ? "_color" : "");
		ok = ok && write_png(path, size, channels, pixels);
	}
	// The normal map from the height, as steep as the ground really is
	// (OpenGL's: green up the picture); from the height smoothed over a
	// pixel or so (a steep wall a pixel wide would stair-step)
	float *smooth = malloc((size_t)size * (size_t)size * sizeof(float));

	if (smooth == NULL)
	{
		free(pixels);
		return false;
	}
	memcpy(smooth, field->height, (size_t)size * (size_t)size * sizeof(float));
	blur_wrapping(smooth, size, 1);
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float slope_x = (smooth[y * size + wrap_index(x + 1, size)] - smooth[y * size + wrap_index(x - 1, size)])
				/ (2.0f * pixel_meters);
			float slope_down = (smooth[wrap_index(y + 1, size) * size + x] - smooth[wrap_index(y - 1, size) * size + x])
				/ (2.0f * pixel_meters);
			float nx = -slope_x;
			float ny = slope_down;
			float length = sqrtf(nx * nx + ny * ny + 1.0f);
			uint8_t *pixel = &pixels[(y * size + x) * 3];

			pixel[0] = to_byte(nx / length * 0.5f + 0.5f);
			pixel[1] = to_byte(ny / length * 0.5f + 0.5f);
			pixel[2] = to_byte(1.0f / length * 0.5f + 0.5f);
		}
	}
	free(smooth);
	snprintf(path, sizeof(path), "%s/%s/%s_normal.png", data_directory, folder, name);
	ok = ok && write_png(path, size, 3, pixels);
	// The height, stretched to the whole range (the game wants it only for
	// a relief: its normals are in the _normal file)
	for (int i = 0; i < size * size; i++)
	{
		lowest = fminf(lowest, field->height[i]);
		highest = fmaxf(highest, field->height[i]);
	}
	if (write_height)
	{
		for (int i = 0; i < size * size; i++)
		{
			pixels[i] = to_byte((field->height[i] - lowest) / fmaxf(highest - lowest, 1e-6f));
		}
		snprintf(path, sizeof(path), "%s/%s/%s_height.png", data_directory, folder, name);
		ok = ok && write_png(path, size, 1, pixels);
	}
	// The roughness (a relief has none: it is only shape)
	if (write_roughness)
	{
		for (int i = 0; i < size * size; i++)
		{
			pixels[i] = to_byte(field->roughness[i]);
		}
		snprintf(path, sizeof(path), "%s/%s/%s_roughness.png", data_directory, folder, name);
		ok = ok && write_png(path, size, 1, pixels);
	}
	// Occlusion, roughness, metal in one (a model's material wants them so:
	// the occlusion the hollows under their surroundings)
	if (write_arm)
	{
		float *around = malloc((size_t)size * (size_t)size * sizeof(float));
		uint8_t *arm = malloc((size_t)size * (size_t)size * 3);

		if (around != NULL && arm != NULL)
		{
			memcpy(around, field->height, (size_t)size * (size_t)size * sizeof(float));
			blur_wrapping(around, size, 6);
			for (int i = 0; i < size * size; i++)
			{
				float under = fmaxf(around[i] - field->height[i], 0.0f) / 0.012f;

				arm[i * 3 + 0] = to_byte(1.0f - 0.4f * (1.0f - expf(-under)));
				arm[i * 3 + 1] = to_byte(field->roughness[i]);
				arm[i * 3 + 2] = field->metal != NULL ? to_byte(field->metal[i]) : 0;
			}
			snprintf(path, sizeof(path), "%s/%s/%s_arm.png", data_directory, folder, name);
			ok = ok && write_png(path, size, 3, arm);
		}
		free(around);
		free(arm);
	}
	if (field->mask != NULL)
	{
		for (int i = 0; i < size * size; i++)
		{
			pixels[i] = to_byte(field->mask[i]);
		}
		snprintf(path, sizeof(path), "%s/%s/%s_mask.png", data_directory, folder, name);
		ok = ok && write_png(path, size, 1, pixels);
	}
	printf("  %.2f m across, %.2f mm a pixel, its relief %.1f mm\n", (double)field->meters, (double)(pixel_meters * 1000.0f),
		(double)((highest - lowest) * 1000.0f));
	free(pixels);
	return ok;
}

// ---------------------------------------------------------------------------
// Sand

// A ripple's profile across one wavelength (phase 0..1, 0 the crest): a
// long gentle climb on the windward side, a short steep fall in its lee;
// -1 (the trough) .. 1 (the crest), a little rounded at both
static float ripple_profile(float phase)
{
	float lee = 0.3f;

	phase -= floorf(phase);
	if (phase < lee)
	{
		float t = phase / lee;

		return 1.0f - 2.0f * (t * t * (3.0f - 2.0f * t));
	}
	{
		float t = (phase - lee) / (1.0f - lee);

		return -1.0f + 2.0f * powf(t, 1.5f) * (1.5f - 0.5f * t);
	}
}

// One set of ripples at a point: a whole number of wavelengths across and
// down the picture (so they tile), their crests pushed about by noise
// (winding, forking where the push changes fast), how strong they are
// there (they fade out and break off in patches); -1..1
static float ripple_set(float u, float v, int across, int down, float strength_noise, uint32_t seed)
{
	float waves = sqrtf((float)(across * across + down * down));
	int warp_period = (int)fmaxf(roundf(waves / 3.0f), 2.0f);
	float warp = tiling_fractal(u, v, warp_period, 3, 0.5f, seed + 11u) * 1.1f
		+ tiling_fractal(u, v, warp_period * 3, 2, 0.5f, seed + 23u) * 0.35f;
	float phase = (float)across * u + (float)down * v + warp;
	// Along a crest it rises and falls: crests a few wavelengths long, then
	// a gap, then the next (short crested ripples, not endless lines)
	float along = tiling_fractal(u, v, (int)fmaxf(roundf(waves / 1.6f), 2.0f), 2, 0.5f, seed + 37u);
	float strength = smooth_step(-0.45f, 0.35f, along * 0.8f + strength_noise * 0.6f);

	return ripple_profile(phase) * (0.3f + 0.7f * strength);
}

static void make_sand_ripples(const texture_settings_t *settings, field_t *field, float *trough, float *crest)
{
	int size = field->size;
	float waves = field->meters / settings->ripple_spacing;
	// Two sets: the wind's now, from a little off the picture's axes, and
	// an older or a reflected one across it, a little longer, weaker
	float wind = 0.55f + 0.35f * hash_unit(1, 2, settings->seed);
	float second_wind = wind + 1.0f + 0.25f * hash_unit(3, 4, settings->seed);
	int first[2] = { (int)roundf(waves * cosf(wind)), (int)roundf(waves * sinf(wind)) };
	int second[2] = { (int)roundf(waves / 1.3f * cosf(second_wind)), (int)roundf(waves / 1.3f * sinf(second_wind)) };

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			// Where which set wins: patches of a few wavelengths
			float which = tiling_fractal(u, v, (int)fmaxf(roundf(waves / 5.0f), 2.0f), 2, 0.5f, settings->seed + 51u);
			float a = ripple_set(u, v, first[0], first[1], which, settings->seed + 100u);
			float b = ripple_set(u, v, second[0], second[1], -which, settings->seed + 200u) * 0.75f;
			// Both: the higher of the two crests, smoothly (where they cross,
			// lozenges, where one is gone, the other alone)
			float k = 0.35f;
			float blend = clamp_unit(0.5f + 0.5f * (b - a) / k);
			float h = mix_float(a, b, blend) + k * blend * (1.0f - blend);
			int index = y * size + x;

			field->height[index] = h * settings->ripple_height * 0.5f;
			crest[index] = h;
			// The dark heavy grains in the troughs, in streaks
			trough[index] = smooth_step(0.0f, -0.8f, h) * (0.4f + 0.6f * (0.5f + 0.5f * tiling_fractal(u, v, 40, 2, 0.5f,
				settings->seed + 61u)));
		}
	}
}

// A grain's mineral: its color from the sand's own, by how common each is
static void mineral_color(const float sand[3], float pick, float out[3])
{
	static const struct { float share; float tint[3]; float lightness; } minerals[] =
	{
		{ 0.46f, { 1.00f, 1.00f, 1.00f }, 1.00f },    // quartz, the sand's own
		{ 0.18f, { 1.04f, 0.94f, 0.88f }, 0.95f },    // feldspar, pinkish
		{ 0.13f, { 1.03f, 1.02f, 0.99f }, 1.16f },    // clear quartz, pale
		{ 0.09f, { 0.98f, 0.93f, 0.80f }, 0.82f },    // stained, deeper yellow
		{ 0.05f, { 1.00f, 1.00f, 1.03f }, 1.30f },    // shell, white
		{ 0.05f, { 1.10f, 0.86f, 0.72f }, 0.68f },    // iron stained, rusty
		{ 0.04f, { 0.92f, 0.94f, 0.98f }, 0.28f },    // heavy, dark (magnetite, hornblende)
	};
	int count = (int)(sizeof(minerals) / sizeof(minerals[0]));
	float sum = 0.0f;

	for (int m = 0; m < count; m++)
	{
		sum += minerals[m].share;
		if (pick <= sum || m + 1 == count)
		{
			for (int k = 0; k < 3; k++)
			{
				out[k] = sand[k] * minerals[m].tint[k] * minerals[m].lightness;
			}
			return;
		}
	}
}

// The fine grains: cells of a grain's size, each a mineral and a little
// dome, sampled 3 by 3 in each pixel (a grain is about a pixel: sampled
// once each, they would line up with the pixels and show their grid)
static void make_fine_grains(const texture_settings_t *settings, field_t *field, const float *trough, const float *crest)
{
	int size = field->size;
	float grain_meters = settings->grain_millimeters * 0.001f;
	int cells = (int)fmaxf(roundf(field->meters / grain_meters), 8.0f);

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float color[3] = { 0.0f, 0.0f, 0.0f };
			float height = 0.0f;
			float roughness = 0.0f;
			float dark_more = trough != NULL ? trough[index] * 0.08f : 0.0f;

			for (int sy = 0; sy < 3; sy++)
			{
				for (int sx = 0; sx < 3; sx++)
				{
					float u = ((float)x + ((float)sx + 0.5f) / 3.0f) / (float)size;
					float v = ((float)y + ((float)sy + 0.5f) / 3.0f) / (float)size;
					cells_t grain = tiling_cells(u, v, cells, 0.9f, settings->seed + 301u);
					float pick = hash_unit(grain.cell_x, grain.cell_y, settings->seed + 311u);
					float shade = 0.9f + 0.2f * hash_unit(grain.cell_x, grain.cell_y, settings->seed + 313u);
					float from = grain.nearest / 0.62f;
					float edge = clamp_unit((grain.second - grain.nearest) * 3.0f);
					float lit = 0.72f + 0.42f * dome_light(grain.from_x / 0.62f, grain.from_y / 0.62f) * (0.4f + 0.6f * edge);
					float mineral[3];

					if (pick > 1.0f - dark_more)
					{
						pick = 0.999f;
					}
					else
					{
						pick *= 1.0f - dark_more;
					}
					mineral_color(settings->color, pick, mineral);
					for (int k = 0; k < 3; k++)
					{
						color[k] += mineral[k] * shade * lit;
					}
					height += sqrtf(fmaxf(1.0f - from * from, 0.0f)) * (0.3f + 0.7f * edge);
					// (a clear quartz grain glints on top; the rest frosted)
					roughness += hash_unit(grain.cell_x, grain.cell_y, settings->seed + 317u) < 0.12f ? 0.5f + 0.4f * from : 0.92f;
				}
			}
			{
				float u = ((float)x + 0.5f) / (float)size;
				float v = ((float)y + 0.5f) / (float)size;
				// The sand from place to place: a little damper, finer, more
				// stained (mottles of centimeters to half a meter), paler on
				// the crests (the wind sorts the fine, pale grains up there)
				float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.4f), 2.0f), 5, 0.55f, settings->seed + 321u);
				float warm = 0.035f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.8f), 2.0f), 2, 0.5f, settings->seed + 323u);
				float tone = (1.0f + 0.06f * mottle) * (crest != NULL ? 1.0f + 0.08f * crest[index] : 1.0f);
				// The fine grains heaped a little in small mounds between
				float mounds = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.015f), 4.0f), 3, 0.5f, settings->seed + 331u);

				field->color[index * 3 + 0] = color[0] / 9.0f * tone * (1.0f + warm);
				field->color[index * 3 + 1] = color[1] / 9.0f * tone;
				field->color[index * 3 + 2] = color[2] / 9.0f * tone * (1.0f - warm);
				field->height[index] += (height / 9.0f) * grain_meters * 0.4f + mounds * grain_meters * 1.0f;
				field->roughness[index] = roughness / 9.0f;
			}
		}
	}
}

// The coarse grains and the bits of shell: laid on it one by one, a few
// pixels across, lit each
static void make_coarse_grains(const texture_settings_t *settings, field_t *field, const float *trough)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float grain_pixels = settings->grain_millimeters * 0.001f / pixel_meters;
	// About one in every 7 by 7 grains' room a coarse one (of 1.5 to 4
	// grains), one in 60 by 60 a bit of shell
	int coarse_count = (int)((float)size * (float)size / (grain_pixels * grain_pixels * 49.0f));
	int shell_count = (int)((float)size * (float)size / (grain_pixels * grain_pixels * 3600.0f));

	for (int i = 0; i < coarse_count; i++)
	{
		uint32_t seed = settings->seed + 1000u;
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float big = 1.5f + 2.5f * powf(hash_unit(i, 2, seed), 2.5f);
		float radius = big * grain_pixels * 0.5f;
		float squash = 0.65f + 0.35f * hash_unit(i, 3, seed);
		float angle = hash_unit(i, 4, seed) * PI_F;
		int index = wrap_index((int)y, size) * size + wrap_index((int)x, size);
		float pick = hash_unit(i, 5, seed);
		float color[3];

		// (more dark ones in the troughs)
		if (trough != NULL && hash_unit(i, 6, seed) < trough[index] * 0.25f)
		{
			pick = 0.999f;
		}
		mineral_color(settings->color, pick, color);
		for (int k = 0; k < 3; k++)
		{
			color[k] *= 0.9f + 0.2f * hash_unit(i, 7 + k, seed);
		}
		splat_dome(field, x, y, radius, radius * squash, angle, radius * pixel_meters * 0.9f, 0.35f, color, 0.9f,
			0.6f + 0.25f * hash_unit(i, 11, seed));
	}
	for (int i = 0; i < shell_count; i++)
	{
		uint32_t seed = settings->seed + 2000u;
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float length = (2.0f + 4.0f * hash_unit(i, 2, seed)) * grain_pixels;
		float angle = hash_unit(i, 3, seed) * PI_F;
		float tint = hash_unit(i, 4, seed);
		float color[3] =
		{
			fminf(settings->color[0] * 1.32f, 0.97f),
			fminf(settings->color[1] * (1.30f + 0.05f * tint), 0.95f),
			fminf(settings->color[2] * (1.42f + 0.25f * tint), 0.93f),
		};

		// Flat, thin, lying down: half in the sand
		splat_dome(field, x, y, length * 0.5f, length * (0.18f + 0.2f * hash_unit(i, 5, seed)), angle, length * pixel_meters * 0.12f, 0.5f,
			color, 0.5f, 0.35f);
	}
}

static bool make_sand(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float *trough = calloc((size_t)size * (size_t)size, sizeof(float));
	float *crest = calloc((size_t)size * (size_t)size, sizeof(float));
	bool ripples = settings->ripple_spacing > 0.0f;

	if (trough == NULL || crest == NULL)
	{
		free(trough);
		free(crest);
		return false;
	}
	if (ripples)
	{
		make_sand_ripples(settings, field, trough, crest);
	}
	make_fine_grains(settings, field, ripples ? trough : NULL, ripples ? crest : NULL);
	make_coarse_grains(settings, field, ripples ? trough : NULL);
	shade_hollows(field, 2, settings->grain_millimeters * 0.001f * 0.4f, 0.35f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	free(trough);
	free(crest);
	return true;
}

// ---------------------------------------------------------------------------
// Clay: dry, cracked into plates

static bool make_clay(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	int big_cells = (int)fmaxf(roundf(field->meters / settings->plate_meters), 2.0f);
	int small_cells = big_cells * 3;
	int pit_cells = (int)fmaxf(roundf(field->meters / 0.012f), 8.0f);

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			// The cracks wander a little at their own scale and are ragged at
			// a few millimeters (not so far that the cells fold over)
			float wander = 0.12f / (float)big_cells;
			float rag = 0.0025f / field->meters;
			int rag_period = (int)fmaxf(roundf(field->meters / 0.01f), 8.0f);
			float warp_u = u + wander * tiling_fractal(u, v, big_cells * 2, 2, 0.5f, settings->seed + 11u)
				+ rag * tiling_fractal(u, v, rag_period, 2, 0.5f, settings->seed + 17u);
			float warp_v = v + wander * tiling_fractal(u, v, big_cells * 2, 2, 0.5f, settings->seed + 13u)
				+ rag * tiling_fractal(u, v, rag_period, 2, 0.5f, settings->seed + 19u);
			int plate_x;
			int plate_y;
			int piece_x;
			int piece_y;
			// How far from a big crack and from a fine one (meters)
			float big_edge = tiling_cell_edge(warp_u, warp_v, big_cells, 0.9f, settings->seed + 21u, &plate_x, &plate_y)
				* field->meters / (float)big_cells;
			float small_edge = tiling_cell_edge(warp_u, warp_v, small_cells, 0.95f, settings->seed + 31u, &piece_x, &piece_y)
				* field->meters / (float)small_cells;
			// The cracks' widths change along them; not every fine crack goes
			// all the way across its plate
			float big_half = 0.5f * 0.006f * (0.5f + (0.5f + 0.5f * tiling_fractal(u, v, big_cells * 3, 2, 0.5f, settings->seed + 41u)));
			float small_there = smooth_step(-0.15f, 0.35f, tiling_fractal(u, v, small_cells, 2, 0.5f, settings->seed + 43u));
			float small_half = 0.5f * 0.0022f * small_there;
			// A V across each crack, as wide as it is and a few pixels more
			// (no cliff a pixel wide: the normals would stair-step)
			float big_v = clamp_unit(1.0f - big_edge / (big_half + pixel_meters * 3.0f));
			float small_v = small_there * clamp_unit(1.0f - small_edge / (small_half + pixel_meters * 2.5f));
			float big_open = 1.0f - smooth_step(big_half - pixel_meters, big_half + pixel_meters, big_edge);
			float small_open = small_there * (1.0f - smooth_step(small_half - pixel_meters, small_half + pixel_meters, small_edge));
			// The finest: hairlines a few centimeters apart, in some places
			float micro_edge = tiling_cell_edge(warp_u, warp_v, small_cells * 4, 0.95f, settings->seed + 33u, NULL, NULL)
				* field->meters / (float)(small_cells * 4);
			float micro_there = smooth_step(0.1f, 0.5f, tiling_fractal(u, v, small_cells * 2, 2, 0.5f, settings->seed + 45u));
			float micro_v = micro_there * clamp_unit(1.0f - micro_edge / (0.0004f + pixel_meters * 1.5f));
			float crack_depth = fmaxf(fmaxf(big_v * big_v * 0.012f, small_v * small_v * 0.004f), micro_v * micro_v * 0.0007f);
			// The crust's own grains: a millimeter or two, each its tone
			cells_t crumb = tiling_cells(u, v, (int)fmaxf(roundf(field->meters / 0.0018f), 16.0f), 0.9f, settings->seed + 75u);
			float crumb_tone = 0.94f + 0.12f * hash_unit(crumb.cell_x, crumb.cell_y, settings->seed + 77u);
			// The plates: their edges curl up as they dry, their middles sag
			// a little; each tilted its own way
			float curl = expf(-big_edge / 0.015f) * 0.002f + expf(-small_edge / 0.008f) * 0.0006f * small_there;
			float plate_tone = 0.94f + 0.12f * hash_unit(plate_x, plate_y, settings->seed + 53u);
			float piece_tone = 1.0f;
			// The crust: fine grit at a millimeter or two, a gentle
			// undulation, now and then a small round pit
			float grit = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.004f), 16.0f), 3, 0.65f, settings->seed + 61u);
			float undulation = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.25f), 2.0f), 4, 0.5f, settings->seed + 65u);
			cells_t pit = tiling_cells(u, v, pit_cells, 0.9f, settings->seed + 67u);
			float pit_there = hash_unit(pit.cell_x, pit.cell_y, settings->seed + 69u) < 0.12f ? 1.0f : 0.0f;
			float pit_depth = pit_there * powf(clamp_unit(1.0f - pit.nearest / 0.22f), 2.0f);
			float height = undulation * 0.003f + curl + grit * 0.0003f - pit_depth * 0.0008f - crack_depth;
			// Its color: the plate's, a little lighter on the dry crust, darker
			// down the cracks' walls, darkest in them
			float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.6f), 2.0f), 4, 0.55f, settings->seed + 71u);
			// (and small: silt darker, a salty bloom paler, centimeters across)
			float spots = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.03f), 8.0f), 3, 0.55f, settings->seed + 73u);
			float tone = plate_tone * piece_tone * crumb_tone * (1.0f + 0.07f * mottle) * (1.0f + 0.05f * spots) * (1.0f + 0.07f * grit)
				* (1.0f - 0.25f * pit_depth) * (1.0f - 0.18f * micro_v);
			float walls = fmaxf(big_v, small_v * 0.7f);

			tone *= (1.0f - 0.35f * walls * walls) * (1.0f - 0.55f * big_open) * (1.0f - 0.35f * small_open);
			field->height[index] = height;
			field->color[index * 3 + 0] = settings->color[0] * tone * (1.0f - 0.05f * walls);
			field->color[index * 3 + 1] = settings->color[1] * tone;
			field->color[index * 3 + 2] = settings->color[2] * tone * (1.0f + 0.03f * mottle);
			// (the crust a dull matte, the cracks' dust duller, a salty bloom
			// chalky)
			field->roughness[index] = clamp_unit(0.84f + 0.04f * grit + 0.03f * spots + 0.12f * fmaxf(big_open, small_open));
		}
	}
	// Grains and a few small pebbles on it, lighter and darker
	{
		float grain_pixels = 0.0015f / pixel_meters;
		int count = (int)((float)size * (float)size / (grain_pixels * grain_pixels * 160.0f));

		for (int i = 0; i < count; i++)
		{
			uint32_t seed = settings->seed + 3000u;
			float x = hash_unit(i, 0, seed) * (float)size;
			float y = hash_unit(i, 1, seed) * (float)size;
			float big = 1.0f + 3.5f * powf(hash_unit(i, 2, seed), 5.0f);
			float radius = big * grain_pixels * 0.5f;
			float lightness = 0.6f + 0.6f * hash_unit(i, 3, seed);
			float color[3] =
			{
				settings->color[0] * lightness * (0.92f + 0.1f * hash_unit(i, 4, seed)),
				settings->color[1] * lightness,
				settings->color[2] * lightness * (0.95f + 0.15f * hash_unit(i, 5, seed)),
			};

			splat_dome(field, x, y, radius, radius * (0.6f + 0.4f * hash_unit(i, 6, seed)), hash_unit(i, 7, seed) * PI_F,
				radius * pixel_meters * 0.6f, 0.4f, color, 0.45f, 0.8f);
		}
	}
	shade_hollows(field, 3, 0.002f, 0.4f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Granite: a weathered face of crystalline stone

// Facets blended: each cell a plane of its own tilt through its middle,
// the planes weighed by how near their middles are (sharp: how narrow the
// creases between them); meters, and the nearest facet's cell
static float smooth_facets(float u, float v, int cells, float tilt, float sharp, float meters, uint32_t seed, int *cell_x_out, int *cell_y_out)
{
	float cx = u * (float)cells;
	float cy = v * (float)cells;
	int ix = (int)floorf(cx);
	int iy = (int)floorf(cy);
	float sum = 0.0f;
	float weights = 0.0f;
	float nearest = 1e9f;

	for (int dy = -1; dy <= 1; dy++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			int gx = wrap_index(ix + dx, cells);
			int gy = wrap_index(iy + dy, cells);
			float px = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.9f;
			float py = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.9f;
			float ox = cx - px;
			float oy = cy - py;
			float distance_squared = ox * ox + oy * oy;
			float slope_x = (hash_unit(gx, gy, seed + 2u) - 0.5f) * tilt;
			float slope_y = (hash_unit(gx, gy, seed + 3u) - 0.5f) * tilt;
			float offset = (hash_unit(gx, gy, seed + 4u) - 0.5f) * tilt * 0.3f;
			float weight = expf(-sharp * distance_squared);

			sum += weight * ((slope_x * ox + slope_y * oy) + offset);
			weights += weight;
			if (distance_squared < nearest)
			{
				nearest = distance_squared;
				*cell_x_out = gx;
				*cell_y_out = gy;
			}
		}
	}
	return sum / fmaxf(weights, 1e-12f) * meters / (float)cells;
}

// A granite face for rocks (the props', triplanar): massive, no joints
// (the rock's own shape has its edges and cracks): its crystals, broad
// tones, the weather's runs down it, flakes come off its skin (shallow
// steps, fresher stone in them), short fine cracks, grains fallen out.
// The picture's up is up the rock (triplanar's sides).
static bool make_granite_face(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	int crystal_cells = (int)fmaxf(roundf(field->meters / 0.007f), 16.0f);
	int crack_cells = (int)fmaxf(roundf(field->meters / 0.9f), 2.0f);

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float crystal[3] = { 0.0f, 0.0f, 0.0f };
			float bumps = 0.0f;
			float glints = 0.0f;
			// Broad tones: a few meters' and half a meter's
			float broad = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 2.5f), 2.0f), 3, 0.5f, settings->seed + 101u);
			float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.45f), 2.0f), 4, 0.55f, settings->seed + 103u);
			float warmth = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.5f), 2.0f), 2, 0.5f, settings->seed + 105u);
			// The weather's runs down it: narrow across, long down (noise
			// along u alone), faded in and out
			float runs = smooth_step(0.15f, 0.6f, tiling_fractal(u, 0.37f, (int)fmaxf(roundf(field->meters / 0.08f), 8.0f), 3, 0.5f,
				settings->seed + 107u))
				* smooth_step(-0.1f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.2f), 2.0f), 2, 0.5f, settings->seed + 109u));
			// Flakes off its skin: patches a few millimeters lower, their
			// edges a step
			float flake_field = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.35f), 2.0f), 4, 0.55f, settings->seed + 111u);
			float flaked = smooth_step(0.32f, 0.36f, flake_field);
			float flake_rim = smooth_step(0.30f, 0.34f, flake_field) * (1.0f - smooth_step(0.34f, 0.38f, flake_field));
			// Short fine cracks: a cell network's edges, only where a mask
			// lets them (no net, a crack here and there), wandering
			float warp_u = u + 0.25f / (float)crack_cells * tiling_fractal(u, v, crack_cells * 3, 3, 0.5f, settings->seed + 113u);
			float warp_v = v + 0.25f / (float)crack_cells * tiling_fractal(u, v, crack_cells * 3, 3, 0.5f, settings->seed + 115u);
			int cell_x;
			int cell_y;
			float edge = tiling_cell_edge(warp_u, warp_v, crack_cells, 0.9f, settings->seed + 117u, &cell_x, &cell_y)
				* field->meters / (float)crack_cells;
			float crack_mask = smooth_step(0.15f, 0.35f, tiling_fractal(u, v, crack_cells * 2, 3, 0.5f, settings->seed + 119u));
			float crack_width = 0.002f + 0.003f * crack_mask;
			float crack = (1.0f - smooth_step(crack_width * 0.4f, crack_width, edge)) * crack_mask;
			float rough = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.03f), 8.0f), 4, 0.6f, settings->seed + 121u);

			// Its crystals: feldspar (pale, a little pink), quartz (gray,
			// glassy), mica and hornblende (black); 3 by 3 samples a pixel
			for (int sy = 0; sy < 3; sy++)
			{
				for (int sx = 0; sx < 3; sx++)
				{
					float su = ((float)x + ((float)sx + 0.5f) / 3.0f) / (float)size;
					float sv = ((float)y + ((float)sy + 0.5f) / 3.0f) / (float)size;
					cells_t grain = tiling_cells(su, sv, crystal_cells, 0.95f, settings->seed + 131u);
					float pick = hash_unit(grain.cell_x, grain.cell_y, settings->seed + 133u);
					float shade = 0.92f + 0.16f * hash_unit(grain.cell_x, grain.cell_y, settings->seed + 135u);
					float mineral[3];

					if (pick < 0.12f)
					{
						mineral[0] = 0.26f; mineral[1] = 0.27f; mineral[2] = 0.28f;
					}
					else if (pick < 0.42f)
					{
						mineral[0] = 0.84f; mineral[1] = 0.85f; mineral[2] = 0.88f;
					}
					else if (pick < 0.8f)
					{
						mineral[0] = 1.10f; mineral[1] = 1.06f; mineral[2] = 1.02f;
					}
					else
					{
						mineral[0] = 1.14f; mineral[1] = 1.02f; mineral[2] = 0.97f;
					}
					for (int k = 0; k < 3; k++)
					{
						crystal[k] += mineral[k] * shade;
					}
					bumps += (pick < 0.42f ? -1.0f : 1.0f) * sqrtf(fmaxf(1.0f - grain.nearest * grain.nearest * 2.0f, 0.0f));
					glints += pick < 0.12f ? 0.4f : (pick < 0.42f ? 0.55f : 0.85f);
				}
			}
			field->height[index] = broad * 0.03f + mottle * 0.006f + rough * 0.002f + bumps / 9.0f * 0.0007f - flaked * 0.004f
				- crack * 0.006f;
			field->roughness[index] = clamp_unit(glints / 9.0f + 0.05f * rough + 0.08f * runs);
			for (int k = 0; k < 3; k++)
			{
				// (warmer or cooler a little; the runs darker, greener gray;
				// the flakes' fresh stone paler, their rims darker; cracks dark)
				float tint = 1.0f + 0.05f * warmth * (k == 0 ? 1.0f : (k == 2 ? -1.0f : 0.0f));
				float color = settings->color[k] * mix_float(crystal[k] / 9.0f, 0.95f, 0.25f) * tint * (1.0f + 0.10f * broad)
					* (1.0f + 0.06f * mottle);

				color *= 1.0f - 0.22f * runs * (k == 1 ? 0.8f : 1.0f);
				color *= 1.0f + 0.10f * flaked - 0.15f * flake_rim;
				color *= 1.0f - 0.5f * crack;
				field->color[index * 3 + k] = color;
			}
		}
	}
	shade_hollows(field, 3, 0.004f, 0.3f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// A basalt face for rocks (the props', triplanar: columns of basalt): fine
// grained, weathered gray to buff (fresh basalt is near black; a column
// out in the weather for long goes paler), no crystals to see but a few
// olivine specks (green) and gas bubbles' pits; broad tones, rust where its
// iron weathered, the weather's runs down it. No fine cracks (their
// network's bits read as arcs, eyebrows on it). No chisel
// marks: the same picture lies on its tops (the columns' shape has them).
// The picture's up is up the rock (triplanar's sides)
static bool make_basalt_face(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	int bubble_cells = (int)fmaxf(roundf(field->meters / 0.012f), 16.0f);
	int speck_cells = (int)fmaxf(roundf(field->meters / 0.004f), 16.0f);

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			// Broad tones; rust where its iron weathered (patches)
			float broad = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 2.0f), 2.0f), 3, 0.5f, settings->seed + 201u);
			float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.3f), 2.0f), 4, 0.55f, settings->seed + 203u);
			float rust = smooth_step(0.3f, 0.45f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.8f), 2.0f), 4, 0.55f,
				settings->seed + 205u));
			// The weather's runs down it
			float runs = smooth_step(0.2f, 0.6f, tiling_fractal(u, 0.53f, (int)fmaxf(roundf(field->meters / 0.06f), 8.0f), 3, 0.5f,
				settings->seed + 207u))
				* smooth_step(-0.1f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.0f), 2.0f), 2, 0.5f, settings->seed + 209u));
			// Gas bubbles: a few small round pits
			cells_t bubble = tiling_cells(u, v, bubble_cells, 0.9f, settings->seed + 217u);
			float is_bubble = hash_unit(bubble.cell_x, bubble.cell_y, settings->seed + 219u) < 0.012f ? 1.0f : 0.0f;
			float bubble_size = 0.18f + 0.18f * hash_unit(bubble.cell_x, bubble.cell_y, settings->seed + 221u);
			float pit = is_bubble * (1.0f - smooth_step(bubble_size * 0.7f, bubble_size, bubble.nearest));
			// Olivine specks: tiny, green
			cells_t speck = tiling_cells(u, v, speck_cells, 0.9f, settings->seed + 223u);
			float is_speck = hash_unit(speck.cell_x, speck.cell_y, settings->seed + 225u) < 0.004f ? 1.0f : 0.0f;
			float olivine = is_speck * (1.0f - smooth_step(0.2f, 0.32f, speck.nearest));
			// Its fine grain: rough at the millimeters
			float grain = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.006f), 16.0f), 3, 0.6f, settings->seed + 235u);
			float rough = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.04f), 8.0f), 4, 0.6f, settings->seed + 237u);

			field->height[index] = broad * 0.006f + mottle * 0.0012f + rough * 0.0005f + grain * 0.0002f - pit * 0.003f;
			field->roughness[index] = clamp_unit(0.78f + 0.06f * grain + 0.06f * rough - 0.12f * runs + 0.05f * rust);
			for (int k = 0; k < 3; k++)
			{
				// (rust browner, the runs darker, the pits dark, olivine green)
				float rust_tint = k == 0 ? 1.45f : (k == 1 ? 1.12f : 0.82f);
				float olivine_tint = k == 1 ? 1.5f : (k == 0 ? 1.15f : 0.85f);
				// (a weathered skin, paler and browner, in patches)
				float patina = smooth_step(0.05f, 0.2f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.2f), 2.0f), 3, 0.55f,
					settings->seed + 241u));
				float patina_tint = k == 0 ? 1.45f : (k == 1 ? 1.38f : 1.25f);
				float color = settings->color[k] * (1.0f + 0.12f * broad) * (1.0f + 0.05f * mottle) * (1.0f + 0.06f * grain);

				color *= mix_float(1.0f, patina_tint, 0.08f * patina);
				color *= mix_float(1.0f, rust_tint, 0.15f * rust);
				color *= 1.0f - 0.12f * runs;

				color *= 1.0f - 0.35f * pit;
				color *= mix_float(1.0f, olivine_tint, 0.6f * olivine);
				field->color[index * 3 + k] = color;
			}
		}
	}
	shade_hollows(field, 3, 0.003f, 0.3f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// A sandstone face for rocks (the props', triplanar: arches, hoodoos):
// fine grained, red to orange, bleached paler in broad patches, the dark
// streaks of desert varnish running down it where the water ran, a few
// darker iron spots; its grain the sand's. No beds (the same picture lies
// on its tops: they would stripe them). Its relief gentle (the shape
// carries the big relief; a strong one read as rough plaster lit
// physically). The picture's up is up the rock (triplanar's sides)
static bool make_sandstone_face(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	int spot_cells = (int)fmaxf(roundf(field->meters / 0.05f), 16.0f);

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			// Broad tones; bleached patches (salmon to cream)
			float broad = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 2.0f), 2.0f), 3, 0.5f, settings->seed + 301u);
			float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.25f), 2.0f), 4, 0.55f, settings->seed + 303u);
			float bleach = smooth_step(-0.1f, 0.4f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.5f), 2.0f), 4, 0.55f,
				settings->seed + 305u));
			// (redder and more orange by turns, broadly)
			float hue = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.0f), 2.0f), 3, 0.5f, settings->seed + 319u);
			// Desert varnish: dark streaks down it, in curtains (where the
			// water ran over its edge), each streak its own darkness
			float streaks = smooth_step(-0.05f, 0.5f, tiling_fractal(u, v * 0.06f, (int)fmaxf(roundf(field->meters / 0.5f), 4.0f), 4, 0.6f,
				settings->seed + 307u));
			float curtain = smooth_step(0.1f, 0.45f, tiling_fractal(u, v * 0.35f, (int)fmaxf(roundf(field->meters / 1.6f), 2.0f), 2, 0.5f,
				settings->seed + 309u));
			float varnish = streaks * curtain;
			// Iron spots: a few small darker blotches
			cells_t spot = tiling_cells(u, v, spot_cells, 0.9f, settings->seed + 311u);
			float is_spot = hash_unit(spot.cell_x, spot.cell_y, settings->seed + 313u) < 0.008f ? 1.0f : 0.0f;
			float iron = is_spot * (1.0f - smooth_step(0.15f, 0.4f, spot.nearest));
			// Its grain: the sand's, at the millimeters
			float grain = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.003f), 16.0f), 2, 0.6f, settings->seed + 315u);
			float rough = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.05f), 8.0f), 3, 0.6f, settings->seed + 317u);

			field->height[index] = broad * 0.004f + mottle * 0.001f + rough * 0.0003f + grain * 0.00015f - varnish * 0.0002f;
			field->roughness[index] = clamp_unit(0.86f + 0.05f * grain + 0.04f * rough - 0.15f * varnish);
			for (int k = 0; k < 3; k++)
			{
				float cream = k == 0 ? 1.18f : (k == 1 ? 1.42f : 1.6f);
				float varnish_tint = k == 0 ? 0.42f : (k == 1 ? 0.36f : 0.34f);
				float iron_tint = k == 0 ? 0.8f : (k == 1 ? 0.68f : 0.62f);
				float color = settings->color[k] * (1.0f + 0.12f * broad) * (1.0f + 0.06f * mottle) * (1.0f + 0.07f * grain);

				color *= 1.0f + (k == 0 ? 0.05f : (k == 1 ? 0.1f : -0.02f)) * hue * 2.0f;
				color *= mix_float(1.0f, cream, 0.45f * bleach);
				color *= mix_float(1.0f, varnish_tint, 0.6f * varnish);
				color *= mix_float(1.0f, iron_tint, 0.5f * iron);
				field->color[index * 3 + k] = color;
			}
		}
	}
	shade_hollows(field, 3, 0.002f, 0.2f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

static bool make_granite(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	int block_cells = (int)fmaxf(roundf(field->meters / 1.6f), 2.0f);
	int crystal_cells = (int)fmaxf(roundf(field->meters / 0.007f), 16.0f);
	int lichen_cells = (int)fmaxf(roundf(field->meters / 0.2f), 4.0f);
	float lichen_amount = settings->moss >= 0.0f ? settings->moss : 0.25f;
	float *crevice = calloc((size_t)size * (size_t)size, sizeof(float));

	if (crevice == NULL)
	{
		return false;
	}
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			// Joints: few, far apart, wandering; the blocks between them
			// worn round (granite weathers into domes and corestones)
			float warp_u = u + 0.3f / (float)block_cells * tiling_fractal(u, v, block_cells * 2, 3, 0.5f, settings->seed + 11u);
			float warp_v = v + 0.3f / (float)block_cells * tiling_fractal(u, v, block_cells * 2, 3, 0.5f, settings->seed + 13u);
			int block_x;
			int block_y;
			float joint = tiling_cell_edge(warp_u, warp_v, block_cells, 0.95f, settings->seed + 21u, &block_x, &block_y)
				* field->meters / (float)block_cells
				+ 0.01f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.06f), 8.0f), 3, 0.55f, settings->seed + 23u);
			float gap = 0.006f;
			float out = clamp_unit((joint - gap * 0.5f) / 0.18f);
			float dome = sqrtf(fmaxf(1.0f - (1.0f - out) * (1.0f - out), 0.0f));
			float into = 1.0f - clamp_unit(joint / (gap * 0.5f));
			// Sheets peeling off its skin (exfoliation): shallow steps
			// along the dome, here and there
			float sheet = smooth_step(0.45f, 0.5f, 0.5f + 0.5f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.6f), 2.0f), 3, 0.5f,
				settings->seed + 25u)) * 0.006f;
			float swell = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.5f), 2.0f), 4, 0.5f, settings->seed + 27u);
			float rough = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.03f), 8.0f), 4, 0.6f, settings->seed + 29u);
			// Its crystals: feldspar (pale, pinkish), quartz (gray, glassy),
			// mica and hornblende (black); sampled 3 by 3 (no pixel grid),
			// each a little pit or bump (the surface crumbling grain by grain)
			float crystal[3] = { 0.0f, 0.0f, 0.0f };
			float bumps = 0.0f;
			float glints = 0.0f;

			for (int sy = 0; sy < 3; sy++)
			{
				for (int sx = 0; sx < 3; sx++)
				{
					float su = ((float)x + ((float)sx + 0.5f) / 3.0f) / (float)size;
					float sv = ((float)y + ((float)sy + 0.5f) / 3.0f) / (float)size;
					cells_t grain = tiling_cells(su, sv, crystal_cells, 0.95f, settings->seed + 31u);
					float pick = hash_unit(grain.cell_x, grain.cell_y, settings->seed + 33u);
					float shade = 0.92f + 0.16f * hash_unit(grain.cell_x, grain.cell_y, settings->seed + 35u);
					float mineral[3];

					if (pick < 0.1f)
					{
						mineral[0] = 0.25f; mineral[1] = 0.26f; mineral[2] = 0.28f;
					}
					else if (pick < 0.4f)
					{
						mineral[0] = 0.82f; mineral[1] = 0.83f; mineral[2] = 0.86f;
					}
					else if (pick < 0.75f)
					{
						mineral[0] = 1.12f; mineral[1] = 1.06f; mineral[2] = 1.02f;
					}
					else
					{
						mineral[0] = 1.16f; mineral[1] = 1.0f; mineral[2] = 0.95f;
					}
					for (int k = 0; k < 3; k++)
					{
						crystal[k] += mineral[k] * shade;
					}
					bumps += (pick < 0.4f ? -1.0f : 1.0f) * sqrtf(fmaxf(1.0f - grain.nearest * grain.nearest * 2.0f, 0.0f));
					// (mica's flakes and glassy quartz smoother than the
					// weathered, chalky feldspar)
					glints += pick < 0.1f ? 0.4f : (pick < 0.4f ? 0.55f : 0.82f);
				}
			}
			{
				float height = swell * 0.02f + (dome - 1.0f) * 0.12f - 0.04f * into * into + sheet * dome + rough * 0.003f
					+ bumps / 9.0f * 0.0006f + (hash_unit(block_x, block_y, settings->seed + 37u) - 0.5f) * 0.03f;
				float block_tone = 0.93f + 0.14f * hash_unit(block_x, block_y, settings->seed + 39u);
				float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.4f), 2.0f), 4, 0.55f, settings->seed + 41u);
				// Stains down from the joints, the weather's
				float stain = smooth_step(0.0f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.8f), 2.0f), 3, 0.5f,
					settings->seed + 43u)) * (1.0f - out);
				float dark = 0.55f + 0.45f * smooth_step(0.0f, gap + 0.01f, joint);

				field->height[index] = height;
				field->roughness[index] = clamp_unit(glints / 9.0f + 0.06f * rough + 0.15f * stain + 0.2f * into);
				crevice[index] = (1.0f - out) * 0.8f;
				for (int k = 0; k < 3; k++)
				{
					field->color[index * 3 + k] = settings->color[k] * mix_float(crystal[k] / 9.0f, 0.95f, 0.2f) * block_tone * (1.0f + 0.08f * mottle) * dark
						* (1.0f - 0.18f * stain * (k == 2 ? 1.3f : 1.0f));
				}
			}
		}
	}
	shade_hollows(field, 3, 0.01f, 0.35f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	// (none asked for: none)
	if (lichen_amount <= 0.0f)
	{
		free(crevice);
		return true;
	}
	// Lichen: colonies of irregular lobed patches, flat, their edges a
	// little paler and raised, spotted inside; gray-green mostly, a few
	// yellow-orange ones; more where it stays damp (by the joints)
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float lobes = tiling_fractal(u, v, lichen_cells, 4, 0.55f, settings->seed + 51u)
				+ 0.25f * tiling_fractal(u, v, lichen_cells * 6, 2, 0.5f, settings->seed + 53u);
			float where = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.8f), 2.0f), 2, 0.5f, settings->seed + 55u) * 0.3f
				+ crevice[index] * 0.08f;
			float threshold = 0.42f - lichen_amount * 0.8f - where;
			float cover = smooth_step(threshold, threshold + 0.03f, lobes);
			float rim = smooth_step(threshold + 0.1f, threshold + 0.02f, lobes) * cover;
			float orange_there = smooth_step(0.35f, 0.42f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.25f), 4.0f), 2, 0.5f,
				settings->seed + 57u));
			float spots = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.004f), 16.0f), 2, 0.6f, settings->seed + 59u);
			float gray_green[3] = { 0.60f, 0.64f, 0.52f };
			float orange[3] = { 0.80f, 0.56f, 0.20f };

			if (cover <= 0.0f)
			{
				continue;
			}
			field->height[index] += cover * 0.0006f + rim * 0.0006f + spots * 0.0002f * cover;
			for (int k = 0; k < 3; k++)
			{
				float color = mix_float(gray_green[k], orange[k], orange_there) * (0.88f + 0.18f * spots) * (1.0f + 0.12f * rim);

				field->color[index * 3 + k] = mix_float(field->color[index * 3 + k], color, cover * 0.85f);
			}
			field->roughness[index] = mix_float(field->roughness[index], 0.95f, cover);
		}
	}
	(void)pixel_meters;
	free(crevice);
	return true;
}

// ---------------------------------------------------------------------------
// A dry stone wall's face (a wooden church's footing): field stones of
// every size laid without mortar, the big ones first, smaller ones in the
// room left between them, the smallest wedged in the last gaps; no
// courses. Two kinds of them: river stones (rounded, smooth, gray to
// blue-gray, finely speckled) and limestone (blocky, its outline broken,
// beige, pitted, rough); each its own tone, some with lichen; earth in the
// joints, darker, a little moss in it. The wall's face is the picture,
// +y down it as the wall goes down

#define DRYSTONE_MAX 6000
#define DRYSTONE_BUCKETS 64
#define DRYSTONE_BUCKET_MAX 96

typedef struct
{
	float x;                           // its middle (meters across the picture, down it)
	float y;
	float radius_x;                    // its half sizes (meters), along its own axes
	float radius_y;
	float angle;                       // its long axis' turn from across the picture
	float height;                      // how far its middle stands out of the earth (meters)
	int limestone;                     // 1 limestone, 0 a river stone
	float exponent;                    // its outline: 2 an ellipse .. higher, blockier
	float wobble[3];                   // its outline's waves (3, 5, 7 times round)
	float phase[3];
	int corners;                       // limestone: its outline a broken polygon of these corners (0: smooth)
	float corner_angle[9];             // round it (radians, rising)
	float corner_radius[9];            // and how far out (of its half sizes)
	float tone;                        // its color's lightness, of its kind's
	float warmth;                      // its color's shift, cool (-) .. warm (+)
	float lichen;                      // how much lichen (0 .. 1)
	float tilt_x;                      // its face's lean (meters per meter)
	float tilt_y;
	uint32_t seed;
} drystone_t;

typedef struct
{
	drystone_t stones[DRYSTONE_MAX];
	int count;
	// Which stones reach into each bucket of the picture (64 by 64, wrapping)
	uint16_t buckets[DRYSTONE_BUCKETS][DRYSTONE_BUCKETS][DRYSTONE_BUCKET_MAX];
	uint8_t bucket_counts[DRYSTONE_BUCKETS][DRYSTONE_BUCKETS];
} drystone_wall_t;

// The shortest way from a to b round a period
static float wrap_difference(float a, float b, float period)
{
	float d = fmodf(b - a, period);

	if (d > period * 0.5f)
	{
		d -= period;
	}
	else if (d < -period * 0.5f)
	{
		d += period;
	}
	return d;
}

// How far a point is inside a stone's outline: 0 on it, 1 at its middle,
// below 0 out of it; dx, dy from its middle (meters)
static float drystone_inside(const drystone_t *stone, float dx, float dy)
{
	float c = cosf(stone->angle);
	float s = sinf(stone->angle);
	float lx = (dx * c + dy * s) / stone->radius_x;
	float ly = (-dx * s + dy * c) / stone->radius_y;
	float theta = atan2f(ly, lx);
	float wobble = stone->wobble[0] * sinf(3.0f * theta + stone->phase[0]) + stone->wobble[1] * sinf(5.0f * theta + stone->phase[1])
		+ stone->wobble[2] * sinf(7.0f * theta + stone->phase[2]);
	float d = powf(powf(fabsf(lx), stone->exponent) + powf(fabsf(ly), stone->exponent), 1.0f / stone->exponent);

	// A broken stone: straight edges between its corners (how far out the
	// edge is along this direction, by the line between the two corners
	// either side of it)
	if (stone->corners >= 3)
	{
		float angle = theta < stone->corner_angle[0] ? theta + 2.0f * PI_F : theta;
		int k = 0;

		while (k + 1 < stone->corners && angle >= stone->corner_angle[k + 1])
		{
			k++;
		}
		{
			int next = (k + 1) % stone->corners;
			float a0 = stone->corner_angle[k];
			float a1 = next == 0 ? stone->corner_angle[0] + 2.0f * PI_F : stone->corner_angle[next];
			float x0 = cosf(a0) * stone->corner_radius[k];
			float y0 = sinf(a0) * stone->corner_radius[k];
			float x1 = cosf(a1) * stone->corner_radius[next];
			float y1 = sinf(a1) * stone->corner_radius[next];
			float ex = x1 - x0;
			float ey = y1 - y0;
			float dir_x = cosf(theta);
			float dir_y = sinf(theta);
			// (where the ray from the middle crosses the edge)
			float denominator = dir_x * ey - dir_y * ex;
			float reach = fabsf(denominator) > 1e-6f ? (x0 * ey - y0 * ex) / denominator : 1.0f;
			float r = sqrtf(lx * lx + ly * ly);

			return 1.0f - r / fmaxf(reach * (1.0f + wobble * 0.4f), 0.05f);
		}
	}
	return 1.0f - d / (1.0f + wobble);
}

// Is the room for an ellipse free on the coarse grid (each cell inside it,
// grown by margin meters, unoccupied)? And marking it taken
static bool drystone_room(const uint8_t *taken, int cells, float meters, float x, float y, float radius_x, float radius_y, float angle, float margin,
	bool mark)
{
	float cell = meters / (float)cells;
	float reach = fmaxf(radius_x, radius_y) + margin;
	int x0 = (int)floorf((x - reach) / cell);
	int x1 = (int)ceilf((x + reach) / cell);
	int y0 = (int)floorf((y - reach) / cell);
	int y1 = (int)ceilf((y + reach) / cell);
	float c = cosf(angle);
	float s = sinf(angle);
	float rx = radius_x + margin;
	float ry = radius_y + margin;

	for (int gy = y0; gy <= y1; gy++)
	{
		for (int gx = x0; gx <= x1; gx++)
		{
			float dx = ((float)gx + 0.5f) * cell - x;
			float dy = ((float)gy + 0.5f) * cell - y;
			float lx = (dx * c + dy * s) / rx;
			float ly = (-dx * s + dy * c) / ry;
			int index = wrap_index(gy, cells) * cells + wrap_index(gx, cells);

			if (lx * lx + ly * ly > 1.0f)
			{
				continue;
			}
			if (mark)
			{
				((uint8_t *)taken)[index] = 1;
			}
			else if (taken[index])
			{
				return false;
			}
		}
	}
	return true;
}

// The next of a run of random numbers, 0..1
static float drystone_next(uint32_t *draw)
{
	*draw = hash_u32(*draw + 0x9E3779B9u);
	return (float)(*draw & 0xFFFFFFu) / 16777215.0f;
}

// The stones, laid: in four passes from the biggest down, each stone
// placed at random where it fits
static void drystone_lay(drystone_wall_t *wall, float meters, uint32_t seed)
{
	const int cells = 512;
	uint8_t *taken = calloc((size_t)cells * (size_t)cells, 1);
	// Each pass: its stones' half length along (meters), how many tries
	static const struct { float low; float high; int tries; } passes[] =
	{
		{ 0.13f, 0.2f, 12000 },
		{ 0.09f, 0.14f, 25000 },
		{ 0.055f, 0.09f, 40000 },
		{ 0.032f, 0.055f, 50000 },
		{ 0.018f, 0.032f, 60000 },
		{ 0.01f, 0.018f, 40000 },
	};
	uint32_t draw = seed * 7919u + 1u;

	wall->count = 0;
	if (taken == NULL)
	{
		return;
	}
	for (size_t p = 0; p < sizeof(passes) / sizeof(passes[0]); p++)
	{
		for (int t = 0; t < passes[p].tries && wall->count < DRYSTONE_MAX; t++)
		{
			drystone_t stone;
			float r;

			stone.x = drystone_next(&draw) * meters;
			stone.y = drystone_next(&draw) * meters;
			r = passes[p].low + (passes[p].high - passes[p].low) * drystone_next(&draw);
			stone.radius_x = r;
			// (laid on their flat: longer across than up, mostly)
			stone.radius_y = r * (0.62f + 0.36f * drystone_next(&draw));
			// (some long flat slabs among them, laid on their bed)
			if (p < 2 && drystone_next(&draw) < 0.1f)
			{
				stone.radius_x = r * 1.2f;
				stone.radius_y = r * (0.38f + 0.1f * drystone_next(&draw));
			}
			stone.angle = (drystone_next(&draw) - 0.5f) * (p >= 3 ? 1.6f : 0.45f);
			// (tested a little smaller than it is: the stones pressed
			// together, the joints between them narrow)
			if (!drystone_room(taken, cells, meters, stone.x, stone.y, stone.radius_x * 0.9f, stone.radius_y * 0.9f, stone.angle, 0.0f, false))
			{
				continue;
			}
			stone.limestone = drystone_next(&draw) < 0.72f ? 1 : 0;
			stone.exponent = stone.limestone ? 2.6f + 1.4f * drystone_next(&draw) : 2.0f + 0.3f * drystone_next(&draw);
			for (int k = 0; k < 3; k++)
			{
				float strength = stone.limestone ? 0.14f : 0.07f;

				stone.wobble[k] = strength * drystone_next(&draw) / (float)(k + 1);
				stone.phase[k] = drystone_next(&draw) * 2.0f * PI_F;
			}
			stone.corners = 0;
			if (stone.limestone)
			{
				float start = drystone_next(&draw) * 2.0f * PI_F - PI_F;
				float total = 0.0f;
				float steps[9];

				stone.corners = 5 + (int)(drystone_next(&draw) * 4.0f);
				for (int k = 0; k < stone.corners; k++)
				{
					steps[k] = 0.55f + drystone_next(&draw);
					total += steps[k];
				}
				for (int k = 0; k < stone.corners; k++)
				{
					stone.corner_angle[k] = start;
					// (out past its ellipse a little: its edges between the
					// corners cut back in)
					stone.corner_radius[k] = (0.95f + 0.18f * drystone_next(&draw)) / cosf(PI_F / (float)stone.corners);
					start += steps[k] / total * 2.0f * PI_F;
				}
			}
			stone.height = fminf(fmaxf(fminf(stone.radius_x, stone.radius_y) * (0.4f + 0.3f * drystone_next(&draw)), 0.006f), 0.045f);
			stone.tone = 0.7f + 0.55f * drystone_next(&draw);
			stone.warmth = drystone_next(&draw) - 0.5f;
			stone.lichen = drystone_next(&draw) < 0.8f ? 0.15f + 0.3f * drystone_next(&draw) : 0.0f;
			stone.tilt_x = (drystone_next(&draw) - 0.5f) * 0.12f;
			stone.tilt_y = (drystone_next(&draw) - 0.5f) * 0.12f - 0.03f;
			stone.seed = hash_u32(draw);
			drystone_room(taken, cells, meters, stone.x, stone.y, stone.radius_x * 0.93f, stone.radius_y * 0.93f, stone.angle, 0.0f, true);
			wall->stones[wall->count++] = stone;
		}
	}
	free(taken);
	// Into the buckets: each over the buckets its box reaches
	memset(wall->bucket_counts, 0, sizeof(wall->bucket_counts));
	for (int i = 0; i < wall->count; i++)
	{
		const drystone_t *stone = &wall->stones[i];
		float bucket = meters / (float)DRYSTONE_BUCKETS;
		float reach = fmaxf(stone->radius_x, stone->radius_y) * 1.25f;
		int x0 = (int)floorf((stone->x - reach) / bucket);
		int x1 = (int)floorf((stone->x + reach) / bucket);
		int y0 = (int)floorf((stone->y - reach) / bucket);
		int y1 = (int)floorf((stone->y + reach) / bucket);

		for (int by = y0; by <= y1; by++)
		{
			for (int bx = x0; bx <= x1; bx++)
			{
				int wx = wrap_index(bx, DRYSTONE_BUCKETS);
				int wy = wrap_index(by, DRYSTONE_BUCKETS);

				if (wall->bucket_counts[wy][wx] < DRYSTONE_BUCKET_MAX)
				{
					wall->buckets[wy][wx][wall->bucket_counts[wy][wx]++] = (uint16_t)i;
				}
			}
		}
	}
}

static bool make_drystone(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel_meters = meters / (float)size;
	drystone_wall_t *wall = malloc(sizeof(drystone_wall_t));
	int speckle_cells = (int)fmaxf(roundf(meters / 0.0022f), 32.0f);

	if (wall == NULL)
	{
		return false;
	}
	drystone_lay(wall, meters, settings->seed);
	printf("  %d stones\n", wall->count);
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float px = u * meters;
			float py = v * meters;
			int index = y * size + x;
			int bx = wrap_index((int)floorf(px / (meters / (float)DRYSTONE_BUCKETS)), DRYSTONE_BUCKETS);
			int by = wrap_index((int)floorf(py / (meters / (float)DRYSTONE_BUCKETS)), DRYSTONE_BUCKETS);
			// (its outline a little ragged: the point looked up moved by a
			// fine noise)
			float jitter_x = 0.0025f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 2, 0.45f, settings->seed + 3u);
			float jitter_y = 0.0025f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 2, 0.45f, settings->seed + 5u);
			int best = -1;
			float best_in = -1e9f;
			float second_in = -1e9f;
			bool pressed = false;
			float own_in = 0.0f;
			float best_dx = 0.0f;
			float best_dy = 0.0f;
			// The earth between them: dark, crumbly, a few grits
			float crumbs = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 8.0f), 4, 0.55f, settings->seed + 7u);
			float earth_height = -0.004f + 0.003f * crumbs;
			float height = earth_height;
			// (not earth: grit and chips of the same stone packed in, gray)
			float color[3] = { 0.36f, 0.325f, 0.27f };
			float roughness = 0.95f;
			float rim = 0.0f;

			{
				cells_t chip = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.006f), 32.0f), 0.9f, settings->seed + 9u);
				float chip_tone = hash_unit(chip.cell_x, chip.cell_y, settings->seed + 10u);
				float chip_dome = sqrtf(fmaxf(1.0f - chip.nearest * chip.nearest * 2.2f, 0.0f));

				for (int k = 0; k < 3; k++)
				{
					color[k] *= (0.7f + 0.5f * chip_tone) * (0.75f + 0.35f * chip_dome);
				}
				earth_height += 0.0015f * chip_dome;
			}
			for (int b = 0; b < wall->bucket_counts[by][bx]; b++)
			{
				const drystone_t *stone = &wall->stones[wall->buckets[by][bx][b]];
				float dx = wrap_difference(stone->x, px + jitter_x, meters);
				float dy = wrap_difference(stone->y, py + jitter_y, meters);
				// (into meters from its edge, about: of its smaller half size)
				float in = drystone_inside(stone, dx, dy) * fminf(stone->radius_x, stone->radius_y);

				// (limestone's edge chipped: bites out of it, of a few
				// centimeters, here and there round it)
				if (stone->limestone && in < 0.03f && in > -0.01f)
				{
					float chips = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 16.0f), 3, 0.55f, stone->seed + 41u);

					in -= 0.012f * smooth_step(0.15f, 0.5f, chips);
				}

				if (in > best_in)
				{
					second_in = best_in;
					best_in = in;
					best = wall->buckets[by][bx][b];
					best_dx = dx;
					best_dy = dy;
				}
				else if (in > second_in)
				{
					second_in = in;
				}
			}
			// Where two stones press into each other: a narrow joint
			// between them (their meeting line, a few millimeters in from
			// both), not one running into the other
			if (second_in > 0.0f)
			{
				float seam = (best_in - second_in) * 0.5f - 0.0012f;

				own_in = best_in;
				if (seam < best_in)
				{
					best_in = seam;
					pressed = true;
				}
			}
			if (best >= 0 && best_in > -0.004f)
			{
				const drystone_t *stone = &wall->stones[best];
				float small = fminf(stone->radius_x, stone->radius_y);
				float t = clamp_unit(best_in / small);
				float profile;
				float stone_height;
				float surface;
				float pits = 0.0f;
				float stone_color[3];

				// Its face: a river stone's a round dome; limestone's flatter,
				// its edges broken off steeper, its face in facets
				if (stone->limestone)
				{
					profile = smooth_step(0.0f, 0.45f, t);
					profile = profile * (0.85f + 0.15f * t);
					{
						int facet_x;
						int facet_y;

						// (broken in facets, their edges soft: no lines)
						surface = smooth_facets(u, v, (int)fmaxf(roundf(meters / 0.07f), 8.0f), 0.5f, 6.0f, meters, stone->seed, &facet_x, &facet_y);
					}
					// Its pores: holes eaten into it, of every size, in clusters
					{
						float holes = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 16.0f), 3, 0.6f, stone->seed + 9u)
							+ 0.35f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.4f), 4.0f), 2, 0.5f, stone->seed + 11u);

						pits = smooth_step(0.42f, 0.6f, holes);
					}
					surface += 0.005f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.025f), 16.0f), 5, 0.62f, stone->seed + 13u) - 0.005f * pits;
				}
				else
				{
					profile = sqrtf(fmaxf(1.0f - (1.0f - t) * (1.0f - t), 0.0f));
					surface = 0.0022f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), 4, 0.6f, stone->seed + 13u);
				}
				// (it sinks a little into the earth at its edge; its face leans)
				stone_height = stone->height * profile - 0.006f + surface + (stone->tilt_x * best_dx + stone->tilt_y * best_dy) * profile;
				// (a seam where two stones press together: shallow, not a
				// gully down to the grit)
				// (its dome by its own outline, the seam only a narrow groove
				// along where the two meet)
				if (pressed)
				{
					float own_t = clamp_unit(own_in / small);
					float own_profile = stone->limestone ? smooth_step(0.0f, 0.45f, own_t) * (0.85f + 0.15f * own_t)
						: sqrtf(fmaxf(1.0f - (1.0f - own_t) * (1.0f - own_t), 0.0f));
					float groove = 1.0f - smooth_step(0.0f, 0.009f, best_in);

					stone_height = stone->height * own_profile - 0.006f + surface + (stone->tilt_x * best_dx + stone->tilt_y * best_dy) * own_profile
						- 0.009f * groove;
				}
				// (the stone wherever it is, over the grit even at its very
				// edge: the joints only as wide as the gaps between stones)
				height = best_in > 0.0015f ? fmaxf(stone_height, earth_height + 0.0008f) : fmaxf(earth_height, stone_height);
				// Its color: its kind's, its tone and warmth, speckled; its
				// rim, down in the earth, shaded
				if (stone->limestone)
				{
					stone_color[0] = 0.62f;
					stone_color[1] = 0.60f;
					stone_color[2] = 0.56f;
				}
				else
				{
					stone_color[0] = 0.47f;
					stone_color[1] = 0.465f;
					stone_color[2] = 0.44f;
				}
				{
					// Its grains (a river stone's crystals, limestone's grit),
					// its mottle, a quartz vein through some river stones,
					// earth stains on its lower part, the weather's paler top
					cells_t grain = tiling_cells(u, v, speckle_cells, 0.95f, stone->seed + 17u);
					float grain_tone = hash_unit(grain.cell_x, grain.cell_y, stone->seed + 18u);
					float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.12f), 4.0f), 4, 0.55f, stone->seed + 19u);
					// (a vein: a band straight across the stone, a little
					// wavering, its edges soft)
					float vein_angle = (float)(stone->seed >> 8 & 255u) / 255.0f * PI_F;
					float vein_across = best_dx * cosf(vein_angle) + best_dy * sinf(vein_angle)
						- ((float)(stone->seed >> 16 & 255u) / 255.0f - 0.5f) * fminf(stone->radius_x, stone->radius_y)
						+ 0.004f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 2, 0.5f, stone->seed + 21u);
					float vein_width = 0.002f + 0.004f * (float)(stone->seed >> 24 & 255u) / 255.0f;
					float vein = !stone->limestone && (stone->seed & 7u) == 0u ? smooth_step(vein_width + 0.0015f, vein_width, fabsf(vein_across)) : 0.0f;
					float down = clamp_unit(best_dy / fmaxf(stone->radius_y, 1e-4f) * 0.5f + 0.5f);
					float stain = smooth_step(0.45f, 1.0f, down) * 0.3f;
					float warm[3] = { 1.0f + 0.05f * stone->warmth, 1.0f, 1.0f - 0.05f * stone->warmth + 0.03f };
					// (weathered patches, darker gray: the rain's, the old
					// lichen's, blotches of every size)
					float weather = smooth_step(-0.05f, 0.4f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.04f), 8.0f), 4, 0.62f, stone->seed + 31u)
						+ 0.3f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 4.0f), 2, 0.5f, stone->seed + 33u));
					// (speckles: a river stone's dark and pale crystals, small
					// lichen dots)
					cells_t dot = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.008f), 32.0f), 0.95f, stone->seed + 35u);
					float dot_there = hash_unit(dot.cell_x, dot.cell_y, stone->seed + 36u);
					float dots = dot_there < 0.25f ? smooth_step(0.42f, 0.2f, dot.nearest) : 0.0f;
					float dot_light = hash_unit(dot.cell_x, dot.cell_y, stone->seed + 37u) < 0.55f ? 1.0f : -1.0f;
					float grit = stone->limestone ? 0.32f : 0.4f;
					float crumbly = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.012f), 16.0f), 3, 0.6f, stone->seed + 27u);

					for (int k = 0; k < 3; k++)
					{
						float stain_color = k == 0 ? 0.85f : (k == 1 ? 0.78f : 0.68f);

						stone_color[k] *= stone->tone * warm[k] * (1.0f + 0.22f * mottle)
							* (1.0f - grit * 0.5f + grit * grain_tone) * (1.0f - 0.55f * pits) * (1.0f + (stone->limestone ? 0.4f : 0.25f) * crumbly);
						// (the weathered crust grayer, not only darker)
						stone_color[k] = mix_float(stone_color[k], (k == 0 ? 0.42f : (k == 1 ? 0.415f : 0.40f)) * stone->tone, weather * 0.45f);
						stone_color[k] *= 1.0f - 0.12f * weather;
						stone_color[k] *= 1.0f + 0.22f * dots * dot_light;
						stone_color[k] = mix_float(stone_color[k], 0.78f, vein * 0.55f);
						stone_color[k] *= mix_float(1.0f, stain_color, stain) * (1.0f + 0.08f * (1.0f - down));
					}
				}
				// Lichen on its face, patchy (gray-white, a few yellow-green)
				if (stone->lichen > 0.0f)
				{
					float lobes = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.025f), 16.0f), 4, 0.6f, stone->seed + 23u)
						+ 0.4f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 4.0f), 2, 0.5f, stone->seed + 25u);
					// (finer on the smooth river stones: a crust of small
					// spots, not patches)
					float fine = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.01f), 32.0f), 3, 0.6f, stone->seed + 24u);
					float cover = smooth_step(0.6f - stone->lichen, 0.66f - stone->lichen, stone->limestone ? lobes : lobes * 0.5f + fine * 0.8f)
						* smooth_step(0.08f, 0.3f, t);
					float yellow = smooth_step(0.45f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), 2, 0.5f, stone->seed + 29u));
					float lichen_color[3] = { mix_float(0.74f, 0.66f, yellow), mix_float(0.74f, 0.64f, yellow), mix_float(0.69f, 0.36f, yellow) };

					for (int k = 0; k < 3; k++)
					{
						stone_color[k] = mix_float(stone_color[k], lichen_color[k], cover * (stone->limestone ? 0.6f : 0.45f));
					}
					height += cover * 0.0005f;
					roughness = mix_float(roughness, 0.92f, cover);
				}
				// (its edge rounding down into the joint, a centimeter or two)
				rim = (1.0f - smooth_step(0.0f, 0.016f, best_in)) * (pressed ? 0.75f : 1.0f);
				if (best_in > 0.0015f || stone_height >= earth_height)
				{
					for (int k = 0; k < 3; k++)
					{
						color[k] = stone_color[k] * (1.0f - 0.25f * rim * rim);
					}
					roughness = stone->limestone ? 0.85f : 0.62f;
				}
			}
			// A little moss in the earth, along the stones
			{
				float moss = smooth_step(0.35f, 0.55f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.1f), 4.0f), 3, 0.5f, settings->seed + 31u));

				if (height <= earth_height + 0.0005f && moss > 0.0f)
				{
					float moss_color[3] = { 0.16f, 0.2f, 0.07f };

					for (int k = 0; k < 3; k++)
					{
						color[k] = mix_float(color[k], moss_color[k] * (0.8f + 0.4f * (crumbs * 0.5f + 0.5f)), moss * 0.6f);
					}
				}
			}
			field->height[index] = height;
			field->roughness[index] = roughness;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color[k];
			}
		}
	}
	(void)pixel_meters;
	free(wall);
	shade_hollows(field, 3, 0.008f, 0.45f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// A coursed stone wall: limestone roughly squared, laid in courses of
// their own heights, blocks of every length along each, here and there two
// thin ones one on the other in a course; the faces hammered rough, their
// edges pitched off round, a little proud of the mortar; lime mortar with
// its grit in the joints, set back. Repeats both ways (the courses fill its
// height exactly, the blocks each course's width)

#define COURSED_MAX_COURSES 48
#define COURSED_MAX_BLOCKS 80

typedef struct
{
	float x0;                          // along (meters, from the course's start; the last ends at the picture's width)
	float x1;
	int split;                         // 0 one stone; 1 two, one on the other, split at split_at (of the course's height)
	float split_at;
	int tall;                          // 1: it stands two courses high (over the next course's stones there)
	uint32_t seed;
} coursed_block_t;

typedef struct
{
	float y0;                          // down the picture (meters)
	float y1;
	int block_count;
	coursed_block_t blocks[COURSED_MAX_BLOCKS];
} coursed_course_t;

typedef struct
{
	int course_count;
	coursed_course_t courses[COURSED_MAX_COURSES];
} coursed_wall_t;

// Fills a course from x0 to x1 (meters, may run past the picture's width)
// with stones: mostly middling, some long, a few near square, none
// narrower than the course is high; the long ones on an even course may
// stand two courses high
static void coursed_fill(coursed_course_t *course, int course_index, int may_stand_tall, float x0, float x1, float meters, uint32_t *draw)
{
	float h = course->y1 - course->y0;
	float width = x1 - x0;
	float lengths[COURSED_MAX_BLOCKS];
	float sum = 0.0f;
	int n = 0;
	int first = course->block_count;

	if (width < 0.35f * h)
	{
		return;
	}
	if (width < 1.6f * h)
	{
		lengths[n++] = width;
		sum = width;
	}
	else
	{
		while (sum < width && n < COURSED_MAX_BLOCKS - first)
		{
			lengths[n] = drystone_next(draw) < 0.2f ? h * (1.0f + 0.3f * drystone_next(draw))
				: h * (1.3f + 0.6f * drystone_next(draw) * drystone_next(draw) + 0.9f * drystone_next(draw));
			sum += lengths[n];
			n++;
		}
		// (the last one, if it would come out short, given to the one
		// before it)
		if (n > 1 && lengths[n - 1] - (sum - width) < 0.8f * h)
		{
			sum -= lengths[n - 1];
			n--;
		}
	}
	{
		float x = x0;

		for (int i = 0; i < n; i++)
		{
			coursed_block_t *block = &course->blocks[first + i];
			float length = lengths[i] * width / sum;

			// (its start brought round into the picture's width: a
			// stone is looked for a width either side, no further)
			block->x0 = x - meters * floorf(x / meters);
			block->x1 = block->x0 + length;
			x += length;
			block->split = drystone_next(draw) < 0.0f ? 1 : 0;
			block->tall = (may_stand_tall && length > 2.0f * h && length < 3.2f * h && drystone_next(draw) < 0.18f) ? 1 : 0;
			if (block->tall)
			{
				block->split = 0;
			}
			block->split_at = 0.38f + 0.24f * drystone_next(draw);
			block->seed = hash_u32(*draw + (uint32_t)(course_index * 131 + first + i));
		}
	}
	course->block_count = first + n;
}

static void coursed_lay(coursed_wall_t *wall, float meters, float course_height, uint32_t seed)
{
	uint32_t draw = seed * 9176u + 7u;
	float heights[COURSED_MAX_COURSES];
	float total = 0.0f;
	int count = 0;

	while (total < meters && count < COURSED_MAX_COURSES)
	{
		heights[count] = course_height * (0.75f + 0.6f * drystone_next(&draw));
		total += heights[count];
		count++;
	}
	// (scaled to fill the picture's height exactly: it repeats down it)
	{
		float y = 0.0f;

		for (int c = 0; c < count; c++)
		{
			coursed_course_t *course = &wall->courses[c];
			// (a tall stone only on the even courses, not the last: two
			// never stack, and none runs past the picture's bottom)
			int may_stand_tall = c % 2 == 0 && c < count - 1;
			const coursed_course_t *above = c > 0 ? &wall->courses[c - 1] : NULL;
			int talls[COURSED_MAX_BLOCKS];
			int tall_count = 0;

			course->y0 = y;
			y += heights[c] * meters / total;
			course->y1 = c == count - 1 ? meters : y;
			course->block_count = 0;
			for (int b = 0; above != NULL && b < above->block_count; b++)
			{
				if (above->blocks[b].tall)
				{
					talls[tall_count++] = b;
				}
			}
			if (tall_count == 0)
			{
				float start = drystone_next(&draw) * meters;

				coursed_fill(course, c, may_stand_tall, start, start + meters, meters, &draw);
			}
			else
			{
				// (the stones round the tall ones above, which reach down
				// through this course: from the first one's end, round the
				// picture, back to its start)
				float start = above->blocks[talls[0]].x1;
				float at = start;

				for (int t = 1; t <= tall_count; t++)
				{
					const coursed_block_t *tall = &above->blocks[talls[t % tall_count]];
					float tall_x0 = tall->x0;
					float tall_x1 = tall->x1;

					while (tall_x0 < at - 1e-5f)
					{
						tall_x0 += meters;
						tall_x1 += meters;
					}
					coursed_fill(course, c, may_stand_tall, at, tall_x0, meters, &draw);
					at = tall_x1;
				}
			}
		}
	}
	wall->course_count = count;
}

// Signed distance to a rounded box's edge (negative inside), from its
// middle by dx, dy, its half sizes, its corners' radius
static float coursed_box_distance(float dx, float dy, float half_x, float half_y, float radius)
{
	float qx = fabsf(dx) - half_x + radius;
	float qy = fabsf(dy) - half_y + radius;
	float outside = sqrtf(fmaxf(qx, 0.0f) * fmaxf(qx, 0.0f) + fmaxf(qy, 0.0f) * fmaxf(qy, 0.0f));

	return outside + fminf(fmaxf(qx, qy), 0.0f) - radius;
}

// A crumpled surface, piecewise flat: at each point the lowest of the planes
// of the cells round it (each cell a plane through its point, tilted its
// own way), so the facets meet in sharp creases and nothing steps; cells
// across the picture, tilt the planes' slope, its height (meters)
static float crumpled(float u, float v, int cells_x, int cells_y, float tilt, float meters, uint32_t seed)
{
	float cx = u * (float)cells_x;
	float cy = v * (float)cells_y;
	int ix = (int)floorf(cx);
	int iy = (int)floorf(cy);
	float lowest = 1e9f;

	for (int dy = -2; dy <= 2; dy++)
	{
		for (int dx = -2; dx <= 2; dx++)
		{
			int gx = wrap_index(ix + dx, cells_x);
			int gy = wrap_index(iy + dy, cells_y);
			float px = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.8f;
			float py = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.8f;
			float slope_x = (hash_unit(gx, gy, seed + 2u) - 0.5f) * 2.0f * tilt;
			float slope_y = (hash_unit(gx, gy, seed + 3u) - 0.5f) * 2.0f * tilt;
			// (each plane up from its point: the cell's own the lowest there)
			float d2 = (cx - px) * (cx - px) + (cy - py) * (cy - py);
			float plane = slope_x * (cx - px) + slope_y * (cy - py) + 0.25f * d2;

			lowest = fminf(lowest, plane);
		}
	}
	return lowest * meters / (float)cells_y;
}

static float stretched_noise(float u, float v, int across, int down, int octaves, uint32_t seed);
static float staggered_noise(float u, float v, int across, int down, int octaves, uint32_t seed);
static void sharpen_color(field_t *field, int passes, float amount);

static bool make_coursed(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	coursed_wall_t *wall = malloc(sizeof(coursed_wall_t));
	float joint = 0.011f;
	// The stones' own colors: pale limestone, cream, buff, a cool gray, a
	// weathered gray brown (each stone between two of them)
	static const float beds[6][3] =
	{
		{ 0.88f, 0.85f, 0.785f }, { 0.85f, 0.80f, 0.70f }, { 0.80f, 0.725f, 0.60f },
		{ 0.785f, 0.76f, 0.70f }, { 0.715f, 0.68f, 0.61f }, { 0.87f, 0.835f, 0.76f }
	};

	if (wall == NULL)
	{
		return false;
	}
	coursed_lay(wall, meters, 0.15f, settings->seed);
	printf("  %d courses\n", wall->course_count);
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float px = u * meters;
			float py = v * meters;
			int index = y * size + x;
			// (the edges ragged: pitched off by hand, a few millimeters
			// in and out, and here and there a bigger bite)
			float ragged = 0.004f * (tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.025f), 16.0f), 3, 0.6f, settings->seed + 3u) - 0.1f)
				+ 0.008f * smooth_step(0.15f, 0.55f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.09f), 8.0f), 3, 0.55f, settings->seed + 5u));
			// The mortar: lime, its grit and small stones in it, set back
			float grit_noise = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.01f), 32.0f), 3, 0.6f, settings->seed + 7u);
			cells_t grain = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.006f), 64.0f), 0.95f, settings->seed + 9u);
			float grain_tone = hash_unit(grain.cell_x, grain.cell_y, settings->seed + 10u);
			float grain_dome = sqrtf(fmaxf(1.0f - grain.nearest * grain.nearest * 2.2f, 0.0f));
			// (its gravel: small rounded stones in it, a few millimeters to a
			// centimeter, standing out of it)
			cells_t pebble = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.01f), 64.0f), 0.95f, settings->seed + 13u);
			float pebble_there = hash_unit(pebble.cell_x, pebble.cell_y, settings->seed + 14u);
			float pebble_size = 0.15f + 0.45f * powf(hash_unit(pebble.cell_x, pebble.cell_y, settings->seed + 15u), 2.0f);
			float pebble_dome = pebble_there < 0.65f ? sqrtf(fmaxf(1.0f - (pebble.nearest / pebble_size) * (pebble.nearest / pebble_size), 0.0f)) : 0.0f;
			float pebble_tone = hash_unit(pebble.cell_x, pebble.cell_y, settings->seed + 16u);
			float mortar_height = -0.0055f + 0.001f * grit_noise + 0.0006f * grain_dome + 0.0012f * pebble_dome * pebble_size * 2.0f;
			float color[3] = { 0.80f, 0.745f, 0.645f };
			float height = mortar_height;
			float roughness = 0.95f;
			int c = 0;
			// (the wall's weather over all of it: broad stains, and rain's
			// faint streaks down it)
			float weather = tiling_fractal(u, v, 4, 4, 0.55f, settings->seed + 41u);
			float rain = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.10f), 8.0f), (int)fmaxf(roundf(meters / 0.9f), 2.0f), 3, settings->seed + 43u);
			float lime = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.13f), 8.0f), 4, 0.6f, settings->seed + 45u);
			float dust = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.004f), 64.0f), 2, 0.6f, settings->seed + 47u);

			for (int k = 0; k < 3; k++)
			{
				// (lime: pale, its sand faint; a few gravel stones in it,
				// some dark)
				color[k] *= (0.90f + 0.13f * grain_tone) * (0.95f + 0.06f * grain_dome);
				// (patches of it dirtier, others washed pale)
				color[k] *= 1.0f + (0.20f + 0.04f * (float)k) * lime + 0.12f * dust;
				// (the pebbles: limestone mostly, a few gray)
				if (pebble_dome > 0.0f)
				{
					float pebble_color = pebble_tone < 0.10f ? 0.50f : (0.62f + 0.25f * pebble_tone);

					color[k] = mix_float(color[k], pebble_color * (k == 2 ? 0.90f : 1.0f), 0.65f * smooth_step(0.0f, 0.25f, pebble_dome));
					// (its rim in the lime, a hair darker)
					color[k] *= 1.0f - 0.12f * smooth_step(0.25f, 0.0f, pebble_dome) * (pebble_dome > 0.0f ? 1.0f : 0.0f);
				}
			}
			while (c < wall->course_count - 1 && py >= wall->courses[c].y1)
			{
				c++;
			}
			// Its stone: the block in its course whose span holds it (the
			// course's blocks wrap round the picture's width)
			{
				const coursed_block_t *block = NULL;
				float block_x0 = 0.0f;
				float block_x1 = 0.0f;
				float y0 = wall->courses[c].y0;
				float y1 = wall->courses[c].y1;

				// (the course above first: a tall stone of it reaches down here)
				for (int pass = 0; pass < 2 && block == NULL; pass++)
				{
					int from = pass == 0 ? c - 1 : c;
					const coursed_course_t *course;

					if (from < 0)
					{
						continue;
					}
					course = &wall->courses[from];
					for (int b = 0; b < course->block_count && block == NULL; b++)
					{
						if (pass == 0 && !course->blocks[b].tall)
						{
							continue;
						}
						for (int w = -1; w <= 1; w++)
						{
							float x0 = course->blocks[b].x0 + (float)w * meters;
							float x1 = course->blocks[b].x1 + (float)w * meters;

							if (px >= x0 && px < x1)
							{
								block = &course->blocks[b];
								block_x0 = x0;
								block_x1 = x1;
								y0 = course->y0;
								y1 = course->blocks[b].tall ? wall->courses[from + 1].y1 : course->y1;
								break;
							}
						}
					}
				}
				if (block != NULL)
				{
					float distance;
					float half_x;
					float half_y;
					float middle_x;
					float middle_y;
					uint32_t stone_seed = block->seed;

					// (two thin stones: the upper or the lower)
					if (block->split)
					{
						float at = y0 + (y1 - y0) * block->split_at;

						if (py < at)
						{
							y1 = at;
						}
						else
						{
							y0 = at;
							stone_seed = hash_u32(stone_seed + 1u);
						}
					}
					middle_x = (block_x0 + block_x1) * 0.5f;
					middle_y = (y0 + y1) * 0.5f;
					half_x = (block_x1 - block_x0) * 0.5f - joint * 0.5f;
					half_y = (y1 - y0) * 0.5f - joint * 0.5f;
					{
						// (each its own shape: its corners rounder or squarer,
						// its sides a little out of true)
						float corner = fminf(half_x, half_y) * (0.15f + 0.4f * hash_unit((int)(stone_seed & 1023u), 1, stone_seed));
						float lean = (hash_unit((int)(stone_seed & 1023u), 2, stone_seed) - 0.5f) * 0.22f;
						// (not every stone fills its course: some a little
						// short of it, the mortar thicker over or under them;
						// and some narrower at one end, or their top slanting)
						float shrink_y = half_y * 0.05f * powf(hash_unit((int)(stone_seed & 1023u), 3, stone_seed), 2.0f);
						float shift_y = (hash_unit((int)(stone_seed & 1023u), 9, stone_seed) - 0.5f) * shrink_y * 1.6f;
						float shrink_end = (hash_unit((int)(stone_seed & 1023u), 4, stone_seed) - 0.3f) * joint * 1.5f;
						float taper = (hash_unit((int)(stone_seed & 1023u), 10, stone_seed) - 0.5f) * 0.4f;
						float slant = (hash_unit((int)(stone_seed & 1023u), 11, stone_seed) - 0.5f) * 0.16f;
						float dx = px - middle_x + lean * (py - middle_y);
						float dy = py - middle_y - shift_y + slant * (px - middle_x);
						// (kept inside its own place: leaning, slanting or tapering, it
						// gives up as much as it would push into its neighbors)
						float local_half_y = (half_y - shrink_y - 0.35f * fabsf(slant) * fminf(half_x, 3.0f * half_y)) * (1.0f - fabsf(taper) * 0.2f + taper * 0.2f * (px - middle_x) / fmaxf(half_x, 1e-4f));

						distance = coursed_box_distance(dx, dy, half_x - fmaxf(shrink_end, 0.0f) - 0.7f * fabsf(lean) * half_y, fmaxf(local_half_y, half_y * 0.4f), corner) + ragged;
						// (a corner knocked off at a slant, on some: the stone
						// a trapezoid or a pentagon)
						{
							uint32_t cut = stone_seed >> 12;

							if ((cut & 1u) == 0u)
							{
								float sx = (cut & 4u) ? 1.0f : -1.0f;
								float sy = (cut & 8u) ? 1.0f : -1.0f;
								float depth = 0.85f + 0.2f * (float)((cut >> 4) & 15u) / 15.0f;
								float plane = (dx * sx / fmaxf(half_x, 1e-4f) * 0.5f + dy * sy / fmaxf(half_y, 1e-4f)) - depth * 1.2f;

								distance = fmaxf(distance, plane * half_y * 0.7f);
							}
						}
					}
					// (the mortar's shade right under a stone's edge: the
					// stone stands out over it)
					if (distance >= 0.0f && distance < 0.009f)
					{
						// (and here and there a void: the mortar not filled up
						// to the stone, a dark gap in its shadow)
						float gap = smooth_step(-0.05f, 0.55f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.16f), 8.0f), 3, 0.5f, settings->seed + 31u))
							* smooth_step(0.009f, 0.002f, distance);
						float shade = (1.0f - 0.12f * fmaxf(1.0f - distance / 0.006f, 0.0f) * fmaxf(1.0f - distance / 0.006f, 0.0f)) * (1.0f - 0.32f * gap);

						height -= 0.0008f * gap;

						for (int k = 0; k < 3; k++)
						{
							color[k] *= shade;
						}
					}
					if (distance < 0.0f)
					{
						float in = -distance;
						float small = fminf(half_x, half_y);
						float t = clamp_unit(in / 0.016f);
						float pitched = sqrtf(fmaxf(1.0f - (1.0f - t) * (1.0f - t), 0.0f));
						// Its face: hammered rough (dents of a few millimeters,
						// in clusters), broken in shallow facets, a little
						// domed and tilted
						int facet_x;
						int facet_y;
						// (crisp: broken planes meeting in sharp creases, as
						// hammered limestone is, at three sizes)
						float facets = 0.4f * smooth_facets(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 0.5f, 10.0f, meters, stone_seed, &facet_x, &facet_y)
							+ 0.35f * smooth_facets(u, v, (int)fmaxf(roundf(meters / 0.015f), 16.0f), 0.6f, 20.0f, meters, stone_seed + 5u, &facet_x, &facet_y)
							+ 0.45f * smooth_facets(u, v, (int)fmaxf(roundf(meters / 0.006f), 32.0f), 0.7f, 20.0f, meters, stone_seed + 6u, &facet_x, &facet_y);
						float hammered = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.009f), 32.0f), 4, 0.62f, stone_seed + 11u);
						float tilt = (hash_unit((int)(stone_seed & 1023u), 5, stone_seed) - 0.5f) * 0.03f * (px - middle_x)
							+ (hash_unit((int)(stone_seed & 1023u), 6, stone_seed) - 0.5f) * 0.03f * (py - middle_y);
						float pits = smooth_step(0.5f, 0.68f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 3, 0.6f, stone_seed + 13u));
						// (the facets mostly by the edges, where it was pitched off; its
						// middle the bed's flatter face)
						// (and conchoidal scars: shallow scoops broken off its face)
						cells_t scar = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.035f), 16.0f), 0.9f, stone_seed + 21u);
						float scar_there = hash_unit(scar.cell_x, scar.cell_y, stone_seed + 22u) < 0.35f ? 1.0f : 0.0f;
						float scoop = scar_there * smooth_step(0.5f, 0.15f, scar.nearest) * (1.0f - scar.nearest * scar.nearest);
						// (the hammered limestone's crumpled skin: sharp ridges
						// and hollows of a few centimeters and of millimeters,
						// lit crisp)
						float ridges = 0.0f;

						{
							float amplitude = 1.0f;
							float total = 0.0f;
							int cells = (int)fmaxf(roundf(meters / 0.09f), 8.0f);

							for (int o = 0; o < 3; o++)
							{
								float n = tiling_noise(u, v, cells << o, o & 1, stone_seed + 61u + (uint32_t)o * 17u);

								ridges += amplitude * (1.0f - 2.0f * fabsf(n));
								total += amplitude;
								amplitude *= 0.55f;
							}
							ridges /= total;
						}
						// (valleys from one, ridges from another turned over)
						// (mostly fine: crumpled like paper, many small planes;
						// a few broad ones under them)
						float crumple = 0.3f * crumpled(u, v, (int)fmaxf(roundf(meters / 0.08f), 8.0f), (int)fmaxf(roundf(meters / 0.04f), 16.0f), 0.4f, meters, stone_seed + 71u)
							- 0.6f * crumpled(u, v, (int)fmaxf(roundf(meters / 0.04f), 8.0f), (int)fmaxf(roundf(meters / 0.018f), 16.0f), 0.5f, meters, stone_seed + 72u)
							+ 1.1f * crumpled(u, v, (int)fmaxf(roundf(meters / 0.024f), 16.0f), (int)fmaxf(roundf(meters / 0.011f), 32.0f), 0.6f, meters, stone_seed + 73u)
							- 0.9f * crumpled(u, v, (int)fmaxf(roundf(meters / 0.011f), 32.0f), (int)fmaxf(roundf(meters / 0.0065f), 64.0f), 0.6f, meters, stone_seed + 75u)
							+ 0.6f * crumpled(u, v, (int)fmaxf(roundf(meters / 0.0035f), 64.0f), (int)fmaxf(roundf(meters / 0.0035f), 64.0f), 0.55f, meters, stone_seed + 74u);
						// Its big faces: 3 to 6 planes, each leaning its own way
						// from round the stone's middle; the stone where all of
						// them are (the lowest), so they meet in sharp ridges
						// (a spalled block's few broad faces)
						float broad = 1e9f;
						float face_light = 0.0f;
						float face_tone = 0.0f;

						{
							int planes = 7 + (int)(hash_unit((int)(stone_seed & 1023u), 40, stone_seed) * 5.0f);
							// (warped: the faces' edges wander, not straight
							// spokes round the middle)
							float lx = (px - middle_x) / fmaxf(half_x, 1e-4f)
								+ 0.25f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 2, 0.5f, stone_seed + 91u);
							float ly = (py - middle_y) / fmaxf(half_y, 1e-4f)
								+ 0.25f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 2, 0.5f, stone_seed + 93u);

							for (int q = 0; q < planes; q++)
							{
								float angle = ((float)q + 0.7f * hash_unit(q, 41, stone_seed)) / (float)planes * 2.0f * PI_F;
								float lean = 0.8f + 1.2f * hash_unit(q, 42, stone_seed);
								float lift = 0.15f * (hash_unit(q, 43, stone_seed) - 0.5f);
								// (in units of the stone's smaller half size)
								float ox = 0.5f * (hash_unit(q, 47, stone_seed) - 0.5f);
								float oy = 0.5f * (hash_unit(q, 48, stone_seed) - 0.5f);
								float h = lift + 0.55f - lean * 0.5f * (cosf(angle) * (lx - ox) + sinf(angle) * (ly - oy));

								if (h < broad)
								{
									broad = h;
									// (the face's own light, as a photograph's: leaning
									// to the upper left, lit; away, in shade)
									face_light = lean * (-0.7f * cosf(angle) - 0.7f * sinf(angle)) * 0.5f;
									face_tone = hash_unit(q, 46, stone_seed) - 0.5f;
								}
							}
							// (and a top plane, its face's flat middle)
							{
								float top_face = 0.45f + 0.1f * hash_unit(9, 44, stone_seed) + 0.05f * lx * (hash_unit(9, 45, stone_seed) - 0.5f);

								if (top_face < broad)
								{
									broad = top_face;
									face_light = 0.1f;
									face_tone = 0.0f;
								}
							}
							// (a big stone no more domed than the others, or its rim
							// would sink under the mortar)
							broad *= fminf(fminf(half_x, half_y), 0.075f) * 0.13f;
						}
						float stone_height = broad + 0.0005f * ridges + 0.32f * crumple + 0.005f * pitched - 0.0035f + tilt * 0.5f + facets * 0.15f + 0.0004f * hammered - 0.002f * pits
							- 0.0012f * scoop;
						// Its color: white to cream, ochre stains, grayer
						// weathered patches, the hammer's fresh light dents,
						// its edges a little shaded down into the joint
						float tone = 0.88f + 0.14f * hash_unit((int)(stone_seed & 1023u), 7, stone_seed);
						float ochre_amount = hash_unit((int)(stone_seed & 1023u), 8, stone_seed);
						float ochre = (ochre_amount > 0.72f ? 0.15f + 0.75f * smooth_step(-0.1f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.08f), 8.0f), 3, 0.55f, stone_seed + 15u)) : 0.0f)
							+ 0.5f * smooth_step(0.0f, -0.0015f, 0.32f * crumple) * smooth_step(0.1f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 3, 0.55f, stone_seed + 16u));
						float gray = smooth_step(0.2f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 3, 0.6f, stone_seed + 17u));
						float speck = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0025f), 64.0f), 3, 0.65f, stone_seed + 19u);
						float base[3];
						// (its bed's faint layers, along it; its patina, gray and
						// brown, in blotches; black lichen's specks on some)
						float mix_bed = hash_unit((int)(stone_seed & 1023u), 50, stone_seed);
						int bed_a = (int)(hash_unit((int)(stone_seed & 1023u), 51, stone_seed) * 5.999f);
						int bed_b = (int)(hash_unit((int)(stone_seed & 1023u), 52, stone_seed) * 5.999f);
						float aged = hash_unit((int)(stone_seed & 1023u), 53, stone_seed);
						float layered = hash_unit((int)(stone_seed & 1023u), 54, stone_seed);
						float layers = staggered_noise(u, v + 0.004f / meters * tiling_noise(u, v, (int)fmaxf(roundf(meters / 0.07f), 8.0f), 0, stone_seed + 101u),
							(int)fmaxf(roundf(meters / 0.22f), 4.0f), (int)fmaxf(roundf(meters / 0.016f), 16.0f), 3, stone_seed + 103u);
						float patina = smooth_step(-0.15f, 0.55f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.075f), 8.0f), 5, 0.62f, stone_seed + 105u) + 0.35f * (aged - 0.5f));
						float lichen = smooth_step(0.40f, 0.62f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.011f), 32.0f), 3, 0.6f, stone_seed + 107u)
							+ 0.35f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.10f), 8.0f), 2, 0.5f, stone_seed + 109u) + 0.45f * (aged - 0.80f));
						// (the spall's creases: thin dark lines winding over its
						// face where its little planes meet, some of them)
						float crease = 0.0f;

						{
							float warp_u = u + 0.004f / meters * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 2, 0.5f, stone_seed + 81u);
							float warp_v = v + 0.004f / meters * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 2, 0.5f, stone_seed + 83u);
							int cells = (int)fmaxf(roundf(meters / 0.028f), 32.0f);
							int crease_x;
							int crease_y;
							float edge = tiling_cell_edge(warp_u, warp_v, cells, 0.9f, stone_seed + 85u, &crease_x, &crease_y) * meters / (float)cells;
							float some = hash_unit(crease_x, crease_y, stone_seed + 86u) < 0.4f ? 0.6f + 0.4f * hash_unit(crease_x, crease_y, stone_seed + 87u) : 0.0f;

							crease = some * smooth_step(0.0012f, 0.0002f, edge);
						}
						float stain[3] = { 0.80f, 0.60f, 0.36f };

						(void)small;
						for (int k = 0; k < 3; k++)
						{
							base[k] = mix_float(beds[bed_a][k], beds[bed_b][k], mix_bed);
						}
						// (down to the mortar over its last few millimeters, not a
						// step a pixel wide)
						height = mix_float(mortar_height, fmaxf(stone_height, mortar_height + 0.0005f), smooth_step(0.0f, 0.006f, in));
						for (int k = 0; k < 3; k++)
						{
							float value = mix_float(base[k], stain[k], ochre * 0.45f) * tone;

							value *= 1.0f - 0.03f * gray;
							value *= 1.0f + 0.16f * speck + 0.12f * hammered;
							value *= 1.0f - 0.35f * pits;
							value *= 1.0f - 0.05f * crease;
							value *= 1.0f + (0.04f + 0.11f * layered) * layers;
							value *= 1.0f - (0.17f + 0.025f * (float)k) * patina;
							value *= 1.0f - 0.34f * lichen;
							// (dirt in its hollows, its ridges rubbed clean)
							value *= 1.0f + 0.13f * fminf(fmaxf(0.32f * crumple / 0.0020f, -1.0f), 1.0f);
							value *= 1.0f + 0.03f * fminf(fmaxf(face_light, -1.0f), 1.0f) + 0.03f * face_tone;
							value *= 1.0f + 0.05f * scoop;
							value *= 1.0f - 0.03f * (1.0f - t) * (1.0f - t);
							// (lit from above, as a photograph is: its top a little
							// brighter, its underside in shade)
							value *= 1.0f - 0.07f * clamp_unit((py - middle_y) / fmaxf(half_y, 1e-4f) + 0.2f);
							color[k] = value;
						}
						roughness = 0.82f + 0.1f * pits;
					}
				}
			}
			for (int k = 0; k < 3; k++)
			{
				color[k] *= 1.0f + (0.16f + 0.02f * (float)k) * weather + 0.10f * rain;
			}
			field->height[index] = height;
			field->roughness[index] = roughness;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color[k];
			}
		}
	}
	free(wall);
	shade_hollows(field, 2, 0.003f, 0.12f);
	bake_light(field, settings->baked_light * 0.65f);
	sharpen_color(field, (int)fminf(fmaxf(0.008f / (meters / (float)size), 3.0f), 16.0f), 0.35f);
	sharpen_color(field, 1, 1.2f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Layered rock: beds of stone one on another (a mountain's limestone, a
// canyon's sandstone), each cut into blocks by joints across it; the
// blocks' edges worn round, their faces broken and grooved; moss in the
// crevices and on the ledges

#define STRATA_MAX_BEDS 512
#define STRATA_MAX_BLOCKS 96

typedef struct
{
	float bed_minimum;                 // meters
	float bed_maximum;
	float recess;                      // how far a bed may stand back (meters)
	float block_minimum;               // a block's width along its bed (meters)
	float block_maximum;
	float joint_lean;                  // the joints across a bed lean this much (of the bed's thickness)
	float round_minimum;               // the blocks' edges worn round (meters)
	float round_maximum;
	float gap;                         // the joints' width (meters)
	float gap_depth;                   // and depth
	float chunks;                      // how much the faces are broken into planes (0..1)
	float grooves;                     // soft beds worn hollow across (0..1: a canyon's)
	float varnish;                     // dark streaks down the face (0..1: a desert's)
	float cross_bedding;               // fine slanted lines within the beds (0..1)
	float moss;                        // 0..1
	float bed_colors[4][3];            // the beds' colors, one or another (multiplied with the color asked for)
	int bed_color_count;
} strata_style_t;

typedef struct
{
	float bottoms[STRATA_MAX_BEDS + 1];        // v of each bed's start (0..1), the last 1
	int count;
	float block_starts[STRATA_MAX_BEDS][STRATA_MAX_BLOCKS + 1];
	int block_counts[STRATA_MAX_BEDS];
	float recess[STRATA_MAX_BEDS];             // meters
	float hardness[STRATA_MAX_BEDS];           // 0..1
	int color[STRATA_MAX_BEDS];
	float tone[STRATA_MAX_BEDS];
} strata_t;

// The beds down the picture and the blocks along each, at random, filling
// it exactly (so it tiles)
static void strata_lay(strata_t *strata, const strata_style_t *style, float meters, uint32_t seed)
{
	float sum = 0.0f;
	float thickness[STRATA_MAX_BEDS];
	int count = 0;

	while (sum < meters && count < STRATA_MAX_BEDS)
	{
		float t = hash_unit(count, 0, seed);

		thickness[count] = style->bed_minimum + (style->bed_maximum - style->bed_minimum) * t * t;
		sum += thickness[count];
		count++;
	}
	strata->count = count;
	strata->bottoms[0] = 0.0f;
	for (int b = 0; b < count; b++)
	{
		strata->bottoms[b + 1] = strata->bottoms[b] + thickness[b] / sum;
	}
	strata->bottoms[count] = 1.0f;
	for (int b = 0; b < count; b++)
	{
		float widths[STRATA_MAX_BLOCKS];
		float along = 0.0f;
		int blocks = 0;
		float offset = hash_unit(b, 9, seed);

		while (along < meters && blocks < STRATA_MAX_BLOCKS)
		{
			float t = hash_unit(b, 100 + blocks, seed);

			widths[blocks] = style->block_minimum + (style->block_maximum - style->block_minimum) * t;
			along += widths[blocks];
			blocks++;
		}
		strata->block_counts[b] = blocks;
		strata->block_starts[b][0] = offset;
		for (int k = 0; k < blocks; k++)
		{
			strata->block_starts[b][k + 1] = strata->block_starts[b][k] + widths[k] / along;
		}
		strata->hardness[b] = hash_unit(b, 3, seed);
		strata->recess[b] = style->recess * (1.0f - strata->hardness[b]) * (0.4f + 0.6f * hash_unit(b, 4, seed));
		strata->color[b] = style->bed_color_count > 0 ? (int)(hash_unit(b, 5, seed) * (float)style->bed_color_count) % style->bed_color_count : 0;
		strata->tone[b] = 0.9f + 0.2f * hash_unit(b, 6, seed);
	}
}

// Gradient noise stretched: its own number of cells across and down (it
// still tiles): long along one way, short across it (grooves, streaks)
static float stretched_noise(float u, float v, int across, int down, int octaves, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 1.0f;
	float total = 0.0f;

	for (int o = 0; o < octaves; o++)
	{
		int ax = across << o;
		int dy = down << o;
		float px = u * (float)ax;
		float py = v * (float)dy;
		int ix = (int)floorf(px);
		int iy = (int)floorf(py);
		float fx = px - (float)ix;
		float fy = py - (float)iy;
		float dots[4];

		for (int k = 0; k < 4; k++)
		{
			int cx = wrap_index(ix + (k & 1), ax);
			int cy = wrap_index(iy + (k >> 1), dy);
			float angle = hash_unit(cx, cy, seed + (uint32_t)o * 977u) * 2.0f * PI_F;

			dots[k] = cosf(angle) * (fx - (float)(k & 1)) + sinf(angle) * (fy - (float)(k >> 1));
		}
		{
			float a = fade_curve(fx);
			float b = fade_curve(fy);
			float top = dots[0] + (dots[1] - dots[0]) * a;
			float bottom = dots[2] + (dots[3] - dots[2]) * a;

			sum += amplitude * (top + (bottom - top) * b) * 1.4f;
		}
		total += amplitude;
		amplitude *= 0.5f;
	}
	return sum / total;
}

// The same, each row of its lattice slid along by its own amount: the
// plain one is weakest on its lattice's lines, and where the cells are
// long and thin those lines stand in columns across the grain, faint
// stripes; slid row by row they fall nowhere twice
static float staggered_noise(float u, float v, int across, int down, int octaves, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 1.0f;
	float total = 0.0f;

	for (int o = 0; o < octaves; o++)
	{
		int ax = across << o;
		int dy = down << o;
		uint32_t octave_seed = seed + (uint32_t)o * 977u;
		float py = v * (float)dy;
		int iy = (int)floorf(py);
		float fy = py - (float)iy;
		float rows[2];

		for (int r = 0; r < 2; r++)
		{
			int cy = wrap_index(iy + r, dy);
			float px = u * (float)ax + hash_unit(cy, 77, octave_seed + 5u) * (float)ax;
			int ix = (int)floorf(px);
			float fx = px - (float)ix;
			float dots[2];

			for (int k = 0; k < 2; k++)
			{
				float angle = hash_unit(wrap_index(ix + k, ax), cy, octave_seed) * 2.0f * PI_F;

				dots[k] = cosf(angle) * (fx - (float)k) + sinf(angle) * (fy - (float)r);
			}
			rows[r] = dots[0] + (dots[1] - dots[0]) * fade_curve(fx);
		}
		sum += amplitude * (rows[0] + (rows[1] - rows[0]) * fade_curve(fy)) * 1.4f;
		total += amplitude;
		amplitude *= 0.5f;
	}
	return sum / total;
}

static int find_interval(const float *starts, int count, float value)
{
	int low = 0;
	int high = count - 1;

	while (low < high)
	{
		int middle = (low + high + 1) / 2;

		if (starts[middle] <= value)
		{
			low = middle;
		}
		else
		{
			high = middle - 1;
		}
	}
	return low;
}

// Moss: soft green cushions where the water and the soil gather (in the
// crevices, along the joints), in patches; strands of it fibrous, a few
// dead, yellow ones
static void grow_moss(field_t *field, const float *crevice, float amount, uint32_t seed)
{
	int size = field->size;

	if (amount <= 0.0f)
	{
		return;
	}
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float patches = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.5f), 2.0f), 4, 0.55f, seed + 1u);
			float edge = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.03f), 8.0f), 3, 0.6f, seed + 3u);
			float want = crevice[index] * 0.6f + patches * 1.2f + edge * 0.35f - (1.0f - amount) * 1.4f + 0.15f;
			float cover = smooth_step(0.0f, 0.2f, want);
			// Its strands: short fibers every which way, a few millimeters
			float fibers = stretched_noise(u, v, (int)fmaxf(roundf(field->meters / 0.004f), 16.0f),
				(int)fmaxf(roundf(field->meters / 0.0015f), 16.0f), 2, seed + 5u) * 0.5f
				+ stretched_noise(u, v, (int)fmaxf(roundf(field->meters / 0.0015f), 16.0f),
				(int)fmaxf(roundf(field->meters / 0.004f), 16.0f), 2, seed + 7u) * 0.5f;
			float cushion = smooth_step(0.0f, 0.5f, want) * 0.012f;
			float dead = smooth_step(0.55f, 0.75f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.04f), 8.0f), 2, 0.5f, seed + 9u));
			float hue = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.15f), 4.0f), 3, 0.5f, seed + 11u);
			float moss_color[3] =
			{
				0.30f + 0.06f * hue + 0.32f * dead,
				0.34f + 0.05f * hue + 0.22f * dead,
				0.10f + 0.02f * hue - 0.02f * dead,
			};
			float clumps = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.012f), 16.0f), 2, 0.6f, seed + 13u);
			float light = 0.7f + 0.25f * fibers + 0.3f * clumps;

			if (cover <= 0.0f)
			{
				continue;
			}
			field->height[index] += cover * (cushion + fibers * 0.0015f + clumps * 0.003f);
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = mix_float(field->color[index * 3 + k], moss_color[k] * light, cover);
			}
			field->roughness[index] = mix_float(field->roughness[index], 0.97f, cover);
		}
	}
}

// Parting k (the bottom of bed k, k any whole number: bed k + count is bed
// k a picture higher) at u: its v, moved along the picture by its own
// noise (a bed thicker here, thinner there, pinching out)
static float strata_parting(const strata_t *strata, int k, float u, uint32_t seed)
{
	int count = strata->count;
	int index = wrap_index(k, count);
	float lap = floorf((float)k / (float)count);
	float thin = fminf(strata->bottoms[index + 1] - strata->bottoms[index],
		strata->bottoms[wrap_index(index - 1, count) + 1] - strata->bottoms[wrap_index(index - 1, count)]);

	return strata->bottoms[index] + lap + 0.45f * thin * tiling_fractal(u, (float)index * 0.618f, 3, 2, 0.5f, seed + 43u);
}

static bool make_strata(const texture_settings_t *settings, const strata_style_t *style, field_t *field)
{
	int size = field->size;
	strata_t *strata = calloc(1, sizeof(strata_t));
	float *crevice = calloc((size_t)size * (size_t)size, sizeof(float));
	int chunk_cells = (int)fmaxf(roundf(field->meters / 0.18f), 4.0f);

	if (strata == NULL || crevice == NULL)
	{
		free(strata);
		free(crevice);
		return false;
	}
	strata_lay(strata, style, field->meters, settings->seed + 7u);
	// (the joints between the blocks: dust and grit, matte)
	fill_roughness(field, 0.9f);
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			// The beds wave a little across the picture
			float bend_v = v + (0.06f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.2f), 2.0f), 3, 0.5f, settings->seed + 11u)
				+ 0.012f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.15f), 4.0f), 2, 0.5f, settings->seed + 13u)) / field->meters;
			float wrapped_v = bend_v - floorf(bend_v);
			int bed = find_interval(strata->bottoms, strata->count, wrapped_v);
			// Each parting between beds wanders on its own along the picture
			// (a bed thicker here, thinner there, pinching out): the bed's two
			// partings moved, and the point's bed by them
			float bottom_v;
			float top_v;
			float bed_thickness;
			float across_bed;

			// (in v unwrapped: bed k's bottom is parting k, k counted on past
			// the picture's top and bottom, so the beds go on across them)
			for (int step = 0; step < 4; step++)
			{
				bottom_v = strata_parting(strata, bed, u, settings->seed);
				top_v = strata_parting(strata, bed + 1, u, settings->seed);
				if (wrapped_v < bottom_v)
				{
					bed--;
				}
				else if (wrapped_v > top_v)
				{
					bed++;
				}
				else
				{
					break;
				}
			}
			bed = wrap_index(bed, strata->count);
			bed_thickness = fmaxf(top_v - bottom_v, 1e-4f) * field->meters;
			across_bed = clamp_unit((wrapped_v - bottom_v) / fmaxf(top_v - bottom_v, 1e-6f));
			float to_top = across_bed * bed_thickness;
			float to_bottom = (1.0f - across_bed) * bed_thickness;
			// The joints across it, leaning, wandering
			float lean = style->joint_lean * (hash_unit(bed, 7, settings->seed) - 0.5f) * 2.0f * (across_bed - 0.5f) * bed_thickness / field->meters;
			float bend_u = u + lean + (0.02f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.25f), 4.0f), 2, 0.5f, settings->seed + 15u))
				/ field->meters;
			float along = bend_u - strata->block_starts[bed][0];
			int block;
			float to_left;
			float to_right;
			float edge;
			float round;
			float shoulder;
			float height;

			along -= floorf(along);
			along += strata->block_starts[bed][0];
			block = find_interval(strata->block_starts[bed], strata->block_counts[bed], along);
			to_left = (along - strata->block_starts[bed][block]) * field->meters;
			to_right = (strata->block_starts[bed][block + 1] - along) * field->meters;
			// How far from the block's nearest edge, ragged at a centimeter
			// (a soft minimum of the four: no crease down the block's middle)
			{
				float k = 0.04f;
				float sum = expf(-to_top / k) + expf(-to_bottom / k) + expf(-to_left / k) + expf(-to_right / k);
				float soft = -k * logf(fmaxf(sum, 1e-30f));
				float hard = fminf(fminf(to_top, to_bottom), fminf(to_left, to_right));

				// (ragged near the edge only: no holes in the middle)
				float ragged = (0.008f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.04f), 8.0f), 3, 0.55f, settings->seed + 17u)
					+ 0.018f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.12f), 4.0f), 2, 0.5f, settings->seed + 19u))
					* (1.0f - smooth_step(0.02f, 0.06f, hard)) * fminf(bed_thickness / 0.3f, 1.0f);

				edge = fmaxf(fminf(soft, hard), 0.0f) + ragged;
				// near an edge the hard distance (a sharp gap), the soft one
				// inside (a rounded dome)
				edge = hard < 0.02f ? mix_float(hard, edge, hard / 0.02f) : edge;
			}
			round = style->round_minimum + (style->round_maximum - style->round_minimum) * hash_unit(bed * 97 + block, 11, settings->seed);
			{
				float gap = style->gap * (0.5f + hash_unit(bed * 97 + block, 13, settings->seed));
				float out = clamp_unit((edge - gap * 0.5f) / fmaxf(round, 0.001f));

				// A worn shoulder from the gap's edge up to the face, the face
				// itself bulging a little (pillowy, as weathered blocks are)
				shoulder = sqrtf(fmaxf(1.0f - (1.0f - out) * (1.0f - out), 0.0f));
				// (down into the gap from where the shoulder ends: no step)
				float into = 1.0f - clamp_unit(edge / (gap * 0.5f));

				height = edge < gap * 0.5f ? -round * 1.2f - style->gap_depth * into * into
					: (shoulder - 1.0f) * round * 1.2f + 0.012f * (1.0f - expf(-edge / 0.1f));
				crevice[index] = expf(-fmaxf(edge - gap * 0.5f, 0.0f) / 0.05f);
			}
			// (a bed pinched out to a sliver: one deep crevice, not a stack of
			// little ledges)
			{
				float sliver = 1.0f - smooth_step(style->bed_minimum * 0.5f, style->bed_minimum, bed_thickness);

				height = mix_float(height, -round * 1.2f - style->gap_depth, sliver);
				crevice[index] = fmaxf(crevice[index], sliver);
				shoulder *= 1.0f - sliver;
			}
			// The bed stands back or out; the block a little off its bed
			height -= strata->recess[bed];
			height += (hash_unit(bed * 97 + block, 15, settings->seed) - 0.5f) * 0.015f;
			// A soft bed worn hollow across (a canyon's grooves)
			height -= style->grooves * strata->recess[bed] * sinf(PI_F * across_bed) * 1.5f;
			// The face: broken into planes, grooved along the bed, cracked
			// across it, rough
			{
				int chunk_x;
				int chunk_y;
				float chunks = smooth_facets(u, v, chunk_cells, 0.8f, 14.0f, field->meters, settings->seed + 21u, &chunk_x, &chunk_y)
					+ smooth_facets(u, v, chunk_cells * 3, 0.6f, 16.0f, field->meters, settings->seed + 22u, &chunk_x, &chunk_y) * 0.7f;
				float grooves = stretched_noise(u, v, (int)fmaxf(roundf(field->meters / 0.5f), 2.0f), (int)fmaxf(roundf(field->meters / 0.06f), 8.0f),
					2, settings->seed + 23u) * 0.4f;
				// Fine cracks: the edges of smaller broken pieces, a few of them
				// (two families: along the beds and across them, thin, ending
				// where they will, wandering)
				float warp = 0.01f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.05f), 8.0f), 2, 0.5f, settings->seed + 24u)
					/ field->meters;
				float along_line = 1.0f - fabsf(stretched_noise(u + warp, v, (int)fmaxf(roundf(field->meters / 0.4f), 2.0f),
					(int)fmaxf(roundf(field->meters / 0.05f), 8.0f), 2, settings->seed + 25u));
				float across_line = 1.0f - fabsf(stretched_noise(u, v + warp, (int)fmaxf(roundf(field->meters / 0.06f), 8.0f),
					(int)fmaxf(roundf(field->meters / 0.25f), 2.0f), 2, settings->seed + 27u));
				float there_along = smooth_step(0.35f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.3f), 4.0f), 2, 0.5f,
					settings->seed + 26u));
				float there_across = smooth_step(0.4f, 0.65f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.3f), 4.0f), 2, 0.5f,
					settings->seed + 29u));
				float line_width = 1.0f - 0.004f / field->meters * 0.0f;
				float cracks = fmaxf(there_along * smooth_step(0.985f, 0.997f, along_line), there_across * smooth_step(0.985f, 0.997f, across_line))
					* line_width;
				float lumps_here = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.15f), 4.0f), 3, 0.5f, settings->seed + 28u);
				float rough = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.05f), 8.0f), 5, 0.6f, settings->seed + 27u);
				float face = shoulder;

				height += face * (chunks * style->chunks + grooves * 0.004f + rough * 0.009f + lumps_here * 0.015f - cracks * 0.008f);
				crevice[index] = fmaxf(crevice[index], cracks * 0.5f);
				// Its color: the bed's, the block's own tone, lighter on the
				// worn edges, darker in the joints and cracks, streaked
				{
					const float *bed_color = style->bed_colors[strata->color[bed]];
					float block_tone = 0.93f + 0.14f * hash_unit(bed * 97 + block, 17, settings->seed);
					float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.2f), 4.0f), 4, 0.55f, settings->seed + 29u);
					float speckle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.004f), 16.0f), 2, 0.6f, settings->seed + 31u);
					float edge_light = 0.0f;
					float dark = 0.6f + 0.4f * smooth_step(0.0f, style->gap * 1.5f + 0.006f, edge);
					// (laminae: fine bands along the bed, a few millimeters to
					// centimeters, now and then slanting a little)
					float cross = style->cross_bedding * (0.6f + 0.4f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.4f), 2.0f), 2, 0.5f,
						settings->seed + 39u)) * (0.5f + 0.5f * sinf(across_bed * bed_thickness * 2.0f * PI_F
						/ (0.008f + 0.012f * hash_unit(bed, 23, settings->seed))
						+ (u * field->meters) * 2.0f * PI_F / 0.3f * (hash_unit(bed, 21, settings->seed) - 0.5f) * 0.2f
						+ 4.0f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.3f), 2.0f), 2, 0.5f, settings->seed + 33u)));
					float varnish = style->varnish * smooth_step(-0.05f, 0.45f, stretched_noise(u, v, (int)fmaxf(roundf(field->meters / 0.06f), 8.0f),
						(int)fmaxf(roundf(field->meters / 1.0f), 2.0f), 3, settings->seed + 35u)) * smooth_step(-0.2f, 0.3f,
						tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 1.5f), 2.0f), 2, 0.5f, settings->seed + 37u));
					float tone = strata->tone[bed] * block_tone * (1.0f + 0.12f * mottle) * (1.0f + 0.07f * speckle) * (1.0f + edge_light)
						* dark * (1.0f - 0.25f * cracks) * (1.0f - 0.07f * cross) * (1.0f + 0.04f * grooves);

					for (int k = 0; k < 3; k++)
					{
						float c = settings->color[k] * bed_color[k] * tone;

						// (desert varnish: dark brown, nearly black)
						field->color[index * 3 + k] = mix_float(c, c * 0.35f * (k == 0 ? 1.1f : (k == 1 ? 0.9f : 0.75f)), varnish);
					}
					// (a worn face: matte, its cracks' grit more; the
					// varnish a thin sheen)
					field->roughness[index] = clamp_unit(0.74f + 0.06f * rough + 0.04f * speckle + 0.15f * cracks - 0.25f * varnish);
				}
			}
			field->height[index] = height;
		}
	}
	shade_hollows(field, 4, 0.02f, 0.35f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	// (the moss over it: its own colors, not the rock's average)
	grow_moss(field, crevice, style->moss, settings->seed + 300u);
	free(strata);
	free(crevice);
	return true;
}

static bool make_rock(const texture_settings_t *settings, field_t *field)
{
	// A mountain's limestone: thick beds and thin, cut into blocks, their
	// edges worn round, gray-blue, mossy
	strata_style_t style =
	{
		.bed_minimum = 0.1f, .bed_maximum = 0.6f, .recess = 0.1f, .block_minimum = 0.25f, .block_maximum = 1.8f, .joint_lean = 0.8f,
		.round_minimum = 0.008f, .round_maximum = 0.03f, .gap = 0.012f, .gap_depth = 0.07f, .chunks = 1.0f, .grooves = 0.0f,
		.varnish = 0.0f, .cross_bedding = 0.0f, .moss = 0.45f,
		.bed_colors = { { 1.0f, 1.0f, 1.0f }, { 0.96f, 0.98f, 1.03f }, { 1.03f, 1.01f, 0.97f }, { 0.92f, 0.94f, 0.97f } }, .bed_color_count = 4,
	};

	if (settings->moss >= 0.0f)
	{
		style.moss = settings->moss;
	}
	return make_strata(settings, &style, field);
}

static bool make_canyon(const texture_settings_t *settings, field_t *field)
{
	// A canyon's sandstone: thin even beds of reds, oranges and creams, the
	// soft ones worn into grooves, few joints, dark varnish streaking down
	strata_style_t style =
	{
		.bed_minimum = 0.06f, .bed_maximum = 0.35f, .recess = 0.05f, .block_minimum = 0.8f, .block_maximum = 3.0f, .joint_lean = 0.6f,
		.round_minimum = 0.01f, .round_maximum = 0.04f, .gap = 0.004f, .gap_depth = 0.02f, .chunks = 0.5f, .grooves = 0.6f,
		.varnish = 0.55f, .cross_bedding = 1.0f, .moss = 0.0f,
		.bed_colors = { { 1.0f, 1.0f, 1.0f }, { 1.08f, 0.92f, 0.82f }, { 0.94f, 0.98f, 1.08f }, { 1.05f, 0.82f, 0.72f } }, .bed_color_count = 4,
	};

	if (settings->moss >= 0.0f)
	{
		style.moss = settings->moss;
	}
	return make_strata(settings, &style, field);
}

// ---------------------------------------------------------------------------
// Dirt: bare earth

// Lumps round points scattered one in each of cells (some of the cells
// none): the highest of the lumps near a point (each its own size, its
// outline pushed about by crumble), 0..1; and the size of that one
static float lumps(float u, float v, int cells, float share, float crumble, uint32_t seed, float *size_out)
{
	float cx = u * (float)cells;
	float cy = v * (float)cells;
	int ix = (int)floorf(cx);
	int iy = (int)floorf(cy);
	float best = 0.0f;

	*size_out = 1.0f;
	for (int dy = -1; dy <= 1; dy++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			int gx = wrap_index(ix + dx, cells);
			int gy = wrap_index(iy + dy, cells);
			float px;
			float py;
			float size;
			float reach;
			float dome;

			if (hash_unit(gx, gy, seed + 2u) >= share)
			{
				continue;
			}
			px = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.9f;
			py = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.9f;
			size = 0.6f + 0.8f * hash_unit(gx, gy, seed + 3u);
			reach = clamp_unit(1.0f - (sqrtf((cx - px) * (cx - px) + (cy - py) * (cy - py)) + crumble) / (0.55f * size));
			dome = powf(reach, 0.6f) * smooth_step(0.0f, 0.25f, reach) * size;
			if (dome > best)
			{
				best = dome;
				*size_out = size;
			}
		}
	}
	return best;
}

// ---------------------------------------------------------------------------
// Relief: a rock face's big shapes, for the terrain shader (materials.ini's
// relief): gullies down it where the water runs (narrow, long, wandering a
// little), broad buttresses between them, ribs; across u, down v (the side
// projections: v up the face); only its normals and height matter

// ---------------------------------------------------------------------------
// Mud: clay soaked (materials.ini's wet_texture for clay): smooth, its
// cracks closed (faint seams where they were: with the clay's seed, size
// and plates, the same network, so they open in place as it dries), ripple
// marks the water left in places, little pits of drops, a few grains and
// pebbles sunk in it, shallow puddles darker

static bool make_mud(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	int big_cells = (int)fmaxf(roundf(field->meters / settings->plate_meters), 2.0f);
	int drop_cells = (int)fmaxf(roundf(field->meters / 0.02f), 8.0f);
	float ripple_angle = 0.4f + 0.8f * hash_unit(3, 9, settings->seed);
	int ripple_across = (int)roundf(field->meters / 0.014f * cosf(ripple_angle));
	int ripple_down = (int)roundf(field->meters / 0.014f * sinf(ripple_angle));

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			// The clay's big cracks, as make_clay finds them (the same seeds)
			float wander = 0.12f / (float)big_cells;
			float rag = 0.0025f / field->meters;
			int rag_period = (int)fmaxf(roundf(field->meters / 0.01f), 8.0f);
			float warp_u = u + wander * tiling_fractal(u, v, big_cells * 2, 2, 0.5f, settings->seed + 11u)
				+ rag * tiling_fractal(u, v, rag_period, 2, 0.5f, settings->seed + 17u);
			float warp_v = v + wander * tiling_fractal(u, v, big_cells * 2, 2, 0.5f, settings->seed + 13u)
				+ rag * tiling_fractal(u, v, rag_period, 2, 0.5f, settings->seed + 19u);
			float seam_edge = tiling_cell_edge(warp_u, warp_v, big_cells, 0.9f, settings->seed + 21u, NULL, NULL)
				* field->meters / (float)big_cells;
			float seam = 1.0f - smooth_step(0.0f, 0.004f + pixel_meters * 2.0f, seam_edge);
			// The surface: a gentle undulation, smoothed by the water
			float undulation = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.3f), 2.0f), 4, 0.5f, settings->seed + 65u);
			float fine = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.01f), 16.0f), 2, 0.5f, settings->seed + 67u);
			// Ripple marks in patches: small, a centimeter and a half apart
			float ripples_there = smooth_step(-0.05f, 0.35f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.8f), 2.0f), 2, 0.5f,
				settings->seed + 71u));
			float ripple_phase = (float)ripple_across * u + (float)ripple_down * v
				+ 1.5f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.08f), 4.0f), 2, 0.5f, settings->seed + 73u);
			float ripple = sinf(ripple_phase * 2.0f * PI_F) * ripples_there;
			// Drops' little pits
			cells_t drop = tiling_cells(u, v, drop_cells, 0.9f, settings->seed + 75u);
			float drop_there = hash_unit(drop.cell_x, drop.cell_y, settings->seed + 77u) < 0.08f ? 1.0f : 0.0f;
			float pit = drop_there * powf(clamp_unit(1.0f - drop.nearest / 0.18f), 2.0f);
			float rim = drop_there * expf(-powf((drop.nearest - 0.2f) / 0.05f, 2.0f));
			// Shallow puddles: the lowest places, flat and darker
			float low = smooth_step(0.25f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.9f), 2.0f), 3, 0.5f,
				settings->seed + 69u)) * 0.6f;
			float height = undulation * 0.006f * (1.0f - 0.7f * low) + fine * 0.0002f + ripple * 0.0005f * (1.0f - low) - pit * 0.0015f
				+ rim * 0.0004f - seam * 0.0006f;
			float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.4f), 2.0f), 4, 0.55f, settings->seed + 79u);
			float tone = (1.0f + 0.06f * mottle) * (1.0f + 0.03f * fine) * (1.0f - 0.25f * low) * (1.0f - 0.08f * seam) * (1.0f + 0.03f * ripple) * (1.0f - 0.15f * pit);

			field->height[index] = height;
			field->color[index * 3 + 0] = settings->color[0] * tone;
			field->color[index * 3 + 1] = settings->color[1] * tone;
			field->color[index * 3 + 2] = settings->color[2] * tone * (1.0f + 0.04f * low);
			// (wet and smooth: a sheen, the puddles nearly mirrors, the drops'
			// rims and the seams duller)
			field->roughness[index] = clamp_unit(0.42f + 0.04f * fine - 0.5f * low + 0.1f * rim + 0.1f * seam);
		}
	}
	// A few grains and small pebbles sunk in it
	{
		float grain_pixels = 0.002f / pixel_meters;
		int count = (int)((float)size * (float)size / (grain_pixels * grain_pixels * 900.0f));

		for (int i = 0; i < count; i++)
		{
			uint32_t seed = settings->seed + 6000u;
			float px = hash_unit(i, 0, seed) * (float)size;
			float py = hash_unit(i, 1, seed) * (float)size;
			float radius = (1.0f + 3.0f * powf(hash_unit(i, 2, seed), 4.0f)) * grain_pixels * 0.5f;
			float lightness = 0.7f + 0.5f * hash_unit(i, 3, seed);
			float color[3] = { settings->color[0] * lightness, settings->color[1] * lightness, settings->color[2] * lightness * 1.05f };

			splat_dome(field, px, py, radius, radius * (0.6f + 0.4f * hash_unit(i, 4, seed)), hash_unit(i, 5, seed) * PI_F,
				radius * pixel_meters * 0.5f, 0.6f, color, 0.4f, 0.55f);
		}
	}
	shade_hollows(field, 3, 0.001f, 0.2f);
	bake_light(field, settings->baked_light * 0.6f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Grass seen from above: blades in tufts, leaning together in patches (as
// the wind and the feet leave them), old dead ones under the living, the
// soil and the thatch showing between; each blade drawn whole, tapering,
// its tip higher (what is higher is drawn over what is lower), darker the
// deeper down

typedef struct
{
	float *depth;       // the height drawn so far at each pixel (meters)
} blade_canvas_t;

// One blade from its base (pixels) out along angle, its length on the
// picture (pixels), its width at the base (pixels), bending (radians over
// it), its tip rising to height (meters) over base_height
static void draw_blade(field_t *field, blade_canvas_t *canvas, float x, float y, float angle, float length, float width, float bend,
	float base_height, float tip_height, const float base_color[3], const float tip_color[3], float roughness)
{
	int size = field->size;
	int steps = (int)fmaxf(length * 2.0f, 2.0f);

	for (int step = 0; step <= steps; step++)
	{
		float t = (float)step / (float)steps;
		float heading = angle + bend * t * t;
		float px = x + cosf(angle) * length * t + (cosf(heading) - cosf(angle)) * length * 0.3f * t;
		float py = y + sinf(angle) * length * t + (sinf(heading) - sinf(angle)) * length * 0.3f * t;
		float half = 0.5f * width * (1.0f - 0.85f * t * t);
		float height = base_height + (tip_height - base_height) * sqrtf(t);
		float across_x = -sinf(heading);
		float across_y = cosf(heading);
		int reach = (int)ceilf(half + 1.0f);

		for (int dy = -reach; dy <= reach; dy++)
		{
			for (int dx = -reach; dx <= reach; dx++)
			{
				float ox = (float)dx + 0.5f - (px - floorf(px));
				float oy = (float)dy + 0.5f - (py - floorf(py));
				float distance = sqrtf(ox * ox + oy * oy);
				float cover = clamp_unit(half + 0.5f - distance);
				int index = wrap_index((int)floorf(py) + dy, size) * size + wrap_index((int)floorf(px) + dx, size);
				// (lit across it: one side of the blade brighter, its middle rib)
				float side = clamp_unit(0.5f + 0.5f * (ox * across_x + oy * across_y) / fmaxf(half, 0.5f));
				float lit = 0.85f + 0.3f * side;

				if (cover <= 0.0f || height <= canvas->depth[index])
				{
					continue;
				}
				canvas->depth[index] = height;
				field->height[index] = mix_float(field->height[index], height, cover);
				for (int k = 0; k < 3; k++)
				{
					float color = mix_float(base_color[k], tip_color[k], t) * lit;

					field->color[index * 3 + k] = mix_float(field->color[index * 3 + k], color, cover);
				}
				field->roughness[index] = mix_float(field->roughness[index], roughness, cover);
			}
		}
	}
}

static bool make_grass(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	blade_canvas_t canvas;
	// Blades per square meter seen from above (most of a lawn's hide under
	// the others): living and dead
	int living = (int)(field->meters * field->meters * 26000.0f);
	int dead = living / 3;
	int tufts = (int)(field->meters * field->meters * 900.0f);
	float soil[3] = { 0.24f, 0.19f, 0.13f };

	canvas.depth = calloc((size_t)size * (size_t)size, sizeof(float));
	if (canvas.depth == NULL)
	{
		return false;
	}
	// The ground: soil and thatch, dark
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float thatch = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.006f), 16.0f), 2, 0.6f, settings->seed + 11u);
			float tone = 0.8f + 0.3f * thatch;

			field->height[index] = thatch * 0.001f;
			field->color[index * 3 + 0] = soil[0] * tone * 1.1f;
			field->color[index * 3 + 1] = soil[1] * tone;
			field->color[index * 3 + 2] = soil[2] * tone * 0.9f;
			field->roughness[index] = 0.95f;
		}
	}
	// Blades: the dead ones first (lower, lying flatter), then the living;
	// most in tufts round a point, the rest anywhere
	for (int pass = 0; pass < 2; pass++)
	{
		int count = pass == 0 ? dead : living;
		uint32_t seed = settings->seed + (pass == 0 ? 100u : 200u);

		for (int i = 0; i < count; i++)
		{
			float x;
			float y;
			float u;
			float v;
			float lean;
			float angle;
			float stand;
			float blade_meters = (0.03f + 0.07f * hash_unit(i, 3, seed)) * (pass == 0 ? 1.2f : 1.0f);
			float length;
			float width = fmaxf((0.0018f + 0.0022f * hash_unit(i, 4, seed)) / pixel_meters, 0.8f);
			float tip_height;
			float base_color[3];
			float tip_color[3];

			if (hash_unit(i, 0, seed) < 0.7f)
			{
				int tuft = (int)(hash_unit(i, 1, seed) * (float)tufts);
				float spread = (0.008f + 0.02f * hash_unit(tuft, 9, seed)) / pixel_meters;
				float r = spread * sqrtf(-2.0f * logf(fmaxf(hash_unit(i, 2, seed), 1e-6f)));
				float a = hash_unit(i, 5, seed) * 2.0f * PI_F;

				x = hash_unit(tuft, 7, seed) * (float)size + cosf(a) * r;
				y = hash_unit(tuft, 8, seed) * (float)size + sinf(a) * r;
			}
			else
			{
				x = hash_unit(i, 1, seed) * (float)size;
				y = hash_unit(i, 2, seed) * (float)size;
			}
			u = x / (float)size - floorf(x / (float)size);
			v = y / (float)size - floorf(y / (float)size);
			// They lean together in patches, each its own way a little
			lean = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.4f), 2.0f), 2, 0.5f, settings->seed + 21u) * PI_F * 1.5f;
			angle = lean + (hash_unit(i, 6, seed) - 0.5f) * 2.2f;
			// How upright: seen from above an upright blade is short, a
			// lying one long; the dead lie flatter
			stand = (pass == 0 ? 0.15f : 0.35f) + (pass == 0 ? 0.35f : 0.55f) * hash_unit(i, 10, seed);
			length = blade_meters * cosf(stand) / pixel_meters;
			tip_height = blade_meters * sinf(stand) + (pass == 0 ? 0.0f : 0.01f);
			if (pass == 0)
			{
				float straw = 0.75f + 0.35f * hash_unit(i, 11, seed);

				base_color[0] = 0.42f * straw;
				base_color[1] = 0.36f * straw;
				base_color[2] = 0.24f * straw;
				tip_color[0] = 0.66f * straw;
				tip_color[1] = 0.58f * straw;
				tip_color[2] = 0.40f * straw;
			}
			else
			{
				// Each its own green: yellower, bluer, lighter; patches of a
				// yellower green
				float yellow = clamp_unit(hash_unit(i, 12, seed) * 0.6f
					+ 0.5f * tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.5f), 2.0f), 2, 0.5f, settings->seed + 31u));
				float light = 0.85f + 0.3f * hash_unit(i, 13, seed);

				for (int k = 0; k < 3; k++)
				{
					float green = settings->color[k] * light;
					float yellowed = settings->color[k] * light * (k == 0 ? 1.45f : (k == 1 ? 1.12f : 0.8f));

					tip_color[k] = mix_float(green, yellowed, yellow * 0.6f) * 1.15f;
					base_color[k] = mix_float(green, yellowed, yellow * 0.3f) * 0.75f;
				}
			}
			draw_blade(field, &canvas, x, y, angle, length, width, (hash_unit(i, 14, seed) - 0.5f) * 1.2f,
				pass == 0 ? 0.0f : 0.004f * hash_unit(i, 15, seed), tip_height, base_color, tip_color,
				pass == 0 ? 0.85f : 0.68f + 0.12f * hash_unit(i, 16, seed));
		}
	}
	// Deeper down, darker: the light does not reach there
	{
		float deepest = 0.05f;

#pragma omp parallel for schedule(static)
		for (int i = 0; i < size * size; i++)
		{
			float shade = 0.35f + 0.65f * clamp_unit(canvas.depth[i] / deepest);

			for (int k = 0; k < 3; k++)
			{
				field->color[i * 3 + k] *= sqrtf(shade);
			}
		}
	}
	free(canvas.depth);
	bake_light(field, settings->baked_light * 0.5f);
	// (the normals gentler than the blades really stand: a blade a pixel or
	// two wide standing up would make them noise)
	for (int i = 0; i < size * size; i++)
	{
		field->height[i] *= 0.12f;
	}
	match_average(field, settings->color);
	return true;
}

static bool make_relief(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	int gully_period = (int)fmaxf(roundf(field->meters / 14.0f), 2.0f);
	int gully_down = (int)fmaxf(roundf(field->meters / 110.0f), 1.0f);

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float wander = stretched_noise(u, v, (int)fmaxf(roundf(field->meters / 40.0f), 1.0f), (int)fmaxf(roundf(field->meters / 40.0f), 1.0f), 2,
				settings->seed + 1u) * 5.0f / field->meters;
			float gully = 1.0f - fabsf(stretched_noise(u + wander, v, gully_period, gully_down, 3, settings->seed + 3u));
			float buttress = stretched_noise(u, v, (int)fmaxf(roundf(field->meters / 30.0f), 1.0f), (int)fmaxf(roundf(field->meters / 90.0f), 1.0f), 2,
				settings->seed + 5u);
			float rib = stretched_noise(u, v, (int)fmaxf(roundf(field->meters / 2.5f), 4.0f), (int)fmaxf(roundf(field->meters / 14.0f), 1.0f), 3,
				settings->seed + 7u);

			field->height[index] = -powf(gully, 8.0f) * 3.5f + buttress * 1.6f + rib * 0.3f;
			field->color[index * 3 + 0] = 0.5f;
			field->color[index * 3 + 1] = 0.5f;
			field->color[index * 3 + 2] = 0.5f;
		}
	}
	return true;
}

static bool make_dirt(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	int clod_cells = (int)fmaxf(roundf(field->meters / 0.03f), 8.0f);
	int crumb_cells = (int)fmaxf(roundf(field->meters / 0.006f), 16.0f);

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float warp_u = u + 0.4f / (float)clod_cells * tiling_fractal(u, v, clod_cells, 2, 0.5f, settings->seed + 11u);
			float warp_v = v + 0.4f / (float)clod_cells * tiling_fractal(u, v, clod_cells, 2, 0.5f, settings->seed + 13u);
			// Clods: lumps of a few centimeters, rounded, each a little
			// different; crumbs on them and between
			// (their outline crumbly: the distance pushed about at a few
			// millimeters)
			float crumble = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.006f), 16.0f), 2, 0.6f, settings->seed + 27u) * 0.12f;
			float clod_size;
			float clod_dome = lumps(warp_u, warp_v, clod_cells, 0.55f, crumble, settings->seed + 21u, &clod_size) / fmaxf(clod_size, 0.01f);
			cells_t crumb = tiling_cells(u, v, crumb_cells, 0.95f, settings->seed + 31u);
			float crumb_dome = sqrtf(fmaxf(1.0f - powf(crumb.nearest / 0.55f, 2.0f), 0.0f))
				* (hash_unit(crumb.cell_x, crumb.cell_y, settings->seed + 33u) < 0.6f ? 1.0f : 0.3f);
			float undulation = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.3f), 2.0f), 4, 0.55f, settings->seed + 41u);
			float fine = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.004f), 8.0f), 2, 0.6f, settings->seed + 43u);
			float height = undulation * 0.008f + clod_dome * 0.008f * clod_size + crumb_dome * 0.0015f + fine * 0.0003f;
			// Its color: the earth's, damper and darker in patches, the
			// clods' tops drier and paler, a crumb lighter or darker,
			// a little organic matter darker still
			float damp = smooth_step(-0.1f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.25f), 2.0f), 4, 0.55f,
				settings->seed + 51u)) * 0.55f;
			float crumb_tone = 0.85f + 0.3f * hash_unit(crumb.cell_x, crumb.cell_y, settings->seed + 53u);
			float dry_top = 1.0f + 0.12f * clod_dome;
			float organic = smooth_step(0.6f, 0.9f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.08f), 4.0f), 2, 0.5f,
				settings->seed + 55u));
			float tone = crumb_tone * dry_top * (1.0f - 0.22f * damp) * (1.0f - 0.3f * organic) * (1.0f + 0.04f * fine);

			field->height[index] = height;
			field->color[index * 3 + 0] = settings->color[0] * tone;
			field->color[index * 3 + 1] = settings->color[1] * tone * (1.0f - 0.03f * damp);
			field->color[index * 3 + 2] = settings->color[2] * tone * (1.0f - 0.06f * damp);
			field->roughness[index] = clamp_unit(0.95f - 0.15f * damp + 0.03f * fine);
		}
	}
	// Small stones in it, and bits of dead plants: thin dark slivers
	{
		int stones = (int)(field->meters * field->meters * 260.0f);
		int slivers = (int)(field->meters * field->meters * 160.0f);

		for (int i = 0; i < stones; i++)
		{
			uint32_t seed = settings->seed + 4000u;
			float x = hash_unit(i, 0, seed) * (float)size;
			float y = hash_unit(i, 1, seed) * (float)size;
			float radius = (0.002f + 0.012f * powf(hash_unit(i, 2, seed), 3.0f)) / pixel_meters;
			// (gray to brown stones, dirty: some of the earth's own color on
			// them)
			float gray = 0.32f + 0.3f * hash_unit(i, 3, seed);
			float warm = hash_unit(i, 4, seed) * 0.12f;
			float dirty = 0.3f + 0.4f * hash_unit(i, 7, seed);
			float color[3] =
			{
				mix_float(gray * (1.0f + warm), settings->color[0], dirty),
				mix_float(gray * 0.97f, settings->color[1], dirty),
				mix_float(gray * (0.92f - warm), settings->color[2], dirty),
			};

			splat_dome(field, x, y, radius, radius * (0.55f + 0.45f * hash_unit(i, 5, seed)), hash_unit(i, 6, seed) * PI_F,
				radius * pixel_meters * 0.6f, 0.55f, color, 0.6f, 0.65f + 0.2f * hash_unit(i, 8, seed));
		}
		for (int i = 0; i < slivers; i++)
		{
			uint32_t seed = settings->seed + 5000u;
			float x = hash_unit(i, 0, seed) * (float)size;
			float y = hash_unit(i, 1, seed) * (float)size;
			float length = (0.006f + 0.03f * hash_unit(i, 2, seed)) / pixel_meters;
			// (old straw, pale, or rotting, dark)
			float straw = hash_unit(i, 5, seed) < 0.4f ? 1.0f : 0.0f;
			float shade = straw > 0.5f ? 1.15f + 0.3f * hash_unit(i, 3, seed) : 0.4f + 0.3f * hash_unit(i, 3, seed);
			float color[3] = { settings->color[0] * shade * 1.08f, settings->color[1] * shade, settings->color[2] * shade * (straw > 0.5f ? 0.75f : 0.85f) };

			splat_dome(field, x, y, length * 0.5f, fmaxf(0.0008f / pixel_meters, 0.7f), hash_unit(i, 4, seed) * PI_F,
				0.0008f, 0.3f, color, 0.4f, straw > 0.5f ? 0.7f : 0.9f);
		}
	}
	shade_hollows(field, 3, 0.003f, 0.45f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// What lies on the ground under things (the material map's covers): fallen
// needles, fallen leaves, trampled earth; and the snow (an overlay: its
// _mask.png says in what order it shows)

// The leaves of the litter, by their outline
typedef enum
{
	LEAF_BEECH,                    // an egg, pointed, its edge a little wavy
	LEAF_OAK,                      // round lobes, widest beyond its middle
	LEAF_MAPLE,                    // five pointed lobes about its foot
	LEAF_LINDEN,                   // a heart, toothed
	LEAF_HORNBEAM,                 // long, toothed
	LEAF_KINDS
} leaf_kind_t;

// One fallen leaf
typedef struct
{
	leaf_kind_t kind;
	float x;                       // its middle (pixels)
	float y;
	float half_length;             // (pixels)
	float angle;
	float curl;                    // its edges up this much (meters; below 0: down)
	float bow;                     // its foot and tip up
	float tilt_along;              // it leans: a height (meters) at its tip, at its side
	float tilt_across;
	float color[3];
	float roughness;
	float torn;                    // 0..1: how much of it is eaten away
	uint32_t seed;
} leaf_t;

// Smooth noise over one leaf (0..1)
static float leaf_noise(float x, float y, uint32_t seed)
{
	int i = (int)floorf(x);
	int j = (int)floorf(y);
	float u = x - (float)i;
	float v = y - (float)j;

	u = u * u * (3.0f - 2.0f * u);
	v = v * v * (3.0f - 2.0f * v);
	return mix_float(mix_float(hash_unit(i, j, seed), hash_unit(i + 1, j, seed), u), mix_float(hash_unit(i, j + 1, seed), hash_unit(i + 1, j + 1, seed), u), v);
}

// How far inside its outline a spot of a leaf is (in half lengths; below 0:
// outside). along: -1 its foot .. 1 its tip, across: to its side. half_out:
// how wide it is there
static float leaf_inside(const leaf_t *leaf, float along, float across, float *half_out)
{
	float side = fabsf(across);
	float t = (along + 1.0f) * 0.5f;
	float half;

	if (leaf->kind == LEAF_MAPLE)
	{
		// Its lobes go out from a spot near its foot
		static const float ways[3] = { 0.0f, 0.95f, 1.95f };
		static const float longs[3] = { 1.55f, 1.28f, 0.72f };
		float from_foot = along + 0.6f;
		float out = sqrtf(from_foot * from_foot + side * side);
		float way = atan2f(side, from_foot);
		float edge = 0.42f;

		for (int n = 0; n < 3; n++)
		{
			float off = fabsf(way - ways[n]);
			float lobe = longs[n] * powf(fmaxf(1.0f - off / 0.62f, 0.0f), 0.75f);

			// (a tooth on each of a lobe's sides)
			lobe += 0.13f * longs[n] * clamp_unit(1.0f - fabsf(off - 0.24f) / 0.08f);
			edge = fmaxf(edge, lobe);
		}
		if (way > 2.5f)
		{
			edge *= 1.0f - 0.5f * (way - 2.5f);
		}
		*half_out = edge;
		return (edge - out) * 0.6f;
	}
	if (t <= 0.0f || t >= 1.0f)
	{
		*half_out = 0.0f;
		return -fmaxf(fabsf(along) - 1.0f, 0.0f) - side;
	}
	switch (leaf->kind)
	{
	case LEAF_OAK:
		half = 0.58f * powf(sinf(PI_F * powf(t, 1.35f)), 0.75f) * (0.66f + 0.34f * fabsf(sinf(PI_F * (4.5f * t + 0.1f * (float)(leaf->seed % 7u) + (across > 0.0f ? 0.25f : 0.0f)))));
		half = fmaxf(half, 0.05f);
		break;
	case LEAF_LINDEN:
		half = 0.86f * powf(sinf(PI_F * powf(t, 0.62f)), 0.8f) * (1.0f + 0.035f * sinf(2.0f * PI_F * 15.0f * t));
		// (the notch at its foot)
		if (t < 0.14f)
		{
			*half_out = half;
			return fminf(half - side, side * 0.9f - (0.14f - t) * 1.6f);
		}
		break;
	case LEAF_HORNBEAM:
		half = 0.44f * powf(sinf(PI_F * powf(t, 0.85f)), 0.85f) * (1.0f + 0.05f * sinf(2.0f * PI_F * 18.0f * t));
		break;
	default:
		half = 0.56f * powf(sinf(PI_F * powf(t, 0.85f)), 0.9f) * (1.0f + 0.03f * sinf(2.0f * PI_F * 7.0f * t));
		break;
	}
	*half_out = half;
	return half - side;
}

// Lays one leaf on what is there, its stalk at its foot
static void splat_leaf(field_t *field, const leaf_t *leaf)
{
	int size = field->size;
	float reach = leaf->half_length * 1.5f + 2.0f;
	float c = cosf(leaf->angle);
	float s = sinf(leaf->angle);
	float base = 0.0f;
	float veins = leaf->kind == LEAF_HORNBEAM ? 12.0f : (leaf->kind == LEAF_BEECH ? 7.0f : 5.0f);

	// (it rests on what lies under it: most of it, not one spot)
	for (int n = 0; n < 9; n++)
	{
		float off_x = (float)(n % 3 - 1) * 0.5f * leaf->half_length;
		float off_y = (float)(n / 3 - 1) * 0.5f * leaf->half_length;

		base += field->height[wrap_index((int)(leaf->y + off_y), size) * size + wrap_index((int)(leaf->x + off_x), size)] / 9.0f;
	}
	for (int py = (int)floorf(leaf->y - reach); py <= (int)ceilf(leaf->y + reach); py++)
	{
		for (int px = (int)floorf(leaf->x - reach); px <= (int)ceilf(leaf->x + reach); px++)
		{
			float dx = ((float)px + 0.5f - leaf->x) / leaf->half_length;
			float dy = ((float)py + 0.5f - leaf->y) / leaf->half_length;
			float along = dx * c + dy * s;
			float across = -dx * s + dy * c;
			float half;
			float inside;
			float cover;
			float edge;
			float rib;
			float vein;
			float blotch;
			float shade;
			float top;
			int index = wrap_index(py, size) * size + wrap_index(px, size);

			// (bent a little: no leaf lies straight)
			across += 0.12f * along * along * ((leaf->seed & 1u) != 0u ? 1.0f : -1.0f);
			inside = leaf_inside(leaf, along, across, &half);
			blotch = leaf_noise(dx * 3.1f, dy * 3.1f, leaf->seed);
			if (leaf->torn > 0.0f)
			{
				inside = fminf(inside, (leaf_noise(dx * 4.0f, dy * 4.0f, leaf->seed + 5u) - leaf->torn) * 0.5f);
			}
			cover = clamp_unit(inside * leaf->half_length + 0.5f);
			{
				// The stalk
				float foot = leaf->kind == LEAF_MAPLE ? -0.6f : (leaf->kind == LEAF_LINDEN ? -0.72f : -0.98f);
				float stalk = along < foot && along > foot - 0.42f ? clamp_unit(0.022f * leaf->half_length + 0.9f - fabsf(across) * leaf->half_length) : 0.0f;

				if (stalk > cover)
				{
					field->height[index] = mix_float(field->height[index], fmaxf(field->height[index], base) + 0.0012f, stalk);
					for (int k = 0; k < 3; k++)
					{
						field->color[index * 3 + k] = mix_float(field->color[index * 3 + k], leaf->color[k] * 0.75f, stalk);
					}
					continue;
				}
			}
			if (cover <= 0.0f)
			{
				continue;
			}
			edge = clamp_unit(fabsf(across) / fmaxf(half, 0.05f));
			rib = clamp_unit(1.3f - fabsf(across) * leaf->half_length / fmaxf(0.018f * leaf->half_length, 0.7f));
			if (leaf->kind == LEAF_MAPLE)
			{
				// (a rib up each lobe)
				float way = atan2f(fabsf(across), along + 0.6f);
				float out = sqrtf((along + 0.6f) * (along + 0.6f) + across * across);
				float off = fminf(fabsf(way), fminf(fabsf(way - 0.95f), fabsf(way - 1.95f))) * out;

				rib = clamp_unit(1.3f - off * leaf->half_length / fmaxf(0.016f * leaf->half_length, 0.7f));
				vein = 0.0f;
				edge = clamp_unit(out / fmaxf(half, 0.1f));
			}
			else
			{
				// (the side veins slant up from the middle one)
				float phase = (along - 0.75f * fabsf(across)) * veins;
				float off = fabsf(phase - floorf(phase) - 0.5f);

				vein = clamp_unit(1.0f - (0.5f - off) * 2.0f / veins * leaf->half_length * 0.5f) * (1.0f - edge * 0.6f);
			}
			top = base + 0.0006f + leaf->curl * edge * edge + leaf->bow * along * along + leaf->tilt_along * along + leaf->tilt_across * across
				+ 0.0005f * (blotch - 0.5f) + 0.0005f * rib + 0.0002f * vein;
			// (never under what it lies on by much)
			top = fmaxf(top, field->height[index] + 0.0002f);
			shade = (0.86f + 0.28f * blotch) * (1.0f + 0.16f * rib + 0.07f * vein) * (1.0f - 0.12f * edge * edge);
			field->height[index] = mix_float(field->height[index], top, cover);
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = mix_float(field->color[index * 3 + k], leaf->color[k] * shade, cover);
			}
			field->roughness[index] = mix_float(field->roughness[index], leaf->roughness, cover);
		}
	}
}

// Earth under the litter: the dirt's, darker and finer (humus)
static void make_humus(const texture_settings_t *settings, field_t *field, float tone)
{
	texture_settings_t under = *settings;

	for (int k = 0; k < 3; k++)
	{
		under.color[k] = settings->color[k] * tone;
	}
	make_dirt(&under, field);
}

static bool make_needles(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	// (fewer than the real litter has, longer and wider than real needles:
	// at a millimeter or two a pixel real ones blur into dirt; these read
	// as needles, the dark humus showing between them)
	int needles = (int)(field->meters * field->meters * 4500.0f);
	int cones = (int)(field->meters * field->meters * 2.0f);
	int twigs = (int)(field->meters * field->meters * 6.0f);

	make_humus(settings, field, 0.38f);
	// (no pale pebbles in a forest's litter: the humus' light grains as dark
	// as the rest of it)
	for (int i = 0; i < size * size; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			field->color[i * 3 + k] = fminf(field->color[i * 3 + k], settings->color[k] * 0.5f);
		}
	}
	// Bare twigs fallen first: thin, gray brown, a little crooked
	for (int i = 0; i < twigs; i++)
	{
		uint32_t seed = settings->seed + 7700u;
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float length = (0.08f + 0.18f * hash_unit(i, 2, seed)) / pixel_meters;
		float angle = hash_unit(i, 3, seed) * PI_F;
		float color[3] = { 0.30f, 0.25f, 0.20f };
		int pieces = 3;

		for (int k = 0; k < pieces; k++)
		{
			float bend = angle + (hash_unit(i, 10 + k, seed) - 0.5f) * 0.5f;
			float step = length / (float)pieces;
			float along = ((float)k + 0.5f) * step - 0.5f * length;

			splat_dome(field, x + cosf(angle) * along, y + sinf(angle) * along, step * 0.55f, fmaxf(0.002f / pixel_meters, 1.0f), bend, 0.002f,
				0.1f, color, 0.4f, 0.85f);
		}
	}
	// Layer on layer: the old ones (gray brown) under the newer (rust, a
	// few still green). In drifts: where they lie thick, mostly one way
	// (the wind, the rain that moved them), and thinner between
	for (int i = 0; i < needles; i++)
	{
		uint32_t seed = settings->seed + 7000u;
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float u = x / (float)size;
		float v = y / (float)size;
		float drift = tiling_fractal(u, v, 3, 3, 0.5f, seed + 11u);
		float length = (0.025f + 0.02f * hash_unit(i, 2, seed)) / pixel_meters;
		float width = fmaxf(0.0016f / pixel_meters, 1.1f);
		float age = (float)i / (float)needles;
		float pick = hash_unit(i, 3, seed);
		float shade = 0.75f + 0.45f * hash_unit(i, 4, seed);
		float flow = tiling_fractal(u, v, 2, 2, 0.5f, seed + 23u) * PI_F;
		float angle = hash_unit(i, 7, seed) < 0.6f ? flow + (hash_unit(i, 5, seed) - 0.5f) * 0.9f : hash_unit(i, 5, seed) * PI_F;
		float color[3];

		// (thin where the drifts are: some of them left out)
		if (hash_unit(i, 8, seed) > 0.55f + 0.6f * drift)
		{
			continue;
		}
		if (pick < 0.07f && age > 0.6f)
		{
			color[0] = 0.26f * shade; color[1] = 0.33f * shade; color[2] = 0.12f * shade;
		}
		else
		{
			float old = 1.0f - age;

			color[0] = mix_float(0.62f, 0.34f, old * 0.8f) * shade;
			color[1] = mix_float(0.33f, 0.28f, old * 0.8f) * shade;
			color[2] = mix_float(0.13f, 0.21f, old * 0.8f) * shade;
		}
		splat_dome(field, x, y, length * 0.5f, width * 0.5f + 0.3f, angle, 0.0008f + 0.0025f * age, 0.2f, color, 0.3f,
			0.65f + 0.15f * hash_unit(i, 6, seed));
	}
	// A cone here and there: a long egg, its scales in rows across it
	for (int i = 0; i < cones; i++)
	{
		uint32_t seed = settings->seed + 7500u;
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float length = (0.08f + 0.06f * hash_unit(i, 2, seed)) / pixel_meters;
		float angle = hash_unit(i, 3, seed) * PI_F;
		int rows = 14;

		// (its scales overlapping, each row a little lighter at its tip)
		for (int k = 0; k < rows; k++)
		{
			float t = ((float)k + 0.5f) / (float)rows - 0.5f;
			float radius = length * 0.18f * sqrtf(fmaxf(1.0f - 4.0f * t * t, 0.2f));
			float light = 0.85f + 0.12f * (float)(k & 1) + 0.1f * hash_unit(i * 31 + k, 4, seed);
			float color[3] = { 0.30f * light, 0.19f * light, 0.11f * light };

			splat_dome(field, x + cosf(angle) * t * length, y + sinf(angle) * t * length, length * 0.07f, radius, angle,
				radius * pixel_meters * 0.9f, 0.1f, color, 0.5f, 0.8f);
		}
	}
	shade_hollows(field, 3, 0.002f, 0.6f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// A broadleaved wood's floor: last year's leaves, layer on layer, brown and
// gray, each kind its own outline, in drifts with the dark humus between;
// twigs, a few acorns, a leaf still greenish here and there
static bool make_leaves(const texture_settings_t *settings, field_t *field)
{
	// Dry, tan, gray brown, rust, dark
	static const float browns[6][3] = {
		{ 0.52f, 0.37f, 0.22f }, { 0.45f, 0.31f, 0.18f }, { 0.58f, 0.44f, 0.29f }, { 0.43f, 0.34f, 0.24f }, { 0.47f, 0.295f, 0.17f }, { 0.34f, 0.24f, 0.16f }
	};
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float square_meters = field->meters * field->meters;
	int leaves = (int)(square_meters * 1150.0f);
	int twigs = (int)(square_meters * 9.0f);
	int acorns = (int)(square_meters * 2.5f);

	make_humus(settings, field, 0.42f);
	for (int i = 0; i < size * size; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			field->color[i * 3 + k] = fminf(field->color[i * 3 + k], settings->color[k] * 0.6f);
		}
	}
	for (int i = 0; i < leaves + twigs; i++)
	{
		uint32_t seed = settings->seed + 8000u;
		float age = (float)i / (float)(leaves + twigs);
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float drift = tiling_fractal(x / (float)size, y / (float)size, 4, 3, 0.5f, seed + 11u);
		float pick = hash_unit(i, 4, seed);
		float shade = 0.78f + 0.42f * hash_unit(i, 5, seed);
		leaf_t leaf = { 0 };

		// (the twigs among them, not all under or over)
		if (hash_unit(i, 20, seed) < (float)twigs / (float)(leaves + twigs))
		{
			float length = (0.07f + 0.22f * hash_unit(i, 2, seed)) / pixel_meters;
			float thick = 0.0016f + 0.0024f * hash_unit(i, 21, seed);
			float angle = hash_unit(i, 3, seed) * 2.0f * PI_F;
			float color[3] = { 0.33f * shade, 0.28f * shade, 0.225f * shade };

			for (int k = 0; k < 5; k++)
			{
				float step = length / 5.0f;

				splat_dome(field, x, y, step * 0.6f, fmaxf(thick / pixel_meters * (1.0f - 0.12f * (float)k), 1.0f), angle, thick * 1.2f, 0.1f, color, 0.35f, 0.85f);
				angle += (hash_unit(i, 10 + k, seed) - 0.5f) * 0.55f;
				x += cosf(angle) * step;
				y += sinf(angle) * step;
			}
			continue;
		}
		if (age > 0.3f && hash_unit(i, 8, seed) > 0.5f + 0.75f * drift)
		{
			continue;
		}
		leaf.kind = pick < 0.34f ? LEAF_BEECH : (pick < 0.62f ? LEAF_OAK : (pick < 0.74f ? LEAF_MAPLE : (pick < 0.84f ? LEAF_LINDEN : LEAF_HORNBEAM)));
		leaf.x = x;
		leaf.y = y;
		// (half of what they are long: beech 8 cm, oak 11, maple 11, linden 8,
		// hornbeam 8)
		leaf.half_length = (leaf.kind == LEAF_OAK || leaf.kind == LEAF_MAPLE ? 0.054f : 0.041f) * (0.72f + 0.5f * hash_unit(i, 2, seed)) / pixel_meters;
		leaf.angle = hash_unit(i, 6, seed) * 2.0f * PI_F;
		leaf.curl = (hash_unit(i, 7, seed) - 0.3f) * 0.012f * (0.3f + 0.7f * age);
		leaf.bow = (hash_unit(i, 9, seed) - 0.4f) * 0.007f * (0.3f + 0.7f * age);
		leaf.tilt_along = (hash_unit(i, 12, seed) - 0.5f) * 0.010f;
		leaf.tilt_across = (hash_unit(i, 13, seed) - 0.5f) * 0.014f;
		leaf.roughness = 0.68f + 0.2f * hash_unit(i, 14, seed);
		leaf.torn = hash_unit(i, 15, seed) < 0.3f ? 0.25f + 0.2f * hash_unit(i, 16, seed) : 0.0f;
		leaf.seed = seed + (uint32_t)i * 7919u;
		{
			const float *brown = browns[(int)(hash_unit(i, 17, seed) * 5.99f)];
			float rotten = clamp_unit(1.0f - age * 1.7f);

			for (int k = 0; k < 3; k++)
			{
				static const float rot[3] = { 0.20f, 0.155f, 0.115f };

				leaf.color[k] = mix_float(brown[k], rot[k], rotten * 0.85f) * shade;
			}
			if (age > 0.8f && hash_unit(i, 18, seed) < 0.03f)
			{
				// (dull: the eye finds the same bright one in every tile)
				leaf.color[0] = 0.40f * shade;
				leaf.color[1] = 0.345f * shade;
				leaf.color[2] = 0.17f * shade;
			}
		}
		splat_leaf(field, &leaf);
	}
	for (int i = 0; i < acorns; i++)
	{
		uint32_t seed = settings->seed + 8800u;
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float angle = hash_unit(i, 2, seed) * 2.0f * PI_F;
		float half = 0.012f / pixel_meters;
		float nut[3] = { 0.46f, 0.30f, 0.14f };
		float cup[3] = { 0.30f, 0.25f, 0.19f };

		splat_dome(field, x, y, half, half * 0.62f, angle, 0.010f, 0.05f, nut, 0.3f, 0.45f);
		splat_dome(field, x - cosf(angle) * half * 0.75f, y - sinf(angle) * half * 0.75f, half * 0.45f, half * 0.72f, angle, 0.011f, 0.15f, cup, 0.4f, 0.9f);
	}
	shade_hollows(field, 6, 0.004f, 0.6f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

static bool make_trampled(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	int straws = (int)(field->meters * field->meters * 120.0f);
	float lowest = 1e9f;

	make_dirt(settings, field);
	// Pressed flat: the clods' tops cut off, smoother, a little shinier
	for (int i = 0; i < size * size; i++)
	{
		lowest = fminf(lowest, field->height[i]);
	}
	for (int i = 0; i < size * size; i++)
	{
		float above = field->height[i] - lowest;

		field->height[i] = lowest + fminf(above, 0.004f) * 0.5f + fmaxf(above - 0.004f, 0.0f) * 0.1f;
		field->roughness[i] = fminf(field->roughness[i], 0.8f);
	}
	// Dead grass pressed into it, lying the ways people walk
	for (int i = 0; i < straws; i++)
	{
		uint32_t seed = settings->seed + 9000u;
		float x = hash_unit(i, 0, seed) * (float)size;
		float y = hash_unit(i, 1, seed) * (float)size;
		float length = (0.02f + 0.05f * hash_unit(i, 2, seed)) / pixel_meters;
		float shade = 0.9f + 0.3f * hash_unit(i, 3, seed);
		float color[3] = { 0.58f * shade, 0.50f * shade, 0.34f * shade };
		float angle = (hash_unit(i, 4, seed) < 0.5f ? 0.3f : 1.8f) + (hash_unit(i, 5, seed) - 0.5f) * 0.6f;

		splat_dome(field, x, y, length * 0.5f, fmaxf(0.001f / pixel_meters, 0.7f), angle, 0.0005f, 0.3f, color, 0.3f, 0.75f);
	}
	shade_hollows(field, 3, 0.002f, 0.35f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// A cart road's: earth beaten hard, its fine dust lying in the low places,
// swept off the grit on the higher ones; the stones pressed in, their tops
// worn level with it. Everything smaller than some thirty centimeters: a
// bigger patch would show the picture repeating along the road
static bool make_road_dirt(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float area = field->meters * field->meters;

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float beaten = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.22f), 4.0f), 4, 0.5f, settings->seed + 11u);
			float crust = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.03f), 8.0f), 3, 0.6f, settings->seed + 13u);
			float fine = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.006f), 16.0f), 2, 0.7f, settings->seed + 17u);
			cells_t grain = tiling_cells(u, v, (int)fmaxf(roundf(field->meters / 0.005f), 32.0f), 0.95f, settings->seed + 19u);
			float grain_tone = hash_unit(grain.cell_x, grain.cell_y, settings->seed + 23u);
			float grain_dome = sqrtf(fmaxf(1.0f - powf(grain.nearest / 0.5f, 2.0f), 0.0f));
			// Clods trodden flat and the hollows between them, a hand
			// across and smaller: what still shows some meters off, where
			// the grains have run together
			float clods = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.13f), 4.0f), 3, 0.7f, settings->seed + 29u);
			float lumps_there = smooth_step(-0.12f, 0.12f, tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.055f), 8.0f), 3, 0.65f,
				settings->seed + 31u));
			// The dust: where it lies the grains are under it
			float dust = smooth_step(-0.6f, 0.6f, -beaten - 0.9f * crust - 0.3f * fine);
			float bare = 1.0f - 0.6f * dust;
			float tone = (1.0f + 0.06f * dust) * (1.0f + 0.3f * crust) * (1.0f + 0.12f * fine)
				* (1.0f + 0.32f * clods) * (0.93f + 0.14f * lumps_there)
				* (1.0f + bare * 0.3f * (grain_tone - 0.5f));
			float gray = 0.012f * dust;

			field->height[index] = beaten * 0.011f + clods * 0.006f + lumps_there * 0.0035f + crust * 0.0045f * (1.0f - 0.4f * dust) + fine * 0.0006f + grain_dome * 0.0014f * bare * grain_tone;
			field->color[index * 3 + 0] = settings->color[0] * tone * (1.0f - gray);
			field->color[index * 3 + 1] = settings->color[1] * tone;
			field->color[index * 3 + 2] = settings->color[2] * tone * (1.0f + gray);
			field->roughness[index] = clamp_unit(0.9f + 0.06f * dust + 0.03f * fine);
		}
	}
	// The stones pressed in: broken ones, angular (cells of three sizes, a
	// few of each filled), their flat tops worn level, dusty at their edges
	for (int pass = 0; pass < 3; pass++)
	{
		const float cell_meters[3] = { 0.075f, 0.036f, 0.017f };
		const float share[3] = { 0.07f, 0.13f, 0.2f };
		int cells = (int)fmaxf(roundf(field->meters / cell_meters[pass]), 8.0f);
		uint32_t seed = settings->seed + 700u + 100u * (uint32_t)pass;

#pragma omp parallel for schedule(static)
		for (int y = 0; y < size; y++)
		{
			for (int x = 0; x < size; x++)
			{
				float u = ((float)x + 0.5f) / (float)size;
				float v = ((float)y + 0.5f) / (float)size;
				int index = y * size + x;
				float wobble = 0.12f * tiling_fractal(u, v, cells * 2, 2, 0.6f, seed + 5u);
				int cell_x;
				int cell_y;
				float edge = tiling_cell_edge(u, v, cells, 0.9f, seed, &cell_x, &cell_y) + wobble * 0.5f;
				float inset = 0.12f + 0.16f * hash_unit(cell_x, cell_y, seed + 7u);
				float inside = (edge - inset) * cell_meters[pass];
				float cover;
				float rounded;
				float gray;
				float warm;
				float dusty;

				if (hash_unit(cell_x, cell_y, seed + 9u) >= share[pass] || inside <= -pixel_meters)
				{
					continue;
				}
				cover = clamp_unit(inside / pixel_meters + 0.5f);
				rounded = smooth_step(0.0f, 0.16f * cell_meters[pass], inside);
				gray = 0.30f + 0.42f * hash_unit(cell_x, cell_y, seed + 11u);
				warm = 0.04f + 0.12f * hash_unit(cell_x, cell_y, seed + 13u);
				dusty = mix_float(0.6f, 0.12f + 0.3f * hash_unit(cell_x, cell_y, seed + 15u), rounded);
				gray *= 1.0f + 0.12f * tiling_fractal(u, v, cells * 6, 2, 0.6f, seed + 17u);
				field->height[index] += cover * rounded * 0.11f * cell_meters[pass] * (0.6f + 0.8f * hash_unit(cell_x, cell_y, seed + 19u));
				field->color[index * 3 + 0] = mix_float(field->color[index * 3 + 0], mix_float(gray * (1.0f + warm), settings->color[0], dusty), cover);
				field->color[index * 3 + 1] = mix_float(field->color[index * 3 + 1], mix_float(gray, settings->color[1], dusty), cover);
				field->color[index * 3 + 2] = mix_float(field->color[index * 3 + 2], mix_float(gray * (1.0f - warm), settings->color[2], dusty), cover);
				field->roughness[index] = mix_float(field->roughness[index], 0.8f, cover * rounded);
			}
		}
	}
	// Loose grit over it all
	{
		int count = (int)(area * 3600.0f);

		for (int i = 0; i < count; i++)
		{
			uint32_t seed = settings->seed + 4000u;
			float x = hash_unit(i, 0, seed) * (float)size;
			float y = hash_unit(i, 1, seed) * (float)size;
			float spread = powf(hash_unit(i, 2, seed), 3.0f);
			float radius_meters = 0.0012f + 0.0026f * spread;
			float radius = radius_meters / pixel_meters;
			float gray = 0.42f + 0.26f * hash_unit(i, 3, seed);
			float warm = 0.02f + 0.1f * hash_unit(i, 4, seed);
			float dusty = 0.35f + 0.4f * hash_unit(i, 7, seed);
			float color[3] =
			{
				mix_float(gray * (1.0f + warm), settings->color[0], dusty),
				mix_float(gray, settings->color[1], dusty),
				mix_float(gray * (1.0f - warm), settings->color[2], dusty),
			};
			float where = tiling_fractal(x / (float)size, y / (float)size, (int)fmaxf(roundf(field->meters / 0.22f), 4.0f), 4, 0.5f,
				settings->seed + 11u);

			// (gathered where the dust is swept off)
			if (hash_unit(i, 9, seed) > 0.35f + 1.3f * smooth_step(-0.2f, 0.4f, where))
			{
				continue;
			}
			splat_dome(field, x, y, radius, radius * (0.6f + 0.4f * hash_unit(i, 5, seed)), hash_unit(i, 6, seed) * PI_F,
				radius_meters * 0.6f, 0.35f, color, 0.35f, 0.75f + 0.15f * hash_unit(i, 8, seed));
		}
	}
	shade_hollows(field, 3, 0.002f, 0.4f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// Snow: soft drifts, wind crust here and there, the light blue in its
// hollows; its mask (an overlay's: snow settles over the ground in its
// order) in patches a few decimeters across, fine at their edges
static bool make_snow(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;

	field->mask = malloc((size_t)size * (size_t)size * sizeof(float));
	if (field->mask == NULL)
	{
		return false;
	}
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float drifts = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.6f), 2.0f), 4, 0.5f, settings->seed + 11u);
			float crust = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.05f), 4.0f), 3, 0.55f, settings->seed + 13u);
			float grain = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.004f), 16.0f), 2, 0.6f, settings->seed + 17u);
			float patches = tiling_fractal(u, v, (int)fmaxf(roundf(field->meters / 0.4f), 2.0f), 5, 0.6f, settings->seed + 19u);
			float height = drifts * 0.02f + crust * 0.002f + grain * 0.0003f;
			float hollow = clamp_unit(0.5f - drifts * 0.8f);
			float tone = 0.97f + 0.03f * grain;

			field->height[index] = height;
			field->color[index * 3 + 0] = settings->color[0] * tone * (1.0f - 0.06f * hollow);
			field->color[index * 3 + 1] = settings->color[1] * tone * (1.0f - 0.03f * hollow);
			field->color[index * 3 + 2] = settings->color[2] * tone;
			field->roughness[index] = clamp_unit(0.62f - 0.12f * smooth_step(0.2f, 0.6f, crust) + 0.05f * grain);
			field->mask[index] = clamp_unit(0.5f + 0.8f * patches + 0.1f * crust);
		}
	}
	bake_light(field, settings->baked_light * 0.6f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Soaked: any of them after the rain (wet_sand, wet_dirt). The water fills
// the pores and the ground settles: the grains' and crumbs' relief softer,
// the colors deeper and darker, a sheen all over; in the lowest places
// (between the ripples, between the clods) water standing, a smooth film

// (settle: how much of the finest relief goes, 0..1)
static bool soak(const texture_settings_t *settings, field_t *field, float settle)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float *settled = malloc((size_t)size * (size_t)size * sizeof(float));
	float *wide = malloc((size_t)size * (size_t)size * sizeof(float));
	int histogram[4096];
	float lowest = 1e9f;
	float highest = -1e9f;
	float level;
	float meniscus;

	if (settled == NULL || wide == NULL)
	{
		free(settled);
		free(wide);
		return false;
	}
	// Settled: the finest relief (a grain, a crumb) mostly gone, a
	// clod's crumbs slumped together; and its color as smudged a little
	memcpy(settled, field->height, (size_t)size * (size_t)size * sizeof(float));
	blur_wrapping(settled, size, (int)fminf(fmaxf(settle * 0.003f / pixel_meters, 1.0f), 6.0f));
	for (int i = 0; i < size * size; i++)
	{
		field->height[i] = mix_float(field->height[i], settled[i], settle);
	}
	for (int k = 0; k < 3; k++)
	{
		for (int i = 0; i < size * size; i++)
		{
			wide[i] = field->color[i * 3 + k];
		}
		blur_wrapping(wide, size, (int)fminf(fmaxf(settle * 0.002f / pixel_meters, 1.0f), 4.0f));
		for (int i = 0; i < size * size; i++)
		{
			field->color[i * 3 + k] = mix_float(field->color[i * 3 + k], wide[i], settle * 0.6f);
		}
	}
	// Where water stands: the lowest share of the ground measured over a
	// centimeter or so (not in every grain's gap), its level from the
	// heights' spread
	memcpy(wide, field->height, (size_t)size * (size_t)size * sizeof(float));
	blur_wrapping(wide, size, (int)fminf(fmaxf(0.004f / pixel_meters, 1.0f), 8.0f));
	for (int i = 0; i < size * size; i++)
	{
		lowest = fminf(lowest, wide[i]);
		highest = fmaxf(highest, wide[i]);
	}
	memset(histogram, 0, sizeof(histogram));
	for (int i = 0; i < size * size; i++)
	{
		int bin = (int)((wide[i] - lowest) / fmaxf(highest - lowest, 1e-9f) * 4095.0f);

		histogram[bin]++;
	}
	{
		long want = (long)((double)settings->puddles * (double)size * (double)size);
		long seen = 0;
		int bin = 0;

		while (bin < 4095 && seen + histogram[bin] < want)
		{
			seen += histogram[bin];
			bin++;
		}
		level = lowest + ((float)bin + 0.5f) / 4095.0f * (highest - lowest);
	}
	// (the water's edge a little soft: it creeps up the grains)
	meniscus = fmaxf((highest - lowest) * 0.02f, 0.00005f);
#pragma omp parallel for schedule(static)
	for (int i = 0; i < size * size; i++)
	{
		float water = settings->puddles > 0.0f ? smooth_step(level + meniscus, level - meniscus, wide[i]) : 0.0f;
		float luminance = field->color[i * 3] * 0.3f + field->color[i * 3 + 1] * 0.59f + field->color[i * 3 + 2] * 0.11f;

		for (int k = 0; k < 3; k++)
		{
			// (deeper: the color pulled away from its gray, then darker; a
			// little darker still under the water)
			float c = luminance + (field->color[i * 3 + k] - luminance) * 1.25f;

			field->color[i * 3 + k] = clamp_unit(c * 0.8f * (1.0f - 0.2f * water));
		}
		// The water's top flat: its level over what is under it
		field->height[i] = mix_float(field->height[i], fmaxf(field->height[i], level + (field->height[i] - wide[i]) * 0.1f), water);
		field->roughness[i] = mix_float(field->roughness[i] * 0.4f, 0.05f, water);
	}
	free(settled);
	free(wide);
	return true;
}

// The color a little crisper, as a photograph's is after its sharpening:
// each pixel pushed away from its surroundings' average (amount: how far;
// passes: how wide the surroundings, 1 the pixels next to it, 10 or so a
// centimeter of them: the local contrast). No halos: a pixel never goes
// past the lightest or the darkest of the pixels right round it, so a
// dark line gets no pale rim, a pale one no dark rim (the overshoot that
// makes them is cut off, the texture between stays sharpened)
static void sharpen_color(field_t *field, int passes, float amount)
{
	int size = field->size;
	int reach = passes > 1 ? 2 : 1;
	float *around = malloc((size_t)size * (size_t)size * sizeof(float));
	float *lowest = malloc((size_t)size * (size_t)size * sizeof(float));
	float *highest = malloc((size_t)size * (size_t)size * sizeof(float));
	float *row_lowest = malloc((size_t)size * (size_t)size * sizeof(float));
	float *row_highest = malloc((size_t)size * (size_t)size * sizeof(float));

	if (around == NULL || lowest == NULL || highest == NULL || row_lowest == NULL || row_highest == NULL)
	{
		free(around);
		free(lowest);
		free(highest);
		free(row_lowest);
		free(row_highest);
		return;
	}
	for (int k = 0; k < 3; k++)
	{
		for (int i = 0; i < size * size; i++)
		{
			around[i] = field->color[i * 3 + k];
		}
		// (the lightest and darkest within reach: along the rows, then
		// down the columns)
#pragma omp parallel for schedule(static)
		for (int y = 0; y < size; y++)
		{
			for (int x = 0; x < size; x++)
			{
				float low = 1e9f;
				float high = -1e9f;

				for (int d = -reach; d <= reach; d++)
				{
					float value = around[y * size + wrap_index(x + d, size)];

					low = fminf(low, value);
					high = fmaxf(high, value);
				}
				row_lowest[y * size + x] = low;
				row_highest[y * size + x] = high;
			}
		}
#pragma omp parallel for schedule(static)
		for (int y = 0; y < size; y++)
		{
			for (int x = 0; x < size; x++)
			{
				float low = 1e9f;
				float high = -1e9f;

				for (int d = -reach; d <= reach; d++)
				{
					int row = wrap_index(y + d, size);

					low = fminf(low, row_lowest[row * size + x]);
					high = fmaxf(high, row_highest[row * size + x]);
				}
				lowest[y * size + x] = low;
				highest[y * size + x] = high;
			}
		}
		blur_wrapping(around, size, passes);
		for (int i = 0; i < size * size; i++)
		{
			float sharpened = field->color[i * 3 + k] + amount * (field->color[i * 3 + k] - around[i]);

			field->color[i * 3 + k] = fminf(fmaxf(sharpened, lowest[i]), highest[i]);
		}
	}
	free(around);
	free(lowest);
	free(highest);
	free(row_lowest);
	free(row_highest);
}

// ---------------------------------------------------------------------------
// Timber: one face of worked wood all over the picture (a beam's, a log's,
// a post's), its grain across it: fibers of every length (the long dark
// lines where they have parted, fine ones between), broad lighter and
// darker bands, the grain flowing round a few knots; long checks that
// bend a little across the grain; a worm's hole here and there. It
// repeats both ways: nothing in it knows where the picture ends.

#define TIMBER_KNOTS 24
#define TIMBER_CHECKS 64

typedef struct
{
	float x;                           // meters
	float y;                           // meters
	float radius;                      // meters
	float turn;                        // its rings' and checks' turn (radians)
	float dead;                        // 0 a sound knot .. 1 a dead one
} timber_knot_t;

typedef struct
{
	float x;                           // its middle (meters)
	float y;                           // which line of the grain it follows at its middle (meters)
	float half_length;                 // meters
	float width;                       // at its middle (meters)
	float bend;                        // how far it bows across the grain (meters)
	float sway;                        // and winds (meters)
	float phase;                       // radians
} timber_check_t;

typedef struct
{
	float meters;
	uint32_t seed;
	float warmth;                      // how much the dark wood reddens and the pale yellows (1: new timber; 0: weathered gray)
	float waviness;                    // how much the grain winds (1: the timber's)
	float contrast;                    // how far its tones are from the wood's own (1: the timber's)
	float planed;                      // how much of the plane's trails shows (1: the timber's; 0: none, a weathered face)
	float torn;                        // how much of the slivers the plane tore up shows (0 .. 1)
	float ragged;                      // how much its checks step from fiber to fiber (0 .. 1)
	bool golden;                       // its light fibers yellow, not pink, its weathered patches beige
	float knot_strength;               // how dark its knots are against the wood (the contrast's, unless set after)
	float knot_swirl;                  // how far round a knot the grain is pushed aside (1: the timber's)
	float worm_holes;                  // the share of its 9 cm cells with a worm's hole (0 .. 1)
	int knot_count;
	timber_knot_t knots[TIMBER_KNOTS];
	int check_count;
	timber_check_t checks[TIMBER_CHECKS];
} timber_face_t;

static void timber_lay(timber_face_t *face, const texture_settings_t *settings, float meters, float knots_per_square_meter, float checks_per_square_meter,
	float warmth, float waviness, float contrast, float planed)
{
	uint32_t seed = hash_u32(settings->seed * 6151u + 29u);
	int knots = (int)fminf(fmaxf(roundf(meters * meters * knots_per_square_meter), 1.0f), (float)TIMBER_KNOTS);
	int checks = (int)fminf(fmaxf(roundf(meters * meters * checks_per_square_meter), 2.0f), (float)TIMBER_CHECKS);

	face->meters = meters;
	face->seed = settings->seed;
	face->warmth = warmth;
	face->waviness = waviness;
	face->contrast = contrast;
	face->planed = planed;
	face->torn = 1.0f;
	face->ragged = 1.0f - planed;
	face->golden = false;
	face->knot_strength = contrast;
	face->knot_swirl = 1.0f;
	face->worm_holes = 0.3f;
	for (int k = 0; k < knots; k++)
	{
		timber_knot_t *knot = &face->knots[face->knot_count];
		bool clear = true;

		knot->x = hash_unit(k, 1, seed) * meters;
		knot->y = hash_unit(k, 2, seed) * meters;
		knot->radius = fminf(0.024f + 0.022f * powf(hash_unit(k, 3, seed), 1.5f), meters * 0.05f);
		knot->turn = hash_unit(k, 4, seed) * 2.0f * PI_F;
		knot->dead = hash_unit(k, 5, seed) < 0.3f ? 0.5f + 0.5f * hash_unit(k, 6, seed) : 0.3f * hash_unit(k, 6, seed);
		// (not beside another one)
		for (int other = 0; other < face->knot_count; other++)
		{
			if (fabsf(wrap_difference(face->knots[other].x, knot->x, meters)) < 0.3f
				&& fabsf(wrap_difference(face->knots[other].y, knot->y, meters)) < 0.15f)
			{
				clear = false;
			}
		}
		if (clear)
		{
			face->knot_count++;
		}
	}
	for (int k = 0; k < checks; k++)
	{
		timber_check_t *check = &face->checks[face->check_count++];
		float size = powf(hash_unit(k, 13, seed), 1.6f);

		check->x = hash_unit(k, 11, seed) * meters;
		check->y = hash_unit(k, 12, seed) * meters;
		check->half_length = fminf(0.08f + 0.42f * size, meters * 0.3f);
		check->width = 0.0018f + 0.004f * size;
		check->bend = (hash_unit(k, 14, seed) * 2.0f - 1.0f) * 0.06f * (0.3f + size) * waviness;
		check->sway = (hash_unit(k, 15, seed) * 2.0f - 1.0f) * 0.02f * fminf(waviness * 2.0f, 1.0f);
		check->phase = hash_unit(k, 16, seed) * 2.0f * PI_F;
	}
}

// The face at a point: its height (meters), color and roughness; and which
// line of the grain it is on (meters; NULL: not asked)
static void timber_sample_grain(const timber_face_t *face, const float wood[3], float x, float y, float *height_out, float color_out[3], float *roughness_out,
	float *grain_out)
{
	float meters = face->meters;
	uint32_t seed = face->seed;
	float u = x / meters;
	float v = y / meters;
	// The grain's lines: across the picture, winding a little, pushed
	// aside round each knot
	float grain = y + face->waviness * 0.03f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.8f), 1.0f), (int)fmaxf(roundf(meters / 0.3f), 2.0f), 2, seed + 1u)
		+ face->waviness * 0.006f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.22f), 2.0f), (int)fmaxf(roundf(meters / 0.07f), 4.0f), 2, seed + 2u)
		+ 0.001f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.12f), 4.0f), (int)fmaxf(roundf(meters / 0.03f), 8.0f), 2, seed + 3u);
	float knot_body = 0.0f;
	float knot_rim = 0.0f;
	float knot_rings = 0.0f;
	float knot_star = 0.0f;
	float knot_dead = 0.0f;
	float knot_eye = 0.0f;
	float knot_middle = 0.0f;
	float knot_hug = 0.0f;
	float grain_v;
	float check = 0.0f;
	float check_near = 0.0f;
	float check_lip = 0.0f;
	float height;
	float color[3];
	float roughness;

	for (int k = 0; k < face->knot_count; k++)
	{
		const timber_knot_t *knot = &face->knots[k];
		float dx = wrap_difference(knot->x, x, meters);
		float dy = wrap_difference(knot->y, y, meters);
		float reach = knot->radius * 2.4f * face->knot_swirl;
		float along = dx / 3.2f;
		float window = (1.0f - smooth_step(0.2f * meters, 0.45f * meters, fabsf(dx))) * (1.0f - smooth_step(0.2f * meters, 0.45f * meters, fabsf(dy)));
		float from = sqrtf(dx * dx / (1.25f * 1.25f) + dy * dy) / knot->radius;
		float far = (along * along + dy * dy) / (reach * reach);
		// (how far from the knot's own line of the grain, as the grain
		// runs here: nothing on the line through its middle, the lines
		// over and under it pressed against it)
		float stream = fabsf(dy) * far / (far + 1.0f) / knot->radius;

		// (pushed aside, not stopped: in the eye before and behind the knot
		// the lines still run, a third as close)
		grain -= 0.65f * dy * window / (far + 1.0f);
		// The eye round it: the wood darker where the grain is pressed
		// together over and under the knot, out to its points; and the
		// dark lines that hug it there (the grain's own, opened by the
		// knot's swelling), fading along its tails
		knot_eye = fmaxf(knot_eye, expf(-far * 0.9f));
		knot_hug = fmaxf(knot_hug, fmaxf((1.0f - smooth_step(0.0f, 0.1f, fabsf(stream - 0.34f))) * expf(-far * 0.22f),
			0.6f * (1.0f - smooth_step(0.0f, 0.08f, fabsf(stream - 0.62f))) * expf(-far * 0.35f)) * smooth_step(0.95f, 1.15f, from));
		if (from < 1.6f)
		{
			float angle = atan2f(dy, dx) + knot->turn;
			float lumpy = cell_noise(dx / knot->radius * 1.7f + 9.0f, dy / knot->radius * 1.7f + 9.0f, 64, seed + 50u + (uint32_t)k);
			float rough = cell_noise(dx / knot->radius * 6.0f + 9.0f, dy / knot->radius * 6.0f + 9.0f, 64, seed + 90u + (uint32_t)k);
			// (its outline uneven, no circle: lumps, and a ragged edge)
			float wobbled = from * (1.0f + 0.06f * sinf(2.0f * angle) + 0.2f * lumpy + 0.03f * rough);
			float body = 1.0f - smooth_step(0.75f, 1.0f, wobbled);
			float rim = expf(-powf((wobbled - 1.0f) / 0.13f, 2.0f)) * (0.7f + 0.5f * lumpy);
			// (its rings rough, not drawn with a compass; its heart dark
			// and ragged)
			float rings = 0.5f + 0.5f * cosf(2.0f * PI_F * (wobbled * knot->radius / 0.0042f + 0.7f * lumpy + 0.12f * rough));
			float middle = 1.0f - smooth_step(0.2f, 0.62f, wobbled + 0.3f * rough);
			float star = 0.0f;

			// (checks from its heart: each its own length and width)
			for (int j = 0; j < 6; j++)
			{
				float own = hash_unit(j, k, seed + 95u);
				float ray = angle - (float)j * 1.047f - 0.7f * (own - 0.5f) - 0.25f * lumpy;
				float length = 0.45f + 0.5f * hash_unit(j, k, seed + 96u);
				float width = (0.0006f + 0.0008f * own) * (1.0f - from / length);

				if (cosf(ray) > 0.0f && width > 0.0f)
				{
					star = fmaxf(star, (1.0f - smooth_step(0.4f * width, width, from * knot->radius * fabsf(sinf(ray)))) * smooth_step(0.0f, 0.08f, from));
				}
			}
			if (body > knot_body)
			{
				knot_body = body;
				knot_rings = rings;
				knot_dead = knot->dead;
				knot_middle = middle;
			}
			knot_rim = fmaxf(knot_rim, clamp_unit(rim) * (0.6f + 0.4f * knot->dead));
			knot_star = fmaxf(knot_star, star * (0.6f + 0.4f * knot->dead) * body);
		}
	}
	grain_v = grain / meters;
	if (grain_out != NULL)
	{
		*grain_out = grain;
	}
	// Checks: each along the grain at its middle, bowing and winding
	// across it, widest there, drawn out to nothing
	for (int k = 0; k < face->check_count; k++)
	{
		const timber_check_t *crack = &face->checks[k];
		float dx = wrap_difference(crack->x, x, meters);
		float part;
		float width;
		float off;
		float jag = 0.0f;

		if (fabsf(dx) >= crack->half_length)
		{
			continue;
		}
		part = dx / crack->half_length;
		width = crack->width * powf(1.0f - part * part, 0.7f);
		// (a weathered face's checks ragged: stepping from fiber to fiber,
		// wider and narrower)
		if (face->ragged > 0.0f)
		{
			float ragged = cell_noise(dx / 0.014f + 100.0f, (float)k + 0.5f, 4096, seed + 70u) + 0.5f * cell_noise(dx / 0.005f + 100.0f, (float)k + 0.5f, 4096, seed + 71u);

			width *= 1.0f + 0.5f * face->ragged * cell_noise(dx / 0.03f + 100.0f, (float)k + 0.5f, 4096, seed + 72u);
			jag = 0.0022f * face->ragged * ragged;
		}
		off = fabsf(wrap_difference(crack->y, grain, meters) - crack->bend * (part * part - 0.4f) - crack->sway * sinf(2.5f * part + crack->phase) - jag);
		check = fmaxf(check, 1.0f - smooth_step(0.25f * width, width, off));
		check_near = fmaxf(check_near, (1.0f - smooth_step(width, width * 5.0f, off)) * (1.0f - part * part));
		// (its lips: the wood lifted and worn pale along it)
		check_lip = fmaxf(check_lip, smooth_step(width * 0.9f, width * 1.3f, off) * (1.0f - smooth_step(width * 1.6f, width * 3.5f, off)) * (1.0f - part * part));
	}
	{
		// Its wood: bands, streaks, fibers, each finer than the last, all
		// along the grain; the long dark lines and the fine ones where
		// the fibers have parted; furrows between the rings, running into
		// each other
		// (the broad things, bands, stains, the plane's trails: none runs
		// the picture's whole width, each winds its own way a little off
		// the grain, as a snake's track)
		float winding = (0.09f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.45f), 2.0f), (int)fmaxf(roundf(meters / 0.5f), 2.0f), 2, seed + 5u)
			+ 0.025f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), (int)fmaxf(roundf(meters / 0.3f), 2.0f), 2, seed + 6u)) / meters;
		// (the dark ones stay nearly on the grain: a dark band across it
		// reads as a stain; the pale ones wander the most)
		float band_v = grain_v + 0.5f * winding * face->waviness;
		float dark_v = grain_v + 0.25f * winding * face->waviness;
		float pale_v = grain_v + 1.7f * winding * face->waviness;
		float trail_v = grain_v + (0.14f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.35f), 2.0f), (int)fmaxf(roundf(meters / 0.4f), 2.0f), 2, seed + 7u)) / meters;
		float bands = staggered_noise(u, band_v, (int)fmaxf(roundf(meters / 0.6f), 2.0f), (int)fmaxf(roundf(meters / 0.14f), 2.0f), 3, seed + 11u);
		float streaks = staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 1.2f), 1.0f), (int)fmaxf(roundf(meters / 0.03f), 8.0f), 4, seed + 12u);
		float fibers = staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.35f), 2.0f), (int)fmaxf(roundf(meters / 0.006f), 16.0f), 3, seed + 13u);
		float fine = staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), (int)fmaxf(roundf(meters / 0.0014f), 16.0f), 2, seed + 14u);
		float line_here = staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 1.4f), 1.0f), (int)fmaxf(roundf(meters / 0.022f), 8.0f), 4, seed + 15u);
		float long_lines = 1.0f - smooth_step(0.01f, 0.07f, fabsf(line_here));
		// (and whole dark streaks, a few fibers wide)
		float dark_streaks = smooth_step(0.1f, 0.5f, staggered_noise(u, dark_v, (int)fmaxf(roundf(meters / 0.7f), 2.0f),
			(int)fmaxf(roundf(meters / 0.045f), 4.0f), 2, seed + 20u));
		float short_lines = 1.0f - smooth_step(0.0f, 0.1f, fabsf(staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.1f), 4.0f),
			(int)fmaxf(roundf(meters / 0.004f), 16.0f), 3, seed + 16u)));
		// (the lines broken: showing here, faint there; pale fibers as well
		// as dark; short dark dashes, the wood's open pores; coarser grit;
		// dark stains)
		float broken = smooth_step(-0.25f, 0.2f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.12f), 4.0f), (int)fmaxf(roundf(meters / 0.02f), 8.0f),
			2, seed + 22u));
		float light_lines = 1.0f - smooth_step(0.01f, 0.06f, fabsf(staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 1.0f), 1.0f),
			(int)fmaxf(roundf(meters / 0.018f), 8.0f), 4, seed + 23u)));
		float dashes = smooth_step(0.3f, 0.45f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.05f), 8.0f),
			(int)fmaxf(roundf(meters / 0.0016f), 16.0f), 1, seed + 24u));
		float coarse = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.012f), 8.0f), 3, 0.6f, seed + 25u);
		// The plane's marks: where its iron tore the grain instead of
		// cutting it, slivers lifted and left pale (short, along the
		// grain, in patches: where the grain ran against the iron)
		float torn = smooth_step(0.42f, 0.56f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.014f), 8.0f), (int)fmaxf(roundf(meters / 0.0026f), 16.0f),
			1, seed + 27u)) * smooth_step(0.0f, 0.45f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), 3, 0.55f, seed + 28u)) * face->torn;
		// (each long dark line's lit side: the edge under it catches the
		// light, as every furrow's does in a photograph)
		float line_below = staggered_noise(u, grain_v + 0.0012f / meters, (int)fmaxf(roundf(meters / 1.4f), 1.0f), (int)fmaxf(roundf(meters / 0.022f), 8.0f), 4,
			seed + 15u);
		float line_side = (line_below > line_here ? 1.0f : -1.0f) * line_here;
		float lit_edge = smooth_step(0.05f, 0.09f, line_side) * (1.0f - smooth_step(0.11f, 0.22f, line_side)) * (0.35f + 0.65f * broken);
		// (dark stains: soft, whole, drawn out along the grain)
		float stains = smooth_step(0.05f, 0.7f, staggered_noise(u, dark_v, (int)fmaxf(roundf(meters / 0.6f), 2.0f), (int)fmaxf(roundf(meters / 0.22f), 2.0f), 2,
			seed + 26u));
		// The plane's trails: long faint tracks along the grain, winding a
		// little (the hand's), the wood a shade warmer on them
		float strokes = powf(1.0f - fminf(fabsf(staggered_noise(u, trail_v, (int)fmaxf(roundf(meters / 0.5f), 2.0f), (int)fmaxf(roundf(meters / 0.06f), 4.0f),
			2, seed + 36u)) * 3.5f, 1.0f), 3.0f) * face->planed;
		float ring_count = fmaxf(roundf(meters / 0.018f), 4.0f);
		float phase = grain_v * ring_count + 3.0f * staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 1.6f), 1.0f),
			(int)fmaxf(roundf(meters / 0.05f), 4.0f), 2, seed + 17u);
		float within = phase - floorf(phase);
		float furrow = 1.0f - smooth_step(0.04f, 0.15f, fminf(within, 1.0f - within));
		float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 18u);
		// (blotches that follow nothing: stains, wear, the weather's side)
		float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), 2, 0.5f, seed + 21u);
		float pale = smooth_step(0.05f, 0.6f, staggered_noise(u, pale_v, (int)fmaxf(roundf(meters / 0.8f), 2.0f), (int)fmaxf(roundf(meters / 0.12f), 2.0f),
			2, seed + 19u));
		// (a worm's holes: few, small, black)
		int hole_cells = (int)fmaxf(roundf(meters / 0.09f), 4.0f);
		cells_t hole = tiling_cells(u, v, hole_cells, 0.9f, seed + 30u);
		float hole_radius = (0.0009f + 0.0016f * hash_unit(hole.cell_x, hole.cell_y, seed + 31u)) * (float)hole_cells / meters;
		float pit = hash_unit(hole.cell_x, hole.cell_y, seed + 32u) < face->worm_holes ? 1.0f - smooth_step(0.5f * hole_radius, hole_radius, hole.nearest) : 0.0f;
		float open = 1.0f - knot_body;
		float tone = (1.0f + 0.3f * bands) * (1.0f + 0.26f * streaks) * (1.0f + 0.24f * fibers) * (1.0f + 0.22f * fine)
			* (1.0f - 0.55f * long_lines * (0.35f + 0.65f * broken) * open) * (1.0f - 0.3f * short_lines * open) * (1.0f - 0.25f * furrow * open)
			* (1.0f + 0.28f * light_lines * (1.0f - 0.6f * broken) * open) * (1.0f - 0.4f * dashes * open * (1.0f - knot_eye)) * (1.0f + 0.08f * grit) * (1.0f + 0.04f * coarse)
			* (1.0f + 0.4f * torn * open) * (1.0f + 0.3f * lit_edge * open)
			* (1.0f + 0.1f * mottle) * (1.0f - 0.28f * stains)
			* (1.0f - 0.3f * dark_streaks) * (1.0f - 0.4f * knot_eye) * (1.0f - 0.6f * knot_hug * open) * (1.0f - 0.12f * check_near) * (1.0f + 0.3f * check_lip);
		// (the dark wood redder, the light yellower and duller: the red
		// falls slowest as it darkens, the blue fastest)
		float luminance;

		tone = powf(fmaxf(tone, 0.05f), 1.2f * face->contrast);
		if (face->golden)
		{
			// (measured off a photograph)
			color[0] = wood[0] * powf(tone, 0.84f);
			color[1] = wood[1] * powf(tone, 1.08f);
			color[2] = wood[2] * powf(tone, 1.36f);
			luminance = color[0] * 0.3f + color[1] * 0.59f + color[2] * 0.11f;
			color[0] = mix_float(color[0], luminance * 1.27f * 1.24f, 0.70f * pale);
			color[1] = mix_float(color[1], luminance * 0.93f * 1.24f, 0.70f * pale);
			color[2] = mix_float(color[2], luminance * 0.64f * 1.24f, 0.70f * pale);
		}
		else
		{
			color[0] = wood[0] * powf(tone, 1.0f - 0.15f * face->warmth) * (1.0f + 0.22f * strokes * open);
			color[1] = wood[1] * tone * (1.0f + 0.16f * strokes * open);
			color[2] = wood[2] * powf(tone, 1.0f + 0.3f * face->warmth) * (1.0f - 0.02f * strokes * open);
			// (weathered pale in patches: toward a dull straw)
			luminance = color[0] * 0.3f + color[1] * 0.59f + color[2] * 0.11f;
			color[0] = mix_float(color[0], luminance * mix_float(1.08f, 1.32f, face->warmth), 0.5f * pale);
			color[1] = mix_float(color[1], luminance * mix_float(1.08f, 1.12f, face->warmth), 0.5f * pale);
			color[2] = mix_float(color[2], luminance * mix_float(1.08f, 0.86f, face->warmth), 0.5f * pale);
		}
		height = 0.0015f * bands + 0.001f * streaks + 0.0007f * fibers + 0.0002f * fine + 0.0001f * grit - 0.0006f * dark_streaks
			- (0.0008f * long_lines * (0.35f + 0.65f * broken) + 0.0003f * short_lines + 0.0006f * furrow + 0.0004f * dashes - 0.0003f * light_lines) * open
			+ 0.00008f * coarse + (0.0003f * torn + 0.0002f * lit_edge + 0.00012f * strokes) * open + 0.0005f * check_lip - 0.004f * check - 0.002f * pit
			+ knot_body * (0.0006f + 0.0004f * knot_rings - 0.0008f * knot_middle) - 0.0014f * knot_rim - 0.0015f * knot_star - 0.0008f * knot_hug * open;
		roughness = 0.8f + 0.06f * long_lines + 0.05f * grit - 0.04f * fine;
		if (knot_body > 0.0f || knot_rim > 0.0f)
		{
			float dark = mix_float(0.56f, 0.4f, knot_dead) * (0.66f + 0.5f * knot_rings) * (1.0f - 0.6f * knot_middle) * (1.0f + 0.3f * mottle + 0.3f * grit);
			float knot_color[3] = { wood[0] * dark * mix_float(1.0f, 1.08f, face->warmth), wood[1] * dark * mix_float(0.97f, 0.9f, face->warmth),
				wood[2] * dark * mix_float(0.92f, 0.72f, face->warmth) };

			for (int k = 0; k < 3; k++)
			{
				color[k] = mix_float(color[k], knot_color[k], knot_body * (0.5f + 0.5f * face->knot_strength)) * (1.0f - 0.6f * knot_rim * (0.4f + 0.6f * face->knot_strength))
					* (1.0f - 0.55f * knot_star);
			}
			roughness = mix_float(roughness, 0.7f, knot_body);
		}
		for (int k = 0; k < 3; k++)
		{
			color[k] *= (1.0f - 0.85f * check) * (1.0f - 0.8f * pit);
		}
	}
	*height_out = height;
	memcpy(color_out, color, sizeof(color));
	*roughness_out = clamp_unit(roughness);
}

static void timber_sample(const timber_face_t *face, const float wood[3], float x, float y, float *height_out, float color_out[3], float *roughness_out)
{
	timber_sample_grain(face, wood, x, y, height_out, color_out, roughness_out, NULL);
}

static bool make_timber(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	timber_face_t *face = calloc(1, sizeof(timber_face_t));

	if (face == NULL)
	{
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	// (split and weathered, no plane's marks on it; straight grained, its knots small in it; the checks are what
	// winds)
	timber_lay(face, settings, field->meters, 0.55f, 3.0f, 1.0f, 0.32f, 0.86f, 0.0f);
	face->torn = 0.0f;
	face->ragged = 0.12f;
	face->golden = true;
	face->knot_strength = 0.75f;
	face->knot_swirl = 0.62f;
	face->worm_holes = 0.05f;
	for (int i = 0; i < face->check_count; i++)
	{
		face->checks[i].bend *= 2.6f;
		face->checks[i].sway *= 1.6f;
		face->checks[i].width *= 0.80f;
	}
	// (each pixel the average of four points in it: the fibers and the
	// checks are finer than a pixel)
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				float height;
				float color[3];
				float roughness;

				timber_sample(face, settings->color, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters, &height, color, &roughness);
				height_sum += height;
				roughness_sum += roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	free(face);
	shade_hollows(field, (int)fminf(fmaxf(0.003f / pixel_meters, 2.0f), 6.0f), 0.003f, 0.45f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, 1, 0.6f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Planks: an old floor's (a porch's, a bridge's), down the picture: planks
// of several widths, each of a few pieces butted end to end, a gap between
// two planks (dirt in it), their edges worn round and dark. Each piece is
// its own wood (the timber's, turned: weathered gray, many checks), a
// little higher or lower than the next, a little cupped; square forged
// nails near its ends.

#define PLANK_COLUMNS 48
#define PLANK_PIECES 3

typedef struct
{
	float start;                       // where it begins down the picture (meters)
	float along_shift;                 // which wood: where in the timber's face it is cut from (meters)
	float across_shift;
	float tone;                        // lighter or darker than the others
	float gray;                        // how weathered to gray (0 .. 1)
	float lift;                        // higher or lower than the others (meters)
	float nails_before;                // nails above its start, in the piece that ends there (0 none, 1 one, 2 two)
	float nails_after;                 // and under it, in itself
} plank_piece_t;

typedef struct
{
	float left;                        // its left edge (meters)
	float gap;                         // half the gap at that edge (meters)
	uint32_t seed;
	bool jointed;                      // butt joints in it (one, for a single piece: its end against its own start, a picture on)
	int piece_count;
	plank_piece_t pieces[PLANK_PIECES];
} plank_column_t;

typedef struct
{
	float meters;
	uint32_t seed;
	int count;
	plank_column_t columns[PLANK_COLUMNS];
	timber_face_t wood;
} plank_floor_t;

static void plank_lay(plank_floor_t *floor, const texture_settings_t *settings, float meters)
{
	float width = settings->board_meters > 0.0f ? settings->board_meters : 0.33f;

	floor->meters = meters;
	floor->seed = settings->seed;
	floor->count = (int)fminf(fmaxf(roundf(meters / width), 1.0f), (float)PLANK_COLUMNS);
	timber_lay(&floor->wood, settings, meters, 1.0f, 9.0f, 0.2f, 0.28f, 0.24f, 0.0f);
	// (fewer worm holes than a beam; a floor's checks finer than a
	// beam's: thin boards, nailed down)
	floor->wood.worm_holes = 0.10f;
	// (its knots the wood's own color nearly, the grain well round them)
	floor->wood.knot_strength = 0.12f;
	floor->wood.knot_swirl = 1.5f;
	for (int k = 0; k < floor->wood.check_count; k++)
	{
		floor->wood.checks[k].width *= 0.62f;
		floor->wood.checks[k].bend *= 0.6f;
	}
	for (int c = 0; c < floor->count; c++)
	{
		plank_column_t *column = &floor->columns[c];
		uint32_t seed = hash_u32(settings->seed * 4099u + (uint32_t)c * 7717u + 5u);
		float starts[PLANK_PIECES];

		column->seed = seed;
		// (planks of several widths: each edge off its even place)
		column->left = ((float)c + 0.5f + (hash_unit(0, 0, seed) - 0.5f) * 0.27f) / (float)floor->count * meters;
		column->gap = 0.0035f + 0.003f * hash_unit(1, 0, seed);
		// (one piece the picture's whole length; two where it is long enough)
		column->piece_count = meters < 3.0f || hash_unit(2, 0, seed) < 0.45f ? 1 : 2;
		column->jointed = column->piece_count > 1 || (meters >= 1.0f && hash_unit(2, 1, seed) < 0.68f);
		if (column->piece_count > PLANK_PIECES)
		{
			column->piece_count = PLANK_PIECES;
		}
		for (int k = 0; k < column->piece_count; k++)
		{
			starts[k] = ((float)k + 0.15f + 0.7f * hash_unit(k, 3, seed)) / (float)column->piece_count * meters;
		}
		for (int k = 0; k < column->piece_count; k++)
		{
			plank_piece_t *piece = &column->pieces[k];

			piece->start = starts[k];
			piece->along_shift = hash_unit(k, 4, seed) * meters;
			piece->across_shift = hash_unit(k, 5, seed) * meters;
			piece->tone = 0.9f + 0.2f * hash_unit(k, 6, seed);
			piece->gray = 0.25f + 0.55f * hash_unit(k, 7, seed);
			piece->lift = (hash_unit(k, 8, seed) - 0.5f) * 0.0025f;
			// (nails only where there is a joint, and not at every one)
			piece->nails_before = column->jointed && hash_unit(k, 9, seed) < 0.6f ? 1.0f + floorf(hash_unit(k, 10, seed) * 1.99f) : 0.0f;
			piece->nails_after = column->jointed && hash_unit(k, 11, seed) < 0.6f ? 1.0f + floorf(hash_unit(k, 12, seed) * 1.99f) : 0.0f;
		}
	}
}

// Where column number's left edge is at y (meters; number any whole
// number: column number + count is column number a picture to the right),
// and half the gap there (the planks not quite straight, the gap wider and
// narrower, a splinter gone here and there)
static float plank_edge(const plank_floor_t *floor, int number, float y, float *gap_out)
{
	const plank_column_t *column = &floor->columns[wrap_index(number, floor->count)];
	float v = y / floor->meters;
	int bow_period = (int)fmaxf(roundf(floor->meters / 0.6f), 1.0f);
	int gap_period = (int)fmaxf(roundf(floor->meters / 0.15f), 4.0f);
	int chip_period = (int)fmaxf(roundf(floor->meters / 0.03f), 8.0f);
	float lap = floorf((float)number / (float)floor->count);

	// (old planks: shrunk here and swollen there, so the gap narrows and
	// widens a little; and its edges ragged all the way along, never
	// much: every few centimeters a little out, a little in, a fine
	// fraying on top of that)
	*gap_out = fmaxf(column->gap * (1.0f + 0.45f * cell_noise(0.2f, v * (float)bow_period * 2.0f, bow_period * 2, column->seed + 25u)
		+ 0.2f * cell_noise(0.6f, v * (float)gap_period, gap_period, column->seed + 22u))
		+ 0.0007f * cell_noise(0.4f, v * (float)chip_period, chip_period, column->seed + 23u)
		+ 0.0004f * cell_noise(0.9f, v * (float)chip_period * 3.0f, chip_period * 3, column->seed + 27u), 0.0006f);
	return column->left + lap * floor->meters + 0.012f * cell_noise(0.3f, v * (float)bow_period, bow_period, column->seed + 21u)
		+ 0.005f * cell_noise(0.8f, v * (float)bow_period * 3.0f, bow_period * 3, column->seed + 26u)
		+ 0.0015f * cell_noise(0.7f, v * (float)gap_period, gap_period, column->seed + 24u);
}

// The floor at a point: its height (meters), color and roughness
static void plank_sample(const plank_floor_t *floor, const float wood[3], float x, float y, float *height_out, float color_out[3], float *roughness_out)
{
	float meters = floor->meters;
	int number = (int)floorf(x / meters * (float)floor->count) - 2;
	const plank_column_t *column;
	const plank_piece_t *piece;
	float left_gap;
	float right_gap;
	float left;
	float right;
	float joint = 1e9f;
	float inside;
	float solid;
	float worn;
	float height;
	float color[3];
	float roughness;
	float luminance;
	float across;
	float dirt;
	int piece_index = 0;

	// Which plank: the last whose left edge is left of the point
	right = plank_edge(floor, number + 1, y, &right_gap);
	while (x >= right)
	{
		number++;
		right = plank_edge(floor, number + 1, y, &right_gap);
	}
	left = plank_edge(floor, number, y, &left_gap);
	column = &floor->columns[wrap_index(number, floor->count)];
	// Which piece of it: the last that begins above the point (the last
	// of all runs on round the picture's edge)
	// (a joint is a saw's cut by eye: a little askew, not quite straight)
	across = (x - left) / fmaxf(right - left, 1e-4f);
	piece_index = column->piece_count - 1;
	for (int k = 0; k < column->piece_count; k++)
	{
		float cut = column->pieces[k].start + (hash_unit(k, 50, column->seed) - 0.5f) * 0.012f * (across - 0.5f) * 2.0f
			+ 0.0012f * cell_noise(across * 6.0f + 3.0f, (float)k + 0.5f, 64, column->seed + 51u);

		if (cut <= y)
		{
			piece_index = k;
		}
		if (column->jointed)
		{
			joint = fminf(joint, fabsf(wrap_difference(cut, y, meters)));
		}
	}
	piece = &column->pieces[piece_index];
	// Its wood: the timber's face, the grain down the picture
	timber_sample(&floor->wood, wood, y + piece->along_shift, x + piece->across_shift, &height, color, &roughness);
	height += piece->lift - 0.0012f * (2.0f * across - 1.0f) * (2.0f * across - 1.0f);
	// (weathered gray, each piece its own way; silver where the rain
	// washes it most)
	luminance = color[0] * 0.3f + color[1] * 0.59f + color[2] * 0.11f;
	color[0] = mix_float(color[0], luminance * 1.03f, piece->gray) * piece->tone;
	color[1] = mix_float(color[1], luminance * 1.0f, piece->gray) * piece->tone;
	color[2] = mix_float(color[2], luminance * 0.96f, piece->gray) * piece->tone;
	// Its weathered skin: the soft wood gone, what is left rough as bark
	// in small: low ridges along the grain a finger wide, a crust of small
	// scales on them (their edges pale, curling), pits between; this, not
	// the grain's lines, is what the eye sees of an old board
	{
		float u = x / meters;
		float v = y / meters;
		uint32_t seed = floor->seed + (uint32_t)piece_index * 131u + column->seed;
		float ridges = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), (int)fmaxf(roundf(meters / 0.25f), 4.0f), 3, seed + 81u);
		float crust = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.016f), 16.0f), (int)fmaxf(roundf(meters / 0.026f), 16.0f), 4, seed + 82u);
		float scale_edges = powf(1.0f - fminf(fabsf(staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.01f), 16.0f), (int)fmaxf(roundf(meters / 0.016f), 16.0f),
			2, seed + 83u)) * 3.2f, 1.0f), 2.0f);
		float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.09f), 4.0f), 3, 0.55f, seed + 85u);
		float pits = smooth_step(0.38f, 0.6f, staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.004f), 16.0f), (int)fmaxf(roundf(meters / 0.007f), 16.0f), 2,
			seed + 84u));
		float skin = (1.0f + 0.28f * ridges) * (1.0f + 0.24f * crust) * (0.985f + 0.045f * scale_edges * smooth_step(-0.3f, 0.4f, crust)) * (1.0f - 0.15f * pits) * (1.0f + 0.1f * blotch);
		float washed = smooth_step(0.1f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.45f), 2.0f), 3, 0.55f, floor->seed + 63u));

		// (the floor's own dirt, over plank after plank: trodden darker in
		// blotches, washed silver in others)
		dirt = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), 4, 0.6f, floor->seed + 61u);
		for (int c = 0; c < 3; c++)
		{
			color[c] = mix_float(color[c], luminance * 1.15f, 0.2f * washed) * (1.0f + 0.16f * dirt) * skin;
		}
		// (browner here, grayer there)
		color[0] *= 1.0f + 0.05f * blotch;
		color[2] *= 1.0f - 0.07f * blotch;
		height += 0.0017f * ridges + 0.0007f * crust + 0.0004f * scale_edges - 0.0007f * pits;
		roughness = clamp_unit(roughness + 0.06f + 0.05f * crust);
	}
	// Nails: square forged heads, a low pyramid, a little askew, near the
	// piece's end; the wood dark round them
	for (int k = 0; k < column->piece_count; k++)
	{
		const plank_piece_t *other = &column->pieces[k];

		for (int side = 0; side < 2; side++)
		{
			int nails = (int)(side == 0 ? other->nails_before : other->nails_after);
			float along = wrap_difference(other->start, y, meters) - (side == 0 ? -1.0f : 1.0f) * (0.06f + 0.03f * hash_unit(k, 30 + side, column->seed));

			if (fabsf(along) > 0.09f)
			{
				continue;
			}
			for (int n = 0; n < nails; n++)
			{
				float place = nails == 1 ? 0.3f + 0.4f * hash_unit(k, 32 + side, column->seed) : (n == 0 ? 0.22f : 0.78f)
					+ (hash_unit(k * 2 + n, 34 + side, column->seed) - 0.5f) * 0.1f;
				float dx = x - (left + place * (right - left));
				float dy = along - (hash_unit(k * 2 + n, 36 + side, column->seed) - 0.5f) * 0.012f;
				float turn = (hash_unit(k * 2 + n, 38 + side, column->seed) - 0.5f) * 0.5f;
				float half = 0.011f + 0.003f * hash_unit(k * 2 + n, 40 + side, column->seed);
				float rx = dx * cosf(turn) + dy * sinf(turn);
				float ry = -dx * sinf(turn) + dy * cosf(turn);
				uint32_t nail_seed = column->seed + 100u + (uint32_t)(k * 4 + side * 2 + n);
				// (hammered on the anvil, no two sides alike: the square a
				// little out of true, its sides not straight)
				float out_of_true = 1.0f + 0.07f * cell_noise(atan2f(ry, rx) * 1.3f + 10.0f, 0.5f, 64, nail_seed)
					+ 0.03f * cell_noise(rx / 0.0025f + 20.0f, ry / 0.0025f + 20.0f, 256, nail_seed + 1u);
				float square = fmaxf(fabsf(rx), fabsf(ry)) / half * out_of_true;
				float head = 1.0f - smooth_step(0.92f, 1.0f, square);
				float round_from = sqrtf(dx * dx + dy * dy) / half;
				// (rust in the wood: close round it, and drawn out along the
				// grain, up and down the plank)
				float stain = fmaxf((1.0f - smooth_step(1.0f, 2.0f, round_from)) * 0.55f,
					0.45f * expf(-fabsf(dx) / (half * 0.7f)) * expf(-fabsf(dy) / (half * 3.5f)));
				// (its shadow on the wood, to the right and down; the wood
				// crushed in a ring round it)
				float shadow = (1.0f - smooth_step(1.0f, 1.45f, fmaxf(fabsf(rx - 0.0018f), fabsf(ry - 0.0018f)) / half)) * 0.55f;
				// Its four faces, each catching the light its own way (the
				// light from up the picture's left); the ridges between them
				// worn bright; its point hammered flat
				bool sideways = fabsf(rx) > fabsf(ry);
				float face_light = sideways ? (rx < 0.0f ? 1.08f : 0.78f) : (ry < 0.0f ? 1.20f : 0.68f);
				float ridge = (1.0f - smooth_step(0.0f, 0.09f, fabsf(fabsf(rx) - fabsf(ry)) / half)) * smooth_step(0.12f, 0.3f, square);
				float flat_top = 1.0f - smooth_step(0.1f, 0.2f, square);
				float rim = smooth_step(0.8f, 0.93f, square);
				// (hammer marks: shallow dents; pitting; rust in patches
				// over the black scale)
				float dents = cell_noise(rx / 0.004f + 30.0f, ry / 0.004f + 30.0f, 256, nail_seed + 2u);
				float pitting = cell_noise(rx / 0.0011f + 40.0f, ry / 0.0011f + 40.0f, 1024, nail_seed + 3u);
				float rusty = smooth_step(-0.2f, 0.4f, cell_noise(rx / 0.0035f + 50.0f, ry / 0.0035f + 50.0f, 256, nail_seed + 4u) + 0.5f * pitting + 0.4f * rim);
				float lit = mix_float(face_light, 1.15f, flat_top) * (1.0f + 0.12f * dents) * (1.0f + 0.2f * pitting) * (1.0f + 0.45f * ridge) * (1.0f - 0.3f * rim);
				float iron[3] = { mix_float(0.27f, 0.34f, rusty), mix_float(0.255f, 0.28f, rusty), mix_float(0.25f, 0.24f, rusty) };
				float rust_wood[3] = { 0.3f, 0.2f, 0.14f };

				if (fabsf(dx) > half * 4.0f)
				{
					continue;
				}
				for (int c = 0; c < 3; c++)
				{
					float under = mix_float(color[c], mix_float(color[c], rust_wood[c], 0.7f), stain) * (1.0f - shadow);

					color[c] = mix_float(under, iron[c] * lit, head);
				}
				height = mix_float(height - 0.001f * (1.0f - smooth_step(1.0f, 1.8f, round_from)),
					height + 0.0006f + 0.0038f * fmaxf(fminf(1.0f - square, 0.85f), 0.0f) + 0.00025f * dents + 0.00012f * pitting, head);
				roughness = mix_float(roughness, mix_float(0.55f, 0.85f, rusty), head);
			}
		}
	}
	// Its edges: worn round, dark with the dirt trodden into them; past
	// them the gap (or the joint), black earth deep in it
	inside = fminf(fminf(x - left - left_gap, right - right_gap - x), joint - 0.002f);
	worn = 1.0f - smooth_step(0.0f, 0.006f, inside);
	height -= 0.0028f * worn * worn;
	for (int c = 0; c < 3; c++)
	{
		color[c] *= 1.0f - 0.55f * expf(-fmaxf(inside, 0.0f) / (0.005f * (0.5f + smooth_step(-0.4f, 0.5f, dirt))));
	}
	solid = smooth_step(-0.0004f, 0.0004f, inside);
	{
		float earth = 0.6f + 0.5f * cell_noise(x / 0.004f, y / 0.004f, 4096, floor->seed + 51u);
		float gap_color[3] = { 0.235f * earth, 0.195f * earth, 0.150f * earth };

		for (int c = 0; c < 3; c++)
		{
			color[c] = mix_float(gap_color[c], color[c], solid);
		}
		height = mix_float(-0.008f + 0.0015f * earth, height, solid);
		roughness = mix_float(0.95f, roughness, solid);
	}
	*height_out = height;
	memcpy(color_out, color, sizeof(color));
	*roughness_out = clamp_unit(roughness);
}

static bool make_planks(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	plank_floor_t *floor = calloc(1, sizeof(plank_floor_t));

	if (floor == NULL)
	{
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	plank_lay(floor, settings, field->meters);
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				float height;
				float color[3];
				float roughness;

				plank_sample(floor, settings->color, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters, &height, color, &roughness);
				height_sum += height;
				roughness_sum += roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	free(floor);
	shade_hollows(field, (int)fminf(fmaxf(0.003f / pixel_meters, 2.0f), 6.0f), 0.003f, 0.45f);
	bake_light(field, settings->baked_light * 0.6f);
	sharpen_color(field, (int)fminf(fmaxf(0.008f / pixel_meters, 3.0f), 16.0f), 0.45f);
	sharpen_color(field, 1, 1.0f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Old timber: a beam's face left to the weather for a lifetime: gray, its
// soft wood washed out from between the hard, which stands up in fine
// ridges; the grain flowing round its knots, drying cracks along it, a
// sliver lifted here and there beside one (--splinters: how much; 0..1,
// 0.5); silver where the rain washes it, brown where it is sheltered,
// both drawn out along the grain

typedef struct
{
	float height;                      // meters
	float color[3];
	float roughness;
} old_timber_point_t;

static old_timber_point_t old_timber_sample(const timber_face_t *face, const float wood[3], float splinters, float x, float y)
{
	static const float even[3] = { 0.5f, 0.5f, 0.5f };
	float meters = face->meters;
	uint32_t seed = face->seed;
	float u = x / meters;
	float v = y / meters;
	old_timber_point_t point;
	float grain;
	float grain_v;
	float tone;
	float ridges;
	float fine_ridges;
	float hard;
	float cracks;
	float cracks_below;
	float crack_here;
	float crack;
	float steep;
	float from_crack;
	float lip;
	float hairs;
	float silver;
	float brown;
	float broad;
	float grit;

	timber_sample_grain(face, even, x, y, &point.height, point.color, &point.roughness, &grain);
	grain_v = grain / meters;
	tone = (point.color[0] * 0.3f + point.color[1] * 0.59f + point.color[2] * 0.11f) / 0.5f;
	// The hard wood's ridges, two sizes, running the way the grain does
	ridges = staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 1.1f), 2.0f), (int)fmaxf(roundf(meters / 0.017f), 8.0f), 2, seed + 101u);
	fine_ridges = staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.45f), 2.0f), (int)fmaxf(roundf(meters / 0.0065f), 16.0f), 2, seed + 102u);
	hard = smooth_step(-0.35f, 0.45f, 0.65f * ridges + 0.60f * fine_ridges);
	// The drying cracks: long, thin, closing and opening again
	cracks = staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.8f), 2.0f), (int)fmaxf(roundf(meters / 0.045f), 4.0f), 2, seed + 103u);
	cracks_below = staggered_noise(u, grain_v + 0.0016f / meters, (int)fmaxf(roundf(meters / 0.8f), 2.0f), (int)fmaxf(roundf(meters / 0.045f), 4.0f), 2, seed + 103u);
	crack_here = smooth_step(0.02f, 0.40f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.42f), 2.0f), (int)fmaxf(roundf(meters / 0.07f), 4.0f), 3, seed + 104u));
	// (how far from its line, in meters; where the noise lies flat there is
	// no line, only a blot)
	steep = (cracks_below - cracks) / 0.0016f;
	from_crack = fabsf(cracks) / fmaxf(fabsf(steep), 1.0f);
	crack_here *= smooth_step(9.0f, 22.0f, fabsf(steep));
	crack = crack_here * (1.0f - smooth_step(0.0004f, 0.0005f + 0.0016f * crack_here, from_crack));
	// (the wood beside one lifted, on the side the light finds)
	lip = crack_here * smooth_step(0.0016f, 0.0028f, from_crack) * (1.0f - smooth_step(0.0030f, 0.0085f, from_crack)) * ((steep > 0.0f) == (cracks > 0.0f) ? 1.0f : 0.25f);
	lip *= splinters * 2.0f * smooth_step(-0.2f, 0.4f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), (int)fmaxf(roundf(meters / 0.004f), 16.0f), 2, seed + 105u));
	hairs = smooth_step(0.25f, 0.60f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.07f), 8.0f), (int)fmaxf(roundf(meters / 0.0024f), 16.0f), 2, seed + 106u));
	silver = smooth_step(-0.10f, 0.50f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.75f), 2.0f), (int)fmaxf(roundf(meters / 0.10f), 4.0f), 3, seed + 107u));
	brown = smooth_step(0.00f, 0.55f, staggered_noise(u, grain_v, (int)fmaxf(roundf(meters / 0.60f), 2.0f), (int)fmaxf(roundf(meters / 0.075f), 4.0f), 3, seed + 108u));
	broad = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.8f), 2.0f), 2, 0.5f, seed + 109u);
	grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 110u);
	tone *= (0.82f + 0.28f * hard) * (1.0f + 0.13f * hairs) * (1.0f + 0.10f * silver - 0.08f * brown) * (1.0f + 0.05f * broad) * (1.0f + 0.07f * grit) * (1.0f + 0.30f * lip)
		* (1.0f - 0.80f * crack);
	// (nothing in old wood shines white)
	tone = tone > 1.25f ? 1.25f + 0.45f * (tone - 1.25f) : fmaxf(tone, 0.08f);
	{
		// (measured off a photograph: gray wood yellower as it darkens)
		static const float falls[3] = { 0.89f, 1.03f, 1.13f };
		static const float silvery[3] = { 0.965f, 1.010f, 1.050f };
		static const float browned[3] = { 1.085f, 0.970f, 0.840f };

		for (int k = 0; k < 3; k++)
		{
			point.color[k] = wood[k] * powf(tone, falls[k]) * mix_float(1.0f, silvery[k], silver * (0.4f + 0.6f * hard))
				* mix_float(1.0f, browned[k], clamp_unit(brown * (1.0f - 0.5f * silver) + 0.25f * (1.0f - hard)));
		}
	}
	point.height += 0.0022f * hard + 0.0008f * fine_ridges + 0.0003f * hairs + 0.0010f * lip + 0.0001f * grit - 0.0045f * crack;
	point.roughness = clamp_unit(point.roughness + 0.08f - 0.05f * silver * hard);
	return point;
}

static bool make_old_timber(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float splinters = settings->splinters >= 0.0f ? settings->splinters : 0.5f;
	texture_settings_t own = *settings;
	timber_face_t *face = calloc(1, sizeof(timber_face_t));

	if (face == NULL)
	{
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	// (another tree than the timber's)
	own.seed += 40u;
	timber_lay(face, &own, field->meters, 0.6f, 1.6f, 0.0f, 0.70f, 0.48f, 0.0f);
	face->torn = 0.0f;
	face->ragged = 0.25f;
	face->knot_strength = 0.60f;
	face->knot_swirl = 0.95f;
	face->worm_holes = 0.06f;
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				old_timber_point_t point = old_timber_sample(face, settings->color, splinters, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters);

				height_sum += point.height;
				roughness_sum += point.roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += point.color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	free(face);
	shade_hollows(field, (int)fminf(fmaxf(0.003f / pixel_meters, 2.0f), 6.0f), 0.003f, 0.45f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, 1, 0.7f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Weatherboards: old boards laid across the picture, each one's lower edge
// over the top of the one under it (a waney edge: wandering, chipped), its
// face leaning out to that edge, its top in the shade of the one over it.
// Each board is old timber, its own piece of it. Hand made nails in
// rows up the studs, rust run down from them; lichen rosettes and crust
// along the lower edges where the water stays; dark mold in streaks.
// x along the boards and y down the picture, both in meters.

#define WEATHERBOARD_NAILS 8
#define WEATHERBOARD_LICHENS 96

typedef struct
{
	float x;                           // meters
	float y;                           // down from the board's own top line (meters)
	float radius;                      // its head's (meters)
	float streak;                      // how far the rust ran down (meters)
} weatherboard_nail_t;

typedef struct
{
	float x;                           // meters
	float y;                           // down from the board's own top line (meters)
	float radius;                      // meters
	float lobes;                       // how many lobes round it
	float turn;                        // radians
	float yellow;                      // 0 gray green .. 1 yellow green
} weatherboard_lichen_t;

typedef struct
{
	uint32_t seed;
	float tone;                        // lighter or darker than the others
	float gray;                        // how weathered to gray (0 .. 1)
	float warm;                        // redder or yellower than the others (-1 .. 1)
	float along_shift;                 // where in the timber it is cut from (meters)
	float across_shift;
	float waviness;                    // its lower edge's (about 1)
	int nail_count;
	weatherboard_nail_t nails[WEATHERBOARD_NAILS];
	int lichen_count;
	weatherboard_lichen_t lichens[WEATHERBOARD_LICHENS];
} weatherboard_board_t;

typedef struct
{
	int count;                         // boards down the picture
	float board_height;                // what shows of each (meters)
	float meters;
	float lichen;                      // how much lichen (0 .. 1)
	uint32_t seed;
	weatherboard_board_t *boards;
	timber_face_t wood;
} weatherboard_wall_t;

// Where board number's lower edge is at x (meters down the picture; number
// any whole number: board number + count is board number a picture lower)
static float weatherboard_edge(const weatherboard_wall_t *wall, int number, float x)
{
	const weatherboard_board_t *board = &wall->boards[wrap_index(number, wall->count)];
	float u = x / wall->meters;
	int long_period = (int)fmaxf(roundf(wall->meters / 0.4f), 2.0f);
	int short_period = (int)fmaxf(roundf(wall->meters / 0.09f), 4.0f);
	int chip_period = (int)fmaxf(roundf(wall->meters / 0.014f), 8.0f);
	float scale = fminf(wall->board_height / 0.2f, 1.0f) * board->waviness;
	float chips = cell_noise(u * (float)chip_period, 0.43f, chip_period, board->seed + 3u);

	// (chips: bites out of the edge, never bits added to it)
	return (float)(number + 1) * wall->board_height + scale * (0.016f * cell_noise(u * (float)long_period, 0.37f, long_period, board->seed + 1u)
		+ 0.0035f * cell_noise(u * (float)short_period, 0.61f, short_period, board->seed + 2u) - 0.0010f * smooth_step(0.25f, 0.7f, chips));
}

// The boards: each one's wood, its knots, checks, nails and lichens
static bool weatherboard_lay(weatherboard_wall_t *wall, const texture_settings_t *settings, float meters)
{
	int stud_count = (int)fmaxf(roundf(meters / 0.9f), 1.0f);
	int patch_period = (int)fmaxf(roundf(meters / 0.25f), 2.0f);

	wall->meters = meters;
	wall->seed = settings->seed;
	wall->lichen = settings->moss >= 0.0f ? settings->moss : 0.4f;
	wall->count = (int)fmaxf(roundf(meters / (settings->board_meters > 0.0f ? settings->board_meters : 0.2f)), 1.0f);
	wall->board_height = meters / (float)wall->count;
	wall->boards = calloc((size_t)wall->count, sizeof(weatherboard_board_t));
	if (wall->boards == NULL)
	{
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	for (int b = 0; b < wall->count; b++)
	{
		weatherboard_board_t *board = &wall->boards[b];
		uint32_t seed = hash_u32(settings->seed * 7919u + (uint32_t)b * 104729u + 17u);

		board->seed = seed;
		board->tone = 0.90f + 0.20f * hash_unit(0, 0, seed);
		board->gray = 0.15f + 0.5f * hash_unit(1, 0, seed);
		board->warm = hash_unit(2, 0, seed) * 2.0f - 1.0f;
		board->along_shift = hash_unit(3, 0, seed) * meters;
		board->across_shift = hash_unit(4, 0, seed) * meters;
		board->waviness = 0.55f + 0.75f * hash_unit(8, 0, seed);
		// Nails: one at each stud (the studs a little off plumb from board
		// to board: driven by eye), a few lost or sunk out of sight
		for (int s = 0; s < stud_count && board->nail_count < WEATHERBOARD_NAILS; s++)
		{
			weatherboard_nail_t *nail;

			if (hash_unit(s, 30 + b, settings->seed + 77u) < 0.3f)
			{
				continue;
			}
			nail = &board->nails[board->nail_count++];
			nail->x = ((float)s + 0.31f) / (float)stud_count * meters + (hash_unit(s, 31, seed) - 0.5f) * 0.03f;
			nail->y = wall->board_height * (0.3f + 0.3f * hash_unit(s, 32, seed));
			nail->radius = 0.007f + 0.0025f * hash_unit(s, 33, seed);
			nail->streak = 0.05f + 0.07f * hash_unit(s, 34, seed);
		}
		// Lichen rosettes: along the lower edge, in colonies (many where a
		// patch of them has taken, none between)
		{
			int tries = (int)(meters * 170.0f * wall->lichen);

			for (int k = 0; k < tries && board->lichen_count < WEATHERBOARD_LICHENS; k++)
			{
				float x = hash_unit(k, 40, seed) * meters;
				float patch = cell_noise(x / meters * (float)patch_period, 0.5f, patch_period, seed + 41u)
					+ 0.5f * cell_noise(x / meters * (float)(patch_period * 3), 0.2f, patch_period * 3, seed + 42u);
				float size = powf(hash_unit(k, 43, seed), 2.2f);
				weatherboard_lichen_t *lichen;

				if (hash_unit(k, 44, seed) > smooth_step(0.05f, 0.55f, patch + (wall->lichen - 0.4f)))
				{
					continue;
				}
				lichen = &board->lichens[board->lichen_count++];
				lichen->x = x;
				lichen->radius = 0.004f + 0.013f * size;
				// (the big ones sit on the edge itself, the small ones
				// scattered a little way up from it)
				lichen->y = weatherboard_edge(wall, b, x) - (float)b * wall->board_height - lichen->radius * 0.9f
					- 0.03f * powf(hash_unit(k, 45, seed), 3.0f) * (1.0f - size);
				lichen->lobes = 6.0f + floorf(hash_unit(k, 46, seed) * 4.0f);
				lichen->turn = hash_unit(k, 47, seed) * 2.0f * PI_F;
				lichen->yellow = 0.6f * powf(hash_unit(k, 48, seed), 2.0f);
			}
		}
	}
	return true;
}

// The wall at a point: its height (meters), color and roughness
static void weatherboard_sample(const weatherboard_wall_t *wall, const float wood[3], float x, float y, float *height_out, float color_out[3],
	float *roughness_out)
{
	float meters = wall->meters;
	float board_height = wall->board_height;
	float u = x / meters;
	float v = y / meters;
	int number = (int)floorf(y / board_height) - 1;
	const weatherboard_board_t *board;
	float bottom = weatherboard_edge(wall, number, x);
	float top;
	float down;
	float up;
	float local;
	float across;
	float streak;
	float fiber;
	float height;
	float color[3];
	float roughness;

	// Which board: the first whose lower edge is under the point
	while (y > bottom)
	{
		number++;
		bottom = weatherboard_edge(wall, number, x);
	}
	top = weatherboard_edge(wall, number - 1, x);
	board = &wall->boards[wrap_index(number, wall->count)];
	down = y - top;
	up = bottom - y;
	local = y - (float)number * board_height;
	across = local - board_height * 0.5f;
	{
		// Its wood: old timber
		old_timber_point_t point = old_timber_sample(&wall->wood, wood, 0.6f, x + board->along_shift, local + board->across_shift);
		int cup_period = (int)fmaxf(roundf(meters / 0.4f), 2.0f);
		float cup = cell_noise(u * (float)cup_period, across / 0.08f + 20.0f, cup_period, board->seed + 25u);
		float weather = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.22f), 2.0f), 3, 0.55f, board->seed + 24u);
		float tone = board->tone * (0.88f + 0.20f * smooth_step(0.0f, board_height * 0.6f, down)) * (1.0f + 0.10f * weather) * (1.0f + 0.22f * expf(-up / 0.0030f));
		float luminance;

		fiber = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.025f), 8.0f), (int)fmaxf(roundf(meters / 0.0014f), 16.0f), 2, board->seed + 21u);
		streak = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), (int)fmaxf(roundf(meters / 0.009f), 8.0f), 3, board->seed + 22u);
		// The face leaning out to the lower edge, that edge worn round
		height = point.height + 0.014f * local / board_height + 0.0014f * cup;
		if (up < 0.0045f)
		{
			float in = 1.0f - up / 0.0045f;

			height -= 0.004f * (1.0f - sqrtf(fmaxf(1.0f - in * in, 0.0f)));
		}
		luminance = point.color[0] * 0.3f + point.color[1] * 0.59f + point.color[2] * 0.11f;
		color[0] = mix_float(point.color[0] * (1.0f + 0.05f * board->warm), luminance * 1.12f, 0.45f * board->gray) * tone;
		color[1] = mix_float(point.color[1], luminance * 0.99f, 0.45f * board->gray) * tone;
		color[2] = mix_float(point.color[2] * (1.0f - 0.06f * board->warm), luminance * 0.86f, 0.45f * board->gray) * tone;
		roughness = clamp_unit(point.roughness);
		// Mold: black, where the damp runs down the wall (over board
		// after board), blotchy, soaked along the fibers
		{
			float runs = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), (int)fmaxf(roundf(meters / 0.8f), 1.0f), 3, wall->seed + 61u);
			float blots = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.035f), 8.0f), 3, 0.6f, wall->seed + 63u);
			float mold = smooth_step(0.3f, 0.52f, runs + 0.12f * blots) * smooth_step(-0.25f, 0.3f, blots + 0.5f * fiber);

			color[0] = mix_float(color[0], color[0] * 0.30f, 0.85f * mold);
			color[1] = mix_float(color[1], color[1] * 0.33f, 0.85f * mold);
			color[2] = mix_float(color[2], color[2] * 0.36f, 0.85f * mold);
			roughness = mix_float(roughness, 0.93f, mold);
		}
		// Nails: the head a little dome, hammered, sunk in the wood it
		// crushed; rust in the wood round it and run down from it (along
		// the furrows more than over the ridges)
		for (int k = 0; k < board->nail_count; k++)
		{
			const weatherboard_nail_t *nail = &board->nails[k];
			float dx = wrap_difference(nail->x, x, meters);
			float dy = local - nail->y;
			float from = sqrtf(dx * dx + dy * dy);
			float head;
			float halo;
			float run = 0.0f;

			if (fabsf(dx) > 0.03f || dy < -0.03f || dy > nail->streak)
			{
				continue;
			}
			head = 1.0f - smooth_step(nail->radius - 0.0006f, nail->radius, from);
			halo = (1.0f - smooth_step(nail->radius, nail->radius * 2.4f, from)) * 0.7f;
			if (dy > 0.0f)
			{
				float part = dy / nail->streak;
				float width = nail->radius * (0.9f + 0.5f * part);

				run = powf(1.0f - part, 1.4f) * (1.0f - smooth_step(0.35f * width, width, fabsf(dx + 0.002f * streak * part)))
					* clamp_unit(0.90f + 0.3f * fiber);
			}
			{
				float rust = clamp_unit(fmaxf(halo, run));
				float rust_color[3] = { 0.36f, 0.20f, 0.11f };
				float mottle = 0.4f + 0.4f * cell_noise(dx / 0.0012f + 40.0f, dy / 0.0012f + 40.0f, 256, board->seed + 70u + (uint32_t)k);
				float head_color[3] = { mix_float(0.19f, 0.40f, mottle), mix_float(0.13f, 0.21f, mottle), mix_float(0.11f, 0.11f, mottle) };
				float dome = sqrtf(fmaxf(1.0f - (from / nail->radius) * (from / nail->radius), 0.0f));

				for (int c = 0; c < 3; c++)
				{
					color[c] = mix_float(color[c], mix_float(color[c], rust_color[c], 0.8f), rust);
					color[c] = mix_float(color[c], head_color[c] * (0.6f + 0.7f * dome_light(dx / nail->radius, dy / nail->radius)), head);
				}
				height -= 0.0012f * (1.0f - smooth_step(nail->radius * 0.8f, nail->radius * 3.0f, from));
				height += head * (0.0006f + 0.0009f * dome + 0.00015f * mottle);
				roughness = mix_float(roughness, 0.78f, head);
			}
		}
		// Lichen along the lower edge: a crust of small pale dots first,
		// then the rosettes, each of lobes round its middle, a second ring
		// of them inside, their rims lifted and paler
		if (wall->lichen > 0.0f && up < 0.07f)
		{
			float edge_near = 1.0f - smooth_step(0.004f, 0.03f + 0.03f * wall->lichen, up);
			float colonies = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 2.0f), 3, 0.55f, board->seed + 81u);
			float dots = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), 2, 0.6f, board->seed + 83u);
			float crust = smooth_step(0.25f, 0.45f, dots + 0.9f * colonies + 1.1f * edge_near - 1.2f + 0.5f * wall->lichen);
			float crust_color[3] = { 0.43f, 0.405f, 0.27f };

			for (int c = 0; c < 3; c++)
			{
				color[c] = mix_float(color[c], crust_color[c] * (0.85f + 0.2f * dots), 0.8f * crust);
			}
			height += 0.00025f * crust;
			roughness = mix_float(roughness, 0.95f, crust);
			for (int k = 0; k < board->lichen_count; k++)
			{
				const weatherboard_lichen_t *lichen = &board->lichens[k];
				float dy = local - lichen->y;
				float dx;
				float from;
				float angle;
				float petal;
				float inner_petal;
				float outline;
				float inner;
				float cover;
				float part;
				float shade;
				float lichen_color[3];

				if (fabsf(dy) > lichen->radius)
				{
					continue;
				}
				dx = wrap_difference(lichen->x, x, meters);
				if (fabsf(dx) > lichen->radius)
				{
					continue;
				}
				from = sqrtf(dx * dx + dy * dy);
				angle = atan2f(dy, dx) + lichen->turn;
				// (a lobe: wide and round at its end, a notch between it
				// and the next; uneven, no two alike)
				petal = fabsf(cosf(lichen->lobes * 0.5f * angle + 0.6f * sinf(2.0f * angle + lichen->turn)));
				inner_petal = fabsf(cosf(lichen->lobes * 0.5f * angle + 1.3f + 0.5f * sinf(3.0f * angle)));
				outline = lichen->radius * (0.46f + 0.54f * powf(petal, 0.60f)) * (0.9f + 0.1f * sinf(3.0f * angle + lichen->turn * 3.0f));
				inner = outline * (0.42f + 0.16f * powf(inner_petal, 0.5f));
				cover = 1.0f - smooth_step(outline - 0.0007f, outline, from);
				if (cover <= 0.0f)
				{
					continue;
				}
				part = from / fmaxf(outline, 1e-6f);
				// (dark in the notches between lobes and under the inner
				// ring's rim, pale on the rims, darker and browner at its
				// old middle)
				shade = (0.72f + 0.28f * smooth_step(0.0f, 0.3f, petal + (1.0f - part) * 0.6f))
					* (1.0f - 0.35f * expf(-powf((from - inner) / 0.0006f, 2.0f)) * (from > inner ? 1.0f : 0.0f))
					* (0.8f + 0.25f * smooth_step(0.55f, 0.95f, part))
					* (0.78f + 0.22f * smooth_step(0.05f, 0.3f, part)) * (0.92f + 0.12f * dots);
				lichen_color[0] = mix_float(0.50f, 0.51f, lichen->yellow) * shade;
				lichen_color[1] = mix_float(0.475f, 0.475f, lichen->yellow) * shade;
				lichen_color[2] = mix_float(0.34f, 0.25f, lichen->yellow) * shade;
				for (int c = 0; c < 3; c++)
				{
					color[c] = mix_float(color[c], lichen_color[c], cover);
				}
				height += cover * (0.0004f + 0.0005f * smooth_step(0.6f, 0.95f, part) + 0.0003f * (from < inner ? 1.0f : 0.0f));
				roughness = mix_float(roughness, 0.96f, cover);
			}
		}
		// The shade of the board above on this one's top
		{
			float shade = (1.0f - 0.92f * expf(-down * down / (0.0095f * 0.0095f))) * (1.0f - 0.50f * expf(-down / 0.028f));

			for (int c = 0; c < 3; c++)
			{
				color[c] *= shade;
			}
		}
	}
	*height_out = height;
	memcpy(color_out, color, sizeof(color));
	*roughness_out = clamp_unit(roughness);
}

static bool make_weatherboard(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	texture_settings_t own = *settings;
	weatherboard_wall_t wall;

	memset(&wall, 0, sizeof(wall));
	// (its own timber: knottier than a beam's, more cracked)
	own.seed += 80u;
	timber_lay(&wall.wood, &own, field->meters, 3.0f, 3.0f, 0.0f, 0.90f, 0.55f, 0.0f);
	wall.wood.torn = 0.0f;
	wall.wood.ragged = 0.3f;
	wall.wood.knot_strength = 0.42f;
	wall.wood.worm_holes = 0.05f;
	for (int i = 0; i < wall.wood.knot_count; i++)
	{
		wall.wood.knots[i].radius *= 0.86f;
	}
	for (int i = 0; i < wall.wood.check_count; i++)
	{
		wall.wood.checks[i].width *= 0.60f;
		wall.wood.checks[i].bend *= 0.45f;
		wall.wood.checks[i].half_length *= 0.70f;
	}
	if (!weatherboard_lay(&wall, settings, field->meters))
	{
		return false;
	}
	// (each pixel the average of four points in it: the furrows, the
	// checks and the boards' edges are finer than a pixel)
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				float height;
				float color[3];
				float roughness;

				weatherboard_sample(&wall, settings->color, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters, &height, color, &roughness);
				height_sum += height;
				roughness_sum += roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	free(wall.boards);
	shade_hollows(field, (int)fminf(fmaxf(0.004f / pixel_meters, 2.0f), 8.0f), 0.004f, 0.5f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, 1, 0.8f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Bark. The picture wraps round a trunk: across it round the trunk (u), down
// it along the trunk (v), tiling both ways.

typedef struct
{
	float height;                      // meters
	float color[3];
	float roughness;
} bark_point_t;

// A torn line's jags along it, -1..1: straight between points a step
// apart, those at random, and again finer, half and a quarter as far (at:
// in steps; line: which line's)
static float torn_line(float at, int line, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 0.55f;

	for (int octave = 0; octave < 4; octave++)
	{
		float cell = floorf(at);
		float within = at - cell;

		sum += amplitude * (mix_float(hash_unit((int)cell, line, seed + (uint32_t)octave), hash_unit((int)cell + 1, line, seed + (uint32_t)octave), within) * 2.0f - 1.0f);
		at = at * 2.3f + 11.7f;
		amplitude *= 0.55f;
	}
	return sum;
}

// A bald cypress's bark's strips, at a point: how far inside its outline
// (meters, below 0 outside), across it and up it, and its own numbers
typedef struct
{
	float inside;
	float across;                  // -1 its left edge .. 1 its right one
	float along;                   // -1 its upper end .. 1 its lower one
	float layer;                   // which lies over which (the higher)
	float height;
	float free;                    // 0 where it grows out of what is under it (its upper end) .. 1 standing off it
	float id;                      // 0..1, its own
} bark_strip_t;

// The strip of a cell of the grid (ix, iy: its number, not yet wrapped;
// across and down cells of them), at (u, v): long and narrow, its edges
// torn, each its own way; its ends torn into points, its fibers broken off
// each at its own length; its lower end, and one of its sides, off the
// trunk. thick: how high the topmost stand (meters)
static bark_strip_t cypress_strip(float u, float v, int ix, int iy, int across, int down, float meters, float thick, uint32_t seed)
{
	int gx = wrap_index(ix, across);
	int gy = wrap_index(iy, down);
	int line = gy * across + gx;
	float cell_wide = meters / (float)across;
	float cell_high = meters / (float)down;
	// (every column at its own height)
	float cx = ((float)ix + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.9f) * cell_wide;
	float cy = ((float)iy + hash_unit(gx, 77, seed + 20u) + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.6f) * cell_high;
	float wide = hash_unit(gx, gy, seed + 2u);
	float half_wide = cell_wide * (0.4f + 0.85f * wide * wide);
	float half_high = cell_high * (0.45f + 0.75f * hash_unit(gx, gy, seed + 3u));
	float lean = (hash_unit(gx, gy, seed + 4u) - 0.5f) * 0.26f;
	float px = u * meters - cx;
	float py = v * meters - cy;
	bark_strip_t strip = { .inside = -1.0f, .layer = hash_unit(gx, gy, seed + 7u) };
	float along = py / half_high;
	float x = px + py * lean;
	float left;
	float right;
	float to_end;

	if (fabsf(py) > half_high * 1.35f || fabsf(x) > half_wide * 1.8f)
	{
		return strip;
	}
	// (each side narrows to the ends on its own: a slanted, uneven point)
	{
		float narrow = powf(clamp_unit(fabsf(along)), 2.5f + (along > 0.0f ? 9.0f : 4.0f) * hash_unit(gx, gy, seed + (along > 0.0f ? 5u : 6u)));
		float slant = hash_unit(gx, gy, seed + (along > 0.0f ? 11u : 12u));
		float step = 0.55f * cell_wide + 0.004f;

		left = half_wide * (1.0f - 1.5f * slant * narrow + 0.36f * torn_line(py / step * 0.4f, line * 2, seed + 30u));
		right = half_wide * (1.0f - 1.5f * (1.0f - slant) * narrow + 0.36f * torn_line(py / step * 0.4f, line * 2 + 1, seed + 30u));
		to_end = half_high * (1.0f + 0.3f * torn_line(x / (0.22f * cell_wide), line, seed + 40u)) - fabsf(py);
	}
	strip.inside = fminf(fminf(x + left, right - x), to_end);
	strip.across = clamp_unit((x + left) / fmaxf(left + right, 0.001f)) * 2.0f - 1.0f;
	strip.along = along;
	strip.id = hash_unit(gx, gy, seed + 8u);
	strip.free = smooth_step(-1.0f, -0.35f, along);
	{
		float lift = smooth_step(0.2f, 1.0f, along) * hash_unit(gx, gy, seed + 9u);
		float side = clamp_unit(0.5f + 0.5f * strip.across * (hash_unit(gx, gy, seed + 10u) < 0.5f ? -1.0f : 1.0f));

		strip.height = thick * (0.7f * strip.layer * (0.35f + 0.65f * strip.free) + 0.35f * lift * lift + 0.2f * side * side);
	}
	return strip;
}

// The topmost strip of a grid of them at (u, v); shadow: how much what
// stands over it near by keeps the light off it (0..1)
static bark_strip_t cypress_top_strip(float u, float v, int across, int down, float meters, float thick, uint32_t seed, float *shadow)
{
	int ix = (int)floorf(u * (float)across);
	int iy = (int)floorf(v * (float)down);
	bark_strip_t near_ones[35];
	bark_strip_t top = { .inside = -1.0f, .layer = -1.0f };

	for (int n = 0; n < 35; n++)
	{
		near_ones[n] = cypress_strip(u, v, ix + n % 7 - 3, iy + n / 7 - 2, across, down, meters, thick, seed);
		if (near_ones[n].inside > 0.0f && near_ones[n].layer > top.layer)
		{
			top = near_ones[n];
		}
	}
	*shadow = 0.0f;
	for (int n = 0; n < 35; n++)
	{
		float over = (near_ones[n].height - top.height) * near_ones[n].free;

		if (near_ones[n].layer > top.layer && over > 0.0f && near_ones[n].inside <= 0.0f)
		{
			float share = clamp_unit(1.0f + near_ones[n].inside / (0.0004f + 0.75f * over));

			*shadow = fmaxf(*shadow, share * share * clamp_unit(over / (0.75f * thick)));
		}
	}
	return top;
}

// A bald cypress's bark, and its kin's (Taxodium distichum; after
// photographs of one): thin strips up the trunk, a finger or two wide, a
// hand or a forearm long, lying over one another many deep as shingles do;
// their edges and ends torn, coming off; between them, narrow, the torn
// edges of the sheets under them, ocher and red brown, dark; their faces
// weathered gray, mauve here, olive there, flaking in thin sheets, finely
// fibrous and pitted, a few pale and smooth; the inner bark salmon red
// where a piece came off not long ago; a little moss in the grooves
// (lichen_amount: how much)
static bark_point_t cypress_bark_sample(float meters, uint32_t seed, float lichen_amount, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float bend = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.5f), 2.0f), 2, 0.35f, seed + 1u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 6u);
	float blotch = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.09f), 3.0f), (int)fmaxf(roundf(meters / 0.25f), 2.0f), 4, seed + 7u);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0025f), 16.0f), 2, 0.6f, seed + 8u);
	float pits = smooth_step(0.2f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0034f), 16.0f), 2, 0.6f, seed + 9u));
	float warp_u = u + 0.035f * bend / meters;
	// (what runs along the fibers wanders a little with the faces' relief)
	float fiber_u = warp_u + (0.0045f * mottle + 0.006f * blotch) / meters;
	float fibers = staggered_noise(fiber_u, v, (int)fmaxf(roundf(meters / 0.0042f), 16.0f), (int)fmaxf(roundf(meters / 0.035f), 8.0f), 3, seed + 4u);
	float strip_shadow;
	float splinter_shadow = 0.0f;
	bark_strip_t top = cypress_top_strip(warp_u, v, (int)fmaxf(roundf(meters / 0.024f), 8.0f), (int)fmaxf(roundf(meters / 0.21f), 2.0f), meters, 0.010f, seed + 100u, &strip_shadow);
	// Its edge: the strip's thickness, torn: wide on one side, next to
	// nothing on the other, not all along
	float own = top.id * 97.0f - floorf(top.id * 97.0f);
	float other = top.id * 991.0f - floorf(top.id * 991.0f);
	float side = top.across * (own < 0.5f ? -1.0f : 1.0f);
	float edge_wide = 0.0004f + 0.015f * smooth_step(-0.1f, 0.6f, side) * clamp_unit(0.32f + 1.3f * blotch + 0.9f * (other - 0.5f) + 0.5f * mottle);
	float on_face = top.layer < 0.0f ? 0.0f : smooth_step(edge_wide * 0.55f, edge_wide * 0.55f + 0.0009f, top.inside + 0.0012f * fibers);
	float height;
	float color[3];
	const float gray[3] = { 0.565f, 0.53f, 0.49f };
	const float mauve[3] = { 0.545f, 0.49f, 0.475f };
	const float olive[3] = { 0.52f, 0.505f, 0.41f };
	const float tan[3] = { 0.54f, 0.465f, 0.39f };
	const float pale[3] = { 0.72f, 0.665f, 0.625f };
	const float salmon[3] = { 0.62f, 0.385f, 0.31f };
	const float ocher[3] = { 0.60f, 0.44f, 0.295f };
	const float red_brown[3] = { 0.46f, 0.235f, 0.145f };
	const float deep[3] = { 0.13f, 0.085f, 0.065f };
	const float moss[3] = { 0.44f, 0.45f, 0.21f };

	// Under and between the strips, and along their thick edges: splinters,
	// a few millimeters wide, the sheets' torn edges
	{
		bark_strip_t splinter = cypress_top_strip(fiber_u, v, (int)fmaxf(roundf(meters / 0.0048f), 24.0f), (int)fmaxf(roundf(meters / 0.075f), 6.0f), meters, 0.0040f, seed + 200u,
			&splinter_shadow);
		float fresh = hash_unit((int)(splinter.id * 9973.0f), 7, seed + 60u);
		float weathered = hash_unit((int)(splinter.id * 9973.0f), 8, seed + 61u) + 0.5f * blotch;

		height = splinter.layer < 0.0f ? -0.002f : splinter.height;
		for (int k = 0; k < 3; k++)
		{
			float wood = mix_float(red_brown[k], ocher[k], fresh * fresh);

			wood = mix_float(wood, tan[k], smooth_step(0.5f, 0.85f, weathered) * 0.75f);
			wood *= (0.6f + 0.65f * fresh) * (1.0f + 0.35f * fibers) * (1.0f + 0.15f * grit);
			color[k] = splinter.layer < 0.0f ? deep[k] : wood * (1.0f - 0.88f * splinter_shadow);
			// (deep down between the strips little light)
			color[k] *= top.layer < 0.0f ? 0.8f : 1.0f;
		}
		height += top.layer < 0.0f ? -0.003f : top.height - 0.0035f;
	}
	if (on_face > 0.0f)
	{
		// Its face: flaking, thin sheets come off in long torn pieces, each
		// its own tone and height, their lower ends' edges standing out
		float flake_shadow;
		bark_strip_t flake = cypress_top_strip(fiber_u, v, (int)fmaxf(roundf(meters / 0.013f), 16.0f), (int)fmaxf(roundf(meters / 0.05f), 8.0f), meters, 0.0022f,
			seed + 300u, &flake_shadow);
		float flaked = flake.layer < 0.0f ? 0.0f : flake.layer;
		float flake_tone = hash_unit((int)(flake.id * 7919.0f), 3, seed + 62u);
		// (its rim, where the flake is thin: paler)
		float rim = flake.layer < 0.0f ? 0.0f : (1.0f - smooth_step(0.0f, 0.0011f, flake.inside)) * flake.free;
		// Which gray, how weathered; the freshly bared ones red, fading
		float mauver = clamp_unit(0.4f + 0.9f * (other - 0.5f) + 0.8f * mottle + 0.4f * (flake_tone - 0.5f));
		float oliver = smooth_step(-0.05f, 0.5f, blotch + 0.4f * (own - 0.5f) + 0.35f * mottle);
		float browner = smooth_step(0.1f, 0.6f, 0.45f * (flake_tone - 0.3f) - 0.9f * blotch + 0.5f * mottle);
		float paler = smooth_step(0.86f, 0.93f, own) * smooth_step(-0.25f, 0.2f, blotch + 0.6f * mottle + 0.1f);
		float bared = smooth_step(0.0f, 0.08f, (other > 0.92f ? 0.32f : 0.06f) - flaked + 0.25f * blotch + 0.12f * mottle) * smooth_step(0.0f, 0.25f, blotch + 0.35f * (other - 0.3f));
		float tone = (0.84f + 0.28f * hash_unit((int)(top.id * 7919.0f), 3, seed + 61u)) * (0.88f + 0.22f * flake_tone);
		float smoother = fmaxf(paler, bared);
		// (long thin cracks between the fibers)
		float split = (1.0f - smooth_step(0.0f, 0.07f, fabsf(staggered_noise(fiber_u, v, (int)fmaxf(roundf(meters / 0.013f), 16.0f), (int)fmaxf(roundf(meters / 0.09f), 4.0f), 2, seed + 64u))))
			* smooth_step(-0.1f, 0.2f, mottle + 0.3f * (own - 0.5f)) * (1.0f - 0.8f * smoother);

		for (int k = 0; k < 3; k++)
		{
			float face = mix_float(mix_float(gray[k], mauve[k], mauver), olive[k], oliver * 0.7f);

			face = mix_float(face, tan[k], browner * 0.5f) * tone;
			face *= (1.0f + 0.3f * fibers) * (1.0f + 0.38f * mottle) * (1.0f + 0.2f * grit) * (1.0f - 0.32f * pits) * (1.0f + 0.16f * rim);
			face = mix_float(face, mix_float(pale[k], salmon[k], bared) * (0.94f + 0.12f * flake_tone) * (1.0f + 0.16f * fibers + 0.2f * mottle) * (1.0f - 0.2f * pits), smoother * 0.9f);
			face *= (1.0f - 0.5f * split) * (1.0f - 0.6f * flake_shadow * (1.0f - 0.5f * paler));
			color[k] = mix_float(color[k], face, on_face);
		}
		height = mix_float(height, top.height + (flake.layer < 0.0f ? 0.0f : flake.height) + 0.0007f * fibers + 0.0009f * mottle - 0.0004f * pits - 0.0007f * split, on_face);
	}
	{
		// (moss: small tufts, in the grooves and by the edges, in patches)
		float tufts = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), 3, 0.65f, seed + 70u);
		float where = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 2.0f), 4, 0.6f, seed + 71u);
		float grown = smooth_step(0.15f, 0.45f, where + 0.8f * tufts - 0.35f + 0.35f * fmaxf(strip_shadow, 1.0f - on_face)) * clamp_unit(lichen_amount * 2.0f);

		for (int k = 0; k < 3; k++)
		{
			point.color[k] = mix_float(color[k], red_brown[k] * 0.5f, 0.3f * strip_shadow) * (1.0f - 0.78f * strip_shadow);
			point.color[k] = mix_float(point.color[k], moss[k] * (0.8f + 0.6f * tufts), grown * 0.6f);
		}
		point.height = height + 0.0012f * grown * (0.5f + tufts);
	}
	point.roughness = clamp_unit(0.86f + 0.06f * strip_shadow + 0.02f * mottle);
	return point;
}

// ---------------------------------------------------------------------------
// Plaster on a house's walls (2.6 m): lime laid by hand and limewashed in
// a color, each of the colors a wall of its own, not one wall tinted: its
// own cracks, stains, trowel marks, what fell off it. After photographs
// (white, salmon, pink); the other colors the houses' tints (house_textures.c)

#define PLASTER_CRACK_POINTS 64

typedef struct
{
	const char *kind;
	float color[3];                    // on the whole (sRGB)
	float mottle;                      // how unevenly the wash took (a share of its lightness)
	float hue_drift[3];                // what the wash leans to where it is thin (added at its thinnest)
	float grain;                       // the sand in it (meters of relief)
	float brushed;                     // the brush's faint marks along the wall (meters of relief)
	float skins;                       // thin skins of the coat ending in torn edges, along the wall more than up it (meters of relief)
	float trowel;                      // the trowel's sweeps, laid over each other (meters of relief; 0: rubbed smooth)
	int cracks;                        // how many run over the picture
	float crack_length;                // meters
	float crack_turn;                  // radians: how sharply they turn at each kink
	float crack_strength;              // how dark and open
	int stains;                        // damp's gray blotches
	float stain_color[3];              // (what they multiply the wall by)
	int streaks;                       // rain's runs down the wall
	int scuffs;                        // where the wash rubbed or flaked off thin, paler
	int pits;                          // blown lime's little pits
	int chips;                         // flakes gone to the coat under
	float chip_color[3];
	int long_cracks;                   // run across most of the picture
	int peels;                         // places where the coat scaled off, flake by flake, a long crack through each
	float peel_size;                   // meters across, about
} plaster_style_t;

static const plaster_style_t plaster_styles[] =
{
	{ "plaster", { 0.912f, 0.907f, 0.899f }, 0.010f, { 0.0f, -0.003f, -0.012f }, 0.00022f, 0.00006f, 0.00060f, 0.0017f, 9, 0.45f, 0.5f, 0.60f,
		2, { 0.985f, 0.975f, 0.955f }, 0, 0, 0, 5, { 0.80f, 0.77f, 0.73f }, 2, 1, 0.34f },
	{ "plaster_salmon", { 0.847f, 0.643f, 0.525f }, 0.022f, { -0.012f, 0.006f, 0.0f }, 0.00022f, 0.00005f, 0.00055f, 0.0f, 6, 0.65f, 0.35f, 0.85f,
		5, { 0.87f, 0.90f, 0.90f }, 0, 6, 34, 0, { 0.79f, 0.715f, 0.63f }, 2, 1, 0.42f },
	{ "plaster_pink", { 0.806f, 0.664f, 0.585f }, 0.020f, { -0.008f, 0.004f, -0.006f }, 0.00018f, 0.00016f, 0.00075f, 0.0f, 9, 0.70f, 0.75f, 0.60f,
		4, { 0.80f, 0.83f, 0.85f }, 5, 4, 5, 0, { 0.735f, 0.685f, 0.63f }, 3, 1, 0.30f },
	// Sage: brushed on thick, green come through in damp streaks, a few
	// long cracks
	{ "plaster_sage", { 0.702f, 0.716f, 0.572f }, 0.024f, { 0.012f, 0.0f, -0.014f }, 0.00020f, 0.00024f, 0.00080f, 0.0f, 4, 0.95f, 0.45f, 0.75f,
		3, { 0.84f, 0.90f, 0.82f }, 9, 3, 8, 3, { 0.76f, 0.73f, 0.66f }, 2, 2, 0.26f },
	// Ochre: an earth color laid with the trowel, worn pale on its ridges
	{ "plaster_ochre", { 0.809f, 0.716f, 0.529f }, 0.030f, { 0.010f, 0.016f, 0.030f }, 0.00026f, 0.00006f, 0.00080f, 0.0008f, 5, 0.40f, 0.6f, 0.65f,
		3, { 0.90f, 0.88f, 0.84f }, 2, 9, 12, 2, { 0.84f, 0.79f, 0.70f }, 2, 1, 0.48f },
	// Blue: limewash with blue in it, coat over coat, flaked to the white
	// one under
	{ "plaster_blue", { 0.667f, 0.691f, 0.680f }, 0.030f, { 0.022f, 0.014f, 0.004f }, 0.00018f, 0.00020f, 0.00090f, 0.0004f, 5, 0.45f, 0.65f, 0.55f,
		2, { 0.88f, 0.90f, 0.90f }, 4, 5, 6, 12, { 0.85f, 0.855f, 0.84f }, 1, 2, 0.36f },
	// Cream: coarse sand, floated flat, cracked fine like a net, a little
	// yellowed
	{ "plaster_cream", { 0.809f, 0.759f, 0.641f }, 0.016f, { 0.0f, -0.004f, -0.022f }, 0.00040f, 0.00004f, 0.00045f, 0.0003f, 15, 0.42f, 0.8f, 0.45f,
		2, { 0.93f, 0.91f, 0.87f }, 3, 2, 16, 1, { 0.78f, 0.74f, 0.66f }, 2, 1, 0.28f },
};

static const plaster_style_t *plaster_style_by_kind(const char *kind)
{
	for (size_t i = 0; i < sizeof(plaster_styles) / sizeof(plaster_styles[0]); i++)
	{
		if (strcmp(plaster_styles[i].kind, kind) == 0)
		{
			return &plaster_styles[i];
		}
	}
	return NULL;
}

// The pixels a round thing at x, y (meters) may touch
typedef struct
{
	int x0;
	int y0;
	int x1;
	int y1;
} plaster_box_t;

static plaster_box_t plaster_box(const field_t *field, float x, float y, float reach)
{
	float to_pixels = (float)field->size / field->meters;
	plaster_box_t box;

	reach = fminf(reach, field->meters * 0.499f);
	box.x0 = (int)floorf((x - reach) * to_pixels);
	box.y0 = (int)floorf((y - reach) * to_pixels);
	box.x1 = (int)ceilf((x + reach) * to_pixels);
	box.y1 = (int)ceilf((y + reach) * to_pixels);
	return box;
}

// One sweep of the trowel, an arc: it lays its band flat, a little over or
// under what is there, drags fine lines along it, and leaves a lip at its
// outer edge
static void plaster_sweep(field_t *field, float relief, uint32_t *draw)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float x = drystone_next(draw) * field->meters;
	float y = drystone_next(draw) * field->meters;
	float radius = 0.25f + 0.55f * drystone_next(draw);
	float middle = (drystone_next(draw) - 0.5f) * 1.7f + (drystone_next(draw) < 0.5f ? 0.5f * PI_F : 1.5f * PI_F);
	float half_length = 0.10f + 0.16f * drystone_next(draw);
	float half_width = 0.025f + 0.04f * drystone_next(draw);
	float level = (drystone_next(draw) - 0.4f) * 0.6f * relief;
	float lip = (0.25f + 0.75f * drystone_next(draw)) * 0.40f * relief;
	uint32_t seed = (uint32_t)(drystone_next(draw) * 1e6f);
	float middle_x = x - radius * cosf(middle);
	float middle_y = y - radius * sinf(middle);
	plaster_box_t box = plaster_box(field, x, y, half_length + half_width + 0.02f);

	for (int py = box.y0; py <= box.y1; py++)
	{
		for (int px = box.x0; px <= box.x1; px++)
		{
			float at_x = ((float)px + 0.5f) * pixel_meters;
			float at_y = ((float)py + 0.5f) * pixel_meters;
			float from_x = at_x - middle_x;
			float from_y = at_y - middle_y;
			float turned = wrap_difference(middle, atan2f(from_y, from_x), 2.0f * PI_F);
			float along = turned * radius;
			float u = at_x / field->meters;
			float v = at_y / field->meters;

			// (far off its band, most of the box: the noise is dear)
			if (fabsf(along) > half_length + 0.03f || fabsf(sqrtf(from_x * from_x + from_y * from_y) - radius) > half_width + 0.017f)
			{
				continue;
			}
			// (its edges ragged: the mortar tears)
			float ragged = 0.010f * tiling_fractal(u, v, 40, 3, 0.55f, seed);
			float across = sqrtf(from_x * from_x + from_y * from_y) - radius + ragged;
			float inside = half_width - fabsf(across);
			float ends = smooth_step(0.0f, 0.07f, half_length - fabsf(along) + 3.0f * ragged);
			float weight = smooth_step(0.0f, across > 0.0f ? 0.004f : 0.025f, inside) * ends;
			float *height = &field->height[wrap_index(py, size) * size + wrap_index(px, size)];
			float lines;
			float torn;

			if (inside < -0.006f || ends <= 0.0f)
			{
				continue;
			}
			lines = 0.05f * relief * cell_noise(across / 0.0035f + 500.0f, along / 0.07f + 500.0f, 1000, seed + 3u);
			torn = smooth_step(-0.10f, 0.35f, tiling_fractal(u, v, 26, 3, 0.6f, seed + 5u));
			*height = mix_float(*height, 0.45f * *height + level + lines, 0.85f * weight);
			*height += lip * torn * ends * expf(-(inside / 0.0022f) * (inside / 0.0022f)) * (across > 0.0f ? 1.0f : 0.0f);
		}
	}
}

// A crack's line laid into the mask, from a to b, opening from one
// strength to the other
static void plaster_crack_line(const field_t *field, float *mask, float ax, float ay, float bx, float by, float strength_a, float strength_b)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float length = fmaxf(sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay)), 1e-6f);
	plaster_box_t box = plaster_box(field, (ax + bx) * 0.5f, (ay + by) * 0.5f, length * 0.5f + 0.004f);

	for (int py = box.y0; py <= box.y1; py++)
	{
		for (int px = box.x0; px <= box.x1; px++)
		{
			float at_x = ((float)px + 0.5f) * pixel_meters;
			float at_y = ((float)py + 0.5f) * pixel_meters;
			float t = clamp_unit(((at_x - ax) * (bx - ax) + (at_y - ay) * (by - ay)) / (length * length));
			float off_x = at_x - ax - (bx - ax) * t;
			float off_y = at_y - ay - (by - ay) * t;
			float strength = mix_float(strength_a, strength_b, t);
			// (0.3 to 1 mm of it open; never under a pixel, then fainter)
			float half_open = 0.00015f + 0.00040f * strength;
			float shown = fmaxf(half_open, 0.5f * pixel_meters);
			float value = strength * fminf(half_open / shown + 0.35f, 1.0f)
				* (1.0f - smooth_step(0.6f, 1.6f, sqrtf(off_x * off_x + off_y * off_y) / shown));
			float *cell = &mask[wrap_index(py, size) * size + wrap_index(px, size)];

			*cell = fmaxf(*cell, value);
		}
	}
}

// A crack wandering from x, y: runs nearly straight, turns at its kinks,
// fades to nothing at its far end, forks once in a while
static void plaster_crack(const field_t *field, float *mask, const plaster_style_t *style, float x, float y, float heading, float length, float strength,
	int forks, uint32_t *draw)
{
	float gone = 0.0f;
	float run_left = 0.0f;
	float run_heading = heading;
	float last = forks > 0 ? 0.0f : strength;
	float step = 0.008f;

	while (gone < length)
	{
		float next_x;
		float next_y;
		float now;

		if (run_left <= 0.0f)
		{
			run_left = 0.05f + 0.16f * drystone_next(draw);
			run_heading = heading + (drystone_next(draw) - 0.5f) * 2.0f * style->crack_turn;
			if (forks > 0 && gone > 0.2f * length && drystone_next(draw) < 0.4f)
			{
				float side = drystone_next(draw) < 0.5f ? -1.0f : 1.0f;

				plaster_crack(field, mask, style, x, y, heading + side * (0.8f + 0.6f * drystone_next(draw)), length * (0.2f + 0.25f * drystone_next(draw)),
					last * 0.8f, 0, draw);
				forks--;
			}
		}
		{
			float wobble = run_heading + (drystone_next(draw) - 0.5f) * 0.75f;

			next_x = x + cosf(wobble) * step;
			next_y = y + sinf(wobble) * step;
		}
		gone += step;
		run_left -= step;
		// (open in places, nearly shut in others)
		now = strength * (0.55f + 0.45f * sinf(gone * 31.0f + strength * 40.0f)) * smooth_step(0.0f, 0.3f, (length - gone) / length + 0.05f)
			* (forks > 0 || last < strength ? smooth_step(-0.02f, 0.15f, gone / length) : 1.0f);
		now = fmaxf(now, 0.30f * strength);
		plaster_crack_line(field, mask, x, y, next_x, next_y, last, now);
		x = next_x;
		y = next_y;
		last = now;
	}
}

// Thin skins laid one over another, each ending somewhere in a torn edge:
// steps along a noise's contours, longer along the wall than up it, sharp
// in places and rubbed away in others (0..1 or so)
static float plaster_skins(float u, float v, float meters, uint32_t seed)
{
	float sum = 0.0f;

	for (int k = 0; k < 4; k++)
	{
		uint32_t own = seed + (uint32_t)k * 311u;
		float bend = 0.012f * tiling_fractal(u, v, (int)roundf(meters / 0.10f), 2, 0.5f, own + 1u);
		float at = stretched_noise(u + bend, v + 0.7f * bend, (int)roundf(meters / (0.26f - 0.03f * (float)k)), (int)roundf(meters / (0.10f - 0.01f * (float)k)), 5, own + 2u);
		float sharp = smooth_step(-0.15f, 0.35f, tiling_fractal(u, v, (int)roundf(meters / 0.14f), 3, 0.6f, own + 3u));
		float edge = at - 0.12f * (float)(k - 1);

		// (a step up over a finger's width; the torn ones over a hair's)
		sum += mix_float(smooth_step(-0.20f, 0.20f, edge), smooth_step(-0.012f, 0.012f, edge), sharp) * 0.5f;
	}
	return sum;
}

// A place where the coat scaled off: whole flakes of it gone (cells, the
// sooner the nearer the middle), their edges torn, a few left standing in
// it; round it the coat stands off the wall a little, about to follow
static void plaster_peel(const field_t *field, float *gone, float *lifted, float x, float y, float across, uint32_t seed, uint32_t *draw)
{
	int size = field->size;
	float meters = field->meters;
	float pixel_meters = meters / (float)size;
	int big = (int)roundf(meters / (0.045f + 0.03f * drystone_next(draw)));
	int small = big * 3;
	float lean = drystone_next(draw) * PI_F;
	float squash = 0.45f + 0.3f * drystone_next(draw);
	plaster_box_t box = plaster_box(field, x, y, across * 1.2f);

#pragma omp parallel for schedule(dynamic, 8)
	for (int py = box.y0; py <= box.y1; py++)
	{
		for (int px = box.x0; px <= box.x1; px++)
		{
			float at_x = ((float)px + 0.5f) * pixel_meters;
			float at_y = ((float)py + 0.5f) * pixel_meters;
			float u = at_x / meters;
			float v = at_y / meters;
			float bend_x = 0.007f * tiling_fractal(u, v, (int)roundf(meters / 0.03f), 3, 0.6f, seed + 1u);
			float bend_y = 0.007f * tiling_fractal(u, v, (int)roundf(meters / 0.03f), 3, 0.6f, seed + 2u);
			cells_t flake = tiling_cells(u - floorf(u) + bend_x / meters, v - floorf(v) + bend_y / meters, big, 0.95f, seed + 3u);
			cells_t bit = tiling_cells(u - floorf(u) + bend_x / meters, v - floorf(v) + bend_y / meters, small, 0.95f, seed + 4u);
			float value = 0.0f;
			int index = wrap_index(py, size) * size + wrap_index(px, size);

			// (a flake goes as its middle says; the little ones along the
			// edge on their own)
			for (int k = 0; k < 3; k++)
			{
				float cells = k == 0 ? (float)big : (float)small;
				float off_x = at_x - x - (k == 0 ? flake.from_x : (k == 1 ? bit.from_x : 0.0f)) * meters / cells;
				float off_y = at_y - y - (k == 0 ? flake.from_y : (k == 1 ? bit.from_y : 0.0f)) * meters / cells;
				float a = (off_x * cosf(lean) + off_y * sinf(lean)) / (0.5f * across);
				float b = (off_y * cosf(lean) - off_x * sinf(lean)) / (0.5f * across * squash);
				float cloud = tiling_fractal((x + off_x) / meters, (y + off_y) / meters, (int)roundf(meters / 0.16f), 3, 0.6f, seed + 5u);

				value += (k == 0 ? 0.45f : (k == 1 ? 0.35f : 0.20f)) * (1.0f - sqrtf(a * a + b * b) + 1.5f * cloud);
			}
			gone[index] = fmaxf(gone[index], smooth_step(0.0f, 0.02f, value));
			lifted[index] = fmaxf(lifted[index], smooth_step(-0.28f, 0.0f, value));
		}
	}
}

static bool make_plaster(const texture_settings_t *settings, const plaster_style_t *style, field_t *field)
{
	int size = field->size;
	size_t pixels = (size_t)size * (size_t)size;
	float meters = field->meters;
	float pixel_meters = meters / (float)size;
	// (each its own wall: not the same places in another color)
	uint32_t seed = settings->seed * 7919u + (uint32_t)(style - plaster_styles) * 104729u;
	uint32_t draw = seed + 77u;
	float scale = (meters * meters) / (2.6f * 2.6f);
	float *cracks = calloc(pixels, sizeof(float));
	float *stains = calloc(pixels, sizeof(float));
	float *scuffs = calloc(pixels, sizeof(float));
	float *chips = calloc(pixels, sizeof(float));
	float *lifted = calloc(pixels, sizeof(float));
	int broad = (int)fmaxf(roundf(meters / 0.65f), 2.0f);

	if (cracks == NULL || stains == NULL || scuffs == NULL || chips == NULL || lifted == NULL)
	{
		free(cracks);
		free(stains);
		free(scuffs);
		free(chips);
		free(lifted);
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	// The coat's own unevenness, then the trowel over it, sweep over sweep
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;

			field->height[y * size + x] = 0.0012f * tiling_fractal(u, v, broad * 2, 3, 0.45f, seed + 1u);
		}
	}
	if (style->trowel > 0.0f)
	{
		for (int k = 0; k < (int)(420.0f * scale); k++)
		{
			plaster_sweep(field, style->trowel, &draw);
		}
	}
	// What came to it since: cracks
	for (int k = 0; k < (int)ceilf((float)style->cracks * scale); k++)
	{
		float x = drystone_next(&draw) * meters;
		float y = drystone_next(&draw) * meters;
		float heading = drystone_next(&draw) * 2.0f * PI_F;
		float length = style->crack_length * (k == 0 ? 1.4f : 0.5f + 1.1f * drystone_next(&draw) * drystone_next(&draw) + 0.3f * drystone_next(&draw));
		// (one or two the eye finds, the rest hardly there)
		float strength = style->crack_strength * (k == 0 ? 1.0f : 0.40f + 0.50f * drystone_next(&draw));

		plaster_crack(field, cracks, style, x, y, heading, length, strength, 2, &draw);
	}
	// Where it scaled off, and the long cracks: from there both ways, the
	// others anywhere, up and down the wall more than along it
	{
		int peels = (int)ceilf((float)style->peels * scale);
		int long_cracks = (int)ceilf((float)style->long_cracks * scale);

		for (int k = 0; k < peels || k < long_cracks; k++)
		{
			float x = drystone_next(&draw) * meters;
			float y = drystone_next(&draw) * meters;
			float heading = 0.5f * PI_F + (drystone_next(&draw) - 0.5f) * 1.9f;

			if (k < peels)
			{
				plaster_peel(field, chips, lifted, x, y, style->peel_size * (0.8f + 0.4f * drystone_next(&draw)) * (k == 0 ? 1.0f : 0.6f), seed + 15000u + (uint32_t)k * 53u, &draw);
			}
			if (k < long_cracks)
			{
				float strength = fminf(style->crack_strength * 1.15f, 1.0f) * (k == 0 ? 1.0f : 0.75f);
				float turn = heading + PI_F + (drystone_next(&draw) - 0.5f) * 0.5f;

				plaster_crack(field, cracks, style, x, y, heading, meters * (0.35f + 0.25f * drystone_next(&draw)), strength, 3, &draw);
				plaster_crack(field, cracks, style, x, y, turn, meters * (0.20f + 0.25f * drystone_next(&draw)), strength, 2, &draw);
			}
		}
	}
	// Damp's blotches (cloudy, no edge), and where the wash rubbed thin
	for (int which = 0; which < 2; which++)
	{
		float *mask = which == 0 ? stains : scuffs;
		int count = (int)ceilf((float)(which == 0 ? style->stains : style->scuffs) * scale);

		for (int k = 0; k < count; k++)
		{
			float x = drystone_next(&draw) * meters;
			float y = drystone_next(&draw) * meters;
			float wide = which == 0 ? 0.04f + 0.18f * drystone_next(&draw) : 0.03f + 0.07f * drystone_next(&draw);
			float tall = wide * (0.35f + 0.5f * drystone_next(&draw));
			float lean = (drystone_next(&draw) - 0.5f) * 1.2f;
			float strength = 0.35f + 0.65f * drystone_next(&draw);
			uint32_t own = seed + 9000u + (uint32_t)(which * 100 + k) * 31u;
			plaster_box_t box = plaster_box(field, x, y, wide * 2.2f);

			for (int py = box.y0; py <= box.y1; py++)
			{
				for (int px = box.x0; px <= box.x1; px++)
				{
					float u = ((float)px + 0.5f) / (float)size;
					float v = ((float)py + 0.5f) / (float)size;
					float off_x = ((float)px + 0.5f) * pixel_meters - x;
					float off_y = ((float)py + 0.5f) * pixel_meters - y;
					float a = (off_x * cosf(lean) + off_y * sinf(lean)) / wide;
					float b = (off_y * cosf(lean) - off_x * sinf(lean)) / tall;
					float cloud = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.13f), 3.0f), which == 0 ? 4 : 6, which == 0 ? 0.5f : 0.68f, own);
					float value = 1.0f - sqrtf(a * a + b * b) + 2.4f * cloud;
					float *cell = &mask[wrap_index(py, size) * size + wrap_index(px, size)];

					value = strength * (which == 0 ? smooth_step(-0.1f, 1.7f, value) : smooth_step(0.30f, 0.60f, value));
					*cell = fmaxf(*cell, value * smooth_step(0.0f, 0.4f, 2.0f - sqrtf(a * a + b * b)));
				}
			}
		}
	}
	// Flakes gone: small, their edges broken, corners to them
	for (int k = 0; k < (int)ceilf((float)style->chips * scale); k++)
	{
		float x = drystone_next(&draw) * meters;
		float y = drystone_next(&draw) * meters;
		float radius = 0.010f + 0.016f * drystone_next(&draw) * drystone_next(&draw) + 0.004f * drystone_next(&draw);
		float turn = drystone_next(&draw) * 2.0f * PI_F;
		uint32_t own = seed + 12000u + (uint32_t)k * 31u;
		plaster_box_t box = plaster_box(field, x, y, radius * 2.4f);

		for (int py = box.y0; py <= box.y1; py++)
		{
			for (int px = box.x0; px <= box.x1; px++)
			{
				float off_x = ((float)px + 0.5f) * pixel_meters - x;
				float off_y = ((float)py + 0.5f) * pixel_meters - y;
				float a = off_x * cosf(turn) + off_y * sinf(turn);
				float b = (off_y * cosf(turn) - off_x * sinf(turn)) * 1.7f;
				float angle = atan2f(b, a);
				float torn = 1.0f + 0.9f * cell_noise(cosf(angle) * 1.6f + 20.0f, sinf(angle) * 1.6f + 20.0f, 64, own)
					+ 0.45f * cell_noise(off_x / 0.004f + 200.0f, off_y / 0.004f + 200.0f, 400, own + 1u);
				float inside = radius * torn - sqrtf(a * a + b * b);
				float *cell = &chips[wrap_index(py, size) * size + wrap_index(px, size)];

				*cell = fmaxf(*cell, smooth_step(-0.0006f, 0.0010f, inside));
			}
		}
	}
	// The wash and the sand, and all that over them
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float clouds = tiling_fractal(u, v, broad, 3, 0.65f, seed + 21u);
			float blotches = tiling_fractal(u, v, broad * 6, 4, 0.7f, seed + 22u);
			float brush = staggered_noise(u, v, (int)roundf(meters / 0.11f), (int)roundf(meters / 0.018f), 3, seed + 23u);
			float sand = tiling_fractal(u, v, (int)roundf(meters / 0.0065f), 2, 0.7f, seed + 24u);
			// (the relief stands in patches, the wall between them rubbed smooth)
			float rough_patch = smooth_step(-0.02f, 0.30f, tiling_fractal(u, v, broad * 2, 4, 0.62f, seed + 25u));
			float crumble = tiling_fractal(u, v, (int)roundf(meters / 0.030f), 4, 0.72f, seed + 26u);
			float wash = clouds * 1.3f + blotches * 1.6f + 0.5f * brush;
			float thin = smooth_step(0.05f, 0.75f, 0.5f * tiling_fractal(u, v, broad + 1, 4, 0.6f, seed + 27u) + 0.4f * blotches + 0.15f);
			float streak = 0.0f;
			float chip = chips[index];
			float crack = cracks[index];
			float light;

			field->height[index] += style->grain * sand + style->brushed * brush + style->skins * (0.22f + 0.78f * rough_patch) * plaster_skins(u, v, meters, seed + 60u)
				+ (0.0003f + 0.55f * style->skins) * (0.12f + 0.88f * rough_patch) * crumble;
			// (rubbed off: a thin skin gone)
			field->height[index] -= 0.00035f * scuffs[index];
			field->height[index] += 0.0008f * lifted[index] * (1.0f - chip) + 0.0004f * chip * crumble;
			field->height[index] -= 0.0016f * chip + 0.0008f * crack * (1.0f - 0.6f * chip);
			light = 1.0f + style->mottle * wash * 1.6f + 0.045f * sand + 0.022f * (0.4f + 0.6f * rough_patch) * crumble;
			if (style->streaks > 0)
			{
				float runs = stretched_noise(u + 0.004f * blotches, v, (int)roundf(meters / 0.09f), 5, 3, seed + 28u);
				float where = tiling_fractal(u, v, broad, 2, 0.5f, seed + 29u);

				streak = smooth_step(-0.15f, 0.9f, runs + 0.4f * crumble) * smooth_step(0.05f, 0.5f, where + 0.3f * blotches) * fminf((float)style->streaks / 9.0f, 1.0f);
			}
			for (int k = 0; k < 3; k++)
			{
				float value = (style->color[k] + style->hue_drift[k] * thin) * light;

				value *= mix_float(1.0f, style->stain_color[k], clamp_unit(stains[index] * (0.9f + 0.8f * blotches)));
				value *= mix_float(1.0f, 0.45f + 0.55f * style->stain_color[k], 0.8f * streak);
				// (rubbed: toward the lime's white under the color)
				value = mix_float(value, value * 0.55f + 0.45f * 0.86f, 0.32f * scuffs[index]);
				if (chip > 0.0f)
				{
					// (the coat under: sandier, dirt in it)
					value = mix_float(value, style->chip_color[k] * (1.0f + 0.10f * sand + 0.10f * crumble + 0.09f * blotches), chip);
				}
				field->color[index * 3 + k] = value * (1.0f - 0.55f * crack);
			}
			field->roughness[index] = clamp_unit(0.90f + 0.03f * sand + 0.04f * chip - 0.04f * stains[index]);
		}
	}
	// Blown lime's pits: a grain burst, a small hole with a raised rim
	for (int k = 0; k < (int)ceilf((float)style->pits * scale); k++)
	{
		float x = drystone_next(&draw) * meters;
		float y = drystone_next(&draw) * meters;
		float radius = 0.0022f + 0.0030f * drystone_next(&draw) * drystone_next(&draw);
		float depth = 0.0005f + 0.0008f * drystone_next(&draw);
		plaster_box_t box = plaster_box(field, x, y, radius * 3.0f);

		for (int py = box.y0; py <= box.y1; py++)
		{
			for (int px = box.x0; px <= box.x1; px++)
			{
				float off_x = ((float)px + 0.5f) * pixel_meters - x;
				float off_y = ((float)py + 0.5f) * pixel_meters - y;
				float out = sqrtf(off_x * off_x + off_y * off_y) / radius;
				int index = wrap_index(py, size) * size + wrap_index(px, size);
				float hole = 1.0f - smooth_step(0.5f, 1.1f, out);

				field->height[index] += depth * (0.35f * expf(-(out - 1.4f) * (out - 1.4f) * 6.0f) - hole);
				for (int c = 0; c < 3; c++)
				{
					field->color[index * 3 + c] *= 1.0f - 0.16f * hole;
				}
			}
		}
	}
	free(cracks);
	free(stains);
	free(scuffs);
	free(chips);
	free(lifted);
	shade_hollows(field, (int)fminf(fmaxf(0.004f / pixel_meters, 2.0f), 6.0f), 0.0012f, 0.16f);
	bake_light(field, settings->baked_light * 1.5f);
	match_average(field, settings->color_given ? settings->color : style->color);
	return true;
}

// ---------------------------------------------------------------------------
// A roof of split shingles (3.5 m): rows of them down the picture, each
// row's ends over the next one's upper parts, so the relief is theirs: a
// step at every end, the slope back under the row above. Every shingle its
// own width, tone, grain, splits. After a photograph (roof_shingle_dark)

#define SHINGLES_A_ROW_MAX 128
#define SHINGLE_ROWS_MAX 128
#define SHINGLE_SPLITS_MAX 12

typedef struct
{
	const char *kind;
	float meters;
	float color[3];                    // on the whole (sRGB)
	float row;                         // what shows of each row (meters, about: whole rows in the picture)
	float width;                       // of a shingle (meters, about)
	float thick;                       // at its end (meters)
	float tones;                       // how different from one another
	float lichen;                      // the share of them with lichen on
	float lichen_color[3];
	float crooked;                     // how far their sides lean and their ends stray (1: the dark ones')
	float gap;                         // between two (meters, the narrowest)
	int splits;                        // the most a shingle has
	float split_long;                  // up from its end (a share of what shows, about)
	float ragged;                      // its end torn (meters)
	float end_face;                    // how much of its end's own face shows, from below (meters; 0: none)
	float amber[3];                    // weathered wood's two colors besides the one on the whole: where the
	float silver[3];                   // resin still shows, and where the sun bleached it (0: all one color)
} shingle_style_t;

static const shingle_style_t shingle_styles[] =
{
	// Old, tarred by the weather nearly black
	{ "roof_shingle_dark", 3.5f, { 0.257f, 0.248f, 0.226f }, 0.1094f, 0.078f, 0.008f, 0.09f, 0.20f, { 0.60f, 0.58f, 0.44f },
		1.0f, 0.0020f, 4, 1.0f, 0.0014f, 0.0f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
	// Big ones, silver gray and amber, their thick ends split and torn
	{ "roof_shingle", 1.95f, { 0.531f, 0.444f, 0.346f }, 0.325f, 0.245f, 0.022f, 0.07f, 0.0f, { 0.60f, 0.58f, 0.44f },
		0.22f, 0.0006f, 10, 0.42f, 0.0060f, 0.011f, { 0.74f, 0.515f, 0.285f }, { 0.74f, 0.675f, 0.595f } },
};

typedef struct
{
	float left;                        // its sides at its end (meters along the row), its gaps out of it
	float right;
	float left_lean;                   // how far they go sideways a meter up it
	float right_lean;
	float drop;                        // its end lower than its row's line (meters)
	float drop_slope;                  // and crooked
	float tone;                        // lighter, darker (a factor)
	float warm;                        // browner (above 0) or grayer
	float lift;                        // warped up off the ones under (meters)
	float lichen;                      // 0 none .. 1
	int splits;
	float split_at[SHINGLE_SPLITS_MAX];        // meters from its left side
	float split_long[SHINGLE_SPLITS_MAX];      // up from its end
	float split_open[SHINGLE_SPLITS_MAX];      // half as wide, at its end
	float notch_at;                    // a piece broken out of its end (meters from its left side)
	float notch_wide;                  // half of it; 0: whole
	float notch_deep;
	uint32_t seed;
} shingle_t;

typedef struct
{
	const shingle_style_t *style;
	float meters;
	float row;                         // meters
	int rows;
	uint32_t seed;
	int counts[SHINGLE_ROWS_MAX];
	shingle_t shingles[SHINGLE_ROWS_MAX][SHINGLES_A_ROW_MAX];
} shingle_roof_t;

static const shingle_style_t *shingle_style_by_kind(const char *kind)
{
	for (size_t i = 0; i < sizeof(shingle_styles) / sizeof(shingle_styles[0]); i++)
	{
		if (strcmp(shingle_styles[i].kind, kind) == 0)
		{
			return &shingle_styles[i];
		}
	}
	return NULL;
}

static void shingle_lay(shingle_roof_t *roof, const shingle_style_t *style, float meters, uint32_t seed)
{
	uint32_t draw = seed * 7919u + 13u;

	roof->style = style;
	roof->meters = meters;
	roof->seed = seed;
	roof->rows = (int)fminf(fmaxf(roundf(meters / style->row), 2.0f), (float)SHINGLE_ROWS_MAX);
	roof->row = meters / (float)roof->rows;
	for (int r = 0; r < roof->rows; r++)
	{
		float joints[SHINGLES_A_ROW_MAX + 1];
		int count = 0;
		float x = 0.0f;
		float start = drystone_next(&draw) * meters;
		float scale;

		// (widths as they came off the log: many middling, some slivers)
		while (x < meters && count < SHINGLES_A_ROW_MAX)
		{
			float pick = drystone_next(&draw);
			float wide = pick < 0.16f ? 0.35f + 0.25f * drystone_next(&draw) : 0.75f + 0.85f * drystone_next(&draw);

			joints[count] = x;
			x += style->width * wide;
			count++;
		}
		joints[count] = x;
		scale = meters / x;
		roof->counts[r] = count;
		for (int i = 0; i < count; i++)
		{
			shingle_t *shingle = &roof->shingles[r][i];
			float gap = style->gap + 0.0032f * drystone_next(&draw) * drystone_next(&draw);
			float wide;

			// (now and then two stand well apart)
			gap += drystone_next(&draw) < 0.05f ? 0.003f : 0.0f;
			shingle->left = start + joints[i] * scale + gap;
			shingle->right = start + joints[i + 1] * scale - 0.0008f;
			wide = shingle->right - shingle->left;
			shingle->left_lean = (drystone_next(&draw) - 0.5f) * 0.13f * style->crooked;
			shingle->right_lean = (drystone_next(&draw) - 0.5f) * 0.13f * style->crooked;
			shingle->drop = (drystone_next(&draw) - 0.5f) * 0.013f * (style->row / 0.1094f);
			shingle->drop_slope = (drystone_next(&draw) - 0.5f) * 0.12f * style->crooked;
			shingle->tone = 1.0f + style->tones * (drystone_next(&draw) + drystone_next(&draw) - 1.0f) * 1.6f;
			shingle->warm = drystone_next(&draw) - 0.5f;
			shingle->lift = 0.004f * drystone_next(&draw) * drystone_next(&draw);
			shingle->lichen = drystone_next(&draw) < style->lichen ? 0.35f + 0.65f * drystone_next(&draw) : 0.0f;
			// (few the dark ones; nearly all the big ones)
			shingle->splits = style->splits > 4 ? (int)((0.35f + 0.65f * drystone_next(&draw)) * (float)style->splits * fminf(wide / style->width, 1.3f))
				: (int)(drystone_next(&draw) * drystone_next(&draw) * 5.0f);
			shingle->splits = shingle->splits > style->splits ? style->splits : shingle->splits;
			for (int k = 0; k < style->splits; k++)
			{
				shingle->split_at[k] = (0.12f + 0.76f * drystone_next(&draw)) * wide;
				shingle->split_long[k] = (0.25f + 1.1f * drystone_next(&draw)) * roof->row * style->split_long * (style->splits > 4 && k % 4 == 0 ? 2.2f : 1.0f);
				shingle->split_open[k] = 0.0003f + 0.0012f * drystone_next(&draw) * drystone_next(&draw);
			}
			shingle->notch_at = drystone_next(&draw) * wide;
			shingle->notch_wide = drystone_next(&draw) < 0.025f ? 0.005f + 0.014f * drystone_next(&draw) : 0.0f;
			shingle->notch_deep = (0.12f + 0.45f * drystone_next(&draw)) * roof->row;
			shingle->seed = seed + 40000u + (uint32_t)(r * SHINGLES_A_ROW_MAX + i) * 37u;
		}
	}
}

// A thick end broken off fiber bundle by fiber bundle: each a step of its
// own, two or three fingers of them (-0.5..0.5)
static float shingle_torn(float along, uint32_t seed)
{
	float at = along / 0.017f + 0.45f * cell_noise(along / 0.03f + 100.0f, 9.5f, 300, seed + 4u) + 50.0f;
	int bundle = (int)floorf(at);
	float into = at - (float)bundle;
	float here = hash_unit(bundle, 1, seed + 5u);
	float next = hash_unit(bundle + 1, 1, seed + 5u);

	// (most of them even, some shorter)
	here = here * here;
	next = next * next;
	return 0.5f - mix_float(here, next, smooth_step(0.86f, 1.0f, into));
}

// The shingle of a row at x, y (y down from the row's line, its ends'; so
// above it below 0), NULL: a gap, or past its end. How far in from its
// sides and end, and its own coordinates
static const shingle_t *shingle_at(const shingle_roof_t *roof, int row, float x, float y, float *from_left, float *from_side, float *from_end)
{
	int r = wrap_index(row, roof->rows);

	for (int i = 0; i < roof->counts[r]; i++)
	{
		const shingle_t *shingle = &roof->shingles[r][i];
		float wide = shingle->right - shingle->left;
		float along = wrap_difference(shingle->left + 0.5f * wide, x, roof->meters) + 0.5f * wide;
		float ragged;
		float left;
		float right;
		float end;

		if (along < -0.03f || along > wide + 0.03f)
		{
			continue;
		}
		ragged = 0.0009f * cell_noise(y / 0.012f + 300.0f, (float)(i & 7) + 0.5f, 600, shingle->seed);
		left = along + shingle->left_lean * y + ragged;
		right = wide - along - shingle->right_lean * y + ragged;
		if (left < 0.0f || right < 0.0f)
		{
			continue;
		}
		end = shingle->drop + shingle->drop_slope * (along - 0.5f * wide)
			+ (roof->style->end_face > 0.0f ? roof->style->ragged * shingle_torn(along, shingle->seed) : roof->style->ragged * cell_noise(along / 0.009f + 200.0f, 0.5f, 400, shingle->seed + 1u)) + 0.0010f * cell_noise(along / 0.0025f + 200.0f, 0.5f, 800, shingle->seed + 2u);
		if (shingle->notch_wide > 0.0f)
		{
			float off = fabsf(along - shingle->notch_at - 0.12f * y) / shingle->notch_wide;

			end -= shingle->notch_deep * clamp_unit(1.0f - off + 0.25f * cell_noise(along / 0.004f + 200.0f, 7.5f, 400, shingle->seed + 3u));
		}
		// (its corners worn round)
		{
			float corner = 1.0f - clamp_unit(fminf(left, right) / 0.007f);

			end -= 0.0045f * corner * corner;
		}
		if (y > end)
		{
			return NULL;
		}
		*from_left = along;
		*from_side = fminf(left, right);
		*from_end = end - y;
		return shingle;
	}
	return NULL;
}

// A big shingle's wood: gray brown, bleached to silver along some fibers,
// amber where the rain has not washed the resin out; torn fibers with
// their shades; its end's own face seen from below, in broken facets
static void shingle_two_toned(const shingle_style_t *style, const shingle_t *shingle, float gx, float gy, float u, float v, float along, float end,
	float light, float meters, uint32_t seed, float color_out[3], float *height)
{
	uint32_t own = shingle->seed & 63u;
	float bend = 0.0030f * tiling_fractal(u, v, 9, 2, 0.5f, seed + 31u);
	float gu = gx + bend;
	float broad = stretched_noise(gu, gy, (int)roundf(meters / 0.045f), (int)roundf(meters / 0.40f), 2, 200u + own);
	float strands = stretched_noise(gu, gy, (int)roundf(meters / 0.012f), (int)roundf(meters / 0.22f), 3, 300u + own);
	float fine = stretched_noise(gu, gy, (int)roundf(meters / 0.0045f), (int)roundf(meters / 0.075f), 2, 400u + own);
	float rough = tiling_fractal(u, v, (int)roundf(meters / 0.010f), 3, 0.75f, seed + 32u);
	float stain = tiling_fractal(u, v, 7, 3, 0.6f, seed + 33u);
	// (cracks between fibers: where a noise drawn out along them passes
	// nought, long wandering lines; here and there, not everywhere)
	float line_a = stretched_noise(gu, gy, (int)roundf(meters / 0.022f), (int)roundf(meters / 0.34f), 2, 500u + own);
	float line_b = stretched_noise(gu, gy, (int)roundf(meters / 0.012f), (int)roundf(meters / 0.20f), 2, 600u + own);
	float where = smooth_step(-0.10f, 0.30f, stretched_noise(gu, gy, (int)roundf(meters / 0.05f), (int)roundf(meters / 0.10f), 2, 700u + own));
	float shade = fmaxf((1.0f - smooth_step(0.0f, 0.075f, fabsf(line_a))) * where, 0.65f * (1.0f - smooth_step(0.0f, 0.085f, fabsf(line_b))) * (1.0f - 0.6f * where));
	// (and the edge beside each, lit)
	float lit = smooth_step(0.05f, 0.11f, line_a) * (1.0f - smooth_step(0.11f, 0.22f, line_a)) * where;
	float amber = smooth_step(-0.05f, 0.55f, 0.55f * broad + 0.65f * strands + 0.35f * stain + 0.35f * shingle->warm);
	float silver = smooth_step(-0.05f, 0.50f, -0.45f * broad + 0.85f * strands + 0.4f * fine - 0.30f * stain - 0.25f * shingle->warm);
	float value = shingle->tone * (1.0f + 0.20f * strands + 0.27f * fine + 0.26f * rough + 0.14f * stain + 0.12f * lit);
	float chip = cell_noise(along / 0.014f + 200.0f, 3.5f, 400, shingle->seed + 21u);
	float face_top = style->end_face * (0.85f + 0.4f * chip);
	float face = 1.0f - smooth_step(face_top - 0.0012f, face_top + 0.0012f, end);

	// (amber shows most along the end, where the wood drinks)
	amber = clamp_unit(amber + 0.40f * expf(-fmaxf(end - face_top, 0.0f) / 0.025f) * smooth_step(-0.2f, 0.3f, broad + rough));
	value *= 1.0f - 0.40f * shade;
	for (int k = 0; k < 3; k++)
	{
		float color = mix_float(style->color[k] * 1.04f, style->silver[k], 0.62f * silver);

		color = mix_float(color, style->amber[k], 0.62f * amber) * fmaxf(value, 0.25f);
		// (the upper edge of the end catches the light, its face is in shade)
		color *= 1.0f + 0.22f * expf(-fabsf(end - face_top - 0.003f) / 0.004f) * (1.0f - face);
		color = mix_float(color, style->color[k] * (k == 0 ? 0.74f : (k == 1 ? 0.68f : 0.60f)) * (0.70f + 0.6f * chip + 0.5f * fine) * (0.55f + 0.45f * smooth_step(0.0f, 0.010f, end)), face);
		color_out[k] = color * light;
	}
	*height += 0.0011f * strands + 0.0012f * fine + 0.0005f * rough - 0.0016f * shade - 0.35f * style->thick * face * (1.0f - end / fmaxf(face_top, 0.001f));
}

static void shingle_sample(const shingle_roof_t *roof, float x, float y, float *height_out, float color_out[3], float *roughness_out)
{
	const shingle_style_t *style = roof->style;
	int row = (int)floorf(y / roof->row) - 1;
	const shingle_t *shingle = NULL;
	float along = 0.0f;
	float side = 0.0f;
	float end = 0.0f;
	float light = 1.0f;
	float height;
	float u = x / roof->meters;
	float v = y / roof->meters;
	int under = 0;                     // gaps looked through

	// From the uppermost row that may reach here down to what shows
	for (int k = 0; k < 5; k++)
	{
		float from_line = y - (float)(row + k + 1) * roof->row;

		shingle = shingle_at(roof, row + k, x, from_line, &along, &side, &end);
		if (shingle != NULL)
		{
			row += k;
			break;
		}
		if (from_line < -0.012f)
		{
			under++;
		}
	}
	if (shingle == NULL)
	{
		*height_out = -2.0f * style->thick;
		*roughness_out = 0.95f;
		memset(color_out, 0, sizeof(float) * 3);
		return;
	}
	height = style->thick * (1.0f - end / roof->row) + shingle->lift * smooth_step(roof->row, 0.0f, end);
	{
		// The grain along it: broad bands, fibers, the soft wood between
		// worn away
		float gx = along / roof->meters + hash_unit((int)(shingle->seed & 1023u), 3, shingle->seed);
		float gy = v + 0.37f * hash_unit(5, (int)(shingle->seed & 1023u), shingle->seed);
		float meters = roof->meters;
		float bands = stretched_noise(gx, gy, (int)roundf(meters / 0.016f), (int)roundf(meters / 0.30f), 2, shingle->seed & 63u);
		float fibers = stretched_noise(gx + 0.0006f * bands, gy, (int)roundf(meters / 0.0045f), (int)roundf(meters / 0.09f), 2, 70u + (shingle->seed & 63u));
		float dust = tiling_fractal(u, v, (int)roundf(meters / 0.007f), 2, 0.7f, roof->seed + 11u);
		float weather = tiling_fractal(u, v, (int)roundf(meters / 0.045f), 5, 0.8f, roof->seed + 12u);
		float worn = smooth_step(0.05f, 0.45f, stretched_noise(gx, gy, (int)roundf(meters / 0.007f), (int)roundf(meters / 0.05f), 3, 140u + (shingle->seed & 63u)) + 0.35f * weather);
		float broad = tiling_fractal(u, v, 4, 3, 0.55f, roof->seed + 13u);
		float open = 0.0f;
		float lichen = 0.0f;
		float value;
		float above;
		bool in_gap = true;            // (between two of the row above)

		for (int k = 0; k < shingle->splits; k++)
		{
			float wander = 0.0018f * cell_noise(end / 0.03f + 100.0f, (float)k + 0.5f, 300, shingle->seed + 9u);
			float off = fabsf(along - shingle->split_at[k] + wander);
			float up = clamp_unit(1.0f - end / shingle->split_long[k]);

			open = fmaxf(open, up > 0.0f ? 1.0f - smooth_step(0.6f, 1.6f, off / (0.0005f + shingle->split_open[k] * sqrtf(up))) : 0.0f);
		}
		if (shingle->lichen > 0.0f)
		{
			float crust = tiling_fractal(u, v, (int)roundf(meters / 0.011f), 3, 0.7f, roof->seed + 14u);

			lichen = shingle->lichen * smooth_step(0.10f, 0.42f, crust + 0.7f * weather + 0.12f * shingle->lichen);
		}
		height += 0.0004f * fibers + 0.0005f * bands + 0.0002f * dust - 0.0030f * open + 0.0007f * lichen;
		height -= 0.0014f * (1.0f - smooth_step(0.0f, 0.0025f, fminf(side, end)));
		// (its worn end paler, its upper part under the row above's drip
		// darker; the shade of that row's end on it, thickest right under)
		value = shingle->tone * (1.0f + 0.20f * bands + 0.42f * fibers + 0.42f * weather + 0.20f * dust + 0.14f * broad)
			* (0.95f + 0.10f * smooth_step(1.0f, 0.0f, end / roof->row)) * (1.0f + 0.38f * worn);
		value *= 1.0f + 0.13f * expf(-end / 0.010f) + 0.10f * smooth_step(0.004f, 0.0f, side);
		// (turned a little to one side or the other: one side of it darker)
		value *= 1.0f + 0.16f * shingle->warm * (along / fmaxf(shingle->right - shingle->left, 0.01f) - 0.5f) * 4.0f;
		above = 1e9f;
		for (int k = 1; k <= 2; k++)
		{
			float off_along;
			float off_side;
			float off_end;
			float to_line = y - (float)(row - k + 1) * roof->row;

			// (that row a hand's breadth up: is there one there?)
			if (shingle_at(roof, row - k, x, -0.02f, &off_along, &off_side, &off_end) != NULL)
			{
				above = fmaxf(to_line - (off_end - 0.02f), 0.0f);
				in_gap = k > 1;
				break;
			}
		}
		if (under == 0)
		{
			float close = 0.0045f * style->thick / 0.008f;
			float dark = expf(-(above / close) * (above / close));

			light *= 1.0f - 0.80f * dark - 0.30f * expf(-above / (4.0f * close)) * (1.0f - dark);
		}
		else
		{
			// (down between two of them)
			light *= under == 1 ? 0.16f : 0.07f;
		}
		if (style->end_face > 0.0f && under == 0)
		{
			// (thick ones: a deeper shade, and where the row above has a
			// gap, in it)
			light *= 1.0f - 0.34f * expf(-above / 0.045f);
			light *= in_gap ? 1.0f - 0.65f * expf(-fmaxf(y - (float)row * roof->row, 0.0f) / 0.035f) : 1.0f;
		}
		light *= 1.0f - 0.80f * open;
		light *= 1.0f - 0.55f * (1.0f - smooth_step(0.0f, 0.0030f, side));
		for (int k = 0; k < 3; k++)
		{
			float brown = shingle->warm * (k == 0 ? 0.025f : (k == 2 ? -0.035f : 0.0f));

			color_out[k] = style->color[k] * 1.25f * (1.0f + brown) * fmaxf(value, 0.2f);
			color_out[k] = mix_float(color_out[k], style->lichen_color[k] * (0.85f + 0.3f * dust), 0.42f * lichen);
			// (and its pale crusts, few and small)
			color_out[k] = mix_float(color_out[k], 0.66f - 0.05f * (float)k, 0.55f * smooth_step(1.12f, 1.30f, lichen + 0.60f * dust + 0.5f * weather)) * light;
		}
		if (style->end_face > 0.0f)
		{
			shingle_two_toned(style, shingle, gx, gy, u, v, along, end, light, meters, roof->seed, color_out, &height);
		}
		*roughness_out = clamp_unit(0.86f + 0.05f * fibers + 0.06f * lichen);
	}
	*height_out = height;
}

static bool make_shingles(const texture_settings_t *settings, const shingle_style_t *style, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	shingle_roof_t *roof = calloc(1, sizeof(shingle_roof_t));

	if (roof == NULL)
	{
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	shingle_lay(roof, style, field->meters, settings->seed);
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;

			for (int s = 0; s < 4; s++)
			{
				float height;
				float color[3];
				float roughness;

				shingle_sample(roof, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters, ((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters,
					&height, color, &roughness);
				field->height[index] += 0.25f * height;
				field->roughness[index] += 0.25f * roughness;
				for (int k = 0; k < 3; k++)
				{
					field->color[index * 3 + k] += 0.25f * color[k];
				}
			}
		}
	}
	free(roof);
	bake_light(field, settings->baked_light * 0.5f);
	match_average(field, settings->color_given ? settings->color : style->color);
	return true;
}

// ---------------------------------------------------------------------------
// Daub over wattle (2 m): clay and straw smeared on by hand, sweep over
// sweep, the fingers' grooves in them; dried and cracked, the last of a
// limewash on it, bits fallen off and here and there a hole down to the
// woven rods. After a photograph

#define DAUB_SWEEPS 300
#define DAUB_STRAWS 95
#define DAUB_HOLES 2

// One sweep of a hand: an arc of clay, grooved along it, ending in a torn
// lip on its outer side. coats: which sweep lies on top (its own number,
// 0..1), for its color
static void daub_sweep(field_t *field, float *coats, uint32_t *draw)
{
	int size = field->size;
	float meters = field->meters;
	float pixel_meters = meters / (float)size;
	float x = drystone_next(draw) * meters;
	float y = drystone_next(draw) * meters;
	float radius = 0.10f + 0.26f * drystone_next(draw);
	float middle = drystone_next(draw) * 2.0f * PI_F;
	float half_length = 0.07f + 0.15f * drystone_next(draw);
	float half_width = 0.030f + 0.038f * drystone_next(draw);
	float level = (drystone_next(draw) - 0.42f) * 0.0100f;
	float lip = 0.0018f + 0.0055f * drystone_next(draw) * drystone_next(draw);
	float grooves = 0.0002f + 0.0010f * drystone_next(draw);
	float coat = drystone_next(draw);
	uint32_t seed = (uint32_t)(drystone_next(draw) * 1e6f);
	float middle_x = x - radius * cosf(middle);
	float middle_y = y - radius * sinf(middle);
	plaster_box_t box = plaster_box(field, x, y, half_length + half_width + 0.02f);

	for (int py = box.y0; py <= box.y1; py++)
	{
		for (int px = box.x0; px <= box.x1; px++)
		{
			float at_x = ((float)px + 0.5f) * pixel_meters;
			float at_y = ((float)py + 0.5f) * pixel_meters;
			float from_x = at_x - middle_x;
			float from_y = at_y - middle_y;
			float along = wrap_difference(middle, atan2f(from_y, from_x), 2.0f * PI_F) * radius;
			float off = sqrtf(from_x * from_x + from_y * from_y) - radius;
			float u = at_x / meters;
			float v = at_y / meters;
			float torn;
			float across;
			float inside;
			float ends;
			float weight;
			float *height;

			if (fabsf(along) > half_length + 0.03f || fabsf(off) > half_width + 0.025f)
			{
				continue;
			}
			torn = tiling_fractal(u, v, (int)roundf(meters / 0.035f), 4, 0.62f, seed);
			across = off + 0.020f * torn;
			inside = half_width - fabsf(across);
			ends = smooth_step(0.0f, 0.045f, half_length - fabsf(along) + 0.030f * torn);
			weight = smooth_step(0.0f, across > 0.0f ? 0.0025f : 0.022f, inside) * ends;
			if (weight <= 0.0f)
			{
				continue;
			}
			height = &field->height[wrap_index(py, size) * size + wrap_index(px, size)];
			coats[height - field->height] = mix_float(coats[height - field->height], coat, weight);
			*height = mix_float(*height, 0.55f * *height + level, 0.8f * weight);
			// (the fingers': fine and coarse together, dying toward its ends)
			*height += weight * grooves * (cell_noise(off / 0.0065f + 300.0f, along / 0.12f + 300.0f, 600, seed + 3u)
				+ 0.7f * cell_noise(off / 0.0028f + 300.0f, along / 0.07f + 300.0f, 600, seed + 4u));
			*height += lip * smooth_step(-0.25f, 0.20f, torn) * ends * expf(-(inside / 0.0070f) * (inside / 0.0070f)) * (across > 0.0f ? 1.0f : 0.0f);
		}
	}
}

// How deep in a hole a point is (above 0), or how near one (below)
static float daub_hole_value(const float hole[7], float meters, float x, float y, uint32_t seed)
{
	float u = x / meters;
	float v = y / meters;
	float off_x = wrap_difference(hole[0], x, meters);
	float off_y = wrap_difference(hole[1], y, meters);
	float a = off_x * hole[4] + off_y * hole[5];
	float b = off_y * hole[4] - off_x * hole[5];
	float edge = tiling_fractal(u, v, (int)roundf(meters / 0.14f), 2, 0.5f, seed) * 0.75f + 0.11f * tiling_fractal(u, v, (int)roundf(meters / 0.022f), 3, 0.6f, seed + 1u);
	float out = powf(powf(fabsf(a) / hole[2], 2.6f) + powf(fabsf(b) / hole[3], 2.6f), 1.0f / 2.6f);

	// (in meters, nearly)
	return (1.0f - out + edge) * hole[3];
}

// The woven rods under it: thin ones across, in front of and behind the
// uprights by turns
static void daub_wattle(float meters, float x, float y, uint32_t seed, float *height_out, float color_out[3])
{
	int rows = (int)roundf(meters / 0.030f);
	int uprights = (int)roundf(meters / 0.18f);
	float row_meters = meters / (float)rows;
	float upright_meters = meters / (float)uprights;
	float best = -0.040f;
	float color[3] = { 0.10f, 0.075f, 0.055f };

	{
		int k = (int)floorf(x / upright_meters);
		int own = wrap_index(k, uprights);
		float middle = ((float)k + 0.5f + 0.4f * (hash_unit(own, 0, seed) - 0.5f)) * upright_meters + 0.004f * cell_noise(y / 0.12f + 50.0f, (float)own + 0.5f, 200, seed + 1u);
		float half = 0.0085f + 0.004f * hash_unit(own, 1, seed);
		float off = (x - middle) / half;

		if (fabsf(off) < 1.0f)
		{
			float grain = cell_noise(x / 0.0022f + 100.0f, y / 0.035f + 100.0f, 2000, seed + 2u);

			best = -0.012f + half * (sqrtf(1.0f - off * off) - 1.0f);
			for (int c = 0; c < 3; c++)
			{
				static const float bark[3] = { 0.60f, 0.49f, 0.375f };

				color[c] = bark[c] * (1.0f + 0.30f * grain) * (0.45f + 0.55f * sqrtf(1.0f - off * off));
			}
		}
	}
	for (int k = (int)floorf(y / row_meters) - 1; k <= (int)floorf(y / row_meters) + 1; k++)
	{
		int own = wrap_index(k, rows);
		float bend = 0.007f * cell_noise(x / 0.20f + 20.0f, (float)own * 1.7f + 0.5f, 400, seed + 3u);
		float middle = ((float)k + 0.5f + 0.5f * (hash_unit(own, 2, seed) - 0.5f)) * row_meters + bend;
		float half = (0.0135f + 0.0070f * hash_unit(own, 3, seed)) * (1.0f + 0.25f * cell_noise(x / 0.09f + 20.0f, (float)own * 2.3f + 0.5f, 600, seed + 4u));
		float off = (y - middle) / half;
		float weave = sinf(PI_F * (x / upright_meters + (float)(own & 1)));
		float top;

		if (fabsf(off) >= 1.0f)
		{
			continue;
		}
		top = -0.014f + 0.011f * weave + half * (sqrtf(1.0f - off * off) - 1.0f);
		if (top > best)
		{
			float tone = 0.62f + 0.62f * hash_unit(own, 5, seed);
			float gray = hash_unit(own, 6, seed);
			float bent = y + 0.0025f * cell_noise(x / 0.045f + 40.0f, y / 0.02f + 40.0f, 3000, seed + 8u);
			float grain = cell_noise(x / 0.030f + 100.0f, bent / 0.0018f + 100.0f, 3000, seed + 5u) + 0.7f * cell_noise(x / 0.013f + 100.0f, bent / 0.0045f + 100.0f, 3000, seed + 6u);
			float split = 1.0f - smooth_step(0.0f, 0.07f, fabsf(cell_noise(x / 0.10f + 60.0f, bent / 0.0065f + 60.0f, 3000, seed + 9u)));
			// (its bark off in strips: the pale wood)
			float bare = smooth_step(0.10f, 0.24f, cell_noise(x / 0.075f + 100.0f, y / 0.010f + 100.0f, 2000, seed + 7u));
			static const float brown[3] = { 0.56f, 0.41f, 0.29f };
			static const float weathered[3] = { 0.58f, 0.51f, 0.44f };
			static const float wood[3] = { 0.70f, 0.55f, 0.37f };

			best = top;
			for (int c = 0; c < 3; c++)
			{
				color[c] = mix_float(mix_float(brown[c], weathered[c], gray), wood[c], 0.75f * bare) * tone * (1.0f + 0.38f * grain) * (1.0f - 0.45f * split)
					* (0.42f + 0.58f * powf(1.0f - off * off, 0.6f)) * (off > 0.0f ? 1.0f - 0.25f * off : 1.0f);
			}
			best += 0.0006f * grain;
		}
	}
	*height_out = best;
	memcpy(color_out, color, sizeof(color));
}

// A dry clay's crack from x, y: jagged, wide in its middle; its little ones
// off to its sides. mask: 0..1 dark; open: half as wide at its widest
static void daub_crack(const field_t *field, float *mask, float x, float y, float heading, float length, float open, int forks, uint32_t *draw)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float gone = 0.0f;
	float now_heading = heading;

	while (gone < length)
	{
		float step = 0.006f + 0.016f * drystone_next(draw);
		float next_x;
		float next_y;
		float middle = 1.0f - fabsf(2.0f * gone / length - 1.0f);
		float half = open * (0.18f + 0.82f * middle) * (0.45f + 0.8f * drystone_next(draw));
		plaster_box_t box;

		now_heading = heading + (now_heading - heading) * 0.55f + (drystone_next(draw) - 0.5f) * 1.7f;
		next_x = x + cosf(now_heading) * step;
		next_y = y + sinf(now_heading) * step;
		box = plaster_box(field, 0.5f * (x + next_x), 0.5f * (y + next_y), 0.5f * step + 2.0f * half + 2.0f * pixel_meters);
		for (int py = box.y0; py <= box.y1; py++)
		{
			for (int px = box.x0; px <= box.x1; px++)
			{
				float at_x = ((float)px + 0.5f) * pixel_meters;
				float at_y = ((float)py + 0.5f) * pixel_meters;
				float t = clamp_unit(((at_x - x) * (next_x - x) + (at_y - y) * (next_y - y)) / (step * step));
				float off_x = at_x - x - (next_x - x) * t;
				float off_y = at_y - y - (next_y - y) * t;
				float shown = fmaxf(half, 0.45f * pixel_meters);
				float value = fminf(half / shown + 0.15f, 1.0f) * (1.0f - smooth_step(0.75f, 1.35f, sqrtf(off_x * off_x + off_y * off_y) / shown));
				float *cell = &mask[wrap_index(py, size) * size + wrap_index(px, size)];

				*cell = fmaxf(*cell, value);
			}
		}
		if (forks > 0 && drystone_next(draw) < 0.09f)
		{
			daub_crack(field, mask, x, y, heading + (drystone_next(draw) < 0.5f ? -1.0f : 1.0f) * (0.7f + 0.8f * drystone_next(draw)), length * (0.15f + 0.3f * drystone_next(draw)),
				open * 0.35f, 0, draw);
			forks--;
		}
		x = next_x;
		y = next_y;
		gone += step;
	}
}

static bool make_daub(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	size_t pixels = (size_t)size * (size_t)size;
	float meters = field->meters;
	float pixel_meters = meters / (float)size;
	uint32_t seed = settings->seed * 7919u + 5u;
	uint32_t draw = seed + 77u;
	float *cracks = calloc(pixels, sizeof(float));
	float *straw = calloc(pixels, sizeof(float));
	float *straw_tone = calloc(pixels, sizeof(float));
	float *coats = calloc(pixels, sizeof(float));
	float *holes = malloc(pixels * sizeof(float));
	float hole[DAUB_HOLES][7];

	if (cracks == NULL || straw == NULL || straw_tone == NULL || coats == NULL || holes == NULL)
	{
		free(cracks);
		free(straw);
		free(straw_tone);
		free(coats);
		free(holes);
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	// Thrown on in lumps, smeared, smeared again
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			field->height[y * size + x] = 0.006f * tiling_fractal(((float)x + 0.5f) / (float)size, ((float)y + 0.5f) / (float)size, 7, 3, 0.5f, seed + 1u);
		}
	}
	for (int k = 0; k < DAUB_SWEEPS; k++)
	{
		daub_sweep(field, coats, &draw);
	}
	// The holes: apart from one another, wider than tall, leaning
	for (int k = 0; k < DAUB_HOLES; k++)
	{
		float lean = (drystone_next(&draw) - 0.5f) * 0.8f;

		for (int tries = 0; tries < 50; tries++)
		{
			bool clear = true;

			hole[k][0] = drystone_next(&draw) * meters;
			hole[k][1] = drystone_next(&draw) * meters;
			for (int other = 0; other < k; other++)
			{
				float off_x = wrap_difference(hole[k][0], hole[other][0], meters);
				float off_y = wrap_difference(hole[k][1], hole[other][1], meters);

				clear = clear && off_x * off_x + off_y * off_y > 0.36f * meters * meters * 0.6f;
			}
			if (clear)
			{
				break;
			}
		}
		hole[k][2] = 0.15f + 0.05f * drystone_next(&draw);
		hole[k][3] = 0.085f + 0.025f * drystone_next(&draw);
		hole[k][4] = cosf(lean);
		hole[k][5] = sinf(lean);
	}
#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float value = -1.0f;

			for (int k = 0; k < DAUB_HOLES; k++)
			{
				value = fmaxf(value, daub_hole_value(hole[k], meters, ((float)x + 0.5f) * pixel_meters, ((float)y + 0.5f) * pixel_meters, seed + 200u + (uint32_t)k * 17u));
			}
			holes[y * size + x] = value;
		}
	}
	// Cracks: a few wide, many thin
	for (int k = 0; k < 22; k++)
	{
		float x = drystone_next(&draw) * meters;
		float y = drystone_next(&draw) * meters;
		float open = k < 4 ? 0.0024f + 0.0016f * drystone_next(&draw) : 0.0004f + 0.0007f * drystone_next(&draw);
		float length = k < 4 ? 0.30f + 0.25f * drystone_next(&draw) : 0.12f + 0.35f * drystone_next(&draw);

		daub_crack(field, cracks, x, y, drystone_next(&draw) * 2.0f * PI_F, length, open, 3, &draw);
	}
	// Straw: lying in the face of it, some with an end still under
	for (int k = 0; k < DAUB_STRAWS; k++)
	{
		float x = drystone_next(&draw) * meters;
		float y = drystone_next(&draw) * meters;
		float heading = drystone_next(&draw) * 2.0f * PI_F;
		float half_length = 0.014f + 0.035f * drystone_next(&draw);
		float half_width = 0.0013f + 0.0014f * drystone_next(&draw);
		float curve = (drystone_next(&draw) - 0.5f) * 7.0f;
		float buried = drystone_next(&draw);
		float tone = 0.75f + 0.45f * drystone_next(&draw);
		plaster_box_t box = plaster_box(field, x, y, half_length + 0.008f);

		for (int py = box.y0; py <= box.y1; py++)
		{
			for (int px = box.x0; px <= box.x1; px++)
			{
				float off_x = ((float)px + 0.5f) * pixel_meters - x;
				float off_y = ((float)py + 0.5f) * pixel_meters - y;
				float along = off_x * cosf(heading) + off_y * sinf(heading);
				float across = off_y * cosf(heading) - off_x * sinf(heading) - curve * along * along;
				float t = along / half_length;
				float shows = (1.0f - smooth_step(0.96f, 1.0f, fabsf(t))) * smooth_step(-1.0f, -0.6f, t - 1.4f * (buried - 0.55f));
				float value = shows * (1.0f - smooth_step(0.7f, 1.15f, fabsf(across) / fmaxf(half_width, 0.6f * pixel_meters)));
				int index = wrap_index(py, size) * size + wrap_index(px, size);

				if (value > straw[index])
				{
					straw[index] = value;
					straw_tone[index] = tone;
				}
			}
		}
	}
#pragma omp parallel for schedule(dynamic, 16)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			static const float clay_dark[3] = { 0.655f, 0.525f, 0.375f };
			static const float clay_light[3] = { 0.785f, 0.675f, 0.525f };
			static const float lime[3] = { 0.845f, 0.795f, 0.715f };
			static const float fresh[3] = { 0.80f, 0.655f, 0.500f };
			static const float straw_color[3] = { 0.83f, 0.68f, 0.43f };
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float broad = tiling_fractal(u, v, 4, 4, 0.6f, seed + 21u);
			float middling = tiling_fractal(u, v, (int)roundf(meters / 0.10f), 4, 0.65f, seed + 22u);
			float crumbs = tiling_fractal(u, v, (int)roundf(meters / 0.018f), 4, 0.75f, seed + 23u);
			float grit = tiling_fractal(u, v, (int)roundf(meters / 0.0050f), 2, 0.7f, seed + 24u);
			float warp_u = u + 0.0035f * tiling_fractal(u, v, 60, 3, 0.6f, seed + 25u);
			float warp_v = v + 0.0035f * tiling_fractal(u, v, 60, 3, 0.6f, seed + 26u);
			// (dried into little plates, in places: hairlines between them)
			float plate = tiling_cell_edge(warp_u - floorf(warp_u), warp_v - floorf(warp_v), (int)roundf(meters / 0.042f), 0.95f, seed + 27u, NULL, NULL);
			float crazed = (1.0f - smooth_step(0.0f, 0.030f, plate)) * smooth_step(-0.05f, 0.30f, tiling_fractal(u, v, 9, 3, 0.6f, seed + 28u) + 0.5f * middling);
			// (torn skins of it: steps along a noise, sharp here and there)
			float step_at = tiling_fractal(u, v, (int)roundf(meters / 0.13f), 5, 0.62f, seed + 29u);
			float ragged = 0.012f + 0.10f * smooth_step(0.10f, -0.15f, middling);
			float step = smooth_step(-ragged, ragged, step_at) + smooth_step(0.18f - ragged, 0.18f + ragged, step_at);
			float limed = smooth_step(-0.06f, 0.62f, 1.25f * broad + 0.30f * middling + 0.12f * crumbs + 0.55f * (coats[index] - 0.5f) + 25.0f * field->height[index]);
			float fallen = smooth_step(0.40f, 0.43f, tiling_fractal(u, v, (int)roundf(meters / 0.09f), 4, 0.55f, seed + 30u) + 0.10f * crumbs);
			float hole_in = holes[index];
			float crack = cracks[index];
			float height = field->height[index];
			float color[3];
			float roughness = 0.94f;

			height += 0.0020f * step + (0.0004f + 0.0013f * smooth_step(0.0f, 0.35f, middling + 0.3f * broad)) * crumbs + 0.0004f * grit;
			height -= 0.0007f * crazed + 0.0040f * fallen + 0.0060f * crack;
			for (int k = 0; k < 3; k++)
			{
				color[k] = mix_float(clay_dark[k], clay_light[k], clamp_unit(0.55f + 0.45f * middling + 0.30f * broad + 0.15f * crumbs + 0.55f * (hash_unit((int)(coats[index] * 4096.0f) >> 6, 3, seed) - 0.5f) * 0.6f));
				color[k] = mix_float(color[k], lime[k], 0.55f * limed);
				color[k] = mix_float(color[k], fresh[k] * (0.93f + 0.30f * crumbs), 0.75f * fallen);
				color[k] *= (1.0f + 0.10f * grit + 0.06f * crumbs) * (1.0f - 0.24f * crazed);
				color[k] = mix_float(color[k], straw_color[k] * straw_tone[index], 0.85f * straw[index]);
				color[k] *= 1.0f - (k == 0 ? 0.64f : 0.70f) * crack;
			}
			height += 0.0016f * straw[index];
			// The hole's rim: broken through, crumbling, turned in; in it the rods
			if (hole_in > -0.030f)
			{
				float rim = smooth_step(-0.024f, 0.0f, hole_in);
				float lumps_here = tiling_fractal(u, v, (int)roundf(meters / 0.013f), 3, 0.7f, seed + 40u);

				height += 0.004f * smooth_step(-0.030f, -0.012f, hole_in) + 0.0040f * lumps_here * rim - 0.012f * smooth_step(-0.012f, 0.0f, hole_in);
				for (int k = 0; k < 3; k++)
				{
					color[k] = mix_float(color[k], fresh[k] * (0.94f + 0.45f * lumps_here), 0.6f * rim);
				}
				if (hole_in > 0.0f)
				{
					float rod_height;
					float rod_color[3];
					// (the light comes from up the picture: the rim's shade
					// under its upper edge, a little all round)
					int above = wrap_index(y - (int)(0.022f / pixel_meters), size) * size + x;
					int left = y * size + wrap_index(x - (int)(0.010f / pixel_meters), size);
					float shade = 1.0f - 0.62f * (1.0f - smooth_step(-0.012f, 0.018f, holes[above])) - 0.18f * (1.0f - smooth_step(0.0f, 0.010f, holes[left]));
					float in = smooth_step(0.0f, 0.0022f, hole_in);

					shade *= 0.62f + 0.38f * smooth_step(0.0f, 0.012f, hole_in);
					daub_wattle(meters, u * meters, v * meters, seed + 60u, &rod_height, rod_color);
					height = mix_float(height, rod_height - 0.010f, in);
					for (int k = 0; k < 3; k++)
					{
						color[k] = mix_float(color[k], rod_color[k] * 1.12f * fmaxf(shade, 0.12f), in);
					}
					roughness = 0.88f;
				}
			}
			field->height[index] = height;
			field->roughness[index] = clamp_unit(roughness + 0.04f * grit);
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color[k];
			}
		}
	}
	free(cracks);
	free(straw);
	free(straw_tone);
	free(coats);
	free(holes);
	shade_hollows(field, (int)fminf(fmaxf(0.006f / pixel_meters, 2.0f), 6.0f), 0.0025f, 0.30f);
	bake_light(field, settings->baked_light);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// A hewn log's face (2.7 m), the grain across the picture: the ax's long
// shallow scoops along it, meeting in crests; dark with age, the crests
// rubbed gray. After a photograph

#define HEWN_KNOTS 3
#define HEWN_CHECKS 4

static bool make_hewn(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	uint32_t seed = settings->seed * 7919u + 3u;
	uint32_t draw = seed + 77u;
	float knots[HEWN_KNOTS][3];
	float checks[HEWN_CHECKS][4];

	// (all in shares of the picture)
	for (int k = 0; k < HEWN_KNOTS; k++)
	{
		knots[k][0] = drystone_next(&draw);
		knots[k][1] = ((float)k + 0.15f + 0.7f * drystone_next(&draw)) / (float)HEWN_KNOTS;
		knots[k][2] = 0.007f + 0.004f * drystone_next(&draw);
	}
	for (int k = 0; k < HEWN_CHECKS; k++)
	{
		checks[k][0] = drystone_next(&draw);
		checks[k][1] = ((float)k + 0.15f + 0.7f * drystone_next(&draw)) / (float)HEWN_CHECKS;
		checks[k][2] = 0.12f + 0.20f * drystone_next(&draw);
		checks[k][3] = 0.0008f + 0.0014f * drystone_next(&draw);
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float bent = v + 0.006f * stretched_noise(u, v, 3, 5, 2, seed + 1u);
			float knot_dark = 0.0f;
			float knot_ring = 0.0f;
			float check = 0.0f;
			float scoops;
			float fibers;
			float threads;
			float streaks;
			float broad;
			float grit;
			float hairs;
			float splinters;
			float worn;
			float slope;
			float value;

			for (int k = 0; k < HEWN_KNOTS; k++)
			{
				float off_x = wrap_difference(knots[k][0], u, 1.0f);
				float off_y = wrap_difference(knots[k][1], v, 1.0f);
				float out = sqrtf(off_x * off_x * 0.8f + off_y * off_y) / knots[k][2];

				// (the grain parts round it)
				bent -= 0.75f * off_y * expf(-(off_x * off_x) / (16.0f * knots[k][2] * knots[k][2]) - (off_y * off_y) / (6.0f * knots[k][2] * knots[k][2]));
				knot_dark = fmaxf(knot_dark, 1.0f - smooth_step(0.75f, 1.25f, out));
				knot_ring = fmaxf(knot_ring, expf(-(out - 1.0f) * (out - 1.0f) * 22.0f) + 0.5f * expf(-(out - 0.5f) * (out - 0.5f) * 40.0f));
			}
			for (int k = 0; k < HEWN_CHECKS; k++)
			{
				float along = wrap_difference(checks[k][0], u, 1.0f) / checks[k][2];
				float line = checks[k][1] + 0.007f * tiling_fractal(u, 0.5f, 5, 4, 0.55f, seed + 300u + (uint32_t)k);
				float open = checks[k][3] * powf(fmaxf(1.0f - along * along, 0.0f), 0.8f) * (0.55f + 0.9f * fabsf(tiling_noise(u, 0.31f, 23, 0, seed + 320u + (uint32_t)k)));
				float shown = fmaxf(open, 0.55f / (float)size);

				if (fabsf(along) < 1.0f)
				{
					check = fmaxf(check, fminf(open / shown, 1.0f) * (1.0f - smooth_step(0.6f, 1.5f, fabsf(wrap_difference(line, v, 1.0f)) / shown)));
				}
			}
			// Row under row of them: each rises slowly down the picture to its
			// crest and drops off it into the next one's shade; where a stroke
			// was light there is hardly any
			scoops = 0.0f;
			slope = 0.0f;
			for (int k = 0; k < 2; k++)
			{
				int rows = k == 0 ? 21 : 33;
				uint32_t own = seed + 400u + (uint32_t)k * 50u;
				float at = bent * (float)rows + 0.95f * stretched_noise(u, bent, 3, 6, 3, own) + 0.12f * staggered_noise(u, bent, 11, 70, 2, own + 9u);
				float into = at - floorf(at);
				float deep = (0.30f + 0.70f * smooth_step(-0.25f, 0.35f, staggered_noise(u, bent, 4, k == 0 ? 15 : 24, 2, own + 17u))) * (k == 0 ? 1.0f : 0.60f);
				float drop = smooth_step(0.86f, 1.0f, into);

				scoops += deep * into * into * (1.0f - drop);
				slope += deep * (into * into * into * (1.0f - drop) * 1.25f - 0.50f * smooth_step(0.90f, 1.0f, into) - 0.50f * expf(-into / 0.16f));
			}
			fibers = staggered_noise(u, bent, 9, 150, 2, seed + 4u);
			threads = staggered_noise(u, bent + 0.0012f * tiling_noise(u, v, 40, 0, seed + 9u), 20, 360, 3, seed + 5u);
			streaks = staggered_noise(u, bent, 5, 46, 3, seed + 6u);
			broad = tiling_fractal(u, v, 3, 3, 0.5f, seed + 7u);
			grit = stretched_noise(u, bent, 150, 400, 2, seed + 8u);
			// Hairline splits along the grain, in stretches, a pixel or two
			// wide; and the wood's torn fibers, as fine as the picture holds
			hairs = 0.0f;
			for (int k = 0; k < 2; k++)
			{
				int down = k == 0 ? 95 : 170;
				uint32_t own = seed + 500u + (uint32_t)k * 50u;
				float width = fmaxf(0.0011f / meters, 0.8f / (float)size) * (float)down;
				float line = fabsf(staggered_noise(u, bent, k == 0 ? 4 : 7, down, 1, own));
				float where = smooth_step(0.00f, 0.35f, staggered_noise(u, bent, k == 0 ? 11 : 19, down / 2, 2, own + 9u));

				hairs = fmaxf(hairs, where * (1.0f - smooth_step(0.35f * width, 1.3f * width, line)));
			}
			splinters = staggered_noise(u, bent, 48, 760, 1, seed + 10u);
			worn = smooth_step(0.20f, 1.75f, 1.35f * slope + 0.50f * streaks + 0.45f * fibers + 0.60f * threads + 0.45f * grit + 0.45f * splinters + 0.15f * broad);
			value = 1.0f + 0.33f * slope + 0.16f * fibers + 0.26f * threads + 0.24f * grit + 0.26f * splinters + 0.14f * streaks + 0.08f * broad;
			for (int k = 0; k < 3; k++)
			{
				static const float gray[3] = { 0.400f, 0.370f, 0.345f };
				static const float brown[3] = { 0.300f, 0.225f, 0.165f };
				// (brown shows at the edge of what is rubbed gray)
				float edge = smooth_step(-0.10f, 0.35f, 0.7f * streaks + 0.6f * fibers + 0.4f * broad + 0.3f * slope) * (1.0f - 0.8f * worn);
				float color = mix_float(settings->color[k], gray[k], 0.80f * worn);

				color = mix_float(color, brown[k], 0.60f * edge) * fmaxf(value, 0.35f);
				color *= (1.0f - 0.08f * knot_dark - 0.30f * fminf(knot_ring, 1.0f)) * (1.0f - 0.78f * check) * (1.0f - 0.22f * hairs);
				field->color[index * 3 + k] = color;
			}
			field->height[index] = meters * (0.0038f * scoops + 0.00035f * fibers + 0.00028f * threads + 0.00016f * grit + 0.00016f * splinters - 0.0005f * hairs - 0.0030f * check - 0.0004f * knot_ring);
			field->roughness[index] = clamp_unit(0.84f - 0.07f * worn + 0.05f * threads + 0.08f * check);
		}
	}
	bake_light(field, settings->baked_light * 0.3f);
	sharpen_color(field, (int)fminf(fmaxf(0.008f / (meters / (float)size), 3.0f), 16.0f), 0.3f);
	sharpen_color(field, 1, 1.0f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Forged iron (0.5 m), the bar drawn out across the picture: the hammer's
// dents overlapping, the black scale split and lifted in thin lines along
// it, rust here and there, a few patches where the scale has come off.
// After a photograph

#define IRON_BARE_PATCHES 5

// The hammer's dents: bowls longer along the bar than across it; the
// deepest at each point is the surface, so they meet in sharp ridges. Its
// height (0 a bowl's floor, about 1 its rim), where in its bowl the point is
// (down it, -1..1) and the bowl's own number
static float iron_dents(float u, float v, int across, int down, uint32_t seed, float *below, float *own)
{
	float cx = u * (float)across;
	float cy = v * (float)down;
	int ix = (int)floorf(cx);
	int iy = (int)floorf(cy);
	float lowest = 1e9f;

	for (int dy = -2; dy <= 2; dy++)
	{
		for (int dx = -2; dx <= 2; dx++)
		{
			int gx = wrap_index(ix + dx, across);
			int gy = wrap_index(iy + dy, down);
			float ox = cx - ((float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.95f);
			float oy = cy - ((float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.95f);
			float wide = 0.8f + 0.7f * hash_unit(gx, gy, seed + 2u);
			float bowl = (ox * ox + oy * oy) / (wide * wide) + 0.35f * hash_unit(gx, gy, seed + 3u);

			if (bowl < lowest)
			{
				lowest = bowl;
				*below = oy / wide;
				*own = hash_unit(gx, gy, seed + 4u);
			}
		}
	}
	return lowest;
}

static bool make_forged_iron(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	uint32_t seed = settings->seed * 6151u + 11u;
	uint32_t draw = seed + 31u;
	float bare_patches[IRON_BARE_PATCHES][4];

	field->metal = malloc((size_t)size * (size_t)size * sizeof(float));
	if (field->metal == NULL)
	{
		return false;
	}
	// (in shares of the picture: where, half as long, half as high)
	for (int k = 0; k < IRON_BARE_PATCHES; k++)
	{
		bare_patches[k][0] = drystone_next(&draw);
		bare_patches[k][1] = ((float)k + 0.1f + 0.8f * drystone_next(&draw)) / (float)IRON_BARE_PATCHES;
		bare_patches[k][2] = 0.026f + 0.050f * drystone_next(&draw) * drystone_next(&draw);
		bare_patches[k][3] = bare_patches[k][2] * (0.35f + 0.2f * drystone_next(&draw));
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float wander = tiling_fractal(u, v, 22, 4, 0.6f, seed + 1u);
			float warp_u = u + 0.022f * wander;
			float warp_v = v + 0.016f * tiling_fractal(u, v, 14, 5, 0.6f, seed + 2u);
			float below = 0.0f;
			float own = 0.0f;
			float small_below = 0.0f;
			float small_own = 0.0f;
			float dents = iron_dents(warp_u, warp_v, 7, 13, seed + 3u, &below, &own);
			float small_dents = iron_dents(warp_u, warp_v, 13, 25, seed + 13u, &small_below, &small_own);
			float mottle = tiling_fractal(u, v, 9, 5, 0.6f, seed + 21u);
			float brown = tiling_fractal(u, v, 12, 5, 0.62f, seed + 22u);
			float grit = tiling_fractal(u + 0.35f * (warp_u - u), v + 0.35f * (warp_v - v), 210, 3, 0.95f, seed + 23u);
			float fibers = staggered_noise(u, v + 0.2f * (warp_v - v), 18, 130, 3, seed + 24u);
			float crust = tiling_fractal(u, v, 60, 5, 0.72f, seed + 25u);
			float pale_line = 0.0f;
			float dark_line = 0.0f;
			float lifted = 0.0f;
			float bare = 0.0f;
			float rust;
			float pits;
			float face;
			float value;

			// The scale's splits: lines along the bar, each only in
			// stretches; a pale lip and the dark gap under it
			for (int k = 0; k < 3; k++)
			{
				static const int row_counts[3] = { 23, 47, 90 };
				static const float strengths[3] = { 1.0f, 0.75f, 0.5f };
				uint32_t own_seed = seed + 60u + (uint32_t)k * 40u;
				float rows = (float)row_counts[k];
				float at = v * rows + 0.55f * stretched_noise(u, v, 5, 9, 4, own_seed) + 0.0045f * rows * tiling_fractal(u, v, 40, 4, 0.7f, own_seed + 5u);
				float down = (at - floorf(at) - 0.5f) / rows * meters;   // meters under the line
				int row = wrap_index((int)floorf(at), row_counts[k]);
				float run = u * 5.0f + hash_unit(row, 3, own_seed) * 5.0f;
				float shown = tiling_noise(run / 5.0f - floorf(run / 5.0f), ((float)row + 0.5f) / rows, 8, 0, own_seed + 7u)
					+ 0.5f * tiling_noise(u, v, 34, 0, own_seed + 8u) + 0.60f * stretched_noise(u, v, 4, 9, 3, seed + 55u);
				float there = smooth_step(0.10f, 0.50f, shown) * strengths[k] * clamp_unit(0.90f + 1.3f * grit + 1.3f * crust);
				float thin = fmaxf(0.00028f, 0.75f * meters / (float)size);

				pale_line = fmaxf(pale_line, there * expf(-(down + thin) * (down + thin) / (thin * thin)));
				dark_line = fmaxf(dark_line, there * expf(-(down - 1.2f * thin) * (down - 1.2f * thin) / (2.2f * thin * thin)));
				lifted += there * (down < 0.0f ? expf(down / 0.0035f) : 0.0f);
			}
			for (int k = 0; k < IRON_BARE_PATCHES; k++)
			{
				float off_x = wrap_difference(bare_patches[k][0], u, 1.0f) / bare_patches[k][2];
				float off_y = wrap_difference(bare_patches[k][1], v, 1.0f) / bare_patches[k][3];
				float out = sqrtf(off_x * off_x + off_y * off_y);

				if (out < 2.5f)
				{
					bare = fmaxf(bare, 1.0f - smooth_step(0.75f, 1.05f, out + 1.6f * crust + 0.9f * wander + 0.9f * fibers + 0.7f * grit));
				}
			}
			// (rust in crumbs, crowded in a few places)
			rust = smooth_step(0.34f, 0.66f, 0.9f * tiling_fractal(u, v, 40, 5, 0.65f, seed + 31u) + 1.5f * (tiling_fractal(u, v, 6, 3, 0.55f, seed + 32u) - 0.12f)) * (1.0f - bare);
			pits = smooth_step(0.42f, 0.58f, tiling_fractal(u, v, 38, 3, 0.55f, seed + 33u));
			// A dent's lower side faces the light, its upper one lies in the
			// ridge's shade
			face = 0.75f * below * smooth_step(0.0f, 0.7f, dents) + 0.40f * small_below * smooth_step(0.0f, 0.8f, small_dents);
			value = 1.0f + 0.42f * face + 0.18f * (own - 0.5f) + 0.14f * (small_own - 0.5f) + 0.22f * mottle + 0.62f * grit + 0.24f * fibers + 0.24f * crust;
			value += 0.26f * fminf(lifted, 1.0f) * (0.6f + fibers);
			value *= 1.0f - 0.25f * pits;
			for (int k = 0; k < 3; k++)
			{
				static const float blue[3] = { 0.99f, 1.03f, 1.10f };
				static const float umber[3] = { 1.03f, 0.98f, 0.94f };
				static const float lip[3] = { 0.47f, 0.43f, 0.41f };
				static const float bare_color[3] = { 0.445f, 0.405f, 0.375f };
				static const float rust_color[3] = { 0.42f, 0.25f, 0.16f };
				float cool = smooth_step(-0.35f, 0.40f, 0.5f * face + 0.4f * mottle - 0.5f * brown + 0.20f * crust + 0.2f * grit);
				float color = settings->color[k] * mix_float(umber[k], blue[k], cool) * fmaxf(value, 0.3f);

				color = mix_float(color, bare_color[k] * (1.0f + 0.8f * grit + 0.9f * crust), 0.68f * bare);
				color = mix_float(color, rust_color[k] * (1.0f + 0.9f * grit + 1.1f * crust), 0.62f * rust);
				color *= 1.0f - 0.38f * dark_line;
				color = mix_float(color, lip[k], 0.72f * pale_line);
				field->color[index * 3 + k] = color;
			}
			field->height[index] = meters * (0.0045f * dents + 0.0016f * small_dents) + 0.00035f * fminf(lifted, 1.5f) - 0.0006f * dark_line - 0.0004f * bare
				+ 0.00016f * crust + 0.00009f * grit + 0.00025f * rust - 0.0004f * pits;
			field->roughness[index] = clamp_unit(0.62f - 0.10f * bare + 0.28f * rust + 0.16f * grit + 0.10f * crust - 0.06f * pale_line - 0.08f * face);
			// (the scale half a metal to the eye; rust none)
			field->metal[index] = clamp_unit((0.5f + 0.3f * bare + 0.2f * pale_line) * (1.0f - rust));
		}
	}
	bake_light(field, settings->baked_light * 0.25f);
	sharpen_color(field, (int)fminf(fmaxf(0.0015f / (meters / (float)size), 3.0f), 16.0f), 0.35f);
	sharpen_color(field, 1, 1.3f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// A worked oak board's face (0.6 m), the grain up the picture: the year
// rings as fine lines, in places drawn out in tall arches; the early wood's
// pores, short dark dashes along the rings; bands of golden and of brown
// wood; knots the grain parts round; drying checks. After a photograph

#define OAK_KNOTS 3
#define OAK_CHECKS 8
#define OAK_RINGS 104

static bool make_carved_oak(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	uint32_t seed = settings->seed * 5437u + 23u;
	uint32_t draw = seed + 51u;
	float knots[OAK_KNOTS][3];
	float checks[OAK_CHECKS][4];

	// (all in shares of the picture)
	for (int k = 0; k < OAK_KNOTS; k++)
	{
		knots[k][0] = ((float)k + 0.2f + 0.6f * drystone_next(&draw)) / (float)OAK_KNOTS;
		// (each at its own height: in a row they show the repeat)
		knots[k][1] = ((float)((k * 2 + 1) % OAK_KNOTS) + 0.15f + 0.7f * drystone_next(&draw)) / (float)OAK_KNOTS;
		knots[k][2] = 0.010f + 0.006f * drystone_next(&draw);
	}
	for (int k = 0; k < OAK_CHECKS; k++)
	{
		checks[k][0] = ((float)k + 0.1f + 0.8f * drystone_next(&draw)) / (float)OAK_CHECKS;
		checks[k][1] = drystone_next(&draw);
		checks[k][2] = 0.06f + 0.16f * drystone_next(&draw);
		checks[k][3] = 0.0005f + 0.0011f * drystone_next(&draw);
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float sway = 0.010f * stretched_noise(u, v, 4, 2, 3, seed + 1u) + 0.0014f * stretched_noise(u, v, 30, 9, 3, seed + 2u);
			float bent = u + sway;
			float knot_core = 0.0f;
			float knot_ring = 0.0f;
			float knot_near = 0.0f;
			float knot_split = 0.0f;
			float check = 0.0f;
			float rings;
			float ring_wave;
			float late;
			float pores = 0.0f;
			float fibers;
			float threads;
			float bands;
			float gold;
			float smudge;
			float grit;
			float value;

			for (int k = 0; k < OAK_KNOTS; k++)
			{
				float off_x = wrap_difference(knots[k][0], u, 1.0f);
				float off_y = wrap_difference(knots[k][1], v, 1.0f);
				float radius = knots[k][2];
				float wobble = 1.0f + 0.9f * tiling_fractal(u, v, 34, 3, 0.6f, seed + 9u);
				float out = sqrtf(off_x * off_x + off_y * off_y * 0.75f) / radius * wobble;

				// (the grain parts round it: what would run through it
				// pushed aside, over a long stretch up and down)
				bent -= 0.80f * off_x * expf(-(off_x * off_x) / (9.0f * radius * radius) - (off_y * off_y) / (26.0f * radius * radius));
				knot_near = fmaxf(knot_near, expf(-out * out * 0.10f));
				knot_core = fmaxf(knot_core, 1.0f - smooth_step(0.35f, 1.10f, out));
				if (out < 2.4f)
				{
					knot_ring = fmaxf(knot_ring, (0.5f + 0.5f * cosf(out * 2.0f * PI_F * 2.3f)) * (1.0f - smooth_step(1.2f, 2.4f, out)));
					knot_split = fmaxf(knot_split, (1.0f - smooth_step(0.03f, 0.11f, fabsf(off_y + 0.3f * off_x + 0.15f * radius * wobble) / radius)) * (1.0f - smooth_step(0.4f, 0.8f, out)));
				}
			}
			for (int k = 0; k < OAK_CHECKS; k++)
			{
				float along = wrap_difference(checks[k][1], v, 1.0f) / checks[k][2];

				if (fabsf(along) < 1.0f)
				{
					float line = checks[k][0] + 0.010f * tiling_fractal(0.5f, v, 4, 5, 0.55f, seed + 300u + (uint32_t)k);
					float open = checks[k][3] * powf(1.0f - along * along, 0.7f) * (0.35f + 1.1f * fabsf(tiling_noise(0.31f, v, 19, 0, seed + 320u + (uint32_t)k)));
					float shown = fmaxf(open, 0.6f / (float)size);

					check = fmaxf(check, fminf(open / shown, 1.0f) * (1.0f - smooth_step(0.6f, 1.6f, fabsf(wrap_difference(line, u, 1.0f)) / shown)));
				}
			}
			// The rings: their count across the picture whole, crowded here
			// and wide there; pushed far up and down they draw arches
			rings = bent * (float)OAK_RINGS + 4.2f * stretched_noise(bent, v, 5, 1, 3, seed + 11u) + 1.1f * stretched_noise(bent, v, 31, 2, 2, seed + 12u);
			ring_wave = rings - floorf(rings);
			late = ring_wave * ring_wave * (1.0f - smooth_step(0.86f, 1.0f, ring_wave));
			// The pores: thin dark lines broken into dashes, one where each
			// ring begins (its early wood), fainter ones between; deep in
			// some stretches of the board, hardly there in others
			for (int k = 0; k < 2; k++)
			{
				float at = rings * (k == 0 ? 1.0f : 2.0f) + (k == 0 ? 0.5f : 0.0f);
				int count = OAK_RINGS * (k == 0 ? 1 : 2);
				int line = wrap_index((int)floorf(at), count);
				float aside = fabsf(at - floorf(at) - 0.5f) / (float)count;
				float shift = v + hash_unit(line, 5, seed + 21u + (uint32_t)k);
				float dash = tiling_noise(shift - floorf(shift), ((float)line + 0.5f) / (float)count, 31, 0, seed + 23u + (uint32_t)k)
					+ 0.55f * tiling_noise(shift - floorf(shift), ((float)line + 0.5f) / (float)count, 97, 0, seed + 24u + (uint32_t)k)
					+ 0.5f * tiling_noise(u, v, 210, 0, seed + 25u);
				float strong = 0.15f + 0.85f * powf(hash_unit(line, 9, seed + 27u + (uint32_t)k), 1.5f);
				float crowd = stretched_noise(u, v, 19, 2, 3, seed + 28u);
				float wide = fmaxf(0.00042f * (0.6f + 1.0f * hash_unit(line, 7, seed + 22u)) * (1.0f + 0.8f * tiling_noise(u, v, 90, 0, seed + 26u)), 0.55f / (float)size);

				pores = fmaxf(pores, (k == 0 ? 1.0f : 0.55f) * strong * clamp_unit(0.65f + 0.6f * crowd) * smooth_step(-0.20f, 0.45f, dash) * (1.0f - smooth_step(0.5f, 1.6f, aside / wide)));
			}
			pores *= 1.0f - knot_core;
			fibers = staggered_noise(v, bent, 7, 120, 3, seed + 31u);
			threads = staggered_noise(v, bent, 26, 420, 2, seed + 32u);
			bands = stretched_noise(bent, v, 14, 2, 4, seed + 33u);
			gold = stretched_noise(bent, v, 13, 2, 4, seed + 34u);
			smudge = tiling_fractal(u, v, 5, 4, 0.55f, seed + 35u);
			grit = tiling_fractal(u, v, 260, 3, 0.9f, seed + 36u);
			value = 1.0f + 0.17f * bands + 0.11f * smudge + 0.17f * fibers + 0.22f * threads + 0.16f * grit - 0.13f * (late - 0.3f);
			value *= 1.0f - 0.40f * pores;
			for (int k = 0; k < 3; k++)
			{
				static const float golden[3] = { 1.03f, 0.99f, 0.91f };
				static const float dull[3] = { 0.99f, 1.00f, 1.03f };
				static const float knot_color[3] = { 0.80f, 0.73f, 0.66f };
				float hue = mix_float(dull[k], golden[k], smooth_step(-0.40f, 0.45f, gold + 0.35f * fibers));
				float color = settings->color[k] * hue * fmaxf(value, 0.25f);

				color *= mix_float(1.0f, 0.90f, knot_near);
				color *= 1.0f - 0.14f * knot_ring;
				color *= mix_float(1.0f, knot_color[k], knot_core);
				color *= 1.0f - 0.50f * knot_split;
				color *= 1.0f - 0.74f * check;
				field->color[index * 3 + k] = color;
			}
			field->height[index] = 0.00030f * fibers + 0.00014f * threads + 0.00005f * grit + 0.00022f * late - 0.00040f * pores - 0.0022f * check - 0.0005f * knot_split
				- 0.00025f * knot_ring + 0.0010f * bands;
			field->roughness[index] = clamp_unit(0.68f + 0.10f * pores - 0.06f * late + 0.10f * threads + 0.08f * grit + 0.15f * check);
		}
	}
	bake_light(field, settings->baked_light * 0.25f);
	sharpen_color(field, (int)fminf(fmaxf(0.0015f / (meters / (float)size), 3.0f), 16.0f), 0.3f);
	sharpen_color(field, 1, 1.0f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// A floor of beaten earth (2 m), indoors: trodden smooth and dusty where
// people walk, fine crumbs loose between, a few small stones; the broom's
// and the boots' faint sweeps. After a photograph

#define FLOOR_SWEEPS 34

static bool make_earth_floor(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	uint32_t seed = settings->seed * 4451u + 5u;
	uint32_t draw = seed + 91u;
	float sweeps[FLOOR_SWEEPS][6];

	// (in shares of the picture: the middle its lines turn round, how far
	// from it they are, how far they spread, their direction, half how
	// long an arc)
	for (int k = 0; k < FLOOR_SWEEPS; k++)
	{
		float radius = 0.05f + 0.10f * drystone_next(&draw);

		sweeps[k][0] = drystone_next(&draw);
		sweeps[k][1] = drystone_next(&draw);
		sweeps[k][2] = radius;
		sweeps[k][3] = 0.010f + 0.018f * drystone_next(&draw);
		sweeps[k][4] = drystone_next(&draw) * 2.0f * PI_F;
		sweeps[k][5] = 0.25f + 0.40f * drystone_next(&draw);
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float broad = tiling_fractal(u, v, 4, 5, 0.58f, seed + 1u);
			float dust = tiling_fractal(u, v, 7, 5, 0.60f, seed + 2u);
			float ocher = tiling_fractal(u, v, 6, 5, 0.60f, seed + 3u);
			float mottle = tiling_fractal(u, v, 19, 5, 0.65f, seed + 4u);
			float clods = tiling_fractal(u, v, 55, 4, 0.62f, seed + 5u);
			float grit = tiling_fractal(u, v, 330, 3, 0.9f, seed + 6u);
			// (its beaten crust: low torn scales a few millimeters high)
			float crust = 1.0f - 2.2f * fabsf(tiling_fractal(u + 0.004f * clods, v + 0.004f * mottle, 95, 3, 0.6f, seed + 7u));
			// How smooth it was trodden here
			float trodden = smooth_step(-0.12f, 0.42f, dust + 0.45f * mottle + 0.20f * clods);
			float loose = 1.0f - 0.80f * trodden;
			float sweep = 0.0f;
			float crumb_height = 0.0f;
			float crumb_there = 0.0f;
			float crumb_tone = 0.0f;
			float crumb_shade = 0.0f;
			float stone_there = 0.0f;
			float stone_tone = 0.0f;
			float stone_height = 0.0f;
			float value;

			for (int k = 0; k < FLOOR_SWEEPS; k++)
			{
				float off_x = wrap_difference(sweeps[k][0], u, 1.0f);
				float off_y = wrap_difference(sweeps[k][1], v, 1.0f);
				float out = sqrtf(off_x * off_x + off_y * off_y);
				float across = (out - sweeps[k][2]) / sweeps[k][3];

				if (fabsf(across) < 1.0f)
				{
					float turned = wrap_difference(sweeps[k][4], atan2f(off_y, off_x), 2.0f * PI_F) / sweeps[k][5];

					if (fabsf(turned) < 1.0f)
					{
						float fade = (1.0f - turned * turned) * (1.0f - across * across);

						// (a hand's width of fine grooves)
						sweep += fade * sinf((out + 0.0016f * mottle) * 2.0f * PI_F * 145.0f) * smooth_step(-0.25f, 0.30f, tiling_noise(u, v, 60, 0, seed + 9u));
					}
				}
			}
			// The crumbs: three sizes, 4 to 14 mm, thick where it is loose
			for (int k = 0; k < 3; k++)
			{
				static const float widths[3] = { 0.0048f, 0.0080f, 0.0140f };
				static const float shares[3] = { 0.40f, 0.20f, 0.06f };
				uint32_t own = seed + 100u + (uint32_t)k * 10u;
				int across = (int)fmaxf(roundf(meters / widths[k]), 16.0f);
				cells_t crumb = tiling_cells(u + 0.0012f * clods, v + 0.0012f * mottle, across, 0.95f, own);
				float there = hash_unit(crumb.cell_x, crumb.cell_y, own + 1u);
				float reach = 0.22f + 0.30f * hash_unit(crumb.cell_x, crumb.cell_y, own + 2u);
				float out = crumb.nearest / reach * (1.0f + 0.30f * grit + 0.9f * tiling_noise(u, v, 520 >> k, 0, own + 5u));

				if (there < shares[k] * loose * (0.65f + 0.9f * clods + 0.35f))
				{
					float dome = sqrtf(fmaxf(1.0f - out * out, 0.0f));
					float height = dome * reach * widths[k] * 0.60f;

					// (its own shade at its foot)
					crumb_shade = fmaxf(crumb_shade, (1.0f - smooth_step(0.9f, 1.55f, out)));
					if (height > crumb_height)
					{
						crumb_height = height;
						crumb_there = smooth_step(0.0f, 0.35f, dome);
						crumb_tone = hash_unit(crumb.cell_x, crumb.cell_y, own + 3u);
					}
				}
			}
			// A few small stones, sunk halfway
			{
				cells_t stone = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.030f), 8.0f), 0.95f, seed + 150u);
				float reach = 0.13f + 0.14f * powf(hash_unit(stone.cell_x, stone.cell_y, seed + 151u), 2.0f);
				float out = stone.nearest / reach * (1.0f + 0.25f * clods);

				if (hash_unit(stone.cell_x, stone.cell_y, seed + 152u) < 0.09f)
				{
					float dome = sqrtf(fmaxf(1.0f - out * out, 0.0f));

					stone_there = smooth_step(0.0f, 0.25f, dome);
					stone_tone = hash_unit(stone.cell_x, stone.cell_y, seed + 153u);
					stone_height = dome * reach * 0.030f * 0.55f;
					crumb_shade = fmaxf(crumb_shade, 1.0f - smooth_step(0.9f, 1.4f, out));
				}
			}
			value = 1.0f + 0.22f * broad + 0.20f * mottle + (0.10f + 0.20f * loose) * clods + (0.12f + 0.22f * loose) * grit + (0.03f + 0.11f * loose) * (crust - 0.5f) + 0.085f * sweep;
			value *= 1.0f - 0.20f * crumb_shade * (1.0f - fmaxf(crumb_there, stone_there));
			for (int k = 0; k < 3; k++)
			{
				static const float dusty[3] = { 1.09f, 1.11f, 1.15f };
				static const float yellow[3] = { 1.05f, 1.02f, 0.90f };
				static const float stones[3] = { 0.60f, 0.51f, 0.41f };
				float hue = mix_float(1.0f, dusty[k], trodden) * mix_float(1.0f, yellow[k], smooth_step(0.0f, 0.50f, ocher));
				float color = settings->color[k] * hue * fmaxf(value, 0.35f);

				color *= 1.0f + crumb_there * (0.30f * crumb_tone * crumb_tone - 0.03f);
				color = mix_float(color, stones[k] * (0.80f + 0.40f * stone_tone) * (1.0f + 0.25f * grit), 0.80f * stone_there);
				field->color[index * 3 + k] = color;
			}
			field->height[index] = 0.0060f * broad + 0.0026f * mottle * (0.5f + 0.5f * loose) + 0.0020f * clods * loose + 0.0004f * grit * loose + 0.0009f * crust * (0.25f + loose) + 0.0007f * sweep
				+ fmaxf(crumb_height, stone_height);
			field->roughness[index] = clamp_unit(0.93f - 0.09f * trodden + 0.04f * grit - 0.12f * stone_there);
		}
	}
	bake_light(field, settings->baked_light * 0.35f);
	sharpen_color(field, 1, 1.0f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// A boarded wall (1.2 m): sawn boards side by side up the picture, left to
// the weather for years: silver gray, some browner, their soft wood worn
// from between the year rings so these stand in fine ridges; knots the
// ridges part round, long checks; a dark gap between each two; two nails a
// board at each of the two rails behind. After a photograph

#define WALL_BOARDS 8
#define WALL_BOARD_KNOTS 3
#define WALL_BOARD_CHECKS 4

typedef struct
{
	uint32_t seed;
	float tone;
	float warm;                        // -1 cold gray .. 1 brown
	int knot_count;
	float knots[WALL_BOARD_KNOTS][3];  // across the board (meters from its middle), up the picture (meters), radius (meters)
	float checks[WALL_BOARD_CHECKS][4];  // across (meters from its middle), up, half its length, its width (meters)
} wall_board_t;

static bool make_board_wall(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pitch = meters / (float)WALL_BOARDS;
	uint32_t seed = settings->seed * 3727u + 13u;
	uint32_t draw = seed + 7u;
	wall_board_t boards[WALL_BOARDS];

	for (int b = 0; b < WALL_BOARDS; b++)
	{
		wall_board_t *board = &boards[b];

		board->seed = seed + 1000u + (uint32_t)b * 100u;
		board->tone = 0.91f + 0.18f * drystone_next(&draw);
		board->warm = 2.0f * drystone_next(&draw) - 1.0f;
		board->knot_count = 1 + (int)(drystone_next(&draw) * 2.6f);
		for (int k = 0; k < WALL_BOARD_KNOTS; k++)
		{
			board->knots[k][0] = (drystone_next(&draw) - 0.5f) * pitch * 0.62f;
			board->knots[k][1] = ((float)k + 0.15f + 0.7f * drystone_next(&draw)) / (float)WALL_BOARD_KNOTS * meters;
			// (one big, the others small)
			board->knots[k][2] = k == b % WALL_BOARD_KNOTS ? 0.0095f + 0.0055f * drystone_next(&draw) : 0.0030f + 0.0030f * drystone_next(&draw);
		}
		for (int k = 0; k < WALL_BOARD_CHECKS; k++)
		{
			board->checks[k][0] = (drystone_next(&draw) - 0.5f) * pitch * 0.8f;
			board->checks[k][1] = drystone_next(&draw) * meters;
			board->checks[k][2] = 0.04f + 0.20f * drystone_next(&draw) * drystone_next(&draw);
			board->checks[k][3] = 0.0006f + 0.0013f * drystone_next(&draw) * drystone_next(&draw);
		}
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float px = u * meters;
			float py = v * meters;
			float pixel = meters / (float)size;
			int number = wrap_index((int)floorf(u * (float)WALL_BOARDS), WALL_BOARDS);
			const wall_board_t *board = &boards[number];
			float across = px - (floorf(u * (float)WALL_BOARDS) + 0.5f) * pitch;   // from the board's middle
			float board_v = v + hash_unit(number, 1, seed + 2u);
			float left_edge = -0.5f * pitch + 0.0034f + 0.0016f * tiling_fractal(0.37f, v, 5, 4, 0.55f, board->seed + 1u);
			float right_edge = 0.5f * pitch - 0.0034f + 0.0016f * tiling_fractal(0.71f, v, 5, 4, 0.55f, board->seed + 2u);
			float in = fminf(across - left_edge, right_edge - across);
			float face = smooth_step(-0.5f * pixel, 0.5f * pixel, in);
			float grain_at;
			float rings;
			float ring_wave;
			float ridge;
			float fibers;
			float threads;
			float bands;
			float weather;
			float mottle;
			float grit;
			float worn;
			float knot_core = 0.0f;
			float knot_ring = 0.0f;
			float knot_near = 0.0f;
			float knot_split = 0.0f;
			float check = 0.0f;
			float rust = 0.0f;
			float nail = 0.0f;
			float value;
			float lit;

			board_v -= floorf(board_v);
			// The grain: up the board, winding a little, parted by knots
			grain_at = across + 0.0065f * stretched_noise(u, board_v, 3, 2, 3, board->seed + 3u) + 0.0010f * stretched_noise(u, board_v, 24, 10, 2, board->seed + 4u);
			for (int k = 0; k < board->knot_count; k++)
			{
				float radius = board->knots[k][2];
				float off_x = across - board->knots[k][0];
				float off_y = wrap_difference(board->knots[k][1], py, meters);
				float wobble = 0.8f * tiling_fractal(u, v, 46, 3, 0.55f, board->seed + 5u);
				float out = sqrtf(off_x * off_x + off_y * off_y * 0.80f) / radius * (1.0f + 0.35f * wobble);

				grain_at -= 0.82f * off_x * expf(-(off_x * off_x) / (10.0f * radius * radius) - (off_y * off_y) / (30.0f * radius * radius));
				knot_near = fmaxf(knot_near, expf(-out * out * 0.16f));
				if (out < 3.2f)
				{
					float around = 0.5f + 0.5f * cosf(out * radius / 0.0019f * 2.0f * PI_F + 2.0f * wobble);
					// (split across its heart, a cross)
					float arm = fminf(fabsf(off_x + 0.12f * off_y), fabsf(off_y - 0.15f * off_x)) / fmaxf(0.0005f, 0.7f * pixel);

					knot_core = fmaxf(knot_core, 1.0f - smooth_step(0.80f, 1.05f, out));
					knot_ring = fmaxf(knot_ring, fmaxf(expf(-(out - 1.0f) * (out - 1.0f) * 60.0f), 0.55f * around * around * (1.0f - smooth_step(1.2f, 3.2f, out))));
					knot_split = fmaxf(knot_split, (1.0f - smooth_step(0.5f, 1.4f, arm)) * (1.0f - smooth_step(0.55f, 0.90f, out)) * (radius > 0.007f ? 1.0f : 0.0f));
				}
			}
			for (int k = 0; k < WALL_BOARD_CHECKS; k++)
			{
				float along = wrap_difference(board->checks[k][1], py, meters) / board->checks[k][2];

				if (fabsf(along) < 1.0f)
				{
					// (along the ridges: it parts where they do)
					float open = 0.5f * board->checks[k][3] * powf(1.0f - along * along, 0.7f)
						* (0.5f + 1.0f * fabsf(tiling_noise(0.41f, v, 31, 0, board->seed + 20u + (uint32_t)k)));
					float shown = fmaxf(open, 0.55f * pixel);

					check = fmaxf(check, fminf(open / shown, 1.0f) * (1.0f - smooth_step(0.6f, 1.6f, fabsf(grain_at - board->checks[k][0]) / shown)));
				}
			}
			// The year rings: from 1.5 to 5 mm apart, their late wood
			// standing in a pale rubbed ridge, a thin dark line under it
			rings = grain_at / 0.0040f + 4.6f * stretched_noise(u, board_v, 11, 2, 3, board->seed + 6u) + 1.0f * stretched_noise(u, board_v, 40, 5, 2, board->seed + 7u);
			ring_wave = rings - floorf(rings);
			ridge = expf(-(ring_wave - 0.55f) * (ring_wave - 0.55f) * 26.0f) - 1.1f * expf(-(ring_wave - 0.90f) * (ring_wave - 0.90f) * 130.0f)
				- 0.55f * expf(-(ring_wave + 0.10f) * (ring_wave + 0.10f) * 130.0f);
			// (here worn deep, there hardly)
			worn = smooth_step(-0.22f, 0.45f, stretched_noise(u, board_v, 26, 6, 4, board->seed + 8u) + 0.25f * staggered_noise(board_v, u, 40, 110, 2, board->seed + 19u))
				* (0.55f + 0.45f * hash_unit((int)floorf(rings) & 255, 3, board->seed + 18u));
			fibers = staggered_noise(board_v, u + 0.6f * (grain_at - across) / meters, 9, 190, 3, board->seed + 9u);
			threads = staggered_noise(board_v, u + 0.6f * (grain_at - across) / meters, 34, 560, 2, board->seed + 10u);
			bands = stretched_noise(u, board_v, 26, 2, 3, board->seed + 11u);
			weather = tiling_fractal(u, v, 5, 5, 0.60f, seed + 12u);
			mottle = tiling_fractal(u, v, 28, 4, 0.62f, seed + 13u);
			grit = tiling_fractal(u, v, 430, 2, 0.9f, seed + 14u);
			// The nails, their rust run down the wall (up the picture)
			for (int row = 0; row < 2; row++)
			{
				for (int n = 0; n < 2; n++)
				{
					float off_x = across - ((n == 0 ? -0.21f : 0.20f) + 0.05f * (hash_unit(number, row * 2 + n, seed + 15u) - 0.5f)) * pitch;
					float off_y = wrap_difference(((row == 0 ? 0.195f : 0.68f) + 0.008f * (hash_unit(number, row * 2 + n, seed + 16u) - 0.5f)) * meters, py, meters);
					float length = 0.022f + 0.040f * hash_unit(number, row * 2 + n, seed + 17u);
					float wide = 0.0021f + 0.0013f * hash_unit(number, row * 2 + n, seed + 18u) + 0.0005f * threads;

					nail = fmaxf(nail, 1.0f - smooth_step(0.0024f, 0.0024f + 1.5f * pixel, sqrtf(off_x * off_x + off_y * off_y)));
					if (off_y < 0.0f)
					{
						rust = fmaxf(rust, expf(-(off_x * off_x) / (wide * wide)) * powf(fmaxf(1.0f + off_y / length, 0.0f), 1.3f));
					}
					rust = fmaxf(rust, 0.7f * expf(-(off_x * off_x + off_y * off_y) / (0.0045f * 0.0045f)));
				}
			}
			value = board->tone * (1.0f + (0.03f + 0.24f * worn) * ridge * (1.0f - knot_core) + 0.18f * fibers + 0.24f * threads + 0.10f * bands + 0.11f * weather + 0.08f * mottle + 0.11f * grit);
			lit = smooth_step(0.0f, 0.004f, in);
			for (int k = 0; k < 3; k++)
			{
				static const float cold[3] = { 0.970f, 0.998f, 1.025f };
				static const float brown[3] = { 1.030f, 1.00f, 0.955f };
				static const float core[3] = { 0.94f, 0.90f, 0.82f };
				static const float rusty[3] = { 0.47f, 0.31f, 0.19f };
				static const float gap[3] = { 0.050f, 0.048f, 0.046f };
				float hue = mix_float(cold[k], brown[k], smooth_step(-0.55f, 0.60f, 0.45f * board->warm + 0.55f * weather + 0.45f * bands + 0.25f * fibers));
				float color = settings->color[k] * hue * fmaxf(value, 0.3f);

				color *= mix_float(1.0f, 0.95f, knot_near) * mix_float(1.0f, core[k], knot_core);
				color *= (1.0f - 0.27f * knot_ring) * (1.0f - 0.52f * knot_split) * (1.0f - 0.66f * check);
				color = mix_float(color, rusty[k] * (1.0f + 0.4f * threads), 0.72f * rust);
				color *= 1.0f - 0.88f * nail;
				color *= 0.70f + 0.30f * lit;
				field->color[index * 3 + k] = mix_float(gap[k], color, face);
			}
			field->height[index] = face * (0.0100f + 0.0020f * lit + 0.00042f * worn * ridge + 0.00016f * fibers + 0.00008f * threads - 0.0018f * check - 0.0006f * knot_split
				- 0.0003f * knot_ring - 0.0006f * nail);
			field->roughness[index] = mix_float(0.95f, clamp_unit(0.80f + 0.06f * grit - 0.05f * worn * ridge + 0.08f * check - 0.15f * nail), face);
		}
	}
	bake_light(field, settings->baked_light * 0.12f);
	sharpen_color(field, 1, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------
// A ceiling's boards (2 m): sawn, never planed, laid close, their widths
// not quite alike; indoors, so dry and smoked, not weathered: some brown,
// some gone gray; the saw's arcs across them, plain on some and hardly
// there on others; a butt joint here and there, small round headed nails;
// a few knots. After a photograph

#define CEILING_BOARDS 10

typedef struct
{
	uint32_t seed;
	float left;                        // its left edge (meters)
	float width;                       // meters
	float gray;                        // 0 brown .. 1 gray
	float tone;
	float joint;                       // where its butt joint is, up the picture (meters; below 0: none)
	float sawn;                        // how plain the saw's marks are (0..1)
	float saw_tilt;                    // how far they lean (meters over its width)
	float saw_bow;                     // and bow (meters)
	float knot_x;                      // a knot, from its left edge, and up the picture (meters)
	float knot_y;
	float knot_radius;                 // meters (0: none)
	float nail_x;                      // a lone nail (meters, as the knot)
	float nail_y;
} ceiling_board_t;

static bool make_ceiling_boards(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel = meters / (float)size;
	uint32_t seed = settings->seed * 2909u + 41u;
	uint32_t draw = seed + 3u;
	ceiling_board_t boards[CEILING_BOARDS];
	float total = 0.0f;

	for (int b = 0; b < CEILING_BOARDS; b++)
	{
		ceiling_board_t *board = &boards[b];
		float pick = drystone_next(&draw);

		board->seed = seed + 500u + (uint32_t)b * 100u;
		board->width = 0.86f + 0.28f * drystone_next(&draw);
		total += board->width;
		// (brown and gray in turns, but not strictly)
		board->gray = (b & 1) == (pick < 0.78f ? 1 : 0) ? 0.72f + 0.28f * drystone_next(&draw) : 0.30f * drystone_next(&draw);
		board->tone = 0.92f + 0.16f * drystone_next(&draw);
		// (a joint on four in ten, never on two neighbors)
		board->joint = b % 5 == 1 || b % 5 == 3 ? ((float)((b * 3) % CEILING_BOARDS) + 0.2f + 0.6f * drystone_next(&draw)) / (float)CEILING_BOARDS * meters : -1.0f;
		board->sawn = drystone_next(&draw);
		board->sawn = 0.18f + 0.82f * board->sawn * sqrtf(board->sawn);
		board->saw_tilt = (drystone_next(&draw) - 0.5f) * 0.050f;
		board->saw_bow = (0.006f + 0.022f * drystone_next(&draw)) * (b % 3 == 0 ? -1.0f : 1.0f);
		board->knot_radius = drystone_next(&draw) < 0.5f ? 0.015f + 0.010f * drystone_next(&draw) : 0.0f;
		board->knot_x = 0.28f + 0.44f * drystone_next(&draw);
		board->knot_y = drystone_next(&draw) * meters;
		board->nail_x = 0.18f + 0.64f * drystone_next(&draw);
		board->nail_y = drystone_next(&draw) * meters;
	}
	{
		float at = 0.0f;

		for (int b = 0; b < CEILING_BOARDS; b++)
		{
			boards[b].width *= meters / total;
			boards[b].left = at;
			at += boards[b].width;
			boards[b].knot_x *= boards[b].width;
			boards[b].nail_x *= boards[b].width;
		}
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float px = u * meters;
			float py = v * meters;
			int number = 0;
			const ceiling_board_t *board;
			float across;
			float board_v;
			float half_gap;
			float in;
			float face;
			float edge;
			float grain_at;
			float rings;
			float ring_wave;
			float ridge;
			float fibers;
			float threads;
			float bands;
			float clouds;
			float mottle;
			float grit;
			float saw_at;
			float saw_wave;
			float saw_line;
			float saw_shown;
			float knot_core = 0.0f;
			float knot_ring = 0.0f;
			float knot_near = 0.0f;
			float knot_split = 0.0f;
			float nail = 0.0f;
			float nail_lit = 0.0f;
			float nail_dome = 0.0f;
			float nail_shade = 0.0f;
			float value;

			while (number < CEILING_BOARDS - 1 && px >= boards[number + 1].left)
			{
				number++;
			}
			board = &boards[number];
			across = px - board->left;
			// (each its own stretch of wood)
			board_v = v + hash_unit(number, 1, seed + 2u);
			board_v -= floorf(board_v);
			half_gap = 0.0011f + 0.0005f * tiling_fractal(0.5f, v, 9, 3, 0.55f, board->seed + 1u);
			in = fminf(across, board->width - across) - half_gap;
			if (board->joint >= 0.0f)
			{
				float to_joint = wrap_difference(board->joint, py, meters) + 0.0007f * tiling_fractal(u, 0.5f, 60, 3, 0.6f, board->seed + 2u);

				in = fminf(in, fabsf(to_joint) - 0.0009f);
			}
			face = smooth_step(-0.6f * pixel, 0.6f * pixel, in);
			edge = smooth_step(0.0f, 0.0045f, in);
			grain_at = across + 0.010f * stretched_noise(u, board_v, 4, 2, 3, board->seed + 3u) + 0.0012f * stretched_noise(u, board_v, 40, 12, 2, board->seed + 4u);
			if (board->knot_radius > 0.0f)
			{
				float radius = board->knot_radius;
				float off_x = across - board->knot_x;
				float off_y = wrap_difference(board->knot_y, py, meters);
				float wobble = tiling_fractal(u, v, 50, 3, 0.55f, board->seed + 5u);
				float out = sqrtf(off_x * off_x + off_y * off_y * 0.70f) / radius * (1.0f + 0.35f * wobble);

				grain_at -= 0.80f * off_x * expf(-(off_x * off_x) / (9.0f * radius * radius) - (off_y * off_y) / (28.0f * radius * radius));
				knot_near = expf(-out * out * 0.14f);
				if (out < 3.4f)
				{
					float around = 0.5f + 0.5f * cosf(out * radius / 0.0034f * 2.0f * PI_F + 2.5f * wobble);
					float angle = atan2f(off_y, off_x) + 0.6f * wobble;
					float star = fabsf(sinf(1.5f * angle)) * out * radius + 0.0010f * smooth_step(0.2f, 1.0f, out);

					knot_core = 1.0f - smooth_step(0.65f, 1.05f, out);
					knot_ring = 0.75f * around * around * smooth_step(0.5f, 1.0f, out) * (1.0f - smooth_step(1.3f, 3.4f, out)) * smooth_step(-0.35f, 0.3f, tiling_fractal(u, v, 70, 3, 0.6f, board->seed + 6u));
					knot_split = (1.0f - smooth_step(0.0005f, 0.0013f + pixel, star)) * (1.0f - smooth_step(0.7f, 1.2f, out));
				}
			}
			rings = grain_at / 0.0082f + 6.0f * stretched_noise(u, board_v, 16, 2, 3, board->seed + 7u) + 0.8f * stretched_noise(u, board_v, 60, 7, 2, board->seed + 8u);
			ring_wave = rings - floorf(rings);
			ridge = expf(-(ring_wave - 0.5f) * (ring_wave - 0.5f) * 18.0f) - 0.8f * expf(-(ring_wave - 0.88f) * (ring_wave - 0.88f) * 90.0f);
			fibers = staggered_noise(board_v, u + 0.6f * (grain_at - across) / meters, 12, 240, 3, board->seed + 9u);
			threads = staggered_noise(board_v, u + 0.6f * (grain_at - across) / meters, 50, 640, 2, board->seed + 10u);
			bands = stretched_noise(u, board_v, 34, 3, 3, board->seed + 11u);
			clouds = tiling_fractal(u, board_v, 9, 5, 0.60f, board->seed + 12u);
			mottle = tiling_fractal(u, v, 44, 4, 0.62f, seed + 13u);
			grit = tiling_fractal(u, v, 480, 2, 0.9f, seed + 14u);
			// The saw's arcs: its teeth's scores across the board, one feed
			// apart, not all as deep; torn fibers stand pale along them
			{
				float t = across / board->width - 0.5f;

				saw_at = (py + board->saw_tilt * t + board->saw_bow * (4.0f * t * t) + 0.0012f * tiling_fractal(u, v, 24, 3, 0.55f, board->seed + 15u)) / meters * 124.0f;
				saw_wave = saw_at - floorf(saw_at);
				saw_line = hash_unit(wrap_index((int)floorf(saw_at), 124), 1, board->seed + 16u);
				saw_shown = board->sawn * smooth_step(-0.30f, 0.40f, clouds + 0.5f * bands) * (0.25f + 0.75f * saw_line) * smooth_step(-0.50f, 0.25f, staggered_noise(u, v, 60, 124, 2, board->seed + 17u));
				saw_wave = expf(-(saw_wave - 0.35f) * (saw_wave - 0.35f) * 60.0f) - 0.9f * expf(-(saw_wave - 0.62f) * (saw_wave - 0.62f) * 90.0f);
			}
			// The nails: two by a joint, on its one side; a lone one
			for (int n = 0; n < 3; n++)
			{
				float radius = 0.0052f + 0.0010f * hash_unit(number, n, seed + 18u);
				float at_x = n == 2 ? board->nail_x : board->width * (n == 0 ? 0.15f : 0.85f) + 0.004f * (hash_unit(number, n, seed + 19u) - 0.5f);
				float at_y = n == 2 ? board->nail_y : board->joint - 0.026f + 0.006f * (hash_unit(number, n, seed + 20u) - 0.5f);
				float off_x = across - at_x;
				float off_y = wrap_difference(at_y, py, meters);
				float out = sqrtf(off_x * off_x + off_y * off_y) / radius;

				if (n < 2 && board->joint < 0.0f)
				{
					continue;
				}
				if (out < 2.2f)
				{
					float head = 1.0f - smooth_step(1.0f - pixel / radius, 1.0f + 0.5f * pixel / radius, out);

					nail_shade = fmaxf(nail_shade, 1.0f - smooth_step(0.9f, 1.9f, out));
					if (head > nail)
					{
						nail = head;
						nail_dome = sqrtf(fmaxf(1.0f - out * out, 0.0f));
						nail_lit = -(off_x + off_y) / radius;
					}
				}
			}
			value = board->tone * (1.0f + 0.075f * ridge * (0.35f + 0.9f * smooth_step(-0.3f, 0.4f, stretched_noise(u, board_v, 30, 5, 3, board->seed + 21u))) * (1.0f - knot_core) + 0.14f * fibers + 0.17f * threads + 0.09f * bands + 0.17f * clouds + 0.10f * mottle + 0.13f * grit
				+ 0.32f * saw_wave * saw_shown);
			for (int k = 0; k < 3; k++)
			{
				static const float brown[3] = { 0.505f, 0.372f, 0.258f };
				static const float gray[3] = { 0.420f, 0.360f, 0.305f };
				static const float core[3] = { 0.84f, 0.80f, 0.75f };
				static const float iron[3] = { 0.340f, 0.245f, 0.205f };
				float hue = clamp_unit(board->gray + 0.55f * clouds + 0.20f * bands);
				float color = mix_float(brown[k], gray[k], hue) * fmaxf(value, 0.3f);

				color *= mix_float(1.0f, 0.91f, knot_near) * mix_float(1.0f, core[k], knot_core);
				color *= (1.0f - 0.32f * knot_ring) * (1.0f - 0.50f * knot_split);
				color *= 1.0f - 0.35f * nail_shade * (1.0f - nail);
				color = mix_float(color, iron[k] * (0.85f + 0.22f * nail_lit + 0.20f * nail_dome + 0.25f * grit), nail);
				color *= 0.66f + 0.34f * edge;
				field->color[index * 3 + k] = color * mix_float(0.30f, 1.0f, face);
			}
			field->height[index] = face * (0.0060f + 0.0014f * edge) + 0.00022f * ridge + 0.00014f * fibers + 0.00008f * threads + 0.00055f * saw_wave * saw_shown
				- 0.0006f * knot_split - 0.0002f * knot_ring + 0.0018f * nail * nail_dome + 0.0008f * clouds;
			field->roughness[index] = clamp_unit(0.80f + 0.06f * grit - 0.04f * ridge - 0.18f * nail);
		}
	}
	bake_light(field, settings->baked_light * 0.12f);
	sharpen_color(field, 1, 1.0f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// A field stone's face (0.8 m; a well's rim, a footing's boulders): rolled
// and rained on for ages, no edges left: shallow dents, the grain standing
// out sandy, hairline cracks, pits, their dirt; lichen in small gray green
// rosettes, crumbs of olive moss. After a photograph

#define STONE_CRACKS 5
#define STONE_LICHENS 26

static bool make_field_stone(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel = meters / (float)size;
	uint32_t seed = settings->seed * 3301u + 61u;
	uint32_t draw = seed + 9u;
	float cracks[STONE_CRACKS][5];
	float lichens[STONE_LICHENS][4];
	int lichen_count = (int)roundf((float)STONE_LICHENS * (settings->moss >= 0.0f ? clamp_unit(settings->moss) : 0.45f));

	// (their middles, in shares of the picture; direction, half length and
	// width in meters)
	for (int k = 0; k < STONE_CRACKS; k++)
	{
		cracks[k][0] = drystone_next(&draw);
		cracks[k][1] = ((float)k + drystone_next(&draw)) / (float)STONE_CRACKS;
		cracks[k][2] = -0.55f + 0.7f * (drystone_next(&draw) - 0.5f);
		cracks[k][3] = 0.10f + 0.16f * drystone_next(&draw);
		cracks[k][4] = 0.00026f + 0.00026f * drystone_next(&draw);
	}
	for (int k = 0; k < STONE_LICHENS; k++)
	{
		float pick = drystone_next(&draw);

		lichens[k][0] = drystone_next(&draw);
		lichens[k][1] = drystone_next(&draw);
		lichens[k][2] = 0.009f + 0.019f * pick * pick;
		lichens[k][3] = drystone_next(&draw);
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float swell = tiling_fractal(u, v, 5, 3, 0.55f, seed + 1u);
			float lean_u = u + 0.012f * tiling_noise(u, v, 7, 0, seed + 2u);
			float dents = stretched_noise(lean_u, v, 9, 14, 3, seed + 3u);
			// (the same a little up and to the left: which side of a dent
			// faces the light)
			float dents_lit = stretched_noise(lean_u - 0.010f, v - 0.010f, 9, 14, 3, seed + 3u);
			float dent_light = fminf(fmaxf((dents - dents_lit) * 2.6f, -1.0f), 1.0f);
			float hollow = smooth_step(0.05f, 0.55f, -dents);
			float mottle = tiling_fractal(u, v, 22, 4, 0.60f, seed + 4u);
			float warm = tiling_fractal(u, v, 6, 5, 0.60f, seed + 5u);
			float coarse = tiling_fractal(u, v, 90, 3, 0.70f, seed + 6u);
			float grit = tiling_fractal(u, v, 400, 2, 0.9f, seed + 7u);
			cells_t grain = tiling_cells(u + 0.0007f * coarse, v, (int)fmaxf(roundf(meters / 0.0016f), 32.0f), 0.95f, seed + 8u);
			float grain_tone = hash_unit(grain.cell_x, grain.cell_y, seed + 9u);
			float grain_dome = fmaxf(1.0f - 1.6f * grain.nearest * grain.nearest, 0.0f);
			cells_t pit_cell = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.019f), 8.0f), 0.95f, seed + 10u);
			float pit_size = 0.035f + 0.13f * powf(hash_unit(pit_cell.cell_x, pit_cell.cell_y, seed + 11u), 3.0f);
			float pit = hash_unit(pit_cell.cell_x, pit_cell.cell_y, seed + 12u) < 0.10f
				? 1.0f - smooth_step(0.5f, 1.15f, pit_cell.nearest / pit_size * (1.0f + 0.5f * coarse + 0.4f * grit)) : 0.0f;
			float crack = 0.0f;
			float crack_near = 0.0f;
			float lichen = 0.0f;
			float lichen_tone = 0.5f;
			float lichen_dome = 0.0f;
			float lichen_shade = 0.0f;
			float moss;
			float value;

			for (int k = 0; k < STONE_CRACKS; k++)
			{
				float off_x = wrap_difference(cracks[k][0], u, 1.0f) * meters;
				float off_y = wrap_difference(cracks[k][1], v, 1.0f) * meters;
				float along = off_x * cosf(cracks[k][2]) + off_y * sinf(cracks[k][2]);
				float aside = -off_x * sinf(cracks[k][2]) + off_y * cosf(cracks[k][2]);
				float share = along / cracks[k][3];

				if (fabsf(share) < 1.0f)
				{
					float line = 0.030f * cell_noise(along * 11.0f + 64.0f, 0.5f, 4096, seed + 300u + (uint32_t)k) + 0.0065f * cell_noise(along * 42.0f + 64.0f, 0.5f, 4096, seed + 310u + (uint32_t)k)
						+ 0.0014f * cell_noise(along * 190.0f + 64.0f, 0.5f, 4096, seed + 320u + (uint32_t)k);
					float open = cracks[k][4] * powf(1.0f - share * share, 0.6f) * (0.35f + 1.1f * fabsf(cell_noise(along * 70.0f + 64.0f, 0.5f, 4096, seed + 330u + (uint32_t)k)));
					float shown = fmaxf(open, 0.55f * pixel);
					float from = fabsf(aside - line);

					crack = fmaxf(crack, fminf(open / shown, 1.0f) * (1.0f - smooth_step(0.6f, 1.6f, from / shown)));
					crack_near = fmaxf(crack_near, expf(-from / 0.0030f) * (1.0f - share * share));
				}
			}
			// The lichen: a rosette of small lobes, each a scale lying on
			// the next, thinner in its old middle
			for (int k = 0; k < lichen_count; k++)
			{
				float off_x = wrap_difference(lichens[k][0], u, 1.0f) * meters;
				float off_y = wrap_difference(lichens[k][1], v, 1.0f) * meters;
				float out = sqrtf(off_x * off_x + off_y * off_y) / lichens[k][2] + 0.75f * mottle + 0.45f * coarse;

				if (out < 1.25f)
				{
					cells_t lobe = tiling_cells(u + 0.0052f * tiling_fractal(u, v, 170, 2, 0.6f, seed + 43u), v + 0.0052f * tiling_fractal(u, v, 170, 2, 0.6f, seed + 44u),
						(int)fmaxf(roundf(meters / 0.0046f), 32.0f), 0.95f, seed + 40u);
					float there = hash_unit(lobe.cell_x, lobe.cell_y, seed + 41u);
					float keep = 1.35f - 0.95f * fmaxf(out, 0.0f);

					if (there < keep)
					{
						float shape = 1.0f - smooth_step(0.56f, 0.76f, lobe.nearest * (1.0f + 0.35f * grit));

						lichen_shade = fmaxf(lichen_shade, 1.0f - smooth_step(0.45f, 0.95f, lobe.nearest));
						if (shape > lichen)
						{
							lichen = shape;
							lichen_tone = 0.6f * hash_unit(lobe.cell_x, lobe.cell_y, seed + 42u) + 0.4f * lichens[k][3];
							lichen_dome = 1.0f - lobe.nearest;
						}
					}
				}
			}
			moss = smooth_step(0.46f, 0.66f, tiling_fractal(u, v, 34, 4, 0.62f, seed + 13u) + 0.30f * hollow + 0.18f * crack_near + 0.25f * warm) * smooth_step(-0.4f, 0.3f, grit + coarse);
			value = 1.0f + 0.13f * dent_light - 0.17f * hollow + 0.08f * swell + 0.10f * mottle + 0.15f * coarse + 0.20f * grit + 0.17f * (grain_tone - 0.5f) + 0.12f * (grain_dome - 0.5f);
			value *= 1.0f - 0.16f * crack_near;
			for (int k = 0; k < 3; k++)
			{
				static const float buff[3] = { 1.018f, 1.000f, 0.970f };
				static const float cold[3] = { 0.990f, 1.000f, 1.010f };
				static const float dirt[3] = { 0.300f, 0.262f, 0.195f };
				static const float moss_color[3] = { 0.385f, 0.365f, 0.235f };
				static const float pale_lichen[3] = { 0.735f, 0.750f, 0.655f };
				static const float green_lichen[3] = { 0.540f, 0.560f, 0.445f };
				float color = settings->color[k] * mix_float(cold[k], buff[k], smooth_step(-0.4f, 0.4f, warm + 0.4f * coarse)) * fmaxf(value, 0.3f);

				// (one grain in nine its own mineral: rusty, white, dark)
				color *= grain_tone > 0.94f ? 1.09f : (grain_tone < 0.05f ? (k == 0 ? 0.90f : (k == 1 ? 0.85f : 0.79f)) : 1.0f);
				color = mix_float(color, moss_color[k] * (1.0f + 0.5f * grit + 0.5f * coarse), 0.55f * moss);
				color = mix_float(color, dirt[k], 0.78f * pit);
				color = mix_float(color, dirt[k], 0.72f * crack);
				color *= 1.0f - 0.38f * lichen_shade * (1.0f - lichen);
				color = mix_float(color, mix_float(green_lichen[k], pale_lichen[k], lichen_tone) * (0.78f + 0.34f * lichen_dome) * (1.0f + 0.20f * grit), 0.88f * lichen);
				field->color[index * 3 + k] = color;
			}
			field->height[index] = 0.0060f * swell + 0.0034f * dents + 0.0010f * mottle + 0.0004f * coarse + 0.00020f * grit + 0.00022f * grain_dome - 0.0016f * pit
				- 0.0016f * crack + 0.0007f * lichen * (0.5f + lichen_dome) + 0.0003f * moss;
			field->roughness[index] = clamp_unit(0.86f + 0.05f * grit + 0.06f * pit + 0.05f * lichen);
		}
	}
	bake_light(field, settings->baked_light * 0.12f);
	sharpen_color(field, 1, 1.0f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Rusty iron (0.5 m; hoops, brackets, an old lid): iron rained on for years.
// Rust over nearly all of it, in crusts: orange powder, brown, dark brown
// where it is oldest; thin flakes of it lifted, their edges broken, the
// layer under them; blisters, pits; the last of the smooth dark iron in
// patches, eaten from their edges

static bool make_rusty_iron(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	uint32_t seed = settings->seed * 2707u + 71u;

	field->metal = malloc((size_t)size * (size_t)size * sizeof(float));
	if (field->metal == NULL)
	{
		return false;
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float broad = tiling_fractal(u, v, 4, 5, 0.58f, seed + 1u);
			float age = tiling_fractal(u, v, 6, 5, 0.62f, seed + 2u);
			float mottle = tiling_fractal(u, v, 24, 5, 0.66f, seed + 3u);
			float crumbs = tiling_fractal(u, v, 95, 4, 0.72f, seed + 4u);
			float grit = tiling_fractal(u, v, 420, 2, 0.9f, seed + 5u);
			float warp = tiling_fractal(u, v, 30, 4, 0.62f, seed + 6u);
			// The last of the iron: where the rust came latest
			float left = broad + 0.38f * mottle + 0.16f * crumbs - 0.22f;
			float iron = smooth_step(-0.01f, 0.15f, left + 0.16f * grit + 0.10f * crumbs);
			// Two layers of flakes over the rest: each gone in patches, its
			// edge a small step
			float flake_low = tiling_fractal(u + 0.010f * warp, v + 0.010f * mottle, 13, 5, 0.60f, seed + 7u) + 0.10f;
			float flake_high = tiling_fractal(u + 0.012f * mottle, v + 0.012f * warp, 18, 5, 0.62f, seed + 8u) - 0.10f;
			float low = smooth_step(0.0f, 0.030f, flake_low);
			float high = smooth_step(0.0f, 0.030f, flake_high) * low;
			// (a flake's lip pale and lifted, its foot in shade)
			float lip = fmaxf(low * (1.0f - smooth_step(0.030f, 0.085f, flake_low)), high * (1.0f - smooth_step(0.030f, 0.085f, flake_high)));
			float foot = fmaxf((1.0f - low) * smooth_step(-0.070f, 0.0f, flake_low), low * (1.0f - high) * smooth_step(-0.060f, 0.0f, flake_high));
			// Blisters, a few millimeters, some broken open
			cells_t bubble = tiling_cells(u + 0.003f * warp, v + 0.003f * mottle, 74, 0.95f, seed + 9u);
			float bubble_size = 0.16f + 0.26f * hash_unit(bubble.cell_x, bubble.cell_y, seed + 10u);
			float bubble_out = bubble.nearest / bubble_size * (1.0f + 0.35f * crumbs);
			bool bubble_there = hash_unit(bubble.cell_x, bubble.cell_y, seed + 11u) < 0.20f + 0.5f * age;
			bool bubble_open = hash_unit(bubble.cell_x, bubble.cell_y, seed + 12u) < 0.35f;
			float blister = bubble_there && !bubble_open ? sqrtf(fmaxf(1.0f - bubble_out * bubble_out, 0.0f)) : 0.0f;
			float pit = bubble_there && bubble_open ? 1.0f - smooth_step(0.45f, 0.95f, bubble_out) : 0.0f;
			float fine_pit = smooth_step(0.38f, 0.56f, tiling_fractal(u, v, 120, 2, 0.6f, seed + 13u));
			float dark = smooth_step(-0.30f, 0.45f, age + 0.45f * mottle);
			float powder = smooth_step(0.05f, 0.50f, tiling_fractal(u, v, 9, 5, 0.62f, seed + 14u) + 0.35f * crumbs);
			float rust_value = 1.0f + 0.22f * mottle + 0.44f * crumbs + 0.30f * grit + 0.30f * lip - 0.42f * foot + 0.14f * blister - 0.50f * pit - 0.22f * fine_pit;
			float iron_value = 1.0f + 0.14f * mottle + 0.18f * crumbs + 0.26f * grit - 0.30f * fine_pit;

			for (int k = 0; k < 3; k++)
			{
				static const float orange[3] = { 0.475f, 0.280f, 0.150f };
				static const float brown[3] = { 0.335f, 0.200f, 0.125f };
				static const float deep[3] = { 0.240f, 0.155f, 0.115f };
				static const float dust[3] = { 0.590f, 0.375f, 0.200f };
				static const float metal[3] = { 0.228f, 0.180f, 0.142f };
				float rust = dark < 0.5f ? mix_float(orange[k], brown[k], 2.0f * dark) : mix_float(brown[k], deep[k], 2.0f * dark - 1.0f);

				// (the layer under a flake is fresher)
				rust = mix_float(rust, orange[k], 0.40f * (1.0f - low));
				rust = mix_float(rust, dust[k], 0.38f * powder);
				rust *= fmaxf(rust_value, 0.25f);
				field->color[index * 3 + k] = mix_float(rust, mix_float(metal[k], brown[k], 0.18f + 0.55f * smooth_step(-0.1f, 0.35f, mottle + 0.6f * crumbs)) * fmaxf(iron_value, 0.3f), iron);
			}
			field->height[index] = (1.0f - iron) * (0.00070f * low + 0.00060f * high + 0.00025f * lip + 0.00110f * blister - 0.00090f * pit + 0.00045f * crumbs + 0.00016f * grit)
				+ 0.0012f * age + 0.00035f * mottle - 0.00030f * fine_pit;
			field->roughness[index] = mix_float(clamp_unit(0.90f + 0.05f * grit), clamp_unit(0.60f + 0.18f * crumbs + 0.12f * grit), iron);
			// (rust is no metal; what iron is left is, dulled)
			field->metal[index] = clamp_unit(0.6f * iron * (1.0f - 0.7f * fine_pit));
		}
	}
	bake_light(field, settings->baked_light * 0.30f);
	sharpen_color(field, 1, 1.1f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Sailcloth (1.68 m; a mill's sails): coarse linen, woven thread over
// thread, lengths of it sewn together side by side, patched with older,
// browner cloth; creased, stained by rain and rust, rubbed pale, a few
// threads pulled. After a photograph

#define SAIL_THREADS 232
#define SAIL_SEAMS 4
#define SAIL_PATCHES 3
#define SAIL_TEARS 9
#define SAIL_STAINS 18

typedef struct
{
	float height;                      // 0 between the threads .. 1 a thread's crown
	float tone;                        // about 1
	float gap;                         // 0..1: the hole where four threads meet
} weave_t;

// A plain weave at a, b (in threads across and down): one thread over, the
// next under; each with its own tone, thicker and thinner along itself
static weave_t weave_sample(float a, float b, int period, uint32_t seed)
{
	weave_t weave;
	int i = (int)floorf(a);
	int j = (int)floorf(b);
	float fa = a - (float)i - 0.5f;
	float fb = b - (float)j - 0.5f;
	int warp = wrap_index(i, period);
	int weft = wrap_index(j, period);
	bool warp_over = ((warp + weft) & 1) == 0;
	float across = warp_over ? fa : fb;
	float along = warp_over ? fb : fa;
	float slub = cell_noise(((float)(warp_over ? warp : weft) + 0.5f) * 1.0f, (warp_over ? b : a) / 9.0f, 65536, seed + (warp_over ? 1u : 2u));
	float half = 0.44f + 0.07f * slub;
	float crown = fmaxf(1.0f - (across / half) * (across / half), 0.0f);
	float arch = cosf(along * PI_F);
	float own = hash_unit(warp_over ? warp : weft, warp_over ? 1 : 2, seed + 3u);
	// (twisted from strands: fine slanting lines on it)
	float twist = sinf((along * 2.2f + across * 3.4f) * 2.0f * PI_F);

	weave.height = powf(crown, 0.7f) * (0.72f + 0.28f * arch);
	weave.gap = smooth_step(0.24f, 0.46f, fabsf(fa)) * smooth_step(0.24f, 0.46f, fabsf(fb));
	weave.tone = (0.94f + 0.12f * own) * (1.0f + 0.09f * twist * crown + 0.08f * slub) * (warp_over ? 0.965f : 1.035f);
	return weave;
}

// A stitch: a thread from end to end, at dx, dy from its middle (meters):
// how much of the point it covers, and how high it stands (0..1)
static float stitch_cover(float dx, float dy, float angle, float half_length, float half_width, float pixel, float *crown_out)
{
	float along = dx * cosf(angle) + dy * sinf(angle);
	float across = -dx * sinf(angle) + dy * cosf(angle);
	float beyond = fmaxf(fabsf(along) - (half_length - half_width), 0.0f);
	float from = sqrtf(across * across + beyond * beyond);

	*crown_out = sqrtf(fmaxf(1.0f - (from / half_width) * (from / half_width), 0.0f));
	return 1.0f - smooth_step(half_width - 0.5f * pixel, half_width + 0.5f * pixel, from);
}

static bool make_sailcloth(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel = meters / (float)size;
	uint32_t seed = settings->seed * 2503u + 83u;
	uint32_t draw = seed + 13u;
	float patches[SAIL_PATCHES][6];
	float tears[SAIL_TEARS][4];
	float stains[SAIL_STAINS][5];

	// (a patch: its middle in shares of the picture, half its size in
	// meters, its turn, how brown it is)
	for (int k = 0; k < SAIL_PATCHES; k++)
	{
		patches[k][0] = ((float)((k * 2 + 1) % SAIL_PATCHES) + 0.25f + 0.5f * drystone_next(&draw)) / (float)SAIL_PATCHES;
		patches[k][1] = ((float)k + 0.2f + 0.6f * drystone_next(&draw)) / (float)SAIL_PATCHES;
		patches[k][2] = (k == 1 ? 0.060f : 0.105f) + 0.080f * drystone_next(&draw);
		patches[k][3] = (k == 1 ? 0.055f : 0.080f) + 0.050f * drystone_next(&draw);
		patches[k][4] = (drystone_next(&draw) - 0.5f) * 0.26f;
		patches[k][5] = drystone_next(&draw);
	}
	for (int k = 0; k < SAIL_TEARS; k++)
	{
		tears[k][0] = drystone_next(&draw);
		tears[k][1] = ((float)k + drystone_next(&draw)) / (float)SAIL_TEARS;
		tears[k][2] = 0.018f + 0.050f * drystone_next(&draw);
		tears[k][3] = (drystone_next(&draw) - 0.5f) * 0.5f;
	}
	// (a stain: its middle, how wide, how long it ran, what of)
	for (int k = 0; k < SAIL_STAINS; k++)
	{
		stains[k][0] = drystone_next(&draw);
		stains[k][1] = drystone_next(&draw);
		stains[k][2] = 0.030f + 0.080f * drystone_next(&draw);
		stains[k][3] = 0.050f + 0.200f * drystone_next(&draw);
		stains[k][4] = drystone_next(&draw);
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			// Its folds: long and low, across it mostly; which side of
			// each faces the light
			float folds = stretched_noise(u, v, 4, 7, 4, seed + 1u);
			float folds_lit = stretched_noise(u - 0.006f, v - 0.012f, 4, 7, 4, seed + 1u);
			float fold_light = fminf(fmaxf((folds - folds_lit) * 3.6f, -1.0f), 1.0f);
			float clouds = tiling_fractal(u, v, 6, 5, 0.60f, seed + 2u);
			float mottle = tiling_fractal(u, v, 26, 4, 0.62f, seed + 3u);
			float fuzz = tiling_fractal(u, v, 380, 2, 0.9f, seed + 4u);
			// The threads not quite straight
			float pull_u = 0.0022f * tiling_fractal(u, v, 7, 3, 0.5f, seed + 5u);
			float pull_v = 0.0030f * tiling_fractal(u, v, 6, 3, 0.5f, seed + 6u);
			weave_t weave = weave_sample((u + pull_u) * (float)SAIL_THREADS, (v + pull_v) * (float)SAIL_THREADS, SAIL_THREADS, seed + 7u);
			float rubbed = smooth_step(0.14f, 0.66f, tiling_fractal(u, v, 4, 3, 0.50f, seed + 8u) + 0.22f * mottle + 0.34f * fuzz);
			float dirt = smooth_step(0.05f, 0.60f, tiling_fractal(u, v, 7, 5, 0.62f, seed + 9u));
			float drips = stretched_noise(u, v, 70, 5, 3, seed + 10u);
			float rust = 0.0f;
			float gray = 0.0f;
			float tear = 0.0f;
			float shade = 0.0f;
			float brown = 0.0f;
			float patch_there = 0.0f;
			float stitch = 0.0f;
			float stitch_crown = 0.0f;
			float stitch_tone = 1.0f;
			float height;
			float value;

			for (int k = 0; k < SAIL_STAINS; k++)
			{
				float off_x = wrap_difference(stains[k][0], u, 1.0f) * meters + 0.030f * mottle;
				float off_y = wrap_difference(stains[k][1], v, 1.0f) * meters + 0.040f * mottle;
				float wide = stains[k][2] * (1.0f + 0.7f * mottle);
				float down = off_y < 0.0f ? -off_y / (0.35f * stains[k][2]) : off_y / stains[k][3] * (1.0f - 0.9f * drips);
				float there = expf(-(off_x * off_x) / (wide * wide) * 1.6f - down * down * 1.6f) * smooth_step(-0.60f, 0.15f, drips + 0.4f * mottle + 0.35f * expf(-off_y * off_y / 0.0025f));

				if (stains[k][4] < 0.58f)
				{
					rust = fmaxf(rust, there);
				}
				else
				{
					gray = fmaxf(gray, there);
				}
			}
			for (int k = 0; k < SAIL_TEARS; k++)
			{
				float off_x = wrap_difference(tears[k][0], u, 1.0f) * meters;
				float off_y = wrap_difference(tears[k][1], v, 1.0f) * meters;
				float along = off_x * cosf(tears[k][3]) + off_y * sinf(tears[k][3]);
				float aside = -off_x * sinf(tears[k][3]) + off_y * cosf(tears[k][3]);
				float share = along / tears[k][2];

				if (fabsf(share) < 1.0f)
				{
					float open = 0.0040f * (1.0f - share * share) * (0.55f + 0.9f * cell_noise(along / 0.011f + 64.0f, 0.5f, 4096, seed + 40u + (uint32_t)k));
					float crown;
					float cover;

					tear = fmaxf(tear, 1.0f - smooth_step(0.35f * open, open + pixel, fabsf(aside)));
					shade = fmaxf(shade, 0.40f * expf(-fabsf(aside) / 0.007f) * (1.0f - share * share));
					// (two threads of it hanging over the hole)
					for (int n = 0; n < 2; n++)
					{
						cover = stitch_cover(along - tears[k][2] * (n == 0 ? -0.3f : 0.35f), aside + (n == 0 ? -0.004f : 0.003f) - 0.10f * along, 0.25f - 0.6f * (float)n, 0.55f * tears[k][2], 0.0017f, pixel, &crown);
						if (cover > stitch)
						{
							stitch = cover;
							stitch_crown = crown;
							stitch_tone = 1.10f;
						}
					}
				}
			}
			height = 0.0011f * weave.height;
			// The seams: one length lapped over the next, sewn down it with
			// a waxed thread, stitch into stitch
			for (int k = 0; k < SAIL_SEAMS; k++)
			{
				float middle = ((float)k + 0.48f) / (float)SAIL_SEAMS + 0.0022f * tiling_noise(0.37f, v, 5, 0, seed + 20u + (uint32_t)k);
				float off = wrap_difference(middle, u, 1.0f) * meters;

				if (fabsf(off) < 0.035f)
				{
					float count = 66.0f;
					float at = v * count + 0.25f * tiling_noise(0.61f, v, 33, 0, seed + 25u + (uint32_t)k);

					shade = fmaxf(shade, 0.48f * expf(-fabsf(off - 0.0045f) / 0.0045f));
					height += 0.0010f * (1.0f - smooth_step(-0.010f, 0.004f, off)) * smooth_step(-0.030f, -0.018f, off) + 0.0009f * expf(-(off * off) / (0.006f * 0.006f));
					for (int n = -1; n <= 1; n++)
					{
						float number = floorf(at) + (float)n;
						float own = hash_unit(wrap_index((int)number, 66), k, seed + 30u);
						float dy = (at - number - 0.5f) / count * meters;
						float crown;
						float cover = stitch_cover(off - 0.0012f * (own - 0.5f), dy, 1.5707963f - 0.20f - 0.16f * own, 0.62f * meters / count, 0.0036f + 0.0007f * own, pixel, &crown);

						if (cover * (0.5f + crown) > stitch * (0.5f + stitch_crown))
						{
							stitch = cover;
							stitch_crown = crown * (0.75f + 0.25f * cosf((at - number - 0.5f) * PI_F));
							stitch_tone = 0.92f + 0.20f * own;
						}
					}
				}
			}
			// The patches: their edges cut by eye and fraying, sewn over
			// all of it, a stitch every finger or two
			for (int k = 0; k < SAIL_PATCHES; k++)
			{
				float off_x = wrap_difference(patches[k][0], u, 1.0f) * meters;
				float off_y = wrap_difference(patches[k][1], v, 1.0f) * meters;
				float px = off_x * cosf(patches[k][4]) + off_y * sinf(patches[k][4]);
				float py = -off_x * sinf(patches[k][4]) + off_y * cosf(patches[k][4]);
				float ragged = 0.0065f * cell_noise(px / 0.024f + 64.0f, py / 0.020f + 64.0f, 4096, seed + 50u + (uint32_t)k)
					+ 0.0036f * cell_noise(px / 0.005f + 128.0f, py / 0.005f + 128.0f, 4096, seed + 55u + (uint32_t)k);
				// (no true rectangle: one side longer than the other)
				float half_y = patches[k][3] * (1.0f + 0.30f * px / patches[k][2] * (patches[k][5] - 0.4f));
				float in_x = patches[k][2] - fabsf(px);
				float in_y = half_y - fabsf(py);
				float in = fminf(in_x, in_y) + ragged;

				if (in > -0.03f)
				{
					float cover = smooth_step(-0.5f * pixel, 0.5f * pixel, in);

					if (cover > patch_there)
					{
						weave_t own = weave_sample(px / meters * 292.0f + 1000.0f, py / meters * 292.0f + 1000.0f, 65536, seed + 60u + (uint32_t)k);

						patch_there = cover;
						brown = patches[k][5];
						weave = own;
						height = 0.0009f * own.height + 0.0016f * smooth_step(0.0f, 0.004f, in) + 0.0006f * expf(-in / 0.003f);
						tear = 0.0f;
						shade = 0.42f * expf(-in / 0.0045f);
						stitch = 0.0f;
						rust *= 0.4f;
					}
					else if (cover < 0.5f)
					{
						shade = fmaxf(shade, 0.52f * expf(in / 0.0055f));
					}
					for (int side = 0; side < 4; side++)
					{
						bool upright = side < 2;                 // a side up the picture
						float sign = (side & 1) != 0 ? 1.0f : -1.0f;
						float long_way = upright ? py : px;
						float from_side = upright ? px - sign * patches[k][2] : py - sign * half_y;
						float reach = upright ? half_y : patches[k][2];
						float count = roundf(reach * 2.0f / 0.034f);
						float at = (long_way + reach) / (2.0f * reach) * count;
						float number = floorf(at);

						if (fabsf(from_side) < 0.03f && number >= 0.0f && number < count)
						{
							float own = hash_unit((int)number + side * 40, k, seed + 65u);
							float dl = (at - number - 0.5f - 0.35f * (own - 0.5f)) / count * 2.0f * reach;
							float crown;
							float half_length = 0.0115f + 0.0065f * hash_unit((int)number + side * 40, k, seed + 66u);
							float thread = upright ? stitch_cover(from_side, dl, 0.5f * (own - 0.5f), half_length, 0.0027f, pixel, &crown)
								: stitch_cover(dl, from_side, 1.5707963f + 0.5f * (own - 0.5f), half_length, 0.0027f, pixel, &crown);

							if (thread > stitch)
							{
								stitch = thread;
								stitch_crown = crown;
								stitch_tone = 0.95f + 0.20f * own;
							}
						}
					}
				}
			}
			value = weave.tone * (0.80f + 0.28f * weave.height) * (1.0f - 0.52f * weave.gap * (1.0f - 0.80f * rubbed)) * (1.0f + 0.20f * fold_light + 0.12f * clouds + 0.14f * mottle + 0.09f * fuzz);
			value *= 1.0f + 0.05f * rubbed;
			for (int k = 0; k < 3; k++)
			{
				static const float linen[3] = { 0.795f, 0.725f, 0.630f };
				static const float dirty[3] = { 0.650f, 0.575f, 0.465f };
				static const float worn[3] = { 0.890f, 0.850f, 0.800f };
				static const float gray_dirt[3] = { 0.590f, 0.545f, 0.490f };
				static const float rusty[3] = { 0.620f, 0.475f, 0.310f };
				static const float old_cloth[3] = { 0.555f, 0.470f, 0.375f };
				static const float older_cloth[3] = { 0.480f, 0.420f, 0.355f };
				static const float thread[3] = { 0.800f, 0.700f, 0.550f };
				static const float hole[3] = { 0.215f, 0.175f, 0.130f };
				float cloth = mix_float(linen[k], dirty[k], 0.70f * dirt);
				float color;

				cloth = mix_float(cloth, worn[k], 0.42f * rubbed);
				cloth = mix_float(cloth, mix_float(old_cloth[k], older_cloth[k], brown), patch_there);
				cloth = mix_float(cloth, gray_dirt[k], 0.70f * gray * (1.0f - 0.6f * patch_there));
				cloth = mix_float(cloth, rusty[k], 0.62f * rust);
				color = cloth * fmaxf(value, 0.25f);
				color *= 1.0f - shade;
				color = mix_float(color, hole[k] * (1.0f + 0.4f * fuzz), 0.86f * tear);
				color = mix_float(color, mix_float(thread[k], cloth, 0.30f) * stitch_tone * (0.52f + 0.52f * stitch_crown) * (1.0f + 0.12f * fuzz), stitch);
				field->color[index * 3 + k] = color;
			}
			field->height[index] = height + 0.0085f * folds + 0.0010f * mottle - 0.0016f * tear + stitch * (0.0010f + 0.0020f * stitch_crown);
			field->roughness[index] = clamp_unit(0.90f + 0.04f * fuzz - 0.04f * rubbed);
		}
	}
	bake_light(field, settings->baked_light * 0.10f);
	sharpen_color(field, 1, 0.7f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Hay (1.4 m; a rick's, a hayloft's): dry stalks thrown one over another
// every way, laid from the deepest up, each with its shade on those under
// it: straws with their joints, flat split ones, thin curled grass, ears

typedef struct
{
	float x;                           // its middle (pixels)
	float y;
	float angle;
	float half_length;                 // pixels
	float half_width;                  // pixels
	float bend;                        // how far its middle bows aside (of its length)
	float level;                       // 0 the deepest .. 1 on top
	float color[3];
	float joint;                       // where its joint is along it (-1 .. 1; beyond: none)
	bool flat;                         // split open: a groove down it, not a round stalk
	bool ear;                          // its grains at its end
	float shade;                       // how dark its shade is on what lies under it (0 .. 1)
	bool lying;                        // on what is there already, its height over it (else by its level)
	uint32_t seed;
} straw_t;

static void draw_straw(field_t *field, const straw_t *straw)
{
	int size = field->size;
	float way_x = cosf(straw->angle);
	float way_y = sinf(straw->angle);
	bool flat_way = fabsf(way_x) >= fabsf(way_y);
	float shade_reach = 1.5f + 0.9f * straw->half_width;
	float widest = straw->half_width * (straw->ear ? 2.6f : 1.3f);
	float major = flat_way ? way_x : way_y;
	float minor = flat_way ? way_y : way_x;
	float steepest = sqrtf(1.0f + 16.0f * straw->bend * straw->bend);
	int reach = (int)ceilf((widest + shade_reach + 1.0f) * steepest / fabsf(major)) + 1;
	int first = (int)floorf((flat_way ? straw->x : straw->y) - fabsf(major) * straw->half_length - 2.0f * widest - 2.0f);
	int last = (int)ceilf((flat_way ? straw->x : straw->y) + fabsf(major) * straw->half_length + 2.0f * widest + 2.0f);

	// (along the picture's nearer axis, a few pixels either side of it at
	// each: every pixel once)
	for (int step = first; step <= last; step++)
	{
		float ahead = ((float)step + 0.5f - (flat_way ? straw->x : straw->y)) / major;
		float share_here = fminf(fmaxf(ahead / straw->half_length, -1.0f), 1.0f);
		float bow_here = straw->bend * 2.0f * straw->half_length * (1.0f - share_here * share_here);
		float middle = (flat_way ? straw->y : straw->x) + ahead * minor + bow_here * (flat_way ? way_x : -way_y)
			- bow_here * (flat_way ? -way_y : way_x) / major * minor;

		for (int aside_step = -reach; aside_step <= reach; aside_step++)
		{
			int across = (int)floorf(middle) + aside_step;
			float px = (float)(flat_way ? step : across) + 0.5f - straw->x;
			float py = (float)(flat_way ? across : step) + 0.5f - straw->y;
			float along = px * way_x + py * way_y;
			float share = along / straw->half_length;
			float inside_share = fminf(fmaxf(share, -1.0f), 1.0f);
			float slope = -4.0f * straw->bend * inside_share;
			float aside = (-px * way_y + py * way_x - straw->bend * 2.0f * straw->half_length * (1.0f - inside_share * inside_share)) / sqrtf(1.0f + slope * slope);
			float half = straw->half_width;
			float grain = 0.0f;
			float knot = expf(-powf((share - straw->joint) * straw->half_length / (1.3f * straw->half_width), 2.0f));
			float end = straw->half_length - fabsf(along);
			float cover;
			float shadow;
			float t;
			float lit;
			float line;
			float *color;
			int index;

			half *= 1.0f + 0.22f * knot;
			if (straw->ear && share > 0.55f)
			{
				// (the grains in two rows, one leaning out past the next)
				float at = along / (3.4f * straw->half_width) + (aside > 0.0f ? 0.5f : 0.0f);

				grain = at - floorf(at);
				half = straw->half_width * (1.1f + 1.4f * (1.0f - grain)) * (1.0f - 0.6f * smooth_step(0.85f, 1.0f, share));
			}
			else if (!straw->flat && straw->joint > 1.0f)
			{
				// (a grass blade thins toward its tip)
				half *= 1.0f - 0.6f * smooth_step(0.0f, 1.0f, share);
			}
			cover = clamp_unit(half + 0.5f - fabsf(aside)) * clamp_unit(end + 0.5f);
			// (its shade, down and to the right of it)
			shadow = fmaxf(fabsf(aside - 0.6f * (way_x - way_y > 0.0f ? 1.0f : -1.0f)) - half, 0.0f) / shade_reach;
			shadow = end > -shade_reach ? fmaxf(1.0f - shadow, 0.0f) : 0.0f;
			if (cover <= 0.0f && shadow <= 0.0f)
			{
				continue;
			}
			index = wrap_index(flat_way ? across : step, size) * size + wrap_index(flat_way ? step : across, size);
			color = &field->color[index * 3];
			for (int k = 0; k < 3; k++)
			{
				color[k] *= 1.0f - straw->shade * shadow * shadow * (1.0f - cover);
			}
			if (cover <= 0.0f)
			{
				continue;
			}
			// A round stalk lit from up the picture's left, its fibers fine
			// lines along it; a split one's groove
			t = fminf(fmaxf(aside / fmaxf(half, 0.5f), -1.0f), 1.0f);
			lit = straw->flat ? 1.04f - 0.26f * expf(-t * t * 14.0f) + 0.10f * t : 0.72f + 0.38f * sqrtf(1.0f - 0.9f * t * t) + 0.12f * t * (way_y - way_x);
			line = cell_noise(aside * 0.9f + 200.0f, along * 0.035f + 200.0f, 4096, straw->seed);
			lit *= 1.0f + 0.16f * line;
			lit *= 1.0f + 0.10f * cell_noise(along * 0.05f + 300.0f, 0.5f, 4096, straw->seed + 1u);
			lit *= 1.0f - 0.34f * knot;
			lit *= 1.0f - 0.42f * grain * grain;
			for (int k = 0; k < 3; k++)
			{
				color[k] = mix_float(color[k], straw->color[k] * lit, cover);
			}
			field->height[index] = mix_float(field->height[index], (straw->lying ? field->height[index] + 0.0004f : 0.0065f * straw->level) + 0.00055f * (straw->flat ? 0.4f : sqrtf(1.0f - 0.9f * t * t)) + 0.0002f * knot, cover);
			field->roughness[index] = mix_float(field->roughness[index], straw->flat ? 0.66f : 0.72f, cover);
			if (field->alpha != NULL)
			{
				field->alpha[index] = fmaxf(field->alpha[index], cover);
			}
		}
	}
}

static bool make_hay(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel = field->meters / (float)size;
	uint32_t draw = settings->seed * 2203u + 97u;
	int count = (int)(field->meters * field->meters * 30000.0f);

	for (int i = 0; i < size * size; i++)
	{
		field->color[i * 3 + 0] = 0.15f;
		field->color[i * 3 + 1] = 0.10f;
		field->color[i * 3 + 2] = 0.05f;
		field->roughness[i] = 0.95f;
	}
	for (int i = 0; i < count; i++)
	{
		straw_t straw;
		float kind = drystone_next(&draw);
		float pick = drystone_next(&draw);
		float tone = 0.84f + 0.30f * drystone_next(&draw);
		float u = drystone_next(&draw);
		float v = drystone_next(&draw);
		float lie = tiling_fractal(u, v, 5, 2, 0.5f, settings->seed + 31u);
		float heap = tiling_fractal(u, v, 7, 4, 0.55f, settings->seed + 32u);
		float turn = drystone_next(&draw);
		float stretch = drystone_next(&draw);
		float bow = drystone_next(&draw) - 0.5f;
		float wide = drystone_next(&draw);
		float dim;

		straw.level = (float)i / (float)count;
		// (fewer lie on top where the heap sinks: one looks deeper into it)
		if (straw.level > 0.55f && heap < -0.12f - 0.5f * (1.0f - straw.level) && (i & 3) != 0)
		{
			continue;
		}
		straw.x = u * (float)size;
		straw.y = v * (float)size;
		// (half of them more or less one way, as the fork left them)
		straw.angle = (i & 1) != 0 ? 3.0f * lie + 1.6f * (turn - 0.5f) : turn * 2.0f * PI_F;
		straw.seed = hash_u32((uint32_t)i + settings->seed * 7001u);
		straw.joint = 2.0f;
		straw.flat = false;
		straw.ear = false;
		straw.lying = false;
		straw.shade = 0.46f;
		if (kind < 0.50f)
		{
			// Thin grass, curled
			straw.half_length = 0.5f * (0.050f + 0.110f * stretch);
			straw.half_width = 0.5f * (0.0010f + 0.0010f * wide);
			straw.bend = 0.42f * bow;
		}
		else if (kind < 0.90f)
		{
			// Straws, stiff, a joint on most
			straw.half_length = 0.5f * (0.055f + 0.165f * stretch * stretch);
			straw.half_width = 0.5f * (0.0018f + 0.0019f * wide);
			straw.bend = 0.07f * bow;
			straw.joint = drystone_next(&draw) * 2.6f - 1.3f;
			straw.joint = straw.joint > 0.95f || straw.joint < -0.95f ? 1.0f : straw.joint;
		}
		else if (kind < 0.982f)
		{
			// Split and pressed flat, broader
			straw.half_length = 0.5f * (0.030f + 0.080f * stretch);
			straw.half_width = 0.5f * (0.0032f + 0.0030f * wide);
			straw.bend = 0.12f * bow;
			straw.flat = true;
		}
		else
		{
			straw.half_length = 0.5f * (0.070f + 0.060f * stretch);
			straw.half_width = 0.5f * (0.0017f + 0.0008f * wide);
			straw.bend = 0.14f * bow;
			straw.ear = true;
		}
		straw.half_length /= pixel;
		straw.half_width = fmaxf(straw.half_width / pixel, 0.55f);
		// (darker the deeper: little light gets down there)
		dim = tone * (0.40f + 0.60f * powf(straw.level, 0.8f));
		for (int k = 0; k < 3; k++)
		{
			static const float gold[3] = { 0.870f, 0.675f, 0.385f };
			static const float tan[3] = { 0.815f, 0.635f, 0.420f };
			static const float pale[3] = { 0.920f, 0.810f, 0.590f };
			static const float brown[3] = { 0.620f, 0.450f, 0.280f };
			static const float green[3] = { 0.720f, 0.625f, 0.370f };
			float color = pick < 0.38f ? gold[k] : (pick < 0.68f ? tan[k] : (pick < 0.80f ? pale[k] : (pick < 0.94f ? brown[k] : green[k])));

			straw.color[k] = color * dim;
		}
		draw_straw(field, &straw);
	}
	bake_light(field, settings->baked_light * 0.08f);
	match_average(field, settings->color);
	return true;
}

// Hay's locks (1 m; a rick's outside, its hay raked down): two rows of
// them, half the picture each, cut out by its alpha. The upper one thick,
// hanging from the row's top, its foot ragged, longer and shorter lock by
// lock; the lower one a few stalks only, thrown wider: tufts that stand out
static bool make_hay_locks(const texture_settings_t *settings, field_t *field)
{
	static const float gold[3] = { 0.870f, 0.675f, 0.385f };
	static const float tan_color[3] = { 0.815f, 0.635f, 0.420f };
	static const float pale[3] = { 0.920f, 0.810f, 0.590f };
	static const float brown[3] = { 0.620f, 0.450f, 0.280f };
	static const float green[3] = { 0.720f, 0.625f, 0.370f };
	int size = field->size;
	float pixel = field->meters / (float)size;
	uint32_t draw = settings->seed * 3301u + 41u;
	int thick = (int)(field->meters * field->meters * 15000.0f);
	int thin = (int)(field->meters * field->meters * 950.0f);
	double sum[3] = { 0.0, 0.0, 0.0 };
	double weight = 0.0;

	field->alpha = calloc((size_t)size * (size_t)size, sizeof(float));
	if (field->alpha == NULL)
	{
		return false;
	}
	for (int i = 0; i < size * size; i++)
	{
		field->color[i * 3 + 0] = 0.52f;
		field->color[i * 3 + 1] = 0.40f;
		field->color[i * 3 + 2] = 0.23f;
		field->roughness[i] = 0.9f;
	}
	for (int i = 0; i < thick + thin; i++)
	{
		bool sparse = i >= thick;
		float level = sparse ? (float)(i - thick) / (float)thin : (float)i / (float)thick;
		float u = drystone_next(&draw);
		float pick = drystone_next(&draw);
		float tone = 0.84f + 0.30f * drystone_next(&draw);
		float stretch = drystone_next(&draw);
		float wide = drystone_next(&draw);
		float bow = drystone_next(&draw) - 0.5f;
		float aside = drystone_next(&draw) + drystone_next(&draw) - 1.0f;
		float start = drystone_next(&draw);
		float stray = drystone_next(&draw);
		float shape = drystone_next(&draw);
		float raggedness = drystone_next(&draw);
		// (the locks: how far down each reaches, which way it leans)
		float lock = tiling_fractal(u, 0.25f, 9, 3, 0.55f, settings->seed + 51u);
		float lean = tiling_fractal(u, 0.75f, 6, 2, 0.5f, settings->seed + 52u);
		// (and stalk by stalk, so that no line shows where they end)
		float reach = sparse ? 0.47f : clamp_unit(0.72f + 0.55f * lock) * (0.62f + 0.40f * sqrtf(raggedness)) * 0.47f;
		float turn = sparse ? 0.55f * aside : 0.24f * aside + 0.45f * lean + (stray > 0.88f ? 0.9f * aside : 0.0f);
		float length = sparse ? 0.16f + 0.26f * stretch : 0.12f + 0.24f * stretch;
		// (the first ones up at the root, so that it is closed there)
		float top = sparse ? 0.012f + 0.03f * start : 0.004f + start * fmaxf(reach - length, 0.05f);
		straw_t straw;
		float dim;

		length = fminf(length, (reach - top) / fmaxf(cosf(turn), 0.5f));
		if (length < 0.03f)
		{
			continue;
		}
		memset(&straw, 0, sizeof(straw));
		straw.level = level;
		straw.angle = 0.5f * PI_F + turn;
		straw.half_length = 0.5f * length;
		straw.x = (u * field->meters + cosf(straw.angle) * straw.half_length) / pixel;
		straw.y = (top + (sparse ? 0.5f : 0.0f) + sinf(straw.angle) * straw.half_length) / pixel;
		straw.seed = hash_u32((uint32_t)i + settings->seed * 9001u);
		straw.joint = 2.0f;
		straw.shade = 0.40f;
		if (shape < 0.78f)
		{
			straw.half_width = 0.5f * (0.0010f + 0.0010f * wide);
			straw.bend = 0.34f * bow;
		}
		else if (shape < 0.93f)
		{
			straw.half_width = 0.5f * (0.0017f + 0.0015f * wide);
			straw.bend = 0.05f * bow;
			straw.joint = 1.6f * bow;
		}
		else if (shape < 0.98f)
		{
			straw.half_width = 0.5f * (0.0028f + 0.0026f * wide);
			straw.bend = 0.12f * bow;
			straw.flat = true;
		}
		else
		{
			straw.half_width = 0.5f * (0.0018f + 0.0008f * wide);
			straw.bend = 0.10f * bow;
			straw.ear = true;
		}
		straw.half_length /= pixel;
		straw.half_width = fmaxf(straw.half_width / pixel, 0.55f);
		dim = tone * (0.48f + 0.52f * powf(level, 0.8f));
		for (int k = 0; k < 3; k++)
		{
			float color = pick < 0.34f ? gold[k] : (pick < 0.66f ? tan_color[k] : (pick < 0.79f ? pale[k] : (pick < 0.94f ? brown[k] : green[k])));

			straw.color[k] = color * dim;
		}
		draw_straw(field, &straw);
	}
	// (the root in the shade of the lock lying over it)
	for (int y = 0; y < size; y++)
	{
		float down = (float)y / (float)size * field->meters;
		float shade = down < 0.5f ? 0.86f + 0.14f * smooth_step(0.04f, 0.22f, down) : 0.8f + 0.2f * smooth_step(0.5f, 0.62f, down);

		for (int x = 0; x < size; x++)
		{
			for (int k = 0; k < 3; k++)
			{
				field->color[(y * size + x) * 3 + k] *= shade;
			}
		}
	}
	bake_light(field, settings->baked_light * 0.08f);
	// The kind's color, of what is there
	for (int i = 0; i < size * size; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			sum[k] += (double)(field->color[i * 3 + k] * field->alpha[i]);
		}
		weight += (double)field->alpha[i];
	}
	for (int k = 0; k < 3; k++)
	{
		float scale = settings->color[k] / fmaxf((float)(sum[k] / fmax(weight, 1.0)), 1e-3f);

		for (int i = 0; i < size * size; i++)
		{
			field->color[i * 3 + k] = clamp_unit(field->color[i * 3 + k] * scale);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// A dung heap (1.3 m; a cow farm's): clods a hand wide and less thrown one
// on another, flattened, their skins wrinkled; the wet ones dark, the dry
// ones brown and olive; chopped straw and fibers in them and matted in the
// hollows between, a few whole straws on top. After a photograph

typedef struct
{
	float height;                      // of the clod on top here (0 .. about 1)
	float under;                       // how far the one under it is (its height less this one's: 0 at a seam)
	float inside;                      // 1 its middle .. 0 its rim
	int number;                        // its own
} clod_t;

static clod_t dung_clods(float u, float v, int cells, uint32_t seed)
{
	float cx = u * (float)cells;
	float cy = v * (float)cells;
	int ix = (int)floorf(cx);
	int iy = (int)floorf(cy);
	clod_t top = { -1e9f, 0.0f, 0.0f, 0 };
	float second = -1e9f;

	for (int dy = -2; dy <= 2; dy++)
	{
		for (int dx = -2; dx <= 2; dx++)
		{
			int gx = wrap_index(ix + dx, cells);
			int gy = wrap_index(iy + dy, cells);
			float ox = cx - ((float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.9f);
			float oy = cy - ((float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.9f);
			float turn = hash_unit(gx, gy, seed + 2u) * PI_F;
			float along = ox * cosf(turn) + oy * sinf(turn);
			float across = -ox * sinf(turn) + oy * cosf(turn);
			float size_here = 0.55f + 0.70f * hash_unit(gx, gy, seed + 3u);
			float out = (along * along / 1.5f + across * across * 1.35f) / (size_here * size_here);
			// (a flat back, steep sides: a pat, not a ball)
			float height = 0.75f * hash_unit(gx, gy, seed + 4u) + 0.60f * (1.0f - out * out);

			if (height > top.height)
			{
				second = top.height;
				top.height = height;
				top.inside = clamp_unit(1.0f - out);
				top.number = gy * cells + gx;
			}
			else
			{
				second = fmaxf(second, height);
			}
		}
	}
	top.under = top.height - second;
	return top;
}

static bool make_dung(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel = meters / (float)size;
	uint32_t seed = settings->seed * 1901u + 101u;
	uint32_t draw = seed + 17u;
	int fibers = (int)(meters * meters * 150000.0f);
	int straws = (int)(meters * meters * 150.0f);

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float warp_u = u + 0.055f * tiling_fractal(u, v, 11, 6, 0.68f, seed + 1u);
			float warp_v = v + 0.055f * tiling_fractal(u, v, 11, 6, 0.68f, seed + 2u);
			clod_t clod = dung_clods(warp_u, warp_v, 13, seed + 3u);
			clod_t crumb = dung_clods(warp_u, warp_v, 41, seed + 13u);
			float broad = tiling_fractal(u, v, 4, 4, 0.55f, seed + 23u);
			float mottle = tiling_fractal(u, v, 18, 5, 0.64f, seed + 24u);
			float rough = tiling_fractal(u, v, 90, 4, 0.74f, seed + 25u);
			float grit = tiling_fractal(u, v, 400, 2, 0.9f, seed + 26u);
			// (matted all through: small lumps and shreds, a lit and a dark
			// side to each)
			float shreds = tiling_fractal(warp_u, warp_v, 85, 4, 0.70f, seed + 33u);
			float shreds_lit = tiling_fractal(warp_u - 0.0016f, warp_v - 0.0016f, 85, 4, 0.70f, seed + 33u);
			float chips = fminf(fmaxf((shreds - shreds_lit) * 2.4f, -1.0f), 1.0f);
			// Its skin's wrinkles, across it on one clod, up it on the next
			bool upright = hash_unit(clod.number, 1, seed + 27u) < 0.5f;
			float wrinkles = 1.0f - 2.4f * fabsf(stretched_noise(warp_u, warp_v, upright ? 120 : 46, upright ? 46 : 120, 3, seed + 28u));
			float wet = smooth_step(0.35f, 1.05f, 0.85f * hash_unit(clod.number, 2, seed + 29u) + 0.75f * broad + 0.55f * mottle);
			float olive = hash_unit(clod.number, 3, seed + 30u);
			float tone = 0.93f + 0.14f * hash_unit(clod.number, 4, seed + 31u);
			// (between two clods a dark hollow)
			float seam = 1.0f - smooth_step(0.0f, 0.13f, clod.under + 0.10f * rough + 0.10f * mottle);
			float small_seam = 1.0f - smooth_step(0.0f, 0.20f, crumb.under + 0.08f * rough);
			float skin = smooth_step(0.05f, 0.45f, clod.inside);
			float value = tone * (1.0f + 0.16f * broad + 0.22f * mottle + 0.42f * rough + 0.24f * grit + 0.34f * chips + 0.13f * wrinkles * skin) * (0.80f + 0.22f * clod.height);

			value *= (1.0f - 0.52f * seam) * (1.0f - 0.20f * small_seam);
			for (int k = 0; k < 3; k++)
			{
				static const float brown[3] = { 0.360f, 0.262f, 0.165f };
				static const float olive_brown[3] = { 0.355f, 0.272f, 0.165f };
				static const float dark[3] = { 0.232f, 0.172f, 0.130f };
				float color = mix_float(mix_float(brown[k], olive_brown[k], olive), dark[k], 0.85f * wet);

				field->color[index * 3 + k] = color * fmaxf(value, 0.20f);
			}
			field->height[index] = 0.0200f * clod.height + 0.0035f * crumb.height * (1.0f - 0.5f * skin) + 0.0060f * broad + 0.0016f * mottle + 0.0011f * rough + 0.0016f * shreds + 0.0005f * wrinkles * skin
				+ 0.0002f * grit;
			field->roughness[index] = clamp_unit(0.88f - 0.36f * wet * (1.0f - 0.5f * seam) + 0.10f * rough);
		}
	}
	// The chopped straw and the fibers: matted thick in the hollows, few on
	// the clods' backs; whole straws last
	for (int i = 0; i < fibers + straws; i++)
	{
		bool whole = i >= fibers;
		straw_t straw;
		float u = drystone_next(&draw);
		float v = drystone_next(&draw);
		float stretch = drystone_next(&draw);
		float wide = drystone_next(&draw);
		float bow = drystone_next(&draw) - 0.5f;
		float turn = drystone_next(&draw);
		float pick = drystone_next(&draw);
		float stay = drystone_next(&draw);
		clod_t clod = dung_clods(u + 0.055f * tiling_fractal(u, v, 11, 6, 0.68f, seed + 1u), v + 0.055f * tiling_fractal(u, v, 11, 6, 0.68f, seed + 2u), 13, seed + 3u);
		float wet = smooth_step(0.35f, 1.05f, 0.85f * hash_unit(clod.number, 2, seed + 29u) + 0.75f * tiling_fractal(u, v, 4, 4, 0.55f, seed + 23u) + 0.55f * tiling_fractal(u, v, 18, 5, 0.64f, seed + 24u));
		// (in tufts here and there bright yet, ocher)
		float tuft = smooth_step(0.10f, 0.45f, tiling_fractal(u, v, 13, 4, 0.60f, seed + 34u));
		float matted = smooth_step(-0.25f, 0.35f, tiling_fractal(u, v, 9, 4, 0.60f, seed + 32u)) * (1.0f - 0.75f * smooth_step(0.10f, 0.50f, clod.inside)) * (1.0f - 0.70f * wet);

		if (stay > (whole ? 0.35f + 0.65f * matted : 0.16f + 0.90f * matted))
		{
			continue;
		}
		straw.x = u * (float)size;
		straw.y = v * (float)size;
		straw.angle = turn * 2.0f * PI_F;
		straw.seed = hash_u32((uint32_t)i + seed);
		straw.level = 1.0f;
		straw.lying = true;
		straw.shade = 0.46f;
		straw.ear = false;
		straw.joint = 2.0f;
		straw.flat = whole && pick < 0.4f;
		straw.half_length = 0.5f * (whole ? 0.030f + 0.065f * stretch * stretch : 0.005f + 0.030f * stretch * stretch) / pixel;
		straw.half_width = fmaxf(0.5f * (whole ? 0.0020f + 0.0022f * wide : 0.0008f + 0.0014f * wide * wide) / pixel, 0.50f);
		straw.bend = (whole ? 0.08f : 0.40f) * bow;
		for (int k = 0; k < 3; k++)
		{
			static const float straw_color[3] = { 0.640f, 0.480f, 0.290f };
			static const float rusty[3] = { 0.480f, 0.325f, 0.145f };
			static const float soaked[3] = { 0.335f, 0.240f, 0.140f };
			static const float pale[3] = { 0.720f, 0.580f, 0.390f };
			// (the most of them soaked, the wood's color of the heap)
			float color = whole ? mix_float(straw_color[k], pale[k], wide * pick)
				: (pick < 0.62f ? soaked[k] * (0.60f + 0.75f * wide) : (pick < 0.90f ? mix_float(soaked[k], rusty[k], 0.35f + 0.65f * wide)
				: (pick < 0.98f ? rusty[k] * (0.9f + 0.4f * stretch) : straw_color[k])));

			static const float ocher[3] = { 0.620f, 0.430f, 0.200f };

			straw.color[k] = whole ? color : mix_float(color, ocher[k] * (0.65f + 0.5f * wide), 0.60f * tuft);
		}
		draw_straw(field, &straw);
	}
	// The clods' own shade and wet over all of it, fibers too: each lit on
	// its back, dark round its foot
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			clod_t clod = dung_clods(u + 0.055f * tiling_fractal(u, v, 11, 6, 0.68f, seed + 1u), v + 0.055f * tiling_fractal(u, v, 11, 6, 0.68f, seed + 2u), 13, seed + 3u);
			float foot = 1.0f - smooth_step(0.0f, 0.30f, clod.under);
			float soaked = smooth_step(0.45f, 0.95f, hash_unit(clod.number, 2, seed + 29u) + 0.35f * tiling_fractal(u, v, 4, 4, 0.55f, seed + 23u));
			float shade = (0.87f + 0.16f * clamp_unit(clod.height / 1.2f)) * (1.0f - 0.17f * foot * foot) * (1.0f - 0.19f * soaked);

			for (int k = 0; k < 3; k++)
			{
				field->color[(y * size + x) * 3 + k] *= shade * (k == 0 ? 1.0f - 0.05f * soaked : (k == 2 ? 1.0f + 0.12f * soaked : 1.0f));
			}
		}
	}
	shade_hollows(field, (int)fminf(fmaxf(0.012f / pixel, 4.0f), 24.0f), 0.0035f, 0.62f);
	bake_light(field, settings->baked_light * 0.55f);
	sharpen_color(field, 1, 0.5f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Corn in its crib (2.2 m): husked ears thrown in every way, six deep,
// each laid where it finds room; their kernels in rows round them, a stub of
// stalk at one end, dry silk at the other on some. After a photograph

#define CORN_MAX_EARS 4096
#define CORN_KERNEL_ROWS 14

typedef struct
{
	float x;                           // its middle (meters)
	float y;
	float angle;
	float half_length;                 // meters, its stalk included
	float radius;                      // where it is thickest (meters)
	float level;                       // how high it lies (meters)
	float roll;                        // how far it is turned round itself (rows)
	float tone;
	uint32_t seed;
} corn_ear_t;

// How near two ears' middle lines come (meters; the picture wraps round)
static float corn_apart(const corn_ear_t *one, const corn_ear_t *other, float meters)
{
	float nearest = 1e9f;

	for (int i = -2; i <= 2; i++)
	{
		for (int j = -2; j <= 2; j++)
		{
			float one_along = (float)i * 0.4f * one->half_length;
			float other_along = (float)j * 0.4f * other->half_length;
			float dx = wrap_difference(one->x + one_along * cosf(one->angle), other->x + other_along * cosf(other->angle), meters);
			float dy = wrap_difference(one->y + one_along * sinf(one->angle), other->y + other_along * sinf(other->angle), meters);

			nearest = fminf(nearest, dx * dx + dy * dy);
		}
	}
	return sqrtf(nearest);
}

static void draw_corn_ear(field_t *field, const corn_ear_t *ear)
{
	int size = field->size;
	float pixel = field->meters / (float)size;
	float way_x = cosf(ear->angle);
	float way_y = sinf(ear->angle);
	float shade_reach = 0.45f * ear->radius;
	int reach = (int)ceilf((ear->half_length + shade_reach) / pixel) + 2;
	int middle_x = (int)floorf(ear->x / pixel);
	int middle_y = (int)floorf(ear->y / pixel);

	for (int step_y = -reach; step_y <= reach; step_y++)
	{
		for (int step_x = -reach; step_x <= reach; step_x++)
		{
			float px = ((float)(middle_x + step_x) + 0.5f) * pixel - ear->x;
			float py = ((float)(middle_y + step_y) + 0.5f) * pixel - ear->y;
			float along = px * way_x + py * way_y;
			float across = -px * way_y + py * way_x;
			// (0 where the kernels begin, over the stalk .. 1 its tip)
			float share = (along / ear->half_length + 0.80f) / 1.80f;
			float body = 0.0f;
			float stalk = 0.0f;
			float thick;
			float cover;
			float shadow;
			float q;
			float up;
			float lit;
			float color[3];
			float height;
			float *under;
			int index;

			if (fabsf(across) > ear->radius + shade_reach || fabsf(along) > ear->half_length + shade_reach)
			{
				continue;
			}
			if (share > 0.0f && share < 1.0f)
			{
				float near_stalk = fmaxf(1.0f - share / 0.30f, 0.0f);
				float near_tip = fmaxf((share - 0.42f) / 0.58f, 0.0f);

				body = ear->radius * (1.0f - 0.14f * share) * sqrtf(fmaxf(1.0f - 0.66f * near_stalk * near_stalk, 0.0f)) * sqrtf(fmaxf(1.0f - powf(near_tip, 2.9f), 0.0f));
			}
			if (along > -ear->half_length * (0.88f + 0.12f * hash_unit(3, 0, ear->seed)) && share < 0.10f)
			{
				stalk = ear->radius * (0.34f + 0.07f * smooth_step(0.02f, 0.11f, -share));
			}
			thick = fmaxf(body, stalk);
			cover = thick > 0.0f ? clamp_unit((thick - fabsf(across)) / pixel + 0.5f) * clamp_unit((ear->half_length - fabsf(along)) / pixel + 0.5f) : 0.0f;
			index = wrap_index(middle_y + step_y, size) * size + wrap_index(middle_x + step_x, size);
			under = &field->color[index * 3];
			// Its shade on those under it, all round, more down and right
			{
				float shifted_x = px - 0.12f * ear->radius;
				float shifted_y = py - 0.12f * ear->radius;
				float beyond = fmaxf(fabsf(shifted_x * way_x + shifted_y * way_y) - 0.80f * ear->half_length, 0.0f);
				float aside = fabsf(-shifted_x * way_y + shifted_y * way_x);
				float out = sqrtf(aside * aside + beyond * beyond) - ear->radius * 0.88f;

				shadow = 1.0f - clamp_unit(out / shade_reach);
			}
			for (int k = 0; k < 3; k++)
			{
				under[k] *= 1.0f - (0.50f + 0.06f * (float)k) * shadow * shadow * (1.0f - cover);
			}
			if (cover <= 0.0f)
			{
				continue;
			}
			q = fminf(fmaxf(across / thick, -1.0f), 1.0f);
			up = sqrtf(1.0f - q * q);
			if (body >= stalk)
			{
				// The kernels: which row round it, which one along the row
				float round_at = asinf(q) / (2.0f * PI_F) * (float)CORN_KERNEL_ROWS + ear->roll + 0.10f * cell_noise(along / 0.030f + 64.0f, 0.5f, 4096, ear->seed);
				float row = floorf(round_at);
				float kernel_long = 0.0074f + 0.0014f * hash_unit(1, 0, ear->seed);
				float along_at = along / kernel_long + 0.75f * hash_unit((int)row + 64, 2, ear->seed) + 0.12f * cell_noise(along / 0.012f + 64.0f, row + 64.5f, 4096, ear->seed + 1u);
				float number = floorf(along_at);
				float fx = (round_at - row - 0.5f) * 2.0f;
				float fy = (along_at - number - 0.5f) * 2.0f;
				float out = powf(powf(fabsf(fx), 3.2f) + powf(fabsf(fy), 3.2f), 1.0f / 3.2f);
				float dome = sqrtf(fmaxf(1.0f - 0.92f * out * out, 0.0f));
				float seam = fmaxf(smooth_step(0.66f, 1.0f, fabsf(fx)), 0.42f * smooth_step(0.60f, 1.0f, fabsf(fy)));
				float own = hash_unit((int)row + 64, (int)number + 512, ear->seed + 2u);
				float dry = smooth_step(0.90f, 1.0f, share + 0.05f * own);
				// (a kernel's glint, up and to its left)
				float glint_x = fx * -way_y + fy * way_x;
				float glint_y = fx * way_x + fy * way_y;
				float glint = expf(-((glint_x + 0.34f) * (glint_x + 0.34f) + (glint_y + 0.34f) * (glint_y + 0.34f)) * 7.0f);
				float slant = -0.50f * (q * -way_y + 0.5f * fx * -way_y + 0.35f * fy * way_x) - 0.50f * (q * way_x + 0.5f * fx * way_x + 0.35f * fy * way_y);

				lit = (0.60f + 0.40f * up + 0.26f * slant) * (0.80f + 0.22f * dome) * (0.93f + 0.14f * own) * ear->tone;
				for (int k = 0; k < 3; k++)
				{
					static const float yellow[3] = { 0.965f, 0.690f, 0.115f };
					static const float orange[3] = { 0.945f, 0.590f, 0.050f };
					static const float cleft[3] = { 0.660f, 0.355f, 0.025f };
					static const float dried[3] = { 0.780f, 0.620f, 0.300f };
					static const float shine[3] = { 1.000f, 0.850f, 0.440f };
					float kernel = mix_float(orange[k], yellow[k], clamp_unit(0.30f + 0.6f * own + 0.35f * dome));

					kernel = mix_float(kernel, dried[k], 0.7f * dry);
					kernel = mix_float(kernel, shine[k], 0.50f * glint * up);
					color[k] = mix_float(kernel, cleft[k], 0.66f * seam) * lit;
				}
				height = thick * up + 0.0013f * dome;
				field->roughness[index] = mix_float(field->roughness[index], 0.46f + 0.25f * seam, cover);
			}
			else
			{
				float lines = cell_noise(q * 6.0f + 64.0f, along / 0.02f + 64.0f, 4096, ear->seed + 3u);
				float cut = smooth_step(ear->half_length * 0.965f, ear->half_length * 0.99f, -along);

				lit = (0.62f + 0.38f * up - 0.18f * q * (way_x - way_y)) * (1.0f + 0.22f * lines);
				for (int k = 0; k < 3; k++)
				{
					static const float stem[3] = { 0.660f, 0.560f, 0.270f };
					static const float cut_end[3] = { 0.780f, 0.690f, 0.420f };

					color[k] = mix_float(stem[k], cut_end[k], cut) * lit;
				}
				height = thick * up;
				field->roughness[index] = mix_float(field->roughness[index], 0.80f, cover);
			}
			for (int k = 0; k < 3; k++)
			{
				under[k] = mix_float(under[k], color[k], cover);
			}
			field->height[index] = mix_float(field->height[index], ear->level + 0.62f * height, cover);
		}
	}
}

static bool make_corn(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel = meters / (float)size;
	uint32_t draw = settings->seed * 1709u + 107u;
	corn_ear_t *ears = malloc(sizeof(corn_ear_t) * CORN_MAX_EARS);
	int count = 0;

	if (ears == NULL)
	{
		return false;
	}
	for (int i = 0; i < size * size; i++)
	{
		field->color[i * 3 + 0] = 0.30f;
		field->color[i * 3 + 1] = 0.18f;
		field->color[i * 3 + 2] = 0.03f;
		field->roughness[i] = 0.90f;
	}
	// Six layers, each ear tried somewhere until it lies on none of its
	// own layer, or nearly
	for (int layer = 0; layer < 6; layer++)
	{
		int first = count;
		int tries = (int)(meters * meters * 4200.0f);

		for (int attempt = 0; attempt < tries && count < CORN_MAX_EARS; attempt++)
		{
			corn_ear_t *ear = &ears[count];
			bool room = true;
			// (less and less particular as the layer fills)
			float close = 0.98f - 0.30f * (float)attempt / (float)tries;

			ear->x = drystone_next(&draw) * meters;
			ear->y = drystone_next(&draw) * meters;
			ear->angle = drystone_next(&draw) * 2.0f * PI_F;
			ear->half_length = 0.076f + 0.024f * drystone_next(&draw);
			ear->radius = 0.0262f + 0.0050f * drystone_next(&draw);
			ear->level = 0.012f * (float)layer + 0.010f * drystone_next(&draw);
			ear->roll = 64.0f + drystone_next(&draw);
			ear->tone = (0.95f + 0.10f * drystone_next(&draw)) * (0.75f + 0.05f * (float)layer);
			ear->seed = hash_u32(draw);
			for (int other = first; other < count && room; other++)
			{
				room = corn_apart(ear, &ears[other], meters) > close * (ear->radius + ears[other].radius);
			}
			count += room ? 1 : 0;
		}
	}
	printf("  %d ears\n", count);
	for (int i = 0; i < count; i++)
	{
		const corn_ear_t *ear = &ears[i];

		draw_corn_ear(field, ear);
		// Its silk: a wisp of dry threads from its tip, over what is there
		if (hash_unit(5, 0, ear->seed) < 0.34f)
		{
			int threads = 44 + (int)(40.0f * hash_unit(6, 0, ear->seed));

			for (int n = 0; n < threads; n++)
			{
				straw_t thread;
				float fan = 1.7f * (hash_unit(n, 7, ear->seed) - 0.5f);
				float from = ear->half_length * (0.86f + 0.10f * hash_unit(n, 8, ear->seed));
				float aside = 0.45f * ear->radius * (hash_unit(n, 9, ear->seed) - 0.5f);
				float half = 0.5f * (0.022f + 0.042f * hash_unit(n, 10, ear->seed));

				thread.angle = ear->angle + fan;
				thread.x = (ear->x + cosf(ear->angle) * from - sinf(ear->angle) * aside + cosf(thread.angle) * half) / pixel;
				thread.y = (ear->y + sinf(ear->angle) * from + cosf(ear->angle) * aside + sinf(thread.angle) * half) / pixel;
				thread.half_length = half / pixel;
				thread.half_width = fmaxf(0.00042f / pixel, 0.50f);
				thread.bend = 0.75f * (hash_unit(n, 11, ear->seed) - 0.5f);
				thread.level = 1.0f;
				thread.lying = true;
				thread.shade = 0.07f;
				thread.flat = false;
				thread.ear = false;
				thread.joint = 2.0f;
				thread.seed = ear->seed + (uint32_t)n * 13u;
				for (int k = 0; k < 3; k++)
				{
					static const float silk[3] = { 0.960f, 0.760f, 0.420f };
					static const float brown_silk[3] = { 0.800f, 0.560f, 0.270f };

					thread.color[k] = mix_float(silk[k], brown_silk[k], hash_unit(n, 12, ear->seed)) * ear->tone;
				}
				draw_straw(field, &thread);
			}
		}
	}
	free(ears);
	match_average(field, settings->color);
	return true;
}

static bool make_bark_cypress(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float lichen = settings->moss >= 0.0f ? settings->moss : 0.55f;

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				bark_point_t point = cypress_bark_sample(field->meters, settings->seed, lichen, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters);

				height_sum += point.height;
				roughness_sum += point.roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += point.color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	shade_hollows(field, (int)fminf(fmaxf(0.004f / pixel_meters, 2.0f), 8.0f), 0.004f, 0.5f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, (int)fminf(fmaxf(0.008f / pixel_meters, 3.0f), 16.0f), 0.5f);
	return true;
}

// A pine's bark (Pinus): plates up the trunk, a few centimeters across and
// longer up it, parted by a net of furrows (their floors dark, their walls
// a fibrous khaki brown); each plate built of thin flakes in layers, the
// outer ones weathered a mauve gray, the inner ones bright orange where the
// outer have flaked off; a dark pit here and there.

// Cells longer up the picture than across it (across of them round it,
// down of them up it, tiling): the nearest one's number, and how far the
// point is from its edge (picture units, about)
static float long_cells(float u, float v, int across, int down, float jitter, uint32_t seed, int *id_x, int *id_y)
{
	float px = u * (float)across;
	float py = v * (float)down;
	int ix = (int)floorf(px);
	int iy = (int)floorf(py);
	float best = 1e9f;
	float second = 1e9f;

	for (int dy = -1; dy <= 1; dy++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			int gx = wrap_index(ix + dx, across);
			int gy = wrap_index(iy + dy, down);
			float cx = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * jitter;
			float cy = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * jitter;
			float ex = (cx - px) / (float)across;
			float ey = (cy - py) / (float)down;
			float distance = sqrtf(ex * ex + ey * ey);

			if (distance < best)
			{
				second = best;
				best = distance;
				*id_x = gx;
				*id_y = gy;
			}
			else if (distance < second)
			{
				second = distance;
			}
		}
	}
	return 0.5f * (second - best);
}

// A dead broadleaf's bark, an old oak's or beech's gone gray on a stump or
// a fallen log: thick ridges up the trunk, long cells parted by deep
// furrows (their walls fibrous, their floors dark); its faces weathered
// brown, in small flakes; in long patches up it fallen off to the wood,
// lower (the bark's thickness), gray and fibrous, split along its grain;
// moss gathered in the furrows and spreading over the damp patches; pale
// lichen in small rosettes on the ridges
static bark_point_t dead_bark_sample(float meters, uint32_t seed, float moss_amount, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	int across = (int)fmaxf(roundf(meters / 0.045f), 4.0f);
	int down = (int)fmaxf(roundf(meters / 0.28f), 2.0f);
	float warp_u = u + 0.9f / (float)across * tiling_fractal(u, v, across / 3 > 2 ? across / 3 : 2, 3, 0.55f, seed + 1u);
	float warp_v = v + 0.5f / (float)down * tiling_fractal(u, v, across / 2 > 2 ? across / 2 : 2, 3, 0.55f, seed + 2u);
	int ridge_x;
	int ridge_y;
	// (little jitter: long ridges, not plates; the warp bends them)
	float ridge_edge = long_cells(warp_u, warp_v, across, down, 0.3f, seed + 3u, &ridge_x, &ridge_y) * meters;
	float ridge_id = hash_unit(ridge_x, ridge_y, seed + 4u);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 12u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 13u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), 4, 0.6f, seed + 14u);
	float fibers = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), (int)fmaxf(roundf(meters / 0.03f), 16.0f), 2, seed + 15u);
	// (the furrows: wide and deep, ragged)
	float furrow_half = 0.009f + 0.005f * tiling_fractal(u, v, across, 2, 0.5f, seed + 5u) + 0.003f * tiling_fractal(u, v, across * 4, 3, 0.6f, seed + 6u);
	float on_ridge = smooth_step(furrow_half * 0.5f + 0.002f * mottle, furrow_half * 1.4f + 0.002f * mottle, ridge_edge);
	float furrow_floor = 1.0f - smooth_step(0.0f, furrow_half * 0.45f, ridge_edge);
	// (cracks across the ridges, here and there)
	float cross_crack = (1.0f - smooth_step(0.0f, 0.0015f, fabsf(tiling_fractal(u, v * 0.3f, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 2, 0.5f, seed + 16u))))
		* smooth_step(0.8f, 0.9f, hash_unit(ridge_x, ridge_y, seed + 17u)) * 0.0f;
	// Small flakes on the ridges' faces: each its own shade, a fine darker
	// edge, a little raised
	int flake_x;
	int flake_y;
	float flake_edge = long_cells(warp_u + 0.3f / (float)across * tiling_fractal(u, v, across * 2, 2, 0.6f, seed + 25u), warp_v, across * 3, down * 8, 0.8f,
		seed + 26u, &flake_x, &flake_y) * meters;
	float flake_id = hash_unit(flake_x, flake_y, seed + 27u);
	float flake_line = (1.0f - smooth_step(0.0f, 0.0009f, flake_edge)) * on_ridge;
	// Where the bark has fallen off: long patches up the trunk
	float bare_patch = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), (int)fmaxf(roundf(meters / 0.35f), 2.0f), 4, seed + 18u);
	float bare_shift = 0.2f * (ridge_id - 0.5f) + 0.05f * mottle;
	float bare = smooth_step(0.3f, 0.35f, bare_patch + bare_shift);
	float bare_edge = smooth_step(0.25f, 0.3f, bare_patch + bare_shift) * (1.0f - bare);
	float split = (1.0f - smooth_step(0.0f, 0.0012f, fabsf(staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.02f), 8.0f),
		(int)fmaxf(roundf(meters / 0.2f), 4.0f), 2, seed + 19u)))) * bare;
	// Moss: in the furrows, and spreading over the damp patches
	float damp = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.25f), 2.0f), 4, 0.55f, seed + 20u);
	float moss = smooth_step(0.3f, 0.55f, (1.0f - on_ridge) * 0.55f + damp * 0.8f + 0.2f * mottle - 0.55f * (1.0f - moss_amount)) * (1.0f - 0.7f * bare);
	float moss_tufts = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.004f), 16.0f), 3, 0.6f, seed + 21u);
	// Lichen: pale rosettes on the ridges
	cells_t lichen_cells = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.015f), 8.0f), 0.9f, seed + 22u);
	float lichen = (1.0f - smooth_step(0.1f, 0.35f, lichen_cells.nearest + 0.25f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.004f), 16.0f), 2, 0.6f, seed + 24u)))
		* smooth_step(0.86f, 0.92f, hash_unit(lichen_cells.cell_x, lichen_cells.cell_y, seed + 23u)) * on_ridge * (1.0f - bare);
	const float gray[3] = { 0.44f, 0.34f, 0.25f };
	const float brown[3] = { 0.36f, 0.25f, 0.16f };
	const float wall[3] = { 0.34f, 0.24f, 0.16f };
	const float deep[3] = { 0.15f, 0.09f, 0.055f };
	const float wood[3] = { 0.58f, 0.45f, 0.32f };
	const float wood_dark[3] = { 0.32f, 0.23f, 0.15f };
	const float moss_color[3] = { 0.19f, 0.25f, 0.09f };
	const float moss_light[3] = { 0.30f, 0.37f, 0.13f };
	const float lichen_color[3] = { 0.62f, 0.64f, 0.55f };

	for (int k = 0; k < 3; k++)
	{
		float face = mix_float(gray[k], brown[k], smooth_step(-0.3f, 0.5f, blotch) * 0.7f) * (0.86f + 0.26f * ridge_id) * (1.0f + 0.14f * mottle)
			* (0.92f + 0.16f * flake_id) * (1.0f - 0.18f * flake_line);
		float sides = wall[k] * (0.8f + 0.3f * fibers) * (1.0f + 0.2f * mottle);
		float color = mix_float(sides, face * (1.0f + 0.12f * grit), on_ridge);
		float bare_wood = wood[k] * (0.85f + 0.25f * fibers) * (1.0f + 0.15f * mottle);

		color = mix_float(color, deep[k], furrow_floor * 0.4f);
		color *= 1.0f - 0.4f * cross_crack * on_ridge;
		color = mix_float(color, lichen_color[k] * (0.85f + 0.3f * grit), lichen * 0.55f);
		// (the bare wood, its edge where the bark broke off darker)
		bare_wood = mix_float(bare_wood, wood_dark[k], split * 0.8f);
		color = mix_float(color, bare_wood, bare);
		color *= 1.0f - 0.35f * bare_edge;
		color = mix_float(color, mix_float(moss_color[k], moss_light[k], smooth_step(-0.2f, 0.6f, moss_tufts)), moss * 0.8f);
		point.color[k] = color;
	}
	point.height = (1.0f - bare) * (on_ridge * (0.008f * smooth_step(0.0f, 0.025f, ridge_edge - furrow_half * 0.5f) + 0.0007f * flake_id - 0.0004f * flake_line) - 0.006f * furrow_floor
		+ 0.0008f * fibers * (1.0f - on_ridge) - 0.001f * cross_crack * on_ridge + 0.004f) + bare * (-0.001f + 0.0006f * fibers - 0.0015f * split)
		+ moss * 0.0015f * (0.5f + 0.5f * moss_tufts) + 0.0003f * grit + 0.0004f * mottle;
	point.roughness = clamp_unit(0.88f + 0.06f * (1.0f - on_ridge) - 0.05f * bare + 0.04f * moss);
	return point;
}

static bool make_bark_dead(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float moss_amount = settings->moss >= 0.0f ? fminf(settings->moss, 1.0f) : 0.5f;

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				bark_point_t point = dead_bark_sample(field->meters, settings->seed, moss_amount, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters);

				height_sum += point.height;
				roughness_sum += point.roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += point.color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	shade_hollows(field, (int)fminf(fmaxf(0.006f / pixel_meters, 2.0f), 10.0f), 0.006f, 0.12f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, (int)fminf(fmaxf(0.008f / pixel_meters, 3.0f), 16.0f), 0.45f);
	sharpen_color(field, 1, 0.8f);
	return true;
}

// Cells drawn out up the picture: Voronoi cells laid out on a grid across
// cells wide and down cells high, round in the grid's own space (so on the
// picture long, as tall as the grid's cells are): how far the point is from
// its cell's edge on the picture, in meters (meters: the picture's)
static float tall_cells(float u, float v, int across, int down, float jitter, float meters, uint32_t seed, int *id_x, int *id_y)
{
	float px = u * (float)across;
	float py = v * (float)down;
	int ix = (int)floorf(px);
	int iy = (int)floorf(py);
	float centers[9][2];
	int nearest = 0;
	float best = 1e9f;
	float edge = 1e9f;
	// (a cell of the grid on the picture, meters)
	float width = meters / (float)across;
	float height = meters / (float)down;

	for (int n = 0; n < 9; n++)
	{
		int dx = n % 3 - 1;
		int dy = n / 3 - 1;
		int gx = wrap_index(ix + dx, across);
		int gy = wrap_index(iy + dy, down);
		float distance;

		centers[n][0] = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * jitter;
		centers[n][1] = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * jitter;
		distance = (centers[n][0] - px) * (centers[n][0] - px) + (centers[n][1] - py) * (centers[n][1] - py);
		if (distance < best)
		{
			best = distance;
			nearest = n;
			*id_x = gx;
			*id_y = gy;
		}
	}
	// (to each bisector, measured on the picture: the grid's lines there
	// as long as its cells are wide and high)
	for (int n = 0; n < 9; n++)
	{
		float dx;
		float dy;
		float middle_x;
		float middle_y;
		float normal_x;
		float normal_y;
		float distance;

		if (n == nearest)
		{
			continue;
		}
		dx = centers[n][0] - centers[nearest][0];
		dy = centers[n][1] - centers[nearest][1];
		middle_x = 0.5f * (centers[n][0] + centers[nearest][0]);
		middle_y = 0.5f * (centers[n][1] + centers[nearest][1]);
		normal_x = dx / width;
		normal_y = dy / height;
		distance = -((px - middle_x) * dx + (py - middle_y) * dy) / fmaxf(sqrtf(normal_x * normal_x + normal_y * normal_y), 1e-6f);
		edge = fminf(edge, distance);
	}
	return fmaxf(edge, 0.0f);
}

// A pine's bark (after a scanned one): plates standing like islands up the
// trunk, their outlines round and ragged, each worn in thin layers like a
// map's contours at its rim; between them wide furrows full of crumbs and
// fibers, olive gray, greener in places; the plates' skin mauve gray,
// flaked off in smooth patches to the orange and rust under it
static bark_point_t pine_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	int across = (int)fmaxf(roundf(meters / 0.082f), 4.0f);
	int down = (int)fmaxf(roundf(meters / 0.17f), 2.0f);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0032f), 16.0f), 2, 0.6f, seed + 12u);
	float crumbs = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.009f), 16.0f), 4, 0.68f, seed + 16u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), 4, 0.6f, seed + 13u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.35f), 2.0f), 3, 0.55f, seed + 14u);
	float bend = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.13f), 3.0f), 3, 0.55f, seed + 1u);
	float bend_up = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.13f), 3.0f), 3, 0.55f, seed + 2u);
	float fibers = staggered_noise(u + 0.004f * bend / meters, v, (int)fmaxf(roundf(meters / 0.0055f), 16.0f), (int)fmaxf(roundf(meters / 0.035f), 8.0f), 3, seed + 15u);
	float warp_u = u + (0.034f * bend + 0.012f * mottle) / meters;
	float warp_v = v + (0.050f * bend_up + 0.014f * mottle) / meters;
	int plate_x;
	int plate_y;
	int piece_x;
	int piece_y;
	float edge = tall_cells(warp_u, warp_v, across, down, 0.72f, meters, seed + 3u, &plate_x, &plate_y);
	float plate_id = hash_unit(plate_x, plate_y, seed + 4u);
	// The furrows' half width: wide here, a crack there
	float wide = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.11f), 4.0f), 2, 0.5f, seed + 5u);
	float furrow = fmaxf(0.0085f + 0.016f * wide + 0.004f * (plate_id - 0.5f), 0.0012f);
	// (how far in over the plate's rim, its outline torn)
	float inside = edge - furrow + 0.0055f * crumbs + 0.005f * mottle;
	float on_plate = smooth_step(-0.0004f, 0.0012f, inside);
	// (what fills them lies in layers, along the plates' sides, wavy, broken)
	float flow = sinf(2.0f * PI_F * (edge / 0.0048f + 1.6f * mottle + 1.3f * crumbs)) * smooth_step(-0.45f, 0.15f, crumbs + 0.6f * mottle);
	// Pieces of a plate, thin cracks between them, each a little higher or
	// lower
	float piece_edge = tall_cells(warp_u + 0.004f * crumbs / meters, warp_v + 0.005f * mottle / meters, across * 2, down * 2 + 1, 0.95f, meters, seed + 8u, &piece_x, &piece_y);
	float piece_id = hash_unit(piece_x, piece_y, seed + 9u);
	float crack = (1.0f - smooth_step(0.0003f, 0.0013f, piece_edge)) * smooth_step(-0.15f, 0.1f, crumbs + 0.4f * mottle) * on_plate;
	// Its rim in steps: layers, each let further out, wide or narrow
	float rim_wide = 0.005f + 0.009f * smooth_step(-0.35f, 0.4f, mottle + 0.5f * (piece_id - 0.5f));
	float up_rim = clamp_unit(inside / rim_wide);
	float layer_at = up_rim * 3.0f + 0.5f * crumbs * (1.0f - up_rim);
	float layer = clamp_unit(floorf(layer_at) / 3.0f);
	float layer_edge = (1.0f - smooth_step(0.0f, 0.3f, layer_at - floorf(layer_at))) * (1.0f - smooth_step(0.9f, 1.0f, up_rim));
	// The skin, flaked off: whole patches, following the pieces some
	float flaked = tiling_fractal(warp_u + 0.31f, warp_v, (int)fmaxf(roundf(meters / 0.075f), 4.0f), 3, 0.55f, seed + 10u) + 0.55f * (piece_id - 0.5f) + 0.3f * (plate_id - 0.5f)
		+ 0.12f * crumbs + 0.22f * blotch;
	float bare = smooth_step(0.05f, 0.10f, flaked);
	float skin_edge = (1.0f - smooth_step(0.0f, 0.045f, fabsf(flaked - 0.055f))) * on_plate;
	// (deeper in a patch the brighter)
	float bright = smooth_step(0.06f, 0.4f, flaked + 0.25f * mottle);
	float green = smooth_step(-0.1f, 0.4f, blotch + 0.5f * bend);
	// (hollows in the furrows, nearly black)
	float hollow = (1.0f - on_plate) * smooth_step(0.28f, 0.6f, -crumbs - 0.25f * flow + 0.6f * mottle + 0.4f * blotch) * smooth_step(-0.012f, -0.004f, inside);
	const float gray[3] = { 0.50f, 0.435f, 0.39f };
	const float mauve[3] = { 0.44f, 0.355f, 0.315f };
	const float orange[3] = { 0.575f, 0.335f, 0.195f };
	const float salmon[3] = { 0.52f, 0.375f, 0.30f };
	const float rust[3] = { 0.475f, 0.285f, 0.19f };
	const float olive[3] = { 0.40f, 0.34f, 0.255f };
	const float gray_green[3] = { 0.385f, 0.36f, 0.285f };
	const float deep[3] = { 0.16f, 0.125f, 0.095f };

	for (int k = 0; k < 3; k++)
	{
		float skin = mix_float(mauve[k], gray[k], clamp_unit(0.5f + 1.1f * mottle + 0.7f * (piece_id - 0.5f))) * (0.92f + 0.16f * plate_id);
		// (thin there: what is under it glowing through)
		skin = mix_float(skin, salmon[k], 0.75f * smooth_step(-0.3f, 0.12f, flaked + 0.3f * crumbs));
		float under = mix_float(rust[k], orange[k], bright) * (1.0f + 0.16f * mottle);
		float face = mix_float(skin * (1.0f + 0.1f * crumbs), under * (1.0f + 0.05f * crumbs), bare);
		float floor_color = mix_float(olive[k], gray_green[k], green) * (1.0f + 0.42f * crumbs) * (1.0f + 0.13f * flow) * (1.0f + 0.12f * fibers) * (1.0f + 0.25f * grit);
		// (its rim: the layers' own edges, rusty brown, dirt on them)
		float rim = mix_float(floor_color, mix_float(rust[k], skin, 0.45f), 0.35f + 0.65f * layer);

		face = mix_float(rim, face, smooth_step(0.75f, 1.0f, up_rim));
		face *= (1.0f + 0.12f * grit) * (1.0f - 0.3f * layer_edge) * (1.0f - 0.18f * skin_edge * bare);
		face = mix_float(face, deep[k], 0.6f * crack);
		point.color[k] = mix_float(mix_float(floor_color, deep[k], 0.65f * hollow), face, on_plate);
	}
	point.height = on_plate * (0.0035f + 0.0030f * layer + 0.0022f * smooth_step(0.0f, 0.03f, inside) + 0.0012f * piece_id - 0.0010f * bare - 0.0011f * crack + 0.0004f * mottle
		+ 0.0001f * crumbs) + (1.0f - on_plate) * (0.0018f * crumbs + 0.0007f * flow + 0.0003f * fibers - 0.0022f * hollow - 0.0015f * smooth_step(0.0f, 0.02f, -inside)) + 0.00018f * grit;
	point.roughness = clamp_unit(0.86f + 0.05f * (1.0f - on_plate) - 0.10f * bare * on_plate + 0.03f * crumbs);
	return point;
}

// A living broadleaf's bark, an oak's or an ash's: thick ridges up the
// trunk, parting and joining again round long furrows between them (a net
// drawn out up it, not cells); the ridges' tops gray, rounded, broken across
// here and there by cracks, small flakes on them; the furrows' walls brown
// and fibrous, their floors deep; pale lichen and green algae in patches
static bark_point_t oak_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	// (the net bent: its lines wander)
	float warp = 0.02f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.25f), 2.0f), 3, 0.6f, seed + 1u);
	// The furrows: round long cells drawn out up the trunk (their edges a
	// net of long diamonds), and finer, shallower ones splitting the ridges
	int big_x;
	int big_y;
	int fine_x;
	int fine_y;
	float big_edge = tall_cells(u + warp, v, (int)fmaxf(roundf(meters / 0.06f), 4.0f), (int)fmaxf(roundf(meters / 0.3f), 2.0f), 0.9f, meters, seed + 2u,
		&big_x, &big_y);
	float fine_edge = tall_cells(u + warp * 0.6f, v, (int)fmaxf(roundf(meters / 0.03f), 4.0f), (int)fmaxf(roundf(meters / 0.18f), 2.0f), 0.9f, meters, seed + 3u,
		&fine_x, &fine_y);
	// (their edges ragged, torn: a few millimeters)
	float wobble = 0.003f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.012f), 16.0f), 3, 0.65f, seed + 4u)
		+ 0.0015f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.004f), 16.0f), (int)fmaxf(roundf(meters / 0.02f), 16.0f), 2, seed + 16u);
	float big_distance = big_edge + wobble;
	// (the fine ones only on some ridges)
	float fine_distance = fine_edge + wobble + 0.003f + (hash_unit(fine_x, fine_y, seed + 18u) < 0.5f ? 1.0f : 0.0f);
	float edge = fminf(big_distance, fine_distance);
	float deep_share = big_distance < fine_distance ? 1.0f : 0.45f;
	float furrow_half = 0.009f + 0.004f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 2, 0.5f, seed + 5u);
	float on_ridge = smooth_step(furrow_half * 0.7f, furrow_half * 1.1f, edge);
	float furrow_floor = (1.0f - smooth_step(0.0f, furrow_half * 0.5f, edge)) * deep_share;
	// Cracks across the ridges: short, here and there
	float across_noise = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.1f), 4.0f), (int)fmaxf(roundf(meters / 0.035f), 8.0f), 2, seed + 6u);
	float crack_patch = smooth_step(-0.1f, 0.2f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 2, 0.5f, seed + 7u));
	float cross_crack = (1.0f - smooth_step(0.0f, 0.08f, fabsf(across_noise) + 0.04f * wobble / 0.002f)) * crack_patch * on_ridge;
	// Texture over all
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 8u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 9u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), 4, 0.6f, seed + 10u);
	float fibers = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), (int)fmaxf(roundf(meters / 0.03f), 16.0f), 2, seed + 11u);
	int flake_x;
	int flake_y;
	float flake_edge = long_cells(u + warp, v, (int)fmaxf(roundf(meters / 0.02f), 8.0f), (int)fmaxf(roundf(meters / 0.05f), 8.0f), 0.85f, seed + 12u,
		&flake_x, &flake_y) * meters;
	float flake_id = hash_unit(flake_x, flake_y, seed + 13u);
	float flake_line = (1.0f - smooth_step(0.0f, 0.0006f, flake_edge)) * on_ridge * 0.4f;
	// (the ridges' tops rough: lumps and pits)
	float lumps = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.008f), 16.0f), 3, 0.6f, seed + 17u);
	// Lichen and algae: patches on the ridges
	float lichen_patch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), 4, 0.6f, seed + 14u);
	float lichen = smooth_step(0.25f, 0.4f, lichen_patch + 0.15f * grit) * on_ridge;
	float algae = smooth_step(0.1f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.25f), 2.0f), 4, 0.6f, seed + 15u));
	const float gray[3] = { 0.47f, 0.44f, 0.40f };
	const float brown_gray[3] = { 0.41f, 0.35f, 0.29f };
	const float wall[3] = { 0.31f, 0.24f, 0.18f };
	const float deep[3] = { 0.11f, 0.08f, 0.06f };
	const float lichen_color[3] = { 0.60f, 0.62f, 0.52f };
	const float algae_color[3] = { 0.36f, 0.41f, 0.24f };

	for (int k = 0; k < 3; k++)
	{
		float face = mix_float(gray[k], brown_gray[k], smooth_step(-0.3f, 0.5f, blotch) * 0.8f) * (1.0f + 0.14f * mottle) * (0.93f + 0.14f * flake_id)
			* (1.0f - 0.25f * flake_line) * (1.0f + 0.15f * grit) * (1.0f + 0.18f * lumps) * (0.9f + 0.18f * fibers)
			// (rounded off towards the furrows: darker down their shoulders)
			* (0.72f + 0.28f * smooth_step(furrow_half, furrow_half + 0.012f, edge));
		float sides = wall[k] * (0.8f + 0.3f * fibers) * (1.0f + 0.2f * mottle);
		float color = mix_float(sides, face, on_ridge);

		color = mix_float(color, deep[k], furrow_floor * 0.7f);
		color *= 1.0f - 0.55f * cross_crack;
		color = mix_float(color, algae_color[k] * (0.85f + 0.3f * mottle), algae * 0.35f);
		color = mix_float(color, lichen_color[k] * (0.85f + 0.3f * grit), lichen * 0.5f);
		point.color[k] = color;
	}
	point.height = on_ridge * (0.006f + 0.003f * smooth_step(0.0f, 0.015f, edge - furrow_half) + 0.0008f * flake_id - 0.0005f * flake_line + 0.0006f * lumps)
		- 0.006f * furrow_floor - 0.0015f * cross_crack + 0.0008f * fibers * (1.0f - on_ridge) + 0.0003f * grit + 0.0004f * mottle + 0.0004f * lichen;
	point.roughness = clamp_unit(0.86f + 0.06f * (1.0f - on_ridge) - 0.04f * lichen);
	return point;
}

// One of a horse chestnut's bark's lumps, at a point: how far inside its
// outline (meters, below 0 outside), and its surface's height there
typedef struct
{
	float inside;
	float height;
	float layer;                   // which lies over which (the higher)
	float id;                      // 0..1, its own
} bark_lump_t;

// The lump of a cell of the grid (ix, iy: its number, not yet wrapped;
// across and down cells of them), at (u, v). A thick scale longer up the
// trunk than across it, a little askew, its ends round; its lower end the
// thicker, standing off the trunk
static bark_lump_t chestnut_lump(float u, float v, int ix, int iy, int across, int down, float meters, uint32_t seed)
{
	int gx = wrap_index(ix, across);
	int gy = wrap_index(iy, down);
	float cell_wide = meters / (float)across;
	float cell_high = meters / (float)down;
	// (every other column half a lump up, all of them a little off)
	float cx = ((float)ix + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.6f) * cell_wide;
	float cy = ((float)iy + 0.5f + 0.5f * (float)(gx & 1) + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.7f) * cell_high;
	float half_wide = cell_wide * (0.34f + 0.26f * hash_unit(gx, gy, seed + 2u));
	float half_high = cell_high * (0.28f + 0.36f * hash_unit(gx, gy, seed + 3u));
	float askew = (hash_unit(gx, gy, seed + 4u) - 0.5f) * 0.4f;
	float px = u * meters - cx;
	float py = v * meters - cy;
	float x = px + py * askew;
	float y = py - px * askew + px * (hash_unit(gx, gy, seed + 9u) - 0.5f) * 0.9f;
	// (down the picture is down the trunk)
	float down_it = clamp_unit(0.5f + 0.5f * y / half_high);
	float corner = half_wide * (0.15f + 0.45f * hash_unit(gx, gy, seed + 7u));
	float qx = fabsf(x) - half_wide * (0.8f + 0.2f * down_it) + corner;
	float qy = fabsf(y) - half_high + corner;
	float outside = sqrtf(fmaxf(qx, 0.0f) * fmaxf(qx, 0.0f) + fmaxf(qy, 0.0f) * fmaxf(qy, 0.0f)) + fminf(fmaxf(qx, qy), 0.0f) - corner;
	bark_lump_t lump;

	lump.inside = -outside;
	lump.layer = hash_unit(gx, gy, seed + 13u);
	lump.id = hash_unit(gx, gy, seed + 10u);
	lump.height = 0.004f + 0.003f * lump.layer + 0.004f * down_it * down_it * hash_unit(gx, gy, seed + 11u)
		+ 0.0022f * smooth_step(0.0f, 0.006f, lump.inside);
	// (not everywhere)
	if (hash_unit(gx, gy, seed + 14u) < 0.42f)
	{
		lump.inside = -1.0f;
	}
	return lump;
}

// An old horse chestnut's bark (after a photograph): narrow low ridges up
// the trunk, three or four centimeters across, leaning a little, broken
// across every hand's width or less into blocks; thick scales standing on
// them, their lower ends off the trunk, dark under them; all of it rough,
// flaking in small steps; between them thin cracks, open here, closed
// there; a light beige gray, browner where flakes came off
static bark_point_t chestnut_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	// (the lumps' grid: an even number of columns, every other one half a
	// lump up)
	int across = 2 * (int)fmaxf(roundf(meters / 0.056f), 2.0f);
	int down = (int)fmaxf(roundf(meters / 0.075f), 2.0f);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 40u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 41u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 3.0f), 4, 0.6f, seed + 42u);
	float wander = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.035f), 8.0f), 4, 0.62f, seed + 44u);
	float wander_up = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.035f), 8.0f), 4, 0.62f, seed + 51u);
	float bend = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.25f), 2.0f), 2, 0.5f, seed + 45u);
	// (everything's outlines bent and torn)
	float warp_u = u + (0.018f * bend + 0.008f * wander) / meters;
	float warp_v = v + 0.016f * wander_up / meters;
	int ix = (int)floorf(warp_u * (float)across);
	int iy = (int)floorf(warp_v * (float)down);
	int ridge_x;
	int ridge_y;
	int block_x;
	int block_y;
	float ridge_edge = tall_cells(warp_u, warp_v, (int)fmaxf(roundf(meters / 0.028f), 4.0f), (int)fmaxf(roundf(meters / 0.2f), 2.0f), 0.8f, meters, seed + 20u,
		&ridge_x, &ridge_y);
	float block_edge = tall_cells(warp_u, warp_v, (int)fmaxf(roundf(meters / 0.026f), 4.0f), (int)fmaxf(roundf(meters / 0.055f), 2.0f), 0.9f, meters, seed + 23u,
		&block_x, &block_y);
	float block_id = hash_unit(block_x, block_y, seed + 27u);
	float layer = 0.4f * hash_unit(ridge_x, ridge_y, seed + 28u) + 0.6f * hash_unit(block_x, block_y, seed + 30u);
	// (the cracks: open along the ridges, mostly closed across them)
	float open = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 4.0f), 3, 0.55f, seed + 31u);
	float ridge_half = 0.0026f * clamp_unit(0.42f + 1.5f * open);
	float block_half = 0.0013f * clamp_unit(0.3f + 1.6f * open);
	bark_lump_t near_ones[25];
	int top = -1;
	float shadow = 0.0f;
	float height;
	float inside;
	float id;
	float seam = 0.0f;
	// Flaking: small flakes in layers, each its own height, slope and tone,
	// angular, torn; and smaller ones on them
	float torn_u = warp_u + 0.0035f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.009f), 16.0f), 3, 0.65f, seed + 54u) / meters;
	float torn_v = warp_v + 0.0035f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.009f), 16.0f), 3, 0.65f, seed + 55u) / meters;
	int flake_x;
	int flake_y;
	int chip_x;
	int chip_y;
	float flake_edge = tall_cells(torn_u, torn_v, (int)fmaxf(roundf(meters / 0.014f), 8.0f), (int)fmaxf(roundf(meters / 0.017f), 8.0f), 0.95f, meters, seed + 56u,
		&flake_x, &flake_y);
	float chip_edge = tall_cells(torn_u, torn_v, (int)fmaxf(roundf(meters / 0.0065f), 16.0f), (int)fmaxf(roundf(meters / 0.0075f), 16.0f), 0.95f, meters, seed + 57u,
		&chip_x, &chip_y);
	float flake = hash_unit(flake_x, flake_y, seed + 58u);
	float chip = hash_unit(chip_x, chip_y, seed + 59u);
	// (the high ones' edges dark round them only where the one is low)
	float flake_foot = (1.0f - smooth_step(0.0f, 0.0016f, flake_edge)) * (1.0f - smooth_step(0.2f, 0.6f, flake));
	float chip_foot = (1.0f - smooth_step(0.0f, 0.0009f, chip_edge)) * (1.0f - smooth_step(0.1f, 0.4f, chip));
	// (short thin cracks across the blocks, here and there)
	float across_noise = stretched_noise(u + 0.004f * wander, v + 0.004f * mottle, (int)fmaxf(roundf(meters / 0.03f), 4.0f), (int)fmaxf(roundf(meters / 0.011f), 8.0f), 2, seed + 47u);
	float crack = (1.0f - smooth_step(0.015f, 0.06f, fabsf(across_noise)))
		* smooth_step(0.05f, 0.25f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.045f), 8.0f), 2, 0.5f, seed + 49u));
	// (and coarse grain on all of it)
	float lumps = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.007f), 16.0f), 3, 0.62f, seed + 53u);
	const float light[3] = { 0.70f, 0.635f, 0.545f };
	const float brown[3] = { 0.565f, 0.485f, 0.405f };
	const float deep[3] = { 0.13f, 0.10f, 0.075f };
	const float algae_color[3] = { 0.50f, 0.54f, 0.38f };

	for (int n = 0; n < 25; n++)
	{
		near_ones[n] = chestnut_lump(warp_u, warp_v, ix + n % 5 - 2, iy + n / 5 - 2, across, down, meters, seed);
		if (near_ones[n].inside > 0.0f && (top < 0 || near_ones[n].layer > near_ones[top].layer))
		{
			top = n;
		}
	}
	if (top < 0)
	{
		inside = fminf(ridge_edge - ridge_half, block_edge - block_half);
		seam = fmaxf((1.0f - smooth_step(ridge_half * 0.5f, ridge_half * 1.25f + 0.0002f, ridge_edge)) * smooth_step(0.0004f, 0.0012f, ridge_half),
			(1.0f - smooth_step(block_half * 0.5f, block_half * 1.25f + 0.0002f, block_edge)) * smooth_step(0.0004f, 0.0012f, block_half));
		// (round across: lower towards the ridges' sides)
		height = 0.0035f * layer + 0.0025f * smooth_step(0.0f, 0.007f, ridge_edge) + 0.0015f * smooth_step(0.0f, 0.008f, block_edge) - 0.0035f - 0.006f * seam;
		id = block_id;
	}
	else
	{
		inside = near_ones[top].inside;
		height = near_ones[top].height;
		id = near_ones[top].id;
	}
	// What stands over it near by keeps the light off it: the more, the
	// higher that is and the nearer its edge; more under than beside it
	for (int n = 0; n < 25; n++)
	{
		float over = near_ones[n].height - height;

		if (n != top && over > 0.0f && near_ones[n].inside <= 0.0f && (top < 0 || near_ones[n].layer > near_ones[top].layer))
		{
			float share = clamp_unit(1.0f + near_ones[n].inside / (0.0012f + 0.55f * over));

			shadow = fmaxf(shadow, share * clamp_unit(over / 0.008f));
		}
	}
	{
		float algae = smooth_step(0.2f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.12f), 2.0f), 4, 0.65f, seed + 50u) + 0.3f * grit);
		// (browner where it flaked deeper, and in patches)
		float browner = clamp_unit(0.42f - 0.5f * (flake - 0.5f) + 0.6f * (id - 0.5f) + 0.9f * blotch + 0.5f * mottle);
		float tone = 0.93f + 0.14f * id;

		for (int k = 0; k < 3; k++)
		{
			float color = mix_float(light[k], brown[k], browner) * tone;

			color *= (1.0f + 0.22f * mottle) * (1.0f + 0.24f * lumps) * (1.0f + 0.2f * grit) * (1.0f - 0.4f * flake_foot) * (1.0f - 0.25f * chip_foot) * (0.86f + 0.2f * flake + 0.12f * chip) * (1.0f - 0.5f * crack);
			// (its sides falling to the cracks darker)
			color *= 0.74f + 0.26f * smooth_step(0.0f, 0.005f, fmaxf(inside, 0.0f));
			color = mix_float(color, algae_color[k] * (0.9f + 0.3f * mottle), algae * 0.35f);
			color *= 1.0f - 0.72f * shadow;
			point.color[k] = mix_float(color, deep[k], seam * 0.92f);
		}
	}
	point.height = height - 0.0014f * (1.0f - smooth_step(0.0f, 0.002f, fmaxf(inside, 0.0f))) + (1.0f - seam) * (0.0022f * flake * smooth_step(0.0f, 0.0012f, flake_edge) + 0.0007f * chip * smooth_step(0.0f, 0.0008f, chip_edge) + 0.0011f * lumps
		+ 0.00025f * grit + 0.0012f * mottle - 0.0009f * crack);
	point.roughness = clamp_unit(0.88f + 0.05f * seam + 0.04f * shadow);
	return point;
}

// A linden's bark: many narrow ridges close together up the trunk, wavy,
// parting and joining round narrow furrows; the ridges flat topped, broken
// across into short flaky lengths; gray beige, pinkish tan where flakes
// came off, the furrows dark; yellow green algae over much of it, white
// lichen in small spots
static bark_point_t linden_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	// (the net bent: its lines wander)
	float warp = 0.035f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), 3, 0.55f, seed + 1u)
		+ 0.008f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), 2, 0.5f, seed + 19u);
	// The furrows: round long cells drawn out up the trunk (their edges a
	// net of long diamonds), and finer, shallower ones splitting the ridges
	int big_x;
	int big_y;
	int fine_x;
	int fine_y;
	float big_edge = tall_cells(u + warp, v, (int)fmaxf(roundf(meters / 0.035f), 4.0f), (int)fmaxf(roundf(meters / 0.16f), 2.0f), 0.9f, meters, seed + 2u,
		&big_x, &big_y);
	float fine_edge = tall_cells(u + warp * 0.6f, v, (int)fmaxf(roundf(meters / 0.017f), 4.0f), (int)fmaxf(roundf(meters / 0.1f), 2.0f), 0.9f, meters, seed + 3u,
		&fine_x, &fine_y);
	// (their edges ragged, torn: a few millimeters)
	float wobble = 0.002f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.012f), 16.0f), 3, 0.65f, seed + 4u)
		+ 0.0015f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.004f), 16.0f), (int)fmaxf(roundf(meters / 0.02f), 16.0f), 2, seed + 16u);
	float big_distance = big_edge + wobble;
	// (the fine ones only on some ridges)
	float fine_distance = fine_edge + wobble + 0.003f + (hash_unit(fine_x, fine_y, seed + 18u) < 0.6f ? 1.0f : 0.0f);
	float edge = fminf(big_distance, fine_distance);
	float deep_share = big_distance < fine_distance ? 1.0f : 0.45f;
	float furrow_half = 0.0055f + 0.002f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 2, 0.5f, seed + 5u);
	float on_ridge = smooth_step(furrow_half * 0.7f, furrow_half * 1.1f, edge);
	float furrow_floor = (1.0f - smooth_step(0.0f, furrow_half * 0.5f, edge)) * deep_share;
	// Cracks across the ridges: short, here and there
	// (many: the ridges broken into short lengths, a few centimeters)
	float across_noise = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.05f), 4.0f), (int)fmaxf(roundf(meters / 0.018f), 8.0f), 2, seed + 6u);
	float crack_patch = smooth_step(0.0f, 0.25f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 2, 0.5f, seed + 7u));
	float cross_crack = (1.0f - smooth_step(0.0f, 0.06f, fabsf(across_noise) + 0.03f * wobble / 0.002f)) * crack_patch * on_ridge;
	// Texture over all
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 8u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 9u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), 4, 0.6f, seed + 10u);
	float fibers = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), (int)fmaxf(roundf(meters / 0.03f), 16.0f), 2, seed + 11u);
	int flake_x;
	int flake_y;
	float flake_edge = long_cells(u + warp, v, (int)fmaxf(roundf(meters / 0.02f), 8.0f), (int)fmaxf(roundf(meters / 0.05f), 8.0f), 0.85f, seed + 12u,
		&flake_x, &flake_y) * meters;
	float flake_id = hash_unit(flake_x, flake_y, seed + 13u);
	float flake_line = (1.0f - smooth_step(0.0f, 0.0006f, flake_edge)) * on_ridge * 0.4f;
	// (the ridges' tops rough: lumps and pits)
	float lumps = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.008f), 16.0f), 3, 0.6f, seed + 17u);
	// Lichen and algae: patches on the ridges
	float lichen_patch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), 4, 0.6f, seed + 14u);
	// (the lichen small white spots; the algae over much of it, in the
	// furrows' shoulders most)
	float lichen = smooth_step(0.5f, 0.58f, lichen_patch + 0.35f * grit) * on_ridge;
	float algae = smooth_step(-0.1f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 2.0f), 4, 0.6f, seed + 15u) + 0.35f * mottle + 0.2f * grit);
	// (where flakes came off: pinkish tan, fresh)
	float fresh = smooth_step(0.88f, 0.92f, flake_id) * on_ridge * smooth_step(0.0f, 0.3f, lumps + 0.2f);
	const float gray[3] = { 0.68f, 0.64f, 0.56f };
	const float brown_gray[3] = { 0.64f, 0.55f, 0.46f };
	const float wall[3] = { 0.30f, 0.25f, 0.20f };
	const float deep[3] = { 0.10f, 0.08f, 0.06f };
	const float lichen_color[3] = { 0.82f, 0.82f, 0.78f };
	const float algae_color[3] = { 0.52f, 0.55f, 0.30f };
	const float fresh_color[3] = { 0.66f, 0.50f, 0.42f };

	for (int k = 0; k < 3; k++)
	{
		float face = mix_float(gray[k], brown_gray[k], smooth_step(-0.3f, 0.5f, blotch) * 0.8f) * (1.0f + 0.14f * mottle) * (0.93f + 0.14f * flake_id)
			* (1.0f - 0.25f * flake_line) * (1.0f + 0.15f * grit) * (1.0f + 0.18f * lumps) * (0.9f + 0.18f * fibers)
			// (rounded off towards the furrows: darker down their shoulders)
			// (flat topped: dark only right at their edges)
			* (0.65f + 0.35f * smooth_step(furrow_half, furrow_half + 0.005f, edge));
		float sides = wall[k] * (0.8f + 0.3f * fibers) * (1.0f + 0.2f * mottle);
		float color = mix_float(sides, face, on_ridge);

		color = mix_float(color, deep[k], furrow_floor * 0.85f);
		color *= 1.0f - 0.55f * cross_crack;
		color = mix_float(color, fresh_color[k] * (0.9f + 0.2f * grit), fresh * 0.5f);
		color = mix_float(color, algae_color[k] * (0.85f + 0.3f * mottle), algae * 0.42f * (0.4f + 0.6f * on_ridge));
		color = mix_float(color, lichen_color[k] * (0.9f + 0.2f * grit), lichen * 0.8f);
		point.color[k] = color;
	}
	point.height = on_ridge * (0.007f + 0.0015f * smooth_step(0.0f, 0.006f, edge - furrow_half) + 0.0008f * flake_id - 0.0005f * flake_line + 0.0006f * lumps)
		- 0.006f * furrow_floor - 0.0015f * cross_crack + 0.0008f * fibers * (1.0f - on_ridge) + 0.0003f * grit + 0.0004f * mottle + 0.0004f * lichen;
	point.roughness = clamp_unit(0.86f + 0.06f * (1.0f - on_ridge) - 0.04f * lichen);
	return point;
}

// A (black) poplar's bark: long straight ridges up the trunk, broad, cut
// by deep dark furrows, parting and joining far apart; their tops gray,
// rough, cracked across now and then; little algae, a few pale lichen
// spots
static bark_point_t poplar_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	// (the net bent: its lines wander)
	float warp = 0.015f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), 3, 0.55f, seed + 1u)
		+ 0.004f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), 2, 0.5f, seed + 19u);
	// The furrows: round long cells drawn out up the trunk (their edges a
	// net of long diamonds), and finer, shallower ones splitting the ridges
	int big_x;
	int big_y;
	int fine_x;
	int fine_y;
	float big_edge = tall_cells(u + warp, v, (int)fmaxf(roundf(meters / 0.055f), 4.0f), (int)fmaxf(roundf(meters / 0.4f), 2.0f), 0.9f, meters, seed + 2u,
		&big_x, &big_y);
	float fine_edge = tall_cells(u + warp * 0.6f, v, (int)fmaxf(roundf(meters / 0.028f), 4.0f), (int)fmaxf(roundf(meters / 0.25f), 2.0f), 0.9f, meters, seed + 3u,
		&fine_x, &fine_y);
	// (their edges ragged, torn: a few millimeters)
	float wobble = 0.002f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.012f), 16.0f), 3, 0.65f, seed + 4u)
		+ 0.0015f * staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.004f), 16.0f), (int)fmaxf(roundf(meters / 0.02f), 16.0f), 2, seed + 16u);
	float big_distance = big_edge + wobble;
	// (the fine ones only on some ridges)
	float fine_distance = fine_edge + wobble + 0.003f + (hash_unit(fine_x, fine_y, seed + 18u) < 0.7f ? 1.0f : 0.0f);
	float edge = fminf(big_distance, fine_distance);
	float deep_share = big_distance < fine_distance ? 1.0f : 0.45f;
	float furrow_half = 0.008f + 0.003f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 2, 0.5f, seed + 5u);
	float on_ridge = smooth_step(furrow_half * 0.7f, furrow_half * 1.1f, edge);
	float furrow_floor = (1.0f - smooth_step(0.0f, furrow_half * 0.5f, edge)) * deep_share;
	// Cracks across the ridges: short, here and there
	// (many: the ridges broken into short lengths, a few centimeters)
	float across_noise = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.05f), 4.0f), (int)fmaxf(roundf(meters / 0.018f), 8.0f), 2, seed + 6u);
	float crack_patch = smooth_step(0.15f, 0.35f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 2, 0.5f, seed + 7u));
	float cross_crack = (1.0f - smooth_step(0.0f, 0.06f, fabsf(across_noise) + 0.03f * wobble / 0.002f)) * crack_patch * on_ridge;
	// Texture over all
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 8u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 9u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), 4, 0.6f, seed + 10u);
	float fibers = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), (int)fmaxf(roundf(meters / 0.03f), 16.0f), 2, seed + 11u);
	int flake_x;
	int flake_y;
	float flake_edge = long_cells(u + warp, v, (int)fmaxf(roundf(meters / 0.02f), 8.0f), (int)fmaxf(roundf(meters / 0.05f), 8.0f), 0.85f, seed + 12u,
		&flake_x, &flake_y) * meters;
	float flake_id = hash_unit(flake_x, flake_y, seed + 13u);
	float flake_line = (1.0f - smooth_step(0.0f, 0.0006f, flake_edge)) * on_ridge * 0.4f;
	// (the ridges' tops rough: lumps and pits)
	float lumps = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.008f), 16.0f), 3, 0.6f, seed + 17u);
	// Lichen and algae: patches on the ridges
	float lichen_patch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), 4, 0.6f, seed + 14u);
	// (the lichen small white spots; the algae over much of it, in the
	// furrows' shoulders most)
	float lichen = smooth_step(0.55f, 0.62f, lichen_patch + 0.35f * grit) * on_ridge;
	float algae = smooth_step(-0.1f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 2.0f), 4, 0.6f, seed + 15u) + 0.35f * mottle + 0.2f * grit);
	// (where flakes came off: pinkish tan, fresh)
	float fresh = smooth_step(0.94f, 0.97f, flake_id) * on_ridge * smooth_step(0.0f, 0.3f, lumps + 0.2f);
	const float gray[3] = { 0.58f, 0.57f, 0.53f };
	const float brown_gray[3] = { 0.52f, 0.49f, 0.44f };
	const float wall[3] = { 0.27f, 0.24f, 0.21f };
	const float deep[3] = { 0.10f, 0.08f, 0.06f };
	const float lichen_color[3] = { 0.82f, 0.82f, 0.78f };
	const float algae_color[3] = { 0.46f, 0.50f, 0.34f };
	const float fresh_color[3] = { 0.60f, 0.50f, 0.42f };

	for (int k = 0; k < 3; k++)
	{
		float face = mix_float(gray[k], brown_gray[k], smooth_step(-0.3f, 0.5f, blotch) * 0.8f) * (1.0f + 0.14f * mottle) * (0.93f + 0.14f * flake_id)
			* (1.0f - 0.25f * flake_line) * (1.0f + 0.15f * grit) * (1.0f + 0.18f * lumps) * (0.9f + 0.18f * fibers)
			// (rounded off towards the furrows: darker down their shoulders)
			// (flat topped: dark only right at their edges)
			* (0.65f + 0.35f * smooth_step(furrow_half, furrow_half + 0.005f, edge));
		float sides = wall[k] * (0.8f + 0.3f * fibers) * (1.0f + 0.2f * mottle);
		float color = mix_float(sides, face, on_ridge);

		color = mix_float(color, deep[k], furrow_floor * 0.85f);
		color *= 1.0f - 0.55f * cross_crack;
		color = mix_float(color, fresh_color[k] * (0.9f + 0.2f * grit), fresh * 0.5f);
		color = mix_float(color, algae_color[k] * (0.85f + 0.3f * mottle), algae * 0.2f * (0.4f + 0.6f * on_ridge));
		color = mix_float(color, lichen_color[k] * (0.9f + 0.2f * grit), lichen * 0.8f);
		point.color[k] = color;
	}
	point.height = on_ridge * (0.01f + 0.002f * smooth_step(0.0f, 0.006f, edge - furrow_half) + 0.0008f * flake_id - 0.0005f * flake_line + 0.0006f * lumps)
		- 0.006f * furrow_floor - 0.0015f * cross_crack + 0.0008f * fibers * (1.0f - on_ridge) + 0.0003f * grit + 0.0004f * mottle + 0.0004f * lichen;
	point.roughness = clamp_unit(0.86f + 0.06f * (1.0f - on_ridge) - 0.04f * lichen);
	return point;
}

// A sycamore maple's bark (Acer pseudoplatanus): smooth, pale gray, flaking
// off in thin irregular plates a few centimeters across; where one has come
// away the younger bark under it, lower, smoother, a pinkish buff, paler or
// more orange from plate to plate; the plates' edges a fine dark crack,
// lifted a little; short dark lenticels across it; green algae in patches
static bark_point_t maple_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float warp_u = 0.012f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.04f), 8.0f), 3, 0.55f, seed + 1u);
	float warp_v = 0.012f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.04f), 8.0f), 3, 0.55f, seed + 2u);
	int cells = (int)fmaxf(roundf(meters / 0.075f), 4.0f);
	cells_t plate = tiling_cells(u + warp_u, v + warp_v, cells, 0.95f, seed + 3u);
	float plate_id = hash_unit(plate.cell_x, plate.cell_y, seed + 4u);
	float plate_edge = 0.5f * (plate.second - plate.nearest) / (float)cells * meters;
	// (which plates have come away: in patches, not one by one)
	float flaking = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), 3, 0.55f, seed + 5u);
	float flaked = plate_id + 0.45f * flaking > 0.8f ? 1.0f : 0.0f;
	// (loose plates: cracked round, lifted, not yet off; the rest of the
	// bark whole, smooth, no cracks)
	float loose = plate_id + 0.45f * flaking > 0.6f ? 1.0f : 0.0f;
	// (and under some of those an older plate partly still there: a ragged
	// smaller one inside it)
	cells_t under = tiling_cells(u + warp_v, v + warp_u, cells * 2, 0.95f, seed + 6u);
	float under_id = hash_unit(under.cell_x, under.cell_y, seed + 7u);
	float under_edge = 0.5f * (under.second - under.nearest) / (float)(cells * 2) * meters;
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 8u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 9u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 4.0f), 4, 0.6f, seed + 10u);
	float streaks = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), (int)fmaxf(roundf(meters / 0.06f), 8.0f), 2, seed + 11u);
	// Lenticels: short dark dashes across it
	float lenticel_noise = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.012f), 16.0f), (int)fmaxf(roundf(meters / 0.003f), 32.0f), 1, seed + 12u);
	float lenticel = smooth_step(0.55f, 0.75f, lenticel_noise) * (1.0f - flaked);
	float crack = (1.0f - smooth_step(0.0004f, 0.0012f, plate_edge + 0.0003f * grit)) * loose;
	float lip = (1.0f - smooth_step(0.0012f, 0.004f, plate_edge)) * (1.0f - crack) * loose;
	float algae = smooth_step(0.15f, 0.5f, blotch + 0.2f * mottle) * (1.0f - 0.6f * flaked);
	float older = flaked * (under_id > 0.6f ? 1.0f : 0.0f) * smooth_step(0.0005f, 0.0015f, under_edge);
	const float gray[3] = { 0.60f, 0.58f, 0.54f };
	const float gray_dark[3] = { 0.50f, 0.49f, 0.46f };
	const float buff[3] = { 0.68f, 0.58f, 0.48f };
	const float buff_pale[3] = { 0.72f, 0.68f, 0.60f };
	const float crack_color[3] = { 0.20f, 0.17f, 0.14f };
	const float algae_color[3] = { 0.44f, 0.49f, 0.36f };

	for (int k = 0; k < 3; k++)
	{
		float surface = mix_float(gray[k], gray_dark[k], 0.5f + 0.5f * blotch) * (0.93f + 0.14f * plate_id) * (1.0f + 0.08f * mottle) * (1.0f + 0.05f * streaks)
			* (1.0f + 0.06f * grit);
		float young = mix_float(buff[k], buff_pale[k], hash_unit(plate.cell_x, plate.cell_y, seed + 13u)) * (1.0f + 0.06f * mottle) * (1.0f + 0.03f * grit);
		float color;

		surface = mix_float(surface, algae_color[k] * (0.85f + 0.3f * mottle), algae * 0.45f);
		surface *= 1.0f - 0.45f * lenticel;
		color = mix_float(surface, young, flaked * (1.0f - older));
		color = mix_float(color, surface * 0.92f, older);
		// (a dark crack round each plate, its lifted edge catching light
		// over a flaked one)
		color = mix_float(color, crack_color[k], crack * 0.75f);
		color *= 1.0f + 0.08f * lip * (1.0f - flaked);
		point.color[k] = color;
	}
	point.height = (1.0f - flaked) * (0.0015f + 0.0006f * lip) + older * 0.001f - 0.0006f * crack - 0.0002f * lenticel + 0.00015f * grit + 0.0002f * mottle;
	point.roughness = clamp_unit(0.72f + 0.08f * (1.0f - flaked) + 0.1f * crack);
	return point;
}

// The noises above, 0..1 (about), for samplers that think in shares
static float unit_fractal(float u, float v, int period, int octaves, float falloff, uint32_t seed)
{
	return clamp_unit(0.5f + 0.5f * tiling_fractal(u, v, period, octaves, falloff, seed));
}

static float unit_stretched(float u, float v, int across, int down, int octaves, uint32_t seed)
{
	return clamp_unit(0.5f + 0.5f * stretched_noise(u, v, across, down, octaves, seed));
}

// A (silver) birch's bark: chalk white, a little warm or gray here and
// there; across it dark lenticels, thin horizontal dashes a centimeter to
// a hand long; in patches black rough fissured blotches, drawn out up it,
// broken; here and there the white peeling off in thin strips across,
// cream to pinkish under them, a shade along each strip's lifted edge
static bark_point_t birch_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float patch = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 2.0f), 4, 0.55f, seed + 1u);
	float mottle = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.04f), 4.0f), 3, 0.6f, seed + 2u);
	float grain = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.002f), 32.0f), 2, 0.6f, seed + 3u);
	// (faint bands across: the bark's grain runs round the trunk)
	float bands = unit_stretched(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), (int)fmaxf(roundf(meters / 0.006f), 16.0f), 2, seed + 4u);
	// Lenticels: thin dark dashes across, of many lengths
	cells_t dash_cell = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), 0.95f, seed + 5u);
	float dash = 0.0f;
	// Black blotches: rough, fissured, drawn out up it
	float blotch_noise = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.12f), 4.0f), 4, 0.6f, seed + 6u);
	float blotch = smooth_step(0.68f, 0.72f, blotch_noise + 0.15f * (patch - 0.5f) + 0.05f * (grain - 0.5f) + 0.04f * (mottle - 0.5f));
	float fissure = unit_stretched(u, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), (int)fmaxf(roundf(meters / 0.05f), 4.0f), 2, seed + 7u);
	// Peeling strips: bands across, some lifted (the white gone, cream
	// under), a shade at their lower edge
	float strip_noise = unit_stretched(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), (int)fmaxf(roundf(meters / 0.02f), 8.0f), 2, seed + 8u);
	float strip_patch = smooth_step(0.55f, 0.75f, unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 2.0f), 3, 0.5f, seed + 9u));
	float peeled = smooth_step(0.62f, 0.66f, strip_noise) * strip_patch;
	float lifted_edge = (smooth_step(0.58f, 0.62f, strip_noise) - peeled) * strip_patch;
	const float white[3] = { 0.80f, 0.79f, 0.76f };
	const float warm[3] = { 0.80f, 0.76f, 0.70f };
	const float gray[3] = { 0.66f, 0.66f, 0.64f };
	const float dark[3] = { 0.16f, 0.14f, 0.13f };
	const float black[3] = { 0.09f, 0.08f, 0.08f };
	const float under[3] = { 0.78f, 0.66f, 0.56f };

	// (more in some patches than others)
	if (hash_unit(dash_cell.cell_x, dash_cell.cell_y, seed + 10u) < 0.15f + 0.3f * mottle)
	{
		float half_length = 0.15f + 0.75f * powf(hash_unit(dash_cell.cell_x, dash_cell.cell_y, seed + 11u), 2.0f);
		float thick = 0.02f + 0.05f * hash_unit(dash_cell.cell_x, dash_cell.cell_y, seed + 12u);
		float along = fabsf(dash_cell.from_x) / half_length;
		// (thicker in the middle, to a point at each end)
		float local = thick * sqrtf(fmaxf(1.0f - along * along, 0.0f));

		// (ragged, not ruled; some fainter)
		dash = (1.0f - smooth_step(local * 0.5f, local * 1.1f, fabsf(dash_cell.from_y) + 0.02f * (grain - 0.5f))) * (along < 1.0f ? 1.0f : 0.0f)
			* (0.5f + 0.5f * hash_unit(dash_cell.cell_x, dash_cell.cell_y, seed + 13u));
	}
	for (int k = 0; k < 3; k++)
	{
		float color = mix_float(white[k], warm[k], smooth_step(0.5f, 0.85f, patch) * 0.6f);

		color = mix_float(color, gray[k], smooth_step(0.55f, 0.9f, mottle) * 0.5f);
		color *= 0.96f + 0.05f * (bands - 0.5f) + 0.05f * (grain - 0.5f);
		color = mix_float(color, under[k] * (0.95f + 0.1f * grain), peeled * 0.8f);
		color = mix_float(color, dark[k], lifted_edge * 0.35f);
		color = mix_float(color, dark[k] * (0.9f + 0.2f * grain), dash * 0.85f);
		color = mix_float(color, mix_float(black[k], dark[k] * 1.4f, smooth_step(0.4f, 0.7f, fissure)), blotch);
		point.color[k] = color;
	}
	point.height = 0.0006f * (1.0f - blotch) - 0.001f * blotch * (1.0f - smooth_step(0.3f, 0.7f, fissure)) + 0.00015f * dash + 0.0003f * lifted_edge
		- 0.0002f * peeled + 0.0001f * grain;
	point.roughness = clamp_unit(0.55f + 0.3f * blotch + 0.1f * peeled + 0.05f * grain);
	return point;
}

// A hornbeam's bark (Carpinus betulus; after photographs of one): smooth,
// silver gray: a thin pale film, worn through in small flecks drawn out up
// the trunk, the brown gray bark under it showing; short thin dark cracks
// up it, everywhere; here and there one grown long, crooked, broken, open
// down to the orange; soft dark smudges lying across; a few lens shaped
// scars of old twigs, a wrinkle round it; the trunk under it all gently
// fluted (relief alone)
static bark_point_t hornbeam_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0024f), 16.0f), 2, 0.6f, seed + 1u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.012f), 16.0f), 4, 0.62f, seed + 2u);
	float bend = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 4.0f), 3, 0.55f, seed + 3u);
	// (the crooks of the cracks: small, sharp)
	float jag = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.009f), 16.0f), 3, 0.65f, seed + 4u);
	float warp_u = u + (0.005f * bend + 0.0022f * jag) / meters;
	float flute = staggered_noise(u + 0.02f * bend / meters, v, (int)fmaxf(roundf(meters / 0.1f), 3.0f), (int)fmaxf(roundf(meters / 0.7f), 1.0f), 2, seed + 5u);
	float patch = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.07f), 4.0f), (int)fmaxf(roundf(meters / 0.22f), 2.0f), 4, seed + 6u);
	// The film: whole here, in shreds there
	float shreds = staggered_noise(warp_u, v + 0.002f * mottle / meters, (int)fmaxf(roundf(meters / 0.0034f), 16.0f), (int)fmaxf(roundf(meters / 0.0075f), 16.0f), 3, seed + 7u);
	float film = smooth_step(-0.42f, 0.36f, shreds + 0.34f * patch + 0.16f * flute + 0.45f * mottle + 0.35f * grit + 0.14f);
	// The short cracks: along where a noise crosses nothing, that is drawn
	// out up the trunk; only pieces of them
	float short_line = staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.0075f), 16.0f), (int)fmaxf(roundf(meters / 0.045f), 8.0f), 2, seed + 8u);
	float short_where = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.008f), 16.0f), (int)fmaxf(roundf(meters / 0.024f), 8.0f), 2, seed + 9u);
	float dash = (1.0f - smooth_step(0.03f, 0.14f, fabsf(short_line))) * smooth_step(0.04f, 0.26f, short_where - 0.5f * patch);
	// The long ones, orange inside: few, some side by side; beaded, broken
	float long_where = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.06f), 4.0f), (int)fmaxf(roundf(meters / 0.2f), 3.0f), 3, seed + 11u);
	float beads = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.01f), 16.0f), (int)fmaxf(roundf(meters / 0.012f), 16.0f), 2, seed + 12u);
	float split = 0.0f;
	float lips = 0.0f;
	// The smudges, wider than high
	float smudge = smooth_step(0.2f, 0.5f, staggered_noise(v + 0.004f * jag / meters, u, (int)fmaxf(roundf(meters / 0.014f), 8.0f), (int)fmaxf(roundf(meters / 0.04f), 4.0f), 3, seed + 13u) + 0.25f * mottle);
	// Wrinkles round it, two or three a meter, not all the way
	float wrinkle = 0.0f;
	float wrinkle_side = 0.0f;
	int wrinkles = (int)fmaxf(roundf(meters * 2.5f), 1.0f);
	// The scars: a grid's cells, few of them holding one
	float scar = 0.0f;
	float scar_rim = 0.0f;
	float scar_wood = 0.0f;
	const float silver[3] = { 0.60f, 0.595f, 0.608f };
	const float under[3] = { 0.485f, 0.465f, 0.455f };
	const float brown[3] = { 0.29f, 0.235f, 0.205f };
	const float orange[3] = { 0.585f, 0.385f, 0.255f };
	const float tan[3] = { 0.60f, 0.52f, 0.41f };

	// (each a line of its own up the picture, in pieces; at a point those of
	// the nearest places across)
	{
		int lines = (int)fmaxf(roundf(meters / 0.02f), 6.0f);
		int nearest = (int)floorf(u * (float)lines);

		for (int i = nearest - 1; i <= nearest + 1; i++)
		{
			int line = wrap_index(i, lines);
			float own = 0.13f + 0.317f * (float)line;
			float place = ((float)i + 0.5f + 0.8f * (hash_unit(line, 1, seed + 40u) - 0.5f)) / (float)lines
				+ 0.006f * tiling_fractal(own, v, (int)fmaxf(roundf(meters / 0.09f), 3.0f), 3, 0.55f, seed + 41u) / meters;
			float away = fabsf((u - place) * meters + 0.0016f * jag + 0.0016f * bend);
			float there = smooth_step(0.06f, 0.3f, tiling_fractal(own + 0.5f, v, (int)fmaxf(roundf(meters / 0.13f), 3.0f), 3, 0.6f, seed + 42u) + 0.5f * long_where
				+ 0.3f * (hash_unit(line, 2, seed + 43u) - 0.5f));
			float half = 0.0008f * there * clamp_unit(0.5f + 1.6f * beads);

			if (there > 0.0f)
			{
				split = fmaxf(split, clamp_unit(half * 2600.0f) * (1.0f - smooth_step(half, half + 0.0005f, away)));
				lips = fmaxf(lips, there * (1.0f - smooth_step(0.0008f, 0.0035f, away)));
			}
		}
	}
	for (int i = 0; i < wrinkles; i++)
	{
		float place = ((float)i + 0.5f + 0.7f * (hash_unit(i, 1, seed + 20u) - 0.5f)) / (float)wrinkles
			+ 0.03f * tiling_fractal(u, 0.37f * (float)i, (int)fmaxf(roundf(meters / 0.4f), 2.0f), 3, 0.5f, seed + 21u) / meters;
		float away = v - place;
		float there = smooth_step(-0.02f, 0.2f, tiling_fractal(u, 0.61f + 0.29f * (float)i, (int)fmaxf(roundf(meters / 0.25f), 3.0f), 2, 0.5f, seed + 22u));

		away = (away - floorf(away + 0.5f)) * meters + 0.0008f * jag;
		if (fabsf(away) < 0.006f)
		{
			wrinkle = fmaxf(wrinkle, there * (1.0f - smooth_step(0.0006f, 0.0042f, fabsf(away))));
			wrinkle_side += there * (1.0f - smooth_step(0.0004f, 0.002f, fabsf(away - 0.0022f)));
		}
	}
	{
		int cells = (int)fmaxf(roundf(meters / 0.11f), 4.0f);
		int cell_x = (int)floorf(u * (float)cells);
		int cell_y = (int)floorf(v * (float)cells);
		int gx = wrap_index(cell_x, cells);
		int gy = wrap_index(cell_y, cells);

		if (hash_unit(gx, gy, seed + 30u) < 0.24f)
		{
			float size = 0.0045f + 0.014f * hash_unit(gx, gy, seed + 31u) * hash_unit(gx, gy, seed + 32u);
			float dx = (u * (float)cells - (float)cell_x - 0.35f - 0.3f * hash_unit(gx, gy, seed + 33u)) * meters / (float)cells;
			float dy = (v * (float)cells - (float)cell_y - 0.35f - 0.3f * hash_unit(gx, gy, seed + 34u)) * meters / (float)cells;
			float away = sqrtf(dx * dx + 3.2f * dy * dy) / size + 0.18f * mottle + 0.1f * jag;

			scar = 1.0f - smooth_step(0.9f, 1.15f, away);
			scar_rim = 1.0f - smooth_step(0.0f, 0.16f, fabsf(away - 1.0f));
			scar_rim = fmaxf(scar_rim, 0.5f * (1.0f - smooth_step(0.0f, 0.12f, fabsf(away - 0.62f))));
			// (a small one: its dead wood still in it)
			scar_wood = size < 0.0062f ? 1.0f - smooth_step(0.3f, 0.6f, away) : 0.0f;
		}
	}
	dash *= 1.0f - 0.8f * scar;
	split *= 1.0f - scar;
	for (int k = 0; k < 3; k++)
	{
		float color = mix_float(under[k], silver[k], film);

		color *= (1.0f + 0.2f * grit) * (1.0f + 0.14f * mottle) * (1.0f + 0.14f * patch) * (1.0f - 0.34f * smudge);
		color = mix_float(color, brown[k], 0.66f * dash + 0.34f * lips * (1.0f - split));
		color = mix_float(color, orange[k] * (0.78f + 0.5f * clamp_unit(0.5f + beads)), split * 0.9f);
		color = mix_float(color, tan[k] * (1.0f + 0.2f * grit), 0.8f * scar_wood);
		color = mix_float(color, brown[k], 0.55f * scar_rim * (1.0f - scar_wood) + 0.4f * clamp_unit(wrinkle_side));
		point.color[k] = color * (1.0f + 0.05f * wrinkle);
	}
	point.height = 0.0036f * flute + 0.0006f * bend + 0.00025f * film + 0.0002f * mottle + 0.00008f * grit - 0.0006f * dash - 0.0010f * split + 0.0004f * lips
		+ 0.0005f * wrinkle - 0.0004f * clamp_unit(wrinkle_side) + 0.0006f * scar - 0.0009f * scar_rim;
	point.roughness = clamp_unit(0.74f - 0.06f * film + 0.12f * dash + 0.1f * split + 0.03f * mottle);
	return point;
}

// A beech's bark (Fagus sylvatica, F. grandifolia): smooth and thin, an even
// gray, close to neutral, but finely speckled all over (paler and darker
// grains, a millimeter or two: as sandpaper); faintly grained up it. What
// marks it are the folds across it: long shallow ridges round the trunk,
// gently bowed, a few to tens of centimeters long, some in twos and threes
// close together, each a pale lip over a dark crease; now and then one
// closed into a long ellipse (the "eye" round an old branch); short dark
// slits across it; small dark knobs. A few pale green flecks of algae and
// lichen

// One feature's mark at (dx, dy) meters from its middle (dy down the
// picture): its darkness out, its lightness (the lit lip) out, its relief
// (meters) back
static float beech_feature(uint32_t kind_hash, uint32_t seed, int cell_x, int cell_y, float dx, float dy, float *dark_out, float *light_out)
{
	float kind = hash_unit(cell_x, cell_y, kind_hash);
	float size = hash_unit(cell_x, cell_y, seed + 31u);
	float shape = hash_unit(cell_x, cell_y, seed + 32u) - 0.5f;
	float height = 0.0f;

	*dark_out = 0.0f;
	*light_out = 0.0f;
	if (kind < 0.36f)
	{
		// A fold: lines across, bowed, tapering out at their ends
		float half_length = 0.06f + 0.24f * size * size;
		float along = dx / half_length;
		int lines = 1 + (int)(hash_unit(cell_x, cell_y, seed + 33u) * 2.99f);
		float spacing = 0.006f + 0.004f * hash_unit(cell_x, cell_y, seed + 34u);

		if (fabsf(along) >= 1.0f)
		{
			return 0.0f;
		}
		for (int k = 0; k < lines; k++)
		{
			float curve = shape * 0.035f * along * along + 0.004f * sinf(along * 3.0f + (float)k);
			float across = dy - curve - (float)k * spacing;
			// (uneven: wider and narrower along it, broken here and there)
			float wobble = 0.5f + 0.5f * sinf(dx * 90.0f + (float)k * 2.1f + shape * 7.0f) * sinf(dx * 37.0f + size * 5.0f);
			float taper = (1.0f - along * along) * smooth_step(0.15f, 0.45f, wobble + 0.25f);
			float width = 0.0022f * (0.4f + 0.6f * taper) * (0.7f + 0.6f * wobble);
			// (above the crease, the lip catches the light; in it, dark)
			float crease = (1.0f - smooth_step(0.0f, width, fabsf(across - width * 0.6f))) * taper;
			// (the lip a soft swell over it, a centimeter or so)
			float lip = (1.0f - smooth_step(0.0f, width * 3.5f, fabsf(across + width * 2.2f))) * taper;
			float shadow = (1.0f - smooth_step(0.0f, width * 3.0f, fabsf(across - width * 3.0f))) * taper;

			*dark_out = fmaxf(*dark_out, shadow * 0.25f);

			*dark_out = fmaxf(*dark_out, crease * (k == 0 ? 1.0f : 0.75f));
			*light_out = fmaxf(*light_out, lip * 0.6f);
			height += 0.0008f * lip - 0.0008f * crease;
		}
		return height;
	}
	if (kind < 0.4f)
	{
		// An eye: a long ellipse, its lower rim a crease, its upper a lip;
		// a dark scar in the middle of some
		float radius_x = 0.08f + 0.12f * size;
		float radius_y = radius_x * (0.1f + 0.08f * hash_unit(cell_x, cell_y, seed + 35u));
		float ring = sqrtf((dx / radius_x) * (dx / radius_x) + (dy / radius_y) * (dy / radius_y));
		float distance = (ring - 1.0f) * radius_y;
		float width = 0.0025f;
		float lower = dy > 0.0f ? 1.0f : 0.35f;

		*dark_out = (1.0f - smooth_step(0.0f, width, fabsf(distance))) * lower;
		*light_out = (1.0f - smooth_step(0.0f, width * 1.4f, fabsf(distance + width))) * (1.0f - lower) * 0.8f;
		if (shape > 0.1f)
		{
			float scar = 1.0f - smooth_step(0.6f, 1.0f, sqrtf(dx * dx / (0.012f * 0.012f) + dy * dy / (0.006f * 0.006f)));

			*dark_out = fmaxf(*dark_out, scar * 0.8f);
		}
		return 0.0006f * *light_out - 0.0006f * *dark_out;
	}
	if (kind < 0.6f)
	{
		// A slit: short, dark, across, a pale lip over it
		float half_length = 0.012f + 0.03f * size;
		float thick = 0.0015f + 0.0025f * hash_unit(cell_x, cell_y, seed + 36u);
		float along = dx / half_length;
		float taper = fabsf(along) < 1.0f ? sqrtf(1.0f - along * along) : 0.0f;

		*dark_out = (1.0f - smooth_step(thick * taper * 0.6f, thick * taper + 0.0005f, fabsf(dy))) * (taper > 0.0f ? 1.0f : 0.0f);
		*light_out = (1.0f - smooth_step(0.0f, 0.002f, fabsf(dy + thick + 0.0015f))) * taper * 0.6f;
		return -0.001f * *dark_out + 0.0004f * *light_out;
	}
	if (kind < 0.68f)
	{
		// A knob: a small dark swelling, lit above
		float knob = sqrtf(dx * dx / (0.01f * 0.01f) + dy * dy / (0.007f * 0.007f)) / (0.7f + 0.6f * size);

		*dark_out = (1.0f - smooth_step(0.6f, 1.0f, knob)) * 0.85f;
		*light_out = (1.0f - smooth_step(0.0f, 0.4f, fabsf(knob - 1.0f))) * (dy < 0.0f ? 0.6f : 0.0f);
		return 0.0015f * (1.0f - smooth_step(0.0f, 1.0f, knob));
	}
	return 0.0f;
}

static bark_point_t beech_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float broad = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.3f), 2.0f), 3, 0.5f, seed + 1u);
	float grained = unit_stretched(u, v, (int)fmaxf(roundf(meters / 0.004f), 32.0f), (int)fmaxf(roundf(meters / 0.05f), 4.0f), 2, seed + 2u);
	float green_noise = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 8.0f), 3, 0.6f, seed + 3u);
	float green = smooth_step(0.78f, 0.84f, green_noise) * smooth_step(0.5f, 0.65f, broad);
	cells_t speck = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.0016f), 64.0f), 0.9f, seed + 4u);
	float speck_tone = hash_unit(speck.cell_x, speck.cell_y, seed + 5u) - 0.5f;
	float speck_shape = 1.0f - smooth_step(0.25f, 0.5f, speck.nearest);
	float blotch = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.04f), 8.0f), 3, 0.55f, seed + 6u);
	// Runs: streaks down it, a centimeter or three wide, darker (where the
	// rain runs) and a few paler
	float run_noise = unit_stretched(u, v, (int)fmaxf(roundf(meters / 0.025f), 8.0f), (int)fmaxf(roundf(meters / 0.4f), 2.0f), 3, seed + 7u);
	float run_dark = smooth_step(0.62f, 0.8f, run_noise);
	float run_pale = smooth_step(0.38f, 0.22f, run_noise);
	// Tone patches a hand or two across, some a little greener, some warmer
	float patch = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.12f), 4.0f), 3, 0.5f, seed + 8u);
	float tint = unit_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 2.0f), 2, 0.5f, seed + 9u);
	// Small lichens: pale crusts, a few millimeters to two centimeters,
	// ragged; some greener, some with a darker middle (their fruit)
	float lichen = 0.0f;
	float lichen_green = 0.0f;
	float lichen_middle = 0.0f;
	// Scuffs and pits: tiny pale scratches, darker pits
	float scuff = 0.0f;
	float dark = 0.0f;
	float light = 0.0f;
	float relief = 0.0f;
	const float gray[3] = { 0.42f, 0.42f, 0.41f };
	const float green_color[3] = { 0.47f, 0.52f, 0.41f };
	const float lichen_pale[3] = { 0.57f, 0.58f, 0.54f };
	const float lichen_greenish[3] = { 0.52f, 0.55f, 0.47f };
	const float lichen_fruit[3] = { 0.24f, 0.22f, 0.19f };

	{
		int cells = (int)fmaxf(roundf(meters / 0.035f), 8.0f);
		cells_t cell = tiling_cells(u, v, cells, 0.9f, seed + 10u);
		float chance = hash_unit(cell.cell_x, cell.cell_y, seed + 11u);

		// (more of them in the darker, damper streaks and patches)
		if (chance < 0.04f + 0.2f * run_dark + 0.1f * (1.0f - patch))
		{
			float radius = 0.08f + 0.32f * powf(hash_unit(cell.cell_x, cell.cell_y, seed + 12u), 2.0f);
			float ragged = 0.9f * (unit_fractal(u, v, cells * 6, 3, 0.65f, seed + 13u) - 0.5f) + 0.5f * (unit_fractal(u, v, cells * 2, 2, 0.6f, seed + 19u) - 0.5f);
			float edge = radius * (1.0f + ragged) - cell.nearest;

			lichen = smooth_step(0.0f, 0.03f, edge);
			lichen_green = hash_unit(cell.cell_x, cell.cell_y, seed + 14u) * 0.5f;
			if (hash_unit(cell.cell_x, cell.cell_y, seed + 15u) < 0.3f)
			{
				lichen_middle = lichen * (1.0f - smooth_step(0.0f, radius * 0.4f, cell.nearest));
			}
		}
	}
	{
		cells_t mark = tiling_cells(u, v, (int)fmaxf(roundf(meters / 0.012f), 16.0f), 0.9f, seed + 16u);
		float which = hash_unit(mark.cell_x, mark.cell_y, seed + 17u);

		if (which < 0.04f)
		{
			// (a pit: small, dark)
			scuff = -(1.0f - smooth_step(0.05f, 0.14f, mark.nearest));
		}
		else if (which < 0.07f)
		{
			// (a scratch: short, pale, slanting)
			float slant = hash_unit(mark.cell_x, mark.cell_y, seed + 18u) * 2.0f - 1.0f;
			float across = fabsf(mark.from_y - slant * mark.from_x);

			scuff = (1.0f - smooth_step(0.03f, 0.07f, across)) * (1.0f - smooth_step(0.3f, 0.45f, fabsf(mark.from_x)));
		}
	}
	// The features: in a grid of cells a quarter meter across (tiling: the
	// cells' numbers wrapped), each reaching into its neighbours
	{
		float cell_meters = 0.25f;
		int cells_x = (int)fmaxf(roundf(meters / cell_meters), 1.0f);
		int cells_y = cells_x;
		float size_x = meters / (float)cells_x;
		float size_y = meters / (float)cells_y;
		int at_x = (int)floorf(x / size_x);
		int at_y = (int)floorf(y / size_y);

		for (int j = at_y - 1; j <= at_y + 1; j++)
		{
			for (int i = at_x - 2; i <= at_x + 2; i++)
			{
				int wrapped_x = ((i % cells_x) + cells_x) % cells_x;
				int wrapped_y = ((j % cells_y) + cells_y) % cells_y;

				// (two features to a cell, each its own)
				for (int f = 0; f < 2; f++)
				{
					uint32_t feature_seed = seed + 100u * (uint32_t)(f + 1);
					float middle_x = ((float)i + 0.15f + 0.7f * hash_unit(wrapped_x, wrapped_y, feature_seed + 1u)) * size_x;
					float middle_y = ((float)j + 0.15f + 0.7f * hash_unit(wrapped_x, wrapped_y, feature_seed + 2u)) * size_y;
					float feature_dark;
					float feature_light;

					relief += beech_feature(feature_seed + 3u, feature_seed, wrapped_x, wrapped_y, x - middle_x, y - middle_y, &feature_dark, &feature_light);
					dark = fmaxf(dark, feature_dark);
					light = fmaxf(light, feature_light);
				}
			}
		}
	}
	for (int k = 0; k < 3; k++)
	{
		float color = gray[k] * (0.94f + 0.12f * broad) * (0.93f + 0.14f * blotch) * (0.97f + 0.06f * grained) * (1.0f + 0.32f * speck_tone * speck_shape);

		color *= (0.92f + 0.16f * patch) * (1.0f - 0.12f * run_dark + 0.08f * run_pale);
		// (greener and warmer by turns, slightly)
		color *= k == 1 ? 1.0f + 0.03f * (tint - 0.5f) : (k == 0 ? 1.0f + 0.03f * (0.5f - tint) : 1.0f);
		color = mix_float(color, green_color[k] * (0.95f + 0.1f * green_noise), green * 0.5f);
		color = mix_float(color, mix_float(lichen_pale[k], lichen_greenish[k], lichen_green) * (0.93f + 0.1f * speck_shape), lichen * 0.45f);
		color = mix_float(color, lichen_fruit[k], lichen_middle * 0.6f);
		color *= 1.0f + 0.18f * fmaxf(scuff, 0.0f) - 0.35f * fmaxf(-scuff, 0.0f);
		color *= 1.0f + 0.22f * light;
		point.color[k] = color * (1.0f - 0.45f * dark);
	}
	point.height = relief + 0.0003f * lichen - 0.0004f * fmaxf(-scuff, 0.0f) + 0.00015f * speck_tone * speck_shape + 0.0002f * grained + 0.0004f * broad;
	point.roughness = clamp_unit(0.7f + 0.08f * speck_shape - 0.05f * light + 0.1f * dark);
	return point;
}

// Weathered dead wood (a desert shrub's or tree's, long dead): its bark
// gone, the wood bleached silver gray by the sun; fine grain along it,
// wavering; long dry checks (cracks) along the grain, dark, brown in their
// depths; a few patches of bark still clinging, dark and flaking
static bark_point_t deadwood_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float warp = 0.004f * (tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.06f), 8.0f), 3, 0.55f, seed + 1u) - 0.5f);
	float grain = stretched_noise(u + warp, v, (int)fmaxf(roundf(meters / 0.0015f), 32.0f), (int)fmaxf(roundf(meters / 0.05f), 4.0f), 2, seed + 2u);
	float coarse_grain = stretched_noise(u + warp, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), (int)fmaxf(roundf(meters / 0.15f), 2.0f), 2, seed + 3u);
	float check_noise = stretched_noise(u + 1.5f * warp, v, (int)fmaxf(roundf(meters / 0.008f), 16.0f), (int)fmaxf(roundf(meters / 0.25f), 2.0f), 2, seed + 4u);
	float check = smooth_step(0.55f, 0.6f, check_noise);
	float bark_noise = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.04f), 8.0f), 4, 0.6f, seed + 5u);
	float bark = smooth_step(0.56f, 0.59f, bark_noise);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.002f), 16.0f), 2, 0.6f, seed + 6u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), 4, 0.6f, seed + 7u);
	const float silver[3] = { 0.76f, 0.74f, 0.70f };
	const float warm[3] = { 0.72f, 0.66f, 0.57f };
	const float crack[3] = { 0.18f, 0.14f, 0.10f };
	const float old_bark[3] = { 0.24f, 0.21f, 0.18f };

	for (int k = 0; k < 3; k++)
	{
		float color = mix_float(silver[k], warm[k], 0.3f + 0.5f * mottle) * (0.9f + 0.14f * grain) * (0.94f + 0.1f * coarse_grain) * (0.96f + 0.06f * grit);

		color = mix_float(color, old_bark[k] * (0.85f + 0.3f * grit), bark * 0.9f);
		point.color[k] = mix_float(color, crack[k], check * 0.85f);
	}
	point.height = 0.0008f * (1.0f - check) + 0.0003f * grain + 0.0002f * coarse_grain + 0.0006f * bark;
	point.roughness = clamp_unit(0.75f + 0.15f * check + 0.1f * bark - 0.05f * grain);
	return point;
}

// A date palm's trunk: the bases of its old leaves (boots), one over the
// other up it, in spirals (no rows round it: each a little higher than the
// one beside it). Each clasps the trunk below, broad, its shoulders sloping
// up to the stub of the leaf's stalk, which stands out and is cut off: a
// pale crescent of end grain, dark dots in it, or, on many, weathered gray,
// split and frayed. The lower ones lie over the feet of those above them;
// on their shoulders and in the hollows between them the brown fibre of the
// leaves' sheaths, woven as sackcloth, ragged
#define PALM_BOOTS 50                       // to a square of PALM_SQUARE_METERS a side
#define PALM_BOOTS_STEP 11                  // each so many fiftieths of it farther round than the last, a fiftieth of it lower
#define PALM_SQUARE_METERS 0.8f

static bark_point_t date_palm_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	// (whole squares of them across the picture: it tiles)
	int squares = (int)fmaxf(roundf(meters / PALM_SQUARE_METERS), 1.0f);
	float side_meters = meters / (float)squares;
	float to_real = PALM_SQUARE_METERS / side_meters;
	float wander_x = 0.014f * (tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.07f), 4.0f), 3, 0.5f, seed + 1u) - 0.5f);
	float wander_y = 0.014f * (tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.07f), 4.0f), 3, 0.5f, seed + 2u) - 0.5f);
	float ragged = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.004f), 32.0f), (int)fmaxf(roundf(meters / 0.025f), 8.0f), 2, seed + 3u) - 0.5f;
	float px = (x * to_real) + wander_x;
	float py = (y * to_real) + wander_y;
	int square_x = (int)floorf(px / PALM_SQUARE_METERS);
	int square_y = (int)floorf(py / PALM_SQUARE_METERS);
	// The boot in front here: the one whose top is the nearest over the point
	float best_down = 1e9f;
	float best_side = 0.0f;
	float best_across = 0.0f;
	float best_half = 1.0f;
	float best_edge = 0.0f;
	int best_x = 0;
	int best_y = 0;
	// (how near the point is to the outline of one in front of it: its shade)
	float over_next = 1.0f;
	float near_down[16];
	float near_shade[16];
	int near_count = 0;

	for (int j = square_y - 1; j <= square_y + 1; j++)
	{
		for (int k = 0; k < PALM_BOOTS; k++)
		{
			float row_y = ((float)j + ((float)k + 0.5f) / (float)PALM_BOOTS) * PALM_SQUARE_METERS;

			if (py - row_y < -0.06f || py - row_y > 0.27f)
			{
				continue;
			}
			for (int i = square_x - 1; i <= square_x + 1; i++)
			{
				float place_x = ((float)i + (float)((k * PALM_BOOTS_STEP) % PALM_BOOTS) / (float)PALM_BOOTS) * PALM_SQUARE_METERS;
				int id_x = wrap_index(i, squares) * PALM_BOOTS + k;
				int id_y = wrap_index(j, squares);
				float size;
				float dx;
				float down;
				float half_top;
				float half;
				float top_edge;

				if (fabsf(px - place_x) > 0.16f)
				{
					continue;
				}
				size = 0.86f + 0.28f * hash_unit(id_x, id_y, seed + 11u);
				dx = px - place_x - 0.022f * (hash_unit(id_x, id_y, seed + 12u) - 0.5f);
				down = py - row_y - 0.026f * (hash_unit(id_x, id_y, seed + 13u) - 0.5f);
				// (leaning a little to a side)
				dx += down * 0.3f * (hash_unit(id_x, id_y, seed + 14u) - 0.5f);
				half_top = 0.05f * size;
				// Its top: an arch, frayed (how much, its own)
				top_edge = 0.02f * (dx / half_top) * (dx / half_top) + ragged * (0.004f + 0.02f * smooth_step(0.6f, 1.0f, hash_unit(id_x, id_y, seed + 15u)));
				down -= top_edge;
				half = half_top + 0.058f * size * smooth_step(-0.01f, 0.085f, down) + 0.007f * ragged;
				if (near_count < 16 && down < 0.16f && (down < 0.0f || fabsf(dx) > half))
				{
					float beyond = fmaxf(fabsf(dx) - half, 0.0f) / 0.022f;
					float above = fmaxf(-down, 0.0f) / 0.04f;

					near_down[near_count] = down;
					near_shade[near_count] = sqrtf(beyond * beyond + above * above);
					near_count++;
				}
				if (down < 0.0f || fabsf(dx) > half || down > 0.24f || down >= best_down)
				{
					continue;
				}
				best_down = down;
				best_side = fabsf(dx) / half;
				best_across = dx;
				best_half = half_top;
				best_edge = (half - fabsf(dx)) / 0.03f;
				best_x = id_x;
				best_y = id_y;
			}
		}
	}
	{
		bool boot = best_down < 1.0f;

		// (those in front alone: whose top is nearer the point, or under it)
		for (int n = 0; n < near_count; n++)
		{
			if (near_down[n] < best_down)
			{
				over_next = fminf(over_next, near_shade[n]);
			}
		}
		float own = hash_unit(best_x, best_y, seed + 16u);
		float own_tone = hash_unit(best_x, best_y, seed + 17u);
		float down = boot ? best_down : 0.2f;
		// The cut: a crescent along its top, as thick as the stalk was
		float cut_deep = 0.021f * (0.7f + 0.6f * own) * fmaxf(1.0f - (best_across / best_half) * (best_across / best_half), 0.0f);
		float cut = boot ? smooth_step(0.0015f, -0.0015f, down - cut_deep) : 0.0f;
		float rim = boot ? smooth_step(0.0045f, 0.0f, fabsf(down - cut_deep)) * smooth_step(1.1f, 0.8f, fabsf(best_across) / best_half) : 0.0f;
		// The boot's back: ribs up it, drawing together to the stub
		float rib_u = u + (boot ? -0.35f * best_across * smooth_step(0.1f, 0.0f, down) / meters : 0.0f);
		float ribs = stretched_noise(rib_u, v, (int)fmaxf(roundf(meters / 0.0045f), 32.0f), (int)fmaxf(roundf(meters / 0.09f), 4.0f), 3, seed + 4u);
		float fine = stretched_noise(rib_u, v, (int)fmaxf(roundf(meters / 0.0016f), 64.0f), (int)fmaxf(roundf(meters / 0.03f), 8.0f), 2, seed + 5u);
		float crack_noise = stretched_noise(rib_u, v, (int)fmaxf(roundf(meters / 0.009f), 16.0f), (int)fmaxf(roundf(meters / 0.12f), 4.0f), 2, seed + 6u);
		float crack = smooth_step(0.63f, 0.74f, crack_noise) * (0.35f + 0.65f * own);
		float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 4, 0.6f, seed + 7u);
		float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 8u);
		// The fibre: threads aslant both ways, one over the other, clumped
		int slant = (int)fmaxf(roundf(meters / 0.011f), 8.0f);
		float loose = 0.9f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), 3, 0.55f, seed + 9u);
		float one_way = fabsf(sinf(PI_F * ((float)slant * (u + v) + 2.0f * loose)));
		float other_way = fabsf(sinf(PI_F * ((float)slant * (u - v) - 2.0f * loose)));
		float hair = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.002f), 64.0f), (int)fmaxf(roundf(meters / 0.02f), 8.0f), 2, seed + 10u);
		float woven = fmaxf(one_way * one_way, 0.85f * other_way * other_way) * (0.55f + 0.6f * hair);
		// (on the shoulders' edges, low down on a boot, wherever there is none)
		float shroud = boot ? clamp_unit(0.85f * smooth_step(0.7f, 0.0f, best_edge + 1.3f * (blotch - 0.5f) + 0.5f * ragged) * smooth_step(0.03f, 0.07f, down)
			+ smooth_step(0.13f, 0.18f, down + 0.05f * (blotch - 0.5f))) : 1.0f;
		// How far it stands out: the most at the stub, down to nothing at
		// its foot, round across; the cut's face falling back to its top
		float out = boot ? (1.0f - smooth_step(0.0f, 0.2f, down) * 0.95f) * (1.0f - 0.45f * best_side * best_side) + 0.12f : 0.0f;
		float dots = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0032f), 32.0f), 1, 0.5f, seed + 18u);
		float dot_dark = smooth_step(0.6f, 0.72f, dots);
		float shade = 0.38f + 0.62f * smooth_step(-0.1f, 1.0f, over_next);
		// (the cuts of many weathered as gray as the rest)
		float fresh = 0.1f + 0.8f * smooth_step(0.45f, 0.95f, own_tone);
		const float gray[3] = { 0.66f, 0.60f, 0.52f };
		const float brown[3] = { 0.52f, 0.42f, 0.31f };
		const float pale[3] = { 0.72f, 0.62f, 0.47f };
		const float dark[3] = { 0.13f, 0.09f, 0.06f };
		const float thread[3] = { 0.47f, 0.33f, 0.19f };

		for (int k = 0; k < 3; k++)
		{
			float back = mix_float(brown[k], gray[k], clamp_unit(0.25f + 0.55f * own_tone + 0.9f * (blotch - 0.5f) + 0.25f * (1.0f - down / 0.12f)));
			float face;
			float color;

			back *= (0.78f + 0.44f * ribs) * (0.88f + 0.22f * fine) * (0.95f + 0.1f * grit);
			back = mix_float(back, dark[k], 0.75f * crack);
			face = mix_float(gray[k] * 0.95f, pale[k], fresh) * (0.86f + 0.2f * grit) * (1.0f - 0.45f * dot_dark);
			color = mix_float(back, face, cut);
			color *= 1.0f + 0.22f * rim;
			color = mix_float(color, mix_float(dark[k] * 1.15f, thread[k], clamp_unit(0.1f + woven)) * (0.8f + 0.4f * blotch), shroud * (1.0f - cut));
			point.color[k] = fminf(color * shade * 1.13f, 1.0f);
		}
		point.height = 0.04f * out - 0.016f * cut * (1.0f - clamp_unit(down / fmaxf(cut_deep, 0.002f))) + 0.0016f * ribs * (1.0f - shroud) - 0.003f * crack * (1.0f - cut)
			* (1.0f - shroud) + 0.0035f * woven * shroud + 0.0004f * fine - 0.0006f * dot_dark * cut + 0.0004f * grit;
		point.roughness = clamp_unit(0.86f + 0.1f * shroud - 0.06f * cut);
	}
	return point;
}

// A desert shrub's bark (creosote's, sagebrush's): thin gray stems, fine
// long fibres and shallow fissures up them, the fissures darker, a little
// brown in them; pale gray, weathered, in long patches; dark gray resin
// stained ones here and there; no plates, no lenticels
static bark_point_t shrub_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float warp = 0.01f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.05f), 8.0f), 3, 0.55f, seed + 1u);
	float fibres = stretched_noise(u + warp, v, (int)fmaxf(roundf(meters / 0.0025f), 32.0f), (int)fmaxf(roundf(meters / 0.03f), 8.0f), 2, seed + 2u);
	float fissure_noise = stretched_noise(u + 2.0f * warp, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), (int)fmaxf(roundf(meters / 0.08f), 4.0f), 2,
		seed + 3u);
	float fissure = smooth_step(0.66f, 0.82f, fissure_noise);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.002f), 16.0f), 2, 0.6f, seed + 4u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 16.0f), 4, 0.62f, seed + 5u);
	// (weathered paler and resin stained darker, each in long patches)
	float patches = stretched_noise(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), (int)fmaxf(roundf(meters / 0.15f), 4.0f), 3, seed + 6u);
	float weathered = smooth_step(0.55f, 0.75f, patches);
	float stained = 1.0f - smooth_step(0.2f, 0.35f, patches);
	const float gray[3] = { 0.57f, 0.55f, 0.51f };
	const float pale[3] = { 0.70f, 0.68f, 0.64f };
	const float resin[3] = { 0.34f, 0.32f, 0.29f };
	const float fissure_color[3] = { 0.22f, 0.18f, 0.14f };

	for (int k = 0; k < 3; k++)
	{
		float color = gray[k] * (1.0f + 0.3f * (fibres - 0.5f)) * (1.0f + 0.08f * mottle) * (1.0f + 0.06f * grit);

		color = mix_float(color, pale[k] * (1.0f + 0.06f * mottle), weathered * 0.7f);
		color = mix_float(color, resin[k] * (1.0f + 0.1f * mottle), stained * 0.45f);
		color = mix_float(color, fissure_color[k], fissure * 0.7f);
		point.color[k] = color;
	}
	point.height = 0.0006f * (1.0f - fissure) + 0.00015f * fibres + 0.0001f * grit;
	point.roughness = clamp_unit(0.8f + 0.1f * fissure - 0.1f * stained);
	return point;
}

// The distance from (u, v) to the nearest point of a lattice (in tile
// units, wrapping), and that point's own numbers
static float nearest_lattice(float u, float v, float step_u, float step_v, bool staggered, int *cell_x, int *cell_y)
{
	float row = floorf(v / step_v + 0.5f);
	float shift = staggered && ((int)row & 1) ? 0.5f * step_u : 0.0f;
	float column = floorf((u - shift) / step_u + 0.5f);
	float du = u - (column * step_u + shift);
	float dv = v - row * step_v;

	*cell_x = (int)column;
	*cell_y = (int)row;
	return sqrtf(du * du + dv * dv);
}

// An areole's spines round (du, dv) from it (tile units): count thin
// straight spines out from it, length long, each its own way a little;
// how much of a spine is there
static float areole_spines(float du, float dv, int count, float length, float width, uint32_t seed, int cell_x, int cell_y)
{
	float r = sqrtf(du * du + dv * dv);
	float angle = atan2f(dv, du);
	float best = 0.0f;

	if (r > length || r < 1e-5f)
	{
		return 0.0f;
	}
	for (int i = 0; i < count; i++)
	{
		float way = 6.2831853f * ((float)i + 0.4f * hash_unit(cell_x * 31 + i, cell_y, seed)) / (float)count;
		float own_length = length * (0.6f + 0.4f * hash_unit(cell_x, cell_y * 17 + i, seed + 1u));
		float off = fabsf(sinf(angle - way)) * r;

		if (cosf(angle - way) > 0.0f && r < own_length)
		{
			best = fmaxf(best, (1.0f - smooth_step(width * 0.5f, width, off)) * (1.0f - 0.5f * r / own_length));
		}
	}
	return best;
}

// A ribbed cactus's skin (a saguaro's, a barrel's, an organ pipe's): the
// picture one rib across (copacator puts one round each rib, its crest up
// the picture's middle), its own length up: waxy green, darker down into
// the valleys either side, paler and a little yellower on the crest; up the
// crest the areoles, felted gray-white pads, a straight spine cluster out
// of each, pale tan, the middle spine longer and darker
static bark_point_t cactus_ribbed_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float across = fabsf(u - 0.5f) * 2.0f;
	int cell_x;
	int cell_y;
	float areole_distance = nearest_lattice(u - 0.5f, v, 1.0f, 0.25f, false, &cell_x, &cell_y);
	float du = u - 0.5f;
	float dv = v - (float)cell_y * 0.25f;
	float felt = 1.0f - smooth_step(0.035f, 0.05f, areole_distance);
	float spines = areole_spines(du, dv, 9, 0.16f, 0.006f, seed, cell_x, cell_y);
	float middle_spine = areole_spines(du, dv, 1, 0.22f, 0.009f, seed + 5u, cell_x, cell_y + 7);
	float mottle = tiling_fractal(u, v, 8, 4, 0.6f, seed + 2u);
	float streaks = tiling_fractal(u * 0.25f, v, 16, 3, 0.55f, seed + 3u);
	float grit = tiling_fractal(u, v, 64, 2, 0.6f, seed + 4u);
	const float green[3] = { 0.34f, 0.44f, 0.29f };
	const float valley[3] = { 0.20f, 0.28f, 0.18f };
	const float crest[3] = { 0.48f, 0.54f, 0.38f };
	const float felt_color[3] = { 0.78f, 0.76f, 0.70f };
	const float spine_color[3] = { 0.80f, 0.72f, 0.54f };
	const float dark_spine[3] = { 0.40f, 0.30f, 0.22f };

	for (int k = 0; k < 3; k++)
	{
		float c = mix_float(crest[k], green[k], smooth_step(0.0f, 0.5f, across));

		c = mix_float(c, valley[k], smooth_step(0.6f, 1.0f, across));
		c *= (1.0f + 0.1f * mottle) * (1.0f + 0.05f * streaks) * (1.0f + 0.04f * grit);
		c = mix_float(c, felt_color[k] * (0.9f + 0.15f * grit), felt);
		c = mix_float(c, spine_color[k], spines);
		c = mix_float(c, dark_spine[k], middle_spine);
		point.color[k] = c;
	}
	point.height = 0.002f * (1.0f - across * across) + 0.0015f * felt + 0.001f * fmaxf(spines, middle_spine) + 0.0002f * grit;
	point.roughness = clamp_unit(0.45f + 0.1f * mottle + 0.35f * felt + 0.2f * spines);
	return point;
}

// A prickly pear's pad (Opuntia): smooth, a fresh yellowish green, a
// little blotchy, the areoles in staggered rows across it, each a small
// brownish tuft of glochids, a short pale spine or two out of some
static bark_point_t cactus_pad_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	int cell_x;
	int cell_y;
	float distance = nearest_lattice(u, v, 0.25f, 0.2f, true, &cell_x, &cell_y);
	float shift = (cell_y & 1) ? 0.125f : 0.0f;
	float du = u - ((float)cell_x * 0.25f + shift);
	float dv = v - (float)cell_y * 0.2f;
	float tuft = 1.0f - smooth_step(0.018f, 0.03f, distance);
	float ring = (1.0f - smooth_step(0.03f, 0.05f, distance)) * (1.0f - tuft);
	float spines = hash_unit(cell_x, cell_y, seed + 9u) > 0.4f ? areole_spines(du, dv, 2, 0.09f, 0.004f, seed, cell_x, cell_y) : 0.0f;
	float mottle = tiling_fractal(u, v, 6, 4, 0.6f, seed + 2u);
	float grit = tiling_fractal(u, v, 64, 2, 0.6f, seed + 4u);
	const float green[3] = { 0.38f, 0.52f, 0.24f };
	const float tuft_color[3] = { 0.52f, 0.40f, 0.22f };
	const float spine_color[3] = { 0.86f, 0.82f, 0.68f };

	for (int k = 0; k < 3; k++)
	{
		float c = green[k] * (1.0f + 0.14f * mottle) * (1.0f + 0.04f * grit);

		// (a faint purplish ring round each areole)
		c = mix_float(c, c * 0.85f + (k == 0 ? 0.06f : 0.0f), ring * 0.5f);
		c = mix_float(c, tuft_color[k] * (0.85f + 0.3f * grit), tuft);
		c = mix_float(c, spine_color[k], spines);
		point.color[k] = c;
	}
	point.height = 0.0008f * tuft + 0.0006f * spines + 0.0003f * mottle;
	point.roughness = clamp_unit(0.42f + 0.08f * mottle + 0.4f * tuft);
	return point;
}

typedef bark_point_t (*bark_sampler_t)(float meters, uint32_t seed, float x, float y);

// A picture's colors all lighter (or darker) by factor
static void scale_colors(field_t *field, float factor)
{
	size_t count = (size_t)field->size * (size_t)field->size * 3;

	for (size_t i = 0; i < count; i++)
	{
		field->color[i] = fminf(field->color[i] * factor, 1.0f);
	}
}

// A bark's picture from its sampler: four samples a pixel, then its
// hollows shaded, sharpened
static bool make_bark_sampled(const texture_settings_t *settings, field_t *field, bark_sampler_t sample, float hollow_meters, float hollow_strength)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				bark_point_t point = sample(field->meters, settings->seed, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters);

				height_sum += point.height;
				roughness_sum += point.roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += point.color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	shade_hollows(field, (int)fminf(fmaxf(hollow_meters / pixel_meters, 2.0f), 10.0f), hollow_meters, hollow_strength);
	bake_light(field, settings->baked_light);
	sharpen_color(field, (int)fminf(fmaxf(0.008f / pixel_meters, 3.0f), 16.0f), 0.5f);
	sharpen_color(field, 1, 0.9f);
	return true;
}

// The long strips between a thuja's furrows: tall cells (as tall_cells), but
// only the edges running up the picture count: one strip's end against the
// next one's in its own column is no furrow (end_out: how far that is, for
// what is the strip's own to fade out by there)
static float strip_cells(float u, float v, int across, int down, float meters, uint32_t seed, int *id_x, int *id_y, float *end_out)
{
	float px = u * (float)across;
	float py = v * (float)down;
	int ix = (int)floorf(px);
	int iy = (int)floorf(py);
	float centers[15][2];
	int nearest = 0;
	float best = 1e9f;
	float edge = 1e9f;
	float end = 1e9f;
	float width = meters / (float)across;
	float height = meters / (float)down;

	for (int n = 0; n < 15; n++)
	{
		int dx = n % 5 - 2;
		int dy = n / 5 - 1;
		int gx = wrap_index(ix + dx, across);
		int gy = wrap_index(iy + dy, down);
		float distance;

		centers[n][0] = (float)(ix + dx) + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.95f;
		centers[n][1] = (float)(iy + dy) + 0.5f + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.95f;
		distance = (centers[n][0] - px) * (centers[n][0] - px) + (centers[n][1] - py) * (centers[n][1] - py);
		if (distance < best)
		{
			best = distance;
			nearest = n;
			*id_x = gx;
			*id_y = gy;
		}
	}
	for (int n = 0; n < 15; n++)
	{
		float dx = centers[n][0] - centers[nearest][0];
		float dy = centers[n][1] - centers[nearest][1];
		float normal_x = dx / width;
		float normal_y = dy / height;
		float steep = fabsf(normal_x) / fmaxf(sqrtf(normal_x * normal_x + normal_y * normal_y), 1e-6f);
		float distance;

		if (n == nearest)
		{
			continue;
		}
		distance = -((px - 0.5f * (centers[n][0] + centers[nearest][0])) * dx + (py - 0.5f * (centers[n][1] + centers[nearest][1])) * dy)
			/ fmaxf(sqrtf(normal_x * normal_x + normal_y * normal_y), 1e-6f);
		// (the more it lies across the grain, the less of a furrow it is)
		edge = fminf(edge, distance + 0.02f * (1.0f - smooth_step(0.88f, 0.97f, steep)));
		end = fminf(end, distance + 0.03f * smooth_step(0.95f, 0.99f, steep));
	}
	*end_out = fmaxf(end, 0.0f);
	return fmaxf(edge, 0.0f);
}

// A thuja's bark (Thuja occidentalis; after photographs of old ones; a
// cedar's, a juniper's much the same): long flat strips up the trunk, a
// finger or two wide, wandering a little, parted by thin furrows as long as
// a forearm that run into one another and close again, red brown inside;
// the strips' faces weathered, gray and mauve, olive where algae are,
// finely fibrous; thin sheets of them torn off up the grain, pink and
// salmon under them, their ragged edges lifting, a few pale splinters
static bark_point_t thuja_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float bend = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.33f), 2.0f), 3, 0.5f, seed + 1u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.018f), 8.0f), 4, 0.6f, seed + 2u);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0028f), 16.0f), 2, 0.6f, seed + 3u);
	float sway = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.03f), 6.0f), (int)fmaxf(roundf(meters / 0.09f), 3.0f), 3, seed + 4u);
	// (the furrows' ways: all of them wander together, each a little by itself)
	float warp_u = u + (0.022f * bend + 0.0055f * sway) / meters;
	float fibers = staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.0036f), 16.0f), (int)fmaxf(roundf(meters / 0.05f), 8.0f), 3, seed + 5u);
	float fine = staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.0016f), 32.0f), (int)fmaxf(roundf(meters / 0.014f), 16.0f), 2, seed + 6u);
	float blotch = staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.05f), 4.0f), (int)fmaxf(roundf(meters / 0.16f), 2.0f), 4, seed + 7u);
	int strip_x = 0;
	int strip_y = 0;
	int crack_x = 0;
	int crack_y = 0;
	float strip_end = 0.0f;
	float crack_end = 0.0f;
	float edge = strip_cells(warp_u, v, (int)fmaxf(roundf(meters / 0.019f), 8.0f), (int)fmaxf(roundf(meters / 0.22f), 3.0f), meters, seed + 20u, &strip_x, &strip_y, &strip_end);
	float crack_edge = strip_cells(warp_u + 0.0022f * fibers / meters, v, (int)fmaxf(roundf(meters / 0.0085f), 16.0f), (int)fmaxf(roundf(meters / 0.075f), 5.0f), meters, seed + 30u,
		&crack_x, &crack_y, &crack_end);
	// (a strip's own numbers, faded out to its ends)
	float own = smooth_step(0.0f, 0.012f, strip_end);
	float strip_tone = mix_float(0.5f, hash_unit(strip_x, strip_y, seed + 40u), own);
	float strip_high = mix_float(0.5f, hash_unit(strip_x, strip_y, seed + 41u), own);
	float strip_hue = mix_float(0.5f, hash_unit(strip_x, strip_y, seed + 42u), own);
	// How open the furrow is here: closed for most of its length
	float open = staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.03f), 6.0f), (int)fmaxf(roundf(meters / 0.24f), 2.0f), 3, seed + 8u);
	float furrow_wide = 0.0017f * smooth_step(-0.16f, 0.42f, open);
	float torn = 0.0014f * fibers + 0.0006f * fine + 0.0008f * mottle;
	float furrow = (1.0f - smooth_step(furrow_wide * 0.5f, furrow_wide + 0.0007f, edge + torn)) * smooth_step(0.0002f, 0.0008f, furrow_wide);
	float bank = 1.0f - smooth_step(furrow_wide, furrow_wide + 0.004f, edge + torn);
	// The thin cracks in a strip's face: here and there
	float crack_open = smooth_step(-0.05f, 0.3f, staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.028f), 6.0f), (int)fmaxf(roundf(meters / 0.1f), 3.0f), 3, seed + 9u));
	float crack = (1.0f - smooth_step(0.0002f, 0.0011f, crack_edge + 0.4f * torn)) * crack_open;
	// The sheets torn off it, two of them, one under the other: how far
	// inside what is left of each (their edges long ragged tongues)
	float tongues = staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.0085f), 16.0f), (int)fmaxf(roundf(meters / 0.095f), 5.0f), 3, seed + 10u);
	float sheet = 0.27f + 0.75f * blotch + 0.62f * tongues + 0.42f * (strip_tone - 0.45f) + 0.10f * mottle + 0.10f * fine - 0.12f * bank;
	float under_sheet = 0.44f + 0.8f * blotch + 0.45f * tongues + 0.3f * (strip_tone - 0.45f) - 0.08f * bank;
	float on_sheet = smooth_step(0.0f, 0.05f, sheet);
	float on_under = smooth_step(0.0f, 0.12f, under_sheet);
	float rim = on_sheet * (1.0f - smooth_step(0.0f, 0.08f, sheet));
	float under_rim = (1.0f - smooth_step(0.0f, 0.07f, -sheet)) * (1.0f - on_sheet);
	float algae = smooth_step(0.0f, 0.42f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.14f), 3.0f), 4, 0.6f, seed + 11u) + 0.35f * (strip_hue - 0.4f) + 0.25f * mottle);
	// Pale splinters: thin, along the torn edges
	float splinter = smooth_step(0.27f, 0.38f, staggered_noise(warp_u, v, (int)fmaxf(roundf(meters / 0.0055f), 16.0f), (int)fmaxf(roundf(meters / 0.07f), 6.0f), 1, seed + 12u))
		* smooth_step(0.02f, 0.3f, bank + 0.7f * rim) * smooth_step(0.05f, 0.3f, open + 0.4f * mottle) * (1.0f - furrow);
	const float gray[3] = { 0.70f, 0.645f, 0.56f };
	const float mauve[3] = { 0.735f, 0.63f, 0.56f };
	const float olive[3] = { 0.65f, 0.625f, 0.50f };
	const float tan[3] = { 0.73f, 0.63f, 0.51f };
	const float pink[3] = { 0.74f, 0.60f, 0.52f };
	const float salmon[3] = { 0.685f, 0.505f, 0.42f };
	const float red_brown[3] = { 0.53f, 0.37f, 0.285f };
	const float deep[3] = { 0.32f, 0.225f, 0.165f };
	const float pale[3] = { 0.86f, 0.82f, 0.70f };
	// The face's own skin: thin small scales coming off it, longer up it
	float skin = staggered_noise(warp_u + 0.002f * mottle / meters, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), (int)fmaxf(roundf(meters / 0.016f), 8.0f), 3, seed + 13u);
	float scale_step = 5.0f * skin + 0.35f * grit - floorf(5.0f * skin + 0.35f * grit);
	float scale_edge = (1.0f - smooth_step(0.0f, 0.16f, scale_step)) * smooth_step(-0.15f, 0.3f, mottle + 0.4f * blotch);
	float worn = clamp_unit(0.5f + 1.3f * (strip_hue - 0.5f) + 0.7f * mottle);
	float height;

	for (int k = 0; k < 3; k++)
	{
		float face = mix_float(mix_float(gray[k], mauve[k], worn), tan[k], smooth_step(0.55f, 1.0f, strip_tone + 0.4f * blotch) * 0.6f);
		float bared = mix_float(pink[k], salmon[k], 1.0f - on_under);

		face = mix_float(face, olive[k], 0.8f * algae) * (0.93f + 0.14f * strip_high);
		face *= 1.0f + 0.12f * rim;
		bared *= (0.95f + 0.1f * strip_high) * (1.0f - 0.3f * under_rim);
		face = mix_float(bared, face, on_sheet);
		face *= (1.0f + 0.22f * fibers) * (1.0f + 0.16f * fine) * (1.0f + 0.17f * mottle) * (1.0f + 0.11f * grit) * (1.0f - 0.16f * scale_edge);
		face = mix_float(face, red_brown[k], 0.75f * crack);
		face = mix_float(face, red_brown[k] * 1.25f, 0.28f * bank);
		face = mix_float(face, pale[k] * (1.0f + 0.1f * fine), 0.75f * splinter);
		{
			// (inside a furrow: red brown up its sides, dark down in it)
			float down = 1.0f - smooth_step(0.0f, furrow_wide * 0.7f, edge + torn);
			float inside = mix_float(red_brown[k], deep[k], down * smooth_step(0.0008f, 0.0022f, furrow_wide)) * (1.0f + 0.35f * fibers) * (1.0f + 0.2f * grit);

			point.color[k] = mix_float(face, inside, furrow);
		}
	}
	height = 0.0022f * strip_high + 0.0012f * blotch + 0.0006f * on_sheet + 0.0004f * on_under + 0.0003f * rim + 0.0006f * fibers + 0.0002f * fine + 0.0007f * mottle + 0.00014f * floorf(5.0f * skin + 0.35f * grit) + 0.0002f * grit;
	height += 0.0008f * splinter - 0.0012f * crack - 0.0010f * bank;
	point.height = height - furrow * (0.0016f + 1.4f * furrow_wide);
	point.roughness = clamp_unit(0.86f + 0.06f * furrow + 0.02f * mottle);
	return point;
}

// A willow's bark's sheets in one of its layers: how wide apart across the
// trunk, how far up it, how wide and long each, how much they lean out of
// upright, how high they lie and how much that differs from one to the
// next, how many there are of those there could be
typedef struct
{
	float across;
	float down;
	float wide;
	float tall;
	float lean;
	float high;
	float high_range;
	float cover;
	uint32_t seed;
} willow_layer_t;

// The sheet on top at a point, among all the layers'
typedef struct
{
	int layer;                     // -1: none
	float high;
	float inside;                  // how far inside its edge (meters)
	float along;                   // up it from its middle, across it (meters)
	float out;
	float half;                    // half its width there
	float tone;
	float hue;
	float number;                  // one more of its own, 0..1
	float shade;                   // the shade on it of those over it, 0..1
} willow_sheet_t;

#define WILLOW_LAYERS 3

// How far inside a sheet a point is (meters, under 0 outside)
static float willow_sheet_inside(const willow_layer_t *layer, int column, int row, int columns, int rows, float u, float v, float meters, float torn, willow_sheet_t *sheet)
{
	int x = wrap_index(column, columns);
	int y = wrap_index(row, rows);
	float middle_u = ((float)column + 0.5f + 0.9f * (hash_unit(x, y, layer->seed) - 0.5f)) / (float)columns;
	float middle_v = ((float)row + 0.5f + 0.9f * (hash_unit(x, y, layer->seed + 1u) - 0.5f)) / (float)rows;
	float lean = hash_unit(x, y, layer->seed + 2u) * 2.0f - 1.0f;
	float size = 0.75f + 0.5f * hash_unit(x, y, layer->seed + 3u);
	float bow = (hash_unit(x, y, layer->seed + 4u) - 0.5f) * 0.5f;
	float along = (v - middle_v) * meters;
	float reach = 0.5f * layer->tall * size;
	float t = along / reach;
	float out;

	if (fabsf(t) >= 1.15f || hash_unit(x, y, layer->seed + 5u) > layer->cover)
	{
		return -1.0f;
	}
	// (most of them near upright, a few leaning well over)
	lean = layer->lean * lean * (0.35f + 0.65f * lean * lean);
	out = (u - middle_u) * meters - lean * along - bow * layer->wide * t * t;
	sheet->along = along;
	sheet->out = out;
	// (ending in long torn points, not both alike)
	sheet->half = 0.5f * layer->wide * (0.7f + 0.6f * hash_unit(x, y, layer->seed + 6u)) * (1.0f - powf(fabsf(clamp_unit(fabsf(t))), t < 0.0f ? 3.2f : 2.2f));
	sheet->tone = hash_unit(x, y, layer->seed + 7u);
	sheet->hue = hash_unit(x, y, layer->seed + 8u);
	sheet->number = hash_unit(x, y, layer->seed + 9u);
	sheet->high = layer->high + layer->high_range * hash_unit(x, y, layer->seed + 10u);
	return fminf(sheet->half - fabsf(out) + torn, (1.0f - fabsf(t)) * reach * 0.25f + torn);
}

static willow_sheet_t willow_top_sheet(const willow_layer_t *layers, int layer_count, float u, float v, float meters, const float *torn)
{
	willow_sheet_t top = { .layer = -1, .high = -1.0f };
	willow_sheet_t found[96];
	float inside[96];
	int count = 0;

	for (int l = 0; l < layer_count; l++)
	{
		int columns = (int)fmaxf(roundf(meters / layers[l].across), 4.0f);
		int rows = (int)fmaxf(roundf(meters / layers[l].down), 2.0f);
		int column = (int)floorf(u * (float)columns);
		int row = (int)floorf(v * (float)rows);

		for (int n = 0; n < 25 && count < 96; n++)
		{
			willow_sheet_t sheet = { .layer = l };
			float in = willow_sheet_inside(&layers[l], column + n % 5 - 2, row + n / 5 - 2, columns, rows, u, v, meters, torn[l], &sheet);

			if (in < -0.012f)
			{
				continue;
			}
			found[count] = sheet;
			inside[count++] = in;
			if (in > 0.0f && sheet.high > top.high)
			{
				top = sheet;
				top.inside = in;
			}
		}
	}
	top.shade = 0.0f;
	for (int i = 0; i < count; i++)
	{
		// (over it, its edge near: the higher over it, the wider its shade)
		if (inside[i] <= 0.0f && found[i].high > top.high)
		{
			float wide = 0.0015f + 0.9f * fminf(found[i].high - fmaxf(top.high, 0.0f), 0.010f);

			top.shade = fmaxf(top.shade, 1.0f - smooth_step(0.0f, wide, -inside[i]));
		}
	}
	return top;
}

// A willow's bark (Salix; after a photograph): long torn sheets up the
// trunk, lying over one another, most near upright, some leaning across
// the others; gray brown, olive where algae are, rough, of small scales,
// cracked across here and there; between and under them stringy ones,
// straw and orange brown
static bark_point_t willow_bark_sample(float meters, uint32_t seed, float x, float y)
{
	const willow_layer_t layers[WILLOW_LAYERS] = {
		{ 0.064f, 0.32f, 0.062f, 0.56f, 0.12f, 0.0080f, 0.0055f, 0.58f, seed + 100u },
		{ 0.030f, 0.17f, 0.030f, 0.36f, 0.42f, 0.0042f, 0.0085f, 0.85f, seed + 200u },
		{ 0.015f, 0.12f, 0.019f, 0.30f, 0.26f, 0.0010f, 0.0050f, 0.95f, seed + 300u },
	};
	const willow_layer_t scales = { 0.0090f, 0.034f, 0.0120f, 0.074f, 0.16f, 0.0f, 0.0013f, 0.80f, seed + 400u };
	const float gray[3] = { 0.605f, 0.530f, 0.430f };
	const float dun[3] = { 0.560f, 0.475f, 0.365f };
	const float olive[3] = { 0.545f, 0.510f, 0.325f };
	const float orange[3] = { 0.590f, 0.440f, 0.315f };
	const float straw[3] = { 0.665f, 0.555f, 0.415f };
	const float deep[3] = { 0.310f, 0.235f, 0.155f };
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.020f), 8.0f), 4, 0.6f, seed + 2u);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0045f), 16.0f), 3, 0.6f, seed + 3u);
	float moss = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.18f), 3.0f), 4, 0.6f, seed + 4u);
	float sway = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.05f), 5.0f), (int)fmaxf(roundf(meters / 0.16f), 3.0f), 3, seed + 5u);
	float swayed = u + 0.0120f * sway / meters;
	float jag = staggered_noise(swayed, v, (int)fmaxf(roundf(meters / 0.0075f), 16.0f), (int)fmaxf(roundf(meters / 0.024f), 8.0f), 4, seed + 6u);
	const float torn[WILLOW_LAYERS] = { 0.0105f * jag + 0.0015f * grit, 0.0070f * jag + 0.0012f * grit, 0.0030f * jag };
	const float scale_torn = 0.0058f * jag + 0.0026f * grit + 0.0012f * mottle;
	willow_sheet_t sheet = willow_top_sheet(layers, WILLOW_LAYERS, swayed, v, meters, torn);
	willow_sheet_t scale = willow_top_sheet(&scales, 1, swayed + 0.0015f * grit / meters, v, meters, &scale_torn);
	// (the strings of it run along the sheet, whichever way it leans)
	float grain_u = sheet.layer >= 0 ? sheet.out / meters + sheet.tone * 7.0f : swayed;
	float fibers = staggered_noise(sheet.layer >= 0 ? floorf(sheet.number * 97.0f) + grain_u : grain_u, v, (int)fmaxf(roundf(meters / 0.0045f), 16.0f),
		(int)fmaxf(roundf(meters / 0.09f), 8.0f), 3, seed + 7u);
	float fine = staggered_noise(swayed, v, (int)fmaxf(roundf(meters / 0.0026f), 32.0f), (int)fmaxf(roundf(meters / 0.020f), 16.0f), 2, seed + 8u);
	float stringy = 1.0f;
	float cover = sheet.layer >= 0 ? smooth_step(0.0f, 0.0012f, sheet.inside) : 0.0f;
	float round = sheet.layer >= 0 ? smooth_step(0.0f, sheet.layer == 0 ? 0.018f : 0.009f, sheet.inside) : 0.0f;
	float crack = 0.0f;
	float algae;
	float scale_on;

	if (sheet.layer == 0)
	{
		stringy = 0.0f;
	}
	else if (sheet.layer == 1)
	{
		stringy = smooth_step(0.66f, 0.76f, sheet.hue);
	}
	else if (sheet.layer == 2)
	{
		stringy = smooth_step(0.25f, 0.45f, sheet.hue);
	}
	// A crack across some of the broad ones, jagged, open a little
	if (sheet.layer == 0 && sheet.number < 0.55f)
	{
		float line = fabsf(sheet.along - (sheet.number - 0.27f) * 0.45f - 0.012f * mottle - 0.004f * jag);

		crack = 1.0f - smooth_step(0.0004f, 0.0021f, line);
	}
	scale_on = (scale.layer >= 0 ? 1.0f : 0.0f) * (1.0f - 0.55f * stringy);
	algae = smooth_step(-0.02f, 0.48f, moss + 0.30f * (sheet.hue - 0.5f) + 0.30f * mottle) * (1.0f - 0.85f * stringy);
	for (int k = 0; k < 3; k++)
	{
		float face = mix_float(dun[k], gray[k], smooth_step(0.1f, 0.8f, sheet.tone + 0.4f * mottle));
		float strung = mix_float(orange[k], straw[k], smooth_step(0.25f, 0.85f, sheet.tone + 0.30f * fibers));
		float value;

		face = mix_float(face, olive[k], 0.80f * algae);
		face *= 1.0f + scale_on * (0.26f * (scale.tone - 0.5f) - 0.26f * scale.shade * (0.5f + scale.number));
		face *= (1.0f + 0.26f * grit) * (1.0f + 0.18f * mottle) * (1.0f + 0.12f * fibers) * (1.0f + 0.10f * fine);
		// (weathered gray on its back, orange down its sides)
		strung = mix_float(strung, dun[k], 0.75f * smooth_step(-0.15f, 0.55f, mottle + 0.9f * (round - 0.55f) + 0.7f * fibers + 0.8f * (sheet.tone - 0.4f)));
		strung *= 1.0f + scale_on * (0.20f * (scale.tone - 0.5f) - 0.22f * scale.shade);
		strung *= (1.0f + 0.36f * fibers) * (1.0f + 0.22f * fine) * (1.0f + 0.10f * mottle);
		value = mix_float(face, strung, stringy) * (0.90f + 0.20f * sheet.number);
		value *= mix_float(0.86f, 1.04f, round);
		value *= 1.0f - 0.38f * sheet.shade;
		value *= sheet.layer == 2 ? 0.88f : 1.0f;
		value = mix_float(value, deep[k], 0.8f * crack);
		point.color[k] = mix_float(deep[k] * (1.0f + 0.5f * fibers), value, cover);
	}
	point.height = fmaxf(sheet.high, 0.0f) + 0.0034f * round + 0.0007f * grit + 0.0006f * mottle + (0.0006f + 0.0008f * stringy) * fibers + 0.0003f * fine;
	point.height += scale_on * (fmaxf(scale.high, 0.0f) - 0.0005f * scale.shade) - 0.0035f * crack - 0.0015f * (1.0f - cover);
	point.roughness = clamp_unit(0.90f + 0.03f * mottle);
	return point;
}

// How far inside a cherry's bark's lens lying across the trunk (a lenticel)
// a point is, 1 in its middle, 0 at its rim, below 0 outside; the nearest
// of those scattered one to a cell, chance: how many of the cells have one;
// up: how far up it (-1 .. 1), number: one of its own
static float cherry_lens(float u, float v, float meters, float cell_wide, float cell_tall, float chance, float most_long, float most_thick, uint32_t seed, float *up, float *number)
{
	int columns = (int)fmaxf(roundf(meters / cell_wide), 4.0f);
	int rows = (int)fmaxf(roundf(meters / cell_tall), 4.0f);
	int column = (int)floorf(u * (float)columns);
	int row = (int)floorf(v * (float)rows);
	float best = -9.0f;

	for (int n = 0; n < 9; n++)
	{
		int cx = column + n % 3 - 1;
		int cy = row + n / 3 - 1;
		int x = wrap_index(cx, columns);
		int y = wrap_index(cy, rows);
		float size = hash_unit(x, y, seed + 3u);
		float half_long = most_long * (0.22f + 0.78f * size * size);
		float half_thick = most_thick * (0.45f + 0.55f * size) * (0.7f + 0.6f * hash_unit(x, y, seed + 4u));
		float out;
		float off;
		float inside;

		if (hash_unit(x, y, seed) > chance)
		{
			continue;
		}
		out = (u - ((float)cx + 0.5f + 0.8f * (hash_unit(x, y, seed + 1u) - 0.5f)) / (float)columns) * meters / half_long;
		off = (v - ((float)cy + 0.5f + 0.7f * (hash_unit(x, y, seed + 2u) - 0.5f)) / (float)rows) * meters;
		off += 0.02f * half_long * out * (hash_unit(x, y, seed + 5u) - 0.5f) * 4.0f;
		off /= half_thick;
		// (a lens: to a point at both ends)
		inside = fabsf(out) < 1.0f ? powf(1.0f - out * out, 1.25f) - fabsf(off) : -fabsf(off) - 4.0f * (fabsf(out) - 1.0f) - 0.02f;
		if (inside > best)
		{
			best = inside;
			*up = off;
			*number = hash_unit(x, y, seed + 6u);
		}
	}
	return best;
}

// How far inside a piece of a cherry's loose skin a point is (meters, below
// 0 outside): one here and there, longer across the trunk than up it, its
// long edges near straight, its ends torn in tongues; end: which way along
// it (-1 .. 1), low: how far down it (-1 .. 1)
static float cherry_loose(float u, float v, float meters, float tongues, float jag, uint32_t seed, float *end, float *low, float *number)
{
	int columns = (int)fmaxf(roundf(meters / 0.25f), 3.0f);
	int rows = (int)fmaxf(roundf(meters / 0.125f), 3.0f);
	int column = (int)floorf(u * (float)columns);
	int row = (int)floorf(v * (float)rows);
	float best = -1.0f;

	for (int n = 0; n < 9; n++)
	{
		int cx = column + n % 3 - 1;
		int cy = row + n / 3 - 1;
		int x = wrap_index(cx, columns);
		int y = wrap_index(cy, rows);
		float size = hash_unit(x, y, seed + 3u);
		float half_long = 0.030f + 0.055f * size;
		float half_tall = 0.007f + 0.022f * size * hash_unit(x, y, seed + 4u) + 0.005f * size;
		float out;
		float off;
		float inside;

		if (hash_unit(x, y, seed) > 0.46f)
		{
			continue;
		}
		out = (u - ((float)cx + 0.5f + 0.8f * (hash_unit(x, y, seed + 1u) - 0.5f)) / (float)columns) * meters;
		off = (v - ((float)cy + 0.5f + 0.8f * (hash_unit(x, y, seed + 2u) - 0.5f)) / (float)rows) * meters;
		off += 0.16f * (hash_unit(x, y, seed + 5u) - 0.5f) * out;
		inside = fminf((half_long * (1.0f + 0.75f * tongues) - fabsf(out)) * 0.6f, half_tall * (1.0f + 0.5f * jag) - fabsf(off));
		if (inside > best)
		{
			best = inside;
			*end = out / half_long;
			*low = off / half_tall;
			*number = hash_unit(x, y, seed + 6u);
		}
	}
	return best;
}

// A cherry's bark (Prunus avium; after a photograph): satin, red brown and
// gray brown in broad smears round the trunk, finely drawn out across it;
// lenticels across it, long tan lenses with a dark crack along them in a
// dark rim; here and there a piece of skin loose, pale, its ends torn;
// broken along a few crooked lines up the trunk, rough and olive gray by
// them
static bark_point_t cherry_bark_sample(float meters, uint32_t seed, float x, float y)
{
	const float red[3] = { 0.485f, 0.275f, 0.215f };
	const float brown[3] = { 0.530f, 0.365f, 0.270f };
	const float mauve[3] = { 0.500f, 0.375f, 0.325f };
	const float olive[3] = { 0.505f, 0.405f, 0.295f };
	const float tan[3] = { 0.760f, 0.515f, 0.340f };
	const float peel[3] = { 0.740f, 0.540f, 0.430f };
	const float bared[3] = { 0.610f, 0.265f, 0.160f };
	const float deep[3] = { 0.170f, 0.105f, 0.075f };
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float broad = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.25f), 2.0f), 3, 0.5f, seed + 1u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.025f), 8.0f), 4, 0.6f, seed + 2u);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0035f), 16.0f), 3, 0.6f, seed + 3u);
	float warp_v = v + (0.006f * broad + 0.0015f * mottle) / meters;
	float smear = staggered_noise(warp_v, u, (int)fmaxf(roundf(meters / 0.055f), 4.0f), (int)fmaxf(roundf(meters / 0.15f), 2.0f), 4, seed + 4u);
	float smear_other = staggered_noise(warp_v, u, (int)fmaxf(roundf(meters / 0.03f), 4.0f), (int)fmaxf(roundf(meters / 0.10f), 2.0f), 3, seed + 5u);
	float threads = staggered_noise(warp_v, u, (int)fmaxf(roundf(meters / 0.0045f), 16.0f), (int)fmaxf(roundf(meters / 0.028f), 8.0f), 4, seed + 6u);
	float fine = staggered_noise(warp_v, u, (int)fmaxf(roundf(meters / 0.0018f), 32.0f), (int)fmaxf(roundf(meters / 0.009f), 16.0f), 2, seed + 7u);
	// The lines it is broken along: up the trunk, crooked, a while each
	float wander = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.5f), 2.0f), (int)fmaxf(roundf(meters / 0.11f), 3.0f), 4, seed + 8u);
	float steps = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), (int)fmaxf(roundf(meters / 0.02f), 8.0f), 3, seed + 9u);
	float line_at = (u + (0.120f * wander + 0.016f * steps + 0.004f * grit) / meters) * fmaxf(roundf(meters / 0.25f), 2.0f);
	float to_line = fabsf(line_at - floorf(line_at) - 0.5f) * meters / fmaxf(roundf(meters / 0.25f), 2.0f);
	float broken = smooth_step(-0.10f, 0.14f, staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.25f), 2.0f), (int)fmaxf(roundf(meters / 0.17f), 3.0f), 3, seed + 10u));
	float rough_by = 1.0f - smooth_step(0.2f, 1.0f, to_line / (0.040f + 0.06f * mottle + 0.04f * smear_other + 0.012f * grit));
	float old = clamp_unit(broken * rough_by);
	float crumbs = tiling_fractal(u + 0.003f * grit / meters, v, (int)fmaxf(roundf(meters / 0.011f), 16.0f), 4, 0.65f, seed + 11u);
	float layer = 3.5f * crumbs + 0.8f * mottle - floorf(3.5f * crumbs + 0.8f * mottle);
	float layer_edge = (1.0f - smooth_step(0.0f, 0.18f, layer)) * old;
	float crack_wide = 0.0032f * smooth_step(0.15f, 0.9f, broken) * smooth_step(-0.30f, 0.22f, mottle + 0.6f * steps);
	float crack = (1.0f - smooth_step(crack_wide * 0.4f, crack_wide + 0.0008f, to_line + 0.002f * grit + 0.0025f * crumbs)) * smooth_step(0.0003f, 0.0012f, crack_wide);
	// Its skin torn across here and there, a thin dark line, the skin over
	// it lifting a little
	float tear_at = warp_v * roundf(meters / 0.055f) + 1.1f * smear + 0.5f * broad + 0.10f * threads;
	float tear_in = tear_at - floorf(tear_at);
	float torn = smooth_step(-0.02f, 0.16f, smear_other + 0.35f * mottle + 0.35f * rough_by * broken);
	float tear = (1.0f - smooth_step(0.0f, 0.022f, tear_in)) * torn;
	float pits;
	float tear_lip = smooth_step(0.90f, 0.99f, tear_in) * torn;
	// (dark pits and short cracks across, all over it)
	pits = smooth_step(0.24f, 0.42f, -(threads + 0.55f * grit + 0.35f * fine)) * smooth_step(-0.25f, 0.25f, mottle + 0.5f * smear_other);
	// Its loose skin
	float loose_end = 0.0f;
	float loose_low = 0.0f;
	float loose_number = 0.0f;
	float tongues = staggered_noise(warp_v, u, (int)fmaxf(roundf(meters / 0.008f), 8.0f), (int)fmaxf(roundf(meters / 0.10f), 4.0f), 3, seed + 12u);
	float jag = staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.05f), 8.0f), (int)fmaxf(roundf(meters / 0.045f), 8.0f), 3, seed + 13u);
	float loose_in = cherry_loose(u, warp_v, meters, tongues + 0.3f * jag, 0.9f * jag + 0.10f * grit, seed + 60u, &loose_end, &loose_low, &loose_number);
	float loose = smooth_step(0.0f, 0.0008f, loose_in);
	float loose_shade = (1.0f - smooth_step(0.0f, 0.0050f, -loose_in)) * (1.0f - loose) * (loose_low > 0.0f ? 1.0f : 0.35f);
	float loose_rim = loose * (1.0f - smooth_step(0.0f, 0.0022f, loose_in));
	float from_there = smooth_step(-0.022f, -0.002f, loose_in) * (1.0f - loose) * smooth_step(0.3f, 0.9f, loose_number > 0.5f ? loose_end : -loose_end);
	// Its lenticels, long ones and many short
	float long_up = 0.0f;
	float long_number = 0.0f;
	float short_up = 0.0f;
	float short_number = 0.0f;
	float ragged = 0.55f * threads + 0.40f * grit;
	float long_in = cherry_lens(u, warp_v, meters, 0.125f, 0.036f, 0.66f, 0.088f, 0.0052f, seed + 20u, &long_up, &long_number) + ragged;
	float short_in = cherry_lens(u, warp_v, meters, 0.055f, 0.022f, 0.36f, 0.026f, 0.0021f, seed + 40u, &short_up, &short_number) + ragged;
	float kept = (1.0f - 0.55f * old) * (1.0f - 0.85f * loose);
	float lens = fmaxf(smooth_step(0.0f, 0.20f, long_in), 0.75f * smooth_step(0.0f, 0.3f, short_in)) * kept;
	float around = fmaxf(smooth_step(-0.55f, 0.0f, long_in), 0.55f * smooth_step(-0.7f, 0.0f, short_in)) * kept * (1.0f - lens);
	float slit = (1.0f - smooth_step(0.05f, 0.18f, fabsf(long_up + 0.6f * threads + 0.45f * grit + 0.4f * (long_number - 0.5f)))) * smooth_step(0.15f, 0.5f, long_in) * smooth_step(-0.30f, 0.05f, mottle + 0.4f * grit) * kept;
	float height;

	for (int k = 0; k < 3; k++)
	{
		float skin = mix_float(brown[k], red[k], smooth_step(-0.10f, 0.30f, smear + 0.35f * broad + 0.10f * mottle));
		float value;

		skin = mix_float(skin, mauve[k], 0.65f * smooth_step(0.0f, 0.32f, smear_other - 0.3f * broad));
		skin = mix_float(skin, olive[k] * 0.93f, 0.40f * smooth_step(0.02f, 0.35f, -smear + 0.3f * mottle));
		skin *= (1.0f + 0.34f * threads) * (1.0f + 0.22f * fine) * (1.0f + 0.24f * mottle) * (1.0f + 0.16f * grit);
		// (thin flakes coming off it, pale)
		skin = mix_float(skin, peel[k] * 0.98f, 0.60f * smooth_step(0.24f, 0.34f, threads + 0.35f * grit + 0.25f * smear_other));
		skin = mix_float(skin, bared[k] * (1.0f + 0.3f * threads) * (1.0f + 0.2f * grit), 0.50f * from_there);
		value = mix_float(skin, olive[k] * (0.98f + 0.55f * crumbs) * (1.0f + 0.32f * grit) * (1.0f + 0.22f * mottle), 0.88f * old);
		value *= 1.0f - 0.48f * layer_edge;
		value *= 1.0f - 0.34f * pits;
		value *= 1.0f - 0.68f * tear;
		value *= 1.0f + 0.10f * tear_lip;
		value *= 1.0f - 0.60f * loose_shade;
		{
			// (the loose piece: streaked with the skin's own colors)
			float piece = mix_float(peel[k], skin * 1.12f, smooth_step(-0.10f, 0.20f, threads + 0.6f * tongues + 0.6f * mottle) * 0.85f);

			piece *= (1.0f + 0.50f * threads) * (1.0f + 0.25f * fine) * (1.0f + 0.10f * loose_low) * (1.0f + 0.16f * loose_rim) * (0.90f + 0.2f * loose_number);
			value = mix_float(value, piece, loose);
		}
		value *= 1.0f - 0.52f * around;
		value = mix_float(value, tan[k] * (0.84f + 0.24f * long_number) * (1.0f + 0.55f * threads) * (1.0f + 0.4f * grit) * (1.0f + 0.3f * mottle), lens * 0.86f);
		value = mix_float(value, deep[k] * 1.8f, 0.80f * slit);
		value = mix_float(value, deep[k] * (1.0f + 0.5f * grit), 0.88f * crack);
		point.color[k] = value;
	}
	height = 0.0008f * smear + 0.0005f * threads + 0.00015f * fine + 0.0008f * mottle + 0.0003f * grit;
	height += old * (0.0012f * crumbs + 0.0005f * floorf(3.5f * crumbs + 0.8f * mottle) + 0.0005f * grit) + 0.0010f * rough_by * broken - 0.0030f * crack;
	height += loose * (0.0018f + 0.0009f * loose_rim + 0.0006f * loose_low) - 0.0005f * loose_shade - 0.0010f * tear - 0.0005f * pits + 0.0004f * tear_lip;
	height += 0.0014f * lens - 0.0003f * around - 0.0015f * slit;
	point.height = height;
	point.roughness = clamp_unit(0.66f + 0.20f * old + 0.08f * loose + 0.10f * lens + 0.05f * mottle);
	return point;
}

// A plane tree's bark's plates in one of its layers: how they are laid out
// and where they are still on the trunk
typedef struct
{
	int across;                    // cells of them round the picture
	int down;                      // and up it
	float thick;                   // meters, their edges' height
	float cover;                   // about -0.5 (nearly all fallen) .. 0.5 (nearly all there)
	float scatter;                 // how much each goes its own way (else in patches, together)
	uint32_t seed;
	float round;                   // their corners rounder by this much of their half width (0: as a plane tree's)
} plane_layer_t;

// How old the bark is at a place, about -0.6 (bare, its plates fallen) ..
// 0.6 (scales thick on one another); in patches drawn out up the trunk
static float plane_age(float u, float v, float meters, uint32_t seed)
{
	return staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.2f), 3.0f), (int)fmaxf(roundf(meters / 0.42f), 2.0f), 3, seed + 900u);
}

// The topmost plate of a layer at (u, v) (layer below 0: none): a rounded
// oblong longer up the trunk, its outline torn, its lower end and one side
// the higher; shadow: how much those over it, near by, keep the light off
// (0..1)
static bark_strip_t plane_plate(float u, float v, float meters, const plane_layer_t *layer, uint32_t age_seed, float *shadow)
{
	int cell_x = (int)floorf(u * (float)layer->across);
	int cell_y = (int)floorf(v * (float)layer->down);
	float cell_wide = meters / (float)layer->across;
	float cell_high = meters / (float)layer->down;
	uint32_t seed = layer->seed;
	bark_strip_t near_ones[25];
	bark_strip_t top = { .inside = -1.0f, .layer = -1.0f };
	int count = 0;

	for (int n = 0; n < 25; n++)
	{
		int ix = cell_x + n % 5 - 2;
		int iy = cell_y + n / 5 - 2;
		int gx = wrap_index(ix, layer->across);
		int gy = wrap_index(iy, layer->down);
		int line = gy * layer->across + gx;
		float cx = ((float)ix + 0.5f + (hash_unit(gx, gy, seed) - 0.5f) * 0.8f) * cell_wide;
		float cy = ((float)iy + hash_unit(gx, 77, seed + 20u) + (hash_unit(gx, gy, seed + 1u) - 0.5f) * 0.5f) * cell_high;
		float wide = hash_unit(gx, gy, seed + 2u);
		float half_wide = cell_wide * (0.34f + 0.55f * wide * wide);
		float half_high = cell_high * (0.3f + 0.6f * hash_unit(gx, gy, seed + 3u));
		float px = u * meters - cx;
		float py = v * meters - cy;
		float x = px + py * (hash_unit(gx, gy, seed + 4u) - 0.5f) * 0.3f;
		float corner = half_wide * (0.05f + 0.4f * hash_unit(gx, gy, seed + 5u) * hash_unit(gx, gy, seed + 11u) + layer->round);
		float step = 0.62f * cell_wide;
		float left;
		float right;
		float up_down;
		float qx;
		float qy;
		bark_strip_t plate;

		if (fabsf(x) > half_wide * 1.7f + layer->thick || fabsf(py) > half_high * 1.5f + layer->thick)
		{
			continue;
		}
		left = half_wide * (1.0f + 0.34f * torn_line(py / step, line * 2, seed + 30u));
		right = half_wide * (1.0f + 0.34f * torn_line(py / step, line * 2 + 1, seed + 30u));
		up_down = half_high + 0.85f * half_wide * torn_line(1.6f * x / step, line * 2 + (py > 0.0f ? 1 : 0), seed + 40u);
		qx = fmaxf(-x - left, x - right) + corner;
		qy = fabsf(py) - up_down + corner;
		plate.inside = corner - sqrtf(fmaxf(qx, 0.0f) * fmaxf(qx, 0.0f) + fmaxf(qy, 0.0f) * fmaxf(qy, 0.0f)) - fminf(fmaxf(qx, qy), 0.0f);
		if (plate.inside < -1.3f * layer->thick)
		{
			continue;
		}
		if (plane_age(cx / meters, cy / meters, meters, age_seed) + layer->scatter * (hash_unit(gx, gy, seed + 6u) - 0.5f) + layer->cover < 0.0f)
		{
			continue;
		}
		plate.across = clamp_unit((x + left) / fmaxf(left + right, 0.001f)) * 2.0f - 1.0f;
		plate.along = clamp_unit(0.5f + 0.5f * py / half_high) * 2.0f - 1.0f;
		plate.layer = hash_unit(gx, gy, seed + 7u);
		plate.id = hash_unit(gx, gy, seed + 8u);
		{
			// (its lower end and one of its sides off the trunk, the rest
			// lying flat on it)
			float lift = clamp_unit(0.5f + 0.5f * plate.along);
			float side = clamp_unit(0.5f + 0.5f * plate.across * (hash_unit(gx, gy, seed + 10u) < 0.5f ? -1.0f : 1.0f));
			float loose = hash_unit(gx, gy, seed + 9u);

			lift = fmaxf(lift * lift, side * side * hash_unit(gx, gy, seed + 12u));
			plate.free = 0.12f + 0.88f * lift * (0.3f + 0.7f * loose);
			plate.height = layer->thick * (0.25f + 0.45f * plate.layer + 0.6f * lift * loose);
		}
		near_ones[count] = plate;
		count++;
		if (plate.inside > 0.0f && plate.layer > top.layer)
		{
			top = plate;
		}
	}
	*shadow = 0.0f;
	for (int n = 0; n < count; n++)
	{
		float over = (near_ones[n].height - (top.layer < 0.0f ? 0.0f : top.height)) * near_ones[n].free;

		if (near_ones[n].layer > top.layer && over > 0.0f && near_ones[n].inside <= 0.0f)
		{
			float share = clamp_unit(1.0f + near_ones[n].inside / (0.0006f + 1.1f * over));

			*shadow = fmaxf(*shadow, share * share * clamp_unit(over / (0.6f * layer->thick)));
		}
	}
	return top;
}

// How much lichen and moss there is on it (0..1; set before it is made)
static float plane_lichen = 0.25f;

// A plane tree's bark (Platanus x hispanica; after photographs of old ones
// in a park): in layers, coming off in plates. At the bottom the smooth
// young bark, a patchwork by how long ago each place was bared: orange
// yellow the freshest, cream, blue white, the oldest olive gray; engraved
// with the outlines of what fell, rust brown specks on it. On it thin
// sheets, mauve brown; on them, where none fell for years, small thick
// scales, gray, cracked, the oldest nearly black. All of it finely
// grained up the trunk, wavy
static bark_point_t plane_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.025f), 8.0f), 4, 0.6f, seed + 1u);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0025f), 16.0f), 2, 0.6f, seed + 2u);
	float bend = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.08f), 4.0f), 3, 0.55f, seed + 3u);
	float wash = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), (int)fmaxf(roundf(meters / 0.14f), 4.0f), 4, seed + 4u);
	float warp_u = u + 0.006f * bend / meters;
	float warp_v = v + 0.006f * mottle / meters;
	// (the grain: fine, wavy, up the trunk)
	float grain = staggered_noise(u + 0.0035f * mottle / meters, v, (int)fmaxf(roundf(meters / 0.0021f), 16.0f), (int)fmaxf(roundf(meters / 0.0055f), 16.0f), 2, seed + 5u);
	float age = plane_age(u, v, meters, seed);
	float height = 0.0f;
	float color[3];
	float shadow = 0.0f;
	float crust = 0.0f;                // how much of a scale is here, 0..1
	const plane_layer_t bared = { (int)fmaxf(roundf(meters / 0.065f), 5.0f), (int)fmaxf(roundf(meters / 0.13f), 4.0f), 0.0008f, 0.4f, 0.9f, seed + 100u, 0.0f };
	const plane_layer_t layers[4] =
	{
		// sheets, scales, chips, crusts
		{ (int)fmaxf(roundf(meters / 0.075f), 5.0f), (int)fmaxf(roundf(meters / 0.13f), 4.0f), 0.0015f, -0.03f, 0.55f, seed + 200u, 0.0f },
		{ (int)fmaxf(roundf(meters / 0.031f), 8.0f), (int)fmaxf(roundf(meters / 0.055f), 6.0f), 0.0036f, -0.05f, 0.5f, seed + 300u, 0.0f },
		{ (int)fmaxf(roundf(meters / 0.019f), 8.0f), (int)fmaxf(roundf(meters / 0.034f), 6.0f), 0.0024f, -0.03f, 0.75f, seed + 500u, 0.0f },
		{ (int)fmaxf(roundf(meters / 0.027f), 8.0f), (int)fmaxf(roundf(meters / 0.04f), 6.0f), 0.0040f, -0.25f, 0.42f, seed + 400u, 0.0f },
	};
	const float olive[3] = { 0.565f, 0.56f, 0.525f };
	const float blue[3] = { 0.725f, 0.73f, 0.71f };
	const float cream[3] = { 0.80f, 0.775f, 0.725f };
	const float white[3] = { 0.80f, 0.785f, 0.765f };
	const float orange[3] = { 0.79f, 0.655f, 0.49f };
	const float mauve[3] = { 0.61f, 0.555f, 0.525f };
	const float buff[3] = { 0.64f, 0.575f, 0.505f };
	const float gray[3] = { 0.52f, 0.50f, 0.48f };
	const float dark[3] = { 0.36f, 0.345f, 0.33f };
	const float rust[3] = { 0.43f, 0.27f, 0.20f };
	const float deep[3] = { 0.13f, 0.11f, 0.095f };

	// The young bark, and where plates fell off it
	{
		float under;
		bark_strip_t hole = plane_plate(warp_u, warp_v, meters, &bared, seed + 5000u, &under);
		float pick = hole.layer < 0.0f ? 0.0f : hash_unit((int)(hole.id * 9973.0f), 1, seed + 10u);
		const float *young = olive;
		// (the marks of old plates' outlines, here and there; more of them
		// on the paler)
		float lines = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.045f), 4.0f), 3, 0.5f, seed + 11u) * 4.0f;
		float ring = 1.0f - smooth_step(0.02f, 0.09f, fabsf(lines - roundf(lines)));
		float marked = smooth_step(0.05f, 0.25f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.1f), 4.0f), 3, 0.6f, seed + 12u));
		// (rust brown specks, round, some with a line round them)
		float spot = 0.0f;
		float rim = hole.layer < 0.0f ? 0.0f : 1.0f - smooth_step(0.0f, 0.0018f, hole.inside);
		float fresh = 0.0f;
		float spot_cells = fmaxf(roundf(meters / 0.04f), 6.0f);
		int spot_x = wrap_index((int)floorf(warp_u * spot_cells), (int)spot_cells);
		int spot_y = wrap_index((int)floorf(warp_v * spot_cells), (int)spot_cells);

		if (hash_unit(spot_x, spot_y, seed + 14u) < 0.4f)
		{
			float dx = (warp_u * spot_cells - floorf(warp_u * spot_cells) - 0.35f - 0.3f * hash_unit(spot_x, spot_y, seed + 15u)) * meters / spot_cells;
			float dy = (warp_v * spot_cells - floorf(warp_v * spot_cells) - 0.35f - 0.3f * hash_unit(spot_x, spot_y, seed + 16u)) * meters / spot_cells;
			float size = 0.0016f + 0.0034f * hash_unit(spot_x, spot_y, seed + 17u) * hash_unit(spot_x, spot_y, seed + 18u);
			float away = sqrtf(dx * dx + 0.45f * dy * dy) + 0.0014f * mottle;

			spot = 1.0f - smooth_step(size * 0.7f, size, away);
			spot = fmaxf(spot, 0.45f * (1.0f - smooth_step(0.0f, 0.0009f, fabsf(away - size * 2.1f))) * (hash_unit(spot_x, spot_y, seed + 19u) < 0.5f ? 1.0f : 0.0f));
		}
		if (pick > 0.93f)
		{
			young = orange;
			fresh = 1.0f;
		}
		else if (pick > 0.7f)
		{
			young = cream;
			fresh = 0.6f;
		}
		else if (pick > 0.52f)
		{
			young = white;
			fresh = 0.6f;
		}
		else if (pick > 0.12f)
		{
			young = blue;
			fresh = 0.3f;
		}
		marked *= 0.3f + 0.7f * smooth_step(0.0f, 0.4f, fresh) * (1.0f - smooth_step(0.7f, 1.0f, fresh));
		for (int k = 0; k < 3; k++)
		{
			color[k] = young[k] * (1.0f + 0.14f * grain) * (1.0f + 0.1f * grit) * (1.0f + 0.16f * mottle) * (1.0f + 0.12f * wash);
			// (the paler ones going gray, green, in streaks)
			color[k] = mix_float(color[k], olive[k] * (1.0f + 0.14f * grain), 0.5f * smooth_step(0.1f, 0.55f, wash) * (1.0f - 0.7f * fresh));
			color[k] = mix_float(color[k], rust[k], 0.45f * ring * marked + 0.7f * spot * (1.0f - 0.5f * fresh));
			color[k] *= 1.0f - 0.34f * rim;
		}
		height = -0.0009f * fresh + 0.0009f * wash + 0.00025f * grain - 0.0005f * ring * marked + 0.0006f * spot - 0.0004f * rim;
	}
	// The sheets on it, the scales on them, the oldest, darkest on those
	for (int n = 0; n < 4; n++)
	{
		const plane_layer_t *layer = &layers[n];
		float over;
		bark_strip_t plate = plane_plate(warp_u, warp_v, meters, layer, seed, &over);
		float own;
		float tone;
		float pale;
		float rim;
		float crack = 0.0f;

		if (plate.layer < 0.0f)
		{
			// (shade under those beside it)
			shadow = fmaxf(shadow, over * (n == 0 ? 0.6f : 1.0f));
			continue;
		}
		shadow = over * (n == 0 ? 0.55f : 1.0f);
		own = hash_unit((int)(plate.id * 7919.0f), n, seed + 20u);
		tone = 0.86f + 0.28f * hash_unit((int)(plate.id * 5407.0f), n, seed + 21u);
		rim = 1.0f - smooth_step(0.0f, n == 0 ? 0.0010f : 0.0013f, plate.inside);
		if (n > 0)
		{
			// (thin cracks up the scales, open here, closed there)
			float split = staggered_noise(warp_u, warp_v, (int)fmaxf(roundf(meters / 0.014f), 8.0f), (int)fmaxf(roundf(meters / 0.09f), 6.0f), 2, seed + 22u);

			crack = (1.0f - smooth_step(0.0f, 0.05f, fabsf(split))) * smooth_step(0.08f, 0.35f, mottle + 0.5f * (own - 0.5f));
		}
		pale = smooth_step(0.15f, 0.5f, 0.6f * (own - 0.4f) + 0.5f * wash);
		for (int k = 0; k < 3; k++)
		{
			float face = n == 0 ? mix_float(mauve[k], buff[k], pale) : n < 3 ? mix_float(gray[k], mix_float(mauve[k], buff[k], own * own), 0.15f + 0.75f * smooth_step(0.3f, 0.75f, own - 0.5f * age))
				: mix_float(dark[k], gray[k], 0.7f * own);

			face *= tone * (1.0f + 0.24f * grain) * (1.0f + 0.16f * grit) * (1.0f + (n == 0 ? 0.14f : 0.2f) * mottle) * (1.0f + 0.1f * wash);
			// (their edges, torn thin: paler above, on the thick ones their
			// brown insides)
			face = mix_float(face, n == 0 ? face * 1.12f : mix_float(face, rust[k], 0.4f), rim * 0.6f);
			color[k] = mix_float(face, deep[k], 0.82f * crack);
		}
		height += plate.height * smooth_step(0.0f, n == 0 ? 0.0007f : 0.0009f, plate.inside) + (n == 0 ? 0.0002f : 0.0004f) * mottle + 0.00022f * grain - 0.0010f * crack;
		crust = n == 0 ? 0.0f : 1.0f;
	}
	for (int k = 0; k < 3; k++)
	{
		point.color[k] = mix_float(color[k], deep[k], 0.85f * shadow);
	}
	{
		// Moss, dark green, in patches on the scales, thickest in their
		// cracks; lichen: small pale rosettes, scattered
		const float moss[3] = { 0.31f, 0.33f, 0.19f };
		const float pale_green[3] = { 0.62f, 0.68f, 0.56f };
		float tufts = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.007f), 16.0f), 3, 0.65f, seed + 30u);
		float where = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.35f), 2.0f), 4, 0.6f, seed + 31u);
		float grown = smooth_step(0.0f, 0.3f, where + 0.3f * age + 0.35f * tufts + 0.25f * shadow - 0.62f + 0.8f * plane_lichen) * (0.25f + 0.75f * crust) * smooth_step(0.0f, 0.1f, plane_lichen);
		int dot_x;
		int dot_y;
		float dot_edge = tall_cells(warp_u, warp_v, (int)fmaxf(roundf(meters / 0.011f), 16.0f), (int)fmaxf(roundf(meters / 0.011f), 16.0f), 0.95f, meters, seed + 32u, &dot_x, &dot_y);
		float dots = crust * smooth_step(0.0012f, 0.0022f, dot_edge + 0.0012f * tufts)
			* (hash_unit(dot_x, dot_y, seed + 33u) < 0.5f * smooth_step(-0.05f, 0.35f, where - 0.35f + 0.8f * plane_lichen) ? 1.0f : 0.0f);

		for (int k = 0; k < 3; k++)
		{
			point.color[k] = mix_float(point.color[k], moss[k] * (1.0f + 0.6f * tufts), 0.65f * grown);
			point.color[k] = mix_float(point.color[k], pale_green[k] * (0.95f + 0.4f * tufts), 0.8f * dots);
		}
		height += 0.0008f * grown * (0.5f + tufts) + 0.0008f * dots;
	}
	point.height = height;
	point.roughness = clamp_unit(0.78f + 0.12f * crust + 0.05f * shadow + 0.02f * mottle);
	return point;
}

static bool make_bark_plane(const texture_settings_t *settings, field_t *field)
{
	plane_lichen = settings->moss >= 0.0f ? clamp_unit(settings->moss) : 0.25f;
	return make_bark_sampled(settings, field, plane_bark_sample, 0.005f, 0.4f);
}

// A Norway spruce's bark (Picea abies): thin scales, rounded, a few
// centimeters across, many deep, lying over one another, their rims come
// off and curling, gray brown, grayer outside; where some fell the red
// brown under them; fine grained, dry; now and then a crust of pale lichen
static bark_point_t spruce_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.0026f), 16.0f), 2, 0.6f, seed + 1u);
	float crumbs = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.008f), 16.0f), 3, 0.62f, seed + 2u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), 4, 0.6f, seed + 3u);
	float bend = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.09f), 4.0f), 3, 0.55f, seed + 4u);
	float patch = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.14f), 3.0f), (int)fmaxf(roundf(meters / 0.4f), 2.0f), 3, seed + 5u);
	// (the trunk's own low ridges)
	float ridge = staggered_noise(u + 0.02f * bend / meters, v, (int)fmaxf(roundf(meters / 0.055f), 4.0f), (int)fmaxf(roundf(meters / 0.3f), 2.0f), 2, seed + 6u);
	float warp_u = u + (0.006f * bend + 0.0018f * crumbs) / meters;
	float warp_v = v + (0.006f * mottle + 0.0018f * crumbs) / meters;
	float height = 0.0f;
	float color[3];
	float shadow = 0.0f;
	const plane_layer_t layers[4] =
	{
		{ (int)fmaxf(roundf(meters / 0.036f), 8.0f), (int)fmaxf(roundf(meters / 0.046f), 8.0f), 0.0020f, 0.62f, 0.5f, seed + 200u, 0.45f },
		{ (int)fmaxf(roundf(meters / 0.027f), 8.0f), (int)fmaxf(roundf(meters / 0.034f), 8.0f), 0.0024f, 0.32f, 0.6f, seed + 300u, 0.5f },
		{ (int)fmaxf(roundf(meters / 0.031f), 8.0f), (int)fmaxf(roundf(meters / 0.038f), 8.0f), 0.0026f, 0.05f, 0.7f, seed + 400u, 0.45f },
		{ (int)fmaxf(roundf(meters / 0.016f), 8.0f), (int)fmaxf(roundf(meters / 0.021f), 8.0f), 0.0017f, -0.06f, 0.9f, seed + 500u, 0.4f },
	};
	const float under[3] = { 0.375f, 0.28f, 0.225f };
	const float red_brown[3] = { 0.465f, 0.355f, 0.29f };
	const float brown[3] = { 0.47f, 0.40f, 0.345f };
	const float gray[3] = { 0.535f, 0.495f, 0.455f };
	const float pale[3] = { 0.60f, 0.55f, 0.50f };
	const float deep[3] = { 0.15f, 0.115f, 0.09f };
	const float lichen_color[3] = { 0.56f, 0.575f, 0.50f };

	for (int k = 0; k < 3; k++)
	{
		color[k] = under[k] * (1.0f + 0.25f * crumbs) * (1.0f + 0.15f * grit);
	}
	for (int n = 0; n < 4; n++)
	{
		float over;
		bark_strip_t scale = plane_plate(warp_u, warp_v, meters, &layers[n], seed, &over);
		float own;
		float tone;
		float weathered;
		float rim;

		if (scale.layer < 0.0f)
		{
			shadow = fmaxf(shadow, over);
			continue;
		}
		shadow = over;
		own = hash_unit((int)(scale.id * 7919.0f), n, seed + 20u);
		tone = 0.88f + 0.24f * hash_unit((int)(scale.id * 5407.0f), n, seed + 21u);
		rim = 1.0f - smooth_step(0.0f, 0.0022f, scale.inside);
		// (the outer ones longer in the weather: grayer)
		weathered = clamp_unit(0.16f + 0.2f * (float)n + 0.9f * (own - 0.5f) + 0.5f * patch + 0.35f * mottle);
		for (int k = 0; k < 3; k++)
		{
			float face = weathered < 0.5f ? mix_float(red_brown[k], brown[k], 2.0f * weathered) : mix_float(brown[k], gray[k], 2.0f * weathered - 1.0f);

			face *= tone * (1.0f + 0.2f * mottle) * (1.0f + 0.16f * crumbs) * (1.0f + 0.16f * grit);
			// (its rim thin, paler where it stands off)
			color[k] = mix_float(face, pale[k] * tone, 0.4f * rim * scale.free);
		}
		height += scale.height * smooth_step(0.0f, 0.0012f, scale.inside) + 0.0004f * crumbs;
	}
	{
		float where = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.12f), 3.0f), 4, 0.62f, seed + 30u);
		float crust = smooth_step(0.38f, 0.52f, where + 0.35f * crumbs + 0.2f * grit - 0.3f * shadow);

		for (int k = 0; k < 3; k++)
		{
			point.color[k] = mix_float(color[k], lichen_color[k] * (1.0f + 0.25f * crumbs), 0.5f * crust);
			point.color[k] = mix_float(point.color[k], deep[k], 0.8f * shadow) * (1.0f + 0.1f * ridge);
		}
		height += 0.0004f * crust;
	}
	point.height = height + 0.0035f * ridge + 0.0002f * grit;
	point.roughness = clamp_unit(0.88f + 0.04f * shadow + 0.02f * mottle);
	return point;
}

// ---------------------------------------------------------------------------
// A log peeled in haste (1.5 m), lying across the picture (a house's log
// has the picture's across along it): the drawknife's long flat strokes over
// the wood, weathered; the brown bast left between them; spruce bark still
// on it in long torn strips

static bark_point_t log_bark_sample(float meters, uint32_t seed, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t bark = { 0.0f, { 0.0f, 0.0f, 0.0f }, 0.0f };
	bark_point_t point;
	float torn = tiling_fractal(u, v, 34, 5, 0.62f, seed + 1u);
	float ragged = stretched_noise(u, v, 16, 38, 3, seed + 2u);
	float left = stretched_noise(u, v, 2, 9, 2, seed + 3u) + 0.45f * stretched_noise(u, v, 4, 21, 2, seed + 4u) + 0.12f * ragged + 0.10f * torn + 0.055f * tiling_cells(u + 0.004f * torn, v, 62, 0.95f, seed + 5u).nearest + 0.02f;
	float bark_there = smooth_step(0.0f, 0.014f, left);
	// The wood: its fibers, the knife's strokes (each a long shallow flat,
	// its edges a hair's step), gray here, still yellowish there
	float sway = 0.004f * stretched_noise(u, v, 3, 7, 3, seed + 10u);
	float bent = v + sway;
	float fibers = staggered_noise(u, bent, 6, 110, 3, seed + 11u);
	float threads = staggered_noise(u, bent, 26, 330, 3, seed + 12u);
	float bands = stretched_noise(u, bent, 2, 26, 3, seed + 13u);
	float weather = tiling_fractal(u, v, 4, 4, 0.55f, seed + 14u);
	float grit = tiling_fractal(u, v, 330, 2, 0.8f, seed + 15u);
	float strokes = bent * 23.0f + 0.9f * stretched_noise(u, v, 3, 6, 3, seed + 16u);
	int stroke = wrap_index((int)floorf(strokes), 23);
	float stroke_across = strokes - floorf(strokes);
	// (each stroke lighter here and deeper there along itself)
	float run = u + hash_unit(stroke, 1, seed + 17u);
	float stroke_tone = 0.6f * (hash_unit(stroke, 2, seed + 18u) - 0.5f) + 0.7f * tiling_noise(run - floorf(run), ((float)stroke + 0.5f) / 23.0f, 5, 0, seed + 19u);
	float stroke_edge = expf(-stroke_across / 0.035f) * smooth_step(-0.15f, 0.35f, stretched_noise(u, v, 7, 11, 2, seed + 21u));
	float bowl = (stroke_across - 0.5f) * (stroke_across - 0.5f) * 4.0f;
	// The bast: brown, fibrous, a rim round the bark and long wisps
	// where the knife went shallow
	float bast = clamp_unit(smooth_step(-0.13f, 0.0f, left + 0.30f * fibers + 0.22f * ragged)
		+ 0.75f * smooth_step(0.18f, 0.40f, staggered_noise(u, bent, 4, 30, 3, seed + 20u) + 0.35f * stroke_tone + 0.25f * threads));
	// Drying splits, straight along the fibers, one in some of the rows
	float split_at = bent * 13.0f + 0.10f * stretched_noise(u, v, 9, 13, 3, seed + 25u);
	int split_row = wrap_index((int)floorf(split_at), 13);
	float split_run = u - hash_unit(split_row, 3, seed + 26u);
	float split_length = 0.10f + 0.22f * hash_unit(split_row, 4, seed + 26u);
	float split_along = fabsf(split_run - floorf(split_run) - 0.5f) / split_length;
	float split_wide = 0.0016f * powf(fmaxf(1.0f - split_along * split_along, 0.0f), 0.8f) * (0.6f + 0.6f * hash_unit(split_row, 5, seed + 26u));
	float split = hash_unit(split_row, 6, seed + 26u) < 0.6f && split_wide > 0.0002f
		? 1.0f - smooth_step(0.4f, 1.0f, fabsf(split_at - floorf(split_at) - 0.5f) / 13.0f * meters / split_wide) : 0.0f;
	float value = 1.0f + 0.20f * fibers + 0.42f * threads + 0.12f * bands + 0.12f * weather + 0.13f * stroke_tone + 0.22f * grit - 0.20f * stroke_edge;
	float wood_height = 0.0004f * fibers + 0.0002f * threads + 0.0011f * bowl + 0.0006f * bast - 0.0028f * split;
	float shade = expf(fminf(left, 0.0f) / 0.012f);

	// (the spruce's own bark, its trunk laid down)
	if (bark_there > 0.0f)
	{
		bark = spruce_bark_sample(meters, seed + 7000u, y, x);
	}
	for (int k = 0; k < 3; k++)
	{
		static const float fresh[3] = { 0.640f, 0.540f, 0.425f };
		static const float gray[3] = { 0.550f, 0.490f, 0.420f };
		static const float bast_color[3] = { 0.440f, 0.325f, 0.235f };
		float wood = mix_float(gray[k], fresh[k], smooth_step(-0.35f, 0.45f, 0.8f * weather + 0.5f * bands + 0.5f * stroke_tone)) * fmaxf(value, 0.4f);

		wood = mix_float(wood, bast_color[k] * (1.0f + 0.45f * threads + 0.35f * fibers + 0.25f * torn), 0.70f * bast);
		wood *= 1.0f - 0.62f * split;
		// (the bark's own shade at its foot)
		wood *= 1.0f - 0.12f * shade;
		// (its broken rim: the bark's inside, redder)
		point.color[k] = mix_float(wood, bark.color[k] * mix_float(0.92f, 1.0f, smooth_step(0.0f, 0.05f, left)), bark_there);
	}
	point.height = wood_height * (1.0f - bark_there) + bark_there * (0.0050f + bark.height + 0.0035f * smooth_step(0.0f, 0.12f, left));
	point.roughness = mix_float(clamp_unit(0.74f + 0.10f * bast + 0.10f * threads + 0.10f * split), bark.roughness, bark_there);
	return point;
}

static bool make_log_bark(const texture_settings_t *settings, field_t *field)
{
	if (!make_bark_sampled(settings, field, log_bark_sample, 0.004f, 0.25f))
	{
		return false;
	}
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// A roof of lauze (3.5 m): slabs of schist split by hand, in rows down the
// slope, each row lying over the heads of the next; no two alike: their
// lower edges broken, corners gone, leaning; their faces stepped where a
// layer came off, creased, the broken edge showing the layers; blue gray,
// gray, brown gray, a rusty one now and then. After a photograph

// Noise of a slab's own (it need not repeat): octaves over a lattice
static float slab_fractal(float x, float y, int octaves, float gain, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 1.0f;
	float total = 0.0f;

	for (int o = 0; o < octaves; o++)
	{
		float scale = (float)(1 << o);

		sum += amplitude * cell_noise(x * scale + 512.0f + 0.37f * (float)o, y * scale + 512.0f + 0.61f * (float)o, 65536, seed + (uint32_t)o * 31u);
		total += amplitude;
		amplitude *= gain;
	}
	return sum / total;
}

static bark_point_t lauze_sample(float meters, uint32_t seed, float x, float y)
{
	int rows = (int)fmaxf(roundf(meters / 0.27f), 3.0f);
	float row_height = meters / (float)rows;
	int first = (int)floorf(y / row_height) - 1;
	float shadow = 0.0f;
	bark_point_t point = { -0.02f, { 0.06f, 0.06f, 0.065f }, 0.95f };

	for (int row = first; row < first + 4; row++)
	{
		int wrapped_row = wrap_index(row, rows);
		int count = (int)fmaxf(roundf(meters / 0.74f), 2.0f) + (hash_unit(wrapped_row, 1, seed) < 0.4f ? -1 : 0);
		float width = meters / (float)count;
		float offset = hash_unit(wrapped_row, 2, seed);
		int guess = (int)floorf(x / width - offset);

		for (int number = guess - 1; number <= guess + 1; number++)
		{
			int slab = wrap_index(number, count);
			int next = wrap_index(number + 1, count);
			uint32_t own = hash_u32(seed + 4001u * (uint32_t)wrapped_row + 97u * (uint32_t)slab + 1u);
			float left = ((float)number + offset + 0.52f * (hash_unit(slab, wrapped_row, seed + 3u) - 0.5f)) * width;
			float right = ((float)(number + 1) + offset + 0.52f * (hash_unit(next, wrapped_row, seed + 3u) - 0.5f)) * width;
			// (the side two slabs share leans one way for both)
			float left_lean = 0.9f * (hash_unit(slab, wrapped_row, seed + 4u) - 0.5f);
			float right_lean = 0.9f * (hash_unit(next, wrapped_row, seed + 4u) - 0.5f);
			float level = (float)(row + 1) * row_height;
			float local_x = x - left;
			float local_y = y - level;
			float ragged = 0.034f * slab_fractal(local_x * 7.0f, local_y * 7.0f, 5, 0.60f, own + 1u);
			float gap = -0.001f + 0.008f * powf(hash_unit(1, 0, own), 2.0f);
			float from_left = x - (left + left_lean * local_y) - gap + ragged;
			float from_right = (right + right_lean * local_y) - x - gap + ragged;
			float length = right - left;
			float left_cut = 0.05f + 0.20f * hash_unit(2, 0, own);
			float right_cut = 0.05f + 0.20f * hash_unit(3, 0, own);
			float cut = 0.0f;
			float bottom;
			float in_bottom;
			float in_side;
			float in;

			if (from_left < left_cut)
			{
				cut += (0.008f + 0.085f * powf(hash_unit(4, 0, own), 2.5f)) * powf(1.0f - fmaxf(from_left, 0.0f) / left_cut, 1.3f);
			}
			if (from_right < right_cut)
			{
				cut += (0.008f + 0.085f * powf(hash_unit(5, 0, own), 2.5f)) * powf(1.0f - fmaxf(from_right, 0.0f) / right_cut, 1.3f);
			}
			bottom = level + 0.035f * (hash_unit(6, 0, own) - 0.3f) + 0.05f * (hash_unit(7, 0, own) - 0.5f) * (local_x / length - 0.5f) - cut
				+ 0.030f * slab_fractal(local_x * 3.4f, 0.5f, 3, 0.55f, own + 2u) + 0.012f * slab_fractal(local_x * 20.0f, local_y * 5.0f, 4, 0.65f, own + 3u);
			in_bottom = bottom - y;
			in_side = fminf(from_left, from_right);
			in = fminf(in_bottom, in_side);
			if (in <= 0.0f)
			{
				// (its shadow on what lies under it: right below its edge,
				// and in the slit beside it)
				if (in_bottom <= 0.0f && in_side > -0.012f)
				{
					shadow = fmaxf(shadow, 0.34f * expf(in_bottom / 0.012f) + 0.50f * expf(in_bottom / 0.042f));
				}
				else if (in_bottom > 0.0f && in_side > -0.05f)
				{
					shadow = fmaxf(shadow, 0.42f * expf(in_side / 0.010f));
				}
				continue;
			}
			{
				// The slab's face, on its own axes: the schist's grain at a
				// slant across it
				float angle = -0.40f + 0.62f * hash_unit(8, 0, own);
				float along = local_x * cosf(angle) + local_y * sinf(angle);
				float over = -local_x * sinf(angle) + local_y * cosf(angle);
				float bend = 0.03f * slab_fractal(along * 4.0f, over * 4.0f, 3, 0.55f, own + 10u);
				float swell = slab_fractal(along * 2.6f, (over + bend) * 8.0f, 3, 0.5f, own + 11u);
				// (layers broken off: levels, a step at each)
				float layers = 2.3f * slab_fractal(along * 1.5f, (over + 0.6f * bend) * 8.0f, 2, 0.35f, own + 12u) + 0.15f * slab_fractal(local_x * 26.0f, local_y * 26.0f, 3, 0.6f, own + 22u) + 0.5f;
				float step_level = floorf(layers);
				float into = layers - step_level;
				float step_edge = smooth_step(0.0f, 0.07f, into);
				float crease_noise = fabsf(slab_fractal(along * 1.8f, (over + 0.7f * bend) * 17.0f, 2, 0.40f, own + 13u) + 0.05f * slab_fractal(local_x * 40.0f, local_y * 40.0f, 3, 0.6f, own + 23u));
				float crease = (1.0f - smooth_step(0.004f, 0.050f, crease_noise)) * smooth_step(0.05f, 0.42f, slab_fractal(along * 5.0f, over * 9.0f, 2, 0.5f, own + 14u));
				float ribs = slab_fractal(along * 16.0f, (over + bend) * 75.0f, 3, 0.62f, own + 15u);
				float rough = slab_fractal(local_x * 52.0f + 6.0f * bend, local_y * 80.0f, 5, 0.86f, own + 16u);
				// (chipped all over in small flakes, a lit and a dark side to each)
				float flakes = slab_fractal(along * 26.0f, (over + bend) * 58.0f, 4, 0.66f, own + 24u);
				float flakes_over = slab_fractal(along * 26.0f - 0.10f, (over + bend) * 58.0f - 0.22f, 4, 0.66f, own + 24u);
				float chips = fminf(fmaxf((flakes - flakes_over) * 3.2f, -1.0f), 1.0f);
				// (a step shows in stretches only, then runs out in the face)
				float step_shown = smooth_step(-0.05f, 0.32f, slab_fractal(along * 5.5f, over * 7.0f, 3, 0.55f, own + 25u));
				float vein_noise = slab_fractal(along * 34.0f, (over + bend) * 90.0f, 3, 0.70f, own + 17u) + 0.35f * ribs;
				float vein = smooth_step(0.20f, 0.52f, vein_noise) * smooth_step(-0.20f, 0.35f, slab_fractal(local_x * 7.0f, local_y * 7.0f, 3, 0.5f, own + 18u));
				float clouds = slab_fractal(local_x * 4.5f, local_y * 6.0f, 4, 0.58f, own + 19u);
				// The broken lower edge: a band of layers one on another,
				// here a finger high, there hardly any
				float band = 0.010f + 0.040f * smooth_step(-0.15f, 0.40f, slab_fractal(local_x * 5.0f, 3.5f, 3, 0.55f, own + 20u)) * (0.25f + 0.75f * hash_unit(9, 0, own));
				float edge_share = 1.0f - smooth_step(0.0f, band, in_bottom + 0.006f * rough);
				float leaves = slab_fractal(local_x * 7.0f, (in_bottom + 0.4f * bend) * 115.0f, 3, 0.65f, own + 21u);
				float side_worn = expf(-in / 0.006f);
				float pick = hash_unit(10, 0, own);
				float mixed = hash_unit(11, 0, own);
				float tone = 0.86f + 0.26f * hash_unit(12, 0, own);
				float rust = smooth_step(0.10f, 0.55f, clouds + 0.25f * rough + 1.1f * (hash_unit(13, 0, own) - 0.86f));
				float value = tone * (1.0f + 0.30f * swell + 0.24f * ribs + 0.50f * rough + 0.24f * chips + 0.22f * clouds);

				// (its lower part, lifted, in the light)
				value *= 1.0f + 0.12f * (1.0f - 2.0f * fminf(in_bottom / row_height, 1.0f));
				value *= 1.0f - 0.34f * crease;
				value *= 1.0f + step_shown * (0.22f * step_edge * (1.0f - smooth_step(0.07f, 0.22f, into)) - 0.34f * (1.0f - step_edge));
				value *= 1.0f + edge_share * (0.06f + 0.70f * leaves);
				value *= 1.0f + 0.14f * side_worn;
				for (int k = 0; k < 3; k++)
				{
					static const float blue[3] = { 0.428f, 0.442f, 0.462f };
					static const float plain[3] = { 0.452f, 0.450f, 0.448f };
					static const float brown[3] = { 0.490f, 0.460f, 0.428f };
					static const float dark[3] = { 0.352f, 0.350f, 0.360f };
					static const float pale[3] = { 0.640f, 0.625f, 0.600f };
					static const float rusty[3] = { 0.530f, 0.410f, 0.325f };
					float color = pick < 0.36f ? mix_float(blue[k], plain[k], mixed) : (pick < 0.62f ? mix_float(plain[k], brown[k], mixed)
						: (pick < 0.84f ? mix_float(plain[k], dark[k], mixed) : brown[k]));

					color = mix_float(color, brown[k], 0.45f * smooth_step(0.0f, 0.5f, -clouds) * mixed);
					color = mix_float(color, rusty[k], 0.40f * rust) * fmaxf(value, 0.3f);
					color = mix_float(color, pale[k], 0.40f * vein);
					point.color[k] = color * (1.0f - shadow);
				}
				// (it lies on the one below, so it rises toward its edge)
				point.height = 0.030f * (1.0f - fminf(in_bottom / row_height, 1.5f)) + 0.012f * hash_unit(14, 0, own) + 0.0085f * swell
					+ 0.0030f * (step_level + step_edge) * (0.4f + 0.6f * step_shown) + 0.0010f * flakes + 0.0016f * ribs + 0.0017f * rough - 0.0028f * crease - 0.010f * edge_share * (1.0f - fminf(in_bottom / band, 1.0f))
					+ 0.0022f * edge_share * leaves - 0.004f * side_worn;
				point.roughness = clamp_unit(0.80f + 0.06f * rough + 0.06f * crease - 0.04f * vein);
				return point;
			}
		}
	}
	return point;
}

static bool make_lauze(const texture_settings_t *settings, field_t *field)
{
	texture_settings_t softer = *settings;

	softer.baked_light *= 0.45f;
	if (!make_bark_sampled(&softer, field, lauze_sample, 0.008f, 0.15f))
	{
		return false;
	}
	match_average(field, settings->color);
	return true;
}

// Wood gone to brown rot: the fibers up the picture, split along them into
// long strips; the strips broken across into small blocks, the rot's cubes
// (each its own brown, a little tilted, their edges dried paler, rounded),
// deep dark cracks between; white threads of fungus in a few cracks; moss
// over the damp patches
static bark_point_t rotten_wood_sample(float meters, uint32_t seed, float moss_amount, float x, float y)
{
	float u = x / meters;
	float v = y / meters;
	bark_point_t point;
	int across = (int)fmaxf(roundf(meters / 0.02f), 4.0f);
	int down = (int)fmaxf(roundf(meters / 0.045f), 4.0f);
	float warp_u = u + 0.5f / (float)across * tiling_fractal(u, v, across / 3 > 2 ? across / 3 : 2, 3, 0.55f, seed + 1u);
	float warp_v = v + 0.35f / (float)down * tiling_fractal(u, v, across / 2 > 2 ? across / 2 : 2, 3, 0.55f, seed + 2u);
	int block_x;
	int block_y;
	float block_edge = long_cells(warp_u, warp_v, across, down, 0.7f, seed + 3u, &block_x, &block_y) * meters;
	float block_id = hash_unit(block_x, block_y, seed + 4u);
	float block_tilt = hash_unit(block_x, block_y, seed + 5u) - 0.5f;
	float fibers = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.0025f), 16.0f), (int)fmaxf(roundf(meters / 0.03f), 16.0f), 3, seed + 6u);
	float grit = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.003f), 16.0f), 2, 0.6f, seed + 7u);
	float mottle = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.03f), 8.0f), 4, 0.62f, seed + 8u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 4.0f), 4, 0.6f, seed + 9u);
	// (the cracks: wider here, narrower there; the long splits up it deeper)
	float crack_half = 0.0006f + 0.0009f * smooth_step(-0.3f, 0.5f, tiling_fractal(u, v, across / 2 > 2 ? across / 2 : 2, 3, 0.5f, seed + 10u));
	float in_crack = 1.0f - smooth_step(crack_half * 0.5f, crack_half * 1.6f, block_edge);
	float split = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.05f), 4.0f), (int)fmaxf(roundf(meters / 0.25f), 2.0f), 2, seed + 11u);
	float long_split = 1.0f - smooth_step(0.0f, 0.045f, fabsf(split));
	float dried = smooth_step(crack_half * 1.2f, crack_half * 4.0f, block_edge) * (1.0f - smooth_step(crack_half * 4.0f, crack_half * 9.0f, block_edge));
	float damp = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.2f), 2.0f), 4, 0.55f, seed + 12u);
	float moss = smooth_step(0.45f, 0.65f, damp * 0.9f + 0.2f * mottle - 0.6f * (1.0f - moss_amount));
	float moss_tufts = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.004f), 16.0f), 3, 0.6f, seed + 13u);
	float thread = smooth_step(0.8f, 0.9f, hash_unit(block_x, block_y, seed + 14u)) * in_crack
		* smooth_step(0.2f, 0.5f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.006f), 16.0f), 2, 0.6f, seed + 15u));
	const float rot[3] = { 0.42f, 0.25f, 0.14f };
	const float rot_dark[3] = { 0.28f, 0.16f, 0.09f };
	const float dry[3] = { 0.58f, 0.42f, 0.27f };
	const float deep[3] = { 0.08f, 0.05f, 0.03f };
	const float white[3] = { 0.80f, 0.77f, 0.70f };
	const float moss_color[3] = { 0.19f, 0.25f, 0.09f };
	const float moss_light[3] = { 0.30f, 0.37f, 0.13f };

	for (int k = 0; k < 3; k++)
	{
		float color = mix_float(rot_dark[k], rot[k], 0.35f + 0.65f * block_id) * (0.72f + 0.5f * fibers) * (1.0f + 0.15f * mottle) * (1.0f + 0.12f * blotch);

		color *= 1.0f + 0.1f * grit;
		color = mix_float(color, dry[k] * (0.9f + 0.2f * fibers), dried * 0.25f);
		color = mix_float(color, deep[k], fmaxf(in_crack, long_split * 0.8f) * 0.85f);
		color = mix_float(color, white[k], thread * 0.8f);
		color = mix_float(color, mix_float(moss_color[k], moss_light[k], smooth_step(-0.2f, 0.6f, moss_tufts)), moss * 0.8f);
		point.color[k] = color;
	}
	// Height: each block raised, rounded at its edges, a little tilted; the
	// cracks and splits deep; the fibers' ridges
	point.height = (1.0f - in_crack) * (0.003f * smooth_step(0.0f, crack_half * 6.0f, block_edge) + 0.0012f * block_tilt * (2.0f * (v * (float)down
		- floorf(v * (float)down)) - 1.0f) + 0.0008f * block_id) - 0.003f * in_crack - 0.002f * long_split + 0.0007f * fibers + 0.0002f * grit
		+ moss * 0.0012f * (0.5f + 0.5f * moss_tufts);
	point.roughness = clamp_unit(0.9f - 0.05f * dried + 0.05f * in_crack);
	return point;
}

static bool make_rotten_wood(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float moss_amount = settings->moss >= 0.0f ? fminf(settings->moss, 1.0f) : 0.3f;

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				bark_point_t point = rotten_wood_sample(field->meters, settings->seed, moss_amount, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters);

				height_sum += point.height;
				roughness_sum += point.roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += point.color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	shade_hollows(field, (int)fminf(fmaxf(0.003f / pixel_meters, 2.0f), 8.0f), 0.003f, 0.2f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, (int)fminf(fmaxf(0.006f / pixel_meters, 3.0f), 16.0f), 0.5f);
	return true;
}

// ---------------------------------------------------------------------------
// Board and batten: a wall of wide boards down the picture, a narrow
// batten nailed over one joint in two or three (round headed nails), the
// others left open: a dark gap between two waney edges. The boards hewn,
// not sawn: the adze left a row of shallow scoops down each one, a low
// edge between two scoops running across the board (crooked), the light
// on the edge's lip. Old dark wood (the timber's, turned): knots, checks.

#define BATTEN_COLUMNS 32

typedef struct
{
	float joint;                       // where its left joint (and the batten over it) is (meters)
	float batten_half;                 // half the batten's width (meters)
	uint32_t seed;
	bool bare;                         // no batten over its joint: batten_half is half the gap's width
	float tilt;                        // how far the adze's edges run downhill across the board (scoops)
	int knot;                          // which of the wood's knots it shows (-1: none on purpose)
	float knot_x;                      // and where (meters)
	float knot_y;
	float gray;                        // how weathered the board is, against its neighbors (-1..1)
	int scoops;                        // how many of the adze's scoops down the picture
	float board_shift[2];              // which wood the board is (where in the timber's face)
	float batten_shift[2];
	float board_tone;
	float batten_tone;
} batten_column_t;

typedef struct
{
	float meters;
	uint32_t seed;
	int count;
	batten_column_t columns[BATTEN_COLUMNS];
	timber_face_t wood;
	timber_face_t batten_wood;         // the battens': the same wood without knots (a strip that thin is riven from clear wood)
} batten_wall_t;

static void batten_lay(batten_wall_t *wall, const texture_settings_t *settings, float meters)
{
	float width = settings->board_meters > 0.0f ? settings->board_meters : 0.24f;

	wall->meters = meters;
	wall->seed = settings->seed;
	wall->count = (int)fminf(fmaxf(roundf(meters / width), 1.0f), (float)BATTEN_COLUMNS);
	timber_lay(&wall->wood, settings, meters, 1.6f, 42.0f, 0.6f, 0.6f, 0.12f, 0.0f);
	wall->wood.worm_holes = 0.03f;
	wall->wood.knot_strength = 0.3f;
	wall->wood.knot_swirl = 1.8f;
	for (int k = 0; k < wall->wood.check_count; k++)
	{
		wall->wood.checks[k].width = fminf(wall->wood.checks[k].width * 0.35f, 0.0011f);
		// (many, of every length up to a forearm's, none the board's
		// length; most of them hair thin)
		wall->wood.checks[k].half_length = fminf(wall->wood.checks[k].half_length * 0.75f, 0.17f);
		wall->wood.checks[k].width *= 0.5f + 0.9f * hash_unit(k, 60, settings->seed + 9u);
		wall->wood.checks[k].bend *= 0.10f;
		wall->wood.checks[k].sway *= 0.2f;
	}
	for (int k = 0; k < wall->wood.knot_count; k++)
	{
		wall->wood.knots[k].radius = 0.017f + 0.007f * hash_unit(k, 61, settings->seed + 9u);
	}
	wall->batten_wood = wall->wood;
	wall->batten_wood.knot_count = 0;
	for (int c = 0; c < wall->count; c++)
	{
		batten_column_t *column = &wall->columns[c];
		uint32_t seed = hash_u32(settings->seed * 5231u + (uint32_t)c * 9173u + 3u);

		column->seed = seed;
		column->joint = ((float)c + 0.5f + (hash_unit(0, 0, seed) - 0.5f) * 0.3f) / (float)wall->count * meters;
		column->bare = c % 3 != 1 && wall->count > 2;
		column->batten_half = column->bare ? 0.0016f + 0.0016f * hash_unit(1, 0, seed) : 0.030f + 0.008f * hash_unit(1, 0, seed);
		column->tilt = (hash_unit(10, 0, seed) - 0.5f) * 1.1f;
		column->gray = 2.0f * hash_unit(11, 0, seed) - 1.0f;
		column->scoops = (int)fmaxf(roundf(meters / (0.065f + 0.05f * hash_unit(2, 0, seed))), 2.0f);
		column->board_shift[0] = hash_unit(3, 0, seed) * meters;
		column->board_shift[1] = hash_unit(4, 0, seed) * meters;
		column->batten_shift[0] = hash_unit(5, 0, seed) * meters;
		column->batten_shift[1] = hash_unit(6, 0, seed) * meters;
		column->board_tone = 0.88f + 0.22f * hash_unit(7, 0, seed);
		column->batten_tone = 1.08f + 0.18f * hash_unit(8, 0, seed);
	}
	// (most boards cut where one of the wood's knots comes inside them,
	// not under a batten or across a joint)
	for (int c = 0; c < wall->count; c++)
	{
		batten_column_t *column = &wall->columns[c];
		float width_here = wall->columns[(c + 1) % wall->count].joint + (c + 1 == wall->count ? meters : 0.0f) - column->joint;

		column->knot = -1;
		if (wall->wood.knot_count > 0 && hash_unit(12, 0, column->seed) < 0.7f)
		{
			const timber_knot_t *knot = &wall->wood.knots[c % wall->wood.knot_count];

			column->knot = c % wall->wood.knot_count;
			column->knot_x = column->joint + width_here * (0.38f + 0.24f * hash_unit(13, 0, column->seed));
			column->knot_y = ((float)((c * 3) % wall->count) + 0.2f + 0.6f * hash_unit(14, 0, column->seed)) / (float)wall->count * meters;
			column->board_shift[0] = knot->x - column->knot_y;
			column->board_shift[1] = knot->y - column->knot_x;
		}
	}
}

// Column number's batten at y: its middle and half its width (meters;
// number any whole number, a picture further for each count of them):
// a riven strip, not straight, wider and narrower
static float batten_middle(const batten_wall_t *wall, int number, float y, float *half_out)
{
	const batten_column_t *column = &wall->columns[wrap_index(number, wall->count)];
	float v = y / wall->meters;
	int bow_period = (int)fmaxf(roundf(wall->meters / 0.5f), 1.0f);
	int edge_period = (int)fmaxf(roundf(wall->meters / 0.12f), 4.0f);
	float lap = floorf((float)number / (float)wall->count);

	if (column->bare)
	{
		// (a gap between two boards' own edges: closed here, a finger
		// wide there, wandering as the tree did)
		*half_out = column->batten_half * fmaxf(1.0f + 1.1f * cell_noise(0.3f, v * (float)bow_period * 2.0f, bow_period * 2, column->seed + 11u)
			+ 0.5f * cell_noise(0.7f, v * (float)edge_period, edge_period, column->seed + 12u), 0.25f);
		return column->joint + lap * wall->meters + 0.018f * cell_noise(0.5f, v * (float)bow_period, bow_period, column->seed + 13u)
			+ 0.005f * cell_noise(0.9f, v * (float)edge_period, edge_period, column->seed + 14u);
	}
	*half_out = column->batten_half * (1.0f + 0.22f * cell_noise(0.3f, v * (float)bow_period * 2.0f, bow_period * 2, column->seed + 11u)
		+ 0.1f * cell_noise(0.7f, v * (float)edge_period, edge_period, column->seed + 12u));
	return column->joint + lap * wall->meters + 0.008f * cell_noise(0.5f, v * (float)bow_period, bow_period, column->seed + 13u);
}

static void batten_sample(const batten_wall_t *wall, const float wood[3], float x, float y, float *height_out, float color_out[3], float *roughness_out)
{
	float meters = wall->meters;
	float u = x / meters;
	float v = y / meters;
	int number = (int)floorf(x / meters * (float)wall->count) - 2;
	const batten_column_t *column;
	float left_half;
	float right_half;
	float left;
	float right;
	float to_left;
	float to_right;
	float height;
	float color[3];
	float roughness;
	float luminance;
	float crust = staggered_noise(u, v, (int)fmaxf(roundf(meters / 0.014f), 16.0f), (int)fmaxf(roundf(meters / 0.022f), 16.0f), 3, wall->seed + 21u);
	float blotch = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.12f), 4.0f), 4, 0.6f, wall->seed + 22u);
	float damp = smooth_step(0.0f, 0.6f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.4f), 2.0f), 3, 0.55f, wall->seed + 23u));

	// Between which two battens: the board from one's middle to the next's
	right = batten_middle(wall, number + 1, y, &right_half);
	while (x >= right)
	{
		number++;
		right = batten_middle(wall, number + 1, y, &right_half);
	}
	left = batten_middle(wall, number, y, &left_half);
	column = &wall->columns[wrap_index(number, wall->count)];
	to_left = x - left - left_half;
	to_right = right - right_half - x;
	if ((to_left < 0.0f && column->bare) || (to_right < 0.0f && wall->columns[wrap_index(number + 1, wall->count)].bare))
	{
		// An open joint: the dark behind the boards
		for (int c = 0; c < 3; c++)
		{
			color[c] = 0.20f * wood[c];
		}
		height = -0.012f;
		roughness = 0.95f;
	}
	else if (to_left < 0.0f || to_right < 0.0f)
	{
		// The batten: its own wood, standing a finger proud of the
		// boards, its edges worn round; nails down its middle
		bool on_left = to_left < 0.0f;
		const batten_column_t *owner = on_left ? column : &wall->columns[wrap_index(number + 1, wall->count)];
		float middle = on_left ? left : right;
		float half = on_left ? left_half : right_half;
		float from_edge = half - fabsf(x - middle);
		float rounded = smooth_step(0.0f, 0.007f, from_edge);
		int nail_count = (int)fmaxf(roundf(meters / 0.6f), 1.0f);

		timber_sample(&wall->batten_wood, wood, y + owner->batten_shift[0], x + owner->batten_shift[1], &height, color, &roughness);
		height += 0.011f * (0.35f + 0.65f * rounded);
		for (int c = 0; c < 3; c++)
		{
			color[c] *= owner->batten_tone * (0.82f + 0.18f * rounded);
		}
		for (int n = 0; n < nail_count; n++)
		{
			float nail_y = ((float)n + 0.2f + 0.6f * hash_unit(n, 30, owner->seed)) / (float)nail_count * meters;
			float dx = x - middle - (hash_unit(n, 31, owner->seed) - 0.5f) * half * 0.5f;
			float dy = wrap_difference(nail_y, y, meters);
			float radius = 0.0115f + 0.0025f * hash_unit(n, 32, owner->seed);
			float from = sqrtf(dx * dx + dy * dy) / radius;
			float head;
			float stain;
			float dents;
			float lit;
			float metal[3] = { 0.40f, 0.325f, 0.255f };

			if (from > 3.0f)
			{
				continue;
			}
			// (a round head, hammered: a low dome, not quite round,
			// dented; dull and rusty; the wood dark round it, rust
			// run a little way down: up the picture, a wall has it upside
			// down)
			from *= 1.0f + 0.06f * cell_noise(atan2f(dy, dx) * 1.5f + 9.0f, 0.5f, 64, owner->seed + 40u + (uint32_t)n);
			head = 1.0f - smooth_step(0.9f, 1.0f, from);
			stain = fmaxf((1.0f - smooth_step(1.0f, 1.9f, from)) * 0.5f, 0.35f * expf(-fabsf(dx) / (radius * 0.8f)) * (dy < 0.0f ? expf(dy / (radius * 4.0f)) : 0.0f));
			dents = cell_noise(dx / 0.003f + 20.0f, dy / 0.003f + 20.0f, 256, owner->seed + 41u + (uint32_t)n);
			lit = (0.55f + 0.75f * dome_light(dx / radius * 0.8f, dy / radius * 0.8f)) * (1.0f + 0.15f * dents);
			for (int c = 0; c < 3; c++)
			{
				color[c] = mix_float(color[c] * (1.0f - stain), metal[c] * lit, head);
			}
			height = mix_float(height - 0.0008f * (1.0f - smooth_step(1.0f, 1.8f, from)),
				height + 0.0008f + 0.003f * sqrtf(fmaxf(1.0f - from * from, 0.0f)) + 0.0002f * dents, head);
			roughness = mix_float(roughness, 0.6f, head);
		}
	}
	else
	{
		// The board: the adze's scoops down it, each begun at an edge
		// that runs across the board (crooked: the stroke's), the wood
		// falling away under the edge and rising slowly to the next; the
		// edge's lip worn pale, dark just over it
		float across = (x - left) / fmaxf(right - left, 1e-4f);
		int wobble_period = column->scoops;
		int spacing_period = column->scoops / 2 > 1 ? column->scoops / 2 : 1;
		// (the strokes not evenly spaced: closer here, further there; an
		// edge tilted, bowed, a little ragged along the fibers)
		float level = v * (float)column->scoops + hash_unit(9, 0, column->seed)
			+ 0.7f * cell_noise(0.5f, v * (float)spacing_period, spacing_period, column->seed + 50u)
			+ column->tilt * (across - 0.5f) + 0.20f * cell_noise(across * 2.5f + 3.0f, v * (float)wobble_period, wobble_period, column->seed + 51u)
			+ 0.06f * cell_noise(across * 9.0f + 3.0f, v * (float)wobble_period * 2.0f, wobble_period * 2, column->seed + 52u)
			+ 0.06f * staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.05f), 4.0f), (int)fmaxf(roundf(meters / 0.004f), 16.0f), 2, column->seed + 54u);
		float scoop = floorf(level);
		float part = level - scoop;
		// (the edge a short slope, not a cliff: the wood there crushed and
		// worn; from the scoop's deepest, just under the edge, up to the
		// next edge)
		float profile = part < 0.86f ? (1.0f - part / 0.86f) * (1.0f - part / 0.86f) : smooth_step(0.86f, 1.0f, part);
		// (the adze bit deep here, barely there: whole stretches of a board
		// nearly smooth, others rough with it)
		int stretch_period = (int)fmaxf(roundf(meters / 0.35f), 1.0f);
		float worked = smooth_step(-0.35f, 0.3f, cell_noise(across * 1.2f + 5.0f, v * (float)stretch_period, stretch_period, column->seed + 55u));
		float depth = (0.1f + 0.9f * powf(hash_unit(wrap_index((int)scoop, column->scoops), 53, column->seed), 1.3f))
			* (0.15f + 0.85f * worked) * 0.95f;
		float lip = powf(fmaxf(1.0f - part / 0.86f, 0.0f), 2.0f);
		float over = smooth_step(0.45f, 0.86f, part) * (1.0f - smooth_step(0.9f, 1.0f, part));
		float shade = 1.0f;
		bool left_bare = column->bare;
		bool right_bare = wall->columns[wrap_index(number + 1, wall->count)].bare;
		// (by a batten its shade; by an open joint the board's own waney
		// edge, worn round and pale just before it falls away)
		float rim = fmaxf(left_bare ? expf(-powf((to_left - 0.008f) / 0.006f, 2.0f)) : 0.0f, right_bare ? expf(-powf((to_right - 0.008f) / 0.006f, 2.0f)) : 0.0f);
		float fall = fminf(left_bare ? to_left : 1.0f, right_bare ? to_right : 1.0f);

		shade *= 1.0f - (left_bare ? 0.55f * expf(-to_left / 0.004f) : 0.50f * expf(-to_left / 0.011f));
		shade *= 1.0f - (right_bare ? 0.55f * expf(-to_right / 0.004f) : 0.50f * expf(-to_right / 0.011f));
		shade *= 1.0f + 0.16f * rim;

		timber_sample(&wall->wood, wood, y + column->board_shift[0], x + column->board_shift[1], &height, color, &roughness);
		height -= 0.006f * expf(-fall / 0.005f);
		height += -0.003f * depth * profile - 0.002f * (2.0f * across - 1.0f) * (2.0f * across - 1.0f);
		for (int c = 0; c < 3; c++)
		{
			color[c] *= column->board_tone * (1.0f + 0.30f * depth * lip) * (1.0f - 0.24f * depth * over) * shade;
		}
		color[0] *= 1.0f - 0.03f * column->gray;
		color[2] *= 1.0f + 0.05f * column->gray;
		// (round its knot the year rings, drawn out along the grain, many
		// and fine, fading into it)
		if (column->knot >= 0)
		{
			float radius = wall->wood.knots[column->knot].radius;
			float off_x = wrap_difference(column->knot_x, x, meters);
			float off_y = wrap_difference(column->knot_y, y, meters) / 1.35f;
			float out = sqrtf(off_x * off_x + off_y * off_y) / radius;

			if (out < 6.0f)
			{
				float wobble = 0.75f * tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.045f), 4.0f), 3, 0.55f, column->seed + 60u);
				// (worn away here, plain there)
				float shown = smooth_step(-0.25f, 0.45f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.02f), 4.0f), 3, 0.6f, column->seed + 61u));
				float ring = 0.5f + 0.5f * cosf((out + wobble) * radius / (0.0042f + 0.0006f * out) * 2.0f * PI_F);

				ring = shown * ring * ring * smooth_step(0.7f, 1.2f, out) * (1.0f - smooth_step(1.3f, 4.0f, out + 1.5f * wobble));
				height -= 0.0004f * ring;
				for (int c = 0; c < 3; c++)
				{
					color[c] *= 1.0f - 0.34f * ring;
				}
			}
		}
		// (the lip worn pale and gray: the weather's side of each edge)
		{
			float gray = (color[0] * 0.3f + color[1] * 0.59f + color[2] * 0.11f) * 1.06f;

			for (int c = 0; c < 3; c++)
			{
				color[c] = mix_float(color[c], gray, clamp_unit(0.35f * depth * lip));
			}
		}
	}
	// Its weathered skin, over boards and battens alike: a crust of small
	// scales, blotches, darker where the damp stays; grayer in the crust's
	// high places
	{
		// (fibers down the grain, short and long mixed; hairline checks,
		// many, short, broken; small pits)
		float length_mix = tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.07f), 4.0f), 3, 0.6f, wall->seed + 25u);
		float short_fibers = staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.01f), 8.0f), (int)fmaxf(roundf(meters / 0.0022f), 16.0f), 2, wall->seed + 26u);
		float long_fibers = staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.09f), 4.0f), (int)fmaxf(roundf(meters / 0.004f), 16.0f), 2, wall->seed + 27u);
		float fibers = mix_float(short_fibers, long_fibers, smooth_step(-0.35f, 0.35f, length_mix));
		float hairlines = powf(1.0f - fminf(fabsf(staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.16f), 4.0f), (int)fmaxf(roundf(meters / 0.008f), 16.0f), 2,
			wall->seed + 28u)) * 6.0f, 1.0f), 2.0f)
			* smooth_step(0.15f, 0.5f, staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.12f), 4.0f), (int)fmaxf(roundf(meters / 0.03f), 8.0f), 2, wall->seed + 29u));
		// (streaks a finger wide down the grain: one rusty brown, the next
		// gray, lighter, darker)
		float streaks = staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.25f), 2.0f), (int)fmaxf(roundf(meters / 0.016f), 8.0f), 3, wall->seed + 31u);
		float streak_hue = staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.3f), 2.0f), (int)fmaxf(roundf(meters / 0.025f), 8.0f), 2, wall->seed + 32u);
		float pits = smooth_step(0.4f, 0.6f, staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.008f), 16.0f), (int)fmaxf(roundf(meters / 0.004f), 16.0f), 2,
			wall->seed + 30u));
		// (the worn face mottled: patches a thumb long down the grain, pale
		// gray where the fibers stand, dark between)
		float mottle = staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.05f), 4.0f), (int)fmaxf(roundf(meters / 0.012f), 8.0f), 3, wall->seed + 33u);
		float pale_fibers = smooth_step(0.15f, 0.55f, mottle) * (0.5f + 0.5f * smooth_step(-0.2f, 0.4f, short_fibers));
		// (the fine things: threads a pixel or two wide, short dark dashes
		// where a fiber has lifted, pale flecks of bare wood)
		float threads = staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.02f), 8.0f), (int)fmaxf(roundf(meters / 0.0013f), 16.0f), 2, wall->seed + 34u);
		float dashes = smooth_step(0.4f, 0.58f, staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.035f), 8.0f), (int)fmaxf(roundf(meters / 0.0018f), 16.0f), 2,
			wall->seed + 35u))
			* smooth_step(-0.2f, 0.4f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.15f), 2.0f), 3, 0.55f, wall->seed + 37u));
		float flecks = smooth_step(0.45f, 0.6f, staggered_noise(v, u, (int)fmaxf(roundf(meters / 0.006f), 16.0f), (int)fmaxf(roundf(meters / 0.002f), 16.0f), 2,
			wall->seed + 36u));
		float fine = (1.0f + 0.16f * threads) * (1.0f - 0.20f * dashes) * (1.0f + 0.10f * flecks);
		float skin = fine * (1.0f + 0.08f * fibers) * (1.0f - 0.35f * hairlines) * (1.0f - 0.12f * pits) * (1.0f + 0.18f * streaks) * (1.0f + 0.2f * mottle)
			* (1.0f + 0.15f * pale_fibers);

		luminance = color[0] * 0.3f + color[1] * 0.59f + color[2] * 0.11f;
		for (int c = 0; c < 3; c++)
		{
			color[c] = mix_float(color[c], luminance, 0.25f * smooth_step(0.0f, 0.5f, crust)) * (1.0f + 0.36f * crust) * (1.0f + 0.24f * blotch) * (1.0f - 0.3f * damp) * skin;
		}
		height += 0.0005f * fibers - 0.0012f * hairlines - 0.0004f * pits + 0.0008f * streaks;
		color[0] *= (1.0f + 0.16f * streak_hue) * (1.0f - 0.05f * pale_fibers);
		color[2] *= (1.0f - 0.15f * streak_hue) * (1.0f + 0.1f * pale_fibers);
		height += 0.0006f * mottle + 0.0003f * threads - 0.0005f * dashes + 0.0002f * flecks;
	}
	// (rusty brown in patches: where the wood is less weathered)
	{
		float warm = smooth_step(0.1f, 0.7f, tiling_fractal(u, v, (int)fmaxf(roundf(meters / 0.25f), 2.0f), 4, 0.6f, wall->seed + 24u));

		color[0] *= 1.0f + 0.26f * warm;
		color[2] *= 1.0f - 0.3f * warm;
	}
	height += 0.0006f * crust;
	*height_out = height;
	memcpy(color_out, color, sizeof(color));
	*roughness_out = clamp_unit(roughness + 0.06f);
}

static bool make_batten(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	batten_wall_t *wall = calloc(1, sizeof(batten_wall_t));

	if (wall == NULL)
	{
		fprintf(stderr, "potop_texture: out of memory\n");
		return false;
	}
	batten_lay(wall, settings, field->meters);
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float height_sum = 0.0f;
			float color_sum[3] = { 0.0f, 0.0f, 0.0f };
			float roughness_sum = 0.0f;

			for (int s = 0; s < 4; s++)
			{
				float height;
				float color[3];
				float roughness;

				batten_sample(wall, settings->color, ((float)x + 0.25f + 0.5f * (float)(s & 1)) * pixel_meters,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) * pixel_meters, &height, color, &roughness);
				height_sum += height;
				roughness_sum += roughness;
				for (int k = 0; k < 3; k++)
				{
					color_sum[k] += color[k];
				}
			}
			field->height[index] = height_sum * 0.25f;
			field->roughness[index] = roughness_sum * 0.25f;
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = color_sum[k] * 0.25f;
			}
		}
	}
	free(wall);
	shade_hollows(field, (int)fminf(fmaxf(0.004f / pixel_meters, 2.0f), 8.0f), 0.004f, 0.5f);
	bake_light(field, settings->baked_light * 0.8f);
	sharpen_color(field, (int)fminf(fmaxf(0.008f / pixel_meters, 3.0f), 16.0f), 0.5f);
	sharpen_color(field, 1, 1.2f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Terracotta: fired clay, as a roof tile's face

static bool make_terracotta(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			float firing = 0.5f + 0.5f * tiling_fractal(u, v, 3, 3, 0.5f, 81u);
			float patches = 0.5f + 0.5f * tiling_fractal(u, v, 7, 3, 0.5f, 82u);
			float grain = 0.5f + 0.5f * tiling_fractal(u, v, 192, 2, 0.5f, 83u);
			float sand = 0.5f + 0.5f * tiling_fractal(u, v, 64, 3, 0.5f, 84u);
			float pinholes = 0.5f + 0.5f * tiling_noise(u, v, 220, 0, 85u);
			float bloom = smooth_step(0.8f, 0.9f, 0.5f + 0.5f * tiling_fractal(u, v, 9, 3, 0.5f, 86u));
			float soot = smooth_step(0.55f, 0.85f, 0.5f + 0.5f * tiling_fractal(u, v, 4, 3, 0.5f, 87u));
			float hole = smooth_step(0.9f, 0.96f, pinholes);
			const float kiln[3] = { 0.66f, 0.31f, 0.18f };
			const float burnt[3] = { 0.42f, 0.19f, 0.12f };
			const float pale[3] = { 0.78f, 0.47f, 0.31f };
			const float lime[3] = { 0.82f, 0.78f, 0.7f };
			const float black[3] = { 0.16f, 0.13f, 0.12f };
			float darker = smooth_step(0.45f, 0.85f, firing) * 0.8f;
			float paler = clamp_unit(smooth_step(0.5f, 0.9f, 1.0f - firing) * 0.55f + (patches - 0.5f) * 0.3f);

			for (int k = 0; k < 3; k++)
			{
				float color = mix_float(kiln[k], burnt[k], darker);

				color = mix_float(color, pale[k], paler);
				color *= 0.9f + grain * 0.14f + (sand - 0.5f) * 0.1f;
				color = mix_float(color, lime[k], bloom * 0.2f);
				color = mix_float(color, black[k], soot * 0.25f);
				field->color[index * 3 + k] = color * (1.0f - hole * 0.35f);
			}
			// (heights in meters: the sand's grain a fraction of a millimeter,
			// a pinhole half of one)
			field->height[index] = (sand - 0.5f) * 0.0006f + (grain - 0.5f) * 0.0003f - hole * 0.0005f;
			field->roughness[index] = 0.82f + bloom * 0.08f;
		}
	}
	match_average(field, settings->color);
	shade_hollows(field, (int)fminf(fmaxf(0.001f / pixel_meters, 2.0f), 6.0f), 0.0004f, 0.3f);
	bake_light(field, settings->baked_light);
	return true;
}

// ---------------------------------------------------------------------------
// Slate: a riven roof slate's face (each slate cuts its piece out of it):
// split along its cleavage, so flat but for shallow steps where a layer
// broke off short (their edges paler, fresher), a faint grain along it
// (down the picture), its blue gray going green or purple in patches,
// weathered duller in others, a few rusty specks of pyrite and pale
// crusts of lichen (--moss)

static bool make_slate(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float lichen_amount = settings->moss >= 0.0f ? settings->moss : 0.3f;

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			// (the layers: a wavy field across the grain, cut in levels)
			float layers = stretched_noise(u, v, 2, 9, 3, 91u) * 2.4f + tiling_fractal(u, v, 4, 3, 0.5f, 92u) * 0.5f;
			float level = floorf(layers * 2.5f);
			float into = layers * 2.5f - level;
			float rise = smooth_step(0.0f, 0.14f, into);
			float edge = smooth_step(0.0f, 0.07f, into) * (1.0f - smooth_step(0.07f, 0.3f, into));
			float grain = staggered_noise(u, v, 6, 128, 2, 93u);
			float fine = tiling_fractal(u, v, 37, 3, 0.6f, 94u);
			float tint = tiling_fractal(u, v, 3, 3, 0.5f, 95u);
			float weathered = smooth_step(0.5f, 0.8f, 0.5f + 0.5f * tiling_fractal(u, v, 6, 4, 0.55f, 96u));
			float speck = smooth_step(0.95f, 0.975f, 0.5f + 0.5f * tiling_noise(u, v, 300, 1, 97u))
				* smooth_step(0.7f, 0.85f, 0.5f + 0.5f * tiling_fractal(u, v, 4, 2, 0.5f, 98u));
			float lichen_shape = 0.5f + 0.5f * tiling_fractal(u, v, 7, 5, 0.6f, 99u);
			float lichen = smooth_step(0.74f - 0.2f * lichen_amount, 0.77f - 0.2f * lichen_amount, lichen_shape) * (lichen_amount > 0.0f ? 1.0f : 0.0f);
			float level_tone = (hash_unit((int)level + 64, 7, 100u) - 0.5f) * 0.08f;
			const float blue[3] = { 0.27f, 0.3f, 0.34f };
			const float green[3] = { 0.29f, 0.33f, 0.3f };
			const float purple[3] = { 0.295f, 0.285f, 0.33f };
			const float dull[3] = { 0.42f, 0.43f, 0.44f };
			const float rust[3] = { 0.42f, 0.3f, 0.19f };
			const float crust[3] = { 0.55f, 0.58f, 0.52f };

			for (int k = 0; k < 3; k++)
			{
				float color = tint > 0.0f ? mix_float(blue[k], green[k], smooth_step(0.1f, 0.6f, tint)) : mix_float(blue[k], purple[k], smooth_step(0.1f, 0.6f, -tint));

				color *= 1.0f + level_tone + grain * 0.03f + fine * 0.05f + edge * 0.14f;
				color = mix_float(color, dull[k], weathered * 0.35f);
				color = mix_float(color, rust[k], speck * 0.6f);
				color = mix_float(color, crust[k] * (0.85f + 0.3f * lichen_shape), lichen * 0.7f);
				field->color[index * 3 + k] = color;
			}
			// (heights in meters: a step a third of a millimeter, the grain
			// far less, a lichen's crust a fraction over it)
			field->height[index] = (level - 1.0f + rise) * 0.00035f + into * 0.00008f + grain * 0.00004f + fine * 0.00003f + lichen * 0.0003f;
			field->roughness[index] = 0.62f + weathered * 0.2f - edge * 0.08f + lichen * 0.25f + speck * 0.1f;
		}
	}
	match_average(field, settings->color);
	shade_hollows(field, (int)fminf(fmaxf(0.002f / pixel_meters, 2.0f), 8.0f), 0.0003f, 0.35f);
	bake_light(field, settings->baked_light);
	return true;
}

// ---------------------------------------------------------------------------
// A slate roof (2 m): twelve courses, each slate's foot over the heads of the
// two under it, no two as wide, set as straight as a good slater could.
// Each is split stone: wrinkled aslant along its cleavage, its lower corners
// broken away in shells, layer by layer, its foot ragged; a few with an
// ocher bloom. After a photograph

#define SLATE_ROOF_COURSES 64
#define SLATE_ROOF_ACROSS 64

typedef struct
{
	float left;                        // meters
	float right;
	float hang;                        // how much lower than its course its foot is (meters)
	float askew;                       // its foot's slope
	float proud;                       // how far it stands out (meters)
	float tone;
	float slant;                       // which way its wrinkles run (radians)
	float shell[2];                    // how big the piece gone from its left and right corner is (0: none)
	float bloom;                       // how much ocher (0 .. 1)
	uint32_t seed;
} roof_slate_t;

typedef struct
{
	int count;
	roof_slate_t slates[SLATE_ROOF_ACROSS];
} slate_course_t;

static bool make_slate_roof(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel = meters / (float)size;
	int courses = (int)fminf(fmaxf(roundf(meters / 0.1667f), 2.0f), (float)SLATE_ROOF_COURSES);
	int across = (int)fminf(fmaxf(roundf(meters / 0.33f), 2.0f), (float)SLATE_ROOF_ACROSS);
	float high = meters / (float)courses;
	uint32_t draw = settings->seed * 2143u + 37u;
	slate_course_t *roof = calloc((size_t)courses, sizeof(slate_course_t));

	if (roof == NULL)
	{
		return false;
	}
	for (int c = 0; c < courses; c++)
	{
		slate_course_t *course = &roof[c];
		float start = ((c % 2 == 0 ? 0.0f : 0.5f) + 0.22f * (drystone_next(&draw) - 0.5f)) * meters / (float)across;
		float edges[SLATE_ROOF_ACROSS + 1];

		course->count = across;
		for (int k = 0; k < across; k++)
		{
			edges[k] = start + ((float)k + 0.26f * (drystone_next(&draw) - 0.5f)) * meters / (float)across;
		}
		edges[across] = edges[0] + meters;
		for (int k = 0; k < across; k++)
		{
			roof_slate_t *slate = &course->slates[k];

			slate->left = edges[k];
			slate->right = edges[k + 1];
			slate->hang = 0.0045f * (drystone_next(&draw) - 0.5f);
			slate->askew = 0.012f * (drystone_next(&draw) - 0.5f);
			slate->proud = 0.0030f * drystone_next(&draw);
			slate->tone = 0.92f + 0.16f * drystone_next(&draw);
			slate->slant = 0.95f + 0.40f * (drystone_next(&draw) - 0.5f);
			slate->shell[0] = drystone_next(&draw) < 0.45f ? 0.45f + 0.75f * drystone_next(&draw) : 0.0f;
			slate->shell[1] = drystone_next(&draw) < 0.70f ? 0.55f + 0.85f * drystone_next(&draw) : 0.0f;
			slate->bloom = drystone_next(&draw) < 0.15f ? 0.50f + 0.40f * drystone_next(&draw) : 0.0f;
			slate->seed = hash_u32(draw);
		}
	}
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float px = ((float)x + 0.5f) * pixel;
			float py = ((float)y + 0.5f) * pixel;
			const roof_slate_t *slate = NULL;
			float left = 0.0f;
			float right = 0.0f;
			float up = 0.0f;                   // from its foot
			float down = 1.0f;                 // from the foot of the ones above
			float height;
			float color[3];
			int number = (int)floorf(py / high) - 1;

			// The topmost slate here: the first course whose foot is below
			for (int n = number; n <= number + 2; n++)
			{
				const slate_course_t *course = &roof[wrap_index(n, courses)];

				for (int k = 0; k < course->count; k++)
				{
					const roof_slate_t *other = &course->slates[k];
					float middle = 0.5f * (other->left + other->right);
					float from = wrap_difference(middle, px, meters);
					float half = 0.5f * (other->right - other->left);
					float foot;

					if (fabsf(from) > half)
					{
						continue;
					}
					foot = (float)(n + 1) * high + other->hang + other->askew * from
						+ 0.0022f * slab_fractal((from + 9.0f) / 0.020f, 3.5f, 4, 0.6f, other->seed + 1u) - 0.0035f * smooth_step(0.25f, 0.6f, slab_fractal((from + 9.0f) / 0.035f, 8.5f, 2, 0.5f, other->seed + 2u));
					if (py < foot)
					{
						slate = other;
						left = from + half;
						right = half - from;
						up = foot - py;
					}
					else
					{
						down = fminf(down, py - foot);
					}
					break;
				}
				if (slate != NULL)
				{
					break;
				}
			}
			{
				float side = fminf(left, right) - 0.0012f - 0.0009f * slab_fractal((up + 5.0f) / 0.018f, left < right ? 1.5f : 4.5f, 3, 0.6f, slate->seed + 3u);
				float c = cosf(slate->slant);
				float s = sinf(slate->slant);
				float along = (left + 7.0f) * c - (py - floorf(py / high) * high + 7.0f) * s;
				float beside = (left + 7.0f) * s + (py - floorf(py / high) * high + 7.0f) * c;
				float bend = slab_fractal(along / 0.09f + 60.0f, beside / 0.09f + 60.0f, 2, 0.5f, slate->seed + 4u);
				float wrinkle = slab_fractal(along / 0.060f + 60.0f, beside / 0.024f + 1.6f * bend + 90.0f, 4, 0.64f, slate->seed + 5u);
				float crest = 1.0f - smooth_step(0.0f, 0.16f, fabsf(wrinkle));
				float crest_here = smooth_step(-0.10f, 0.45f, slab_fractal(along / 0.11f + 30.0f, beside / 0.045f + 30.0f, 3, 0.55f, slate->seed + 6u));
				float crinkle = 1.0f - 2.4f * fabsf(slab_fractal((left + 7.0f) / 0.010f, (up + 7.0f) / 0.010f, 3, 0.6f, slate->seed + 7u));
				float grit = slab_fractal((left + 7.0f) / 0.0028f, (up + 7.0f) / 0.0028f, 2, 0.6f, slate->seed + 8u);
				float broad = slab_fractal((left + 7.0f) / 0.09f, (up + 7.0f) / 0.09f, 3, 0.5f, slate->seed + 9u);
				float shell_noise = 0.19f * slab_fractal((left + 7.0f) / 0.040f, (up + 7.0f) / 0.040f, 4, 0.52f, slate->seed + 10u);
				float gone = 2.0f;
				float steps = 0.0f;
				float lip = 0.0f;
				float crack = 0.0f;
				float solid = smooth_step(-0.0004f, 0.0009f, side);

				// The shells gone from its corners, and a sliver all along its
				// foot: how far out of the nearest one (1 its rim, less within)
				for (int k = 0; k < 2; k++)
				{
					if (slate->shell[k] > 0.0f)
					{
						float beyond = k == 0 ? left : right;
						float across_shell = beyond / (0.088f * slate->shell[k]);
						float up_shell = up / (0.052f * slate->shell[k]);

						// (a hollow curve from its side to its foot)
						gone = fminf(gone, powf(fmaxf(across_shell, 0.0f), 0.72f) * 0.62f + powf(fmaxf(up_shell, 0.0f), 0.72f) * 0.62f + shell_noise);
					}
				}
				gone = fminf(gone, up / 0.0100f + 3.2f * shell_noise + 0.42f);
				for (int k = 0; k < 4; k++)
				{
					static const float rims[4] = { 1.0f, 0.86f, 0.60f, 0.47f };
					float rim = rims[k] - 0.07f * hash_unit(k, 1, slate->seed);
					// (each line there in places only)
					float there = smooth_step(-0.30f, 0.35f, slab_fractal((left + 7.0f) / 0.045f + 9.0f * (float)k, (up + 7.0f) / 0.045f, 2, 0.5f, slate->seed + 12u + (uint32_t)k) + (k == 0 ? 0.25f : 0.0f));

					steps += (1.0f - smooth_step(rim - 0.05f, rim, gone)) * (0.35f + 0.65f * there);
					lip = fmaxf(lip, smooth_step(rim - 0.01f, rim + 0.03f, gone) * (1.0f - smooth_step(rim + 0.04f, rim + 0.16f, gone)) * there);
					crack = fmaxf(crack, smooth_step(rim - 0.055f, rim - 0.028f, gone) * (1.0f - smooth_step(rim - 0.022f, rim + 0.002f, gone)) * there);
				}
				{
					static const float gray[3] = { 0.400f, 0.408f, 0.422f };
					static const float pale[3] = { 0.590f, 0.595f, 0.590f };
					static const float ocher[3] = { 0.500f, 0.430f, 0.345f };
					static const float rust[3] = { 0.470f, 0.360f, 0.290f };
					float bloom = slate->bloom * smooth_step(0.05f, 0.50f, slab_fractal(along / 0.14f + 20.0f, beside / 0.055f + 20.0f, 4, 0.6f, slate->seed + 11u) + 0.25f * crinkle);
					float tone = slate->tone * (1.0f + 0.13f * broad + 0.17f * wrinkle + 0.13f * crinkle + 0.13f * grit) * (1.0f - 0.05f * steps);
					// (dark under the ones above, darker still close in)
					float shade = (1.0f - 0.86f * expf(-down * down / (0.0085f * 0.0085f))) * (1.0f - 0.34f * expf(-down / 0.022f));

					for (int k = 0; k < 3; k++)
					{
						color[k] = mix_float(gray[k], mix_float(ocher[k], rust[k], smooth_step(0.1f, 0.5f, bend)), 0.75f * bloom) * tone;
						color[k] = mix_float(color[k], pale[k], clamp_unit(0.80f * crest * crest_here + 0.45f * lip + 0.16f * smooth_step(0.55f, 1.0f, crinkle)));
						color[k] *= (1.0f - 0.46f * crack) * shade;
						// (its cut edges, and the gap beside it)
						color[k] *= 0.52f + 0.48f * smooth_step(0.0f, 0.0060f, side);
						color[k] = mix_float(0.085f * (k == 2 ? 1.05f : 1.0f), color[k], solid);
					}
				}
				height = 0.0085f * (1.0f - fminf(up / high, 1.0f)) + slate->proud + 0.0015f * wrinkle + 0.0010f * crest * crest_here + 0.0007f * crinkle + 0.00018f * grit + 0.0010f * broad
					- 0.0013f * steps - 0.0008f * crack - 0.0015f * (1.0f - smooth_step(0.0f, 0.0040f, side));
				height = mix_float(-0.0035f, height, solid);
				field->height[index] = height;
				field->roughness[index] = clamp_unit(mix_float(0.95f, 0.68f + 0.05f * grit - 0.05f * crest * crest_here, solid));
				for (int k = 0; k < 3; k++)
				{
					field->color[index * 3 + k] = fmaxf(color[k], 0.01f);
				}
			}
		}
	}
	free(roof);
	shade_hollows(field, (int)fminf(fmaxf(0.003f / pixel, 2.0f), 8.0f), 0.002f, 0.35f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, 1, 0.5f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Smithy masonry (2.5 m): a forge's old chimney: field stones of every size
// and thin bricks built in round them, the joints thin, flush and half worn
// away, open and black in places; over all of it a rough crust, and smoke:
// soft dark stretches with crumbs of brick and lime showing through. After
// a photograph.

#define SMITHY_MAX_BRICKS 2048
#define SMITHY_MAX_STONES 256
#define SMITHY_MAX_ROWS 128
#define SMITHY_STONE_SIDES 7

typedef struct
{
	float x;                           // its middle (meters)
	float y;
	float half_width;
	float half_height;
	bool stone;
	float side_x[SMITHY_STONE_SIDES];  // a stone's sides: which way each looks,
	float side_y[SMITHY_STONE_SIDES];  // how far it is from the middle (meters)
	float side_far[SMITHY_STONE_SIDES];
	float color[3];
	float crust;                       // how much of its face the gray crust hides (0 .. 1)
	float proud;                       // how far it stands out (meters)
	uint32_t seed;
} smithy_block_t;

typedef struct
{
	int rows;
	float row_top[SMITHY_MAX_ROWS + 1];
	int row_first[SMITHY_MAX_ROWS + 1]; // its first brick
	int brick_count;
	int stone_count;
	smithy_block_t bricks[SMITHY_MAX_BRICKS];
	smithy_block_t stones[SMITHY_MAX_STONES];
} smithy_wall_t;

static void smithy_dress(smithy_block_t *block, bool stone, uint32_t *draw)
{
	static const float stones[5][3] = { { 0.46f, 0.40f, 0.31f }, { 0.41f, 0.36f, 0.28f }, { 0.46f, 0.37f, 0.25f }, { 0.48f, 0.43f, 0.36f }, { 0.44f, 0.37f, 0.27f } };
	static const float bricks[6][3] = { { 0.52f, 0.25f, 0.14f }, { 0.45f, 0.23f, 0.15f }, { 0.51f, 0.29f, 0.15f }, { 0.34f, 0.23f, 0.16f }, { 0.44f, 0.29f, 0.20f }, { 0.40f, 0.33f, 0.25f } };
	int pick = (int)(drystone_next(draw) * (stone ? 4.999f : 5.999f));
	float tone = 0.88f + 0.22f * drystone_next(draw);

	block->stone = stone;
	block->crust = drystone_next(draw);
	block->proud = (stone ? 0.007f : 0.0f) + 0.010f * drystone_next(draw);
	block->seed = hash_u32(*draw);
	for (int k = 0; k < 3; k++)
	{
		block->color[k] = (stone ? stones[pick][k] : bricks[pick][k]) * tone;
	}
}

// The courses of bricks run all the way across; the stones, crooked, no two
// sides level, lie over them (so a stone's cut corners show bits of brick)
static void smithy_build(const texture_settings_t *settings, float meters, smithy_wall_t *wall)
{
	uint32_t draw = settings->seed * 1811u + 29u;
	float share = settings->stones >= 0.0f ? settings->stones : 0.48f;
	float covered = 0.0f;
	float sum = 0.0f;

	wall->rows = (int)fminf(fmaxf(roundf(meters / 0.098f), 4.0f), (float)SMITHY_MAX_ROWS);
	wall->brick_count = 0;
	wall->stone_count = 0;
	for (int row = 0; row < wall->rows; row++)
	{
		wall->row_top[row] = sum;
		sum += 0.70f + 0.60f * drystone_next(&draw);
	}
	for (int row = 0; row < wall->rows; row++)
	{
		wall->row_top[row] *= meters / sum;
	}
	wall->row_top[wall->rows] = meters;
	for (int row = 0; row < wall->rows; row++)
	{
		float start = drystone_next(&draw) * meters;
		float at = 0.0f;

		wall->row_first[row] = wall->brick_count;
		while (at < meters - 0.001f && wall->brick_count < SMITHY_MAX_BRICKS)
		{
			smithy_block_t *brick = &wall->bricks[wall->brick_count++];
			float wide = drystone_next(&draw) < 0.16f ? 0.12f + 0.07f * drystone_next(&draw) : 0.27f + 0.18f * drystone_next(&draw);

			if (meters - at - wide < 0.10f)
			{
				wide = meters - at;
			}
			brick->x = start + at + 0.5f * wide;
			brick->y = 0.5f * (wall->row_top[row] + wall->row_top[row + 1]);
			brick->half_width = 0.5f * wide;
			brick->half_height = 0.5f * (wall->row_top[row + 1] - wall->row_top[row]);
			smithy_dress(brick, false, &draw);
			at += wide;
		}
	}
	wall->row_first[wall->rows] = wall->brick_count;
	for (int attempt = 0; attempt < 9000 && covered < share * meters * meters && wall->stone_count < SMITHY_MAX_STONES; attempt++)
	{
		// (the great ones while there is room for them)
		smithy_block_t *stone = &wall->stones[wall->stone_count];
		float most = attempt < 160 ? 0.215f : (attempt < 1200 ? 0.140f : 0.075f);
		float turn = 0.16f * (drystone_next(&draw) - 0.5f);
		bool room = true;

		stone->half_height = most * (0.62f + 0.38f * drystone_next(&draw));
		stone->half_width = stone->half_height * (1.15f + 1.15f * drystone_next(&draw));
		stone->x = drystone_next(&draw) * meters;
		stone->y = drystone_next(&draw) * meters;
		for (int i = 0; i < wall->stone_count && room; i++)
		{
			const smithy_block_t *other = &wall->stones[i];

			room = fabsf(wrap_difference(stone->x, other->x, meters)) > 0.97f * (stone->half_width + other->half_width)
				|| fabsf(wrap_difference(stone->y, other->y, meters)) > 0.97f * (stone->half_height + other->half_height);
		}
		if (!room)
		{
			continue;
		}
		for (int i = 0; i < SMITHY_STONE_SIDES; i++)
		{
			// Four sides, each a little out of true, and three corners knocked off
			int quarter = i < 4 ? i : (int)(drystone_next(&draw) * 3.999f);
			float angle = turn + 0.5f * PI_F * (float)quarter + 0.30f * (drystone_next(&draw) - 0.5f);
			float far_x;
			float far_y;

			if (i >= 4)
			{
				float to_corner = atan2f(stone->half_height, stone->half_width);

				angle = turn + (quarter == 0 ? 1.0f : (quarter == 1 ? -1.0f : (quarter == 2 ? 1.0f : -1.0f))) * (0.5f * PI_F - to_corner)
					+ (quarter >= 2 ? PI_F : 0.0f) + 0.55f * (drystone_next(&draw) - 0.5f);
			}
			stone->side_x[i] = cosf(angle);
			stone->side_y[i] = sinf(angle);
			far_x = fabsf(stone->side_x[i]) * stone->half_width;
			far_y = fabsf(stone->side_y[i]) * stone->half_height;
			stone->side_far[i] = i < 4 ? fmaxf(far_x, far_y) * (0.94f + 0.10f * drystone_next(&draw)) : (far_x + far_y) * (0.70f + 0.20f * drystone_next(&draw));
		}
		smithy_dress(stone, true, &draw);
		covered += 3.4f * stone->half_width * stone->half_height;
		wall->stone_count++;
	}
}

// How far inside its edge a point is (meters from its middle; below 0 out of it)
static float smithy_stone_inside(const smithy_block_t *stone, float from_x, float from_y)
{
	float inside = 1e9f;

	for (int i = 0; i < SMITHY_STONE_SIDES; i++)
	{
		// (the corners rounded a little: a smooth least)
		float side = stone->side_far[i] - from_x * stone->side_x[i] - from_y * stone->side_y[i];
		float blend = clamp_unit(0.5f + 0.5f * (inside - side) / 0.022f);

		inside = i == 0 ? side : mix_float(inside, side, blend) - 0.022f * blend * (1.0f - blend);
	}
	return inside;
}

static int smithy_period(float meters, float cell_meters)
{
	return (int)fmaxf(roundf(meters / cell_meters), 2.0f);
}

static bool make_smithy(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float meters = field->meters;
	float pixel = meters / (float)size;
	uint32_t seed = settings->seed * 977u + 11u;
	float soot_amount = settings->soot >= 0.0f ? settings->soot : 1.0f;
	float smear_amount = settings->smear >= 0.0f ? settings->smear : 1.0f;
	smithy_wall_t *wall = malloc(sizeof(smithy_wall_t));

	if (wall == NULL)
	{
		return false;
	}
	smithy_build(settings, meters, wall);
	printf("  %d stones, %d bricks\n", wall->stone_count, wall->brick_count);
#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			// The courses sag and the edges wander
			float wx = u * meters + 0.026f * tiling_fractal(u, v, smithy_period(meters, 0.42f), 2, 0.5f, seed + 1u)
				+ 0.007f * tiling_fractal(u, v, smithy_period(meters, 0.05f), 3, 0.55f, seed + 2u);
			float wy = v * meters + 0.046f * tiling_fractal(u, v, smithy_period(meters, 0.50f), 2, 0.5f, seed + 3u)
				+ 0.006f * tiling_fractal(u, v, smithy_period(meters, 0.05f), 3, 0.55f, seed + 4u);
			const smithy_block_t *block = &wall->bricks[0];
			float place_y = wy - floorf(wy / meters) * meters;
			float over = -1.0f;            // how far in the stone over it is, or how near the nearest
			float edge = 0.012f * tiling_fractal(u, v, smithy_period(meters, 0.09f), 3, 0.55f, seed + 17u);
			float from_y;
			float inside;
			int row = 0;
			int covering = -1;

			for (int i = 0; i < wall->stone_count; i++)
			{
				const smithy_block_t *stone = &wall->stones[i];
				float dx = wrap_difference(wx, stone->x, meters);
				float dy = wrap_difference(wy, stone->y, meters);

				if (fabsf(dx) < 1.35f * stone->half_width + 0.03f && fabsf(dy) < 1.35f * stone->half_height + 0.03f)
				{
					float in = smithy_stone_inside(stone, dx, dy) + edge;

					if (in > over)
					{
						over = in;
						covering = i;
					}
				}
			}
			if (over > 0.0f)
			{
				block = &wall->stones[covering];
				inside = over;
				from_y = wrap_difference(wy, block->y, meters);
			}
			else
			{
				float nearest = 1e9f;
				float from_x;
				float corner_x;
				float corner_y;
				float radius;

				while (row < wall->rows - 1 && place_y >= wall->row_top[row + 1])
				{
					row++;
				}
				for (int i = wall->row_first[row]; i < wall->row_first[row + 1]; i++)
				{
					float away = fabsf(wrap_difference(wx, wall->bricks[i].x, meters)) - wall->bricks[i].half_width;

					if (away < nearest)
					{
						nearest = away;
						block = &wall->bricks[i];
					}
				}
				from_x = wrap_difference(wx, block->x, meters);
				from_y = wrap_difference(wy, block->y, meters);
				radius = 0.010f + 0.014f * hash_unit(from_x > 0.0f ? 1 : 0, from_y > 0.0f ? 1 : 0, block->seed + 3u);
				corner_x = fabsf(from_x) - block->half_width + radius;
				corner_y = fabsf(from_y) - block->half_height + radius;
				inside = corner_x > 0.0f && corner_y > 0.0f ? radius - sqrtf(corner_x * corner_x + corner_y * corner_y)
					: fminf(block->half_width - fabsf(from_x), block->half_height - fabsf(from_y));
				inside = fminf(inside + 0.35f * edge, -over);
			}
			// The crust: ridges and crumbs of a few sizes
			float lumps = tiling_fractal(u, v, smithy_period(meters, 0.045f), 3, 0.6f, seed + 5u);
			float push = tiling_fractal(u, v, smithy_period(meters, 0.030f), 3, 0.6f, seed + 15u) * 0.012f / meters;
			float ridges = 1.0f - 2.6f * fabsf(tiling_fractal(u + push, v - 1.6f * push, smithy_period(meters, 0.028f), 4, 0.62f, seed + 6u));
			float grit = tiling_fractal(u, v, smithy_period(meters, 0.0055f), 3, 0.7f, seed + 7u);
			float cloud = tiling_fractal(u, v, smithy_period(meters, 0.16f), 4, 0.6f, seed + 8u);
			float streaky = stretched_noise(u, v, smithy_period(meters, 0.05f), smithy_period(meters, 0.012f), 3, seed + 9u);
			float rough = 0.50f * lumps + 0.75f * (ridges - 0.45f) + 0.60f * grit;
			float joint = 0.0045f + 0.003f * cloud + 0.004f * lumps;
			float solid = smooth_step(joint - 0.0022f, joint + 0.0030f, inside + 0.0022f * grit);
			// (here and there a joint fallen out, dark and deep)
			float open = smooth_step(0.12f, 0.45f, tiling_fractal(u, v, smithy_period(meters, 0.22f), 3, 0.5f, seed + 10u) + 0.25f * lumps + (block->stone && from_y > 0.0f ? 0.20f : 0.0f))
				* (1.0f - smooth_step(0.0005f, 0.0055f, fabsf(inside - 0.0012f) + 0.0030f * grit + 0.0030f * lumps));
			// (mortar lies on over the edges, and in films over the faces)
			float film = smear_amount * smooth_step(-0.10f, 0.50f, 1.1f * cloud + 0.60f * rough + 0.35f * (block->crust - 0.5f) + 0.50f * (1.0f - smooth_step(0.0f, 0.03f, inside)));
			float crusted = (block->stone ? 0.30f : 0.80f) * smooth_step(-0.35f, 0.45f, 0.8f * lumps + 0.9f * cloud + 0.5f * rough + 1.8f * (block->crust - 0.72f));
			float smoke = 1.30f * tiling_fractal(u, v, smithy_period(meters, 0.95f), 3, 0.45f, seed + 12u)
				+ 0.95f * stretched_noise(u, v, smithy_period(meters, 0.80f), smithy_period(meters, 0.26f), 3, seed + 13u);
			float soot = soot_amount * smooth_step(-0.42f, 0.50f, smoke + 0.24f * lumps + 0.22f * rough + 0.34f * (hash_unit(5, 0, block->seed) - 0.5f));
			float crumbs = smooth_step(0.30f, 0.62f, 0.75f * streaky + 0.45f * grit + 0.42f * ridges - 0.12f + 0.20f * (1.0f - smooth_step(0.0f, 0.012f, inside)));
			float warm = tiling_fractal(u, v, smithy_period(meters, 0.12f), 3, 0.55f, seed + 14u);
			float height;
			// (the crust thick in places, worn smooth in others)
			float worn = smooth_step(-0.35f, 0.35f, tiling_fractal(u, v, smithy_period(meters, 0.28f), 3, 0.55f, seed + 18u) + 0.5f * (hash_unit(6, 0, block->seed) - 0.5f));
			// (paler where the crust has come away)
			float pale = smooth_step(0.12f, 0.42f, tiling_fractal(u + push, v + push, smithy_period(meters, 0.10f), 4, 0.62f, seed + 16u) + 0.12f * rough);
			float tone = fmaxf(1.0f + (0.38f + 0.40f * worn) * rough + 0.24f * cloud, 0.32f);
			float own_shade = tiling_fractal(u, v, smithy_period(meters, 0.09f), 3, 0.6f, block->seed);

			for (int k = 0; k < 3; k++)
			{
				static const float mortar[3] = { 0.52f, 0.42f, 0.30f };
				static const float gray_crust[3] = { 0.44f, 0.37f, 0.30f };
				static const float ocher[3] = { 0.49f, 0.33f, 0.17f };
				static const float black[3] = { 0.185f, 0.168f, 0.150f };
				static const float crumb_warm[3] = { 0.66f, 0.38f, 0.19f };
				static const float crumb_pale[3] = { 0.66f, 0.58f, 0.47f };
				float face = block->color[k] * (1.0f + (block->stone ? 0.40f : 0.55f) * own_shade);
				float color;

				face = mix_float(face, gray_crust[k], crusted);
				face = mix_float(face, ocher[k], 0.34f * smooth_step(0.05f, 0.55f, warm + 0.3f * lumps));
				face = mix_float(face, mortar[k] * 0.94f, (block->stone ? 0.60f : 0.75f * smooth_step(0.10f, 0.70f, block->crust + 0.4f * cloud)) * film);
				color = mix_float(mortar[k] * 0.88f, face, solid) * tone;
				color = mix_float(color, crumb_pale[k] * tone, (block->stone ? 0.26f : 0.36f) * pale * (1.0f - 0.6f * soot));
				// (the smoke: a brown stain first, then the black)
				color *= 1.0f - (0.16f + 0.05f * (float)k) * soot;
				color = mix_float(color, black[k] * (1.0f + 0.60f * rough), 0.82f * soot);
				color = mix_float(color, ocher[k] * 0.62f, 0.34f * soot * smooth_step(0.10f, 0.45f, warm + 0.35f * streaky));
				color = mix_float(color, mix_float(crumb_warm[k], crumb_pale[k], smooth_step(-0.25f, 0.25f, cloud - warm + (block->stone ? 0.15f : 0.0f))), crumbs * (block->stone ? 0.42f + 0.22f * soot : 0.62f + 0.10f * soot));
				color *= 1.0f - 0.80f * open;
				field->color[index * 3 + k] = fmaxf(color, 0.02f);
			}
			height = solid * (0.0045f + block->proud * smooth_step(0.0f, block->stone ? 0.040f : 0.014f, inside)) + 0.0034f * lumps + (0.0016f + 0.0018f * worn) * ridges + 0.0010f * grit;
			height = mix_float(height, height * 0.6f + 0.0020f, 0.5f * film) - 0.011f * open + 0.0006f * crumbs;
			if (block->stone)
			{
				height += 0.0100f * own_shade * solid;
			}
			field->height[index] = height;
			field->roughness[index] = clamp_unit(0.90f + 0.05f * soot - 0.05f * solid * (1.0f - crusted));
		}
	}
	free(wall);
	shade_hollows(field, (int)fminf(fmaxf(0.006f / pixel, 2.0f), 8.0f), 0.006f, 0.55f);
	bake_light(field, settings->baked_light);
	sharpen_color(field, 1, 0.35f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// Granite in the hand (1 m): a rough split block's skin, for steps,
// padstones, millstones and boulders: its crystals grown into one another
// (feldspar white and pinkish, a few of them big; quartz gray and glassy;
// mica black, in flocks), each broken off at its own slant; the hollows a
// little grimy, rust about the mica. No joints and nothing that stands out:
// it repeats, and lies on small things from every side

typedef struct
{
	float color[3];
	float height;                      // meters
	float roughness;
} granite_point_t;

static granite_point_t granite_stone_sample(float u, float v, float meters, uint32_t seed)
{
	static const float white[3] = { 0.750f, 0.730f, 0.690f };
	static const float pink[3] = { 0.720f, 0.630f, 0.565f };
	static const float quartz[3] = { 0.500f, 0.488f, 0.470f };
	static const float mica[3] = { 0.150f, 0.145f, 0.145f };
	granite_point_t point;
	float push = 0.0032f / meters;
	float fine_push = 0.0011f / meters;
	float wander_u = push * tiling_fractal(u, v, smithy_period(meters, 0.007f), 2, 0.5f, seed + 1u) + fine_push * tiling_fractal(u, v, smithy_period(meters, 0.0018f), 2, 0.6f, seed + 2u);
	float wander_v = push * tiling_fractal(u, v, smithy_period(meters, 0.007f), 2, 0.5f, seed + 3u) + fine_push * tiling_fractal(u, v, smithy_period(meters, 0.0018f), 2, 0.6f, seed + 4u);
	cells_t crystal = tiling_cells(u + wander_u, v + wander_v, smithy_period(meters, 0.0052f), 0.95f, seed + 5u);
	cells_t great = tiling_cells(u + 0.7f * wander_u, v + 0.7f * wander_v, smithy_period(meters, 0.021f), 0.90f, seed + 6u);
	cells_t flake = tiling_cells(u + 0.6f * wander_v, v + 0.6f * wander_u, smithy_period(meters, 0.0046f), 0.95f, seed + 7u);
	float flock = tiling_fractal(u, v, smithy_period(meters, 0.022f), 3, 0.55f, seed + 8u);
	float broad = tiling_fractal(u, v, smithy_period(meters, 0.20f), 3, 0.5f, seed + 9u);
	float pick = hash_unit(crystal.cell_x, crystal.cell_y, seed + 10u) + 0.10f * broad;
	float shade = 0.86f + 0.28f * hash_unit(crystal.cell_x, crystal.cell_y, seed + 11u);
	float slant_x = hash_unit(crystal.cell_x, crystal.cell_y, seed + 12u) - 0.5f;
	float slant_y = hash_unit(crystal.cell_x, crystal.cell_y, seed + 13u) - 0.5f;
	float slant = (crystal.from_x * slant_x + crystal.from_y * slant_y) * 0.0024f;
	float cloudy = tiling_fractal(u, v, smithy_period(meters, 0.0030f), 3, 0.6f, seed + 14u);
	float seam = 1.0f - smooth_step(0.0f, 0.14f, crystal.second - crystal.nearest);
	const float *mineral = pick < 0.36f ? white : (pick < 0.68f ? quartz : pink);
	bool glassy = mineral == quartz;
	float lie = 2.0f * PI_F * hash_unit(great.cell_x, great.cell_y, seed + 15u);
	float great_x = great.from_x * cosf(lie) + great.from_y * sinf(lie);
	float great_y = -great.from_x * sinf(lie) + great.from_y * cosf(lie);
	float great_in = 0.0f;
	float flake_lie = 2.0f * PI_F * hash_unit(flake.cell_x, flake.cell_y, seed + 16u);
	float flake_x = flake.from_x * cosf(flake_lie) + flake.from_y * sinf(flake_lie);
	float flake_y = -flake.from_x * sinf(flake_lie) + flake.from_y * cosf(flake_lie);
	float dark = 0.0f;
	// The break: scallops a few centimeters over, crumbled at their edges
	float swell = tiling_fractal(u, v, smithy_period(meters, 0.11f), 3, 0.5f, seed + 17u);
	float scallop = fabsf(tiling_fractal(u, v, smithy_period(meters, 0.050f), 4, 0.55f, seed + 18u));
	float hollow;
	float rust;

	for (int k = 0; k < 3; k++)
	{
		point.color[k] = mineral[k] * shade * (1.0f + (glassy ? 0.16f : 0.09f) * cloudy) * (1.0f - 0.14f * seam);
	}
	point.roughness = glassy ? 0.56f : 0.80f;
	point.height = slant + (glassy ? -0.00012f : 0.00012f) - 0.00022f * seam;
	// The great feldspars: blocky, with a paler rim
	if (hash_unit(great.cell_x, great.cell_y, seed + 19u) < 0.20f)
	{
		float size = 0.24f + 0.17f * hash_unit(great.cell_x, great.cell_y, seed + 20u);
		float out = fmaxf(fabsf(great_x) / size, fabsf(great_y) / (size * (0.50f + 0.35f * hash_unit(great.cell_x, great.cell_y, seed + 21u))));
		float own = 0.92f + 0.16f * hash_unit(great.cell_x, great.cell_y, seed + 22u);
		float rim = smooth_step(0.70f, 0.95f, out);

		great_in = 1.0f - smooth_step(0.96f, 1.04f, out);
		for (int k = 0; k < 3; k++)
		{
			float face = mix_float(pink[k], white[k], 0.35f + 0.5f * rim) * 1.04f * own * (1.0f + 0.07f * cloudy);

			point.color[k] = mix_float(point.color[k], face, great_in);
		}
		point.height = mix_float(point.height, 0.00025f + 0.0011f * (great_x * (hash_unit(great.cell_x, great.cell_y, seed + 23u) - 0.5f)), great_in);
		point.roughness = mix_float(point.roughness, 0.74f, great_in);
	}
	// The mica's flakes, many together or hardly any
	if (hash_unit(flake.cell_x, flake.cell_y, seed + 24u) < 0.07f + 0.62f * smooth_step(0.02f, 0.45f, flock))
	{
		float size = 0.32f + 0.42f * hash_unit(flake.cell_x, flake.cell_y, seed + 25u);
		float out = sqrtf(flake_x * flake_x + 2.6f * flake_y * flake_y) / size;

		dark = (1.0f - smooth_step(0.80f, 1.05f, out)) * (1.0f - 0.80f * great_in);
	}
	for (int k = 0; k < 3; k++)
	{
		point.color[k] = mix_float(point.color[k], mica[k] * (0.80f + 0.7f * hash_unit(flake.cell_x, flake.cell_y, seed + 26u)), 0.93f * dark);
	}
	point.roughness = mix_float(point.roughness, 0.50f, dark);
	point.height -= 0.00025f * dark;
	// What the weather did: a dull gray skin, thicker in the hollows; rust
	hollow = smooth_step(0.10f, -0.35f, swell + 1.4f * scallop - 0.35f);
	rust = smooth_step(0.10f, 0.55f, tiling_fractal(u, v, smithy_period(meters, 0.13f), 4, 0.6f, seed + 27u) + 0.35f * flock);
	for (int k = 0; k < 3; k++)
	{
		static const float skin[3] = { 0.470f, 0.455f, 0.425f };
		static const float rusty[3] = { 1.00f, 0.86f, 0.70f };

		point.color[k] = mix_float(point.color[k], skin[k], 0.24f + 0.12f * hollow);
		point.color[k] *= mix_float(1.0f, rusty[k], 0.42f * rust) * (1.0f + 0.07f * broad) * (1.0f - 0.10f * hollow);
	}
	point.roughness = clamp_unit(point.roughness + 0.08f + 0.10f * hollow);
	point.height += 0.0065f * swell + 0.0050f * scallop + 0.0003f * cloudy;
	return point;
}

static bool make_granite_stone(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	uint32_t seed = settings->seed * 1361u + 71u;

#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			int index = y * size + x;

			field->height[index] = 0.0f;
			field->roughness[index] = 0.0f;
			field->color[index * 3 + 0] = 0.0f;
			field->color[index * 3 + 1] = 0.0f;
			field->color[index * 3 + 2] = 0.0f;
			for (int s = 0; s < 4; s++)
			{
				granite_point_t point = granite_stone_sample(((float)x + 0.25f + 0.5f * (float)(s & 1)) / (float)size,
					((float)y + 0.25f + 0.5f * (float)(s >> 1)) / (float)size, field->meters, seed);

				field->height[index] += 0.25f * point.height;
				field->roughness[index] += 0.25f * point.roughness;
				for (int k = 0; k < 3; k++)
				{
					field->color[index * 3 + k] += 0.25f * point.color[k];
				}
			}
		}
	}
	shade_hollows(field, 4, 0.002f, 0.35f);
	bake_light(field, settings->baked_light * 0.6f);
	match_average(field, settings->color);
	return true;
}

// ---------------------------------------------------------------------------
// The scattered stones' own textures (the ones lying about, up to some
// thirty centimeters: not a rock face's, whose relief is as big as they
// are): one picture a kind of stone, each a stone's width of its surface,
// its grain, pits, bands and cracks alone; their shape is the mesh's. All
// the same size, to be the layers of one texture array

typedef struct
{
	const char *name;                  // NAME_name.png
	float color[3];                    // on average
	void (*sample)(float u, float v, float meters, uint32_t seed, float *height_out, float color_out[3], float *roughness_out);
} pebble_kind_t;

// How many cells of so many meters go across the picture
static int pebble_period(float meters, float cell_meters)
{
	return (int)fmaxf(roundf(meters / cell_meters), 2.0f);
}

// Blotches with no grain of the lattice left in them: the place read is
// itself pushed about by a finer noise
static float pebble_blotches(float u, float v, float meters, float cell_meters, uint32_t seed)
{
	int period = pebble_period(meters, cell_meters);
	float push = 0.6f / (float)period;

	return tiling_fractal(u + push * tiling_fractal(u, v, period + 1, 3, 0.6f, seed + 1u),
		v + push * tiling_fractal(u, v, period + 1, 3, 0.6f, seed + 2u), period, 4, 0.55f, seed);
}

static void pebble_tone(float color[3], float factor)
{
	for (int k = 0; k < 3; k++)
	{
		color[k] *= factor;
	}
}

// Pits here and there (0 none .. 1 a pit's bottom), none quite round: one in
// so many of the cells (share), of their own sizes and depths
static float pebble_pits(float u, float v, int cells, float share, float radius, uint32_t seed)
{
	float wander = 0.55f / (float)cells;
	cells_t cell = tiling_cells(u + wander * tiling_fractal(u, v, cells * 2, 2, 0.6f, seed + 8u),
		v + wander * tiling_fractal(u, v, cells * 2, 2, 0.6f, seed + 9u), cells, 0.9f, seed);
	float own = hash_unit(cell.cell_x, cell.cell_y, seed + 5u);
	float size = hash_unit(cell.cell_x, cell.cell_y, seed + 6u);
	float reach = radius * (0.3f + 0.7f * size * size);
	float depth = 0.35f + 0.65f * hash_unit(cell.cell_x, cell.cell_y, seed + 7u);

	return own < share ? depth * (1.0f - smooth_step(reach * 0.3f, reach, cell.nearest)) : 0.0f;
}

// Thin cracks (0 .. 1 in one): where a noise goes through zero, only in places
static float pebble_cracks(float u, float v, float meters, float cell_meters, float width, uint32_t seed)
{
	float line = fabsf(tiling_fractal(u, v, pebble_period(meters, cell_meters), 3, 0.5f, seed));
	float here = smooth_step(0.05f, 0.35f, tiling_fractal(u, v, pebble_period(meters, 0.1f), 2, 0.5f, seed + 3u));

	return (1.0f - smooth_step(0.0f, width, line)) * here;
}

// Granite: crystals of a few millimeters, pale, gray and black
static void pebble_granite(float u, float v, float meters, uint32_t seed, float *height_out, float color_out[3], float *roughness_out)
{
	static const float crystals[4][3] = { { 0.54f, 0.52f, 0.48f }, { 0.46f, 0.455f, 0.44f }, { 0.31f, 0.30f, 0.285f }, { 0.52f, 0.47f, 0.42f } };
	float wander = 0.004f * tiling_fractal(u, v, pebble_period(meters, 0.006f), 2, 0.5f, seed + 1u) / meters * 0.5f;
	cells_t cell = tiling_cells(u + wander, v - wander, pebble_period(meters, 0.003f), 0.95f, seed + 2u);
	float pick = hash_unit(cell.cell_x, cell.cell_y, seed + 3u);
	int which = pick < 0.45f ? 0 : (pick < 0.76f ? 1 : (pick < 0.90f ? 2 : 3));
	float tone = (0.88f + 0.24f * hash_unit(cell.cell_x, cell.cell_y, seed + 4u)) * (1.0f + 0.14f * tiling_fractal(u, v, pebble_period(meters, 0.09f), 3, 0.5f, seed + 5u));

	memcpy(color_out, crystals[which], sizeof(crystals[which]));
	pebble_tone(color_out, tone * (1.0f - 0.35f * pebble_cracks(u, v, meters, 0.13f, 0.02f, seed + 6u)));
	*height_out = 0.00025f * (hash_unit(cell.cell_x, cell.cell_y, seed + 7u) - (which == 2 ? 0.8f : 0.0f));
	*roughness_out = which == 1 ? 0.7f : 0.85f;
}

// Limestone: pale and yellowish, cloudy, pitted by the rain, a few cracks
static void pebble_limestone(float u, float v, float meters, uint32_t seed, float *height_out, float color_out[3], float *roughness_out)
{
	static const float pale[3] = { 0.68f, 0.63f, 0.52f };
	static const float ocher[3] = { 0.54f, 0.47f, 0.37f };
	float clouds = tiling_fractal(u, v, pebble_period(meters, 0.07f), 4, 0.55f, seed + 1u);
	float grain = tiling_fractal(u, v, pebble_period(meters, 0.004f), 2, 0.6f, seed + 2u);
	float pits = fmaxf(pebble_pits(u, v, pebble_period(meters, 0.013f), 0.35f, 0.33f, seed + 3u), 0.7f * pebble_pits(u, v, pebble_period(meters, 0.006f), 0.3f, 0.36f, seed + 9u));
	float cracks = pebble_cracks(u, v, meters, 0.11f, 0.022f, seed + 4u);

	for (int k = 0; k < 3; k++)
	{
		color_out[k] = mix_float(pale[k], ocher[k], smooth_step(-0.25f, 0.55f, clouds));
	}
	pebble_tone(color_out, (1.0f + 0.10f * grain) * (1.0f - 0.38f * pits) * (1.0f - 0.4f * cracks));
	*height_out = -0.0011f * pits - 0.0007f * cracks + 0.0002f * grain;
	*roughness_out = 0.92f;
}

// Sandstone: brown, mottled and rusty, sandy, its beds barely seen
static void pebble_sandstone(float u, float v, float meters, uint32_t seed, float *height_out, float color_out[3], float *roughness_out)
{
	static const float light[3] = { 0.60f, 0.48f, 0.34f };
	static const float dark[3] = { 0.42f, 0.30f, 0.20f };
	static const float rust[3] = { 0.47f, 0.32f, 0.21f };
	float bend = v + 0.03f * tiling_fractal(u, v, 2, 2, 0.5f, seed + 1u);
	float mottle = pebble_blotches(u, v, meters, 0.035f, seed + 50u);
	float beds = 0.4f * stretched_noise(u, bend, 2, pebble_period(meters, 0.012f), 3, seed + 2u) + 0.75f * mottle;
	float grain = 2.0f * hash_unit((int)(u * meters / 0.0008f), (int)(v * meters / 0.0008f), seed + 3u) - 1.0f;
	float stain = smooth_step(0.15f, 0.55f, tiling_fractal(u, bend, pebble_period(meters, 0.12f), 3, 0.5f, seed + 4u));

	for (int k = 0; k < 3; k++)
	{
		color_out[k] = mix_float(mix_float(light[k], dark[k], smooth_step(-0.4f, 0.45f, beds)), rust[k], 0.55f * stain);
	}
	pebble_tone(color_out, 1.0f + 0.24f * grain);
	*height_out = -0.0008f * smooth_step(0.0f, 0.5f, beds) + 0.00025f * grain;
	*roughness_out = 0.95f;
}

// Basalt: dark and dense, the gas's bubbles left in it, a rusty bloom
static void pebble_basalt(float u, float v, float meters, uint32_t seed, float *height_out, float color_out[3], float *roughness_out)
{
	static const float fresh[3] = { 0.265f, 0.265f, 0.27f };
	static const float weathered[3] = { 0.36f, 0.32f, 0.275f };
	float clouds = tiling_fractal(u, v, pebble_period(meters, 0.08f), 4, 0.55f, seed + 1u);
	float grain = tiling_fractal(u, v, pebble_period(meters, 0.003f), 2, 0.6f, seed + 2u);
	float dense = smooth_step(-0.3f, 0.4f, tiling_fractal(u, v, pebble_period(meters, 0.1f), 2, 0.5f, seed + 8u));
	float bubbles = fmaxf(pebble_pits(u, v, pebble_period(meters, 0.009f), 0.15f + 0.45f * dense, 0.36f, seed + 3u),
		pebble_pits(u, v, pebble_period(meters, 0.005f), 0.1f + 0.35f * dense, 0.36f, seed + 11u));

	for (int k = 0; k < 3; k++)
	{
		color_out[k] = mix_float(fresh[k], weathered[k], smooth_step(-0.3f, 0.5f, clouds));
	}
	pebble_tone(color_out, (1.0f + 0.14f * grain) * (1.0f - 0.5f * bubbles));
	*height_out = -0.0012f * bubbles + 0.0002f * grain;
	*roughness_out = 0.85f;
}

// Schist: leaves of rock a millimeter or two thick, gray and greenish,
// glinting, white quartz between some
static void pebble_schist(float u, float v, float meters, uint32_t seed, float *height_out, float color_out[3], float *roughness_out)
{
	static const float gray[3] = { 0.42f, 0.43f, 0.41f };
	static const float dark[3] = { 0.31f, 0.32f, 0.305f };
	static const float quartz[3] = { 0.66f, 0.64f, 0.59f };
	float bend = v + 0.035f * tiling_fractal(u, v, 3, 2, 0.5f, seed + 1u);
	float leaves = stretched_noise(u, bend, 4, pebble_period(meters, 0.005f), 3, seed + 2u);
	float broad = stretched_noise(u, bend, 2, pebble_period(meters, 0.03f), 2, seed + 3u);
	float mottle = pebble_blotches(u, v, meters, 0.028f, seed + 50u);
	float vein = smooth_step(0.46f, 0.6f, stretched_noise(u, bend, 2, pebble_period(meters, 0.02f), 2, seed + 4u));

	for (int k = 0; k < 3; k++)
	{
		color_out[k] = mix_float(mix_float(gray[k], dark[k], smooth_step(-0.45f, 0.5f, 0.6f * leaves + 0.4f * broad + 0.7f * mottle)), quartz[k], 0.8f * vein);
	}
	pebble_tone(color_out, 1.0f + 0.1f * broad);
	*height_out = -0.0009f * smooth_step(-0.1f, 0.4f, leaves + 0.5f * mottle) + 0.0006f * vein;
	*roughness_out = 0.68f;
}

// An old gray stone grown over: lichen in rounds, gray green and here and
// there orange, moss in the hollows
static void pebble_mossy(float u, float v, float meters, uint32_t seed, float *height_out, float color_out[3], float *roughness_out)
{
	static const float moss[3] = { 0.235f, 0.25f, 0.14f };
	float ragged = tiling_fractal(u, v, pebble_period(meters, 0.012f), 3, 0.6f, seed + 21u);
	float cushion = tiling_fractal(u, v, pebble_period(meters, 0.0035f), 2, 0.6f, seed + 22u);
	float grown = smooth_step(0.10f, 0.24f, pebble_blotches(u, v, meters, 0.045f, seed + 23u) + 0.12f * ragged);

	pebble_granite(u, v, meters, seed, height_out, color_out, roughness_out);
	for (int k = 0; k < 3; k++)
	{
		color_out[k] = mix_float(color_out[k], 0.36f, 0.5f) * 0.92f;
	}
	for (int layer = 0; layer < 2; layer++)
	{
		static const float lichen[2][3] = { { 0.47f, 0.49f, 0.41f }, { 0.50f, 0.38f, 0.19f } };
		cells_t cell = tiling_cells(u + 0.035f * tiling_fractal(u, v, 12, 3, 0.6f, seed + 41u), v + 0.035f * tiling_fractal(u, v, 12, 3, 0.6f, seed + 43u),
			pebble_period(meters, layer == 0 ? 0.034f : 0.03f), 0.95f, seed + 31u + 7u * (uint32_t)layer);
		float radius = 0.22f + 0.26f * hash_unit(cell.cell_x, cell.cell_y, seed + 33u);
		float round = (1.0f - smooth_step(radius - 0.12f, radius, cell.nearest + 0.4f * ragged)) * smooth_step(-0.5f, 0.1f, cushion + ragged);
		float rim = 0.8f + 0.35f * smooth_step(radius * 0.5f, radius, cell.nearest);

		if (hash_unit(cell.cell_x, cell.cell_y, seed + 34u + (uint32_t)layer) > (layer == 0 ? 0.6f : 0.1f))
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			color_out[k] = mix_float(color_out[k], lichen[layer][k] * rim * (1.0f + 0.2f * cushion), (layer == 0 ? 0.75f : 0.6f) * round);
		}
		*height_out += 0.0004f * round;
	}
	for (int k = 0; k < 3; k++)
	{
		color_out[k] = mix_float(color_out[k], moss[k] * (1.0f + 0.55f * cushion), grown);
	}
	*height_out += grown * (0.0014f + 0.0012f * cushion);
	*roughness_out = mix_float(0.9f, 1.0f, grown);
}

static const pebble_kind_t pebble_kinds[] =
{
	{ "granite", { 0.40f, 0.385f, 0.36f }, pebble_granite },
	{ "limestone", { 0.475f, 0.435f, 0.36f }, pebble_limestone },
	{ "sandstone", { 0.405f, 0.33f, 0.255f }, pebble_sandstone },
	{ "basalt", { 0.27f, 0.255f, 0.24f }, pebble_basalt },
	{ "schist", { 0.35f, 0.35f, 0.33f }, pebble_schist },
	{ "mossy", { 0.315f, 0.315f, 0.245f }, pebble_mossy },
};

// Writes them all (only: a kind's name alone; NULL: every one), NAME_granite,
// NAME_limestone...: each worked out finer than it is written and averaged,
// a crystal being about a pixel of so small a picture
static bool write_pebbles(const texture_settings_t *settings, const char *data_directory, const char *name, const char *only)
{
	const int finer = 4;
	bool found = false;

	for (size_t which = 0; which < sizeof(pebble_kinds) / sizeof(pebble_kinds[0]); which++)
	{
		const pebble_kind_t *pebble = &pebble_kinds[which];
		field_t field;
		char file_name[256];
		bool written;

		if (only != NULL && strcmp(only, pebble->name) != 0)
		{
			continue;
		}
		found = true;
		if (!field_create(&field, settings->size, settings->meters))
		{
			return false;
		}
#pragma omp parallel for schedule(static)
		for (int y = 0; y < field.size; y++)
		{
			for (int x = 0; x < field.size; x++)
			{
				float sums[5] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
				int index = y * field.size + x;

				for (int i = 0; i < finer * finer; i++)
				{
					float height;
					float roughness;
					float color[3];

					pebble->sample(((float)x + ((float)(i % finer) + 0.5f) / (float)finer) / (float)field.size,
						((float)y + ((float)(i / finer) + 0.5f) / (float)finer) / (float)field.size, field.meters,
						settings->seed + 6000u + 100u * (uint32_t)which, &height, color, &roughness);
					for (int k = 0; k < 3; k++)
					{
						sums[k] += color[k];
					}
					sums[3] += height;
					sums[4] += roughness;
				}
				for (int k = 0; k < 3; k++)
				{
					field.color[index * 3 + k] = sums[k] / (float)(finer * finer);
				}
				field.height[index] = sums[3] / (float)(finer * finer);
				field.roughness[index] = sums[4] / (float)(finer * finer);
			}
		}
		bake_light(&field, settings->baked_light * 0.6f);
		match_average(&field, settings->color_given ? settings->color : pebble->color);
		snprintf(file_name, sizeof(file_name), "%s_%s", name, pebble->name);
		written = write_field(&field, data_directory, file_name, settings->write_height, true, false, false);
		field_destroy(&field);
		if (!written)
		{
			return false;
		}
	}
	return found;
}

// ---------------------------------------------------------------------------
// The meadow's ground: bare earth and, made on the very same earth (the same
// seed: the same clods and stones in the same places), turf under tall
// grass. Shown one beside the other by the terrain, one goes into the other
// without a seam (engine/scatter_test.h)

// One broken stone, half in the ground: what is under a few planes, two or
// three gently sloping ones over it and steep ones round it, seen from above
// (a pebble rounded as a sweet is what a photograph never has). x, y, radius
// in pixels, high in meters
static void splat_broken_stone(field_t *field, float x, float y, float radius, float high, const float color[3], uint32_t seed)
{
	enum
	{
		SIDES = 7,
		TOPS = 3
	};
	float normal_x[SIDES + TOPS];
	float normal_y[SIDES + TOPS];
	float level[SIDES + TOPS];
	float tone[SIDES + TOPS];
	int size = field->size;
	float reach = radius * 1.2f + 2.0f;
	float turn = hash_unit(0, 1, seed) * PI_F;
	float narrow = 0.55f + 0.4f * hash_unit(0, 2, seed);
	float pixel_meters = field->meters / (float)size;
	float base = 0.0f;

	// (height as a share of high, falling along each plane's normal)
	for (int i = 0; i < SIDES + TOPS; i++)
	{
		float angle = i < SIDES ? ((float)i + 0.9f * hash_unit(i, 3, seed)) / (float)SIDES * 2.0f * PI_F : hash_unit(i, 3, seed) * 2.0f * PI_F;
		float steep = i < SIDES ? 2.2f + 2.6f * hash_unit(i, 4, seed) : 0.15f + 0.55f * hash_unit(i, 4, seed);

		normal_x[i] = cosf(angle) * steep;
		normal_y[i] = sinf(angle) * steep;
		level[i] = i < SIDES ? steep * (0.72f + 0.28f * hash_unit(i, 5, seed)) : 0.8f + 0.35f * hash_unit(i, 5, seed);
		tone[i] = 0.90f + 0.2f * hash_unit(i, 6, seed);
	}
	// What it lies on: the ground round about, not the clod under its middle
	for (int i = 0; i < 8; i++)
	{
		float angle = (float)i * PI_F / 4.0f;

		base += field->height[wrap_index((int)floorf(y + sinf(angle) * radius), size) * size + wrap_index((int)floorf(x + cosf(angle) * radius), size)] / 8.0f;
	}
	for (int py = (int)floorf(y - reach); py <= (int)ceilf(y + reach); py++)
	{
		for (int px = (int)floorf(x - reach); px <= (int)ceilf(x + reach); px++)
		{
			float dx = ((float)px + 0.5f - x) / radius;
			float dy = ((float)py + 0.5f - y) / radius;
			float along = dx * cosf(turn) + dy * sinf(turn);
			float across = (-dx * sinf(turn) + dy * cosf(turn)) / narrow;
			int index = wrap_index(py, size) * size + wrap_index(px, size);
			float top = 9.0f;
			float height;
			float cover;
			float grain;
			int lowest = 0;

			for (int i = 0; i < SIDES + TOPS; i++)
			{
				float here = level[i] - normal_x[i] * along - normal_y[i] * across;

				if (here < top)
				{
					top = here;
					lowest = i;
				}
			}
			height = base + (top * 0.85f - 0.25f) * high;
			// (where it comes out of the earth, as the earth lies there)
			cover = smooth_step(-0.4f, 0.4f, (height - field->height[index]) / (fmaxf(high / radius, 0.2f) * pixel_meters));
			if (top <= 0.0f || cover <= 0.0f)
			{
				continue;
			}
			grain = 0.9f + 0.2f * hash_unit(px, py, seed + 11u);
			field->height[index] = mix_float(field->height[index], height, cover);
			for (int k = 0; k < 3; k++)
			{
				field->color[index * 3 + k] = mix_float(field->color[index * 3 + k], color[k] * tone[lowest] * grain, cover);
			}
			field->roughness[index] = mix_float(field->roughness[index], 0.8f, cover);
		}
	}
}

// The kinds of stones (pebble_kinds' numbers) lying on a meadow's earth, on
// a dry land's: one as often as it is in it
static const int meadow_stones[5] = { 0, 1, 2, 3, 4 };
static const int arid_stones[8] = { 2, 2, 2, 2, 2, 3, 3, 1 };
static const float plain_tint[3] = { 1.0f, 1.0f, 1.0f };
static const float red_tint[3] = { 1.22f, 0.95f, 0.84f };

// Broken stones over a ground, of the kinds that lie about on it, up to some
// seven centimeters, in heaps: tried so many a square meter. tint: their
// colors times this
static void strew_stones(const texture_settings_t *settings, field_t *field, const float earth[3], float a_square_meter, const int *kinds, int kind_count,
	const float tint[3])
{
	uint32_t seed = settings->seed + 9100u;
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	int stones = (int)(field->meters * field->meters * a_square_meter);

	for (int i = 0; i < stones; i++)
	{
		const pebble_kind_t *kind = &pebble_kinds[kinds[(int)(hash_unit(i, 0, seed) * ((float)kind_count - 0.01f))]];
		float u = hash_unit(i, 1, seed);
		float v = hash_unit(i, 2, seed);
		float heap = smooth_step(-0.2f, 0.45f, tiling_fractal(u, v, pebble_period(field->meters, 0.4f), 3, 0.55f, settings->seed + 9101u));
		float radius = 0.0030f / powf(1.0f - 0.965f * hash_unit(i, 3, seed), 0.72f);
		float dirty = 0.25f + 0.4f * hash_unit(i, 4, seed);
		float light = 0.8f + 0.35f * hash_unit(i, 5, seed);
		float color[3];

		if (hash_unit(i, 6, seed) > 0.25f + 0.75f * heap)
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			color[k] = mix_float(kind->color[k] * tint[k] * light, earth[k], dirty);
		}
		splat_broken_stone(field, u * (float)size, v * (float)size, radius / pixel_meters, radius * (0.55f + 0.4f * hash_unit(i, 7, seed)), color,
			seed + 13u * (uint32_t)i);
	}
}

// Bare earth, crumbled: clods here and there, crumbs of every size, dust
// settled pale on what stands up, damp and dark in the hollows; broken
// stones of the kinds that lie about on it (pebble_kinds) up to some seven
// centimeters, in heaps; a few dead stalks. tone: how light it is under them
static void lay_earth(const texture_settings_t *settings, field_t *field, const float earth[3], float stones_times)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float area = field->meters * field->meters;

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			static const float clod_meters[4] = { 0.052f, 0.027f, 0.013f, 0.0065f };
			static const float clod_share[4] = { 0.16f, 0.34f, 0.5f, 0.62f };
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float roll = tiling_fractal(u, v, pebble_period(field->meters, 0.45f), 5, 0.55f, settings->seed + 9001u);
			float crumbled = tiling_fractal(u, v, pebble_period(field->meters, 0.02f), 4, 0.68f, settings->seed + 9003u);
			float loose = smooth_step(-0.35f, 0.4f, tiling_fractal(u, v, pebble_period(field->meters, 0.3f), 3, 0.55f, settings->seed + 9005u));
			float damp = smooth_step(-0.1f, 0.5f, tiling_fractal(u, v, pebble_period(field->meters, 0.22f), 4, 0.6f, settings->seed + 9007u) - 0.35f * roll);
			float height = 0.010f * roll + 0.0022f * crumbled;
			float raised = 0.0f;
			float tone;
			float dust;

			for (int i = 0; i < 4; i++)
			{
				int cells = pebble_period(field->meters, clod_meters[i]);
				float push = 0.45f / (float)cells;
				float ragged = tiling_fractal(u, v, cells * 2, 3, 0.65f, settings->seed + 9011u + (uint32_t)i);
				float lump_size;
				float lump = lumps(u + push * ragged, v + push * tiling_fractal(u, v, cells * 2, 3, 0.65f, settings->seed + 9021u + (uint32_t)i), cells,
					clod_share[i] * (0.35f + 0.9f * loose), 0.16f * ragged, settings->seed + 9031u + 10u * (uint32_t)i, &lump_size);

				height += lump * clod_meters[i] * 0.20f;
				raised += lump * (0.34f - 0.05f * (float)i);
			}
			dust = smooth_step(0.0f, 0.9f, raised + 0.35f * crumbled);
			tone = (0.86f + 0.30f * dust) * (1.0f + 0.16f * crumbled) * (1.0f - 0.10f * damp);
			field->height[index] = height;
			field->color[index * 3 + 0] = earth[0] * tone;
			field->color[index * 3 + 1] = earth[1] * tone * (1.0f + 0.03f * dust - 0.02f * damp);
			field->color[index * 3 + 2] = earth[2] * tone * (1.0f + 0.10f * dust - 0.05f * damp);
			field->roughness[index] = 0.96f - 0.12f * damp;
		}
	}
	strew_stones(settings, field, earth, 1100.0f * stones_times, meadow_stones, 5, plain_tint);
	{
		uint32_t seed = settings->seed + 9200u;
		int stalks = (int)(area * 130.0f);

		for (int i = 0; i < stalks; i++)
		{
			float length = (0.006f + 0.028f * hash_unit(i, 2, seed)) / pixel_meters;
			bool straw = hash_unit(i, 5, seed) < 0.45f;
			float shade = straw ? 1.15f + 0.25f * hash_unit(i, 3, seed) : 0.45f + 0.25f * hash_unit(i, 3, seed);
			float color[3] = { earth[0] * shade * 1.05f, earth[1] * shade * 1.05f, earth[2] * shade * (straw ? 0.95f : 0.9f) };

			splat_dome(field, hash_unit(i, 0, seed) * (float)size, hash_unit(i, 1, seed) * (float)size, length * 0.5f, fmaxf(0.0009f / pixel_meters, 0.7f),
				hash_unit(i, 4, seed) * PI_F, 0.0009f, 0.3f, color, 0.3f, 0.92f);
		}
	}
}

// A dry land's red earth (the US Southwest's): fine and sandy, blown smooth,
// a thin crust on it broken into plates where the last rain stood, grit all
// over, broken red sandstone and dark basalt lying loose on it in heaps, a
// few bleached stalks. Nothing damp
static bool make_arid(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float pixel_meters = field->meters / (float)size;
	float area = field->meters * field->meters;

#pragma omp parallel for schedule(static)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			int index = y * size + x;
			float roll = tiling_fractal(u, v, pebble_period(field->meters, 0.45f), 5, 0.5f, settings->seed + 9301u);
			float sandy = tiling_fractal(u, v, pebble_period(field->meters, 0.016f), 4, 0.72f, settings->seed + 9303u);
			float drift = tiling_fractal(u, v, pebble_period(field->meters, 0.27f), 4, 0.55f, settings->seed + 9305u);
			// (the crust in the low places, its cracks narrower towards its sides)
			float crust = smooth_step(0.06f, 0.42f, tiling_fractal(u, v, pebble_period(field->meters, 0.33f), 4, 0.6f, settings->seed + 9307u) - 0.2f * roll);
			int plates = pebble_period(field->meters, 0.075f);
			float push = 0.30f / (float)plates;
			float edge = tiling_cell_edge(u + push * tiling_fractal(u, v, plates * 2, 3, 0.45f, settings->seed + 9309u),
				v + push * tiling_fractal(u, v, plates * 2, 3, 0.45f, settings->seed + 9311u), plates, 0.9f, settings->seed + 9313u, NULL, NULL) * field->meters / (float)plates;
			float crack = crust * (1.0f - smooth_step(0.0003f, 0.0010f + 0.0020f * crust, edge));
			float curl = crust * smooth_step(0.018f, 0.002f, edge) * (1.0f - crack);
			int grits = pebble_period(field->meters, 0.0075f);
			float grit_size;
			float grit = lumps(u, v, grits, 0.40f * (1.0f - 0.7f * crust), 0.1f * sandy, settings->seed + 9315u, &grit_size);
			float grit_tone = hash_unit((int)(u * (float)grits), (int)(v * (float)grits), settings->seed + 9317u) - 0.5f;
			float dust = smooth_step(-0.3f, 0.5f, drift);
			float tone = (0.94f + 0.13f * dust) * (1.0f + 0.13f * sandy * (1.0f - 0.6f * crust)) * (1.0f + grit * 0.30f * grit_tone) * (1.0f + 0.07f * curl)
				* (1.0f - 0.30f * crack);

			field->height[index] = 0.008f * roll + 0.0012f * sandy * (1.0f - 0.6f * crust) + grit * 0.0010f + 0.0015f * curl - 0.004f * crack;
			field->color[index * 3 + 0] = settings->color[0] * tone;
			field->color[index * 3 + 1] = settings->color[1] * tone * (1.0f + 0.07f * dust + 0.05f * crust);
			field->color[index * 3 + 2] = settings->color[2] * tone * (1.0f + 0.14f * dust + 0.12f * crust);
			field->roughness[index] = 0.96f - 0.06f * crust;
		}
	}
	strew_stones(settings, field, settings->color, 1500.0f, arid_stones, 8, red_tint);
	{
		uint32_t seed = settings->seed + 9400u;
		int stalks = (int)(area * 45.0f);

		for (int i = 0; i < stalks; i++)
		{
			float length = (0.008f + 0.040f * hash_unit(i, 2, seed)) / pixel_meters;
			float light = 0.8f + 0.35f * hash_unit(i, 3, seed);
			float color[3] = { 0.66f * light, 0.56f * light, 0.40f * light };

			splat_dome(field, hash_unit(i, 0, seed) * (float)size, hash_unit(i, 1, seed) * (float)size, length * 0.5f, fmaxf(0.0009f / pixel_meters, 0.7f),
				hash_unit(i, 4, seed) * PI_F, 0.0010f, 0.3f, color, 0.3f, 0.92f);
		}
	}
	shade_hollows(field, 4, 0.004f, 0.45f);
	bake_light(field, settings->baked_light * 0.6f);
	match_average(field, settings->color);
	return true;
}

static bool make_earth(const texture_settings_t *settings, field_t *field)
{
	lay_earth(settings, field, settings->color, 1.0f);
	shade_hollows(field, 4, 0.004f, 0.45f);
	bake_light(field, settings->baked_light * 0.6f);
	match_average(field, settings->color);
	return true;
}

// Under a meadow's tall grass: make_earth's ground, darker with rot, and
// short blades over it, trodden and lying every way, living and dead, thick
// in some hands' breadths and thin in others, moss creeping between; the
// stones out of it here and there. Its thick and thin places are small (a
// hand or two across), a bigger patch would show the picture repeating
static bool make_turf(const texture_settings_t *settings, field_t *field)
{
	int size = field->size;
	float area = field->meters * field->meters;
	float pixel_meters = field->meters / (float)size;
	int thick_period = pebble_period(field->meters, 0.19f);
	float earth[3];
	blade_canvas_t canvas;
	float *ground = malloc((size_t)size * (size_t)size * sizeof(float));

	canvas.depth = malloc((size_t)size * (size_t)size * sizeof(float));
	if (canvas.depth == NULL || ground == NULL)
	{
		free(canvas.depth);
		free(ground);
		return false;
	}
	// (the earth's own color, as make_earth has it where none is given)
	earth[0] = 0.40f * 0.72f;
	earth[1] = 0.315f * 0.72f;
	earth[2] = 0.225f * 0.72f;
	lay_earth(settings, field, earth, 1.0f);
	// Moss and seedlings, low: specks in the thick places
	{
		uint32_t seed = settings->seed + 5100u;
		int cushions = (int)(area * 9000.0f);

		for (int i = 0; i < cushions; i++)
		{
			float u = hash_unit(i, 0, seed);
			float v = hash_unit(i, 1, seed);
			float thick = tiling_fractal(u, v, thick_period, 3, 0.55f, settings->seed + 5001u);
			float radius = (0.0012f + 0.0026f * hash_unit(i, 3, seed)) / pixel_meters;
			float light = 0.75f + 0.4f * hash_unit(i, 4, seed);
			float color[3] = { 0.20f * light, 0.225f * light, 0.10f * light };

			if (hash_unit(i, 2, seed) > 0.25f + 1.1f * thick)
			{
				continue;
			}
			splat_dome(field, u * (float)size, v * (float)size, radius, radius * (0.6f + 0.4f * hash_unit(i, 5, seed)), hash_unit(i, 6, seed) * PI_F, 0.0008f,
				0.3f, color, 0.35f, 0.95f);
		}
	}
	// (what stands over a blade hides it: the stones, the clods)
	memcpy(canvas.depth, field->height, (size_t)size * (size_t)size * sizeof(float));
	memcpy(ground, field->height, (size_t)size * (size_t)size * sizeof(float));
	// The blades, three layers: rotten ones flat on the ground, straw, then
	// the living, in bunches of a few from one foot
	for (int layer = 0; layer < 3; layer++)
	{
		static const float per_square_meter[3] = { 15000.0f, 10000.0f, 46000.0f };
		uint32_t seed = settings->seed + 5200u + 100u * (uint32_t)layer;
		int count = (int)(area * per_square_meter[layer]);

		for (int i = 0; i < count; i++)
		{
			int spot = layer == 2 ? i / 6 : i;
			float u = hash_unit(spot, 0, seed);
			float v = hash_unit(spot, 1, seed);
			float thick;
			float angle = layer == 2 ? hash_unit(spot, 13, seed) * 2.0f * PI_F + (hash_unit(i, 3, seed) - 0.5f) * 3.8f : hash_unit(i, 3, seed) * 2.0f * PI_F;
			float length = (layer == 2 ? 0.014f + 0.036f * hash_unit(i, 4, seed) : 0.018f + 0.05f * hash_unit(i, 4, seed)) / pixel_meters;
			float width = (layer == 2 ? 0.0024f + 0.0022f * hash_unit(i, 5, seed) : 0.0017f + 0.0018f * hash_unit(i, 5, seed)) / pixel_meters;
			float light = 0.72f + 0.5f * hash_unit(i, 6, seed);
			float foot = ground[wrap_index((int)(v * (float)size), size) * size + wrap_index((int)(u * (float)size), size)];
			float foot_color[3];
			float tip_color[3];

			thick = tiling_fractal(u, v, thick_period, 3, 0.55f, settings->seed + 5001u);
			if (hash_unit(spot, 2, seed) > (layer == 2 ? 0.20f + 1.25f * thick : 0.55f + 0.6f * thick))
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				static const float rotten[3] = { 0.27f, 0.215f, 0.14f };
				static const float straw[3] = { 0.50f, 0.435f, 0.275f };
				static const float green[3] = { 0.29f, 0.345f, 0.145f };
				static const float yellow_green[3] = { 0.43f, 0.43f, 0.21f };
				float living = mix_float(green[k], yellow_green[k], clamp_unit(0.15f + hash_unit(i, 7, seed) * hash_unit(i, 8, seed) * 1.3f));
				float color = layer == 0 ? rotten[k] : (layer == 1 ? straw[k] : living);

				foot_color[k] = color * light * 0.62f;
				tip_color[k] = color * light * 1.08f;
			}
			draw_blade(field, &canvas, u * (float)size, v * (float)size, angle, length, fmaxf(width, 0.9f), (hash_unit(i, 9, seed) - 0.5f) * 1.8f,
				foot + 0.0010f + 0.0010f * (float)layer, foot + 0.0030f + 0.0022f * (float)layer + 0.003f * hash_unit(i, 14, seed), foot_color, tip_color,
				layer == 2 ? 0.78f : 0.92f);
		}
	}
	free(canvas.depth);
	free(ground);
	// The light does not reach down between them
	shade_hollows(field, 4, 0.0035f, 0.5f);
	bake_light(field, settings->baked_light * 0.6f);
	// (as it comes, but where a color was asked for: made to match one, its
	// earth would not be make_earth's any more)
	if (settings->color_given)
	{
		match_average(field, settings->color);
	}
	return true;
}

// A field made twice as fine down to half its size, each four pixels one:
// blades and stones a pixel or two wide with clean edges
static bool halve_field(field_t *field)
{
	field_t half;

	if (!field_create(&half, field->size / 2, field->meters))
	{
		return false;
	}
#pragma omp parallel for schedule(static)
	for (int y = 0; y < half.size; y++)
	{
		for (int x = 0; x < half.size; x++)
		{
			int index = y * half.size + x;

			for (int i = 0; i < 4; i++)
			{
				int from = (2 * y + i / 2) * field->size + 2 * x + i % 2;

				half.height[index] += 0.25f * field->height[from];
				half.roughness[index] += 0.25f * field->roughness[from];
				for (int k = 0; k < 3; k++)
				{
					half.color[index * 3 + k] += 0.25f * field->color[from * 3 + k];
				}
			}
		}
	}
	field_destroy(field);
	*field = half;
	return true;
}

// ---------------------------------------------------------------------------

static void usage(void)
{
	fprintf(stderr, "potop_texture [--data DIR] [--size N] [--meters M] [--seed N] [--color R,G,B]\n"
		"              [--grain MM] [--ripples M] [--ripple-height M] [--plates M] [--boards M] [--moss A] [--baked-light A] [--puddles A] [--splinters A] [--soot A] [--stones A] [--smear A] [--height] [--house]\n"
		"              sand|clay|mud|grass|rock|canyon|granite|granite_face|basalt_face|sandstone_face|stone|dirt|relief|wet_sand|wet_dirt|needles|leaves|trampled|earth|turf|arid|road_dirt|pebbles|snow|drystone|coursed|weatherboard|timber|planks|old_timber|batten|smithy|terracotta|slate NAME\n");
}

int main(int argument_count, char **arguments)
{
	texture_settings_t settings;
	const char *data_directory = "data";
	const char *kind = NULL;
	const char *name = NULL;
	field_t field;
	bool ok = false;
	bool for_model = false;            // the houses' names and folder (--house)
	bool fine;                         // made twice as fine, then halved

	memset(&settings, 0, sizeof(settings));
	// (0: the kind's own, 2048 but for the stones')
	settings.size = 0;
	settings.seed = 1u;
	settings.grain_millimeters = 1.0f;
	settings.ripple_spacing = 0.11f;
	settings.ripple_height = 0.008f;
	settings.plate_meters = 0.35f;
	settings.baked_light = 0.4f;
	settings.moss = -1.0f;
	settings.puddles = -1.0f;
	settings.splinters = -1.0f;
	settings.soot = -1.0f;
	settings.stones = -1.0f;
	settings.smear = -1.0f;
	for (int i = 1; i < argument_count; i++)
	{
		const char *argument = arguments[i];
		const char *value = i + 1 < argument_count ? arguments[i + 1] : NULL;

		if (argument[0] != '-')
		{
			if (kind == NULL)
			{
				kind = argument;
			}
			else
			{
				name = argument;
			}
			continue;
		}
		if (strcmp(argument, "--height") == 0)
		{
			settings.write_height = true;
			continue;
		}
		if (strcmp(argument, "--house") == 0)
		{
			for_model = true;
			continue;
		}
		if (value == NULL)
		{
			usage();
			return 1;
		}
		i++;
		if (strcmp(argument, "--data") == 0) { data_directory = value; }
		else if (strcmp(argument, "--size") == 0) { settings.size = atoi(value); }
		else if (strcmp(argument, "--meters") == 0) { settings.meters = strtof(value, NULL); settings.meters_given = true; }
		else if (strcmp(argument, "--seed") == 0) { settings.seed = (uint32_t)strtoul(value, NULL, 10); }
		else if (strcmp(argument, "--ripples") == 0) { settings.ripple_spacing = strtof(value, NULL); }
		else if (strcmp(argument, "--ripple-height") == 0) { settings.ripple_height = strtof(value, NULL); }
		else if (strcmp(argument, "--grain") == 0) { settings.grain_millimeters = fmaxf(strtof(value, NULL), 0.05f); }
		else if (strcmp(argument, "--plates") == 0) { settings.plate_meters = fmaxf(strtof(value, NULL), 0.02f); }
		else if (strcmp(argument, "--boards") == 0) { settings.board_meters = fmaxf(strtof(value, NULL), 0.03f); }
		else if (strcmp(argument, "--baked-light") == 0) { settings.baked_light = clamp_unit(strtof(value, NULL)); }
		else if (strcmp(argument, "--moss") == 0) { settings.moss = clamp_unit(strtof(value, NULL)); }
		else if (strcmp(argument, "--soot") == 0) { settings.soot = clamp_unit(strtof(value, NULL)); }
		else if (strcmp(argument, "--stones") == 0) { settings.stones = clamp_unit(strtof(value, NULL)); }
		else if (strcmp(argument, "--smear") == 0) { settings.smear = clamp_unit(strtof(value, NULL)); }
		else if (strcmp(argument, "--splinters") == 0) { settings.splinters = clamp_unit(strtof(value, NULL)); }
		else if (strcmp(argument, "--puddles") == 0) { settings.puddles = clamp_unit(strtof(value, NULL)); }
		else if (strcmp(argument, "--color") == 0)
		{
			if (sscanf(value, "%f,%f,%f", &settings.color[0], &settings.color[1], &settings.color[2]) != 3)
			{
				fprintf(stderr, "--color R,G,B (0..1 each)\n");
				return 1;
			}
			settings.color_given = true;
		}
		else
		{
			usage();
			return 1;
		}
	}
	if (settings.size == 0)
	{
		settings.size = kind != NULL && strncmp(kind, "pebble", 6) == 0 ? 256 : 2048;
	}
	if (kind == NULL || name == NULL || settings.size < 64 || settings.size > 8192)
	{
		usage();
		return 1;
	}
	// The scattered stones': six pictures at once, or one of them
	if (strcmp(kind, "pebbles") == 0 || strncmp(kind, "pebble_", 7) == 0)
	{
		if (!settings.meters_given)
		{
			settings.meters = 0.3f;
		}
		if (!write_pebbles(&settings, data_directory, name, strcmp(kind, "pebbles") == 0 ? NULL : kind + 7))
		{
			fprintf(stderr, "potop_texture: '%s' not written (pebbles: all of them, or pebble_granite, pebble_limestone, pebble_sandstone, pebble_basalt, pebble_schist, pebble_mossy)\n", kind);
			return 1;
		}
		return 0;
	}
	// Each kind's own size and color, where none are given
	{
		static const struct { const char *kind; float meters; float color[3]; } kinds[] =
		{
			{ "sand", 2.0f, { 0.78f, 0.66f, 0.48f } },
			{ "clay", 3.0f, { 0.67f, 0.56f, 0.43f } },
			{ "rock", 4.0f, { 0.40f, 0.43f, 0.46f } },
			{ "canyon", 4.0f, { 0.66f, 0.42f, 0.28f } },
			{ "granite", 4.0f, { 0.52f, 0.50f, 0.47f } },
			{ "stone", 4.0f, { 0.42f, 0.44f, 0.46f } },
			{ "granite_face", 8.0f, { 0.48f, 0.48f, 0.47f } },
			{ "basalt_face", 4.0f, { 0.36f, 0.34f, 0.31f } },
			{ "sandstone_face", 4.0f, { 0.58f, 0.34f, 0.21f } },
			{ "relief", 96.0f, { 0.5f, 0.5f, 0.5f } },
			{ "mud", 3.0f, { 0.50f, 0.41f, 0.31f } },
			{ "grass", 2.0f, { 0.30f, 0.42f, 0.16f } },
			{ "earth", 4.0f, { 0.40f, 0.315f, 0.225f } },
			{ "arid", 4.0f, { 0.55f, 0.395f, 0.295f } },
			{ "turf", 4.0f, { 0.25f, 0.265f, 0.125f } },
			{ "dirt", 2.0f, { 0.38f, 0.29f, 0.21f } },
			{ "red_earth", 2.0f, { 0.52f, 0.30f, 0.22f } },
			{ "wet_sand", 2.0f, { 0.78f, 0.66f, 0.48f } },
			{ "wet_dirt", 2.0f, { 0.38f, 0.29f, 0.21f } },
			{ "needles", 2.0f, { 0.32f, 0.23f, 0.15f } },
			{ "leaves", 4.0f, { 0.325f, 0.245f, 0.165f } },
			{ "trampled", 2.0f, { 0.42f, 0.35f, 0.26f } },
			{ "road_dirt", 4.0f, { 0.48f, 0.405f, 0.31f } },
			{ "snow", 4.0f, { 0.90f, 0.93f, 0.97f } },
			{ "drystone", 3.0f, { 0.49f, 0.446f, 0.384f } },
			{ "coursed", 3.0f, { 0.74f, 0.70f, 0.63f } },
			{ "weatherboard", 1.8f, { 0.30f, 0.245f, 0.20f } },
			{ "timber", 2.0f, { 0.464f, 0.304f, 0.168f } },
			{ "planks", 2.0f, { 0.503f, 0.438f, 0.376f } },
			{ "old_timber", 2.4f, { 0.518f, 0.45f, 0.391f } },
			{ "batten", 1.2f, { 0.366f, 0.297f, 0.241f } },
			{ "granite_stone", 1.0f, { 0.500f, 0.482f, 0.460f } },
			{ "slate_roof", 2.0f, { 0.397f, 0.403f, 0.413f } },
			{ "smithy", 2.5f, { 0.369f, 0.304f, 0.232f } },
			{ "terracotta", 0.6f, { 0.6f, 0.3f, 0.19f } },
			{ "slate", 1.0f, { 0.3f, 0.315f, 0.335f } },
			{ "bark_cypress", 1.0f, { 0.47f, 0.39f, 0.37f } },
			{ "bark_pine", 1.0f, { 0.45f, 0.37f, 0.36f } },
			{ "bark_spruce", 1.0f, { 0.45f, 0.40f, 0.36f } },
			{ "bark_thuja", 1.0f, { 0.64f, 0.55f, 0.47f } },
			{ "bark_willow", 1.5f, { 0.49f, 0.42f, 0.325f } },
			{ "bark_cherry", 1.0f, { 0.50f, 0.355f, 0.27f } },
			{ "bark_dead", 1.0f, { 0.40f, 0.30f, 0.21f } },
			{ "bark_oak", 1.0f, { 0.56f, 0.50f, 0.44f } },
			{ "bark_chestnut", 1.0f, { 0.50f, 0.44f, 0.37f } },
			{ "bark_linden", 1.0f, { 0.54f, 0.51f, 0.44f } },
			{ "bark_poplar", 1.0f, { 0.50f, 0.49f, 0.46f } },
			{ "bark_hornbeam", 1.0f, { 0.50f, 0.50f, 0.48f } },
			{ "bark_birch", 1.0f, { 0.74f, 0.73f, 0.70f } },
			{ "bark_maple", 1.0f, { 0.58f, 0.55f, 0.50f } },
			{ "bark_plane", 1.5f, { 0.56f, 0.53f, 0.49f } },
			{ "bark_shrub", 0.3f, { 0.46f, 0.44f, 0.41f } },
			{ "bark_date_palm", 1.0f, { 0.42f, 0.36f, 0.28f } },
			{ "deadwood", 0.4f, { 0.62f, 0.60f, 0.56f } },
			{ "bark_beech", 1.0f, { 0.56f, 0.56f, 0.53f } },
			{ "rotten_wood", 0.5f, { 0.42f, 0.25f, 0.14f } },
			{ "forged_iron", 0.5f, { 0.212f, 0.207f, 0.211f } },
			{ "carved_oak", 0.6f, { 0.617f, 0.489f, 0.360f } },
			{ "log_bark", 1.5f, { 0.470f, 0.400f, 0.335f } },
			{ "earth_floor", 2.0f, { 0.515f, 0.387f, 0.268f } },
			{ "board_wall", 1.2f, { 0.572f, 0.522f, 0.456f } },
			{ "ceiling_boards", 2.0f, { 0.439f, 0.350f, 0.272f } },
			{ "lauze", 3.5f, { 0.445f, 0.441f, 0.438f } },
			{ "field_stone", 0.8f, { 0.630f, 0.587f, 0.516f } },
			{ "rusty_iron", 0.5f, { 0.349f, 0.218f, 0.130f } },
			{ "sailcloth", 1.68f, { 0.714f, 0.644f, 0.551f } },
			{ "hay", 1.4f, { 0.705f, 0.553f, 0.341f } },
			{ "hay_locks", 1.0f, { 0.690f, 0.541f, 0.334f } },
			{ "dung", 1.3f, { 0.355f, 0.263f, 0.168f } },
			{ "corn", 2.2f, { 0.810f, 0.560f, 0.100f } },
			{ "hewn_log_dark", 2.7f, { 0.241f, 0.210f, 0.186f } },
			{ "clay_daub", 2.0f, { 0.725f, 0.624f, 0.496f } },
			{ "cactus_ribbed", 0.1f, { 0.30f, 0.42f, 0.25f } },
			{ "cactus_pad", 0.25f, { 0.40f, 0.52f, 0.26f } },
		};
		bool known = false;

		for (size_t k = 0; k < sizeof(kinds) / sizeof(kinds[0]); k++)
		{
			if (strcmp(kinds[k].kind, kind) == 0)
			{
				known = true;
				if (!settings.meters_given)
				{
					settings.meters = kinds[k].meters;
				}
				if (!settings.color_given)
				{
					memcpy(settings.color, kinds[k].color, sizeof(settings.color));
				}
			}
		}
		if (!known && plaster_style_by_kind(kind) != NULL)
		{
			known = true;
			if (!settings.meters_given)
			{
				settings.meters = 2.6f;
			}
		}
		if (!known && shingle_style_by_kind(kind) != NULL)
		{
			known = true;
			if (!settings.meters_given)
			{
				settings.meters = shingle_style_by_kind(kind)->meters;
			}
		}
		if (!known)
		{
			fprintf(stderr, "potop_texture: no kind '%s' (sand, clay, red_earth, mud, grass, rock, canyon, granite, granite_face, basalt_face, sandstone_face, stone, dirt, relief, wet_sand, wet_dirt, needles, leaves, trampled, earth, turf, arid, road_dirt, pebbles, snow, drystone, coursed, weatherboard, timber, planks, old_timber, batten, smithy, terracotta, slate, bark_cypress, bark_pine, bark_spruce, bark_thuja, bark_willow, bark_cherry, bark_dead, bark_oak, bark_chestnut, bark_linden, bark_poplar, bark_hornbeam, bark_birch, bark_maple, bark_plane, bark_shrub, bark_date_palm, bark_beech, deadwood, rotten_wood, cactus_ribbed, cactus_pad, plaster, plaster_salmon, plaster_sage, plaster_ochre, plaster_blue, plaster_cream, plaster_pink, roof_shingle_dark, roof_shingle, clay_daub, hewn_log_dark, forged_iron, carved_oak, log_bark, earth_floor, board_wall, ceiling_boards, lauze, field_stone, rusty_iron, sailcloth, hay, hay_locks, dung, corn, granite_stone, slate_roof)\n", kind);
			return 1;
		}
	}
	fine = strcmp(kind, "earth") == 0 || strcmp(kind, "turf") == 0 || strcmp(kind, "arid") == 0
		|| strcmp(kind, "leaves") == 0;
	if (settings.meters <= 0.0f || !field_create(&field, fine ? settings.size * 2 : settings.size, settings.meters))
	{
		usage();
		return 1;
	}
	if (strcmp(kind, "sand") == 0)
	{
		ok = make_sand(&settings, &field);
	}
	else if (strcmp(kind, "wet_sand") == 0)
	{
		// (the water between the ripples, the troughs; less on flat sand)
		if (settings.puddles < 0.0f)
		{
			settings.puddles = settings.ripple_spacing > 0.0f ? 0.18f : 0.06f;
		}
		ok = make_sand(&settings, &field) && soak(&settings, &field, 0.6f);
	}
	else if (strcmp(kind, "wet_dirt") == 0)
	{
		if (settings.puddles < 0.0f)
		{
			settings.puddles = 0.12f;
		}
		ok = make_dirt(&settings, &field) && soak(&settings, &field, 0.85f);
	}
	else if (strcmp(kind, "clay") == 0)
	{
		ok = make_clay(&settings, &field);
	}
	else if (strcmp(kind, "red_earth") == 0)
	{
		// (bare earth's crumbs and clods, small stones: its own red brown)
		ok = make_dirt(&settings, &field);
	}
	else if (strcmp(kind, "rock") == 0)
	{
		ok = make_rock(&settings, &field);
	}
	else if (strcmp(kind, "canyon") == 0)
	{
		ok = make_canyon(&settings, &field);
	}
	else if (strcmp(kind, "stone") == 0)
	{
		// (granite's massive stone without its lichen: a rock's up close)
		if (settings.moss < 0.0f)
		{
			settings.moss = 0.0f;
		}
		ok = make_granite(&settings, &field);
	}
	else if (strcmp(kind, "grass") == 0)
	{
		ok = make_grass(&settings, &field);
	}
	else if (strcmp(kind, "mud") == 0)
	{
		ok = make_mud(&settings, &field);
	}
	else if (strcmp(kind, "relief") == 0)
	{
		ok = make_relief(&settings, &field);
	}
	else if (strcmp(kind, "granite") == 0)
	{
		ok = make_granite(&settings, &field);
	}
	else if (strcmp(kind, "granite_face") == 0)
	{
		ok = make_granite_face(&settings, &field);
	}
	else if (strcmp(kind, "sandstone_face") == 0)
	{
		ok = make_sandstone_face(&settings, &field);
	}
	else if (strcmp(kind, "basalt_face") == 0)
	{
		ok = make_basalt_face(&settings, &field);
	}
	else if (strcmp(kind, "needles") == 0)
	{
		ok = make_needles(&settings, &field);
	}
	else if (strcmp(kind, "leaves") == 0)
	{
		ok = make_leaves(&settings, &field) && halve_field(&field);
	}
	else if (strcmp(kind, "trampled") == 0)
	{
		ok = make_trampled(&settings, &field);
	}
	else if (strcmp(kind, "earth") == 0)
	{
		ok = make_earth(&settings, &field) && halve_field(&field);
	}
	else if (strcmp(kind, "arid") == 0)
	{
		ok = make_arid(&settings, &field) && halve_field(&field);
	}
	else if (strcmp(kind, "turf") == 0)
	{
		ok = make_turf(&settings, &field) && halve_field(&field);
	}
	else if (strcmp(kind, "road_dirt") == 0)
	{
		ok = make_road_dirt(&settings, &field);
	}
	else if (strcmp(kind, "snow") == 0)
	{
		ok = make_snow(&settings, &field);
	}
	else if (strcmp(kind, "drystone") == 0)
	{
		ok = make_drystone(&settings, &field);
	}
	else if (strcmp(kind, "coursed") == 0)
	{
		ok = make_coursed(&settings, &field);
	}
	else if (strcmp(kind, "weatherboard") == 0)
	{
		ok = make_weatherboard(&settings, &field);
	}
	else if (strcmp(kind, "timber") == 0)
	{
		ok = make_timber(&settings, &field);
	}
	else if (strcmp(kind, "planks") == 0)
	{
		ok = make_planks(&settings, &field);
	}
	else if (strcmp(kind, "old_timber") == 0)
	{
		ok = make_old_timber(&settings, &field);
	}
	else if (strcmp(kind, "batten") == 0)
	{
		ok = make_batten(&settings, &field);
	}
	else if (strcmp(kind, "granite_stone") == 0)
	{
		ok = make_granite_stone(&settings, &field);
	}
	else if (strcmp(kind, "slate_roof") == 0)
	{
		ok = make_slate_roof(&settings, &field);
	}
	else if (strcmp(kind, "smithy") == 0)
	{
		ok = make_smithy(&settings, &field);
	}
	else if (strcmp(kind, "terracotta") == 0)
	{
		ok = make_terracotta(&settings, &field);
	}
	else if (strcmp(kind, "slate") == 0)
	{
		ok = make_slate(&settings, &field);
	}
	else if (strcmp(kind, "bark_cypress") == 0)
	{
		ok = make_bark_cypress(&settings, &field);
	}
	else if (strcmp(kind, "bark_spruce") == 0)
	{
		ok = make_bark_sampled(&settings, &field, spruce_bark_sample, 0.005f, 0.4f);
	}
	else if (strcmp(kind, "bark_pine") == 0)
	{
		ok = make_bark_sampled(&settings, &field, pine_bark_sample, 0.006f, 0.4f);
	}
	else if (strcmp(kind, "bark_thuja") == 0)
	{
		ok = make_bark_sampled(&settings, &field, thuja_bark_sample, 0.004f, 0.35f);
	}
	else if (strcmp(kind, "bark_cherry") == 0)
	{
		ok = make_bark_sampled(&settings, &field, cherry_bark_sample, 0.004f, 0.3f);
	}
	else if (strcmp(kind, "bark_willow") == 0)
	{
		ok = make_bark_sampled(&settings, &field, willow_bark_sample, 0.010f, 0.25f);
	}
	else if (strcmp(kind, "bark_dead") == 0)
	{
		ok = make_bark_dead(&settings, &field);
	}
	else if (strcmp(kind, "bark_oak") == 0)
	{
		ok = make_bark_sampled(&settings, &field, oak_bark_sample, 0.008f, 0.3f);
		if (ok)
		{
			scale_colors(&field, 1.45f);
		}
	}
	else if (strcmp(kind, "bark_linden") == 0)
	{
		ok = make_bark_sampled(&settings, &field, linden_bark_sample, 0.004f, 0.3f);
	}
	else if (strcmp(kind, "bark_birch") == 0)
	{
		ok = make_bark_sampled(&settings, &field, birch_bark_sample, 0.002f, 0.2f);
	}
	else if (strcmp(kind, "bark_hornbeam") == 0)
	{
		ok = make_bark_sampled(&settings, &field, hornbeam_bark_sample, 0.004f, 0.3f);
	}
	else if (strcmp(kind, "bark_poplar") == 0)
	{
		ok = make_bark_sampled(&settings, &field, poplar_bark_sample, 0.008f, 0.35f);
	}
	else if (strcmp(kind, "bark_chestnut") == 0)
	{
		ok = make_bark_sampled(&settings, &field, chestnut_bark_sample, 0.003f, 0.2f);
		// (about as light as an oak's)
		if (ok)
		{
			scale_colors(&field, 0.82f);
		}
	}
	else if (strcmp(kind, "bark_plane") == 0)
	{
		ok = make_bark_plane(&settings, &field);
	}
	else if (strcmp(kind, "bark_maple") == 0)
	{
		ok = make_bark_sampled(&settings, &field, maple_bark_sample, 0.002f, 0.15f);
	}
	else if (strcmp(kind, "bark_beech") == 0)
	{
		ok = make_bark_sampled(&settings, &field, beech_bark_sample, 0.0f, 0.0f);
	}
	else if (strcmp(kind, "deadwood") == 0)
	{
		ok = make_bark_sampled(&settings, &field, deadwood_sample, 0.0f, 0.0f);
	}
	else if (strcmp(kind, "bark_date_palm") == 0)
	{
		ok = make_bark_sampled(&settings, &field, date_palm_bark_sample, 0.0f, 0.0f);
	}
	else if (strcmp(kind, "bark_shrub") == 0)
	{
		ok = make_bark_sampled(&settings, &field, shrub_bark_sample, 0.002f, 0.1f);
	}
	else if (strcmp(kind, "cactus_ribbed") == 0)
	{
		ok = make_bark_sampled(&settings, &field, cactus_ribbed_sample, 0.002f, 0.12f);
	}
	else if (strcmp(kind, "cactus_pad") == 0)
	{
		ok = make_bark_sampled(&settings, &field, cactus_pad_sample, 0.002f, 0.1f);
	}
	else if (strcmp(kind, "forged_iron") == 0)
	{
		ok = make_forged_iron(&settings, &field);
	}
	else if (strcmp(kind, "carved_oak") == 0)
	{
		ok = make_carved_oak(&settings, &field);
	}
	else if (strcmp(kind, "log_bark") == 0)
	{
		ok = make_log_bark(&settings, &field);
	}
	else if (strcmp(kind, "earth_floor") == 0)
	{
		ok = make_earth_floor(&settings, &field);
	}
	else if (strcmp(kind, "board_wall") == 0)
	{
		ok = make_board_wall(&settings, &field);
	}
	else if (strcmp(kind, "ceiling_boards") == 0)
	{
		ok = make_ceiling_boards(&settings, &field);
	}
	else if (strcmp(kind, "lauze") == 0)
	{
		ok = make_lauze(&settings, &field);
	}
	else if (strcmp(kind, "field_stone") == 0)
	{
		ok = make_field_stone(&settings, &field);
	}
	else if (strcmp(kind, "rusty_iron") == 0)
	{
		ok = make_rusty_iron(&settings, &field);
	}
	else if (strcmp(kind, "sailcloth") == 0)
	{
		ok = make_sailcloth(&settings, &field);
	}
	else if (strcmp(kind, "hay") == 0)
	{
		ok = make_hay(&settings, &field);
	}
	else if (strcmp(kind, "hay_locks") == 0)
	{
		ok = make_hay_locks(&settings, &field);
	}
	else if (strcmp(kind, "dung") == 0)
	{
		ok = make_dung(&settings, &field);
	}
	else if (strcmp(kind, "corn") == 0)
	{
		ok = make_corn(&settings, &field);
	}
	else if (strcmp(kind, "hewn_log_dark") == 0)
	{
		ok = make_hewn(&settings, &field);
	}
	else if (strcmp(kind, "clay_daub") == 0)
	{
		ok = make_daub(&settings, &field);
	}
	else if (shingle_style_by_kind(kind) != NULL)
	{
		ok = make_shingles(&settings, shingle_style_by_kind(kind), &field);
	}
	else if (plaster_style_by_kind(kind) != NULL)
	{
		ok = make_plaster(&settings, plaster_style_by_kind(kind), &field);
	}
	else if (strcmp(kind, "rotten_wood") == 0)
	{
		ok = make_rotten_wood(&settings, &field);
	}
	else
	{
		ok = make_dirt(&settings, &field);
	}
	{
		bool drystone = strcmp(kind, "drystone") == 0 || strcmp(kind, "coursed") == 0 || strcmp(kind, "weatherboard") == 0
			|| strcmp(kind, "timber") == 0 || strcmp(kind, "planks") == 0
			|| strcmp(kind, "old_timber") == 0 || strcmp(kind, "batten") == 0
			|| strcmp(kind, "smithy") == 0 || strcmp(kind, "terracotta") == 0 || strcmp(kind, "slate") == 0 || strncmp(kind, "bark_", 5) == 0
			|| strcmp(kind, "rotten_wood") == 0 || strncmp(kind, "cactus_", 7) == 0 || strcmp(kind, "granite_face") == 0
			|| strcmp(kind, "basalt_face") == 0 || strcmp(kind, "sandstone_face") == 0
			|| strcmp(kind, "clay_daub") == 0 || strcmp(kind, "hewn_log_dark") == 0 || strcmp(kind, "forged_iron") == 0 || strcmp(kind, "carved_oak") == 0 || strcmp(kind, "log_bark") == 0 || strcmp(kind, "earth_floor") == 0 || strcmp(kind, "board_wall") == 0 || strcmp(kind, "ceiling_boards") == 0 || strcmp(kind, "lauze") == 0 || strcmp(kind, "field_stone") == 0 || strcmp(kind, "rusty_iron") == 0 || strcmp(kind, "sailcloth") == 0 || strcmp(kind, "hay") == 0 || strcmp(kind, "hay_locks") == 0 || strcmp(kind, "dung") == 0 || strcmp(kind, "corn") == 0 || strcmp(kind, "granite_stone") == 0 || strcmp(kind, "slate_roof") == 0 || plaster_style_by_kind(kind) != NULL || shingle_style_by_kind(kind) != NULL;

		ok = ok && write_field(&field, data_directory, name, settings.write_height || (drystone && !for_model) || strcmp(kind, "relief") == 0,
			strcmp(kind, "relief") != 0 && !drystone, drystone, for_model);
	}
	field_destroy(&field);
	return ok ? 0 : 1;
}
