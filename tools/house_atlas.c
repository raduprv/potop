// The houses' details atlas (house_grow.h, house_atlas_*): one 2048 by
// 2048 picture holding the small painted things a house wears: window
// glass, shutters, doors, the ends of beams, ornaments and shop signs,
// each in a cell of its own. The generator maps a window light, a joist's
// end or a hanging sign onto its cell. The atlas is meant to be painted (a
// template with the cells marked and a guide for the painter come out of
// potop_house --atlas); until then a stand-in is painted here from
// nothing, good enough to see the houses by. Each cell comes as color
// (with alpha where the thing has a shape: a lantern, a sign board), a
// normal map and an ARM map derived from a height field, and emissive for
// what glows after dark (the panes of the windows, the lantern).

#include "house_grow.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "stb_image_write.h"

#define ATLAS_SIZE 2048
#define ATLAS_INSET 10.0f                 // texels kept from a cell's edge, so the mips (sampled from afar) do not bleed the neighbor in

// A cell: where it is (texels), how big the thing is in the world (meters,
// what 1 by 1 of the cell covers; the painter keeps the scale by it), what
// is in it
typedef struct
{
	const char *name;
	int x;
	int y;
	int width;
	int height;
	float meters_wide;
	float meters_high;
	const char *brief;                     // for the painter's guide
} atlas_cell_t;

static const atlas_cell_t cells[HOUSE_CELL_COUNT] =
{
	// Windows: tall cells, one light of a window each (the lead, the glass; the glass glows at night)
	{ "window_leaded_diamond", 0, 0, 256, 512, 0.5f, 1.0f,
		"Window glass: diamond leaded lights (quarries about 10 cm across), old greenish glass, slightly uneven, lead cames dark grey. Fills the whole cell." },
	{ "window_leaded_square", 256, 0, 256, 512, 0.5f, 1.0f,
		"Window glass: rectangular leaded panes (about 12 by 15 cm), same glass and lead as the first." },
	{ "window_four_pane", 512, 0, 256, 512, 0.5f, 1.0f,
		"Window glass: a wooden cross of muntins (painted wood, 3 cm wide) with four clear panes, a little wavy." },
	{ "window_roundels", 768, 0, 256, 512, 0.5f, 1.0f,
		"Window glass: crown glass roundels (bullseye discs about 11 cm) set in lead, the gaps between filled with small lead-set pieces." },
	{ "window_dirty", 1024, 0, 256, 512, 0.5f, 1.0f,
		"Window glass: diamond leaded as the first, but grimy, a crack across one corner, cobwebs at the top, a quarry replaced by a newer clearer one." },
	{ "window_boarded", 1280, 0, 256, 512, 0.5f, 1.0f,
		"Window: boarded up, three rough planks nailed across (one slanting) over a dark opening, rusty nails." },
	{ "window_barred", 1536, 0, 256, 512, 0.5f, 1.0f,
		"Window: small square leaded panes behind three vertical iron bars (a cellar's or a shop's)." },
	{ "window_free", 1792, 0, 256, 512, 0.5f, 1.0f,
		"Free: another window glass of your choice (stained glass? a round-headed church light?)." },
	// Shutters and doors: tall cells
	{ "shutter_plain", 0, 512, 256, 512, 0.5f, 1.0f,
		"Shutter: three vertical planks held by two horizontal battens, weathered grey-brown wood, iron hinge straps on the left." },
	{ "shutter_heart", 256, 512, 256, 512, 0.5f, 1.0f,
		"Shutter: as the plain one, with a heart cut out in the middle (the heart transparent: alpha 0)." },
	{ "shutter_louvred", 512, 512, 256, 512, 0.5f, 1.0f,
		"Shutter: a frame with angled louvre slats, painted a faded green." },
	{ "shutter_braced", 768, 512, 256, 512, 0.5f, 1.0f,
		"Shutter: planks with two battens and a diagonal brace between them (a Z), a few knots, painted a faded oxblood red." },
	{ "door_straps", 1024, 512, 256, 512, 1.0f, 2.0f,
		"Door: vertical planks, two long iron strap hinges with rounded ends, a ring handle, a keyhole plate; the frame is NOT in the cell, only the leaf." },
	{ "door_studded", 1280, 512, 256, 512, 1.0f, 2.0f,
		"Door: planks studded with rows of square iron nail heads, a small barred grille at eye height, a heavy ring handle." },
	{ "door_free", 1536, 512, 256, 512, 1.0f, 2.0f,
		"Free: another door leaf (a barn's with a Z brace? a fine panelled one?)." },
	{ "door_free_2", 1792, 512, 256, 512, 1.0f, 2.0f,
		"Free: another door leaf." },
	// The ends of beams, and carvings
	{ "joist_end_plain", 0, 1024, 256, 256, 0.25f, 0.25f,
		"End grain of a sawn oak joist: growth rings off center, a few radial checks, greyed with age. Fills the cell." },
	{ "joist_end_chamfered", 256, 1024, 256, 256, 0.25f, 0.25f,
		"End grain of a joist whose four edges are chamfered: the rings inside a darker bevelled border." },
	{ "beam_end_rosette", 512, 1024, 256, 256, 0.3f, 0.3f,
		"The end of a big beam carved with a rosette (a six petal flower in a circle), weathered." },
	{ "corbel", 768, 1024, 256, 256, 0.3f, 0.3f,
		"The front of a carved wooden corbel: a scrolled, stepped profile seen head on, shadows in its hollows." },
	{ "post_head", 1024, 1024, 256, 256, 0.3f, 0.3f,
		"The face of a post's head carved with chevrons and a small shield." },
	{ "end_grain_cracked", 1280, 1024, 256, 256, 0.25f, 0.25f,
		"End grain split by deep radial cracks, dark in the cracks, silver grey outside." },
	{ "carving_free", 1536, 1024, 256, 256, 0.3f, 0.3f,
		"Free: another carving (a green man? a date stone?)." },
	{ "carving_free_2", 1792, 1024, 256, 256, 0.3f, 0.3f,
		"Free: another carving." },
	// Ornaments: things hung on a wall, with a shape (alpha)
	{ "lantern", 0, 1280, 256, 256, 0.35f, 0.35f,
		"A hanging iron lantern seen from the front, six sided, horn panes glowing warm, a ring on top; outside the lantern transparent (alpha 0)." },
	{ "flower_box", 256, 1280, 256, 256, 0.6f, 0.6f,
		"The front of a wooden flower box with holly and red berries spilling over; above the plants transparent (alpha 0)." },
	{ "plaque", 512, 1280, 256, 256, 0.35f, 0.35f,
		"A small stone plaque with a border, its field blank, mortared on." },
	{ "sundial", 768, 1280, 256, 256, 0.5f, 0.5f,
		"A dial with roman hours and two iron hands in an iron ring; outside the disc transparent (alpha 0)." },
	{ "horseshoe", 1024, 1280, 256, 256, 0.25f, 0.25f,
		"An iron horseshoe nailed up, open end up, rusty; outside it transparent (alpha 0)." },
	{ "hook_rope", 1280, 1280, 256, 256, 0.35f, 0.35f,
		"An iron hook with a coil of hemp rope hung on it; outside transparent (alpha 0)." },
	{ "ornament_free", 1536, 1280, 256, 256, 0.35f, 0.35f,
		"Free: another ornament (a bell? a wreath? a bird house?)." },
	{ "ornament_free_2", 1792, 1280, 256, 256, 0.35f, 0.35f,
		"Free: another ornament." },
	// Signs: wide cells, a hanging sign board each, its shape in the alpha
	{ "sign_inn", 0, 1536, 512, 256, 1.0f, 0.5f,
		"Inn sign: a weathered wooden board with a carved frame and a painted foaming tankard; outside the board transparent (alpha 0). Two iron rings on top." },
	{ "sign_smith", 512, 1536, 512, 256, 1.0f, 0.5f,
		"Smith's sign: a board with a painted anvil and hammer." },
	{ "sign_baker", 1024, 1536, 512, 256, 1.0f, 0.5f,
		"Baker's sign: a board with a painted pretzel and a loaf." },
	{ "sign_tailor", 1536, 1536, 512, 256, 1.0f, 0.5f,
		"Tailor's sign: a board with painted shears and a spool." },
	{ "sign_herbalist", 0, 1792, 512, 256, 1.0f, 0.5f,
		"Herbalist's sign: a board with a painted mortar and pestle and a sprig." },
	{ "sign_boar", 512, 1792, 512, 256, 1.0f, 0.5f,
		"Tavern kitchen's sign: a board with a painted frying pan, black." },
	{ "sign_blank", 1024, 1792, 512, 256, 1.0f, 0.5f,
		"A blank sign board: the weathered wood and the carved frame only, nothing painted (for lettering added later)." },
	{ "sign_free", 1536, 1792, 512, 256, 1.0f, 0.5f,
		"Free: another sign of your choice." },
};

int house_atlas_cell_count(void)
{
	return HOUSE_CELL_COUNT;
}

const char *house_atlas_cell_name(int cell)
{
	return cell >= 0 && cell < HOUSE_CELL_COUNT ? cells[cell].name : NULL;
}

void house_atlas_uv(int cell, float s, float t, float uv[2])
{
	const atlas_cell_t *c = &cells[cell < 0 || cell >= HOUSE_CELL_COUNT ? 0 : cell];
	float inset_s = ATLAS_INSET / (float)c->width;
	float inset_t = ATLAS_INSET / (float)c->height;

	s = inset_s + (1.0f - 2.0f * inset_s) * (s < 0.0f ? 0.0f : (s > 1.0f ? 1.0f : s));
	t = inset_t + (1.0f - 2.0f * inset_t) * (t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t));
	uv[0] = ((float)c->x + s * (float)c->width) / (float)ATLAS_SIZE;
	uv[1] = ((float)c->y + t * (float)c->height) / (float)ATLAS_SIZE;
}

void house_atlas_cell_meters(int cell, float *wide, float *high)
{
	const atlas_cell_t *c = &cells[cell < 0 || cell >= HOUSE_CELL_COUNT ? 0 : cell];

	*wide = c->meters_wide;
	*high = c->meters_high;
}

// ---------------------------------------------------------------------------
// The painter. Every cell is painted from nothing, in meters (x across the
// cell, y down it): layers laid one over another, each with its own height,
// so that one light, one shadow and one normal map serve them all. A cell is
// painted at twice its size and brought down.

#define PAINT_SCALE 2                      // how much finer than the atlas a cell is painted
#define PI_VALUE 3.14159265f

typedef struct
{
	float color[3];
	float alpha;
	float height;                          // meters out of the cell's plane
	float roughness;
	float metal;
	float glow[3];
} texel_t;

// What each cell comes to on the whole (sRGB, where it is not transparent),
// and how much it glows: measured off a painted atlas
typedef struct
{
	int cell;
	float color[3];
	float glow[3];
} cell_tone_t;

static const cell_tone_t cell_tones[] =
{
	{ HOUSE_CELL_WINDOW_LEADED_DIAMOND, { 0.348f, 0.349f, 0.323f }, { 0.264f, 0.206f, 0.081f } },
	{ HOUSE_CELL_WINDOW_LEADED_SQUARE, { 0.362f, 0.353f, 0.316f }, { 0.226f, 0.171f, 0.066f } },
	{ HOUSE_CELL_WINDOW_FOUR_PANE, { 0.446f, 0.423f, 0.369f }, { 0.243f, 0.178f, 0.070f } },
	{ HOUSE_CELL_WINDOW_ROUNDELS, { 0.305f, 0.327f, 0.295f }, { 0.159f, 0.163f, 0.072f } },
	{ HOUSE_CELL_WINDOW_DIRTY, { 0.360f, 0.350f, 0.309f }, { 0.295f, 0.232f, 0.097f } },
	{ HOUSE_CELL_WINDOW_BOARDED, { 0.256f, 0.222f, 0.189f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_WINDOW_BARRED, { 0.331f, 0.317f, 0.285f }, { 0.184f, 0.147f, 0.055f } },
	{ HOUSE_CELL_SHUTTER_PLAIN, { 0.447f, 0.360f, 0.282f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SHUTTER_HEART, { 0.449f, 0.364f, 0.289f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SHUTTER_LOUVRED, { 0.326f, 0.336f, 0.264f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SHUTTER_BRACED, { 0.452f, 0.245f, 0.178f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_DOOR_STRAPS, { 0.483f, 0.390f, 0.305f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_DOOR_STUDDED, { 0.413f, 0.330f, 0.262f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_JOIST_END_PLAIN, { 0.512f, 0.384f, 0.289f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_JOIST_END_CHAMFERED, { 0.475f, 0.346f, 0.248f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_BEAM_END_ROSETTE, { 0.432f, 0.327f, 0.241f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_CORBEL, { 0.438f, 0.337f, 0.257f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_POST_HEAD, { 0.429f, 0.335f, 0.260f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_END_GRAIN_CRACKED, { 0.498f, 0.375f, 0.278f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_LANTERN, { 0.407f, 0.307f, 0.229f }, { 0.089f, 0.058f, 0.019f } },
	{ HOUSE_CELL_FLOWER_BOX, { 0.336f, 0.283f, 0.157f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_PLAQUE, { 0.581f, 0.506f, 0.416f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SUNDIAL, { 0.591f, 0.502f, 0.406f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_HORSESHOE, { 0.360f, 0.269f, 0.221f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_HOOK_ROPE, { 0.475f, 0.350f, 0.224f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SIGN_INN, { 0.422f, 0.337f, 0.266f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SIGN_SMITH, { 0.426f, 0.337f, 0.264f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SIGN_BAKER, { 0.489f, 0.360f, 0.257f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SIGN_TAILOR, { 0.479f, 0.379f, 0.293f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SIGN_HERBALIST, { 0.421f, 0.334f, 0.264f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SIGN_BOAR, { 0.418f, 0.323f, 0.247f }, { 0.0f, 0.0f, 0.0f } },
	{ HOUSE_CELL_SIGN_BLANK, { 0.504f, 0.401f, 0.309f }, { 0.0f, 0.0f, 0.0f } },
};

static float clampf(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

static float smoothstep_of(float low, float high, float value)
{
	float t = clampf((value - low) / (high - low), 0.0f, 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

static float mixf(float a, float b, float t)
{
	return a + (b - a) * t;
}

static uint32_t hash_of(int x, int y, uint32_t seed)
{
	uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;

	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

static float hash_unit_of(int x, int y, uint32_t seed)
{
	return (float)(hash_of(x, y, seed) & 0xFFFFu) / 65535.0f;
}

// Smooth noise in 0..1 over a plane (not tiling: a cell is one picture)
static float noise_of(float x, float y, uint32_t seed)
{
	int ix = (int)floorf(x);
	int iy = (int)floorf(y);
	float fx = x - (float)ix;
	float fy = y - (float)iy;
	float ux = fx * fx * (3.0f - 2.0f * fx);
	float uy = fy * fy * (3.0f - 2.0f * fy);
	float a = hash_unit_of(ix, iy, seed);
	float b = hash_unit_of(ix + 1, iy, seed);
	float c = hash_unit_of(ix, iy + 1, seed);
	float d = hash_unit_of(ix + 1, iy + 1, seed);

	return mixf(mixf(a, b, ux), mixf(c, d, ux), uy);
}

static float fractal_of(float x, float y, int octaves, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 0.5f;
	float total = 0.0f;

	for (int i = 0; i < octaves; i++)
	{
		sum += noise_of(x, y, seed + (uint32_t)i * 17u) * amplitude;
		total += amplitude;
		x = x * 2.03f + 13.7f;
		y = y * 1.97f + 7.1f;
		amplitude *= 0.5f;
	}
	return sum / total;
}

// The same about 0, some -1..1
static float ripple_of(float x, float y, int octaves, uint32_t seed)
{
	return (fractal_of(x, y, octaves, seed) - 0.5f) * 2.0f;
}

static void set3(float out[3], float r, float g, float b)
{
	out[0] = r;
	out[1] = g;
	out[2] = b;
}

static void mix3(float out[3], const float a[3], const float b[3], float t)
{
	for (int k = 0; k < 3; k++)
	{
		out[k] = a[k] + (b[k] - a[k]) * t;
	}
}

static void scale3(float out[3], float by)
{
	for (int k = 0; k < 3; k++)
	{
		out[k] *= by;
	}
}

// Distances, in meters, below 0 inside
static float box_distance(float x, float y, float x0, float y0, float x1, float y1, float corner)
{
	float qx = fabsf(x - 0.5f * (x0 + x1)) - 0.5f * (x1 - x0) + corner;
	float qy = fabsf(y - 0.5f * (y0 + y1)) - 0.5f * (y1 - y0) + corner;
	float ox = qx > 0.0f ? qx : 0.0f;
	float oy = qy > 0.0f ? qy : 0.0f;
	float in = qx > qy ? qx : qy;

	return sqrtf(ox * ox + oy * oy) + (in < 0.0f ? in : 0.0f) - corner;
}

static float disc_distance(float x, float y, float cx, float cy, float radius)
{
	return sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) - radius;
}

// To a segment; along_out: how far along it (0..1)
static float segment_distance(float x, float y, float x0, float y0, float x1, float y1, float *along_out)
{
	float dx = x1 - x0;
	float dy = y1 - y0;
	float length2 = dx * dx + dy * dy;
	float u = length2 > 0.0f ? clampf(((x - x0) * dx + (y - y0) * dy) / length2, 0.0f, 1.0f) : 0.0f;

	if (along_out != NULL)
	{
		*along_out = u;
	}
	return sqrtf((x - x0 - dx * u) * (x - x0 - dx * u) + (y - y0 - dy * u) * (y - y0 - dy * u));
}

// How much of a pixel (soft: half its size, meters) a shape covers
static float cover_of(float distance, float soft)
{
	return clampf(0.5f - distance / (2.0f * soft), 0.0f, 1.0f);
}

// A round edge: 0 at the edge .. 1 a bevel's width in from it
static float round_of(float distance, float bevel)
{
	float out = clampf(1.0f + distance / bevel, 0.0f, 1.0f);

	return sqrtf(1.0f - out * out);
}

static void clear_texel(texel_t *texel)
{
	set3(texel->color, 0.0f, 0.0f, 0.0f);
	set3(texel->glow, 0.0f, 0.0f, 0.0f);
	texel->alpha = 1.0f;
	texel->height = 0.0f;
	texel->roughness = 0.9f;
	texel->metal = 0.0f;
}

static void paint_over(texel_t *texel, const texel_t *over, float amount)
{
	mix3(texel->color, texel->color, over->color, amount);
	mix3(texel->glow, texel->glow, over->glow, amount);
	texel->height = mixf(texel->height, over->height, amount);
	texel->roughness = mixf(texel->roughness, over->roughness, amount);
	texel->metal = mixf(texel->metal, over->metal, amount);
}

// Old wood: along and across its grain (meters), a piece of its own by its
// seed; half_width: how wide the piece is, for its knots. gray: how far the
// weather has got (0..1)
static void wood_texel(float along, float across, float half_width, uint32_t seed, float gray, texel_t *texel)
{
	float knot_body = 0.0f;
	float knot_rings = 0.0f;
	float knot_shade = 0.0f;
	float a;
	float rings;
	float streak;
	float fiber;
	float broad;
	float weather;
	float crack;
	float value;
	int knot_cell = (int)floorf(along / 0.42f);
	float brown[3];
	float silver[3];
	float red[3];

	// The grain pushed aside round its knots
	a = across;
	for (int k = knot_cell - 1; k <= knot_cell + 1; k++)
	{
		if (hash_unit_of(k, 1, seed) < 0.55f)
		{
			float knot_along = ((float)k + 0.15f + 0.7f * hash_unit_of(k, 2, seed)) * 0.42f;
			float knot_across = (hash_unit_of(k, 3, seed) - 0.5f) * 1.2f * half_width;
			float radius = (0.0045f + 0.0075f * hash_unit_of(k, 4, seed)) * clampf(half_width / 0.05f, 0.6f, 1.5f);
			float dx = along - knot_along;
			float dy = across - knot_across;
			float q = (dx * dx / 10.0f + dy * dy) / (radius * radius * 5.0f);
			float from = sqrtf(dx * dx / 1.6f + dy * dy) / radius * (1.0f + 0.18f * ripple_of(dx / radius + 9.0f, dy / radius + 9.0f, 2, seed + 5u));

			a -= dy * 0.72f / (1.0f + q);
			knot_shade = knot_shade > expf(-q) ? knot_shade : expf(-q);
			if (from < 1.15f)
			{
				knot_body = 1.0f - smoothstep_of(0.85f, 1.1f, from);
				knot_rings = 0.5f + 0.5f * cosf(from * 14.0f);
				knot_rings *= smoothstep_of(0.05f, 0.35f, from);
			}
		}
	}
	a += 0.0028f * ripple_of(along * 4.0f, across * 28.0f, 2, seed + 11u) + 0.010f * ripple_of(along * 1.4f, 3.3f, 2, seed + 12u);
	rings = 0.5f + 0.5f * sinf(2.0f * PI_VALUE * (a / 0.0082f + 2.2f * fractal_of(along * 1.3f, a * 42.0f, 2, seed + 13u)));
	streak = ripple_of(along * 3.2f, a * 210.0f, 3, seed + 14u);
	fiber = ripple_of(along * 24.0f, a * 1150.0f, 2, seed + 15u);
	broad = ripple_of(along * 2.4f, a * 24.0f, 3, seed + 16u);
	weather = fractal_of(along * 6.0f, a * 30.0f, 3, seed + 17u);
	crack = (1.0f - smoothstep_of(0.010f, 0.040f, fabsf(ripple_of(along * 2.0f, a * 62.0f, 2, seed + 18u)))) * smoothstep_of(0.52f, 0.68f, fractal_of(along * 5.0f, a * 34.0f, 2, seed + 19u));
	value = 1.0f + 0.36f * streak + 0.26f * fiber + 0.27f * broad + 0.20f * (rings - 0.5f) - 0.24f * knot_shade;
	set3(brown, 0.47f, 0.345f, 0.235f);
	set3(silver, 0.56f, 0.50f, 0.425f);
	set3(red, 0.42f, 0.27f, 0.165f);
	mix3(texel->color, brown, silver, gray * smoothstep_of(0.36f, 0.62f, weather));
	mix3(texel->color, texel->color, red, 0.18f * smoothstep_of(0.50f, 0.70f, fractal_of(along * 4.0f, a * 20.0f, 3, seed + 20u)));
	scale3(texel->color, clampf(value, 0.30f, 1.65f) * (0.86f + 0.28f * hash_unit_of(7, 7, seed)));
	if (knot_body > 0.0f)
	{
		float knot[3];

		set3(knot, 0.25f, 0.155f, 0.09f);
		scale3(knot, 0.55f + 0.75f * knot_rings);
		mix3(texel->color, texel->color, knot, 0.9f * knot_body);
	}
	scale3(texel->color, 1.0f - 0.78f * crack);
	texel->height = 0.00055f * streak + 0.00030f * fiber + 0.00030f * rings - 0.0022f * crack + 0.0005f * knot_body * knot_rings;
	texel->roughness = clampf(0.80f + 0.10f * fiber, 0.0f, 1.0f);
	texel->metal = 0.0f;
	texel->alpha = 1.0f;
	set3(texel->glow, 0.0f, 0.0f, 0.0f);
}

// Forged iron, rusting
static void iron_texel(float x, float y, uint32_t seed, texel_t *texel)
{
	float hammer = ripple_of(x * 85.0f, y * 85.0f, 2, seed + 71u);
	float pits = ripple_of(x * 330.0f, y * 330.0f, 3, seed + 72u);
	float rust = smoothstep_of(0.44f, 0.72f, fractal_of(x * 48.0f, y * 48.0f, 4, seed + 73u) + 0.06f * pits);
	float dark[3];
	float rusty[3];

	set3(dark, 0.158f, 0.142f, 0.130f);
	set3(rusty, 0.285f, 0.178f, 0.120f);
	mix3(texel->color, dark, rusty, 0.75f * rust);
	scale3(texel->color, 1.0f + 0.35f * pits + 0.25f * hammer);
	texel->height = 0.0007f * hammer + 0.00025f * pits;
	texel->roughness = 0.52f + 0.36f * rust;
	texel->metal = 0.75f * (1.0f - rust);
	texel->alpha = 1.0f;
	set3(texel->glow, 0.0f, 0.0f, 0.0f);
}

// A thing of iron laid on: its outline's distance, how far it stands out, how
// wide its edge is rounded
static void lay_iron(texel_t *texel, float x, float y, float distance, float level, float bevel, float soft)
{
	float cover = cover_of(distance, soft);

	if (cover > 0.0f)
	{
		texel_t iron;

		iron_texel(x, y, 1u, &iron);
		iron.height += texel->height * 0.3f + level * (0.45f + 0.55f * round_of(distance, bevel));
		// (worn bright along its edges)
		scale3(iron.color, 1.0f + 0.35f * (1.0f - smoothstep_of(0.0f, bevel, -distance)));
		paint_over(texel, &iron, cover);
	}
}

// A forged nail's head
static void lay_nail(texel_t *texel, float x, float y, float cx, float cy, float radius, float soft)
{
	float uneven = 1.0f + 0.14f * ripple_of(x * 170.0f + cx * 31.0f, y * 170.0f, 2, 81u);
	float distance = disc_distance(x, y, cx, cy, radius) * uneven;

	// (the wood stained round it)
	if (distance < 1.4f * radius && distance > 0.0f)
	{
		scale3(texel->color, 1.0f - 0.38f * (1.0f - distance / (1.4f * radius)));
	}
	lay_iron(texel, x, y, distance, radius * 0.75f, radius, soft);
}

static void stone_texel(float x, float y, texel_t *texel)
{
	float grain = ripple_of(x * 38.0f, y * 38.0f, 4, 91u);
	float fine = ripple_of(x * 240.0f, y * 240.0f, 3, 92u);
	float broad = ripple_of(x * 9.0f, y * 9.0f, 3, 93u);
	float pits = smoothstep_of(0.70f, 0.80f, fractal_of(x * 130.0f, y * 130.0f, 2, 94u));
	float pale[3];
	float stain[3];

	set3(pale, 0.66f, 0.58f, 0.48f);
	set3(stain, 0.43f, 0.37f, 0.29f);
	mix3(texel->color, pale, stain, smoothstep_of(-0.35f, 0.75f, broad + 0.5f * grain));
	scale3(texel->color, (1.0f + 0.22f * fine + 0.12f * grain) * (1.0f - 0.45f * pits));
	texel->height = 0.0009f * grain + 0.0002f * fine - 0.0012f * pits;
	texel->roughness = 0.92f;
	texel->metal = 0.0f;
	texel->alpha = 1.0f;
	set3(texel->glow, 0.0f, 0.0f, 0.0f);
}

// Moss and dirt gathered (amount: 0 .. 1 how likely here)
static void lay_moss(texel_t *texel, float x, float y, float amount)
{
	float there = smoothstep_of(0.62f, 0.76f, fractal_of(x * 42.0f, y * 42.0f, 4, 101u) + 0.34f * amount - 0.12f) * clampf(amount * 3.0f, 0.0f, 1.0f);
	float moss[3];

	set3(moss, 0.27f, 0.28f, 0.13f);
	scale3(moss, 0.8f + 0.6f * fractal_of(x * 400.0f, y * 400.0f, 2, 102u));
	mix3(texel->color, texel->color, moss, 0.75f * there);
	texel->height += 0.0010f * there;
	texel->roughness = mixf(texel->roughness, 0.95f, there);
}

// Old paint on what is there: worn through in flakes, more along the grain
// (along, across: the wood's); amount: how much of the shape covers here
static void lay_paint(texel_t *texel, const float paint[3], float along, float across, float wear, float amount)
{
	float flakes = fractal_of(along * 30.0f, across * 95.0f, 4, 111u);
	float scratches = fractal_of(along * 9.0f, across * 420.0f, 2, 112u);
	float left = 1.0f - smoothstep_of(0.600f, 0.640f, flakes * 0.62f + scratches * 0.38f + wear);
	float shade = 1.0f + 0.32f * ripple_of(along * 14.0f, across * 40.0f, 4, 113u) + 0.10f * ripple_of(along * 60.0f, across * 900.0f, 2, 114u);
	float color[3];
	float cover = left * amount;

	set3(color, paint[0] * shade, paint[1] * shade, paint[2] * shade);
	mix3(texel->color, texel->color, color, 0.93f * cover);
	texel->height += 0.0004f * cover;
	texel->roughness = mixf(texel->roughness, 0.70f, cover);
}

// Old glass, the sky and the trees outside in it, each pane set a little
// askew (so each shows another bit of them); behind it a lit room after dark.
// edge: how far the point is from its pane's edge, reach: how far that gets
static void glass_texel(float x, float y, int pane, float edge, float reach, float dirt, texel_t *texel)
{
	float shift_x = (hash_unit_of(pane, 1, 121u) - 0.5f) * 0.10f;
	float shift_y = (hash_unit_of(pane, 2, 121u) - 0.5f) * 0.10f;
	float wave = 0.012f * ripple_of(x * 24.0f, y * 24.0f, 2, 122u);
	float sky = smoothstep_of(0.38f, 0.66f, fractal_of((x + shift_x + wave) * 7.0f, (y + shift_y) * 5.5f, 5, 123u) + 0.05f * (hash_unit_of(pane, 3, 121u) - 0.5f));
	float leaves = smoothstep_of(0.36f, 0.74f, fractal_of((x + shift_x + wave) * 34.0f + 0.4f * (y + shift_y) * 34.0f, (y + shift_y) * 34.0f - 0.4f * (x + shift_x) * 34.0f, 5, 124u));
	float film = fractal_of(x * 26.0f, y * 13.0f, 4, 125u);
	float specks = smoothstep_of(0.66f, 0.76f, fractal_of(x * 210.0f, y * 210.0f, 2, 126u));
	float inside = clampf(edge / reach, 0.0f, 1.0f);
	float dark[3] = { 0.205f, 0.220f, 0.207f };
	float foliage[3] = { 0.325f, 0.325f, 0.245f };
	float bright[3] = { 0.490f, 0.530f, 0.520f };
	float grime[3] = { 0.430f, 0.410f, 0.330f };
	float amber[3] = { 0.74f, 0.47f, 0.165f };
	float olive[3] = { 0.50f, 0.44f, 0.165f };
	float tint = 0.92f + 0.16f * hash_unit_of(pane, 4, 121u);

	mix3(texel->color, dark, foliage, 0.8f * leaves);
	mix3(texel->color, texel->color, bright, 0.85f * sky * (0.75f + 0.25f * leaves));
	texel->color[1] *= tint;
	mix3(texel->color, texel->color, grime, clampf(dirt * smoothstep_of(0.25f, 0.70f, film) + 0.45f * (1.0f - smoothstep_of(0.0f, 0.010f, edge)) * film + 0.25f * specks, 0.0f, 1.0f));
	texel->height = 0.0012f + 0.0006f * ripple_of(x * 28.0f + shift_x * 40.0f, y * 28.0f, 2, 127u) + (shift_x * x + shift_y * y) * 0.06f;
	texel->roughness = clampf(0.10f + 0.45f * dirt * film + 0.3f * specks, 0.0f, 1.0f);
	texel->metal = 0.0f;
	texel->alpha = 1.0f;
	// The room's light: a warm pane, a greenish one; brightest in its middle
	mix3(texel->glow, olive, amber, hash_unit_of(pane, 5, 121u));
	scale3(texel->glow, (0.48f + 0.52f * inside * inside) * (0.45f + 1.10f * fractal_of(x * 60.0f + 0.5f * y * 60.0f, y * 60.0f - 0.5f * x * 60.0f, 5, 128u))
		* (0.80f + 0.4f * hash_unit_of(pane, 6, 121u)) * (1.0f - 0.5f * dirt * film));
}

// The lead between panes (distance from its middle line)
static void lay_lead(texel_t *texel, float x, float y, float from_middle, float width, float soft)
{
	float distance = from_middle - 0.5f * width;
	float cover = cover_of(distance, soft);

	if (cover > 0.0f)
	{
		texel_t lead;

		clear_texel(&lead);
		set3(lead.color, 0.205f, 0.195f, 0.180f);
		scale3(lead.color, 1.0f + 0.5f * ripple_of(x * 160.0f, y * 160.0f, 3, 131u));
		lead.height = 0.0012f + 0.0028f * round_of(distance, 0.5f * width);
		lead.roughness = 0.62f;
		lead.metal = 0.35f;
		paint_over(texel, &lead, cover);
	}
}

// Panes in a lattice: distance to the nearest came, which pane, how far from
// a came a pane's middle is
static float diamond_lattice(float x, float y, float across, float down, int *pane_out, float *reach_out)
{
	float a = x / across + y / down;
	float b = x / across - y / down;
	float steep = sqrtf(1.0f / (across * across) + 1.0f / (down * down));
	float da = fabsf(a - floorf(a + 0.5f)) / steep;
	float db = fabsf(b - floorf(b + 0.5f)) / steep;

	*pane_out = (int)floorf(a) * 131 + (int)floorf(b);
	*reach_out = 0.5f / steep;
	return da < db ? da : db;
}

static float square_lattice(float x, float y, float across, float down, int *pane_out, float *reach_out)
{
	float dx = fabsf(x / across - floorf(x / across + 0.5f)) * across;
	float dy = fabsf(y / down - floorf(y / down + 0.5f)) * down;

	*pane_out = (int)floorf(x / across) * 131 + (int)floorf(y / down);
	*reach_out = 0.5f * (across < down ? across : down);
	return dx < dy ? dx : dy;
}

// A wooden bar laid on (a frame's, a muntin's): upright or level, painted or not
static void lay_bar(texel_t *texel, float x, float y, float distance, bool upright, float half_width, float level, uint32_t seed, const float *paint, float wear, float soft)
{
	float cover = cover_of(distance, soft);

	if (cover > 0.0f)
	{
		texel_t wood;

		wood_texel(upright ? y : x, upright ? x : y, half_width, seed, 0.8f, &wood);
		if (paint != NULL)
		{
			lay_paint(&wood, paint, upright ? y : x, upright ? x : y, wear, 1.0f);
		}
		wood.height += level * (0.5f + 0.5f * round_of(distance, 0.006f));
		scale3(wood.color, 0.72f + 0.28f * smoothstep_of(0.0f, 0.005f, -distance));
		paint_over(texel, &wood, cover);
	}
}

// A window's own frame, round the cell's edge: the uprights whole, the level
// pieces between them
static void lay_frame(texel_t *texel, float x, float y, float wide, float high, float width, const float *paint, float wear, float soft)
{
	float level = 0.014f;

	lay_bar(texel, x, y, y < 0.5f * high ? y - width : high - width - y, false, 0.5f * width, level, 141u + (y < 0.5f * high ? 0u : 1u), paint, wear, soft);
	lay_bar(texel, x, y, x < 0.5f * wide ? x - width : wide - width - x, true, 0.5f * width, level + 0.001f, 143u + (x < 0.5f * wide ? 0u : 1u), paint, wear, soft);
}

// Boards standing side by side, no two as wide, a dark gap between
static void boards_texel(float x, float y, float wide, float high, int count, float gray, uint32_t seed, texel_t *texel)
{
	float left = 0.0f;
	float right = wide;
	int board = 0;
	float half;
	float in;

	for (int k = 0; k < count; k++)
	{
		float edge = k == count - 1 ? wide + 1.0f : ((float)(k + 1) + 0.30f * (hash_unit_of(k, 1, seed) - 0.5f)) * wide / (float)count;

		if (x < edge)
		{
			board = k;
			right = edge;
			break;
		}
		left = edge;
	}
	half = 0.5f * ((right > wide ? wide : right) - left);
	in = x - left < right - x ? x - left : right - x;
	if (board == 0)
	{
		in = right - x;
	}
	wood_texel(y + (float)board * 1.7f, x - left - half, half, seed + (uint32_t)board * 37u, gray, texel);
	in += 0.0010f * ripple_of(y * 30.0f, (float)board * 9.0f, 3, seed + 3u);
	texel->height += 0.008f * round_of(-in, 0.006f) + 0.003f * hash_unit_of(board, 2, seed);
	scale3(texel->color, 0.12f + 0.88f * smoothstep_of(0.0006f, 0.0045f, in));
	// (wet and green at the foot)
	lay_moss(texel, x, y, 0.75f * smoothstep_of(0.86f, 1.0f, y / high));
	scale3(texel->color, 1.0f - 0.22f * smoothstep_of(0.88f, 1.0f, y / high));
}

// A strap hinge from the left edge: tapering, nailed, its end round or a disc
static void lay_strap(texel_t *texel, float x, float y, float at, float length, float half_width, float disc, float soft)
{
	float u = clampf(x / length, 0.0f, 1.0f);
	float width = half_width * (1.15f - 0.40f * u + 0.05f * ripple_of(x * 30.0f, at * 7.0f, 2, 151u));
	float distance = box_distance(x, y, -0.02f, at - width, length, at + width, 0.3f * half_width);
	int nails = disc > 0.0f ? 5 : 4;

	// (the knuckle it turns on)
	distance = fminf(distance, box_distance(x, y, -0.02f, at - 1.45f * half_width, 0.9f * half_width, at + 1.45f * half_width, 0.2f * half_width));
	if (disc > 0.0f)
	{
		distance = fminf(distance, disc_distance(x, y, length, at, disc));
	}
	lay_iron(texel, x, y, distance, 0.006f, 0.0035f, soft);
	for (int k = 0; k < nails; k++)
	{
		lay_nail(texel, x, y, disc > 0.0f && k == nails - 1 ? length : length * (0.16f + 0.76f * (float)k / (float)(nails - 1)), at, 0.42f * half_width, soft);
	}
}

// A ring of iron hanging from its staple
static void lay_ring(texel_t *texel, float x, float y, float cx, float cy, float radius, float thick, float soft)
{
	lay_nail(texel, x, y, cx, cy - radius, 2.1f * thick, soft);
	lay_iron(texel, x, y, fabsf(disc_distance(x, y, cx, cy, radius)) - thick, 0.016f, thick, soft);
	lay_iron(texel, x, y, box_distance(x, y, cx - 0.8f * thick, cy - radius - 1.6f * thick, cx + 0.8f * thick, cy - radius + 1.6f * thick, 0.3f * thick), 0.020f, thick, soft);
}

// The sawn end of a beam: rings round a heart off to one side, checks out
// from it (s, t: 0..1 over the end)
static void end_grain_texel(float s, float t, float heart_s, float heart_t, const float (*checks)[2], int check_count, texel_t *texel)
{
	float ds = s - heart_s;
	float dt = t - heart_t;
	float from = sqrtf(ds * ds + dt * dt);
	float angle = atan2f(dt, ds);
	float out_of_round = from * (1.0f + 0.10f * ripple_of(ds / (from + 0.02f) * 1.6f + 5.0f, dt / (from + 0.02f) * 1.6f + 5.0f, 2, 161u)) + 0.012f * ripple_of(s * 9.0f, t * 9.0f, 2, 162u);
	float phase = out_of_round * 27.0f + 2.4f * noise_of(out_of_round * 9.0f, 0.5f, 163u);
	float within = phase - floorf(phase);
	float late = smoothstep_of(0.45f, 0.88f, within) * (1.0f - smoothstep_of(0.93f, 1.0f, within));
	float rays = ripple_of(angle * 34.0f + 200.0f, from * 9.0f, 3, 164u);
	float saw = ripple_of((s + 0.25f * t) * 7.0f, (t - 0.25f * s) * 120.0f, 2, 165u);
	float blotch = ripple_of(s * 6.0f, t * 6.0f, 3, 166u);
	float grit = ripple_of(s * 150.0f, t * 150.0f, 2, 167u);
	float crack = 0.0f;
	float light[3];
	float dark[3];

	set3(light, 0.585f, 0.430f, 0.310f);
	set3(dark, 0.300f, 0.205f, 0.135f);
	mix3(texel->color, light, dark, clampf(0.10f + 0.72f * late, 0.0f, 1.0f));
	scale3(texel->color, (1.0f + 0.20f * rays + 0.12f * saw + 0.24f * blotch + 0.20f * grit) * (1.0f - 0.35f * (1.0f - smoothstep_of(0.0f, 0.05f, from))));
	texel->height = 0.0007f * late + 0.0003f * rays + 0.0003f * saw + 0.0002f * grit;
	for (int k = 0; k < check_count; k++)
	{
		float at = checks[k][0] + 0.10f * ripple_of(from * 9.0f, (float)k * 5.0f, 3, 168u);
		float off = angle - at;
		float width = checks[k][1] * smoothstep_of(0.0f, 0.55f, from) * (1.0f + 0.5f * ripple_of(from * 24.0f, (float)k * 3.0f, 2, 169u));

		off = fabsf(off - 2.0f * PI_VALUE * floorf(off / (2.0f * PI_VALUE) + 0.5f)) * from;
		if (off < width + 0.004f && from > 0.02f)
		{
			crack = fmaxf(crack, (1.0f - smoothstep_of(0.55f * width, width + 0.0025f, off)) * smoothstep_of(0.0f, 0.004f, width));
		}
	}
	scale3(texel->color, 1.0f - 0.90f * crack);
	texel->height -= 0.0060f * crack;
	texel->roughness = 0.86f;
	texel->metal = 0.0f;
	texel->alpha = 1.0f;
	set3(texel->glow, 0.0f, 0.0f, 0.0f);
	// (its edges knocked round, darker)
	{
		float edge = fminf(fminf(s, 1.0f - s), fminf(t, 1.0f - t));

		scale3(texel->color, 0.66f + 0.34f * smoothstep_of(0.0f, 0.07f, edge));
	}
}

// A sign's board: planks lying down, iron bound and riveted, two rings to
// hang it by
static void sign_board(float x, float y, float wide, float high, uint32_t seed, float gray, float soft, texel_t *texel)
{
	float left = 0.03f;
	float right = wide - 0.03f;
	float top = 0.045f;
	float bottom = high - 0.017f;
	float band = 0.024f;
	float outline = box_distance(x, y, left, top, right, bottom, 0.004f) + 0.0012f * ripple_of(x * 60.0f, y * 60.0f, 2, 171u);
	float plank_high = (bottom - top) / 4.0f;
	int plank = (int)clampf(floorf((y - top) / plank_high), 0.0f, 3.0f);
	float in = y - top - (float)plank * plank_high;
	float alpha = cover_of(outline, soft);

	in = fminf(plank > 0 ? in : 1.0f, plank < 3 ? plank_high - in : 1.0f);
	wood_texel(x, y - top - ((float)plank + 0.5f) * plank_high, 0.5f * plank_high, seed + (uint32_t)plank * 41u, gray, texel);
	scale3(texel->color, 0.18f + 0.82f * smoothstep_of(0.0004f, 0.0030f, in));
	texel->height += 0.004f * round_of(-in, 0.004f);
	// (the bands: a frame as wide as band)
	lay_iron(texel, x, y, fmaxf(outline, -outline - band), 0.006f, 0.0045f, soft);
	for (int k = 0; k < 4; k++)
	{
		lay_nail(texel, x, y, k % 2 == 0 ? left + 0.5f * band : right - 0.5f * band, k < 2 ? top + 0.5f * band : bottom - 0.5f * band, 0.0068f, soft);
	}
	for (int k = 1; k < 8; k++)
	{
		float at = left + (right - left) * (float)k / 8.0f;

		lay_nail(texel, x, y, at, top + 0.5f * band, 0.0040f, soft);
		lay_nail(texel, x, y, at, bottom - 0.5f * band, 0.0040f, soft);
	}
	for (int k = 0; k < 2; k++)
	{
		float ring = fabsf(disc_distance(x, y, wide * (0.25f + 0.5f * (float)k), 0.028f, 0.0175f)) - 0.0070f;
		float strap = box_distance(x, y, wide * (0.25f + 0.5f * (float)k) - 0.011f, 0.034f, wide * (0.25f + 0.5f * (float)k) + 0.011f, top + 0.030f, 0.003f);

		if (ring < soft || strap < soft)
		{
			if (alpha < 0.5f)
			{
				clear_texel(texel);
			}
			lay_iron(texel, x, y, strap, 0.008f, 0.004f, soft);
			lay_iron(texel, x, y, ring, 0.012f, 0.0058f, soft);
			alpha = fmaxf(alpha, fmaxf(cover_of(ring, soft), cover_of(strap, soft)));
		}
	}
	texel->alpha = alpha;
}

// The line of a pretzel's rope, about its middle (meters): from one end over
// the twist, round one lobe, along the bottom, round the other and back
static const float pretzel_points[][2] =
{
	{ -0.078f, 0.066f }, { -0.040f, 0.030f }, { 0.004f, -0.006f }, { 0.034f, -0.052f }, { 0.074f, -0.078f }, { 0.116f, -0.056f }, { 0.124f, 0.000f }, { 0.098f, 0.054f },
	{ 0.050f, 0.084f }, { 0.000f, 0.092f }, { -0.050f, 0.084f }, { -0.098f, 0.054f }, { -0.124f, 0.000f }, { -0.116f, -0.056f }, { -0.074f, -0.078f }, { -0.034f, -0.052f },
	{ -0.004f, -0.006f }, { 0.040f, 0.030f }, { 0.078f, 0.066f },
};

static float pretzel_distance(float x, float y)
{
	int count = (int)(sizeof(pretzel_points) / sizeof(pretzel_points[0]));
	float nearest = 1e9f;

	for (int k = 0; k + 1 < count; k++)
	{
		const float *a = pretzel_points[k > 0 ? k - 1 : 0];
		const float *b = pretzel_points[k];
		const float *c = pretzel_points[k + 1];
		const float *d = pretzel_points[k + 2 < count ? k + 2 : count - 1];
		float before[2] = { b[0], b[1] };

		// (a smooth line through the points)
		for (int i = 1; i <= 5; i++)
		{
			float t = (float)i / 5.0f;
			float at[2];

			for (int m = 0; m < 2; m++)
			{
				at[m] = 0.5f * (2.0f * b[m] + (c[m] - a[m]) * t + (2.0f * a[m] - 5.0f * b[m] + 4.0f * c[m] - d[m]) * t * t + (3.0f * b[m] - a[m] - 3.0f * c[m] + d[m]) * t * t * t);
			}
			nearest = fminf(nearest, segment_distance(x, y, before[0], before[1], at[0], at[1], NULL));
			before[0] = at[0];
			before[1] = at[1];
		}
	}
	return nearest;
}

// What a sign shows, in worn paint, in the middle of its board
static void sign_symbol(int cell, float x, float y, float soft, texel_t *texel)
{
	float cream[3] = { 0.69f, 0.61f, 0.47f };
	float black[3] = { 0.135f, 0.122f, 0.112f };
	float crust[3] = { 0.56f, 0.27f, 0.09f };
	float line[3] = { 0.40f, 0.32f, 0.23f };
	float u = (x - 0.5f) / 1.24f;          // from the picture's middle (meters; drawn a little small)
	float v = (y - 0.262f) / 1.24f;

	soft /= 1.24f;
	switch (cell)
	{
	case HOUSE_CELL_SIGN_INN:
	{
		// A tankard of staves, its handle, its foam
		float body = box_distance(u, v, -0.092f - 0.06f * v, -0.075f, 0.040f + 0.06f * v, 0.142f, 0.008f);
		float handle = fmaxf(fabsf(box_distance(u, v, -0.02f, -0.030f, 0.100f, 0.090f, 0.050f)) - 0.0115f, 0.036f - u);
		float foam = 1.0f;
		float bands = fminf(fabsf(v + 0.030f), fabsf(v - 0.110f)) - 0.0055f;
		float stave = fabsf((u + 0.026f) / 0.027f - floorf((u + 0.026f) / 0.027f + 0.5f)) * 0.027f - 0.0013f;

		for (int k = 0; k < 9; k++)
		{
			foam = fminf(foam, disc_distance(u, v, -0.108f + 0.0205f * (float)k, -0.090f - 0.026f * hash_unit_of(k, 1, 181u) * (k > 0 && k < 8 ? 1.0f : 0.0f), 0.021f + 0.009f * hash_unit_of(k, 2, 181u)));
		}
		foam = fminf(foam, box_distance(u, v, -0.128f, -0.062f, -0.100f, -0.022f + 0.02f * hash_unit_of(3, 3, 181u), 0.013f));
		lay_paint(texel, cream, x, y, 0.0f, cover_of(fminf(fminf(body, handle), foam), soft));
		if (body < 0.0f && foam > 0.0f)
		{
			lay_paint(texel, line, x, y, 0.0f, cover_of(fminf(fabsf(bands) - 0.0012f, fmaxf(stave, -1.0f)), soft));
		}
		if (foam < 0.0f && foam > -0.004f)
		{
			lay_paint(texel, line, x, y, 0.02f, 0.7f);
		}
		break;
	}
	case HOUSE_CELL_SIGN_SMITH:
	{
		// An anvil: its face, its horn, its waist, its feet
		float half = v < -0.020f ? 0.075f : (v < 0.058f ? mixf(0.075f, 0.036f, smoothstep_of(-0.030f, 0.030f, v)) : mixf(0.036f, 0.092f, smoothstep_of(0.055f, 0.098f, v)));
		float body = fmaxf(fabsf(u) - half, fmaxf(-0.072f - v, v - 0.112f));
		float horn = fmaxf(fmaxf(-0.072f - v, u - 0.02f), v + 0.072f - 0.062f * sqrtf(clampf((u + 0.172f) / 0.10f, 0.0f, 1.0f)));
		float heel = box_distance(u, v, 0.02f, -0.072f, 0.142f, -0.038f, 0.003f);
		float arch = -disc_distance(u, v, 0.0f, 0.124f, 0.030f);

		horn = u < -0.172f ? 1.0f : horn;
		lay_paint(texel, black, x, y, -0.02f, cover_of(fmaxf(fminf(fminf(body, horn), heel), arch), soft));
		break;
	}
	case HOUSE_CELL_SIGN_BAKER:
	{
		float from = pretzel_distance(u, v);
		float distance = from - 0.0205f;
		float glazed[3];

		mix3(glazed, crust, cream, 0.32f * smoothstep_of(0.010f, 0.0f, from));
		scale3(glazed, 0.62f + 0.38f * smoothstep_of(0.0f, 0.007f, -distance));
		lay_paint(texel, glazed, x, y, -0.03f, cover_of(distance, soft));
		// (salt)
		if (distance < -0.004f && hash_unit_of((int)floorf(x / 0.0075f), (int)floorf(y / 0.0075f), 183u) < 0.16f)
		{
			float gx = (floorf(x / 0.0075f) + 0.5f) * 0.0075f;
			float gy = (floorf(y / 0.0075f) + 0.5f) * 0.0075f;

			lay_paint(texel, cream, x, y, -0.05f, cover_of(disc_distance(x, y, gx, gy, 0.0024f), soft));
		}
		break;
	}
	case HOUSE_CELL_SIGN_TAILOR:
	{
		// Shears, open: two blades across each other, a bow to each
		float along;
		float distance = 1.0f;

		for (int k = 0; k < 2; k++)
		{
			float side = k == 0 ? 1.0f : -1.0f;
			float blade = segment_distance(side * u, v, -0.082f, -0.105f, 0.066f, 0.082f, &along);

			distance = fminf(distance, blade - mixf(0.007f, 0.0135f, smoothstep_of(0.0f, 0.5f, along)));
			distance = fminf(distance, fabsf(disc_distance(side * u, v, 0.086f, 0.106f, 0.0225f)) - 0.0078f);
		}
		distance = fmaxf(distance, 0.0045f - sqrtf(u * u + (v + 0.004f) * (v + 0.004f)));
		lay_paint(texel, black, x, y, -0.02f, cover_of(distance, soft));
		break;
	}
	case HOUSE_CELL_SIGN_HERBALIST:
	{
		// A mortar, its pestle, a sprig
		float bowl = fmaxf(sqrtf(u * u / (1.12f * 1.12f) + (v - 0.010f) * (v - 0.010f)) - 0.098f, 0.010f - v);
		float rim = box_distance(u, v, -0.124f, -0.002f, 0.124f, 0.022f, 0.008f);
		float foot = box_distance(u, v, -0.052f, 0.098f, 0.052f, 0.118f, 0.005f);
		float along;
		float pestle = segment_distance(u, v, 0.018f, 0.000f, 0.098f, -0.112f, &along) - mixf(0.0085f, 0.0165f, along);
		float sprig = segment_distance(u, v, -0.070f, 0.000f, -0.098f, -0.108f, &along) - 0.0026f;

		for (int k = 0; k < 5; k++)
		{
			float at = 0.20f + 0.18f * (float)k;
			float sx = mixf(-0.070f, -0.098f, at);
			float sy = mixf(0.0f, -0.108f, at);
			float side = k % 2 == 0 ? 1.0f : -1.0f;
			float leaf = segment_distance(u, v, sx, sy, sx + side * 0.027f, sy - 0.015f, &along);

			sprig = fminf(sprig, leaf - 0.0072f * sinf(PI_VALUE * clampf(along, 0.05f, 0.95f)));
		}
		lay_paint(texel, cream, x, y, 0.0f, cover_of(fminf(fminf(fminf(bowl, rim), foot), fminf(pestle, sprig)), soft));
		if (rim < 0.0f || bowl < 0.0f)
		{
			lay_paint(texel, line, x, y, 0.0f, cover_of(fabsf(rim) - 0.0016f, soft));
		}
		break;
	}
	case HOUSE_CELL_SIGN_BOAR:
	{
		// A frying pan
		float flat = sqrtf((u - 0.035f) * (u - 0.035f) / (1.18f * 1.18f) + (v - 0.022f) * (v - 0.022f) / (0.86f * 0.86f));
		float along;
		float handle = segment_distance(u, v, -0.045f, -0.024f, -0.150f, -0.104f, &along);
		float pan = fminf(flat - 0.100f, handle - mixf(0.0105f, 0.0165f, along));
		float worn[3] = { 0.36f, 0.32f, 0.28f };

		pan = fmaxf(pan, 0.0065f - disc_distance(u, v, -0.148f, -0.102f, 0.0f));
		lay_paint(texel, black, x, y, -0.03f, cover_of(pan, soft));
		lay_paint(texel, worn, x, y, 0.01f, cover_of(fabsf(flat - 0.082f) - 0.0022f, soft));
		break;
	}
	default:
		break;
	}
}

// A dial's roman numbers, one to twelve: strokes from (x0, y0) to (x1, y1), a
// letter's height 1 (y 0 its foot)
static float numeral_distance(int number, float x, float y)
{
	static const char *const numerals[12] = { "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII" };
	const char *text = numerals[number - 1];
	float width = 0.0f;
	float nearest = 1e9f;
	float at;

	for (const char *letter = text; *letter != '\0'; letter++)
	{
		width += *letter == 'I' ? 0.30f : 0.68f;
	}
	at = -0.5f * width;
	for (const char *letter = text; *letter != '\0'; letter++)
	{
		float own = *letter == 'I' ? 0.30f : 0.68f;
		float left = at + 0.06f;
		float right = at + own - 0.06f;

		if (*letter == 'I')
		{
			nearest = fminf(nearest, segment_distance(x, y, at + 0.5f * own, 0.0f, at + 0.5f * own, 1.0f, NULL) - 0.065f);
		}
		else if (*letter == 'V')
		{
			nearest = fminf(nearest, segment_distance(x, y, left, 1.0f, 0.5f * (left + right), 0.0f, NULL) - 0.070f);
			nearest = fminf(nearest, segment_distance(x, y, right, 1.0f, 0.5f * (left + right), 0.0f, NULL) - 0.035f);
		}
		else
		{
			nearest = fminf(nearest, segment_distance(x, y, left, 1.0f, right, 0.0f, NULL) - 0.070f);
			nearest = fminf(nearest, segment_distance(x, y, right, 1.0f, left, 0.0f, NULL) - 0.035f);
		}
		at += own;
	}
	return nearest;
}

static void window_cell(int cell, float x, float y, float wide, float high, float soft, texel_t *texel)
{
	float edge;
	float reach;
	int pane;

	switch (cell)
	{
	case HOUSE_CELL_WINDOW_LEADED_DIAMOND:
		edge = diamond_lattice(x, y, 0.0715f, 0.1111f, &pane, &reach);
		glass_texel(x, y, pane, edge, reach, 0.12f, texel);
		lay_lead(texel, x, y, edge, 0.0072f, soft);
		lay_frame(texel, x, y, wide, high, 0.026f, NULL, 0.0f, soft);
		break;
	case HOUSE_CELL_WINDOW_LEADED_SQUARE:
		edge = square_lattice(x - 0.026f, y - 0.026f, (wide - 0.052f) / 4.0f, (high - 0.052f) / 6.0f, &pane, &reach);
		glass_texel(x, y, pane, edge, reach, 0.15f, texel);
		lay_lead(texel, x, y, edge, 0.0100f, soft);
		lay_frame(texel, x, y, wide, high, 0.026f, NULL, 0.0f, soft);
		break;
	case HOUSE_CELL_WINDOW_FOUR_PANE:
	{
		float paint[3] = { 0.66f, 0.61f, 0.50f };

		edge = square_lattice(x, y, 0.5f * wide, 0.5f * high, &pane, &reach);
		edge = fminf(edge - 0.014f, fminf(fminf(x, wide - x), fminf(y, high - y)) - 0.040f);
		glass_texel(x, y, pane, edge, reach, 0.55f, texel);
		lay_bar(texel, x, y, fabsf(y - 0.5f * high) - 0.0155f, false, 0.0155f, 0.010f, 191u, paint, 0.03f, soft);
		lay_bar(texel, x, y, fabsf(x - 0.5f * wide) - 0.0155f, true, 0.0155f, 0.011f, 192u, paint, 0.03f, soft);
		lay_frame(texel, x, y, wide, high, 0.040f, paint, 0.03f, soft);
		break;
	}
	case HOUSE_CELL_WINDOW_ROUNDELS:
	{
		// Discs of crown glass in a staggered grid, lead and scraps between
		float pitch = high / 9.0f;
		int row = (int)clampf(floorf(y / pitch), 0.0f, 8.0f);
		float shift = row % 2 == 0 ? 0.44f : 0.94f;
		int column = (int)floorf(x / pitch - shift + 0.5f);
		float cx = ((float)column + shift) * pitch;
		float cy = ((float)row + 0.5f) * pitch;
		float from = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
		float radius = 0.0520f;
		float rings;
		float green = hash_unit_of(row, column, 193u);

		pane = row * 131 + column;
		glass_texel(x, y, from < radius ? pane : pane + 7000, fabsf(radius - from), radius, 0.15f, texel);
		if (from < radius)
		{
			float part = from / radius;
			float slant = clampf(-((x - cx) * 0.6f + (y - cy) * 0.8f) / radius, -1.0f, 1.0f);
			float cool[3] = { 0.42f, 0.50f, 0.46f };
			float bottle[3] = { 0.32f, 0.42f, 0.27f };

			// (spun: ripples round the bull's eye)
			rings = 0.5f + 0.5f * cosf(part * 21.0f + 1.5f * noise_of(part * 4.0f, (float)pane, 194u));
			mix3(cool, cool, bottle, smoothstep_of(0.35f, 0.75f, green));
			mix3(texel->color, texel->color, cool, 0.60f);
			scale3(texel->color, (0.70f + 0.42f * rings) * (1.0f + 0.16f * slant * (part > 0.3f ? 1.0f : -1.0f)) * (1.0f + 0.35f * smoothstep_of(0.80f, 0.88f, part)) * (0.50f + 0.50f * smoothstep_of(1.0f, 0.88f, part)));
			texel->height = 0.004f + 0.0009f * rings + 0.0010f * (1.0f - part * part) + 0.0022f * expf(-part * part * 40.0f);
			mix3(texel->glow, texel->glow, cool, 0.55f);
			scale3(texel->glow, (0.35f + 0.75f * rings) * (0.6f + 0.6f * (1.0f - part)));
		}
		else
		{
			scale3(texel->color, 0.42f);
			scale3(texel->glow, 0.04f);
		}
		lay_lead(texel, x, y, fabsf(from - radius - 0.0010f), 0.0050f, soft);
		break;
	}
	case HOUSE_CELL_WINDOW_DIRTY:
	{
		float crack;
		float web;

		edge = diamond_lattice(x, y, 0.0889f, 0.1333f, &pane, &reach);
		glass_texel(x, y, pane, edge, reach, 0.62f, texel);
		// (cracked across a corner; webs up in the others)
		crack = fminf(segment_distance(x, y, 0.02f, 0.10f, 0.19f, 0.24f, NULL), segment_distance(x, y, 0.19f, 0.24f, 0.24f, 0.41f, NULL));
		crack = fminf(crack + 0.0016f * fractal_of(x * 90.0f, y * 90.0f, 2, 195u), segment_distance(x, y, 0.19f, 0.24f, 0.31f, 0.26f, NULL));
		mix3(texel->color, texel->color, (const float[3]){ 0.72f, 0.73f, 0.69f }, 0.75f * cover_of(crack - 0.0009f, soft));
		web = smoothstep_of(0.20f, 0.03f, sqrtf((x - wide) * (x - wide) + y * y));
		mix3(texel->color, texel->color, (const float[3]){ 0.62f, 0.60f, 0.54f }, 0.55f * web * smoothstep_of(0.45f, 0.65f, fractal_of(x * 130.0f, y * 130.0f, 3, 196u)));
		lay_lead(texel, x, y, edge, 0.0072f, soft);
		lay_frame(texel, x, y, wide, high, 0.026f, NULL, 0.0f, soft);
		lay_moss(texel, x, y, 0.55f * smoothstep_of(0.93f, 1.0f, y / high));
		break;
	}
	case HOUSE_CELL_WINDOW_BOARDED:
	{
		static const float planks[3][5] = { { -0.05f, 0.172f, 0.55f, 0.180f, 0.054f }, { -0.05f, 0.335f, 0.55f, 0.640f, 0.058f }, { -0.05f, 0.788f, 0.55f, 0.780f, 0.055f } };

		edge = diamond_lattice(x, y, 0.0715f, 0.1111f, &pane, &reach);
		glass_texel(x, y, pane, edge, reach, 0.3f, texel);
		scale3(texel->color, 0.26f);
		lay_lead(texel, x, y, edge, 0.0066f, soft);
		scale3(texel->color, 0.62f);
		lay_frame(texel, x, y, wide, high, 0.022f, NULL, 0.0f, soft);
		texel->height -= 0.022f;
		for (int k = 0; k < 3; k++)
		{
			const float *plank = planks[k];
			float dx = plank[2] - plank[0];
			float dy = plank[3] - plank[1];
			float length = sqrtf(dx * dx + dy * dy);
			float along = ((x - plank[0]) * dx + (y - plank[1]) * dy) / length;
			float across = ((y - plank[1]) * dx - (x - plank[0]) * dy) / length;
			float distance = fabsf(across) - plank[4] + 0.0035f * ripple_of(along * 26.0f, (float)k * 9.0f, 3, 197u);
			float cover = cover_of(distance, soft);

			if (cover > 0.0f)
			{
				texel_t board;

				wood_texel(along, across, plank[4], 198u + (uint32_t)k * 9u, 0.9f, &board);
				board.height += 0.020f + 0.006f * round_of(distance, 0.007f);
				scale3(board.color, 0.62f + 0.38f * smoothstep_of(0.0f, 0.006f, -distance));
				paint_over(texel, &board, cover);
			}
			for (int n = 0; n < 4; n++)
			{
				float nail_x = n < 2 ? 0.030f + 0.006f * (float)k : wide - 0.034f;
				float middle = plank[1] + dy * (nail_x - plank[0]) / dx;

				lay_nail(texel, x, y, nail_x, middle + (n % 2 == 0 ? -0.024f : 0.026f), 0.0058f, soft);
			}
		}
		set3(texel->glow, 0.0f, 0.0f, 0.0f);
		break;
	}
	case HOUSE_CELL_WINDOW_BARRED:
		edge = square_lattice(x - 0.020f, y - 0.020f, (wide - 0.040f) / 6.0f, (high - 0.040f) / 9.0f, &pane, &reach);
		glass_texel(x, y, pane, edge, reach, 0.18f, texel);
		lay_lead(texel, x, y, edge, 0.0080f, soft);
		texel->height -= 0.016f;
		for (int k = 1; k <= 3; k++)
		{
			float at = 0.25f * (float)k * wide + 0.0025f * ripple_of(y * 6.0f, (float)k * 5.0f, 2, 199u);

			lay_iron(texel, x, y, fabsf(x - at) - 0.0125f, 0.022f, 0.0125f, soft);
		}
		lay_frame(texel, x, y, wide, high, 0.020f, NULL, 0.0f, soft);
		break;
	default:
		break;
	}
}

static void leaf_cell(int cell, float x, float y, float wide, float high, float soft, texel_t *texel)
{
	switch (cell)
	{
	case HOUSE_CELL_SHUTTER_PLAIN:
	case HOUSE_CELL_SHUTTER_HEART:
	case HOUSE_CELL_SHUTTER_BRACED:
		boards_texel(x, y, wide, high, cell == HOUSE_CELL_SHUTTER_BRACED ? 5 : 4, 0.65f, 201u + (uint32_t)cell * 13u, texel);
		if (cell == HOUSE_CELL_SHUTTER_BRACED)
		{
			float red[3] = { 0.44f, 0.185f, 0.130f };
			float gap = texel->height;

			// (in the gaps too, but dark there)
			scale3(red, 0.35f + 0.65f * smoothstep_of(0.001f, 0.007f, gap));
			lay_paint(texel, red, y, x, -0.012f, 1.0f);
		}
		lay_strap(texel, x, y, 0.205f, 0.435f, 0.0215f, 0.0f, soft);
		lay_strap(texel, x, y, 0.795f, 0.435f, 0.0215f, 0.0f, soft);
		if (cell == HOUSE_CELL_SHUTTER_HEART)
		{
			float hx = fabsf(x - 0.5f * wide);
			float hy = y - 0.485f;
			float lobe = disc_distance(hx, hy, 0.040f, 0.0f, 0.042f);
			// (under the lobes, a point: its sides straight, touching them)
			float point = fmaxf((hx - 0.0744f) * 0.8192f + (hy - 0.0241f) * 0.5736f, fminf(0.0241f - hy, fmaxf(-hy, hx - 0.040f)));
			float heart = fminf(lobe, point);

			// (its cut edge: paler, rounded)
			scale3(texel->color, 1.0f - 0.45f * (1.0f - smoothstep_of(0.0f, 0.007f, heart)));
			texel->height -= 0.004f * (1.0f - smoothstep_of(0.0f, 0.006f, heart));
			texel->alpha = 1.0f - cover_of(heart, soft);
		}
		break;
	case HOUSE_CELL_SHUTTER_LOUVRED:
	{
		float green[3] = { 0.285f, 0.355f, 0.250f };
		float side = 0.060f;
		float end = 0.072f;
		float pitch = (high - 2.0f * end) / 21.0f;
		float part = (y - end) / pitch - floorf((y - end) / pitch);
		int slat = (int)floorf((y - end) / pitch);
		float lower = 1.0f - part;

		// The slats: each leaning out to its lower edge, the dark under it
		wood_texel(x, (part - 0.5f) * pitch, 0.5f * pitch, 211u + (uint32_t)(slat + 40) * 3u, 0.6f, texel);
		lay_paint(texel, green, x, y + (float)slat * 0.31f, 0.010f, 1.0f);
		texel->height += -0.016f + 0.016f * smoothstep_of(0.12f, 0.90f, part) - 0.010f * (1.0f - smoothstep_of(0.0f, 0.05f, lower));
		scale3(texel->color, (0.16f + 0.95f * smoothstep_of(0.10f, 0.58f, part)) * (1.0f + 0.25f * smoothstep_of(0.80f, 0.93f, part)));
		lay_bar(texel, x, y, y < 0.5f * high ? y - end : high - end - y, false, 0.5f * end, 0.012f, 212u + (y < 0.5f * high ? 0u : 1u), green, 0.012f, soft);
		lay_bar(texel, x, y, x < 0.5f * wide ? x - side : wide - side - x, true, 0.5f * side, 0.013f, 214u + (x < 0.5f * wide ? 0u : 1u), green, 0.012f, soft);
		for (int k = 0; k < 2; k++)
		{
			float at = k == 0 ? 0.16f : 0.86f;

			lay_iron(texel, x, y, box_distance(x, y, -0.02f, at - 0.034f, 0.016f, at + 0.034f, 0.004f), 0.010f, 0.006f, soft);
			lay_nail(texel, x, y, 0.028f, at - 0.022f, 0.0050f, soft);
			lay_nail(texel, x, y, 0.028f, at + 0.022f, 0.0050f, soft);
		}
		lay_moss(texel, x, y, 0.60f * smoothstep_of(0.93f, 1.0f, y / high));
		break;
	}
	case HOUSE_CELL_DOOR_STRAPS:
	{
		float plate;
		float hole;

		boards_texel(x, y, wide, high, 5, 0.60f, 221u, texel);
		lay_strap(texel, x, y, 0.445f, 0.735f, 0.0370f, 0.068f, soft);
		lay_strap(texel, x, y, 1.565f, 0.735f, 0.0370f, 0.068f, soft);
		// The lock: a plate, its keyhole; the ring over it
		plate = box_distance(x, y, 0.700f, 1.135f, 0.830f, 1.285f, 0.008f);
		lay_iron(texel, x, y, plate, 0.007f, 0.006f, soft);
		hole = fminf(disc_distance(x, y, 0.765f, 1.195f, 0.0125f), box_distance(x, y, 0.7590f, 1.195f, 0.7710f, 1.240f, 0.001f));
		scale3(texel->color, 1.0f - 0.92f * cover_of(hole, soft));
		texel->height -= 0.010f * cover_of(hole, soft);
		for (int k = 0; k < 4; k++)
		{
			lay_nail(texel, x, y, k % 2 == 0 ? 0.716f : 0.814f, k < 2 ? 1.151f : 1.269f, 0.0085f, soft);
		}
		lay_ring(texel, x, y, 0.765f, 1.040f, 0.082f, 0.0150f, soft);
		break;
	}
	case HOUSE_CELL_DOOR_STUDDED:
	{
		float grille = box_distance(x, y, 0.300f, 0.400f, 0.700f, 0.660f, 0.004f);

		boards_texel(x, y, wide, high, 5, 0.45f, 231u, texel);
		for (int row = 0; row < 16; row++)
		{
			float cy = ((float)row + 0.5f) * 0.125f;

			if (fabsf(y - cy) > 0.05f)
			{
				continue;
			}
			for (int column = 0; column < 8; column++)
			{
				float cx = ((float)column + 0.5f) * 0.125f;

				if (fabsf(x - cx) < 0.05f && box_distance(cx, cy, 0.300f, 0.400f, 0.700f, 0.660f, 0.0f) > 0.03f)
				{
					lay_nail(texel, x, y, cx + 0.008f * (hash_unit_of(row, column, 232u) - 0.5f), cy + 0.008f * (hash_unit_of(row, column, 233u) - 0.5f), 0.0215f, soft);
				}
			}
		}
		// The grille: a hole through, five bars before it, a band round
		if (grille < 0.0f)
		{
			texel_t hole;

			clear_texel(&hole);
			set3(hole.color, 0.035f, 0.032f, 0.030f);
			hole.height = -0.030f;
			paint_over(texel, &hole, cover_of(grille, soft));
			for (int k = 1; k <= 7; k++)
			{
				lay_iron(texel, x, y, fabsf(x - 0.300f - 0.05f * (float)k) - 0.0095f, 0.024f, 0.0095f, soft);
			}
		}
		lay_iron(texel, x, y, fabsf(grille - 0.004f) - 0.0140f, 0.008f, 0.006f, soft);
		lay_ring(texel, x, y, 0.752f, 1.120f, 0.088f, 0.0150f, soft);
		break;
	}
	default:
		break;
	}
}

static void carving_cell(int cell, float x, float y, float wide, float high, float soft, texel_t *texel)
{
	static const float plain_checks[4][2] = { { 0.14f, 0.013f }, { 1.76f, 0.0035f }, { 2.06f, 0.0025f }, { -2.10f, 0.0006f } };
	static const float cracked_checks[7][2] = { { 0.18f, 0.014f }, { -2.46f, 0.022f }, { 1.50f, 0.006f }, { 1.86f, 0.013f }, { 2.20f, 0.007f }, { -0.85f, 0.002f }, { 0.75f, 0.0015f } };
	float s = x / wide;
	float t = y / high;

	switch (cell)
	{
	case HOUSE_CELL_JOIST_END_PLAIN:
		end_grain_texel(s, t, 0.36f, 0.60f, plain_checks, 4, texel);
		break;
	case HOUSE_CELL_END_GRAIN_CRACKED:
		end_grain_texel(s, t, 0.40f, 0.56f, cracked_checks, 7, texel);
		break;
	case HOUSE_CELL_JOIST_END_CHAMFERED:
	{
		float left = x;
		float right = wide - x;
		float near = fminf(fminf(x, wide - x), fminf(y, high - y));
		float width = 0.030f;

		end_grain_texel(0.02f + 0.96f * s, 0.02f + 0.96f * t, 0.40f, 0.60f, plain_checks, 4, texel);
		if (near < width)
		{
			// The chamfers: planed faces falling away, mitred at the corners
			texel_t face;
			bool upright = near == left || near == right;

			wood_texel(upright ? y : x, near - 0.5f * width, 0.5f * width, 241u + (upright ? (x < 0.5f * wide ? 0u : 1u) : (y < 0.5f * high ? 2u : 3u)), 0.4f, &face);
			face.height += -0.55f * (width - near);
			scale3(face.color, (near == y ? 1.02f : (near == high - y ? 0.62f : 0.80f)) * (0.70f + 0.30f * smoothstep_of(0.0f, 0.004f, width - near)));
			paint_over(texel, &face, cover_of(near - width, soft));
		}
		break;
	}
	case HOUSE_CELL_BEAM_END_ROSETTE:
	{
		float dx = x - 0.5f * wide;
		float dy = y - 0.5f * high;
		float from = sqrtf(dx * dx + dy * dy);
		float angle = atan2f(dy, dx) + PI_VALUE / 8.0f;
		float turn = 2.0f * PI_VALUE / 8.0f;
		float off = fabsf(angle - turn * floorf(angle / turn)) - 0.5f * turn;
		float along = from * cosf(off);
		float across = from * sinf(off);
		float share = clampf((along - 0.017f) / (0.102f - 0.017f), 0.0f, 1.0f);
		float half = 0.0205f * powf(sinf(PI_VALUE * powf(share, 0.85f)), 0.8f);
		float petal = fabsf(across) - half;
		float level = 0.0f;

		wood_texel(y, x - 0.5f * wide, 0.5f * wide, 251u, 0.35f, texel);
		// (cut back inside the ring; the ring and the petals left standing)
		if (from < 0.117f)
		{
			level = -0.010f * smoothstep_of(0.117f, 0.113f, from);
			scale3(texel->color, 0.72f);
		}
		if (fabsf(from - 0.1255f) < 0.0095f)
		{
			level = 0.007f * round_of(fabsf(from - 0.1255f) - 0.0095f, 0.0095f);
			scale3(texel->color, 1.12f);
		}
		if (share > 0.0f && share < 1.0f && petal < 0.0f)
		{
			float in = clampf(-petal / fmaxf(half, 0.001f), 0.0f, 1.0f);

			level = -0.009f + 0.017f * sqrtf(in) - 0.0045f * smoothstep_of(0.0030f, 0.0008f, fabsf(across));
			scale3(texel->color, (1.44f + 0.12f * in) * (1.0f - 0.40f * smoothstep_of(0.0028f, 0.0008f, fabsf(across))) * (0.62f + 0.38f * smoothstep_of(0.0f, 0.22f, in)));
		}
		if (from < 0.0185f)
		{
			level = 0.004f + 0.009f * round_of(from - 0.0185f, 0.0185f);
			scale3(texel->color, from < 0.117f ? 1.35f : 1.0f);
		}
		texel->height += level;
		scale3(texel->color, 0.70f + 0.30f * smoothstep_of(0.0f, 0.012f, fminf(fminf(x, wide - x), fminf(y, high - y))));
		break;
	}
	case HOUSE_CELL_CORBEL:
	{
		// Four steps, one over another, each leaning out to its lower edge
		float pitch = high / 4.0f;
		float edge = 0.0f;
		int step = 0;
		float down;

		for (int k = 1; k <= 4; k++)
		{
			float at = (float)k * pitch + 0.0032f * ripple_of(x * 14.0f, (float)k * 7.0f, 2, 261u);

			if (k < 4 && y > at)
			{
				edge = at;
				step = k;
			}
		}
		down = clampf((y - edge) / pitch, 0.0f, 1.0f);
		wood_texel(x, (down - 0.5f) * pitch, 0.5f * pitch, 262u + (uint32_t)step * 7u, 0.45f, texel);
		texel->height += 0.022f * down;
		scale3(texel->color, (0.22f + 0.78f * smoothstep_of(0.0f, 0.17f, down)) * (1.0f + 0.20f * smoothstep_of(0.90f, 0.97f, down)));
		break;
	}
	case HOUSE_CELL_POST_HEAD:
	{
		// Boards meeting in points down the middle
		float side = x < 0.5f * wide ? -1.0f : 1.0f;
		float out = fabsf(x - 0.5f * wide);
		float pitch = 0.0335f;
		float along = out * 0.8480f - y * 0.5299f;
		float across = out * 0.5299f + y * 0.8480f;
		int board = (int)floorf(across / pitch);
		float in = across - (float)board * pitch;
		float middle = (in - 0.5f * pitch);

		in = fminf(fminf(in, pitch - in), out * 0.9f);
		wood_texel(along + 3.0f, middle, 0.5f * pitch, 271u + (uint32_t)(board + 60) * 5u + (side > 0.0f ? 1000u : 0u), 0.5f, texel);
		texel->height += 0.0065f * round_of(-in, 0.0055f);
		scale3(texel->color, 0.20f + 0.80f * smoothstep_of(0.0004f, 0.0040f, in));
		break;
	}
	default:
		break;
	}
}

static void ornament_cell(int cell, float x, float y, float wide, float high, float soft, texel_t *texel)
{
	clear_texel(texel);
	texel->alpha = 0.0f;
	switch (cell)
	{
	case HOUSE_CELL_LANTERN:
	{
		float cx = 0.5f * wide;
		float u = fabsf(x - cx);
		float body = fmaxf(u - 0.076f - 0.012f * (0.29f - y) / 0.19f, fmaxf(0.092f - y, y - 0.288f));
		float roof = fmaxf(u - 0.020f - 0.086f * powf(clampf((y - 0.050f) / 0.050f, 0.0f, 1.0f), 1.25f), fmaxf(0.050f - y, y - 0.100f));
		float eaves = box_distance(x, y, cx - 0.107f, 0.096f, cx + 0.107f, 0.108f, 0.003f);
		float sill = box_distance(x, y, cx - 0.090f, 0.272f, cx + 0.090f, 0.288f, 0.003f);
		float foot = fminf(fmaxf(u - 0.050f + 0.9f * (y - 0.288f), fmaxf(0.288f - y, y - 0.312f)), disc_distance(x, y, cx, 0.321f, 0.0115f));
		float neck = box_distance(x, y, cx - 0.013f, 0.040f, cx + 0.013f, 0.060f, 0.003f);
		float ring = fabsf(disc_distance(x, y, cx, 0.0245f, 0.0165f)) - 0.0052f;
		float all = fminf(fminf(fminf(body, roof), fminf(eaves, sill)), fminf(fminf(foot, neck), ring));
		float pane = fminf(box_distance(x, y, 0.1190f, 0.1260f, 0.1645f, 0.2660f, 0.002f), box_distance(x, y, 0.1855f, 0.1260f, 0.2310f, 0.2660f, 0.002f));

		if (body < soft)
		{
			lay_iron(texel, x, y, body, 0.012f, 0.004f, soft);
			if (pane < soft)
			{
				// Horn, the flame behind it
				texel_t horn;
				float flame = sqrtf((x - cx) * (x - cx) * 2.6f + (y - 0.212f) * (y - 0.212f) * 0.75f);
				float near = expf(-flame * flame / (0.042f * 0.042f));
				float mottle = fractal_of(x * 85.0f, y * 60.0f, 4, 281u);

				clear_texel(&horn);
				set3(horn.color, 0.80f, 0.54f, 0.27f);
				scale3(horn.color, (0.55f + 0.75f * mottle) * (0.62f + 0.62f * near));
				horn.color[2] += 0.22f * near * near;
				set3(horn.glow, 1.0f, 0.64f, 0.20f);
				scale3(horn.glow, (0.36f + 0.85f * near) * (0.55f + 0.85f * mottle));
				horn.roughness = 0.42f;
				paint_over(texel, &horn, cover_of(pane, soft));
			}
		}
		lay_iron(texel, x, y, foot, 0.014f, 0.010f, soft);
		lay_iron(texel, x, y, sill, 0.018f, 0.005f, soft);
		lay_iron(texel, x, y, neck, 0.016f, 0.008f, soft);
		lay_iron(texel, x, y, roof, 0.024f, 0.022f, soft);
		// (the roof's plates: seams down it)
		if (roof < 0.0f)
		{
			float seam = fabsf(u - 0.036f * clampf((y - 0.050f) / 0.050f, 0.0f, 1.0f) - 0.006f);

			scale3(texel->color, 1.0f - 0.45f * smoothstep_of(0.0020f, 0.0006f, seam));
		}
		lay_iron(texel, x, y, eaves, 0.026f, 0.005f, soft);
		lay_iron(texel, x, y, ring, 0.014f, 0.0052f, soft);
		texel->alpha = cover_of(all, soft);
		break;
	}
	case HOUSE_CELL_FLOWER_BOX:
	{
		float box = box_distance(x, y, 0.015f, 0.350f, wide - 0.015f, high - 0.012f, 0.004f);

		if (box < soft)
		{
			boards_texel(x, y - 0.35f, wide, 0.24f, 7, 0.35f, 291u, texel);
			scale3(texel->color, 0.80f);
			lay_iron(texel, x, y, fabsf(y - 0.545f) - 0.0085f, 0.005f, 0.004f, soft);
			texel->alpha = cover_of(box, soft);
		}
		// Holly: leaves in a heap, the last ones on top; berries among them
		for (int k = 0; k < 74; k++)
		{
			float across = hash_unit_of(k, 1, 292u);
			float heap = 1.0f - fabsf(2.0f * across - 1.0f) * fabsf(2.0f * across - 1.0f);
			float lx = 0.050f + 0.500f * across;
			float ly = mixf(0.395f, 0.330f - 0.205f * heap * powf(hash_unit_of(k, 2, 292u), 0.7f), clampf(1.25f - (float)k / 74.0f, 0.0f, 1.0f));
			float turn = (across - 0.5f) * 2.4f + 1.9f * (hash_unit_of(k, 3, 292u) - 0.5f) - 0.5f * PI_VALUE;
			float length = 0.056f + 0.022f * hash_unit_of(k, 4, 292u);
			float dx = x - lx;
			float dy = y - ly;
			float along = (dx * cosf(turn) + dy * sinf(turn)) / length;
			float beside = (-dx * sinf(turn) + dy * cosf(turn)) / length;
			float half;
			float spike;
			float distance;

			if (fabsf(along) > 1.05f || fabsf(beside) > 0.62f)
			{
				continue;
			}
			// (its edge drawn in between its points)
			spike = fabsf(sinf((along + 1.0f) * PI_VALUE * 1.75f));
			half = 0.56f * powf(clampf(1.0f - along * along, 0.0f, 1.0f), 0.55f) * (1.0f - 0.40f * powf(spike, 0.75f));
			distance = (fabsf(beside) - half) * length * 0.80f;
			if (distance < soft)
			{
				texel_t leaf;
				float vein = smoothstep_of(0.045f, 0.012f, fabsf(beside));
				float side_vein = smoothstep_of(0.10f, 0.02f, fabsf(sinf((along - 0.9f * fabsf(beside)) * 9.0f))) * 0.5f;
				float tone = 0.62f + 0.75f * hash_unit_of(k, 5, 292u);

				clear_texel(&leaf);
				set3(leaf.color, 0.235f, 0.315f, 0.130f);
				scale3(leaf.color, tone * (1.0f + 0.25f * ripple_of(x * 120.0f, y * 120.0f, 3, 293u)) * (0.62f + 0.38f * smoothstep_of(0.0f, 0.005f, -distance)));
				mix3(leaf.color, leaf.color, (const float[3]){ 0.43f, 0.47f, 0.25f }, 0.65f * fmaxf(vein, 0.4f * side_vein));
				// (glossy: a shine along the half turned up to the light)
				if (beside * cosf(turn) < -0.05f)
				{
					scale3(leaf.color, 1.0f + 0.55f * smoothstep_of(0.05f, 0.20f, fabsf(beside)) * smoothstep_of(0.42f, 0.24f, fabsf(beside)));
				}
				leaf.height = 0.016f + 0.0008f * (float)k + 0.010f * fabsf(beside) - 0.0012f * vein;
				leaf.roughness = 0.42f;
				paint_over(texel, &leaf, texel->alpha > 0.0f ? cover_of(distance, soft) : 1.0f);
				texel->alpha = fmaxf(texel->alpha, cover_of(distance, soft));
			}
		}
		for (int k = 0; k < 34; k++)
		{
			int bunch = k / 5;
			float across = (float)bunch / 7.0f + 0.10f + 0.06f * (hash_unit_of(bunch, 1, 294u) - 0.5f);
			float heap = 1.0f - fabsf(2.0f * across - 1.0f) * fabsf(2.0f * across - 1.0f);
			float cx = 0.050f + 0.500f * across + 0.034f * (hash_unit_of(k, 2, 294u) - 0.5f);
			float cy = 0.350f - 0.150f * heap * hash_unit_of(bunch, 3, 294u) + 0.034f * (hash_unit_of(k, 4, 294u) - 0.5f);
			float radius = 0.0088f + 0.0018f * hash_unit_of(k, 5, 294u);
			float distance = disc_distance(x, y, cx, cy, radius);

			if (distance < soft)
			{
				texel_t berry;

				clear_texel(&berry);
				set3(berry.color, 0.66f, 0.085f, 0.055f);
				scale3(berry.color, 0.50f + 0.75f * round_of(distance, radius));
				mix3(berry.color, berry.color, (const float[3]){ 0.95f, 0.75f, 0.68f }, 0.75f * cover_of(disc_distance(x, y, cx - 0.32f * radius, cy - 0.36f * radius, 0.20f * radius), 2.0f * soft));
				berry.height = 0.078f + radius * round_of(distance, radius);
				berry.roughness = 0.25f;
				paint_over(texel, &berry, texel->alpha > 0.0f ? cover_of(distance, soft) : 1.0f);
				texel->alpha = fmaxf(texel->alpha, cover_of(distance, soft));
			}
		}
		break;
	}
	case HOUSE_CELL_PLAQUE:
	{
		// A slab, a molding round it, its field left blank
		float chipped = 0.0040f * smoothstep_of(0.52f, 0.72f, fractal_of(x * 32.0f, y * 32.0f, 3, 301u));
		float outline = box_distance(x, y, 0.010f, 0.010f, wide - 0.010f, high - 0.010f, 0.006f) + chipped;
		float in = -outline;
		float molding = 0.012f * smoothstep_of(0.0f, 0.008f, in) - 0.004f * smoothstep_of(0.016f, 0.020f, in) + 0.005f * smoothstep_of(0.022f, 0.027f, in) - 0.012f * smoothstep_of(0.034f, 0.041f, in);
		float corner = fminf(fminf(x, wide - x), 1.0f) + fminf(fminf(y, high - y), 1.0f);

		stone_texel(x, y, texel);
		texel->height += molding;
		scale3(texel->color, 1.0f - 0.38f * smoothstep_of(0.006f, 0.0f, fabsf(in - 0.040f)) - 0.25f * smoothstep_of(0.004f, 0.0f, fabsf(in - 0.019f)));
		lay_moss(texel, x, y, 0.95f * smoothstep_of(0.035f, 0.0f, in) + 0.45f * smoothstep_of(0.12f, 0.03f, corner));
		texel->alpha = cover_of(outline, soft);
		break;
	}
	case HOUSE_CELL_SUNDIAL:
	{
		// A dial: roman hours round it, two hands of iron
		float dx = x - 0.5f * wide;
		float dy = y - 0.5f * high;
		float from = sqrtf(dx * dx + dy * dy);
		float around = atan2f(dx, -dy);
		float ink = 1.0f;
		float hour_x = sinf(-0.62f);
		float hour_y = -cosf(-0.62f);
		float along;
		float hand;

		stone_texel(x, y, texel);
		mix3(texel->color, texel->color, (const float[3]){ 0.74f, 0.65f, 0.51f }, 0.55f);
		texel->height *= 0.5f;
		scale3(texel->color, 1.0f - 0.32f * smoothstep_of(0.13f, 0.225f, from));
		for (int k = 1; k <= 12; k++)
		{
			float at = 2.0f * PI_VALUE * (float)k / 12.0f;
			float off = around - at;

			off -= 2.0f * PI_VALUE * floorf(off / (2.0f * PI_VALUE) + 0.5f);
			if (fabsf(off) < 0.27f)
			{
				float size = 0.040f;

				ink = fminf(ink, numeral_distance(k, from * sinf(off) / size, (from * cosf(off) - 0.150f) / size) * size);
			}
		}
		{
			float minute = around / (2.0f * PI_VALUE) * 60.0f;

			minute = fabsf(minute - floorf(minute + 0.5f)) * 2.0f * PI_VALUE / 60.0f * from - 0.0012f;
			ink = fminf(ink, fmaxf(minute, fabsf(from - 0.2060f) - 0.0050f));
			ink = fminf(ink, fminf(fabsf(from - 0.2115f), fabsf(from - 0.2005f)) - 0.0010f);
			ink = fminf(ink, fabsf(from - 0.142f) - 0.0008f);
		}
		{
			float black[3] = { 0.135f, 0.118f, 0.100f };

			lay_paint(texel, black, x, y, 0.015f, cover_of(ink, soft));
		}
		lay_iron(texel, x, y, fabsf(from - 0.2255f) - 0.0105f, 0.014f, 0.0105f, soft);
		hand = segment_distance(dx, dy, -0.022f * hour_x, -0.022f * hour_y, 0.108f * hour_x, 0.108f * hour_y, &along) - mixf(0.0050f, 0.0036f, along);
		hand = fminf(hand, segment_distance(dx, dy, 0.080f * hour_x, 0.080f * hour_y, 0.122f * hour_x, 0.122f * hour_y, &along) - 0.0140f * (1.0f - along));
		lay_iron(texel, x, y, hand, 0.012f, 0.004f, soft);
		hand = segment_distance(dx, dy, 0.0f, 0.030f, 0.0f, -0.165f, &along) - mixf(0.0048f, 0.0026f, along);
		hand = fminf(hand, segment_distance(dx, dy, 0.0f, -0.130f, 0.0f, -0.180f, &along) - 0.0105f * (1.0f - along));
		lay_iron(texel, x, y, hand, 0.016f, 0.004f, soft);
		lay_nail(texel, x, y, 0.5f * wide, 0.5f * high, 0.0115f, soft);
		texel->alpha = cover_of(from - 0.236f, soft);
		break;
	}
	case HOUSE_CELL_HORSESHOE:
	{
		float cx = 0.5f * wide;
		float cy = 0.142f;
		float dx = x - cx;
		float from = sqrtf(dx * dx + (y - cy) * (y - cy));
		float up = clampf((cy - y) / 0.105f, 0.0f, 1.0f);
		float middle = y > cy ? from - 0.0745f : fabsf(dx) - 0.0745f + 0.0215f * up * up;
		float half = mixf(0.0205f, 0.0135f, y > cy ? 0.0f : up);
		float shoe = fmaxf(fabsf(middle) - half, 0.034f - y);
		float heel = disc_distance(fabsf(dx), y, 0.0535f, 0.0335f, 0.0165f);
		float outline = fminf(shoe, heel);

		lay_iron(texel, x, y, outline, 0.016f, 0.0060f, soft);
		if (outline < 0.0f)
		{
			// (a groove along it, the nails' holes in the groove)
			float groove = smoothstep_of(0.0040f, 0.0015f, fabsf(middle - 0.0020f)) * smoothstep_of(0.055f, 0.070f, y);
			float hole = 1.0f;

			for (int k = 0; k < 4; k++)
			{
				float at = -0.38f + 0.42f * (float)k;
				float hx = at < 0.0f ? 0.0765f - 0.0215f * powf(-0.0765f * tanf(at) / 0.105f, 2.0f) : 0.0765f * cosf(at);
				float hy = at < 0.0f ? cy + 0.0765f * tanf(at) : cy + 0.0765f * sinf(at);

				hole = fminf(hole, box_distance(fabsf(dx), y, hx - 0.0032f, hy - 0.0048f, hx + 0.0032f, hy + 0.0048f, 0.001f));
			}
			texel->height -= 0.0030f * groove + 0.0090f * cover_of(hole, soft);
			scale3(texel->color, (1.0f - 0.28f * groove) * (1.0f - 0.85f * cover_of(hole, soft)));
		}
		lay_nail(texel, x, y, cx - 0.0535f, 0.0335f, 0.0072f, soft);
		lay_nail(texel, x, y, cx + 0.0535f, 0.0335f, 0.0072f, soft);
		texel->alpha = cover_of(outline, soft);
		break;
	}
	case HOUSE_CELL_HOOK_ROPE:
	{
		float cx = 0.5f * wide;
		float cy = 0.226f;
		float thick = 0.0175f;
		float inner = 0.0370f;
		float dx = x - cx;
		float dy = y - cy;
		float from = sqrtf(dx * dx + dy * dy) + 0.0022f * ripple_of(atan2f(dy, dx) * 2.0f + 9.0f, 1.0f, 2, 311u);
		float turn = (from - inner) / thick;
		int round = (int)floorf(turn);
		float outline = fmaxf(inner - from, from - inner - 4.6f * thick);
		float hanging = segment_distance(x, y, cx, -0.02f, cx, 0.085f, NULL);
		float left = segment_distance(x, y, cx, 0.080f, cx - 0.018f, 0.135f, NULL);
		float right = segment_distance(x, y, cx, 0.080f, cx + 0.018f, 0.135f, NULL);
		float hemp[3] = { 0.60f, 0.45f, 0.285f };
		float strands[4][3] =
		{
			{ outline, (turn - (float)round - 0.5f) * thick, atan2f(dy, dx) * (inner + ((float)round + 0.5f) * thick) },
			{ left - 0.0062f, (x - mixf(cx, cx - 0.018f, clampf((y - 0.080f) / 0.055f, 0.0f, 1.0f))) * 1.3f, y },
			{ right - 0.0062f, (x - mixf(cx, cx + 0.018f, clampf((y - 0.080f) / 0.055f, 0.0f, 1.0f))) * 1.3f, y },
			{ hanging - 0.0072f, (x - cx) * 1.2f, y },
		};

		for (int k = 0; k < 4; k++)
		{
			if (strands[k][0] < soft)
			{
				// (laid of three strands: they lean across it)
				texel_t rope;
				float across = clampf(strands[k][1] / (0.5f * thick), -1.0f, 1.0f);
				float lay = strands[k][2] / 0.0125f + 0.55f * across + (k == 0 ? 0.37f * (float)round : 0.0f);
				float strand = fabsf(lay - floorf(lay) - 0.5f) * 2.0f;
				float bulge = sqrtf(1.0f - across * across);
				float hair = ripple_of(strands[k][2] * 260.0f + across * 9.0f, across * 9.0f + (float)round * 7.0f, 3, 312u);

				clear_texel(&rope);
				set3(rope.color, hemp[0], hemp[1], hemp[2]);
				scale3(rope.color, (0.34f + 0.72f * smoothstep_of(0.02f, 0.50f, 1.0f - strand)) * (0.36f + 0.72f * bulge) * (1.0f + 0.35f * hair)
					* (0.90f + 0.20f * hash_unit_of(round, k, 313u)));
				rope.height = 0.010f + 0.012f * bulge + 0.003f * (1.0f - strand * strand) + (k > 0 ? 0.008f : 0.0f);
				rope.roughness = 0.95f;
				paint_over(texel, &rope, texel->alpha > 0.0f ? cover_of(strands[k][0], soft) : 1.0f);
				texel->alpha = fmaxf(texel->alpha, cover_of(strands[k][0], soft));
			}
		}
		// (tied where they meet)
		{
			float knot = box_distance(x, y, cx - 0.0125f, 0.070f, cx + 0.0125f, 0.092f, 0.006f);

			if (knot < soft)
			{
				texel_t rope;
				float wind = fabsf((y - 0.070f) / 0.0073f - floorf((y - 0.070f) / 0.0073f) - 0.5f) * 2.0f;

				clear_texel(&rope);
				set3(rope.color, hemp[0], hemp[1], hemp[2]);
				scale3(rope.color, 0.45f + 0.62f * (1.0f - wind * wind));
				rope.height = 0.034f + 0.004f * (1.0f - wind * wind);
				rope.roughness = 0.95f;
				paint_over(texel, &rope, texel->alpha > 0.0f ? cover_of(knot, soft) : 1.0f);
				texel->alpha = fmaxf(texel->alpha, cover_of(knot, soft));
			}
		}
		break;
	}
	default:
		break;
	}
}

// A cell at a point (meters); soft: half a pixel
static void cell_texel(int cell, float x, float y, float soft, texel_t *texel)
{
	float wide = cells[cell].meters_wide;
	float high = cells[cell].meters_high;

	clear_texel(texel);
	if (cell <= HOUSE_CELL_WINDOW_BARRED)
	{
		window_cell(cell, x, y, wide, high, soft, texel);
	}
	else if (cell >= HOUSE_CELL_SHUTTER_PLAIN && cell <= HOUSE_CELL_DOOR_STUDDED)
	{
		leaf_cell(cell, x, y, wide, high, soft, texel);
	}
	else if (cell >= HOUSE_CELL_JOIST_END_PLAIN && cell <= HOUSE_CELL_END_GRAIN_CRACKED)
	{
		carving_cell(cell, x, y, wide, high, soft, texel);
	}
	else if (cell >= HOUSE_CELL_LANTERN && cell <= HOUSE_CELL_HOOK_ROPE)
	{
		ornament_cell(cell, x, y, wide, high, soft, texel);
	}
	else if (cell >= HOUSE_CELL_SIGN_INN && cell <= HOUSE_CELL_SIGN_BLANK)
	{
		bool dark = cell == HOUSE_CELL_SIGN_INN || cell == HOUSE_CELL_SIGN_HERBALIST;

		sign_board(x, y, wide, high, 321u + (uint32_t)cell * 11u, dark ? 0.15f : 0.75f, soft, texel);
		if (dark)
		{
			// (tarred, so that the pale paint shows)
			scale3(texel->color, 0.68f);
		}
		if (texel->alpha > 0.5f)
		{
			sign_symbol(cell, x, y, soft, texel);
		}
	}
	else
	{
		// A free cell: flat gray, a cross through it, nothing to see
		float s = x / wide;
		float t = y / high;
		float cross = fabsf(s - t) < 0.01f || fabsf(s + t - 1.0f) < 0.01f ? 0.7f : 1.0f;

		set3(texel->color, 0.45f * cross, 0.45f * cross, 0.45f * cross);
	}
}

// ---------------------------------------------------------------------------
// The cells put together

static float to_byte_of(float value)
{
	return clampf(value * 255.0f + 0.5f, 0.0f, 255.0f);
}

static void write_bytes(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, (FILE *)context);
}

static bool write_png_file(const char *path, const uint8_t *pixels, int width, int height)
{
	FILE *file = fopen(path, "wb");
	int ok;

	if (file == NULL)
	{
		return false;
	}
	ok = stbi_write_png_to_func(write_bytes, file, width, height, 4, pixels, width * 4);
	fclose(file);
	return ok != 0;
}

static bool exists(const char *path)
{
	struct stat info;

	return stat(path, &info) == 0;
}

static void folders_for(const char *path)
{
	char copy[HOUSE_PATH_LENGTH * 2];

	snprintf(copy, sizeof(copy), "%s", path);
	for (char *at = copy + 1; *at != '\0'; at++)
	{
		if (*at == '/')
		{
			*at = '\0';
			mkdir(copy, 0755);
			*at = '/';
		}
	}
}

// The height beside a painted pixel: the cell's edge and what is transparent
// count as level with it (nothing leans out over an outline)
static float height_beside(const texel_t *painted, int width, int height, int x, int y, float own)
{
	const texel_t *texel;

	if (x < 0 || y < 0 || x >= width || y >= height)
	{
		return own;
	}
	texel = &painted[(size_t)y * (size_t)width + (size_t)x];
	return texel->alpha > 0.0f ? texel->height : own;
}

// A tile of an atlas: what paints it (at a point, in meters), where it goes
// (pixels), how much finer it is painted
typedef struct
{
	void (*paint)(const void *context, int cell, float x, float y, float soft, texel_t *texel);
	const void *context;
	int cell;
	int x;
	int y;
	int width;
	int height;
	int scale;
	float meters_wide;
	bool lit;                              // false: flat, as it is painted
	const cell_tone_t *tone;               // what it comes to on the whole (NULL: as it is)
} tile_t;

// One tile painted, lit and brought down to its place in the atlas' maps
// (color, normals, ARM, emissive; NULL: not wanted)
static bool paint_tile(const tile_t *c, uint8_t *const maps[4], int atlas_size)
{
	const cell_tone_t *tone = c->tone;
	int scale = c->scale;
	int width = c->width * scale;
	int height = c->height * scale;
	float pixel = c->meters_wide / (float)width;
	texel_t *painted = malloc(sizeof(texel_t) * (size_t)width * (size_t)height);
	float *lit = malloc(sizeof(float) * (size_t)width * (size_t)height * 2);
	double sums[6] = { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };
	double weight = 0.0;
	float gains[6] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
	float average[3] = { 0.4f, 0.4f, 0.4f };

	if (painted == NULL || lit == NULL)
	{
		free(painted);
		free(lit);
		return false;
	}
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			c->paint(c->context, c->cell, ((float)x + 0.5f) * pixel, ((float)y + 0.5f) * pixel, 0.5f * pixel, &painted[(size_t)y * (size_t)width + (size_t)x]);
		}
	}
	// A photograph's soft light on it: leaning to it or away, the shadow of
	// what stands beside, the dark of a hollow
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			size_t here = (size_t)y * (size_t)width + (size_t)x;
			float own = painted[here].height;
			float slope_x = (height_beside(painted, width, height, x + 1, y, own) - height_beside(painted, width, height, x - 1, y, own)) / (2.0f * pixel);
			float slope_y = (height_beside(painted, width, height, x, y + 1, own) - height_beside(painted, width, height, x, y - 1, own)) / (2.0f * pixel);
			float lambert;
			float shadow = 0.0f;
			float closed = 0.0f;

			slope_x = clampf(slope_x, -1.6f, 1.6f);
			slope_y = clampf(slope_y, -1.6f, 1.6f);
			lambert = clampf((0.42f * slope_x + 0.52f * slope_y + 0.744f) / sqrtf(slope_x * slope_x + slope_y * slope_y + 1.0f), 0.0f, 1.0f) / 0.744f;
			for (int k = 1; k <= 22; k++)
			{
				float over = height_beside(painted, width, height, x - (int)(0.63f * (float)k + 0.5f), y - (int)(0.78f * (float)k + 0.5f), own) - own - 1.05f * (float)k * pixel;

				shadow = fmaxf(shadow, clampf(over / (3.0f * pixel), 0.0f, 1.0f) * (1.0f - (float)k / 30.0f));
			}
			for (int ring = 0; ring < 3; ring++)
			{
				static const int steps[3] = { 2, 5, 11 };
				static const int ways[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };

				for (int way = 0; way < 8; way++)
				{
					float rise = height_beside(painted, width, height, x + ways[way][0] * steps[ring], y + ways[way][1] * steps[ring], own) - own;

					closed += clampf(rise / ((float)steps[ring] * pixel), 0.0f, 1.0f) / 24.0f;
				}
			}
			lit[here * 2] = !c->lit ? 1.0f : clampf(1.0f + 0.55f * (lambert - 1.0f), 0.45f, 1.45f) * (1.0f - 0.46f * shadow) * (1.0f - 0.75f * closed);
			lit[here * 2 + 1] = clampf(1.0f - 1.3f * closed, 0.25f, 1.0f);
		}
	}
	// Its color and its glow as they should come to on the whole
	for (size_t i = 0; i < (size_t)width * (size_t)height; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			painted[i].color[k] = fmaxf(painted[i].color[k] * lit[i * 2], 0.0f);
			sums[k] += (double)(painted[i].color[k] * painted[i].alpha);
			sums[k + 3] += (double)painted[i].glow[k];
		}
		weight += (double)painted[i].alpha;
	}
	for (int k = 0; k < 3 && weight > 0.0; k++)
	{
		average[k] = (float)(sums[k] / weight);
		if (tone != NULL)
		{
			gains[k] = clampf(tone->color[k] / fmaxf(average[k], 1e-3f), 0.4f, 2.5f);
			average[k] *= gains[k];
			gains[k + 3] = tone->glow[k] / fmaxf((float)(sums[k + 3] / ((double)width * (double)height)), 1e-4f);
		}
	}
	for (int y = 0; y < c->height; y++)
	{
		for (int x = 0; x < c->width; x++)
		{
			size_t there = ((size_t)(c->y + y) * (size_t)atlas_size + (size_t)(c->x + x)) * 4;
			float color[3] = { 0.0f, 0.0f, 0.0f };
			float glow[3] = { 0.0f, 0.0f, 0.0f };
			float normal[3] = { 0.0f, 0.0f, 0.0f };
			float alpha = 0.0f;
			float occlusion = 0.0f;
			float roughness = 0.0f;
			float metal = 0.0f;
			float share = 1.0f / (float)(scale * scale);
			float length;

			for (int sample = 0; sample < scale * scale; sample++)
			{
				int px = x * scale + sample % scale;
				int py = y * scale + sample / scale;
				size_t here = (size_t)py * (size_t)width + (size_t)px;
				const texel_t *texel = &painted[here];
				float own = texel->height;
				float slope_x = clampf((height_beside(painted, width, height, px + 1, py, own) - height_beside(painted, width, height, px - 1, py, own)) / (2.0f * pixel), -1.8f, 1.8f);
				float slope_y = clampf((height_beside(painted, width, height, px, py + 1, own) - height_beside(painted, width, height, px, py - 1, own)) / (2.0f * pixel), -1.8f, 1.8f);

				length = sqrtf(slope_x * slope_x + slope_y * slope_y + 1.0f);
				normal[0] -= slope_x / length * share;
				normal[1] += slope_y / length * share;
				normal[2] += share / length;
				alpha += texel->alpha * share;
				occlusion += lit[here * 2 + 1] * share;
				roughness += texel->roughness * share;
				metal += texel->metal * share;
				for (int k = 0; k < 3; k++)
				{
					color[k] += texel->color[k] * gains[k] * texel->alpha * share;
					glow[k] += clampf(texel->glow[k] * gains[k + 3], 0.0f, 1.0f) * share;
				}
			}
			length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
			for (int k = 0; k < 3; k++)
			{
				// (what is transparent the cell's own color: the mips bleed it)
				maps[0][there + (size_t)k] = (uint8_t)to_byte_of(clampf(alpha > 0.0f ? color[k] / alpha : average[k], 0.0f, 1.0f));
				if (maps[1] != NULL)
				{
					maps[1][there + (size_t)k] = (uint8_t)to_byte_of(normal[k] / length * 0.5f + 0.5f);
					maps[3][there + (size_t)k] = (uint8_t)to_byte_of(glow[k]);
				}
			}
			maps[0][there + 3] = (uint8_t)to_byte_of(alpha);
			if (maps[1] != NULL)
			{
				maps[1][there + 3] = 255;
				maps[2][there] = (uint8_t)to_byte_of(occlusion);
				maps[2][there + 1] = (uint8_t)to_byte_of(roughness);
				maps[2][there + 2] = (uint8_t)to_byte_of(metal);
				maps[2][there + 3] = 255;
				maps[3][there + 3] = 255;
			}
		}
	}
	free(painted);
	free(lit);
	return true;
}

static void details_texel(const void *context, int cell, float x, float y, float soft, texel_t *texel)
{
	(void)context;
	cell_texel(cell, x, y, soft, texel);
}

// One of the details' cells
static bool paint_cell(int cell, uint8_t *const maps[4])
{
	const atlas_cell_t *c = &cells[cell];
	tile_t tile = { details_texel, NULL, cell, c->x, c->y, c->width, c->height, PAINT_SCALE, c->meters_wide, false, NULL };

	for (size_t i = 0; i < sizeof(cell_tones) / sizeof(cell_tones[0]); i++)
	{
		if (cell_tones[i].cell == cell)
		{
			tile.tone = &cell_tones[i];
			tile.lit = true;
		}
	}
	return paint_tile(&tile, maps, ATLAS_SIZE);
}

bool house_atlas_stand_in(const char *data_directory, bool remake, char names_out[4][HOUSE_PATH_LENGTH])
{
	static const char *const suffixes[4] = { "color", "normal", "arm", "emissive" };
	char paths[4][HOUSE_PATH_LENGTH * 2];
	bool missing = remake;
	int size = ATLAS_SIZE;
	uint8_t *maps[4] = { NULL, NULL, NULL, NULL };
	bool ok = true;

	for (int m = 0; m < 4; m++)
	{
		snprintf(names_out[m], HOUSE_PATH_LENGTH, "props/textures/house_details_%s.png", suffixes[m]);
		snprintf(paths[m], sizeof(paths[m]), "%s/%s", data_directory, names_out[m]);
		missing = missing || !exists(paths[m]);
	}
	if (!missing)
	{
		return true;
	}
	folders_for(paths[0]);
	for (int m = 0; m < 4; m++)
	{
		maps[m] = calloc((size_t)size * (size_t)size, 4);
		ok = ok && maps[m] != NULL;
	}
	// (there are no gaps: the cells tile the picture)
	for (int cell = 0; cell < HOUSE_CELL_COUNT && ok; cell++)
	{
		ok = paint_cell(cell, maps);
	}
	for (int m = 0; m < 4 && ok; m++)
	{
		ok = write_png_file(paths[m], maps[m], size, size);
	}
	for (int m = 0; m < 4; m++)
	{
		free(maps[m]);
	}
	return ok;
}

// ---------------------------------------------------------------------------
// The climbers' atlases (house_ivy_color.png, house_creeper_color.png): 4 by
// 4 cells cut out by their alpha, as house_grow.c's ivy_card wants them: 1-4
// dense clusters, 5-8 sparse ones, 9-10 long sprays, 11-12 shoot tips, 13-15
// bare vines, 16 an old thick one. Each is laid out first (its stems and
// twigs in short pieces, its leaves), then painted piece over piece. In the
// cell's own units: x and y 0..1, y up.

#define CLIMBER_SIZE 1024
#define CLIMBER_CELL_METERS 0.4f
#define CLIMBER_PIECES 700
#define CLIMBER_LEAVES 48

typedef struct
{
	float x0;
	float y0;
	float x1;
	float y1;
	float radius0;
	float radius1;
	float along;                           // how far along its stem it begins
	bool twig;                             // thin and pale
	bool petiole;                          // a leaf's stalk
	int stem;                              // which stem it is of (0, 1; -1: none, a twig or a stalk)
	uint32_t seed;
} climber_piece_t;

typedef struct
{
	float x;                               // where its stalk meets it
	float y;
	float angle;                           // which way its tip points (radians)
	float size;                            // from there to its tip
	float young;                           // 0 full grown and dark .. 1 just out: pale, reddish
	float tone;
	int leaflets;                          // the creeper's
	uint32_t seed;
} climber_leaf_t;

typedef struct
{
	bool creeper;
	bool trunk;
	int piece_count;
	climber_piece_t pieces[CLIMBER_PIECES];
	int leaf_count;
	climber_leaf_t leaves[CLIMBER_LEAVES];
	uint32_t seed;
	uint32_t drawn;                        // how many random numbers so far
} climber_t;

static float climber_random(climber_t *climber)
{
	climber->drawn++;
	return hash_unit_of((int)climber->drawn, 17, climber->seed);
}

static void climber_piece(climber_t *climber, float x0, float y0, float x1, float y1, float radius0, float radius1, float along, bool twig, bool petiole, int stem)
{
	if (climber->piece_count < CLIMBER_PIECES)
	{
		climber_piece_t *piece = &climber->pieces[climber->piece_count++];

		*piece = (climber_piece_t){ x0, y0, x1, y1, radius0, radius1, along, twig, petiole, stem, climber->seed + climber->drawn };
	}
}

// A dry twig (a root that found no hold, last year's tendril): zigzagging,
// forking, thinner at each fork
static void climber_twig(climber_t *climber, float x, float y, float angle, float length, float radius, int depth)
{
	int steps = 3 + (int)(2.0f * climber_random(climber));
	float along = 0.0f;

	for (int i = 0; i < steps; i++)
	{
		float step = length / (float)steps * (0.7f + 0.6f * climber_random(climber));
		float next_x;
		float next_y;
		float next_radius = radius * 0.84f;

		angle += (i % 2 == 0 ? 1.0f : -1.0f) * (0.18f + 0.38f * climber_random(climber));
		next_x = x + step * cosf(angle);
		next_y = y + step * sinf(angle);
		climber_piece(climber, x, y, next_x, next_y, radius, next_radius, along, true, false, -1);
		if (depth > 0 && climber_random(climber) < 0.85f)
		{
			climber_twig(climber, next_x, next_y, angle + (climber_random(climber) < 0.5f ? 1.0f : -1.0f) * (0.6f + 0.5f * climber_random(climber)), length * (0.34f + 0.22f * climber_random(climber)),
				next_radius * 0.8f, depth - 1);
		}
		along += step;
		x = next_x;
		y = next_y;
		radius = next_radius;
	}
}

// Where the cell's stem is (at 0..1 along it), and which way it runs
static void climber_stem_at(const climber_t *climber, const float ends[4], float bend, float at, float point[2], float *angle_out)
{
	float dx = ends[2] - ends[0];
	float dy = ends[3] - ends[1];
	float length = sqrtf(dx * dx + dy * dy);
	float places[2][2];

	for (int k = 0; k < 2; k++)
	{
		float t = at + (float)k * 0.02f;
		float off = bend * (sinf(PI_VALUE * t) * 0.8f * (hash_unit_of(1, 1, climber->seed) < 0.5f ? 1.0f : -1.0f) + 1.5f * ripple_of(t * 4.2f + 3.0f, 0.5f, 2, climber->seed + 3u));

		off *= smoothstep_of(0.0f, 0.12f, t) * smoothstep_of(1.0f, 0.88f, t);
		places[k][0] = ends[0] + dx * t - dy / length * off;
		places[k][1] = ends[1] + dy * t + dx / length * off;
	}
	point[0] = places[0][0];
	point[1] = places[0][1];
	*angle_out = atan2f(places[1][1] - places[0][1], places[1][0] - places[0][0]);
}

static void climber_leaf(climber_t *climber, float from_x, float from_y, float x, float y, float angle, float size, float young)
{
	if (climber->leaf_count < CLIMBER_LEAVES)
	{
		climber_leaf_t *leaf = &climber->leaves[climber->leaf_count++];

		leaf->x = x;
		leaf->y = y;
		leaf->angle = angle;
		leaf->size = size;
		leaf->young = young;
		leaf->tone = 0.82f + 0.36f * climber_random(climber);
		leaf->leaflets = young > 0.6f ? 3 : 5;
		leaf->seed = climber->seed * 31u + (uint32_t)climber->leaf_count * 7u;
		// Its stalk, bowed a little
		{
			float middle_x = 0.5f * (from_x + x) + 0.12f * (y - from_y);
			float middle_y = 0.5f * (from_y + y) - 0.12f * (x - from_x);

			climber_piece(climber, from_x, from_y, middle_x, middle_y, 0.0050f, 0.0040f, 0.0f, false, true, -1);
			climber_piece(climber, middle_x, middle_y, x, y, 0.0040f, 0.0035f, 0.0f, false, true, -1);
		}
	}
}

// Cell (0..15) of the ivy's or the creeper's atlas laid out
static void climber_lay(climber_t *climber, int cell, bool creeper)
{
	static const float cluster_ends[4] = { 0.14f, 0.03f, 0.84f, 0.84f };
	static const float spray_ends[4] = { 0.03f, 0.25f, 0.87f, 0.66f };
	static const float tip_ends[4] = { 0.53f, 0.02f, 0.52f, 0.86f };
	static const float vine_ends[4] = { 0.17f, 0.01f, 0.76f, 0.99f };
	static const float trunk_ends[4] = { 0.16f, -0.06f, 0.82f, 1.06f };
	const float *ends = cell < 8 ? cluster_ends : (cell < 10 ? spray_ends : (cell < 12 ? tip_ends : (cell < 15 ? vine_ends : trunk_ends)));
	float bend = cell < 8 ? 0.055f : (cell < 10 ? 0.030f : (cell < 12 ? 0.040f : 0.050f));
	float radius0 = cell == 15 ? 0.082f : (cell < 8 ? 0.0135f : (cell < 10 ? 0.0085f : (cell < 12 ? 0.0095f : 0.0125f)));
	float radius1 = cell == 15 ? 0.070f : (cell < 8 ? 0.0085f : (cell < 10 ? 0.0035f : (cell < 12 ? 0.0045f : 0.0100f)));
	int leaves = cell < 4 ? (creeper ? 6 : 11) : (cell < 8 ? (creeper ? 4 : 6) : (cell < 10 ? (creeper ? 6 : 8) : (cell < 12 ? (creeper ? 5 : 6) : 0)));
	int twigs = cell < 4 ? 1 : (cell < 8 ? 3 : (cell < 12 ? (creeper ? 1 : 0) : (cell < 15 ? 3 : 6)));
	float size = creeper ? (cell < 4 ? 0.285f : (cell < 8 ? 0.265f : (cell < 10 ? 0.180f : 0.200f))) : (cell < 4 ? 0.185f : (cell < 8 ? 0.165f : (cell < 10 ? 0.130f : 0.140f)));
	float before[2];
	float angle;
	int steps = 34;

	memset(climber, 0, sizeof(*climber));
	climber->creeper = creeper;
	climber->trunk = cell == 15;
	climber->seed = 401u + (uint32_t)cell * 13u + (creeper ? 1000u : 0u);
	climber_stem_at(climber, ends, bend, 0.0f, before, &angle);
	// The twigs first: under the stem
	for (int k = 0; k < twigs; k++)
	{
		float at = cell < 8 ? (k == 0 ? 0.88f : 0.18f + 0.60f * climber_random(climber)) : (0.10f + 0.80f * ((float)k + climber_random(climber)) / (float)twigs);
		float side = k % 2 == 0 ? 1.0f : -1.0f;
		float point[2];

		climber_stem_at(climber, ends, bend, at, point, &angle);
		climber_twig(climber, point[0], point[1], angle + side * (0.65f + 0.45f * climber_random(climber)), (cell == 15 ? 0.27f : 0.17f) * (0.75f + 0.5f * climber_random(climber)),
			cell == 15 ? 0.0125f : 0.0056f, 2);
	}
	for (int i = 1; i <= steps; i++)
	{
		float at = (float)i / (float)steps;
		float point[2];

		climber_stem_at(climber, ends, bend, at, point, &angle);
		climber_piece(climber, before[0], before[1], point[0], point[1], mixf(radius0, radius1, at - 1.0f / (float)steps), mixf(radius0, radius1, at), (float)(i - 1) / (float)steps * 1.05f, false, false, 0);
		before[0] = point[0];
		before[1] = point[1];
	}
	// An old vine: a younger one wound round it
	if (cell == 15)
	{
		climber_stem_at(climber, ends, bend, 0.0f, before, &angle);
		for (int i = 1; i <= steps; i++)
		{
			float at = (float)i / (float)steps;
			float point[2];
			float off = 0.074f * sinf(at * 5.2f + 1.0f);

			climber_stem_at(climber, ends, bend, at, point, &angle);
			point[0] += -sinf(angle) * off;
			point[1] += cosf(angle) * off;
			climber_piece(climber, before[0], before[1], point[0], point[1], 0.022f, 0.021f, (float)(i - 1) / (float)steps * 1.05f, false, false, 1);
			before[0] = point[0];
			before[1] = point[1];
		}
	}
	// The leaves: up the stem by turns to its two sides, hanging a little;
	// the youngest at its end
	for (int k = 0; k < leaves; k++)
	{
		float share = leaves > 1 ? (float)k / (float)(leaves - 1) : 0.5f;
		float at = (cell < 4 ? 0.26f + 0.56f * share : (cell < 8 ? 0.22f + 0.66f * share : 0.10f + 0.88f * share)) + 0.05f * (climber_random(climber) - 0.5f);
		float side = k % 2 == 0 ? 1.0f : -1.0f;
		float young = cell < 8 ? (k == leaves - 1 && creeper ? 0.85f : 0.0f) : smoothstep_of(0.62f, 1.0f, share) * (creeper ? 1.0f : 0.45f);
		float own = size * ((creeper ? 0.82f : 0.66f) + (creeper ? 0.30f : 0.52f) * climber_random(climber)) * (cell < 8 ? (young > 0.5f ? 0.52f : 1.0f) : 1.12f - 0.62f * share);
		float reach = own * (cell < 4 ? 0.20f + 0.75f * climber_random(climber) : 0.30f + 0.45f * climber_random(climber));
		float point[2];
		float out;
		float x;
		float y;
		float hang;

		climber_stem_at(climber, ends, bend, clampf(at, 0.0f, 0.985f), point, &angle);
		if (cell >= 8 && k == leaves - 1)
		{
			climber_leaf(climber, point[0], point[1], point[0] + 0.25f * own * cosf(angle), point[1] + 0.25f * own * sinf(angle), angle, own, young);
			continue;
		}
		out = angle + side * (1.15f + 0.45f * (climber_random(climber) - 0.5f));
		x = point[0] + reach * cosf(out);
		y = point[1] + reach * sinf(out);
		// (its tip outward, and down)
		hang = atan2f(sinf(out) * 0.75f - (cell < 8 ? 0.75f : 0.45f), cosf(out) * 1.15f) + 0.7f * (climber_random(climber) - 0.5f);
		// (all of it within the cell)
		x = clampf(x, 0.02f + 1.08f * own, 0.98f - 1.08f * own);
		y = clampf(y, 0.02f + own * (sinf(hang) < 0.0f || creeper ? 1.08f : 0.80f), 0.98f - own * (sinf(hang) > 0.0f || creeper ? 1.08f : 0.80f));
		climber_leaf(climber, point[0], point[1], x, y, hang, own, young);
	}
}

// An ivy leaf's outline: half of it, from its stalk round to its tip (the
// tip up, its length 1), five lobed
static const float ivy_outline[][2] =
{
	{ 0.000f, 0.020f }, { 0.090f, -0.105f }, { 0.210f, -0.190f }, { 0.340f, -0.215f }, { 0.450f, -0.205f }, { 0.470f, -0.080f }, { 0.420f, 0.050f }, { 0.420f, 0.120f },
	{ 0.590f, 0.215f }, { 0.735f, 0.355f }, { 0.560f, 0.385f }, { 0.380f, 0.410f }, { 0.270f, 0.480f }, { 0.275f, 0.610f }, { 0.225f, 0.780f }, { 0.110f, 0.920f }, { 0.000f, 1.040f },
};
#define IVY_OUTLINE_COUNT ((int)(sizeof(ivy_outline) / sizeof(ivy_outline[0])))

// How far out of the leaf a point is (its own units, below 0 within)
static float ivy_leaf_distance(float x, float y, uint32_t seed)
{
	float nearest = 1e9f;
	bool inside = false;
	float before[2] = { 0.0f, 0.0f };

	for (int i = 0; i <= 2 * IVY_OUTLINE_COUNT - 2; i++)
	{
		bool left = i >= IVY_OUTLINE_COUNT;
		int k = left ? 2 * IVY_OUTLINE_COUNT - 2 - i : i;
		float widen = 0.92f + 0.22f * hash_unit_of(k / 5, left ? 1 : 0, seed);
		float at[2] = { (left ? -1.0f : 1.0f) * ivy_outline[k][0] * widen, ivy_outline[k][1] * (0.95f + 0.12f * hash_unit_of(k / 5, left ? 3 : 2, seed)) };

		if (i > 0)
		{
			nearest = fminf(nearest, segment_distance(x, y, before[0], before[1], at[0], at[1], NULL));
			if ((before[1] > y) != (at[1] > y) && x < (at[0] - before[0]) * (y - before[1]) / (at[1] - before[1]) + before[0])
			{
				inside = !inside;
			}
		}
		before[0] = at[0];
		before[1] = at[1];
	}
	return inside ? -nearest : nearest;
}

static void lay_ivy_leaf(texel_t *texel, const climber_leaf_t *leaf, int order, float x, float y, float soft)
{
	float dx = (x - leaf->x) / leaf->size;
	float dy = (y - leaf->y) / leaf->size;
	float across = dx * sinf(leaf->angle) - dy * cosf(leaf->angle);
	float up = dx * cosf(leaf->angle) + dy * sinf(leaf->angle);
	float size = leaf->size * CLIMBER_CELL_METERS;
	float distance;
	float cover;

	if (fabsf(across) > 0.95f || up < -0.35f || up > 1.2f)
	{
		return;
	}
	distance = ivy_leaf_distance(across, up, leaf->seed) * size;
	cover = cover_of(distance, soft);
	if (cover > 0.0f)
	{
		static const float tips[5][2] = { { 0.0f, 1.0f }, { 0.70f, 0.35f }, { -0.70f, 0.35f }, { 0.42f, -0.18f }, { -0.42f, -0.18f } };
		texel_t blade;
		float vein = 0.0f;
		float side_vein = 0.0f;
		float nearest = 1e9f;
		float mottle = ripple_of(across * 5.0f + (float)(leaf->seed % 97u), up * 5.0f, 4, 411u);
		float fine = ripple_of(across * 34.0f + (float)(leaf->seed % 89u), up * 34.0f, 3, 412u);
		float old[3] = { 0.225f, 0.375f, 0.140f };
		float fresh[3] = { 0.375f, 0.485f, 0.190f };
		float pale[3] = { 0.600f, 0.720f, 0.380f };

		for (int k = 0; k < 5; k++)
		{
			float along;
			float from = segment_distance(across, up, 0.0f, 0.0f, tips[k][0], tips[k][1], &along);
			float beside = from / 0.16f + along * 6.5f;

			vein = fmaxf(vein, (1.0f - smoothstep_of(0.010f, 0.030f, from)) * (1.0f - 0.55f * along));
			if (from < nearest)
			{
				nearest = from;
				side_vein = (1.0f - smoothstep_of(0.04f, 0.13f, fabsf(beside - floorf(beside + 0.5f)))) * smoothstep_of(0.22f, 0.05f, from);
			}
		}
		clear_texel(&blade);
		mix3(blade.color, old, fresh, leaf->young);
		scale3(blade.color, leaf->tone * (1.0f + 0.22f * mottle + 0.12f * fine) * (1.0f - 0.16f * smoothstep_of(0.05f, 0.22f, nearest)) * (0.74f + 0.26f * smoothstep_of(0.0f, 0.0022f, -distance)));
		mix3(blade.color, blade.color, pale, clampf(0.85f * vein + 0.30f * side_vein, 0.0f, 0.9f));
		// (waxy: the sky on it where it turns up)
		mix3(blade.color, blade.color, (const float[3]){ 0.52f, 0.60f, 0.52f }, 0.22f * smoothstep_of(0.10f, 0.75f, ripple_of(across * 2.6f + 4.0f + (float)(leaf->seed % 13u), up * 2.6f, 2, 413u)));
		blade.height = 0.006f + 0.0022f * (float)order + size * (0.045f * smoothstep_of(0.0f, 0.16f, nearest) - 0.10f * (across * across + (up - 0.35f) * (up - 0.35f)) + 0.018f * mottle) - 0.0005f * vein
			- 0.0002f * side_vein;
		blade.roughness = 0.5f;
		paint_over(texel, &blade, texel->alpha > 0.0f ? cover : 1.0f);
		texel->alpha = fmaxf(texel->alpha, cover);
	}
}

// The creeper's: three or five leaflets from one point, each pointed, its
// upper half toothed
static void lay_creeper_leaf(texel_t *texel, const climber_leaf_t *leaf, int order, float x, float y, float soft)
{
	static const float spread[5] = { 2.02f, -2.02f, 0.98f, -0.98f, 0.0f };
	static const float lengths[5] = { 0.70f, 0.70f, 0.94f, 0.94f, 1.0f };
	float dx = (x - leaf->x) / leaf->size;
	float dy = (y - leaf->y) / leaf->size;

	if (dx * dx + dy * dy > 1.3f)
	{
		return;
	}
	for (int k = 5 - leaf->leaflets; k < 5; k++)
	{
		float turn = leaf->angle + spread[k] * (leaf->leaflets == 3 ? 1.15f : 1.0f) + 0.26f * (hash_unit_of(k, 1, leaf->seed) - 0.5f);
		float length = lengths[k] * (0.90f + 0.18f * hash_unit_of(k, 2, leaf->seed));
		float up = (dx * cosf(turn) + dy * sinf(turn)) / length;
		float across = (dx * sinf(turn) - dy * cosf(turn)) / length;
		float size = leaf->size * length * CLIMBER_CELL_METERS;
		float t = clampf((up - 0.07f) / 0.95f, 0.0f, 1.0f);
		float bow = 0.05f * (hash_unit_of(k, 3, leaf->seed) - 0.5f) * 4.0f * t * t;
		float half;
		float tooth;
		float distance;
		float cover;

		if (up < 0.0f || up > 1.06f || fabsf(across) > 0.45f)
		{
			continue;
		}
		across -= bow;
		half = 0.258f * powf(sinf(PI_VALUE * powf(t, 0.92f)), 0.90f) * (1.0f - 0.55f * smoothstep_of(0.70f, 1.0f, t));
		tooth = t * 11.0f + 0.35f * (across > 0.0f ? 1.0f : 0.0f);
		tooth = tooth - floorf(tooth);
		half -= 0.022f * smoothstep_of(0.25f, 0.45f, t) * tooth * sinf(PI_VALUE * t);
		half = fmaxf(half, up < 0.10f ? 0.012f : 0.0f);
		distance = (fabsf(across) - half) * size * 0.88f;
		if (t >= 1.0f)
		{
			distance = fmaxf(distance, (up - 1.02f) * size);
		}
		cover = cover_of(distance, soft);
		if (cover > 0.0f)
		{
			texel_t blade;
			float ribs = up * 6.5f - 1.35f * fabsf(across) * 6.5f;
			float rib = (1.0f - smoothstep_of(0.05f, 0.16f, fabsf(ribs - floorf(ribs + 0.5f)))) * smoothstep_of(0.0f, 0.05f, half - fabsf(across));
			float middle = 1.0f - smoothstep_of(0.007f, 0.020f, fabsf(across));
			float mottle = ripple_of(across * 6.0f + (float)(leaf->seed % 97u) + (float)k * 5.0f, up * 5.0f, 4, 421u);
			float fine = ripple_of(across * 42.0f + (float)k * 9.0f, up * 42.0f, 3, 422u);
			float puff = fabsf(ribs - floorf(ribs) - 0.5f) * 2.0f;
			float old[3] = { 0.285f, 0.425f, 0.125f };
			float fresh[3] = { 0.545f, 0.480f, 0.200f };
			float pale[3] = { 0.500f, 0.600f, 0.300f };

			clear_texel(&blade);
			mix3(blade.color, old, fresh, leaf->young * (0.6f + 0.4f * hash_unit_of(k, 4, leaf->seed)));
			scale3(blade.color, leaf->tone * (0.92f + 0.16f * hash_unit_of(k, 5, leaf->seed)) * (1.0f + 0.20f * mottle + 0.10f * fine) * (0.76f + 0.24f * smoothstep_of(0.0f, 0.0020f, -distance)));
			mix3(blade.color, blade.color, pale, 0.20f * rib);
			mix3(blade.color, blade.color, (const float[3]){ 0.62f, 0.50f, 0.32f }, 0.55f * middle * (1.0f - 0.6f * t));
			mix3(blade.color, blade.color, (const float[3]){ 0.55f, 0.62f, 0.45f }, 0.18f * smoothstep_of(0.05f, 0.60f, ripple_of(across * 3.0f + (float)k * 3.0f, up * 2.2f + (float)(leaf->seed % 17u), 2, 423u)));
			blade.height = 0.006f + 0.0020f * (float)order + 0.0006f * (float)k + size * (0.16f * fabsf(across) - 0.045f * up * up + 0.020f * mottle) - size * 0.0045f * puff * puff - 0.0004f * middle;
			blade.roughness = 0.55f;
			paint_over(texel, &blade, texel->alpha > 0.0f ? cover : 1.0f);
			texel->alpha = fmaxf(texel->alpha, cover);
		}
	}
	// (where they meet: a red joint)
	{
		float joint = (sqrtf(dx * dx + dy * dy) - 0.030f) * leaf->size * CLIMBER_CELL_METERS;

		if (joint < soft)
		{
			mix3(texel->color, texel->color, (const float[3]){ 0.50f, 0.24f, 0.13f }, cover_of(joint, soft) * 0.8f);
		}
	}
}

static void lay_climber_piece(texel_t *texel, const climber_t *climber, const climber_piece_t *piece, float x, float y, float soft)
{
	float reach = fmaxf(piece->radius0, piece->radius1) * 1.5f + 0.004f;
	float along;
	float from;
	float radius;
	float side;
	float distance;
	float cover;
	bool thick = piece->radius0 > 0.05f;

	if (x < fminf(piece->x0, piece->x1) - reach || x > fmaxf(piece->x0, piece->x1) + reach || y < fminf(piece->y0, piece->y1) - reach || y > fmaxf(piece->y0, piece->y1) + reach)
	{
		return;
	}
	from = segment_distance(x, y, piece->x0, piece->y0, piece->x1, piece->y1, &along);
	side = (x - piece->x0) * (piece->y1 - piece->y0) - (y - piece->y0) * (piece->x1 - piece->x0) > 0.0f ? 1.0f : -1.0f;
	along = piece->along + along * sqrtf((piece->x1 - piece->x0) * (piece->x1 - piece->x0) + (piece->y1 - piece->y0) * (piece->y1 - piece->y0));
	radius = mixf(piece->radius0, piece->radius1, clampf((along - piece->along) / fmaxf(sqrtf((piece->x1 - piece->x0) * (piece->x1 - piece->x0) + (piece->y1 - piece->y0) * (piece->y1 - piece->y0)), 1e-4f), 0.0f, 1.0f));
	if (!piece->petiole)
	{
		// (nodes: a swelling every so often)
		float node = piece->twig || thick ? 0.0f : expf(-powf((along / 0.085f - floorf(along / 0.085f) - 0.5f) * 8.0f, 2.0f));

		radius *= 1.0f + 0.32f * node + (thick ? 0.16f : 0.12f) * ripple_of(along * (thick ? 12.0f : 45.0f), side * 3.0f + 7.0f, 3, climber->seed + 5u);
	}
	distance = (from - radius) * CLIMBER_CELL_METERS;
	cover = cover_of(distance, soft);
	if (cover > 0.0f)
	{
		texel_t bark;
		float across = clampf(from / radius, 0.0f, 1.0f) * side;
		float round = sqrtf(1.0f - across * across);
		float around = asinf(across);

		clear_texel(&bark);
		if (piece->petiole)
		{
			set3(bark.color, climber->creeper ? 0.50f : 0.42f, climber->creeper ? 0.34f : 0.42f, climber->creeper ? 0.20f : 0.22f);
			scale3(bark.color, 0.6f + 0.5f * round);
			bark.height = 0.004f + radius * CLIMBER_CELL_METERS * round;
		}
		else
		{
			// (its bark in strips up it: shaggy on an old one)
			float strips = ripple_of(along * (thick ? 7.0f : 26.0f), around * (thick ? 9.0f : 2.6f) + 1.5f * ripple_of(along * 9.0f, 2.0f, 2, climber->seed + 6u) + 20.0f, 4, climber->seed + 7u);
			float fibers = ripple_of(along * (thick ? 30.0f : 60.0f), around * (thick ? 40.0f : 7.0f) + 9.0f, 3, climber->seed + 8u);
			float blotch = ripple_of(along * 14.0f, around * 1.5f, 3, climber->seed + 9u);
			float brown[3] = { 0.500f, 0.385f, 0.275f };
			float gray[3] = { 0.560f, 0.480f, 0.380f };
			float green[3] = { 0.360f, 0.375f, 0.200f };
			float groove = thick ? smoothstep_of(0.05f, -0.40f, strips) : 0.0f;

			mix3(bark.color, brown, gray, piece->twig ? 0.85f : smoothstep_of(-0.3f, 0.5f, blotch));
			if (thick && !climber->creeper)
			{
				mix3(bark.color, bark.color, green, 0.50f * smoothstep_of(-0.1f, 0.5f, ripple_of(along * 9.0f, around * 4.0f, 3, climber->seed + 10u)));
			}
			scale3(bark.color, (0.62f + 0.44f * round) * (1.0f + (thick ? 0.38f : 0.26f) * strips + 0.24f * fibers) * (1.0f - 0.55f * groove));
			bark.height = 0.004f + radius * CLIMBER_CELL_METERS * round * (thick ? 0.55f : 1.0f) + (thick ? 0.0035f * strips + 0.0010f * fibers - 0.0030f * groove : 0.0004f * strips);
		}
		bark.roughness = 0.9f;
		if (texel->alpha <= 0.0f || bark.height > texel->height || piece->stem >= 0)
		{
			paint_over(texel, &bark, texel->alpha > 0.0f ? cover : 1.0f);
		}
		texel->alpha = fmaxf(texel->alpha, cover);
	}
}

static void climber_texel(const void *context, int cell, float x, float y, float soft, texel_t *texel)
{
	const climber_t *climber = context;
	float s = x / CLIMBER_CELL_METERS;
	float t = 1.0f - y / CLIMBER_CELL_METERS;

	(void)cell;
	clear_texel(texel);
	texel->alpha = 0.0f;
	// Twigs, the stems over them (of each only the piece nearest), the
	// leaves' stalks, the leaves
	for (int k = 0; k < climber->piece_count; k++)
	{
		if (climber->pieces[k].twig)
		{
			lay_climber_piece(texel, climber, &climber->pieces[k], s, t, soft);
		}
	}
	for (int stem = 0; stem < 2; stem++)
	{
		const climber_piece_t *nearest = NULL;
		float least = 1e9f;

		for (int k = 0; k < climber->piece_count; k++)
		{
			const climber_piece_t *piece = &climber->pieces[k];

			if (piece->stem == stem)
			{
				float from = segment_distance(s, t, piece->x0, piece->y0, piece->x1, piece->y1, NULL);

				if (from < least)
				{
					least = from;
					nearest = piece;
				}
			}
		}
		if (nearest != NULL)
		{
			lay_climber_piece(texel, climber, nearest, s, t, soft);
		}
	}
	for (int k = 0; k < climber->piece_count; k++)
	{
		if (climber->pieces[k].petiole)
		{
			lay_climber_piece(texel, climber, &climber->pieces[k], s, t, soft);
		}
	}
	for (int k = 0; k < climber->leaf_count; k++)
	{
		if (climber->creeper)
		{
			lay_creeper_leaf(texel, &climber->leaves[k], k, s, t, soft);
		}
		else
		{
			lay_ivy_leaf(texel, &climber->leaves[k], k, s, t, soft);
		}
	}
}

bool house_climber_texture(const char *data_directory, bool creeper, char name_out[HOUSE_PATH_LENGTH])
{
	int size = CLIMBER_SIZE;
	int cell_size = size / 4;
	char path[HOUSE_PATH_LENGTH * 2];
	uint8_t *maps[4] = { calloc((size_t)size * (size_t)size, 4), NULL, NULL, NULL };
	climber_t *climber = malloc(sizeof(climber_t));
	bool ok = maps[0] != NULL && climber != NULL;

	snprintf(name_out, HOUSE_PATH_LENGTH, "props/textures/%s_color.png", creeper ? "house_creeper" : "house_ivy");
	snprintf(path, sizeof(path), "%s/%s", data_directory, name_out);
	folders_for(path);
	for (int cell = 0; cell < 16 && ok; cell++)
	{
		tile_t tile = { climber_texel, climber, cell, (cell % 4) * cell_size, (cell / 4) * cell_size, cell_size, cell_size, 4, CLIMBER_CELL_METERS, true, NULL };

		climber_lay(climber, cell, creeper);
		ok = paint_tile(&tile, maps, size);
	}
	ok = ok && write_png_file(path, maps[0], size, size);
	free(maps[0]);
	free(climber);
	return ok;
}

// ---------------------------------------------------------------------------
// The template for the painter: the cells framed and labeled, and a guide

// A 5 by 7 font for the labels: digits, capitals, a few marks
static const char *const glyph_rows[][7] =
{
	{ "01110", "10001", "10011", "10101", "11001", "10001", "01110" }, // 0
	{ "00100", "01100", "00100", "00100", "00100", "00100", "01110" }, // 1
	{ "01110", "10001", "00001", "00010", "00100", "01000", "11111" }, // 2
	{ "11111", "00010", "00100", "00010", "00001", "10001", "01110" }, // 3
	{ "00010", "00110", "01010", "10010", "11111", "00010", "00010" }, // 4
	{ "11111", "10000", "11110", "00001", "00001", "10001", "01110" }, // 5
	{ "00110", "01000", "10000", "11110", "10001", "10001", "01110" }, // 6
	{ "11111", "00001", "00010", "00100", "01000", "01000", "01000" }, // 7
	{ "01110", "10001", "10001", "01110", "10001", "10001", "01110" }, // 8
	{ "01110", "10001", "10001", "01111", "00001", "00010", "01100" }, // 9
	{ "01110", "10001", "10001", "11111", "10001", "10001", "10001" }, // A
	{ "11110", "10001", "10001", "11110", "10001", "10001", "11110" }, // B
	{ "01110", "10001", "10000", "10000", "10000", "10001", "01110" }, // C
	{ "11100", "10010", "10001", "10001", "10001", "10010", "11100" }, // D
	{ "11111", "10000", "10000", "11110", "10000", "10000", "11111" }, // E
	{ "11111", "10000", "10000", "11110", "10000", "10000", "10000" }, // F
	{ "01110", "10001", "10000", "10111", "10001", "10001", "01111" }, // G
	{ "10001", "10001", "10001", "11111", "10001", "10001", "10001" }, // H
	{ "01110", "00100", "00100", "00100", "00100", "00100", "01110" }, // I
	{ "00111", "00010", "00010", "00010", "00010", "10010", "01100" }, // J
	{ "10001", "10010", "10100", "11000", "10100", "10010", "10001" }, // K
	{ "10000", "10000", "10000", "10000", "10000", "10000", "11111" }, // L
	{ "10001", "11011", "10101", "10101", "10001", "10001", "10001" }, // M
	{ "10001", "10001", "11001", "10101", "10011", "10001", "10001" }, // N
	{ "01110", "10001", "10001", "10001", "10001", "10001", "01110" }, // O
	{ "11110", "10001", "10001", "11110", "10000", "10000", "10000" }, // P
	{ "01110", "10001", "10001", "10001", "10101", "10010", "01101" }, // Q
	{ "11110", "10001", "10001", "11110", "10100", "10010", "10001" }, // R
	{ "01111", "10000", "10000", "01110", "00001", "00001", "11110" }, // S
	{ "11111", "00100", "00100", "00100", "00100", "00100", "00100" }, // T
	{ "10001", "10001", "10001", "10001", "10001", "10001", "01110" }, // U
	{ "10001", "10001", "10001", "10001", "10001", "01010", "00100" }, // V
	{ "10001", "10001", "10001", "10101", "10101", "10101", "01010" }, // W
	{ "10001", "10001", "01010", "00100", "01010", "10001", "10001" }, // X
	{ "10001", "10001", "01010", "00100", "00100", "00100", "00100" }, // Y
	{ "11111", "00001", "00010", "00100", "01000", "10000", "11111" }, // Z
	{ "00000", "00000", "00000", "00000", "00000", "00000", "11111" }, // _
	{ "00000", "00000", "00000", "00000", "00000", "00000", "00000" }, // space
	{ "00000", "00000", "00000", "00000", "00000", "01100", "01100" }, // .
};

static int glyph_index(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'z')
	{
		c = (char)(c - 'a' + 'A');
	}
	if (c >= 'A' && c <= 'Z')
	{
		return 10 + c - 'A';
	}
	return c == '_' ? 36 : (c == '.' ? 38 : 37);
}

static void put_pixel(uint8_t *pixels, int size, int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
	if (x >= 0 && y >= 0 && x < size && y < size)
	{
		uint8_t *p = &pixels[((size_t)y * (size_t)size + (size_t)x) * 4];

		p[0] = r;
		p[1] = g;
		p[2] = b;
		p[3] = 255;
	}
}

static void draw_text(uint8_t *pixels, int size, int x, int y, int scale, const char *text, uint8_t r, uint8_t g, uint8_t b)
{
	for (const char *at = text; *at != '\0'; at++)
	{
		const char *const *rows = glyph_rows[glyph_index(*at)];

		for (int row = 0; row < 7; row++)
		{
			for (int column = 0; column < 5; column++)
			{
				if (rows[row][column] == '1')
				{
					for (int dy = 0; dy < scale; dy++)
					{
						for (int dx = 0; dx < scale; dx++)
						{
							put_pixel(pixels, size, x + column * scale + dx, y + row * scale + dy, r, g, b);
						}
					}
				}
			}
		}
		x += 6 * scale;
	}
}

bool house_atlas_template(const char *png_path, const char *guide_path)
{
	int size = ATLAS_SIZE;
	uint8_t *pixels = malloc((size_t)size * (size_t)size * 4);
	FILE *guide;
	bool ok;

	if (pixels == NULL)
	{
		return false;
	}
	// A faint checker over everything (the painter sees the texel scale),
	// each cell framed in red, its index and name in its top left corner,
	// its size in meters under them
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			uint8_t grey = ((x / 32 + y / 32) % 2 == 0) ? 200 : 185;

			put_pixel(pixels, size, x, y, grey, grey, grey);
		}
	}
	for (int cell = 0; cell < HOUSE_CELL_COUNT; cell++)
	{
		const atlas_cell_t *c = &cells[cell];
		char label[96];

		for (int x = c->x; x < c->x + c->width; x++)
		{
			for (int k = 0; k < 2; k++)
			{
				put_pixel(pixels, size, x, c->y + k, 200, 30, 30);
				put_pixel(pixels, size, x, c->y + c->height - 1 - k, 200, 30, 30);
			}
		}
		for (int y = c->y; y < c->y + c->height; y++)
		{
			for (int k = 0; k < 2; k++)
			{
				put_pixel(pixels, size, c->x + k, y, 200, 30, 30);
				put_pixel(pixels, size, c->x + c->width - 1 - k, y, 200, 30, 30);
			}
		}
		snprintf(label, sizeof(label), "%d", cell);
		draw_text(pixels, size, c->x + 8, c->y + 8, 4, label, 160, 20, 20);
		draw_text(pixels, size, c->x + 8, c->y + 40, 2, c->name, 40, 40, 40);
		snprintf(label, sizeof(label), "%.2fX%.2fM", (double)c->meters_wide, (double)c->meters_high);
		draw_text(pixels, size, c->x + 8, c->y + 58, 2, label, 90, 90, 90);
	}
	folders_for(png_path);
	ok = write_png_file(png_path, pixels, size, size);
	free(pixels);
	guide = fopen(guide_path, "w");
	if (guide == NULL)
	{
		return false;
	}
	fprintf(guide, "# The houses' details atlas: what to paint\n\n");
	fprintf(guide, "One square picture, %d by %d pixels, cut into cells (see house_details_template.png: each cell is framed\n", size, size);
	fprintf(guide, "in red, with its number and name in its corner). Every cell is a separate small picture of one thing a medieval\n");
	fprintf(guide, "house wears; the game maps a window light, a shutter, the end of a beam or a hanging sign onto its cell, so each\n");
	fprintf(guide, "cell must be painted straight on (orthographic, seen square from the front), filling the whole cell edge to edge,\n");
	fprintf(guide, "in flat, even, shadowless daylight (the game lights it; do not paint a sun's shadow or highlights), with nothing\n");
	fprintf(guide, "of the surroundings (no wall round a window, no frame round a door leaf: only the thing itself).\n\n");
	fprintf(guide, "Style: a realistic, hand painted, weathered look, muted colors, the kind of thing found on a half timbered house\n");
	fprintf(guide, "in an old town: oak gone grey, iron gone rusty, lime wash, old glass. Nothing cartoonish, no outlines. The\n");
	fprintf(guide, "pixel scale is the same in every cell: 256 pixels are half a meter (so a window light is 0.5 by 1 m, a door\n");
	fprintf(guide, "leaf 1 by 2 m, a sign 1 by 0.5 m, a joist's end a quarter of a meter), and details should be sized accordingly.\n\n");
	fprintf(guide, "Transparency: where a cell says so (lantern, horseshoe, signs, hook, flower box, sundial, the heart in the\n");
	fprintf(guide, "shutter), the picture has a shape, and everything outside the shape is fully transparent (alpha 0); keep a\n");
	fprintf(guide, "clean hard edge. Elsewhere the cell is fully opaque. The glass of the windows is painted as seen by day;\n");
	fprintf(guide, "the game makes it glow at night by itself.\n\n");
	fprintf(guide, "Deliver the picture as a PNG with alpha, %d by %d, no compression artifacts, the cells exactly where the\n", size, size);
	fprintf(guide, "template puts them (paint over a copy of the template, then remove its red frames and labels).\n\n");
	fprintf(guide, "## The cells\n\n");
	fprintf(guide, "| # | name | pixels (x, y, width, height) | meters | what to paint |\n|---|---|---|---|---|\n");
	for (int cell = 0; cell < HOUSE_CELL_COUNT; cell++)
	{
		const atlas_cell_t *c = &cells[cell];

		fprintf(guide, "| %d | %s | %d, %d, %d, %d | %.2f x %.2f | %s |\n", cell, c->name, c->x, c->y, c->width, c->height, (double)c->meters_wide,
			(double)c->meters_high, c->brief);
	}
	fprintf(guide, "\n## Prompt to start from\n\n");
	fprintf(guide, "\"Paint a texture atlas for a video game, %d by %d pixels, following the attached template exactly: it is divided\n", size, size);
	fprintf(guide, "into cells framed in red, and each cell is one separate object seen straight from the front, filling its cell\n");
	fprintf(guide, "edge to edge, in flat shadowless light, realistic and weathered, medieval, muted colors, no outlines, no text.\n");
	fprintf(guide, "Remove the red frames and labels. Where an object has a shape (a lantern, a horseshoe, a sign board) the\n");
	fprintf(guide, "background is transparent. Cell by cell: ...\" followed by the table above.\n");
	fclose(guide);
	return ok;
}
