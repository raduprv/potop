// potop_twig: draws a conifer's twig from nothing, the picture the plant
// grower lays on its twig cards (a recipe's twig = ...): the twig upright,
// its cut foot at the bottom in the middle, on a clear background (alpha), a
// picture twice as tall as wide. A desktop tool: it is not part of the game
// and never ships with it.
//
//   potop_twig [--width W] [--seed N] KIND OUT.png
//
// Kinds:
//   pine     a mountain pine's (jneapăn): a stout shoot, needles in pairs,
//            long, stiff, a little curved, pointing forward, crowded towards
//            the tip into a brush round its bud; a side shoot or two
//   thuja    a thuja's (white cedar's): a flat fan of cords of tiny pressed
//            scales, each with a place of its own, another in its shade behind
//   thuja_fan  a thuja's twig of flat fans: blunt lobes of pressed scales,
//            yellow green at their tips, on a stem brown at its foot; a few pieces
//            dry and brown, more of them on one twig than on another
//   sunflower_head, sunflower_under, sunflower_leaf  a sunflower's head from
//            above and from below, and its leaf
//   tall_grass_1, _2, _3, _4  a broad blade of grass, shining, veined: two
//            wide ones with a pale foot, a smooth narrow one, one twisted over
//   grass_fescue, grass_reed  a tall grass's stem, a few leaves on it, its
//            panicle: smooth pointed spikelets; dense silky ones
//   fern_frond, fern_slender  a fern's frond twice cut, toothed pinnules close
//            along each pinna: a broad one, a slender one
//   mugwort, mugwort_leaf, mugwort_flowers  a mugwort's leafy top, one leaf of
//            it, its flowering top
//   dandelion_flower, dandelion_under, dandelion_leaf  a dandelion's head from
//            above, from below (save it as NAME_under.png), its leaf
//   cherry_leaves, cherry_flowers  a cherry's twig in leaf (broad toothed
//            leaves, some folded, a red bud by each) and in flower (pale pink
//            notched petals, facing every way, buds, the first small leaves)
//   willow  a willow's twig: a thin olive shoot, long narrow leaves bent up
//            along it like sickles, by turns each side
//   juniper  a juniper's: a branchy twig, needles in threes, short, sharp,
//            spreading, each with a pale stripe along it; blue green
//   corn_leaf  a maize leaf's blade, flat, upright (six times as tall as
//            wide: the mesh bends it): narrow foot, widest from a third up
//            to beyond its middle, a short point; a broad pale midrib, fine
//            parallel veins
//   corn_cob  a maize cob in its husks, side on, upright, three times as
//            tall as wide, outlined as plant_grow.c's spindle fruit wraps it
//            (fruit_shape = spindle): the husk's leaves up its sides, the
//            golden kernels in rows between them
//   corn_ear  the same shut: the husk green all along it, its silk out of
//            its tip (an ear on the plant)
//   tomato_leaf  a tomato's compound leaf: a big leaflet at its tip, three
//            pairs up its stalk, pointed, deeply lobed and toothed,
//            puckered; tiny ones between the pairs
//   tomato_skin, tomato_skin_orange, tomato_skin_green  a tomato's skin for
//            the round fruit (as berry_skin): ripe red, turning, green;
//            the calyx's green star at the stalk
//   corn_tassel  a maize plant's tassel (its top): a spike up the middle,
//            thin branches out of its foot arching over, pale straw
//            spikelets along them all (half again as tall as wide; no stem
//            under it: it sits right on the stalk)
//   rudbeckia_head, rudbeckia_under, rudbeckia_leaf  a black-eyed Susan's
//            head from above (golden oblong rays round a dark brown dome
//            of florets), from below (save it as NAME_under.png beside the
//            head's: paler rays, a ring of green bracts), its leaf (lance
//            shaped, dark green, hairy, a few shallow teeth)
//   yarrow_head, yarrow_under, yarrow_leaf  a yarrow's flat head from above
//            (tight clusters of tiny white flowers, gaps between them), from
//            below (save it as NAME_under.png: the green stalks branching
//            out to the clusters), its leaf (a long narrow feather cut into
//            fine segments)
//   valerian_head, valerian_under, valerian_leaf  a valerian's: as the
//            yarrow's, its flowers pale pink, its clusters looser; its leaf
//            pinnate (pairs of narrow toothed leaflets, one at its tip)
//   henbane_flower, henbane_under, henbane_leaf  a henbane's flower from
//            above (five round lobes, cream netted with purple veins, a
//            dark purple throat), from below (save it as NAME_under.png: the
//            corolla's pale back, the green hairy calyx), its leaf (coarse
//            pointed lobes, gray-green, hairy)
//   belladonna_flower, belladonna_under, belladonna_leaf, belladonna_berry
//            a deadly nightshade's: its bell from inside (purple-brown lobes,
//            a yellow-green throat veined purple), from outside (save it as
//            NAME_under.png: the purple back, a big green five-lobed calyx),
//            its leaf (oval, whole, pointed) and its berry's skin (glossy
//            black, the green star of sepals at its top)
//   mullein_flower, mullein_under, mullein_leaf  a mullein's flower from
//            above (five round lemon-yellow petals, the woolly stamens, the
//            orange anthers), from below (save it as NAME_under.png: the
//            petals' paler backs, the small woolly calyx), its leaf (big,
//            oblong, scalloped, gray-green felt, a broad pale midrib)
//   cattail_leaf, cattail_spike, cattail_male  a cattail's: its leaf (a
//            long flat gray-green strap, a third of the picture wide, its tip
//            dry, its foot pale), its spike's skin (dark brown velvet, the whole picture:
//            fruit_shape = rod wraps it), its male spike (a slim golden
//            tuft of pollen flowers round a thin stalk, for crossed cards)
//   water_lily_flower, water_lily_under, water_lily_pad  a white water
//            lily's flower from above (rings of white petals, the yellow
//            stamens), from below (save it as NAME_under.png: four olive
//            sepals), its pad (round, slit from its rim at the picture's
//            foot to its middle, dark glossy green)
//   lotus_flower, lotus_under, lotus_leaf  a sacred lotus's flower from
//            above (broad pink petals, the flat seed head, golden
//            stamens), from below (save it as NAME_under.png: the outer
//            petals' backs, small sepals), its leaf (round, whole, its
//            stalk under its middle, blue-green and waxy)
//   reed_leaf, reed_plume  a common reed's leaf (long, widest a quarter
//            up, a fine point, gray-green, its tip dry) and its plume (a
//            feathery panicle nodding to one side, purple-brown spikelets in
//            silvery hairs, for crossed cards)
//   horsetail_branch  a field horsetail's branch, one of a whorl's: a thin
//            jointed green rod, a dark little sheath at each joint
//   yellow_flag_flower, yellow_flag_under, yellow_flag_leaf  a yellow
//            flag iris's flower from above (three broad yellow falls veined
//            brown, short standards, style arms), from below (save it as
//            NAME_under.png: greener backs, the spathe), its leaf (a sword)
//   sedge_leaf, sedge_spikes  a pond sedge's leaf (long, narrow, keeled,
//            gray-green) and its spikes (dark slim male ones at the top,
//            fat green-brown female ones under them, for crossed cards)
//   echinacea_head, echinacea_under  a purple coneflower's head from above
//            (pink-purple rays, notched, round an orange-brown cone) and
//            from below (save it as NAME_under.png); its leaves: the
//            rudbeckia's
//   daisy_head, daisy_under  an ox-eye daisy's head (white rays, a yellow
//            eye), from above and below (NAME_under.png)
//   chicory_head, chicory_under  a chicory's head (pale blue rays, square
//            and toothed at their tips, a small blue eye), above and below
//   campanula_flower, campanula_under  a bellflower's bell, inside and
//            outside (NAME_under.png: violet, the green calyx teeth)
//   celandine_flower, celandine_under, celandine_leaf  a greater celandine's
//            flower (four yellow petals) above and below, its leaf (rounded
//            lobed leaflets, blue-green)
//   clover_leaf, clover_white, clover_red  a clover's leaf (three leaflets,
//            pale chevrons) and its heads (white, red: florets in rings
//            from the middle, for a ball head)
//   burdock_head, burdock_under, burdock_leaf; thistle_head, thistle_under,
//            thistle_leaf  a burdock's and a spear thistle's head (a cup
//            head: the purple brush above, the ball of hooked or spiny
//            bracts below, NAME_under.png) and leaf (burdock: big,
//            heart-shaped; thistle: lobed, spine-tipped)
//   cholla_spines  a cholla's spine tuft (long straw-gold spines fanning
//            up from the picture's foot, for standing crossed cards)
//   linden   a linden's twig: round heart shaped leaves, toothed, by turns
//            each side of shoots all the way up the picture, lying over one
//            another, some a little yellower, dull
//   poplar   a poplar's twig: heart leaves one by one each side on long
//            stalks, a few yellower, glossy
//   birch    a (silver) birch's twig: small toothed triangle leaves one by
//            one on thin dark shoots
//   maple    a (Norway) maple's twig: five lobed leaves in pairs on long
//            stalks
//   hazel, hawthorn, hawthorn_flowers, dog_rose, dog_rose_flowers  shrubs' twigs: in
//            leaf, and with their flowers (the hawthorn's white, the rose's pink)
//   hornbeam a hornbeam's twig: pointed toothed leaves one by one each
//            side, many straight veins, pleated
//   chestnut a horse chestnut's twig: leaves in pairs, each a hand of
//            toothed leaflets on a long stalk, a big bud at the tip
//   oak      an (English) oak's twig: crooked shoots all the way up the
//            picture, round lobed leaves on next to no stalks crowded at
//            their ends, round buds at the tips
//   beech    a beech's twig: a flat spray, a zigzag shoot, oval pointed
//            leaves alternately left and right, straight parallel veins,
//            long slender buds
//   creosote  a creosote bush's twig (a grey zigzag stem, dark bands at
//            its nodes; small olive V-shaped leaf pairs, yellow flowers
//            and fuzzy white seed balls at the tips)
//   creosote_leaf, creosote_bloom  a creosote's leafy shoot tip for single
//            leaf cards on a bush grown down to its fine shoots (bloom: a
//            flower or a seed ball at its tip too)
//   sagebrush_leaf, sagebrush_bloom  a sagebrush's leafy shoot tip (small
//            silver gray wedge leaves crowding a shreddy stem; bloom: a
//            spike of tiny yellowish flower heads at its top)
//   bunchgrass_leaf, bunchgrass_head  a desert bunchgrass's leaf (very
//            narrow, rolled, gray green at its foot, straw up it) and its
//            head (an open airy panicle, small awned spikelets)
//   agave_leaf, agave_flowers  an agave's leaf (thick, blue gray, waxy,
//            hooked brown teeth along its wavy edge, a dark spine at its
//            tip) and a cluster of its yellow flowers for the tall stalk's
//            branches
//   yucca_leaf, yucca_flowers  a yucca's leaf (a stiff narrow sword, a
//            sharp brown tip, curly white threads peeling off its rims)
//            and a cluster of its nodding creamy bells
//   ocotillo_leaves, ocotillo_flowers  a stretch of an ocotillo's leafy whip
//            (gray spines, tufts of small green leaves crowding it), for
//            cards laid along the whip; a small loose cluster of its
//            scarlet tubes for its twigs' tips
//   date_palm_frond, date_palm_frond_dead  a date palm's frond (a pale
//            rachis, spines at its foot, stiff gray green pinnae; dead:
//            straw brown, limp, hanging back; yellow: yellow green,
//            golden to the tips); date_cluster  a bunch of
//            dates hanging from its orange stalk
//   cactus_spines, barrel_spines  a cactus's spine cluster (an areole,
//            spines round it; barrel: a long hooked red middle one), for
//            cards on its crests
//   opuntia_cactus_flower, saguaro_cactus_flower, barrel_cactus_flower,
//            hedgehog_cactus_flower (and _under, as NAME_under.png): cacti's
//            flowers (yellow, white, orange, magenta) for cup heads
//   cactus_fruit  a prickly pear's fruit's skin (red-purple, areole dots)
//   poppy_flower, poppy_under, poppy_leaf  a corn poppy's flower from above
//            (four scarlet crinkled petals, black blotches, the seed head),
//            from below (save it as NAME_under.png), its leaf (cut into
//            narrow toothed lobes)
//   cornflower_head, cornflower_under, cornflower_leaf  a cornflower's head
//            from above (blue funnel florets round a purple tuft), from
//            below (save it as NAME_under.png: the fringed bracts' urn), its
//            leaf (long, narrow)
//   nettle_leaf  a stinging nettle's leaf (heart-shaped, a long point,
//            coarsely sawn, dark green, deep veins)
//   nettle_flowers  its flower spray (a branching axis from the picture's
//            foot, thick with fluffy whitish-green clumps: a fruit card)
//   plantain_leaf, plantain_spike  a greater plantain's leaf (broad, oval,
//            on a short stalk, veins along it from its foot) and its spike
//            (a long slim rod of tiny flowers, for crossed cards)
//
// It is drawn three times as big and averaged down (the edges smooth), then
// the color spread out under the clear background (no dark halos when the
// picture is made smaller).

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image_write.h"

#define SUPERSAMPLE 3
#define PI_F 3.14159265f

typedef struct
{
	int width;                     // the drawing's (SUPERSAMPLE times the picture's)
	int height;
	float *pixels;                 // RGBA, premultiplied
	float scale;                   // pixels a unit (the picture's width is one unit)
	float tall;                    // its height, units
	float fit;                     // the drawing shrunk this much round the foot to fit (1: as drawn)
	float foot_x;                  // (that foot, units)
	float foot_y;
	float *depth;                  // NULL, or each pixel's nearest depth so far (bigger: nearer); what is behind it is not drawn there
} canvas_t;

typedef struct
{
	uint64_t state;
} random_t;

static uint32_t random_next(random_t *random)
{
	random->state = random->state * 6364136223846793005ull + 1442695040888963407ull;
	return (uint32_t)(random->state >> 33);
}

static float random_float(random_t *random)
{
	return (float)(random_next(random) & 0xFFFFFF) / 16777216.0f;
}

static float random_range(random_t *random, float low, float high)
{
	return low + (high - low) * random_float(random);
}

static float clampf(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

static float smooth_step(float low, float high, float value)
{
	float t = clampf((value - low) / (high - low), 0.0f, 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

static float mixf(float a, float b, float t)
{
	return a + (b - a) * t;
}

// --- Drawing --------------------------------------------------------------------------

// A color with how it is lit across a round piece: shade 0 at the edge in
// shadow, 1 at the lit edge
typedef struct
{
	float dark[3];
	float light[3];
	float stripe[3];               // a pale line along the middle (juniper), if stripe_width > 0
	float stripe_width;            // of the half width
	float tip[3];                  // towards the far end
	float tip_from;                // along 0..1, the tip color from here
	float rough;                   // bark: its scales and cracks (0: smooth)
	float brightness;              // all of it this much brighter or darker (1: as it is; 0 counts as 1)
	float rim;                     // its rim this much darker (a needle's outline against those behind; 0: none)
	float gloss;                   // a bright line along its lit side (0: none)
	float shadow;                  // > 0: a shadow, not paint: what is under it darkened by this much, nothing added where clear
	float foot[3];                 // towards its foot (a needle pale where it leaves its sheath) ...
	float foot_to;                 // ... up to this far along (0: none)
	float bumps;                   // knobs on it (where needles fell: a pine's shoots and stem), 0: none
} paint_t;

// Value noise over the drawing's pixels (bark): smooth, 0..1
static float hash_unit(int x, int y)
{
	uint32_t value = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u;

	value ^= value >> 13;
	value *= 0x5BD1E995u;
	value ^= value >> 15;
	return (float)(value & 0xFFFF) / 65535.0f;
}

static float value_noise(float x, float y)
{
	int ix = (int)floorf(x);
	int iy = (int)floorf(y);
	float fx = x - (float)ix;
	float fy = y - (float)iy;
	float a = hash_unit(ix, iy);
	float b = hash_unit(ix + 1, iy);
	float c = hash_unit(ix, iy + 1);
	float d = hash_unit(ix + 1, iy + 1);

	fx = fx * fx * (3.0f - 2.0f * fx);
	fy = fy * fy * (3.0f - 2.0f * fy);
	return mixf(mixf(a, b, fx), mixf(c, d, fx), fy);
}

// Value noise in a few octaves (0..1, about 0.5 on average): finer
// detail on the coarse, each octave shifted so their lattices do not line up
static float fractal_noise(float x, float y, int octaves)
{
	float sum = 0.0f;
	float weight = 0.5f;
	float total = 0.0f;

	for (int i = 0; i < octaves; i++)
	{
		sum += value_noise(x + 17.3f * (float)i, y - 31.7f * (float)i) * weight;
		total += weight;
		x = x * 2.03f + 5.1f;
		y = y * 1.97f - 3.7f;
		weight *= 0.5f;
	}
	return sum / total;
}

// One piece of a needle or a stem: from a (radius ra) to b (radius rb), as
// far along the whole as along_a .. along_b; lit from the upper left
static void draw_segment(canvas_t *canvas, float ax, float ay, float ra, float bx, float by, float rb, float along_a, float along_b,
	const paint_t *paint)
{
	float s = canvas->scale * canvas->fit;
	float x0 = (canvas->foot_x + (ax - canvas->foot_x) * canvas->fit) * canvas->scale;
	float y0 = (canvas->foot_y + (ay - canvas->foot_y) * canvas->fit) * canvas->scale;
	float x1 = (canvas->foot_x + (bx - canvas->foot_x) * canvas->fit) * canvas->scale;
	float y1 = (canvas->foot_y + (by - canvas->foot_y) * canvas->fit) * canvas->scale;
	float r0 = ra * s;
	float r1 = rb * s;
	float dx = x1 - x0;
	float dy = y1 - y0;
	float length_squared = dx * dx + dy * dy;
	float rmax = fmaxf(r0, r1) + 1.0f;
	int left = (int)floorf(fminf(x0, x1) - rmax);
	int right = (int)ceilf(fmaxf(x0, x1) + rmax);
	int top = (int)floorf(fminf(y0, y1) - rmax);
	int bottom = (int)ceilf(fmaxf(y0, y1) + rmax);
	// (across: the side the light comes from, the upper left)
	float normal_x = length_squared > 0.0f ? -dy / sqrtf(length_squared) : 0.0f;
	float normal_y = length_squared > 0.0f ? dx / sqrtf(length_squared) : 1.0f;
	float light_side = -0.7f * normal_x - 0.7f * normal_y;

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = (float)x + 0.5f - x0;
			float py = (float)y + 0.5f - y0;
			float t = length_squared > 0.0f ? clampf((px * dx + py * dy) / length_squared, 0.0f, 1.0f) : 0.0f;
			float cx = px - t * dx;
			float cy = py - t * dy;
			float distance = sqrtf(cx * cx + cy * cy);
			float radius = mixf(r0, r1, t);
			float coverage = clampf(radius - distance + 0.5f, 0.0f, 1.0f);
			float across;
			float shade;
			float along;
			float color[3];
			float *pixel;

			if (coverage <= 0.0f || radius <= 0.0f)
			{
				continue;
			}
			// (-1 .. 1 across the piece, signed towards the light)
			across = clampf((cx * normal_x + cy * normal_y) / fmaxf(radius, 0.5f), -1.0f, 1.0f);
			shade = 0.5f + 0.5f * across * (light_side >= 0.0f ? 1.0f : -1.0f);
			// (round: the middle bulges towards the viewer, lit)
			shade = clampf(0.35f + 0.65f * shade * (0.6f + 0.4f * sqrtf(fmaxf(1.0f - across * across, 0.0f))), 0.0f, 1.0f);
			along = mixf(along_a, along_b, t);
			for (int k = 0; k < 3; k++)
			{
				color[k] = mixf(paint->dark[k], paint->light[k], shade);
				if (paint->tip_from < 1.0f && along > paint->tip_from)
				{
					color[k] = mixf(color[k], paint->tip[k], clampf((along - paint->tip_from) / (1.0f - paint->tip_from), 0.0f, 1.0f));
				}
				if (paint->foot_to > 0.0f && along < paint->foot_to)
				{
					color[k] = mixf(paint->foot[k], color[k], along / paint->foot_to);
				}
				if (paint->stripe_width > 0.0f && fabsf(across) < paint->stripe_width)
				{
					color[k] = mixf(color[k], paint->stripe[k], 0.75f * (1.0f - fabsf(across) / paint->stripe_width));
				}
			}
			if (paint->rough > 0.0f)
			{
				// (scales: blocks along the piece, dark cracks between)
				float block = value_noise((float)x / 7.0f, (float)y / 7.0f) * 0.6f + value_noise((float)x / 2.5f, (float)y / 2.5f) * 0.4f;
				float crack = 1.0f - 0.7f * powf(clampf(1.0f - fabsf(block - 0.5f) * 6.0f, 0.0f, 1.0f), 2.0f);

				for (int k = 0; k < 3; k++)
				{
					color[k] *= mixf(1.0f, (0.65f + 0.7f * block) * crack, paint->rough);
				}
			}
			if (paint->bumps > 0.0f)
			{
				// (a knob: lit on its upper left, shaded on its lower right)
				float here = value_noise((float)x / 11.0f, (float)y / 11.0f);
				float upper = value_noise(((float)x - 3.0f) / 11.0f, ((float)y - 3.0f) / 11.0f);
				float knob = clampf((here - 0.62f) / 0.12f, 0.0f, 1.0f);
				float relief = clampf((upper - here) * 6.0f, -1.0f, 1.0f);

				for (int k = 0; k < 3; k++)
				{
					color[k] *= 1.0f + paint->bumps * knob * (0.45f * -relief - 0.15f);
				}
			}
			if (paint->brightness > 0.0f)
			{
				for (int k = 0; k < 3; k++)
				{
					color[k] *= paint->brightness;
				}
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			if (paint->shadow > 0.0f)
			{
				// (soft: thinning to its rim)
				float soft = coverage * (1.0f - fabsf(across));

				for (int k = 0; k < 3; k++)
				{
					pixel[k] *= 1.0f - paint->shadow * soft;
				}
				continue;
			}
			if (paint->rim > 0.0f)
			{
				float edge = clampf((fabsf(across) - 0.55f) / 0.45f, 0.0f, 1.0f);

				for (int k = 0; k < 3; k++)
				{
					color[k] *= 1.0f - paint->rim * edge * edge;
				}
			}
			if (paint->gloss > 0.0f)
			{
				// (on the lit side, a little off the middle)
				float lit = across * (light_side >= 0.0f ? 1.0f : -1.0f);
				float line = clampf(1.0f - fabsf(lit - 0.35f) / 0.22f, 0.0f, 1.0f);

				for (int k = 0; k < 3; k++)
				{
					color[k] = mixf(color[k], fminf(color[k] * 1.6f + 0.06f, 1.0f), paint->gloss * line);
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A curved piece (a quadratic curve from a through the control c to b), its
// radius from ra to rb, in pieces
static void draw_curve(canvas_t *canvas, float ax, float ay, float cx, float cy, float bx, float by, float ra, float rb, const paint_t *paint)
{
	const int pieces = 10;
	float last_x = ax;
	float last_y = ay;

	for (int i = 1; i <= pieces; i++)
	{
		float t = (float)i / (float)pieces;
		float u = 1.0f - t;
		float x = u * u * ax + 2.0f * u * t * cx + t * t * bx;
		float y = u * u * ay + 2.0f * u * t * cy + t * t * by;
		float t0 = (float)(i - 1) / (float)pieces;

		draw_segment(canvas, last_x, last_y, mixf(ra, rb, t0), x, y, mixf(ra, rb, t), t0, t, paint);
		last_x = x;
		last_y = y;
	}
}

// --- A needle --------------------------------------------------------------------------

// What a conifer's needles look like: their outline, how round they are,
// their colors; one for every needle of a kind (each needle varies it a
// little). A pine's: long, round, rounded tips, a pale foot; a spruce's:
// short, four sided, sharp; a fir's: flat, notched, two pale stripes under
typedef struct
{
	float foot_narrow;             // the foot this much narrower than the middle (where it leaves the twig)
	float tip_round;               // 1: the tip a half round; 0: drawn out to a point
	float tip_length;              // the tip's share of the length (where it narrows)
	float flat;                    // 0: round across (lit like a cylinder); 1: flat (lit evenly)
	float foot[3];                 // the color at the foot ...
	float middle[3];               // ... along most of it ...
	float tip[3];                  // ... and at the tip
	float foot_to;                 // the foot's color up to this far along
	float tip_from;                // the tip's color from this far along
	float stripes;                 // pale stripes along it (stomata), 0: none, 1: two plain ones
	float stripe_color[3];
	float streaks;                 // fine lines along it, lighter and darker (0: monochrome)
	float gloss;                   // a soft bright band along its lit side
	float shade;                   // how dark its shadowed side gets (0..1)
	float cone_ratio;              // > 0: drawn to be wrapped on a cone whose foot ring is this share of its rim's: wider towards its foot by as
	                               // much as the cone narrows there (as wide as half_width at its tip, at most cone_widest times that)
	float cone_widest;
	// Two toned: the half facing the light this color (a spruce's four
	// sided needle: its lit face yellow green, a sharp ridge along its
	// middle, the other face darker), 0: one color all round
	float two_tone;
	float light_side[3];
	bool two_tone_fixed;           // the light half always the needle's right (its own color, not the light's: no light baked in)
	float hue_spread;              // how far each needle's own hue strays (yellower or bluer), on top of the usual (0: the usual)
	float round_shade;             // darker towards its edges, lightest along its middle (its roundness, the same whatever the light; 0: none)
	float foot_shade;              // darker towards its foot, in among the others by the shoot, lighter out at its tip (0: none)
	float flecks;                  // fine pale specks in lines along it (stomata, a waxy bloom), sharp, a pixel or two each (0: none)
	float fleck_color[3];
} needle_shape_t;

// One needle: from (ax, ay) along a curve through (cx, cy) to (bx, by),
// half_width at its widest, drawn in the shape's outline and colors;
// brightness and hue_shift (towards yellow) its own; dry: a brown tip from
// this far along (1: none)
static void draw_needle_shape(canvas_t *canvas, const needle_shape_t *shape, float ax, float ay, float cx, float cy, float bx, float by,
	float half_width, float brightness, float hue_shift, float dry, uint32_t grain_seed)
{
	enum { PIECES = 12 };
	float points[PIECES + 1][2];
	float lengths[PIECES + 1];
	float s = canvas->scale * canvas->fit;
	float total;
	float left = 1e9f;
	float right = -1e9f;
	float top = 1e9f;
	float bottom = -1e9f;
	float grain_offset = (float)(grain_seed % 1000u) * 7.31f;

	// The curve in the drawing's pixels, and how far along it each point is
	for (int i = 0; i <= PIECES; i++)
	{
		float t = (float)i / (float)PIECES;
		float u = 1.0f - t;
		float x = u * u * ax + 2.0f * u * t * cx + t * t * bx;
		float y = u * u * ay + 2.0f * u * t * cy + t * t * by;

		points[i][0] = (canvas->foot_x + (x - canvas->foot_x) * canvas->fit) * canvas->scale;
		points[i][1] = (canvas->foot_y + (y - canvas->foot_y) * canvas->fit) * canvas->scale;
		lengths[i] = i == 0 ? 0.0f
			: lengths[i - 1] + sqrtf((points[i][0] - points[i - 1][0]) * (points[i][0] - points[i - 1][0])
				+ (points[i][1] - points[i - 1][1]) * (points[i][1] - points[i - 1][1]));
		left = fminf(left, points[i][0]);
		right = fmaxf(right, points[i][0]);
		top = fminf(top, points[i][1]);
		bottom = fmaxf(bottom, points[i][1]);
	}
	total = fmaxf(lengths[PIECES], 1e-3f);
	half_width *= s;
	{
		int x0 = (int)floorf(left - half_width - 2.0f);
		int x1 = (int)ceilf(right + half_width + 2.0f);
		int y0 = (int)floorf(top - half_width - 2.0f);
		int y1 = (int)ceilf(bottom + half_width + 2.0f);

		x0 = x0 < 0 ? 0 : x0;
		y0 = y0 < 0 ? 0 : y0;
		x1 = x1 >= canvas->width ? canvas->width - 1 : x1;
		y1 = y1 >= canvas->height ? canvas->height - 1 : y1;
		for (int y = y0; y <= y1; y++)
		{
			for (int x = x0; x <= x1; x++)
			{
				float px = (float)x + 0.5f;
				float py = (float)y + 0.5f;
				float best = 1e9f;
				float along = 0.0f;
				float side = 0.0f;
				float width;
				float across;
				float coverage;
				float lit;
				float color[3];
				float *pixel;

				// (the nearest point of the curve: how far along, which side)
				for (int i = 0; i < PIECES; i++)
				{
					float dx = points[i + 1][0] - points[i][0];
					float dy = points[i + 1][1] - points[i][1];
					float length_squared = dx * dx + dy * dy;
					float t = length_squared > 0.0f ? clampf(((px - points[i][0]) * dx + (py - points[i][1]) * dy) / length_squared, 0.0f, 1.0f) : 0.0f;
					float ex = px - (points[i][0] + t * dx);
					float ey = py - (points[i][1] + t * dy);
					float distance = ex * ex + ey * ey;

					if (distance < best)
					{
						best = distance;
						along = (lengths[i] + t * sqrtf(length_squared)) / total;
						// (signed: its right of the heading positive)
						side = (dx * ey - dy * ex) >= 0.0f ? 1.0f : -1.0f;
					}
				}
				best = sqrtf(best);
				// The outline: a narrower foot, full along, the tip a half
				// round or drawn out
				width = half_width * (1.0f - shape->foot_narrow * powf(fmaxf(1.0f - along / 0.12f, 0.0f), 2.0f));
				if (shape->cone_ratio > 0.0f)
				{
					width *= fminf(1.0f / (shape->cone_ratio + (1.0f - shape->cone_ratio) * along), shape->cone_widest);
				}
				if (along > 1.0f - shape->tip_length)
				{
					float into = (along - (1.0f - shape->tip_length)) / fmaxf(shape->tip_length, 1e-3f);
					float round = sqrtf(fmaxf(1.0f - into * into, 0.0f));
					float pointed = 1.0f - into;

					width *= mixf(pointed, round, shape->tip_round);
				}
				coverage = clampf(width - best + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f || width <= 0.0f)
				{
					continue;
				}
				across = clampf(side * best / width, -1.0f, 1.0f);
				// Lit from the upper left: a cylinder (or a flat strip)
				{
					float normal_x = across * (1.0f - shape->flat);
					float normal_z = sqrtf(fmaxf(1.0f - normal_x * normal_x, 0.0f));
					// (which side of the heading faces the light: the heading's
					// right is towards the light when it points up and left)
					float dx = points[PIECES][0] - points[0][0];
					float dy = points[PIECES][1] - points[0][1];
					float facing = (-dy * -0.7f + dx * -0.7f) >= 0.0f ? 1.0f : -1.0f;

					lit = clampf(0.55f + 0.45f * (normal_x * facing * 0.8f + normal_z * 0.6f), 0.0f, 1.0f);
					lit = mixf(1.0f - shape->shade, 1.0f, lit);
					for (int k = 0; k < 3; k++)
					{
						float base = shape->middle[k];

						if (along < shape->foot_to)
						{
							base = mixf(shape->foot[k], base, along / fmaxf(shape->foot_to, 1e-3f));
						}
						if (along > shape->tip_from)
						{
							base = mixf(base, shape->tip[k], (along - shape->tip_from) / fmaxf(1.0f - shape->tip_from, 1e-3f));
						}
						// (towards yellow, its own)
						base += hue_shift * (k == 0 ? 0.06f : (k == 1 ? 0.03f : -0.03f)) * (shape->two_tone > 0.0f ? 1.4f : 1.0f) * (1.0f + shape->hue_spread);
						if (along > dry)
						{
							float brown[3] = { 0.44f, 0.32f, 0.19f };

							base = mixf(base, brown[k], clampf((along - dry) / 0.06f, 0.0f, 1.0f));
						}
						color[k] = base * lit * brightness;
					}
					if (shape->flecks > 0.0f)
					{
						// (in a few lines along it, each broken into short dashes)
						float line = fabsf(sinf((across + 1.0f) * 3.3f * PI_F + grain_offset));
						float dash = value_noise(across * 9.0f + grain_offset * 3.0f, along * total / 2.2f);
						float speck = smooth_step(0.78f, 0.95f, line) * smooth_step(0.42f, 0.6f, dash) * shape->flecks;

						for (int k = 0; k < 3; k++)
						{
							color[k] = mixf(color[k], shape->fleck_color[k] * brightness, clampf(speck, 0.0f, 1.0f));
						}
					}
					if (shape->foot_shade > 0.0f)
					{
						float out_share = sqrtf(clampf(along, 0.0f, 1.0f));

						for (int k = 0; k < 3; k++)
						{
							color[k] *= mixf(1.0f - shape->foot_shade, 1.0f + 0.3f * shape->foot_shade, out_share);
						}
					}
					if (shape->round_shade > 0.0f)
					{
						float middle = sqrtf(fmaxf(1.0f - across * across, 0.0f));

						for (int k = 0; k < 3; k++)
						{
							color[k] *= mixf(1.0f - shape->round_shade, 1.0f + 0.25f * shape->round_shade, middle);
						}
					}
					if (shape->two_tone > 0.0f)
					{
						float lit_half = clampf((across * (shape->two_tone_fixed ? 1.0f : facing) + 0.1f) / 0.2f, 0.0f, 1.0f);

						for (int k = 0; k < 3; k++)
						{
							float light = shape->light_side[k] + hue_shift * (k == 0 ? 0.08f : (k == 1 ? 0.04f : -0.03f));

							// (towards its tip the tip's color on that side too)
							if (along > shape->tip_from)
							{
								light = mixf(light, shape->tip[k] * 1.1f, (along - shape->tip_from) / fmaxf(1.0f - shape->tip_from, 1e-3f));
							}

							color[k] = mixf(color[k] * (1.0f - 0.15f * shape->two_tone), light * brightness * mixf(0.85f, 1.0f, lit),
								lit_half * shape->two_tone);
						}
					}
					// Pale stripes along it
					if (shape->stripes > 0.0f)
					{
						float stripe = clampf(1.0f - fabsf(fabsf(across) - 0.45f) / 0.18f, 0.0f, 1.0f) * shape->stripes;

						for (int k = 0; k < 3; k++)
						{
							color[k] = mixf(color[k], shape->stripe_color[k] * lit * brightness, stripe * 0.7f);
						}
					}
					// Fine lines along it, lighter and darker
					if (shape->streaks > 0.0f)
					{
						float streak = value_noise(across * 6.0f + grain_offset, along * total / 40.0f) - 0.5f;
						float fleck = value_noise(across * 3.0f - grain_offset, along * total / 9.0f) - 0.5f;

						for (int k = 0; k < 3; k++)
						{
							color[k] *= 1.0f + shape->streaks * (streak * 0.5f + fleck * 0.25f);
						}
					}
					// A soft bright band on the lit side
					if (shape->gloss > 0.0f)
					{
						float band = clampf(1.0f - fabsf(across * facing - 0.3f) / 0.3f, 0.0f, 1.0f);

						band = band * band * (3.0f - 2.0f * band);
						for (int k = 0; k < 3; k++)
						{
							color[k] += shape->gloss * band * 0.12f * brightness;
						}
					}
				}
				pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = clampf(color[k], 0.0f, 1.0f) * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- A shoot ---------------------------------------------------------------------------

typedef struct
{
	float fx;
	float fy;
	float angle;
	float bend;
	float length;
	float radius;
	float scale;                   // its needles' size, of the main shoot's
	float taper;                   // its radius at its tip, of its foot's (0 counts as 0.45)
	bool bare;                     // no needles on it (a branch carrying shoots)
	float needles_from;            // its needles from this far along (0: the style's)
	float crook;                   // how crooked (its heading wanders by up to this many radians)
	float phase;                   // (where its wander starts)
	const paint_t *bark;           // its own bark (NULL: the twig's)
} shoot_t;

// A shoot's point and heading as far along it as t, its crooks in
static void shoot_point(const shoot_t *shoot, float t, float *x, float *y, float *heading)
{
	// (the crooks: the heading wanders, the point follows it, summed in
	// steps so it stays on the drawn line)
	const int steps = 32;
	float px = shoot->fx;
	float py = shoot->fy;
	float angle = shoot->angle;

	for (int i = 0; i < steps; i++)
	{
		float u = ((float)i + 0.5f) / (float)steps * t;

		angle = shoot->angle + shoot->bend * u + shoot->crook * (sinf(u * 9.0f + shoot->phase) * 0.5f + sinf(u * 23.0f + shoot->phase * 1.7f) * 0.3f
			+ sinf(u * 47.0f + shoot->phase * 2.3f) * 0.2f);
		px += sinf(angle) * shoot->length * t / (float)steps;
		py -= cosf(angle) * shoot->length * t / (float)steps;
	}
	*x = px;
	*y = py;
	*heading = angle;
}

typedef struct
{
	float x;
	float y;
	float angle;                   // the needle's heading
	float length;
	float curl;                    // how far it curves (radians over it)
	float radius;
	float depth;                   // -1 behind the shoot .. 1 in front (drawn in this order, darker behind)
	float hue;                     // 0..1: which of the greens
	float brightness;
	float dry;                     // its tip dried brown, from this far along (1: green to its tip)
	float gloss;                   // how glossy, of the style's
	bool sheath;                   // the first of its pair: its sheath drawn at its foot
} needle_t;

static int compare_needles(const void *first, const void *second)
{
	float a = ((const needle_t *)first)->depth;
	float b = ((const needle_t *)second)->depth;

	return a < b ? -1 : (a > b ? 1 : 0);
}

typedef struct
{
	float length_low;              // a needle's length, units
	float length_high;
	float radius;                  // its half width at its foot
	float angle_low;               // from the shoot's heading, radians
	float angle_high;
	float curl;                    // towards the shoot's tip (radians over it, give or take half)
	int per_bundle;                // needles in each bundle (pairs, threes)
	float bundles_per_unit;        // along the shoot, at its foot ...
	float crowding;                // ... and this many times as many at its tip
	float bare;                    // the shoot's share at its foot with no needles
	float brush;                   // the tip's brush: needles round the bud, pointing on
	paint_t greens[2];             // the needles (picked between by each one's hue)
	float behind_dark;             // the needles behind the shoot this much darker
	float spread_taper;            // the needles near the shoot's tip spread this share as far as at the tuft's foot (0 counts as 1)
	float brightness_spread;       // each needle give or take this much brighter
	bool pairs_together;           // a bundle's needles side by side, a little apart (a pine's pairs), not round the shoot
	float rim;                     // each needle's outline darker by this much (they stand apart)
	float gloss;                   // a bright line along each
	float shadow;                  // each casts a shadow this dark on those behind it (0: none)
	float tip_radius;              // a needle's half width at its tip, of its foot's (0: 0.15, sharp)
	float unevenness;              // how much needles differ (thickness, length, curve), 0..1
	float dry_share;               // the needles with dried tips
	float broken_share;            // the needles broken short (a dry stub of a tip)
	paint_t sheath;                // a pair's sheath at its foot (its tip_from 0: none)
	float foot_pale[3];            // a needle's color where it leaves its sheath
	const needle_shape_t *shape;   // the needles drawn in this outline and colors (NULL: as shaded strokes)
	float order;                   // 0: bundles round the shoot at random; 1: evenly in a spiral (the golden angle), their angles and lengths alike
	float new_growth;              // the needles near each shoot's tip this much yellower (this year's growth; 0: none)
	float flatten;                 // the needles pushed out to the shoot's two sides (seen from above, a comb; 0: all round it)
	float front_from;              // only the needles this far towards us drawn over the shoots (0: all those in front of them)
	float curl_outward;            // the needles away from a shoot's tip curve out (this much of curl; 0: all curve in), those at its tip in round the bud
	float tip_shorter;             // the needles at a shoot's very tip this share shorter (0: as long as the rest)
	bool alternate;                // each next needle on the other side of the shoot (the spiral seen side on: never two in a row on one side)
} needle_style_t;

#define NEEDLES_MAX 20000

static int add_shoot_needles(needle_t *needles, int count, random_t *random, const needle_style_t *style_in, const shoot_t *shoot)
{
	float length = shoot->length;
	float scale = shoot->scale;
	float needles_from = shoot->needles_from;
	needle_style_t own = *style_in;
	const needle_style_t *style = &own;
	float t;

	if (needles_from > 0.0f)
	{
		own.bare = needles_from;
	}
	t = style->bare;
	int bundle_index = 0;

	while (t < 1.0f && count < NEEDLES_MAX - 16)
	{
		float density = style->bundles_per_unit * mixf(1.0f, style->crowding, t * t) / fmaxf(scale, 0.2f);
		float x;
		float y;
		float heading;

		float bundle_around = 0.0f;

		shoot_point(shoot, t, &x, &y, &heading);
		for (int k = 0; k < style->per_bundle; k++)
		{
			needle_t *needle = &needles[count++];
			// (a bundle's needles round the shoot: seen from the side,
			// some to the left, some to the right, some towards us)
			// (a pine's pair: from one sheath, a little apart)
			// (in order: the bundles round the shoot by the golden angle, as
			// they grow, a little jitter)
			float first = mixf(random_range(random, 0.0f, 2.0f * PI_F), (float)bundle_index * 2.39996f + random_range(random, -0.15f, 0.15f), style->order);
			float around = style->pairs_together ? (k == 0 ? first : bundle_around + mixf(random_range(random, 0.25f, 0.55f), 0.4f, style->order))
				: first + (float)k * 2.0f * PI_F / (float)style->per_bundle;

			if (k == 0)
			{
				bundle_around = around;
			}
			if (style->alternate && ((sinf(around) >= 0.0f) != (bundle_index % 2 == 0)))
			{
				// (mirrored to the side it is due on)
				around = -around;
			}
			if (style->flatten > 0.0f)
			{
				// (pushed out to the sides: fewer towards us and away)
				around = atan2f(sinf(around), cosf(around) * (1.0f - style->flatten));
			}
			float side = sinf(around);
			float tuft = clampf((t - style->bare) / fmaxf(1.0f - style->bare, 0.01f), 0.0f, 1.0f);
			float spread = mixf(random_range(random, style->angle_low, style->angle_high), 0.5f * (style->angle_low + style->angle_high)
				+ random_range(random, -0.05f, 0.05f), style->order) * (0.55f + 0.45f * fabsf(side))
				* mixf(1.0f, style->spread_taper > 0.0f ? style->spread_taper : 1.0f, tuft);

			needle->x = x + random_range(random, -0.004f, 0.004f);
			needle->y = y;
			needle->angle = heading + (side >= 0.0f ? spread : -spread);
			// (one pointing at us or away is seen shorter)
			needle->length = mixf(random_range(random, style->length_low, style->length_high), 0.5f * (style->length_low + style->length_high)
				* random_range(random, 0.94f, 1.06f), style->order) * scale * (style->tip_shorter > 0.0f ? 0.92f : mixf(0.8f, 1.05f, t))
				* (1.0f - 0.55f * fabsf(cosf(around)) * sinf(fminf(spread / (0.55f + 0.45f * fabsf(side)), 1.5f)));
			needle->curl = (side >= 0.0f ? -1.0f : 1.0f) * style->curl * mixf(random_range(random, 0.5f, 1.5f), random_range(random, 0.85f, 1.15f), style->order)
				+ random_range(random, -0.5f, 0.5f) * style->unevenness;
			if (style->tip_shorter > 0.0f)
			{
				// (shorter towards the tip: the youngest)
				float near_tip = clampf((t - 0.55f) / 0.45f, 0.0f, 1.0f);

				needle->length *= 1.0f - style->tip_shorter * near_tip * near_tip;
			}
			if (style->curl_outward > 0.0f)
			{
				// (out along the shoot, turning in towards its tip, round the bud)
				float inward = clampf((t - 0.72f) / 0.2f, 0.0f, 1.0f);

				needle->curl *= mixf(-style->curl_outward, 1.6f, inward);
			}
			needle->radius = style->radius * scale * random_range(random, 0.85f, 1.15f) * (1.0f + random_range(random, -0.35f, 0.25f) * style->unevenness);
			needle->length *= 1.0f + random_range(random, -0.3f, 0.15f) * style->unevenness;
			needle->dry = random_float(random) < style->dry_share ? random_range(random, 0.72f, 0.92f) : 1.0f;
			if (random_float(random) < style->broken_share)
			{
				needle->length *= random_range(random, 0.45f, 0.7f);
				needle->dry = 0.8f;
			}
			needle->gloss = random_range(random, 0.2f, 1.2f);
			needle->sheath = k == 0;
			needle->depth = cosf(around);
			needle->hue = random_float(random);
			if (style->new_growth > 0.0f)
			{
				// (this year's growth at the tip: yellower, lighter)
				float young = clampf((t - 0.72f) / 0.22f, 0.0f, 1.0f);

				needle->hue = fminf(needle->hue + young * young * style->new_growth, 2.2f);
			}
			needle->brightness = 1.0f + random_range(random, -style->brightness_spread, style->brightness_spread);
		}
		t += 1.0f / fmaxf(density * length, 1.0f);
		bundle_index++;
	}
	// The brush round the bud: needles from the last stretch, pointing on
	for (int i = 0; i < (int)(style->brush * 20.0f) && count < NEEDLES_MAX; i++)
	{
		needle_t *needle = &needles[count++];
		float along = random_range(random, 0.9f, 1.0f);
		float x;
		float y;
		float heading;
		float around = random_range(random, 0.0f, 2.0f * PI_F);

		shoot_point(shoot, along, &x, &y, &heading);
		needle->x = x;
		needle->y = y;
		needle->angle = heading + random_range(random, -0.55f, 0.55f) * fabsf(sinf(around));
		needle->length = random_range(random, style->length_low, style->length_high) * scale * 0.9f * (1.0f - style->tip_shorter);
		needle->curl = random_range(random, -style->curl, style->curl);
		needle->radius = style->radius * scale * (1.0f + random_range(random, -0.3f, 0.2f) * style->unevenness);
		needle->dry = 1.0f;
		needle->gloss = random_range(random, 0.2f, 1.2f);
		needle->sheath = false;
		needle->depth = cosf(around);
		needle->hue = random_float(random);
		needle->brightness = 1.0f + random_range(random, -style->brightness_spread, style->brightness_spread);
	}
	return count;
}

static void draw_needles(canvas_t *canvas, needle_t *needles, int count, const needle_style_t *style, bool front)
{
	for (int i = 0; i < count; i++)
	{
		const needle_t *needle = &needles[i];
		float end_x;
		float end_y;
		float control_x;
		float control_y;
		float middle_angle = needle->angle + needle->curl * 0.5f;
		float end_angle = needle->angle + needle->curl;
		paint_t paint;
		float darken;

		if ((needle->depth >= style->front_from) != front)
		{
			continue;
		}
		// (a curve leaving its foot heading at its angle, reaching its tip
		// heading at its angle and curl: the control on the first heading)
		control_x = needle->x + sinf(needle->angle) * needle->length * 0.5f;
		control_y = needle->y - cosf(needle->angle) * needle->length * 0.5f;
		end_x = control_x + sinf(end_angle) * needle->length * 0.5f;
		end_y = control_y - cosf(end_angle) * needle->length * 0.5f;
		(void)middle_angle;
		paint = style->greens[0];
		for (int k = 0; k < 3; k++)
		{
			paint.dark[k] = mixf(style->greens[0].dark[k], style->greens[1].dark[k], needle->hue);
			paint.light[k] = mixf(style->greens[0].light[k], style->greens[1].light[k], needle->hue);
		}
		// (behind the shoot: in its shade)
		darken = (1.0f - style->behind_dark * clampf(-needle->depth, 0.0f, 1.0f)) * needle->brightness;
		for (int k = 0; k < 3; k++)
		{
			paint.dark[k] *= darken;
			paint.light[k] *= darken;
			paint.tip[k] *= darken;
		}
		paint.rim = style->rim;
		paint.gloss = style->gloss * needle->gloss;
		if (needle->dry < 1.0f)
		{
			// (a dried tip: brown, from where it dried)
			paint.tip[0] = 0.42f * darken;
			paint.tip[1] = 0.31f * darken;
			paint.tip[2] = 0.18f * darken;
			paint.tip_from = needle->dry;
		}
		if (style->foot_pale[1] > 0.0f)
		{
			for (int k = 0; k < 3; k++)
			{
				paint.foot[k] = style->foot_pale[k] * darken;
			}
			paint.foot_to = 0.12f;
		}
		if (style->shadow > 0.0f)
		{
			// (its shadow on what is behind it: down and to the right of
			// it, away from the light, wide and soft)
			paint_t shade = { .shadow = style->shadow, .tip_from = 1.0f };
			float offset = needle->radius * 2.4f;

			draw_curve(canvas, needle->x + offset, needle->y + offset, control_x + offset, control_y + offset, end_x + offset, end_y + offset,
				needle->radius * 3.2f, needle->radius * 1.2f, &shade);
		}
		if (style->shape != NULL)
		{
			draw_needle_shape(canvas, style->shape, needle->x, needle->y, control_x, control_y, end_x, end_y, needle->radius, darken,
				(needle->hue - 0.5f) * 1.2f, needle->dry, (uint32_t)i * 2654435761u);
		}
		else
		{
			draw_curve(canvas, needle->x, needle->y, control_x, control_y, end_x, end_y, needle->radius,
				needle->radius * (style->tip_radius > 0.0f ? style->tip_radius : 0.15f), &paint);
		}
		if (needle->sheath && style->sheath.tip_from > 0.0f)
		{
			// (the pair's sheath: a short brown grey sleeve at their foot)
			draw_segment(canvas, needle->x, needle->y, needle->radius * 1.05f, needle->x + sinf(needle->angle) * needle->radius * 2.2f,
				needle->y - cosf(needle->angle) * needle->radius * 2.2f, needle->radius * 0.8f, 0.0f, 1.0f, &style->sheath);
		}
	}
}

// --- The kinds -------------------------------------------------------------------------


static void draw_twig(canvas_t *canvas, random_t *random, const needle_style_t *style, const paint_t *bark, const paint_t *bud,
	const shoot_t *shoots, int shoot_count)
{
	needle_t *needles = malloc(sizeof(needle_t) * NEEDLES_MAX);
	int count = 0;

	if (needles == NULL)
	{
		return;
	}
	// The drawing shrunk round the first shoot's foot until all of it (its
	// needles' reach round each shoot too) is inside the picture
	{
		float reach = style->length_high * 1.1f;
		float half = 0.0f;
		float top = shoots[0].fy;

		for (int i = 0; i < shoot_count; i++)
		{
			for (int p = 0; p <= 16; p++)
			{
				float x;
				float y;
				float heading;

				shoot_point(&shoots[i], (float)p / 16.0f, &x, &y, &heading);
				half = fmaxf(half, fabsf(x - shoots[0].fx) + reach);
				top = fminf(top, y - reach);
			}
		}
		canvas->foot_x = shoots[0].fx;
		canvas->foot_y = shoots[0].fy;
		canvas->fit = fminf(1.0f, fminf(0.48f / fmaxf(half, 0.01f), (shoots[0].fy - 0.01f) / fmaxf(shoots[0].fy - top, 0.01f)));
	}
	for (int i = 0; i < shoot_count; i++)
	{
		if (shoots[i].bare)
		{
			continue;
		}
		count = add_shoot_needles(needles, count, random, style, &shoots[i]);
	}
	qsort(needles, (size_t)count, sizeof(needle_t), compare_needles);
	// Behind the shoots, the shoots, in front of them
	draw_needles(canvas, needles, count, style, false);
	for (int i = 0; i < shoot_count; i++)
	{
		const shoot_t *shoot = &shoots[i];
		const int pieces = 24;
		float last_x = shoot->fx;
		float last_y = shoot->fy;
		float heading;

		for (int p = 1; p <= pieces; p++)
		{
			float t = (float)p / (float)pieces;
			float t0 = (float)(p - 1) / (float)pieces;
			float x;
			float y;

			shoot_point(shoot, t, &x, &y, &heading);
			float taper = shoot->taper > 0.0f ? shoot->taper : 0.45f;

			draw_segment(canvas, last_x, last_y, shoot->radius * mixf(1.0f, taper, t0), x, y, shoot->radius * mixf(1.0f, taper, t), t0, t,
				shoot->bark != NULL ? shoot->bark : bark);
			last_x = x;
			last_y = y;
		}
		// Its knobs (where needles fell), if its bark has them: on its rim
		// standing out of its outline, on its face as little rounds; each
		// darker towards its foot, a shadow under it
		{
			const paint_t *own = shoot->bark != NULL ? shoot->bark : bark;
			paint_t knob = *own;
			paint_t shade = { .shadow = 0.35f, .tip_from = 1.0f };
			float step = shoot->radius * 0.3f;

			knob.bumps = 0.0f;
			knob.rough = 0.2f;
			for (int k = 0; k < 3; k++)
			{
				knob.tip[k] = own->light[k] * 1.05f;
				knob.dark[k] = own->dark[k] * 0.55f;
				knob.light[k] = own->light[k] * 0.62f;
			}
			knob.tip_from = 0.0f;
			int knob_index = 0;

			for (float t = 0.04f; own->bumps > 0.0f && t < 0.96f; t += step / shoot->length * mixf(0.5f, 1.5f, hash_unit(i * 13, knob_index)))
			{
				float x;
				float y;
				float knob_heading;
				float radius = shoot->radius * mixf(1.0f, shoot->taper > 0.0f ? shoot->taper : 0.45f, t);
				// (in a spiral round it, as the needles were: by the golden
				// angle; those round its back unseen)
				float around = (float)knob_index * 2.39996f + (hash_unit(knob_index, i * 5) - 0.5f) * 1.3f;
				float where = sinf(around);

				knob_index++;
				if (cosf(around) < -0.25f)
				{
					continue;
				}
				float side = where >= 0.0f ? 1.0f : -1.0f;
				float out = side * 1.0f;
				float size = radius * mixf(0.18f, 0.3f, hash_unit(i, (int)(t * 613.0f)));
				float foot_x;
				float foot_y;
				float tip_x;
				float tip_y;


				shoot_point(shoot, t, &x, &y, &knob_heading);
				// (across its face: anywhere from one rim to the other; on the
				// rim it points out, on the face along the shoot, seen end on)
				foot_x = x + cosf(knob_heading) * where * radius * 0.85f;
				foot_y = y + sinf(knob_heading) * where * radius * 0.85f;
				if (fabsf(where) > 0.75f)
				{
					tip_x = foot_x + sinf(knob_heading + out) * size * 1.4f;
					tip_y = foot_y - cosf(knob_heading + out) * size * 1.4f;
				}
				else
				{
					tip_x = foot_x + sinf(knob_heading) * size * 0.9f;
					tip_y = foot_y - cosf(knob_heading) * size * 0.9f;
				}
				draw_segment(canvas, foot_x + size * 0.6f, foot_y + size * 0.6f, size * 1.3f, tip_x + size * 0.6f, tip_y + size * 0.6f, size,
					0.0f, 1.0f, &shade);
				// (lumpy: two or three pieces of it, each a little off and
				// its own size)
				for (int piece = 0; piece < 3; piece++)
				{
					float jitter_x = (hash_unit(i * 31 + piece, (int)(t * 1777.0f)) - 0.5f) * size * 1.1f;
					float jitter_y = (hash_unit(i * 17 + piece, (int)(t * 2333.0f)) - 0.5f) * size * 1.1f;
					float piece_size = size * mixf(0.5f, 1.0f, hash_unit(piece * 7 + i, (int)(t * 911.0f)));

					if (piece == 2 && hash_unit(i, (int)(t * 1291.0f)) < 0.5f)
					{
						break;
					}
					draw_segment(canvas, foot_x + jitter_x, foot_y + jitter_y, piece_size, tip_x + jitter_x * 0.6f, tip_y + jitter_y * 0.6f,
						piece_size * mixf(0.4f, 0.8f, hash_unit(piece, (int)(t * 733.0f) + i)), 0.0f, 1.0f, &knob);
				}
			}
			// Small cracks in it: thin dark lines along it, here and there
			for (int crack = 0; own->bumps > 0.0f && crack < (int)(shoot->length / shoot->radius * 1.2f); crack++)
			{
				paint_t line = { .shadow = 0.55f, .tip_from = 1.0f };
				float t = hash_unit(i * 41 + 7, crack);
				float where = (hash_unit(crack, i * 3 + 11) * 2.0f - 1.0f) * 0.8f;
				float long_ = shoot->radius * mixf(1.5f, 4.0f, hash_unit(crack * 3, i));
				float x;
				float y;
				float heading;
				float radius;
				float tilt = (hash_unit(crack, i * 9) - 0.5f) * 0.5f;

				shoot_point(shoot, t, &x, &y, &heading);
				radius = shoot->radius * mixf(1.0f, shoot->taper > 0.0f ? shoot->taper : 0.45f, t);
				x += cosf(heading) * where * radius;
				y += sinf(heading) * where * radius;
				draw_segment(canvas, x, y, radius * 0.07f, x + sinf(heading + tilt) * long_, y - cosf(heading + tilt) * long_, radius * 0.04f, 0.0f, 1.0f,
					&line);
			}
		}

	}
	draw_needles(canvas, needles, count, style, true);
	// The buds at the shoots' tips, in the brushes' middles over them
	for (int i = 0; i < shoot_count && bud != NULL; i++)
	{
		float x;
		float y;
		float heading;

		if (shoots[i].bare)
		{
			continue;
		}
		// (as big as a shoot's, whatever its stem)
		float size = fminf(shoots[i].radius, 0.012f) * 1.3f;

		shoot_point(&shoots[i], 0.97f, &x, &y, &heading);
		draw_segment(canvas, x, y, size * 1.3f, x + sinf(heading) * size * 5.5f, y - cosf(heading) * size * 5.5f, size * 0.4f, 0.0f, 1.0f, bud);
	}
	free(needles);
}

// A spruce's (fir's) spray: a stem up the middle, a few shoots out of it
// alternately both ways, the lower longer, all of them clothed to their
// tips in short stiff sharp needles, one by one in a spiral round the
// shoot, pointing forward (a bottle brush seen side on); dark green, this
// year's growth at the tips yellower; the orange brown shoot and its pegs
// showing between them; a bare woody stub at the foot
static void draw_spruce(canvas_t *canvas, random_t *random)
{
	static needle_shape_t needle;
	needle_style_t style = {
		.length_low = 0.13f, .length_high = 0.155f, .radius = 0.0054f,
		.angle_low = 0.95f, .angle_high = 1.15f, .curl = 0.3f,
		.per_bundle = 1, .bundles_per_unit = 157.5f, .crowding = 0.65f, .bare = 0.0f, .brush = 0.15f,
		.greens = {
			{ .dark = { 0.08f, 0.17f, 0.06f }, .light = { 0.30f, 0.48f, 0.18f }, .tip = { 0.38f, 0.52f, 0.18f }, .tip_from = 1.0f },
			{ .dark = { 0.15f, 0.22f, 0.05f }, .light = { 0.48f, 0.58f, 0.20f }, .tip = { 0.52f, 0.60f, 0.20f }, .tip_from = 1.0f } },
		.behind_dark = 0.45f, .spread_taper = 0.7f, .brightness_spread = 0.32f,
		.pairs_together = false, .rim = 0.2f, .gloss = 0.0f, .shadow = 0.0f, .tip_radius = 0.3f,
		.unevenness = 0.2f, .dry_share = 0.01f, .broken_share = 0.01f, .order = 1.0f, .new_growth = 0.8f, .flatten = 0.5f, .front_from = 0.0f, .curl_outward = 0.7f, .tip_shorter = 0.6f, .alternate = true,
	};
	// (four sided, so a light ridge along its middle, sharp, a little
	// narrower at its foot; dark green, yellowish at its tip)
	needle = (needle_shape_t){
		.foot_narrow = 0.35f, .tip_round = 0.55f, .tip_length = 0.2f, .flat = 0.0f,
		.foot = { 0.40f, 0.48f, 0.20f }, .middle = { 0.23f, 0.42f, 0.16f }, .tip = { 0.62f, 0.64f, 0.18f },
		.foot_to = 0.1f, .tip_from = 0.9f,
		.stripes = 0.55f, .stripe_color = { 0.62f, 0.78f, 0.39f },
		.streaks = 1.2f, .gloss = 0.0f, .shade = 0.0f,
		.two_tone = 0.55f, .light_side = { 0.53f, 0.68f, 0.26f }, .two_tone_fixed = true, .hue_spread = 1.5f, .round_shade = 0.55f, .foot_shade = 0.55f, .flecks = 1.0f, .fleck_color = { 0.68f, 0.74f, 0.46f },
	};
	style.shape = &needle;
	// (the shoots orange brown with pegs where the needles stand; the stub
	// greyer, older)
	paint_t bark = { .dark = { 0.26f, 0.12f, 0.05f }, .light = { 0.70f, 0.42f, 0.20f }, .tip = { 0.55f, 0.36f, 0.18f }, .tip_from = 0.6f,
		.rough = 0.35f, .bumps = 1.0f };
	paint_t stub_bark = { .dark = { 0.24f, 0.17f, 0.11f }, .light = { 0.66f, 0.52f, 0.38f }, .tip = { 0.55f, 0.38f, 0.22f }, .tip_from = 0.7f,
		.rough = 0.8f, .bumps = 0.6f };
	paint_t bud = { .dark = { 0.25f, 0.15f, 0.07f }, .light = { 0.62f, 0.44f, 0.24f }, .tip = { 0.60f, 0.46f, 0.28f }, .tip_from = 0.7f,
		.rough = 0.8f };
	shoot_t shoots[8];
	int count = 0;
	int sides = 4 + (random_float(random) < 0.3f ? 1 : 0);
	float first_side = random_float(random) < 0.5f ? 1.0f : -1.0f;
	float stem_length = canvas->tall * 0.64f;
	float stub = 0.07f;
	float x;
	float y;
	float heading;

	// The stub at the foot, then the stem on from it
	shoots[count++] = (shoot_t){ .fx = 0.5f, .fy = canvas->tall - 0.02f, .angle = random_range(random, -0.06f, 0.06f), .bend = 0.0f,
		.length = stem_length * stub, .radius = 0.02f, .scale = 1.0f, .taper = 0.85f, .bare = true, .crook = 0.04f,
		.phase = random_range(random, 0.0f, 6.0f), .bark = &stub_bark };
	shoot_point(&shoots[0], 1.0f, &x, &y, &heading);
	shoots[count++] = (shoot_t){ .fx = x, .fy = y, .angle = heading, .bend = random_range(random, -0.15f, 0.15f),
		.length = stem_length * (1.0f - stub), .radius = 0.017f, .scale = 0.78f, .taper = 0.4f, .needles_from = 0.01f, .crook = 0.07f,
		.phase = random_range(random, 0.0f, 6.0f) };
	// The shoots, alternately, the lower longer, out and a little up
	for (int i = 0; i < sides && count < 8; i++)
	{
		// (the lowest one small, right at the foot; the rest spread above it)
		float along = i == 0 ? random_range(random, 0.01f, 0.04f)
			: 0.2f + 0.62f * ((float)(i - 1) + random_range(random, 0.0f, 0.35f)) / (float)(sides - 1);
		float side = (i % 2 == 0) ? first_side : -first_side;
		float length = random_range(random, 0.4f, 0.46f) * (1.0f - 0.45f * along) * stem_length * (i == 0 ? random_range(random, 0.42f, 0.52f) : 1.0f);

		shoot_point(&shoots[1], along, &x, &y, &heading);
		shoots[count++] = (shoot_t){ .fx = x, .fy = y, .angle = heading + side * random_range(random, 0.46f, 0.54f),
			.bend = side * random_range(random, 0.08f, 0.16f), .length = length, .radius = 0.012f, .scale = 1.08f, .taper = 0.5f,
			.needles_from = 0.02f, .crook = 0.16f, .phase = random_range(random, 0.0f, 6.0f) };
	}
	draw_twig(canvas, random, &style, &bark, NULL, shoots, count);
	(void)bud;
}

// A shoot's stem, its bark
static void draw_shoot_bark(canvas_t *canvas, const shoot_t *shoot, const paint_t *bark)
{
	const int pieces = 24;
	float last_x = shoot->fx;
	float last_y = shoot->fy;
	float heading;

	for (int p = 1; p <= pieces; p++)
	{
		float t = (float)p / (float)pieces;
		float t0 = (float)(p - 1) / (float)pieces;
		float x;
		float y;

		shoot_point(shoot, t, &x, &y, &heading);
		draw_segment(canvas, last_x, last_y, shoot->radius * mixf(1.0f, shoot->taper, t0), x, y, shoot->radius * mixf(1.0f, shoot->taper, t), t0, t, bark);
		last_x = x;
		last_y = y;
	}
}

// One needle of a Norway spruce's twig, where it stands and points
typedef struct
{
	float x;
	float y;
	float out_x;                   // from its foot to its tip
	float out_y;
	float bow;                     // sideways, of its length
	float half_width;
	float depth;                   // towards the eye (-1 .. 1): drawn from the farthest
	float brightness;
	float young;                   // this year's: 0 .. 1, yellower, lighter
	uint32_t grain;
} spruce_needle_t;

static int compare_spruce_needles(const void *first, const void *second)
{
	const spruce_needle_t *a = first;
	const spruce_needle_t *b = second;

	return (a->depth > b->depth) - (a->depth < b->depth);
}

// A shoot's needles: all round it in a spiral, each leaning forward, less
// and less towards its tip, where they close into a brush over it; seen
// from in front those at its sides are the longest, those towards the eye
// short, over it. lift: how near the eye the whole shoot is
static int spruce_shoot_needles(random_t *random, const shoot_t *shoot, float needle_length, float per_unit, float lift, spruce_needle_t *needles, int room)
{
	int wanted = (int)(shoot->length * per_unit);
	int count = 0;
	float turn = random_range(random, 0.0f, 2.0f * PI_F);

	for (int i = 0; i < wanted && count < room; i++)
	{
		float t = shoot->needles_from + (1.0f - shoot->needles_from) * ((float)i + 0.5f) / (float)wanted;
		float around = turn + (float)i * 2.39996f + random_range(random, -0.25f, 0.25f);
		float sideways = sinf(around);
		float toward = cosf(around);
		float to_tip = smooth_step(0.72f, 1.0f, t);
		// (standing out from the shoot, near its foot the most)
		float lean = mixf(mixf(1.0f, 0.82f, smooth_step(0.0f, 0.3f, t)), 0.3f, to_tip) + random_range(random, -0.07f, 0.07f);
		float length = needle_length * shoot->scale * random_range(random, 0.9f, 1.08f) * mixf(1.0f, 0.82f, to_tip) * mixf(0.8f, 1.0f, smooth_step(0.0f, 0.12f, t));
		float along = cosf(lean) * length;
		float across = sinf(lean) * length * (sideways >= 0.0f ? 1.0f : -1.0f) * powf(fabsf(sideways), 0.6f);
		float heading;
		spruce_needle_t *needle = &needles[count];

		// (the ones straight at the eye, or straight away: few are kept,
		// the shoot shows between them)
		if (fabsf(sideways) < 0.42f && t < 0.9f && random_float(random) < 0.55f)
		{
			continue;
		}
		shoot_point(shoot, t, &needle->x, &needle->y, &heading);
		needle->x += cosf(heading) * shoot->radius * 0.6f * sideways;
		needle->y += sinf(heading) * shoot->radius * 0.6f * sideways;
		needle->out_x = sinf(heading) * along + cosf(heading) * across;
		needle->out_y = -cosf(heading) * along + sinf(heading) * across;
		needle->bow = (sideways >= 0.0f ? -1.0f : 1.0f) * random_range(random, 0.02f, 0.09f);
		needle->half_width = shoot->scale * random_range(random, 0.0070f, 0.0083f);
		needle->depth = toward + 0.25f * t;
		needle->brightness = random_range(random, 0.9f, 1.1f) * mixf(0.66f, 1.0f, smooth_step(-0.9f, 0.15f, toward)) * lift;
		needle->young = clampf(smooth_step(0.8f, 1.0f, t) * 0.9f + random_range(random, -0.1f, 0.12f), 0.0f, 1.0f);
		needle->grain = random_next(random);
		count++;
	}
	return count;
}

static void draw_spruce_needles(canvas_t *canvas, spruce_needle_t *needles, int count, bool front)
{
	// (dark sides and foot, a light ridge, its tip yellow green: what tells
	// one from the next, and the twig's outline from afar)
	const needle_shape_t old_one = {
		.foot_narrow = 0.4f, .tip_round = 0.5f, .tip_length = 0.2f, .flat = 0.0f,
		.foot = { 0.17f, 0.26f, 0.09f }, .middle = { 0.28f, 0.42f, 0.15f }, .tip = { 0.76f, 0.82f, 0.40f },
		.foot_to = 0.25f, .tip_from = 0.8f,
		.stripes = 0.16f, .stripe_color = { 0.50f, 0.64f, 0.42f },
		.streaks = 0.7f, .shade = 0.12f,
		.two_tone = 0.45f, .light_side = { 0.45f, 0.61f, 0.25f }, .two_tone_fixed = true, .hue_spread = -0.45f, .round_shade = 0.62f, .foot_shade = 0.4f,
		.flecks = 0.35f, .fleck_color = { 0.60f, 0.72f, 0.46f },
	};
	const float young_middle[3] = { 0.42f, 0.55f, 0.17f };
	const float young_light[3] = { 0.56f, 0.69f, 0.26f };

	for (int i = 0; i < count; i++)
	{
		const spruce_needle_t *needle = &needles[i];
		needle_shape_t shape = old_one;
		float length = sqrtf(needle->out_x * needle->out_x + needle->out_y * needle->out_y);

		if ((needle->depth >= 0.0f) != front)
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			shape.middle[k] = mixf(shape.middle[k], young_middle[k], needle->young);
			shape.foot[k] = mixf(shape.foot[k], young_middle[k] * 0.8f, needle->young);
			shape.light_side[k] = mixf(shape.light_side[k], young_light[k], needle->young);
		}
		// (what is close under it shaded a little)
		{
			paint_t shade = { .shadow = 0.4f, .tip_from = 1.0f };
			float off = needle->half_width * 0.7f;

			draw_segment(canvas, needle->x + off, needle->y + off, needle->half_width * 1.1f, needle->x + needle->out_x * 0.85f + off,
				needle->y + needle->out_y * 0.85f + off, needle->half_width * 0.7f, 0.0f, 1.0f, &shade);
		}
		draw_needle_shape(canvas, &shape, needle->x, needle->y,
			needle->x + needle->out_x * 0.5f - needle->out_y * needle->bow, needle->y + needle->out_y * 0.5f + needle->out_x * needle->bow,
			needle->x + needle->out_x, needle->y + needle->out_y, needle->half_width * (length < 0.06f ? 1.1f : 1.0f), needle->brightness,
			(float)(needle->grain % 1000u) / 500.0f - 1.0f, 1.0f, needle->grain);
	}
}

// A Norway spruce's twig (Picea abies; after three pictures): its stem
// clothed to its top, which stands well over the rest; three to five short
// shoots out of it, alternate, close by it, the lower the longer; stiff
// sharp needles all round every one of them, leaning forward, dark, with
// light tips; the newest at the tops yellow green; brown stems showing
// between them; a bare rough stub at its foot. Lighter than they are, few
// and thick needles: its outline told from afar
static void draw_norway_spruce(canvas_t *canvas, random_t *random)
{
	enum { MOST_NEEDLES = 700, MOST_SHOOTS = 7 };
	spruce_needle_t *needles = malloc(sizeof(*needles) * MOST_NEEDLES);
	paint_t bark = { .dark = { 0.27f, 0.15f, 0.06f }, .light = { 0.72f, 0.47f, 0.24f }, .tip = { 0.60f, 0.42f, 0.20f }, .tip_from = 0.7f,
		.rough = 0.8f };
	paint_t stub_bark = { .dark = { 0.24f, 0.16f, 0.10f }, .light = { 0.68f, 0.53f, 0.38f }, .tip = { 0.60f, 0.42f, 0.25f }, .tip_from = 0.7f,
		.rough = 1.0f, .bumps = 0.5f };
	paint_t cut = { .dark = { 0.62f, 0.50f, 0.34f }, .light = { 0.80f, 0.68f, 0.50f }, .tip_from = 1.0f, .rough = 0.3f };
	shoot_t shoots[MOST_SHOOTS];
	shoot_t stub;
	int count = 1;
	int sides = 4 + (random_float(random) < 0.35f ? 1 : 0);
	float first_side = random_float(random) < 0.5f ? 1.0f : -1.0f;
	float length = canvas->tall * 0.72f;
	float x;
	float y;
	float heading;

	if (needles == NULL)
	{
		return;
	}
	stub = (shoot_t){ .fx = 0.5f, .fy = canvas->tall - 0.03f, .angle = random_range(random, -0.12f, 0.12f), .length = length * 0.085f, .radius = 0.023f,
		.taper = 0.88f, .scale = 1.0f, .bare = true, .crook = 0.05f, .phase = random_range(random, 0.0f, 6.0f), .bark = &stub_bark };
	shoot_point(&stub, 1.0f, &x, &y, &heading);
	shoots[0] = (shoot_t){ .fx = x, .fy = y, .angle = heading, .bend = random_range(random, -0.14f, 0.14f) - heading, .length = length * 0.915f, .radius = 0.019f,
		.taper = 0.4f, .scale = 1.0f, .crook = 0.07f, .phase = random_range(random, 0.0f, 6.0f) };
	for (int i = 0; i < sides; i++)
	{
		float along = 0.05f + 0.56f * ((float)i + random_range(random, -0.12f, 0.12f)) / (float)(sides - 1);
		float side = i % 2 == 0 ? first_side : -first_side;

		along = fmaxf(along, 0.03f);
		shoot_point(&shoots[0], along, &x, &y, &heading);
		shoots[count++] = (shoot_t){ .fx = x, .fy = y, .angle = heading + side * random_range(random, 0.68f, 0.82f),
			.bend = -side * random_range(random, 0.0f, 0.14f),
			.length = length * random_range(random, 0.235f, 0.275f) * (i == 0 ? 0.85f : 1.0f - 0.25f * along), .radius = 0.0125f, .taper = 0.45f, .scale = 0.88f,
			.crook = 0.1f, .phase = random_range(random, 0.0f, 6.0f) };
	}
	draw_shoot_bark(canvas, &stub, &stub_bark);
	draw_segment(canvas, stub.fx - stub.radius * 0.3f, stub.fy + stub.radius * 0.35f, stub.radius * 0.35f, stub.fx + stub.radius * 0.3f, stub.fy + stub.radius * 0.35f, stub.radius * 0.35f, 0.0f, 1.0f, &cut);
	// The stem first, then the shoots over it, the lowest last; each: the
	// needles behind it, its bark, those before it
	for (int i = 0; i < count; i++)
	{
		int made = spruce_shoot_needles(random, &shoots[i], 0.195f, i == 0 ? 180.0f : 205.0f, i == 0 ? 0.95f : 1.05f, needles, MOST_NEEDLES);

		qsort(needles, (size_t)made, sizeof(*needles), compare_spruce_needles);
		draw_spruce_needles(canvas, needles, made, false);
		draw_shoot_bark(canvas, &shoots[i], &bark);
		draw_spruce_needles(canvas, needles, made, true);
	}
	free(needles);
}

// A shoot of a spruce's bough: its needles behind it, its bark, those
// before it. size: the needles', of the twig's own (draw_norway_spruce)
static void draw_bough_shoot(canvas_t *canvas, random_t *random, shoot_t *shoot, float size, float lift, const paint_t *bark, spruce_needle_t *needles, int room)
{
	int made;

	shoot->scale = size;
	made = spruce_shoot_needles(random, shoot, 0.195f, 72.0f / size, lift, needles, room);
	// (thicker than they are, for their length: thin, the bough comes apart
	// into nothing a few meters off)
	for (int i = 0; i < made; i++)
	{
		needles[i].half_width *= 1.45f;
	}
	qsort(needles, (size_t)made, sizeof(*needles), compare_spruce_needles);
	draw_spruce_needles(canvas, needles, made, false);
	draw_shoot_bark(canvas, shoot, bark);
	draw_spruce_needles(canvas, needles, made, true);
}

// A spray of a Norway spruce's bough, not half a meter of it: a stem and
// shoots out of it both ways, each a brush of needles, and between them gaps
// as wide as they are. Those are what is left of it from afar: the gaps
// between needles close in the picture's smaller levels, and a spray with no
// others becomes one big leaf with a toothed edge. A big spruce's crown is
// made of these; the twig (norway_spruce) is a hand long
static void draw_spruce_bough(canvas_t *canvas, random_t *random)
{
	enum { MOST_NEEDLES = 900, SHOOTS = 13 };
	const float size = 0.36f;
	spruce_needle_t *needles = malloc(sizeof(*needles) * MOST_NEEDLES);
	paint_t bark = { .dark = { 0.20f, 0.12f, 0.06f }, .light = { 0.52f, 0.36f, 0.20f }, .tip = { 0.48f, 0.36f, 0.18f }, .tip_from = 0.7f,
		.rough = 0.8f };
	float length = canvas->tall * 0.93f;
	shoot_t stem = { .fx = 0.5f, .fy = canvas->tall - 0.02f, .angle = random_range(random, -0.05f, 0.05f), .length = length, .radius = 0.013f,
		.taper = 0.3f, .crook = 0.1f, .needles_from = 0.05f, .phase = random_range(random, 0.0f, 6.0f) };

	if (needles == NULL)
	{
		return;
	}
	stem.bend = random_range(random, -0.12f, 0.12f) - stem.angle;
	// From the foot up: each shoot lies over the ones below it
	for (int i = 0; i < SHOOTS; i++)
	{
		float side = i % 2 == 0 ? 1.0f : -1.0f;
		float along = 0.07f + 0.75f * ((float)i + random_range(random, -0.25f, 0.25f)) / (float)(SHOOTS - 1);
		float reach = (0.30f + 0.36f * smooth_step(0.0f, 0.3f, along)) * (1.12f - 0.85f * along) * random_range(random, 0.75f, 1.12f);
		float x;
		float y;
		float heading;
		shoot_t shoot;

		shoot_point(&stem, along, &x, &y, &heading);
		shoot = (shoot_t){ .fx = x, .fy = y, .angle = heading + side * random_range(random, 0.72f, 0.95f), .bend = -side * random_range(random, 0.05f, 0.4f),
			.length = reach, .radius = 0.007f, .taper = 0.45f, .crook = 0.12f, .phase = random_range(random, 0.0f, 6.0f) };
		draw_bough_shoot(canvas, random, &shoot, size * random_range(random, 0.92f, 1.05f), random_range(random, 0.66f, 0.9f), &bark, needles, MOST_NEEDLES);
	}
	draw_bough_shoot(canvas, random, &stem, size * 1.05f, 0.8f, &bark, needles, MOST_NEEDLES);
	free(needles);
}

// A mountain pine's twig: a scaly stem up the middle, shoots out of it both
// ways, every shoot (the stem's top too) clothed nearly all along in stiff
// needles in pairs, pointing forward round it like a bottle brush, a brown
// bud at its tip; the reddish brown shoot showing between the needles
// A mountain pine's needles, bark and buds (its twig's, its brush's, its
// brush seen end on)
typedef struct
{
	needle_style_t style;
	needle_shape_t needle;
	paint_t bark;
	paint_t bud;
} pine_parts_t;

static void pine_parts(pine_parts_t *parts)
{
	needle_style_t style = {
		.length_low = 0.187f, .length_high = 0.253f, .radius = 0.0046f,
		.angle_low = 1.2f, .angle_high = 1.55f, .curl = 0.6f,
		.per_bundle = 2, .bundles_per_unit = 144.0f, .crowding = 1.1f, .bare = 0.08f, .brush = 0.6f,
		.greens = {
			{ .dark = { 0.16f, 0.21f, 0.12f }, .light = { 0.40f, 0.47f, 0.29f }, .tip = { 0.40f, 0.46f, 0.28f }, .tip_from = 1.0f },
			{ .dark = { 0.20f, 0.24f, 0.13f }, .light = { 0.48f, 0.52f, 0.31f }, .tip = { 0.47f, 0.51f, 0.30f }, .tip_from = 1.0f } },
		.behind_dark = 0.25f, .spread_taper = 0.65f, .brightness_spread = 0.18f,
		.pairs_together = true, .rim = 0.12f, .gloss = 0.14f, .shadow = 0.14f, .tip_radius = 0.35f,
		.unevenness = 0.15f, .dry_share = 0.03f, .broken_share = 0.02f, .order = 0.97f,
		.sheath = { .dark = { 0.18f, 0.11f, 0.07f }, .light = { 0.42f, 0.28f, 0.18f }, .tip = { 0.40f, 0.30f, 0.20f }, .tip_from = 0.5f },
		.foot_pale = { 0.46f, 0.50f, 0.31f },
	};
	// The needle: round, a little narrower at its foot, its tip rounded;
	// pale yellowish at its foot, grey green along, a touch lighter at the
	// tip, fine streaks along it, a soft gloss
	needle_shape_t needle = {
		.foot_narrow = 0.3f, .tip_round = 0.75f, .tip_length = 0.07f, .flat = 0.15f,
		.foot = { 0.65f, 0.62f, 0.36f }, .middle = { 0.47f, 0.52f, 0.29f }, .tip = { 0.52f, 0.56f, 0.31f },
		.foot_to = 0.12f, .tip_from = 0.82f,
		.stripes = 0.12f, .stripe_color = { 0.57f, 0.62f, 0.44f },
		.streaks = 0.35f, .gloss = 0.7f, .shade = 0.45f,
	};

	// (the stem and its shoots one bark: grey brown, knobbly, reddish
	// towards their tips)
	paint_t bark = { .dark = { 0.17f, 0.13f, 0.10f }, .light = { 0.48f, 0.40f, 0.32f }, .tip = { 0.38f, 0.30f, 0.22f }, .tip_from = 0.55f,
		.rough = 0.45f, .bumps = 1.0f };
	paint_t bud = { .dark = { 0.16f, 0.09f, 0.05f }, .light = { 0.46f, 0.30f, 0.19f }, .tip = { 0.50f, 0.40f, 0.30f }, .tip_from = 0.7f,
		.rough = 0.9f };
	parts->style = style;
	parts->needle = needle;
	parts->bark = bark;
	parts->bud = bud;
	parts->style.shape = &parts->needle;
}

static void draw_pine(canvas_t *canvas, random_t *random)
{
	static pine_parts_t parts;
	needle_style_t style;
	paint_t stem_bark;
	paint_t bud;

	pine_parts(&parts);
	style = parts.style;
	stem_bark = parts.bark;
	bud = parts.bud;
	shoot_t shoots[10];
	int count = 0;
	int sides = 5;
	float x;
	float y;
	float heading;
	float first_side = random_float(random) < 0.5f ? 1.0f : -1.0f;

	// The stem, its needles from a little under half way up
	shoots[count++] = (shoot_t){ .fx = 0.5f, .fy = canvas->tall - 0.02f, .angle = random_range(random, 0.08f, 0.18f) * first_side,
		.bend = -first_side * random_range(random, 0.15f, 0.3f), .length = canvas->tall * 0.86f, .radius = 0.032f, .scale = 1.0f, .taper = 0.4f,
		.needles_from = 0.55f, .crook = 0.14f, .phase = random_range(random, 0.0f, 6.0f) };
	// The shoots, alternately, the lower longer, up and out
	for (int i = 0; i < sides && count < 10; i++)
	{
		float along = 0.14f + 0.5f * ((float)i + random_range(random, 0.0f, 0.3f)) / (float)sides;
		float side = (i % 2 == 0) ? first_side : -first_side;
		float length = random_range(random, 0.42f, 0.5f) * (1.0f - 0.45f * along) * canvas->tall * 0.66f;

		shoot_point(&shoots[0], along, &x, &y, &heading);
		shoots[count++] = (shoot_t){ .fx = x, .fy = y, .angle = heading + side * random_range(random, 0.75f, 0.95f),
			.bend = -side * random_range(random, 0.1f, 0.25f), .length = length, .radius = 0.011f, .scale = 0.95f, .taper = 0.55f,
			.needles_from = 0.28f, .crook = 0.18f, .phase = random_range(random, 0.0f, 6.0f) };
	}
	draw_twig(canvas, random, &style, &stem_bark, &bud, shoots, count);
}

// A mountain pine's brush: one shoot, bare and knobbly low down, clothed
// in its needles above, its bud at the tip: the plant grower stands three
// of them round each shoot (a star) and a rosette (draw_pine_rosette) at
// its end, so it is round from every side
static void draw_pine_brush(canvas_t *canvas, random_t *random)
{
	static pine_parts_t parts;
	needle_style_t style;
	shoot_t shoot;

	pine_parts(&parts);
	style = parts.style;
	// (one shoot the picture's length: its needles long beside it)
	style.length_low = 0.36f;
	style.length_high = 0.46f;
	style.radius = 0.0072f;
	style.bundles_per_unit = 80.0f;
	style.brush = 1.6f;
	shoot = (shoot_t){ .fx = 0.5f, .fy = canvas->tall - 0.02f, .angle = random_range(random, -0.04f, 0.04f),
		.bend = random_range(random, -0.12f, 0.12f), .length = canvas->tall * 0.86f, .radius = 0.028f, .scale = 1.0f, .taper = 0.45f,
		.needles_from = 0.36f, .crook = 0.1f, .phase = random_range(random, 0.0f, 6.0f) };
	draw_twig(canvas, random, &style, &parts.bark, &parts.bud, &shoot, 1);
}

// The same brush seen end on, from its tip: its needles radiating round the
// bud, those nearer the tip in front and shorter (they point more forward),
// those further back behind and darker
static void draw_pine_rosette(canvas_t *canvas, random_t *random)
{
	static pine_parts_t parts;
	needle_t *needles = malloc(sizeof(needle_t) * NEEDLES_MAX);
	int count = 0;
	int bundles = 140;
	float center = 0.5f;

	if (needles == NULL)
	{
		return;
	}
	pine_parts(&parts);
	parts.style.radius = 0.0085f;
	parts.style.behind_dark = 0.45f;
	canvas->fit = 1.0f;
	canvas->foot_x = 0.5f;
	canvas->foot_y = 0.5f;
	for (int b = 0; b < bundles; b++)
	{
		// (along the shoot: 0 its needles' foot, 1 its tip)
		float along = (float)b / (float)bundles;
		float around = (float)b * 2.39996f + random_range(random, -0.15f, 0.15f);

		for (int k = 0; k < 2 && count < NEEDLES_MAX; k++)
		{
			needle_t *needle = &needles[count++];
			float heading_around = around + (k == 0 ? 0.0f : 0.4f);
			// (how far out it points from the shoot: less near the tip)
			float spread = random_range(random, 1.2f, 1.5f) * mixf(1.0f, 0.55f, along * along);
			float length = random_range(random, 0.36f, 0.47f) * sinf(spread);
			float start = random_range(random, 0.02f, 0.07f) * (1.0f - along * 0.5f);

			memset(needle, 0, sizeof(*needle));
			needle->x = center + sinf(heading_around) * start;
			needle->y = center - cosf(heading_around) * start;
			needle->angle = heading_around + random_range(random, -0.08f, 0.08f);
			needle->length = length;
			needle->curl = random_range(random, -0.25f, 0.25f);
			needle->radius = parts.style.radius * random_range(random, 0.9f, 1.1f);
			needle->depth = along * 2.0f - 1.0f;
			needle->hue = random_float(random);
			needle->brightness = 1.0f + random_range(random, -0.15f, 0.15f);
			needle->dry = random_float(random) < 0.03f ? 0.85f : 1.0f;
			needle->gloss = random_range(random, 0.4f, 1.0f);
			needle->sheath = false;
		}
	}
	qsort(needles, (size_t)count, sizeof(needle_t), compare_needles);
	draw_needles(canvas, needles, count, &parts.style, false);
	draw_needles(canvas, needles, count, &parts.style, true);
	// The bud in the middle, seen end on: a round of scales
	draw_segment(canvas, center, center, 0.045f, center + 0.004f, center - 0.004f, 0.04f, 0.0f, 1.0f, &parts.bud);
	free(needles);
}

// A few of a mountain pine's needles side by side, their feet together at
// the bottom, fanning a little: the plant grower stands strips of it round
// a shoot as open cones (kind brushes)
static void draw_pine_needles(canvas_t *canvas, random_t *random)
{
	static pine_parts_t parts;
	const int count = 4;

	pine_parts(&parts);
	canvas->fit = 1.0f;
	canvas->foot_x = 0.5f;
	canvas->foot_y = canvas->tall;
	for (int k = 0; k < count; k++)
	{
		float foot_x = 0.5f + ((float)k - 1.5f) * 0.075f + random_range(random, -0.02f, 0.02f);
		float lean = ((float)k - 1.5f) * 0.03f + random_range(random, -0.02f, 0.02f);
		float curl = random_range(random, -0.06f, 0.06f);
		float length = canvas->tall * random_range(random, 0.86f, 0.98f);
		float foot_y = canvas->tall - 0.02f;
		float control_x = foot_x + sinf(lean) * length * 0.5f;
		float control_y = foot_y - cosf(lean) * length * 0.5f;
		float end_x = control_x + sinf(lean + curl) * length * 0.5f;
		float end_y = control_y - cosf(lean + curl) * length * 0.5f;
		float dry = random_float(random) < 0.05f ? random_range(random, 0.75f, 0.9f) : 1.0f;

		draw_needle_shape(canvas, &parts.needle, foot_x, foot_y, control_x, control_y, end_x, end_y, 0.06f,
			1.0f + random_range(random, -0.15f, 0.15f), random_range(random, -0.5f, 0.5f), dry, random_next(random));
	}
}

static void draw_juniper(canvas_t *canvas, random_t *random)
{
	needle_style_t style = {
		.length_low = 0.085f, .length_high = 0.12f, .radius = 0.0075f,
		.angle_low = 0.7f, .angle_high = 1.2f, .curl = 0.08f,
		.per_bundle = 3, .bundles_per_unit = 26.0f, .crowding = 1.25f, .bare = 0.05f, .brush = 0.4f,
		.greens = {
			{ .dark = { 0.07f, 0.14f, 0.11f }, .light = { 0.26f, 0.40f, 0.31f }, .stripe = { 0.62f, 0.72f, 0.70f }, .stripe_width = 0.35f,
				.tip = { 0.36f, 0.46f, 0.32f }, .tip_from = 0.8f },
			{ .dark = { 0.08f, 0.16f, 0.10f }, .light = { 0.30f, 0.44f, 0.30f }, .stripe = { 0.66f, 0.76f, 0.72f }, .stripe_width = 0.3f,
				.tip = { 0.42f, 0.50f, 0.34f }, .tip_from = 0.8f } },
		.behind_dark = 0.5f,
	};
	paint_t bark = { .dark = { 0.20f, 0.12f, 0.08f }, .light = { 0.56f, 0.38f, 0.26f }, .tip = { 0.40f, 0.46f, 0.22f }, .tip_from = 0.75f };
	shoot_t shoots[12];
	int count = 0;

	// A branchy twig: the main shoot, shoots out of it both ways, a few out
	// of those
	shoots[count++] = (shoot_t){ .fx = 0.5f, .fy = canvas->tall - 0.04f, .angle = random_range(random, -0.06f, 0.06f), .bend = random_range(random, -0.2f, 0.2f),
		.length = 1.6f, .radius = 0.012f, .scale = 1.0f };
	for (int i = 0; i < 7 && count < 12; i++)
	{
		float along = 0.18f + 0.11f * (float)i + random_range(random, -0.03f, 0.03f);
		float side = (i % 2 == 0) ? 1.0f : -1.0f;
		float x;
		float y;
		float heading;
		float length = random_range(random, 0.32f, 0.5f) * (1.0f - 0.55f * along);

		shoot_point(&shoots[0], along, &x, &y, &heading);
		shoots[count++] = (shoot_t){ .fx = x, .fy = y, .angle = heading + side * random_range(random, 0.5f, 0.8f),
			.bend = -side * random_range(random, 0.1f, 0.35f), .length = length, .radius = 0.007f, .scale = 0.95f };
	}
	draw_twig(canvas, random, &style, &bark, NULL, shoots, count);
}

// --- A berry shrub's twig (cranberry, lingonberry) ------------------------------------------

// A leaf's rim traced off a photograph: its corners along its blade (0 at
// its foot, the rearmost of it, 1 at its tip) and out from its midrib (to
// its right), both of the blade's length; its side veins, from the midrib
// (at along) out to (along, out); its widest half width, of its length;
// how far along the stalk goes on into it (a heart's foot: the stalk in
// the notch between its lobes); how thick its stalk is
typedef struct
{
	const float (*corners)[2];
	int corner_count;
	const float (*veins)[3];
	int vein_count;
	float half_width;
	float stalk_into;
	float stalk_width;             // the stalk's half width, of the blade's (a wide leaf's thinner)
	const float (*branches)[4];    // finer veins, off the side ones: from (along, out) to (along, out) (NULL: none)
	int branch_count;
	const float *field;            // how far inside the rim, worked out ahead over a grid (NULL: from the corners, each time)
} leaf_outline_t;

// (that grid: along the blade and out from its midrib, past it all round)
#define LEAF_FIELD_SIZE 384
#define LEAF_FIELD_FROM -0.3f
#define LEAF_FIELD_SPAN 1.6f

// A leaf's colors: its blade, its midrib, its rolled rim, and how uneven
typedef struct
{
	float blade[3];
	float midrib[3];
	float rim[3];
	float young[3];                // a young leaf's (the shoot's tip)
	float under[3];                // its underside, paler (a leaf turned over shows it)
	float mottle;
	float pointed;                 // 0: round at the tip (lingonberry); 1: drawn to a point (blueberry)
	float veins;                   // how deep its side veins show (0: as lingonberry's, faint)
	float widest;                  // where along the blade it is widest (0: at 55%)
	float slender;                 // its width times this (0: as drawn, 1)
	float smooth;                  // its rim's evenness and its blade's flatness (0: lingonberry's; 1: even, flat)
	float matte;                   // 0: glossy (lingonberry); 1: dull, a faint grey bloom over it, no sheen
	float stalk;                   // its stalk's length, of the leaf's (0: 0.1)
	float net;                     // a fine pale net of veins between the side veins (0: none, a faint dark one)
	float teeth;                   // small teeth along each side, pointing forward (0: none; a horse chestnut's 40)
	float teeth_depth;             // how deep, of the half width (a horse chestnut's 0.05)
	const leaf_outline_t *outline; // its rim as a photograph's, not an egg (NULL: an egg)
	float pleats;                  // straight side veins close together, so many a side, the blade folded along them (0: not; with an outline)
} oval_leaf_paint_t;

// What lies under a thing about to be drawn, darkened round it (not
// light from a side: as much all round, the closeness of one thing over
// another): within reach of the outline's distance function. distance:
// how far a pixel is outside the thing (units, below 0 inside)
static void darken_under(float *pixel, float outside, float reach, float strength)
{
	float amount = strength * clampf(1.0f - outside / reach, 0.0f, 1.0f);

	amount *= amount;
	for (int k = 0; k < 3; k++)
	{
		pixel[k] *= 1.0f - amount;
	}
}

// An (English) oak's leaf, one side of it, from its foot to its tip: along
// its blade and out from its midrib, both of its length; the rim a smooth
// curve through these (oak_leaves). Egg shaped, widest past its middle; at its foot
// two small ears round the stalk; four or five round lobes a side, leaning
// forward, the bays between them going half the way in; a broad round
// lobe at its tip
static const float OAK_RIM_FIVE[][2] = {
	{ 0.030f, 0.010f }, { 0.004f, 0.030f }, { 0.012f, 0.058f }, { 0.045f, 0.056f }, { 0.080f, 0.042f },
	{ 0.125f, 0.068f }, { 0.175f, 0.112f }, { 0.218f, 0.116f }, { 0.232f, 0.092f }, { 0.244f, 0.076f },
	{ 0.285f, 0.110f }, { 0.340f, 0.178f }, { 0.392f, 0.192f }, { 0.415f, 0.160f }, { 0.418f, 0.112f },
	{ 0.450f, 0.128f }, { 0.505f, 0.218f }, { 0.560f, 0.258f }, { 0.602f, 0.232f }, { 0.606f, 0.172f }, { 0.612f, 0.136f },
	{ 0.655f, 0.168f }, { 0.710f, 0.240f }, { 0.765f, 0.256f }, { 0.795f, 0.214f }, { 0.790f, 0.158f }, { 0.806f, 0.132f },
	{ 0.850f, 0.160f }, { 0.900f, 0.164f }, { 0.922f, 0.128f }, { 0.932f, 0.098f }, { 0.966f, 0.082f }, { 0.992f, 0.040f },
};
static const float OAK_RIM_FOUR[][2] = {
	{ 0.030f, 0.010f }, { 0.002f, 0.026f }, { 0.012f, 0.050f }, { 0.050f, 0.048f }, { 0.100f, 0.040f },
	{ 0.170f, 0.070f }, { 0.235f, 0.140f }, { 0.290f, 0.150f }, { 0.312f, 0.116f }, { 0.324f, 0.088f },
	{ 0.370f, 0.124f }, { 0.430f, 0.226f }, { 0.492f, 0.262f }, { 0.532f, 0.228f }, { 0.536f, 0.164f }, { 0.548f, 0.124f },
	{ 0.595f, 0.160f }, { 0.655f, 0.258f }, { 0.722f, 0.286f }, { 0.760f, 0.244f }, { 0.752f, 0.178f }, { 0.766f, 0.144f },
	{ 0.815f, 0.176f }, { 0.872f, 0.192f }, { 0.905f, 0.152f }, { 0.914f, 0.116f }, { 0.956f, 0.098f }, { 0.990f, 0.050f },
};

// Their veins: from the midrib (at along) out into each lobe (each side)
static const float OAK_VEINS_FIVE[][3] = {
	{ 0.12f, 0.215f, 0.105f }, { 0.24f, 0.385f, 0.18f }, { 0.39f, 0.57f, 0.24f }, { 0.56f, 0.765f, 0.235f }, { 0.73f, 0.90f, 0.145f },
};
static const float OAK_VEINS_FOUR[][3] = {
	{ 0.15f, 0.285f, 0.135f }, { 0.31f, 0.50f, 0.245f }, { 0.50f, 0.725f, 0.265f }, { 0.70f, 0.875f, 0.17f },
};

#define OAK_LEAVES 2
#define OAK_STEPS 5                    // the curve's points from one of the rim's to the next
#define OAK_CORNERS (2 * 33 * OAK_STEPS + 2)

// How far inside a rim (its corners) each of a grid's points is
static void fill_leaf_field(const float (*corners)[2], int count, float *field)
{
	for (int iy = 0; iy < LEAF_FIELD_SIZE; iy++)
	{
		for (int ix = 0; ix < LEAF_FIELD_SIZE; ix++)
		{
			float x = LEAF_FIELD_FROM + LEAF_FIELD_SPAN * (float)ix / (float)(LEAF_FIELD_SIZE - 1);
			float y = -0.5f * LEAF_FIELD_SPAN + LEAF_FIELD_SPAN * (float)iy / (float)(LEAF_FIELD_SIZE - 1);
			float nearest = 1e9f;
			bool inside = false;

			for (int i = 0, j = count - 1; i < count; j = i++)
			{
				float dx = corners[i][0] - corners[j][0];
				float dy = corners[i][1] - corners[j][1];
				float share = clampf(((x - corners[j][0]) * dx + (y - corners[j][1]) * dy) / fmaxf(dx * dx + dy * dy, 1e-12f), 0.0f, 1.0f);
				float ex = x - corners[j][0] - share * dx;
				float ey = y - corners[j][1] - share * dy;

				nearest = fminf(nearest, ex * ex + ey * ey);
				if ((corners[i][1] > y) != (corners[j][1] > y) && x < dx * (y - corners[j][1]) / dy + corners[j][0])
				{
					inside = !inside;
				}
			}
			field[iy * LEAF_FIELD_SIZE + ix] = inside ? sqrtf(nearest) : -sqrtf(nearest);
		}
	}
}

// A linden's leaf (after a photograph): a heart about as wide as long, one
// of its lobes a little larger and further back than the other, round the
// stalk's end; drawn to a short narrow point, bent aside. Its rim, right
// side from the notch to the tip, then the left side back: along from the
// stalk's end to the tip (the lobes behind it below 0), out from the midrib
static const float LINDEN_RIM_RIGHT[][2] = {
	{ 0.000f, 0.004f }, { -0.070f, 0.045f }, { -0.112f, 0.124f }, { -0.107f, 0.227f }, { -0.068f, 0.318f }, { 0.016f, 0.403f }, { 0.113f, 0.455f },
	{ 0.237f, 0.482f }, { 0.367f, 0.473f }, { 0.471f, 0.436f }, { 0.578f, 0.372f }, { 0.663f, 0.288f }, { 0.741f, 0.188f }, { 0.803f, 0.116f },
	{ 0.864f, 0.069f }, { 0.927f, 0.040f }, { 1.000f, 0.012f },
};
static const float LINDEN_RIM_LEFT[][2] = {
	{ 0.000f, -0.004f }, { -0.040f, -0.095f }, { -0.047f, -0.173f }, { -0.021f, -0.250f }, { 0.050f, -0.334f }, { 0.156f, -0.401f }, { 0.261f, -0.437f },
	{ 0.405f, -0.445f }, { 0.513f, -0.410f }, { 0.599f, -0.353f }, { 0.664f, -0.274f }, { 0.724f, -0.179f }, { 0.785f, -0.085f }, { 0.848f, -0.034f },
	{ 0.929f, -0.006f }, { 1.000f, 0.008f },
};

// Its veins: out of the stalk's end into the lobes and up the midrib, those
// swinging forward; and the finer ones off them, to the rim (the same axes)
static const float LINDEN_SIDE_VEINS[][3] = {
	{ 0.000f, -0.050f, 0.260f }, { 0.000f, 0.180f, 0.450f }, { 0.200f, 0.460f, 0.415f }, { 0.360f, 0.620f, 0.305f }, { 0.520f, 0.730f, 0.180f }, { 0.660f, 0.810f, 0.090f },
	{ 0.000f, -0.010f, -0.190f }, { 0.000f, 0.290f, -0.415f }, { 0.200f, 0.500f, -0.385f }, { 0.350f, 0.630f, -0.285f }, { 0.500f, 0.720f, -0.165f }, { 0.640f, 0.790f, -0.070f },
};
static const float LINDEN_FINE_VEINS[][4] = {
	{ 0.050f, 0.125f, 0.030f, 0.385f }, { 0.095f, 0.238f, 0.110f, 0.430f }, { 0.145f, 0.360f, 0.200f, 0.465f }, { 0.290f, 0.145f, 0.340f, 0.440f }, { 0.375f, 0.280f, 0.430f, 0.430f },
	{ 0.460f, 0.118f, 0.555f, 0.360f }, { 0.080f, -0.115f, 0.040f, -0.300f }, { 0.140f, -0.200f, 0.130f, -0.370f }, { 0.205f, -0.293f, 0.220f, -0.415f },
	{ 0.300f, -0.128f, 0.380f, -0.415f }, { 0.390f, -0.244f, 0.460f, -0.405f }, { 0.450f, -0.102f, 0.565f, -0.340f }, { -0.025f, 0.130f, -0.085f, 0.200f },
};

#define LINDEN_CORNERS 640
#define LINDEN_BACK 0.114f                 // how far its lobes go behind the stalk's end (of the way from there to the tip)

// That leaf whole: smooth through its rim's points, finely toothed, its
// teeth towards the tip; along from its lobes' back (leaf_outline_t)
static const leaf_outline_t *linden_leaf(void)
{
	static float corners[LINDEN_CORNERS][2];
	static float veins[sizeof(LINDEN_SIDE_VEINS) / sizeof(LINDEN_SIDE_VEINS[0])][3];
	static float branches[sizeof(LINDEN_FINE_VEINS) / sizeof(LINDEN_FINE_VEINS[0])][4];
	static float field[LEAF_FIELD_SIZE * LEAF_FIELD_SIZE];
	static leaf_outline_t leaf;
	const float whole = 1.0f + LINDEN_BACK;
	const int vein_count = (int)(sizeof(veins) / sizeof(veins[0]));
	const int branch_count = (int)(sizeof(branches) / sizeof(branches[0]));
	int count = 0;

	if (leaf.corners != NULL)
	{
		return &leaf;
	}
	for (int side = 0; side < 2; side++)
	{
		const float (*rim)[2] = side == 0 ? LINDEN_RIM_RIGHT : LINDEN_RIM_LEFT;
		int points = (int)(side == 0 ? sizeof(LINDEN_RIM_RIGHT) / sizeof(LINDEN_RIM_RIGHT[0]) : sizeof(LINDEN_RIM_LEFT) / sizeof(LINDEN_RIM_LEFT[0]));
		const int steps = 18;
		int total = (points - 1) * steps;

		for (int n = 0; n <= total && count < LINDEN_CORNERS; n++)
		{
			int at = side == 0 ? n : total - n;
			int i = at / steps < points - 1 ? at / steps : points - 2;
			float t = (float)(at - i * steps) / (float)steps;
			const float *a = rim[i > 0 ? i - 1 : 0];
			const float *b = rim[i];
			const float *c = rim[i + 1];
			const float *d = rim[i + 2 < points ? i + 2 : points - 1];
			float point[2];
			float way[2];
			float long_way;
			// (two teeth from one of the rim's points to the next: rising
			// slowly to the tip's side, then in again; none in the notch
			// nor on the drawn point)
			float phase = (float)(at % (steps / 2)) / (float)(steps / 2);
			float tooth = 0.02f * phase * smooth_step(0.5f, 2.0f, (float)at / (float)steps) * (1.0f - smooth_step(0.8f, 0.95f, b[0]));

			for (int k = 0; k < 2; k++)
			{
				point[k] = 0.5f * (2.0f * b[k] + (c[k] - a[k]) * t + (2.0f * a[k] - 5.0f * b[k] + 4.0f * c[k] - d[k]) * t * t
					+ (3.0f * b[k] - a[k] - 3.0f * c[k] + d[k]) * t * t * t);
				way[k] = c[k] - b[k];
			}
			long_way = fmaxf(sqrtf(way[0] * way[0] + way[1] * way[1]), 1e-6f);
			// (out: square to the way, away from the midrib)
			point[0] += (side == 0 ? -way[1] : way[1]) / long_way * tooth;
			point[1] += (side == 0 ? way[0] : -way[0]) / long_way * tooth;
			corners[count][0] = (point[0] + LINDEN_BACK) / whole;
			corners[count][1] = point[1] / whole;
			count++;
		}
	}
	for (int v = 0; v < vein_count; v++)
	{
		veins[v][0] = (LINDEN_SIDE_VEINS[v][0] + LINDEN_BACK) / whole;
		veins[v][1] = (LINDEN_SIDE_VEINS[v][1] + LINDEN_BACK) / whole;
		veins[v][2] = LINDEN_SIDE_VEINS[v][2] / whole;
	}
	for (int v = 0; v < branch_count; v++)
	{
		for (int k = 0; k < 4; k++)
		{
			branches[v][k] = (LINDEN_FINE_VEINS[v][k] + (k % 2 == 0 ? LINDEN_BACK : 0.0f)) / whole;
		}
	}
	fill_leaf_field((const float (*)[2])corners, count, field);
	leaf = (leaf_outline_t){ (const float (*)[2])corners, count, (const float (*)[3])veins, vein_count, 0.435f, LINDEN_BACK / whole, 0.036f,
		(const float (*)[4])branches, branch_count, field };
	return &leaf;
}

#define HORNBEAM_VEINS 14
#define HORNBEAM_TEETH 3                   // from one side vein's end to the next: a large one at the vein, small ones between
#define HORNBEAM_CORNERS (2 * (HORNBEAM_VEINS + 2) * HORNBEAM_TEETH * 4 + 2)

// A hornbeam's leaf (after a photograph): an egg, widest a little before
// its middle, rounded at its foot, drawn out to a point; its rim doubly
// toothed, a large tooth at each side vein's end, smaller ones between
static const leaf_outline_t *hornbeam_leaf(void)
{
	static float corners[HORNBEAM_CORNERS][2];
	static float field[LEAF_FIELD_SIZE * LEAF_FIELD_SIZE];
	static leaf_outline_t leaf;
	const int teeth = (HORNBEAM_VEINS + 2) * HORNBEAM_TEETH;
	const int steps = 4;
	int count = 0;

	if (leaf.corners != NULL)
	{
		return &leaf;
	}
	for (int side = 0; side < 2; side++)
	{
		for (int n = 0; n <= teeth * steps && count < HORNBEAM_CORNERS; n++)
		{
			int at = side == 0 ? n : teeth * steps - n;
			float along = (float)at / (float)(teeth * steps);
			float in_tooth = (float)(at % steps) / (float)(steps - 1);
			bool large = (at / steps) % HORNBEAM_TEETH == HORNBEAM_TEETH - 1;
			float before = clampf(along / 0.42f, 0.0f, 1.0f);
			float past = clampf((along - 0.42f) / 0.58f, 0.0f, 1.0f);
			// (its foot round, its tip hollowed in to the point)
			float wide = along < 0.42f ? powf(sinf(before * PI_F * 0.5f), 0.72f) : cosf(past * PI_F * 0.5f) * mixf(1.0f, 0.6f, smooth_step(0.4f, 1.0f, past));
			float tooth = in_tooth * (large ? 0.02f : 0.01f) * smooth_step(0.04f, 0.16f, along) * (1.0f - 0.75f * smooth_step(0.86f, 1.0f, along));

			corners[count][0] = clampf(along + tooth * 0.9f, 0.0f, 1.0f);
			corners[count][1] = (0.243f * wide + tooth * 0.75f) * (side == 0 ? 1.0f : -1.0f);
			count++;
		}
	}
	fill_leaf_field((const float (*)[2])corners, count, field);
	leaf = (leaf_outline_t){ (const float (*)[2])corners, count, NULL, 0, 0.255f, 0.0f, 0.04f, NULL, 0, field };
	return &leaf;
}

// The two whole: both their sides, the left the right's mirrored, a little
// behind it (the lobes of an oak's leaf do not face each other)
static const leaf_outline_t *oak_leaves(void)
{
	static float corners[OAK_LEAVES][OAK_CORNERS][2];
	static float veins[OAK_LEAVES][10][3];
	static float fields[OAK_LEAVES][LEAF_FIELD_SIZE * LEAF_FIELD_SIZE];
	static leaf_outline_t leaves[OAK_LEAVES];
	static bool made = false;

	for (int n = 0; n < OAK_LEAVES && !made; n++)
	{
		const float (*rim)[2] = n == 0 ? OAK_RIM_FIVE : OAK_RIM_FOUR;
		const float (*rim_veins)[3] = n == 0 ? OAK_VEINS_FIVE : OAK_VEINS_FOUR;
		int points = (int)(n == 0 ? sizeof(OAK_RIM_FIVE) / sizeof(OAK_RIM_FIVE[0]) : sizeof(OAK_RIM_FOUR) / sizeof(OAK_RIM_FOUR[0]));
		int vein_pairs = n == 0 ? 5 : 4;
		int count = 0;

		for (int side = 0; side < 2; side++)
		{
			// (the right up from the foot, the left back down from the tip)
			for (int step = 0; step <= (points - 1) * OAK_STEPS; step++)
			{
				int at = side == 0 ? step : (points - 1) * OAK_STEPS - step;
				int i = at / OAK_STEPS < points - 1 ? at / OAK_STEPS : points - 2;
				float t = (float)(at - i * OAK_STEPS) / (float)OAK_STEPS;
				const float *a = rim[i > 0 ? i - 1 : 0];
				const float *b = rim[i];
				const float *c = rim[i + 1];
				const float *d = rim[i + 2 < points ? i + 2 : points - 1];
				float point[2];

				// (Catmull and Rom's curve)
				for (int k = 0; k < 2; k++)
				{
					point[k] = 0.5f * (2.0f * b[k] + (c[k] - a[k]) * t + (2.0f * a[k] - 5.0f * b[k] + 4.0f * c[k] - d[k]) * t * t
						+ (3.0f * b[k] - a[k] - 3.0f * c[k] + d[k]) * t * t * t);
				}
				if (side == 1)
				{
					// (its lobes further down, not at its ends)
					point[0] -= 0.045f * sinf(PI_F * clampf(point[0], 0.0f, 1.0f));
					point[1] = -point[1] * 0.95f;
				}
				corners[n][count][0] = point[0];
				corners[n][count][1] = point[1];
				count++;
			}
		}
		for (int v = 0; v < vein_pairs; v++)
		{
			for (int side = 0; side < 2; side++)
			{
				float *vein = veins[n][v * 2 + side];

				vein[0] = rim_veins[v][0] - (side == 1 ? 0.03f : 0.0f);
				vein[1] = rim_veins[v][1] - (side == 1 ? 0.045f * sinf(PI_F * rim_veins[v][1]) : 0.0f);
				vein[2] = side == 1 ? -rim_veins[v][2] * 0.95f : rim_veins[v][2];
			}
		}
		leaves[n] = (leaf_outline_t){ (const float (*)[2])corners[n], count, (const float (*)[3])veins[n], vein_pairs * 2, 0.29f, 0.0f, 0.045f, NULL, 0, fields[n] };
		fill_leaf_field((const float (*)[2])corners[n], count, fields[n]);
	}
	made = true;
	return leaves;
}

// A linden's leaf, its rim traced off a photograph: a
// heart, a little lopsided, its two lobes round the stalk's end (the
// stalk a ninth of the way in), drawn to a short point; finely toothed
static const float LINDEN_OUTLINE[][2] = {
	{ 0.001f, -0.147f },
	{ 0.000f, -0.116f },
	{ 0.021f, -0.070f },
	{ 0.109f, 0.007f },
	{ 0.077f, 0.079f },
	{ 0.070f, 0.145f },
	{ 0.102f, 0.243f },
	{ 0.138f, 0.282f },
	{ 0.241f, 0.353f },
	{ 0.301f, 0.378f },
	{ 0.411f, 0.398f },
	{ 0.525f, 0.384f },
	{ 0.606f, 0.350f },
	{ 0.701f, 0.262f },
	{ 0.697f, 0.249f },
	{ 0.717f, 0.203f },
	{ 0.757f, 0.163f },
	{ 0.759f, 0.142f },
	{ 0.820f, 0.057f },
	{ 0.839f, 0.053f },
	{ 0.855f, 0.031f },
	{ 0.899f, 0.005f },
	{ 0.937f, -0.003f },
	{ 0.997f, 0.008f },
	{ 1.000f, -0.000f },
	{ 0.986f, -0.018f },
	{ 0.895f, -0.044f },
	{ 0.849f, -0.073f },
	{ 0.849f, -0.085f },
	{ 0.824f, -0.098f },
	{ 0.810f, -0.132f },
	{ 0.785f, -0.142f },
	{ 0.779f, -0.166f },
	{ 0.753f, -0.188f },
	{ 0.756f, -0.201f },
	{ 0.732f, -0.216f },
	{ 0.735f, -0.231f },
	{ 0.698f, -0.266f },
	{ 0.700f, -0.277f },
	{ 0.670f, -0.294f },
	{ 0.673f, -0.307f },
	{ 0.637f, -0.329f },
	{ 0.638f, -0.338f },
	{ 0.540f, -0.386f },
	{ 0.433f, -0.417f },
	{ 0.339f, -0.423f },
	{ 0.247f, -0.412f },
	{ 0.118f, -0.348f },
	{ 0.069f, -0.303f },
	{ 0.058f, -0.278f },
	{ 0.050f, -0.280f }
};

// A linden's leaf's veins: three out of the stalk's end (to the lobes and
// back into them), and pairs up the midrib, forward to the rim
static const float LINDEN_VEINS[][3] = {
	{ 0.114f, 0.30f, 0.34f },
	{ 0.114f, 0.26f, -0.36f },
	{ 0.114f, 0.06f, 0.26f },
	{ 0.114f, 0.05f, -0.28f },
	{ 0.28f, 0.50f, 0.33f },
	{ 0.26f, 0.47f, -0.35f },
	{ 0.43f, 0.66f, 0.27f },
	{ 0.41f, 0.63f, -0.29f },
	{ 0.58f, 0.78f, 0.18f },
	{ 0.56f, 0.76f, -0.2f },
	{ 0.72f, 0.88f, 0.09f },
	{ 0.71f, 0.87f, -0.1f },
};

static const leaf_outline_t LINDEN_LEAF = {
	LINDEN_OUTLINE, (int)(sizeof(LINDEN_OUTLINE) / sizeof(LINDEN_OUTLINE[0])),
	LINDEN_VEINS, (int)(sizeof(LINDEN_VEINS) / sizeof(LINDEN_VEINS[0])), 0.42f, 0.114f, 0.035f, NULL, 0, NULL,
};

// A (Norway) maple's leaf, its rim drawn (not traced): five broad lobes
// out of the stalk's end (in a heart's notch a quarter of the way in),
// the middle one and the two beside it big, the lowest two small and
// swept back round the notch; each
// drawn to a long point, a long pointed tooth each side; the bays between
// them round
static const float MAPLE_OUTLINE[][2] = {
	{ 0.227f, -0.000f },
	{ 0.228f, -0.009f },
	{ 0.199f, -0.027f },
	{ 0.120f, -0.090f },
	{ 0.076f, -0.145f },
	{ 0.000f, -0.223f },
	{ 0.052f, -0.194f },
	{ 0.027f, -0.278f },
	{ 0.012f, -0.372f },
	{ 0.068f, -0.339f },
	{ 0.124f, -0.298f },
	{ 0.130f, -0.318f },
	{ 0.142f, -0.291f },
	{ 0.158f, -0.297f },
	{ 0.154f, -0.325f },
	{ 0.166f, -0.299f },
	{ 0.221f, -0.310f },
	{ 0.281f, -0.312f },
	{ 0.307f, -0.359f },
	{ 0.362f, -0.531f },
	{ 0.364f, -0.449f },
	{ 0.370f, -0.431f },
	{ 0.426f, -0.478f },
	{ 0.492f, -0.523f },
	{ 0.565f, -0.562f },
	{ 0.638f, -0.593f },
	{ 0.639f, -0.508f },
	{ 0.633f, -0.426f },
	{ 0.621f, -0.352f },
	{ 0.602f, -0.282f },
	{ 0.616f, -0.283f },
	{ 0.691f, -0.313f },
	{ 0.566f, -0.199f },
	{ 0.540f, -0.164f },
	{ 0.597f, -0.168f },
	{ 0.780f, -0.220f },
	{ 0.710f, -0.167f },
	{ 0.700f, -0.153f },
	{ 0.774f, -0.129f },
	{ 0.848f, -0.096f },
	{ 0.924f, -0.053f },
	{ 1.000f, 0.000f },
	{ 0.924f, 0.053f },
	{ 0.848f, 0.096f },
	{ 0.774f, 0.129f },
	{ 0.700f, 0.153f },
	{ 0.710f, 0.167f },
	{ 0.780f, 0.220f },
	{ 0.597f, 0.168f },
	{ 0.540f, 0.164f },
	{ 0.566f, 0.199f },
	{ 0.691f, 0.313f },
	{ 0.616f, 0.283f },
	{ 0.602f, 0.282f },
	{ 0.621f, 0.352f },
	{ 0.633f, 0.426f },
	{ 0.639f, 0.508f },
	{ 0.638f, 0.593f },
	{ 0.565f, 0.562f },
	{ 0.492f, 0.523f },
	{ 0.426f, 0.478f },
	{ 0.370f, 0.431f },
	{ 0.364f, 0.449f },
	{ 0.362f, 0.531f },
	{ 0.307f, 0.359f },
	{ 0.281f, 0.312f },
	{ 0.221f, 0.310f },
	{ 0.166f, 0.299f },
	{ 0.154f, 0.325f },
	{ 0.158f, 0.297f },
	{ 0.142f, 0.291f },
	{ 0.130f, 0.318f },
	{ 0.124f, 0.298f },
	{ 0.068f, 0.339f },
	{ 0.012f, 0.372f },
	{ 0.027f, 0.278f },
	{ 0.052f, 0.194f },
	{ 0.000f, 0.223f },
	{ 0.076f, 0.145f },
	{ 0.120f, 0.090f },
	{ 0.199f, 0.027f },
	{ 0.228f, 0.009f }
};

// A maple's leaf's veins: out of the stalk's end to each side lobe's tip
static const float MAPLE_VEINS[][3] = {
	{ 0.256f, 0.638f, 0.594f },
	{ 0.256f, 0.638f, -0.594f },
	{ 0.256f, 0.012f, 0.373f },
	{ 0.256f, 0.012f, -0.373f },
};

static const leaf_outline_t MAPLE_LEAF = {
	MAPLE_OUTLINE, (int)(sizeof(MAPLE_OUTLINE) / sizeof(MAPLE_OUTLINE[0])),
	MAPLE_VEINS, (int)(sizeof(MAPLE_VEINS) / sizeof(MAPLE_VEINS[0])), 0.59f, 0.256f, 0.03f, NULL, 0, NULL,
};


// How far a point is from a line from (x0, y0) to (x1, y1), and how far
// along it the nearest point of it is (0 .. 1)
static float distance_to_segment(float x, float y, float x0, float y0, float x1, float y1, float *along)
{
	float dx = x1 - x0;
	float dy = y1 - y0;
	float share = clampf(((x - x0) * dx + (y - y0) * dy) / fmaxf(dx * dx + dy * dy, 1e-9f), 0.0f, 1.0f);
	float ex = x - (x0 + share * dx);
	float ey = y - (y0 + share * dy);

	*along = share;
	return sqrtf(ex * ex + ey * ey);
}

// A leaf with its rim traced off a photograph (paint's outline): how far
// inside its rim a point is (negative: outside), at b along its blade and
// out from its midrib (both of the blade's length; on its right or its
// left), its widest half_width of that too. Each leaf its own: mirrored or
// not, a little wider or narrower, its lobes a little moved. Its own
// random: own. Also: how far from the nearest side vein, and how far along
// it
static float lobed_leaf_inside(const oval_leaf_paint_t *paint, float widest, float b, float out, bool right, float half_width, float own,
	float *vein_distance, float *vein_along)
{
	const leaf_outline_t *outline = paint->outline;
	const int corners = outline->corner_count;
	const int veins = outline->vein_count;
	// (the outline as wide as asked)
	float widen = half_width / outline->half_width;
	float side = right ? 1.0f : -1.0f;
	float x;
	float y;
	float nearest = 1.0f;
	bool inside = false;

	(void)widest;
	// (half of them mirrored; its lobes a little moved along, by a wave,
	// not at its very foot: nothing behind the blade's start to move in)
	if (own < 0.5f)
	{
		side = -side;
	}
	x = b + 0.025f * sinf(b * 9.0f + own * 40.0f) * (outline->stalk_into > 0.0f ? smooth_step(0.04f, 0.2f, b) : 1.0f);
	y = side * out / (widen * (0.92f + 0.16f * hash_unit((int)(own * 1000.0f), right ? 3 : 5)));
	if (outline->field != NULL)
	{
		float gx = clampf((x - LEAF_FIELD_FROM) / LEAF_FIELD_SPAN * (float)(LEAF_FIELD_SIZE - 1), 0.0f, (float)LEAF_FIELD_SIZE - 1.001f);
		float gy = clampf((y + 0.5f * LEAF_FIELD_SPAN) / LEAF_FIELD_SPAN * (float)(LEAF_FIELD_SIZE - 1), 0.0f, (float)LEAF_FIELD_SIZE - 1.001f);
		int ix = (int)gx;
		int iy = (int)gy;
		const float *row = &outline->field[(size_t)iy * LEAF_FIELD_SIZE + (size_t)ix];

		nearest = mixf(mixf(row[0], row[1], gx - (float)ix), mixf(row[LEAF_FIELD_SIZE], row[LEAF_FIELD_SIZE + 1], gx - (float)ix), gy - (float)iy);
		inside = nearest > 0.0f;
		nearest = fabsf(nearest);
	}
	for (int i = 0, j = corners - 1; i < corners && outline->field == NULL; j = i++)
	{
		float xi = outline->corners[i][0];
		float yi = outline->corners[i][1];
		float xj = outline->corners[j][0];
		float yj = outline->corners[j][1];
		float along;

		if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
		{
			inside = !inside;
		}
		nearest = fminf(nearest, distance_to_segment(x, y, xi, yi, xj, yj, &along));
	}
	*vein_distance = 1.0f;
	*vein_along = 0.0f;
	for (int i = 0; i < veins; i++)
	{
		float along;
		float distance = distance_to_segment(x, y, outline->veins[i][0], 0.0f, outline->veins[i][1], outline->veins[i][2], &along);

		if (distance < *vein_distance)
		{
			*vein_distance = distance;
			*vein_along = along;
		}
	}
	// (the finer ones: thin all along, as a side vein is near its end)
	for (int i = 0; i < outline->branch_count; i++)
	{
		float along;
		float distance = 1.7f * distance_to_segment(x, y, outline->branches[i][0], outline->branches[i][1], outline->branches[i][2], outline->branches[i][3], &along);

		if (distance < *vein_distance)
		{
			*vein_distance = distance;
			*vein_along = fmaxf(0.25f, along);
		}
	}
	// (the stalk on into the notch of a heart's foot, to the blade)
	if (!inside && b < outline->stalk_into && fabsf(y) < 0.012f)
	{
		return 0.012f - fabsf(y);
	}
	// (in the blade's lengths again, as wide as it was widened)
	return (inside ? nearest : -nearest) * fminf(widen, 1.0f);
}

// An oval leaf from (bx, by) heading at angle (radians, 0 up the picture,
// positive to the right): a short stalk, then a blade widest past its
// middle and round at the tip (obovate), length long, half_width wide each
// side, bent by curl; its rim rolled under (darker), a midrib along it,
// the side veins faint. seen: 1 face on, less turned away (narrower, as
// it is seen edge on); young: how much of the young leaf's color. Its
// color is its own, no light baked in: only a little darker at its rim
// and in its fold, the same whatever the light
static void draw_oval_leaf_part(canvas_t *canvas, float bx, float by, float angle, float length, float half_width, float curl, float seen,
	float young, float brightness, float turned, const oval_leaf_paint_t *paint, int part, float depth_foot, float depth_tip)
{
	float s = canvas->scale;
	float reach = (length + half_width) * s + 2.0f;
	int left = (int)floorf(bx * s - reach);
	int right = (int)ceilf(bx * s + reach);
	int top = (int)floorf(by * s - reach);
	int bottom = (int)ceilf(by * s + reach);
	float along_x = sinf(angle);
	float along_y = -cosf(angle);
	const float stalk = paint->stalk > 0.0f ? paint->stalk : 0.1f;
	// (a smooth leaf's midrib bowed a little, its own way)
	float rib_bow = (hash_unit((int)(bx * 733.0f), (int)(by * 1559.0f)) - 0.5f) * 0.07f * paint->smooth;
	float widest = paint->widest > 0.0f ? paint->widest : 0.55f;
	float width_seen;

	half_width *= paint->slender > 0.0f ? paint->slender : 1.0f;
	width_seen = half_width * clampf(seen, 0.25f, 1.0f);
	// (its own: where its marks are, which half is paler and how much)
	float seed = hash_unit((int)(bx * 1931.0f), (int)(by * 1277.0f)) * 100.0f;
	float half_tone = (hash_unit((int)(by * 811.0f), (int)(bx * 557.0f)) - 0.5f) * 0.3f;

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - bx;
			float py = ((float)y + 0.5f) / s - by;
			float u = px * along_x + py * along_y;
			float v = px * -along_y + py * along_x;
			float t;
			float width;
			float across;
			float tip_point = 0.0f;
			float coverage;
			float color[3];
			float *pixel;

			if (u < 0.0f || u > length)
			{
				continue;
			}
			t = u / length;
			v -= curl * length * t * t * 0.5f;
			// (part 1: only its stalk, part 2: only its blade, else both)
			if ((part == 1 && t >= stalk) || (part == 2 && t < stalk))
			{
				continue;
			}
			// (with depths: not where something nearer is already; its
			// depth from its foot to its tip)
			if (canvas->depth != NULL && mixf(depth_foot, depth_tip, t) < canvas->depth[(size_t)y * (size_t)canvas->width + (size_t)x])
			{
				continue;
			}
			if (t < stalk)
			{
				// (the stalk: a thin green line)
				width = half_width * (paint->outline != NULL ? paint->outline->stalk_width : 0.07f);
			}
			else
			{
				// (the blade: an egg, widest at 60%, round at both ends)
				float b = (t - stalk) / (1.0f - stalk);
				// (an ellipse widest a little past the middle: the foot a
				// wedge into the stalk, the tip round)
				float e = b < widest ? b / widest : 1.0f - (b - widest) / (1.0f - widest);
				float round = b < widest ? powf(sinf(e * PI_F * 0.5f), mixf(0.9f, 0.75f, paint->smooth))
					: mixf(sqrtf(fmaxf(1.0f - (1.0f - e) * (1.0f - e), 0.0f)), powf(sinf(e * PI_F * 0.5f), 1.1f), paint->pointed);

				// (toothed: each tooth rising slowly toward the tip, its
				// tip a sharp step back in; none at the foot)
				if (paint->teeth > 0.0f)
				{
					float tooth_phase = b * paint->teeth + (v > 0.0f ? 0.5f : 0.0f);
					float in_tooth = tooth_phase - floorf(tooth_phase);

					round *= 1.0f - paint->teeth_depth * (1.0f - powf(in_tooth, 1.5f)) * smooth_step(0.08f, 0.25f, b);
				}
				width = fmaxf(width_seen * round, half_width * 0.07f);
				// (lobed: the rim where its outline says, not just an egg;
				// as a width here, so the rest goes on as for any)
				if (paint->outline != NULL)
				{
					float blade_length = length * (1.0f - stalk);
					float vein_distance;
					float vein_along;
					float inside = lobed_leaf_inside(paint, widest, b, fabsf(v) / blade_length, v > 0.0f, width_seen / blade_length,
						hash_unit((int)(bx * 977.0f), (int)(by * 613.0f)), &vein_distance, &vein_along);

					// (the midrib's thin strip on to the tip lobe, not out past it)
					// (in a heart's notch no wider than its stalk)
					float strip = paint->outline->field != NULL && paint->outline->stalk_into > 0.0f ? paint->outline->stalk_width : 0.07f;

					width = fmaxf(fabsf(v) + inside * blade_length, half_width * strip * (1.0f - smooth_step(0.8f, 0.9f, b)));
					round = width / width_seen;
				}
				// (past its middle, where the blade has run out: a tiny
				// point, tapering to nothing; a smooth leaf's red brown)
				if (paint->outline == NULL && b > 0.5f && width_seen * round < half_width * 0.06f)
				{
					width = half_width * 0.06f * clampf((1.0f - b) / 0.025f, 0.0f, 1.0f);
					tip_point = 1.0f;
				}
			}
			// (its rim a little uneven)
			if (t >= stalk)
			{
				width *= 1.0f + (fractal_noise(u / length * 30.0f + seed, (v > 0.0f ? 7.0f : -7.0f) + seed, 2) - 0.5f) * 0.08f * (1.0f - 0.75f * paint->smooth);
			}
			coverage = clampf((width - fabsf(v)) * s + 0.5f, 0.0f, 1.0f);
			// (what lies under it darkened a little round it and under it)
			if (t >= stalk && fabsf(v) - width < half_width * 0.35f)
			{
				darken_under(&canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4], fmaxf(fabsf(v) - width, 0.0f),
					half_width * 0.35f, 0.42f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			across = fabsf(v) / fmaxf(width, 1e-5f);
			{
				// (a lobed leaf's: across of its egg, not of its rim, so its
				// marks don't follow round the lobes' rims)
				float shape_across = paint->outline != NULL ? clampf(fabsf(v) / fmaxf(width_seen, 1e-5f), 0.0f, 1.0f) : across;
				// Its own marks, scaled with it: the grain, the side veins
				// sunk in (darker lines, the fields between them a little
				// raised, paler), the fine net between those, one half a
				// little paler than the other (folded along the midrib),
				// paler towards the tip, a thin pale line inside the rolled
				// rim
				float lu = u / length;
				// (across from the midrib, bowed)
				float v_rib = v - rib_bow * length * sinf(PI_F * clampf((t - stalk) / (1.0f - stalk), 0.0f, 1.0f));
				float lv = v_rib / length;
				float grain = fractal_noise(lu * 60.0f + seed, lv * 60.0f, 3);
				float blotch = fractal_noise(lu * 7.0f + seed * 2.0f, lv * 7.0f, 3);
				float wobble = (fractal_noise(lu * 9.0f + seed, lv * 9.0f, 2) - 0.5f) * 1.2f;
				float vein_phase = (lu - fabsf(lv) * 1.6f) * 26.0f + wobble;
				float lobe_vein = -1.0f;

				// (a lobed leaf's: a vein out along each finger's middle)
				if (paint->outline != NULL && t >= stalk)
				{
					float blade_length = length * (1.0f - stalk);
					float vein_distance;
					float vein_along;

					lobed_leaf_inside(paint, widest, (t - stalk) / (1.0f - stalk), fabsf(v) / blade_length, v > 0.0f, width_seen / blade_length,
						hash_unit((int)(bx * 977.0f), (int)(by * 613.0f)), &vein_distance, &vein_along);
					lobe_vein = 0.6f * (1.0f - smooth_step(0.003f, 0.008f, vein_distance * (1.0f + vein_along))) * (1.0f - smooth_step(0.75f, 0.95f, vein_along))
						* smooth_step(0.0f, 0.1f, vein_along);
				}
				float pleat = 0.0f;

				if (paint->pleats > 0.0f && t >= stalk)
				{
					float blade_length = length * (1.0f - stalk);
					// (the veins leave the midrib by turns, straight out and
					// forward, the last ones the most forward)
					float b = (t - stalk) / (1.0f - stalk);
					float out = fabsf(v_rib) / blade_length;
					float at = (b - out * mixf(0.62f, 1.25f, b) - 0.015f + (v > 0.0f ? 0.0f : 0.45f / paint->pleats)) * (paint->pleats + 1.5f);
					float within = at - floorf(at);
					float to_vein = fminf(within, 1.0f - within) / (paint->pleats + 1.5f);

					lobe_vein = at > 0.0f ? 0.8f * (1.0f - smooth_step(0.0022f, 0.0075f, to_vein)) * mixf(1.0f, 0.55f, smooth_step(0.05f, 0.25f, out)) : 0.0f;
					pleat = at > 0.0f ? 0.14f * cosf((within - 0.26f) * 2.0f * PI_F) : 0.0f;
				}
				float vein_line = lobe_vein >= 0.0f ? lobe_vein : smooth_step(mixf(0.86f, 0.955f, paint->smooth), mixf(0.98f, 0.985f, paint->smooth), fabsf(sinf(vein_phase)))
					* clampf((0.85f - across) / 0.3f, 0.0f, 1.0f);
				float vein_field = 0.5f + 0.5f * cosf(vein_phase * 2.0f);
				float net = 1.0f - fabsf(2.0f * fractal_noise(lu * 34.0f + seed, lv * 34.0f, 2) - 1.0f);
				// (the fine net: veins off the side veins, wandering, joining)
				float fine = 1.0f - fabsf(2.0f * fractal_noise(lu * 20.0f + seed * 3.0f, lv * 20.0f + wobble * 0.3f, 2) - 1.0f);
				float net_line = smooth_step(0.945f, 0.985f, fine) * clampf((0.9f - shape_across) / 0.2f, 0.0f, 1.0f) * paint->net;
				float half = v > 0.0f ? half_tone : -half_tone;
				float inner_rim = paint->outline != NULL ? 0.0f : clampf(1.0f - fabsf(across - 0.86f) / 0.05f, 0.0f, 1.0f);

				for (int k = 0; k < 3; k++)
				{
					float base = mixf(mixf(paint->blade[k], paint->young[k], young), paint->under[k], turned);

					color[k] = base;
					if (t >= stalk)
					{
						// (a smooth leaf's midrib a sharp line, thinning to the tip)
						// (a lobed leaf's thinner)
						float rib_width = paint->outline != NULL ? 0.5f : 1.0f;
						float rib = mixf(clampf(1.0f - shape_across / (0.06f * rib_width), 0.0f, 1.0f),
							1.0f - smooth_step(0.025f * rib_width, 0.045f * rib_width, fabsf(v_rib) / half_width / mixf(1.0f, 0.4f, t)), paint->smooth)
							* clampf((0.97f - t) / 0.2f, 0.0f, 1.0f);
						// (no fold along a lobed leaf's midrib: a dark band each
						// side of it, too wide on so wide a leaf)
						float fold = paint->outline != NULL ? 0.0f : clampf(1.0f - fabsf(shape_across - 0.12f) / 0.08f, 0.0f, 1.0f) * 0.2f;
						// (round across: its middle raised, its sides curving
						// down to the rolled rim, darker)
						float round_across = mixf(0.88f, 0.94f, paint->smooth) + mixf(0.22f, 0.1f, paint->smooth) * (1.0f - 0.5f * paint->matte)
							* (paint->outline != NULL ? 0.9f : sqrtf(fmaxf(1.0f - shape_across * shape_across, 0.0f)));
						float shade = round_across * (1.0f + half * smooth_step(0.05f, 0.5f, shape_across) + (lu - 0.5f) * 0.1f
							+ (grain - 0.5f) * paint->mottle * 0.5f + (blotch - 0.5f) * paint->mottle * 0.8f
							- vein_line * 0.06f * (1.0f - paint->veins) + (vein_field - 0.5f) * 0.03f * (1.0f - paint->smooth)
							- smooth_step(0.93f, 1.0f, net) * (0.04f + 0.08f * paint->veins) * (1.0f - paint->net) - fold);

						if (paint->pleats > 0.0f)
						{
							// (from vein to vein: lit rising from one, in shade
							// falling to the next, more so towards the rim)
							shade *= 1.0f + pleat * smooth_step(0.02f, 0.4f, shape_across) * clampf((0.98f - t) / 0.12f, 0.0f, 1.0f);
						}
						// (its waxy sheen: a paler, greyer patch on its paler
						// half, off the midrib, broken up; its own, not a
						// light's)
						float sheen = (v * half_tone > 0.0f ? 1.0f : 0.25f) * smooth_step(0.08f, 0.25f, shape_across) * (1.0f - smooth_step(0.55f, 0.8f, shape_across))
							* smooth_step(0.2f, 0.4f, lu) * (1.0f - smooth_step(0.75f, 0.95f, lu)) * smooth_step(0.35f, 0.65f, blotch);

						color[k] = base * shade;
						color[k] = mixf(color[k], color[k] * 0.6f + paint->midrib[k] * 0.55f + 0.04f, sheen * 0.45f * (1.0f - paint->matte));
						color[k] = mixf(color[k], paint->midrib[k], rib * mixf(0.75f, 0.95f, paint->smooth));
						// (the side veins pale, raised: as pale as the midrib
						// as much as veins says)
						color[k] = mixf(color[k], paint->midrib[k] * 1.05f, vein_line * paint->veins);
						color[k] = mixf(color[k], paint->midrib[k], net_line * 0.35f);
						// (a smooth leaf's rim not rolled: no pale line inside
						// it, just a thin darker edge)
						color[k] = mixf(color[k], paint->midrib[k] * 1.15f, inner_rim * 0.35f * (1.0f - paint->smooth));
						// (a lobed leaf's: a thin dark edge, as thin all round,
						// not wider out on its lobes)
						float rim_edge = paint->outline != NULL ? 1.0f - smooth_step(0.0f, half_width * 0.05f, width - fabsf(v))
							: smooth_step(mixf(0.92f, 0.96f, paint->smooth), 1.0f, across);

						color[k] = mixf(color[k], paint->rim[k], rim_edge * mixf(0.85f, 0.6f, paint->matte));
						// (the bloom: a little grey over all of it, evened out)
						color[k] = mixf(color[k], (color[k] + 0.30f) * 0.5f * (0.9f + 0.2f * blotch), paint->matte * 0.18f);
						{
							const float point_color[3] = { 0.46f, 0.22f, 0.13f };

							color[k] = mixf(color[k], point_color[k], tip_point * paint->smooth);
						}
					}
				}
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * brightness * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			if (canvas->depth != NULL && coverage >= 0.5f)
			{
				canvas->depth[(size_t)y * (size_t)canvas->width + (size_t)x] = mixf(depth_foot, depth_tip, t);
			}
		}
	}
}

static void draw_oval_leaf(canvas_t *canvas, float bx, float by, float angle, float length, float half_width, float curl, float seen,
	float young, float brightness, float turned, const oval_leaf_paint_t *paint)
{
	draw_oval_leaf_part(canvas, bx, by, angle, length, half_width, curl, seen, young, brightness, turned, paint, 0, 0.0f, 0.0f);
}

// Leaves queued up and drawn together. Without depths: all their stalks
// first, then all their blades, so no stalk ever lies over another leaf.
// With them (over wood): each where it is nearest, the wood at depth 0
typedef struct
{
	float x;
	float y;
	float angle;
	float length;
	float half_width;
	float curl;
	float seen;
	float young;
	float brightness;
	float turned;
	const oval_leaf_paint_t *paint;
	float depth_tip;               // its tip's depth, its foot near the wood's (0: none given)
	float bud_angle;               // the little bud in its axil, over its foot (bud_length 0: none)
	float bud_length;
} queued_leaf_t;

#define LEAF_QUEUE_SIZE 256

static queued_leaf_t leaf_queue[LEAF_QUEUE_SIZE];
static int leaf_queue_count;
// (points along the shoots the queued leaves grow on: a leaf hiding one
// is sent behind the wood)
#define WOOD_SAMPLES_SIZE 512

static float wood_samples[WOOD_SAMPLES_SIZE][2];
static int wood_sample_count;

static void queue_oval_leaf(canvas_t *canvas, float bx, float by, float angle, float length, float half_width, float curl, float seen,
	float young, float brightness, float turned, const oval_leaf_paint_t *paint, float depth_tip)
{
	if (leaf_queue_count >= LEAF_QUEUE_SIZE)
	{
		draw_oval_leaf(canvas, bx, by, angle, length, half_width, curl, seen, young, brightness, turned, paint);
		return;
	}
	leaf_queue[leaf_queue_count++] = (queued_leaf_t){ bx, by, angle, length, half_width, curl, seen, young, brightness, turned, paint, depth_tip, 0.0f, 0.0f };
}

// The queued leaves drawn. wood: NULL, or the wood drawn on its own layer:
// put down first, at depth 0, the leaves then each in front of it or
// behind as its depth says (and of each other)
static void draw_bud(canvas_t *canvas, float x0, float y0, float angle, float length, float shade);

// Whether a queued leaf's blade covers (x, y), near enough: an oval along
// it, bent as it is
static bool leaf_covers(const queued_leaf_t *leaf, float x, float y)
{
	float px = x - leaf->x;
	float py = y - leaf->y;
	float u = px * sinf(leaf->angle) - py * cosf(leaf->angle);
	float v = px * cosf(leaf->angle) + py * sinf(leaf->angle);
	float t = u / leaf->length;

	if (t < 0.05f || t > 0.98f)
	{
		return false;
	}
	v -= leaf->curl * leaf->length * t * t * 0.5f;
	return fabsf(v) < leaf->half_width * clampf(leaf->seen, 0.25f, 1.0f) * sinf(PI_F * t) * 0.95f;
}

static void flush_oval_leaves(canvas_t *canvas, const canvas_t *wood)
{
	size_t count = (size_t)canvas->width * (size_t)canvas->height;

	if (wood != NULL)
	{
		canvas->depth = malloc(sizeof(float) * count);
	}
	if (canvas->depth == NULL)
	{
		for (int part = 1; part <= 2; part++)
		{
			for (int i = 0; i < leaf_queue_count; i++)
			{
				const queued_leaf_t *leaf = &leaf_queue[i];

				draw_oval_leaf_part(canvas, leaf->x, leaf->y, leaf->angle, leaf->length, leaf->half_width, leaf->curl, leaf->seen,
					leaf->young, leaf->brightness, leaf->turned, leaf->paint, part, 0.0f, 0.0f);
			}
		}
		leaf_queue_count = 0;
		return;
	}
	for (size_t i = 0; i < count; i++)
	{
		const float *source = &wood->pixels[i * 4];
		float *pixel = &canvas->pixels[i * 4];

		for (int k = 0; k < 4; k++)
		{
			pixel[k] = source[k] + pixel[k] * (1.0f - source[3]);
		}
		canvas->depth[i] = source[3] >= 0.5f ? 0.0f : -1e9f;
	}
	// Each leaf flat at its own depth (none through another), in front of
	// the wood or behind it; but one whose blade would hide another's foot
	// sent behind that one and behind the wood, so the foot shows on the
	// wood it grows from, and no leaf hangs off nothing (a few rounds: one
	// sent back may now be behind another that hides a foot)
	{
		float depth[LEAF_QUEUE_SIZE];

		for (int i = 0; i < leaf_queue_count; i++)
		{
			depth[i] = leaf_queue[i].depth_tip;
		}
		for (int round = 0; round < 8; round++)
		{
			bool changed = false;

			for (int i = 0; i < leaf_queue_count; i++)
			{
				const queued_leaf_t *leaf = &leaf_queue[i];
				// (its foot: just past its stalk, where it meets the shoot)
				float foot_x = leaf->x + sinf(leaf->angle) * leaf->length * 0.06f;
				float foot_y = leaf->y - cosf(leaf->angle) * leaf->length * 0.06f;

				for (int j = 0; j < leaf_queue_count; j++)
				{
					if (j != i && depth[j] >= depth[i] && leaf_covers(&leaf_queue[j], foot_x, foot_y))
					{
						depth[j] = fminf(depth[i], 0.0f) - 0.01f;
						changed = true;
					}
				}
			}
			// (nor a shoot hidden under leaves in front of it: those over
			// it, away from their own foot, behind it)
			for (int j = 0; j < leaf_queue_count; j++)
			{
				const queued_leaf_t *leaf = &leaf_queue[j];

				if (depth[j] < 0.0f)
				{
					continue;
				}
				for (int k = 0; k < wood_sample_count; k++)
				{
					float dx = wood_samples[k][0] - leaf->x;
					float dy = wood_samples[k][1] - leaf->y;

					if (dx * dx + dy * dy > leaf->length * leaf->length * 0.09f && leaf_covers(leaf, wood_samples[k][0], wood_samples[k][1]))
					{
						depth[j] = -fabsf(depth[j]) - 0.01f;
						changed = true;
						break;
					}
				}
			}
			if (!changed)
			{
				break;
			}
		}
		for (int i = 0; i < leaf_queue_count; i++)
		{
			const queued_leaf_t *leaf = &leaf_queue[i];

			draw_oval_leaf_part(canvas, leaf->x, leaf->y, leaf->angle, leaf->length, leaf->half_width, leaf->curl, leaf->seen, leaf->young,
				leaf->brightness, leaf->turned, leaf->paint, 0, depth[i], depth[i]);
		}
	}
	// (the buds in the leaves' axils last, over their feet: not where
	// another leaf hides that foot)
	{
		float *depth = canvas->depth;

		canvas->depth = NULL;
		for (int i = 0; i < leaf_queue_count; i++)
		{
			const queued_leaf_t *leaf = &leaf_queue[i];
			int x = (int)(leaf->x * canvas->scale);
			int y = (int)(leaf->y * canvas->scale);

			if (leaf->bud_length > 0.0f && x >= 0 && y >= 0 && x < canvas->width && y < canvas->height
				&& depth[(size_t)y * (size_t)canvas->width + (size_t)x] <= 0.05f)
			{
				draw_bud(canvas, leaf->x, leaf->y, leaf->bud_angle, leaf->bud_length, leaf->brightness);
			}
		}
		free(depth);
	}
	leaf_queue_count = 0;
	wood_sample_count = 0;
}

// A berry at (cx, cy), radius long, its stalk's end towards -end and its
// foot towards end (a unit vector): a little flattened along that way,
// darker towards its rim (no light baked in) and towards its stalk, a
// paler pinker side of its own as it ripens unevenly, its skin's fine pale
// dots and a few dark blemishes, a dimple where the stalk goes in, and at
// its foot the dry flower: a little crown of five brown points
static void draw_berry(canvas_t *canvas, float cx, float cy, float radius, float end_x, float end_y, const float color[3], const float rim[3],
	float brightness)
{
	float s = canvas->scale;
	float reach = radius * 1.4f;
	int left = (int)floorf((cx - reach) * s - 2.0f);
	int right = (int)ceilf((cx + reach) * s + 2.0f);
	int top = (int)floorf((cy - reach) * s - 2.0f);
	int bottom = (int)ceilf((cy + reach) * s + 2.0f);
	// (its own: from its place)
	float h1 = hash_unit((int)(cx * 977.0f), (int)(cy * 613.0f));
	float h2 = hash_unit((int)(cy * 433.0f), (int)(cx * 271.0f));
	float h3 = hash_unit((int)(cx * 157.0f) + 7, (int)(cy * 919.0f));
	float flat = 0.9f + 0.08f * h3;
	float pale_angle = h1 * 2.0f * PI_F;
	float pale_x = cx + cosf(pale_angle) * radius * 0.45f;
	float pale_y = cy + sinf(pale_angle) * radius * 0.45f;
	float pale_share = 0.25f + 0.45f * h2;
	const float pale[3] = { 0.96f, 0.50f, 0.48f };
	const float calyx_dark[3] = { 0.14f, 0.07f, 0.04f };
	const float calyx_light[3] = { 0.42f, 0.28f, 0.16f };
	float crown_x = cx + end_x * radius * flat * 0.93f;
	float crown_y = cy + end_y * radius * flat * 0.93f;
	float crown_turn = h3 * 2.0f * PI_F;
	float dimple_x = cx - end_x * radius * flat * 0.88f;
	float dimple_y = cy - end_y * radius * flat * 0.88f;

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			// (along its stalk's way, across it: flattened along)
			float along = ((px - cx) * end_x + (py - cy) * end_y) / flat;
			float side = -(px - cx) * end_y + (py - cy) * end_x;
			float distance = sqrtf(along * along + side * side);
			float coverage = clampf((radius - distance) * s + 0.5f, 0.0f, 1.0f);
			float r = distance / radius;
			// The crown at its foot: five points round a hollow, past the
			// rim where the foot is seen side on
			float crown_dx = px - crown_x;
			float crown_dy = py - crown_y;
			float crown_distance = sqrtf(crown_dx * crown_dx + crown_dy * crown_dy);
			float crown_angle = atan2f(crown_dy, crown_dx) + crown_turn;
			float point = powf(fabsf(cosf(crown_angle * 2.5f)), 3.0f);
			float crown_radius = radius * (0.1f + 0.13f * point);
			float crown = clampf((crown_radius - crown_distance) * s + 0.5f, 0.0f, 1.0f);
			float dimple = clampf(1.0f - sqrtf((px - dimple_x) * (px - dimple_x) + (py - dimple_y) * (py - dimple_y)) / (radius * 0.16f), 0.0f, 1.0f);
			float speck = 0.0f;
			float blemish = 0.0f;
			float color_here[3];
			float *pixel;

			if (distance - radius < radius * 0.3f)
			{
				darken_under(&canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4], fmaxf(distance - radius, 0.0f), radius * 0.3f,
					0.45f);
			}
			if (coverage <= 0.0f && crown <= 0.0f)
			{
				continue;
			}
			// (its skin's fine pale dots, some drawn out a little; now and
			// then a dark blemish)
			{
				float gx = side / radius * 11.0f;
				float gy = along / radius * 11.0f;
				int cell_x = (int)floorf(gx);
				int cell_y = (int)floorf(gy);
				int key = (int)(cx * 3000.0f) + (int)(cy * 1700.0f);
				float dot_x = (float)cell_x + 0.2f + 0.6f * hash_unit(cell_x * 7 + key, cell_y);
				float dot_y = (float)cell_y + 0.2f + 0.6f * hash_unit(cell_y * 5, cell_x + key);
				float stretch = 1.0f + 1.5f * hash_unit(cell_x + key, cell_y * 13);
				float dot = sqrtf((gx - dot_x) * (gx - dot_x) * stretch + (gy - dot_y) * (gy - dot_y));
				float which = hash_unit(cell_x * 3 + key, cell_y * 3 + 11);

				speck = which < 0.5f ? clampf(1.0f - dot / 0.13f, 0.0f, 1.0f) * (1.0f - r * r) : 0.0f;
				blemish = which > 0.985f ? clampf(1.0f - dot / 0.22f, 0.0f, 1.0f) : 0.0f;
			}
			for (int k = 0; k < 3; k++)
			{
				float toward_stalk = clampf(-along / radius, 0.0f, 1.0f);

				color_here[k] = mixf(color[k], rim[k], smooth_step(0.35f, 1.0f, r));
				color_here[k] = mixf(color_here[k], rim[k] * 0.85f, toward_stalk * toward_stalk * 0.35f);
				color_here[k] *= 1.0f + (fractal_noise(side / radius * 3.0f + cx * 50.0f, along / radius * 3.0f, 3) - 0.5f) * 0.18f;
				// (a paler, pinker side, as it ripens unevenly)
				color_here[k] = mixf(color_here[k], pale[k], pale_share * clampf(1.0f - sqrtf((px - pale_x) * (px - pale_x)
					+ (py - pale_y) * (py - pale_y)) / (radius * 1.1f), 0.0f, 1.0f));
				// (marbled: paler pinker streaks and patches through the red,
				// drawn out round it a little)
				color_here[k] = mixf(color_here[k], pale[k] * 0.95f,
					smooth_step(0.38f, 0.8f, fractal_noise(side / radius * 9.0f + cx * 40.0f, along / radius * 4.5f + cy * 40.0f, 4)) * 0.4f);
				color_here[k] = mixf(color_here[k], pale[k] * 1.1f, speck * 0.5f);
				color_here[k] = mixf(color_here[k], calyx_dark[k] * 2.0f, blemish * 0.7f);
				// (the dimple where the stalk goes in: darker, a pale ring round it)
				color_here[k] = mixf(color_here[k], rim[k] * 0.6f, smooth_step(0.2f, 1.0f, dimple) * 0.6f);

				color_here[k] *= brightness;
				// (the crown: dark in its hollow, paler towards its points)
				if (crown > 0.0f)
				{
					float out = clampf(crown_distance / fmaxf(crown_radius, 1e-5f), 0.0f, 1.0f);
					float crown_color = mixf(calyx_dark[k], calyx_light[k], out * point);

					crown_color = mixf(crown_color, calyx_dark[k] * 0.5f, clampf(1.0f - crown_distance / (radius * 0.05f), 0.0f, 1.0f));
					color_here[k] = mixf(color_here[k], crown_color, crown);
				}
			}
			coverage = fmaxf(coverage, crown);
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color_here[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A berry's skin for the plant grower's round fruit (fruit_shape =
// sphere): the picture wraps round it, its top at the stalk, its bottom at
// the foot. The whole picture skin: red, marbled paler and pinker, fine
// pale dots, now and then a blemish; darker towards the stalk (a dimple at
// the very top) and at the foot the dry flower's crown, five brown points
// in from the bottom edge; across, it tiles (the left edge meets the right)
static void draw_berry_skin(canvas_t *canvas, random_t *random)
{
	const float color[3] = { 0.86f, 0.22f, 0.22f };
	const float rim[3] = { 0.58f, 0.08f, 0.15f };
	const float pale[3] = { 0.96f, 0.50f, 0.48f };
	const float calyx_dark[3] = { 0.14f, 0.07f, 0.04f };
	const float calyx_light[3] = { 0.42f, 0.28f, 0.16f };
	float seed = random_range(random, 0.0f, 100.0f);
	float pale_u = random_float(random);
	float pale_share = random_range(random, 0.25f, 0.6f);
	float crown_turn = random_range(random, 0.0f, 1.0f);
	int width = canvas->width;
	int height = canvas->height;

	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			float u = ((float)x + 0.5f) / (float)width;
			float v = ((float)y + 0.5f) / (float)height;
			// (round it: the noise on a circle, so it tiles across)
			float ring_x = cosf(u * 2.0f * PI_F);
			float ring_y = sinf(u * 2.0f * PI_F);
			float marble = fractal_noise(ring_x * 2.2f + seed, ring_y * 2.2f + v * 5.0f, 4);
			float broad = fractal_noise(ring_x * 0.9f + seed * 2.0f, ring_y * 0.9f + v * 1.6f, 3);
			float pale_here = pale_share * clampf(1.0f - fabsf(remainderf(u - pale_u, 1.0f)) / 0.35f, 0.0f, 1.0f)
				* clampf(1.0f - fabsf(v - 0.5f) / 0.45f, 0.0f, 1.0f);
			float point = powf(fabsf(cosf((u + crown_turn) * 5.0f * PI_F)), 3.0f);
			float crown_edge = 1.0f - (0.06f + 0.1f * point);
			float crown = smooth_step(crown_edge - 0.008f, crown_edge + 0.008f, v);
			float speck = 0.0f;
			float blemish = 0.0f;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)width + (size_t)x) * 4];

			{
				// (dots in a grid that tiles across)
				const int cells_across = 28;
				float gx = u * (float)cells_across;
				float gy = v * (float)cells_across * 0.5f;
				int cell_x = (int)floorf(gx);
				int cell_y = (int)floorf(gy);
				int wrapped = cell_x % cells_across;
				float dot_x = (float)cell_x + 0.2f + 0.6f * hash_unit(wrapped * 7 + 3, cell_y);
				float dot_y = (float)cell_y + 0.2f + 0.6f * hash_unit(cell_y * 5, wrapped + 9);
				float dot = sqrtf((gx - dot_x) * (gx - dot_x) * 2.0f + (gy - dot_y) * (gy - dot_y));
				float which = hash_unit(wrapped * 3 + 1, cell_y * 3 + 11);

				speck = which < 0.5f ? clampf(1.0f - dot / 0.15f, 0.0f, 1.0f) : 0.0f;
				blemish = which > 0.985f ? clampf(1.0f - dot / 0.25f, 0.0f, 1.0f) : 0.0f;
			}
			for (int k = 0; k < 3; k++)
			{
				float value = mixf(color[k], rim[k], smooth_step(0.4f, 0.7f, broad) * 0.6f);

				value = mixf(value, rim[k] * 0.85f, smooth_step(0.35f, 0.0f, v) * 0.45f);
				value = mixf(value, rim[k], smooth_step(0.75f, 0.95f, v) * 0.3f);
				value *= 1.0f + (marble - 0.5f) * 0.2f;
				value = mixf(value, pale[k], pale_here);
				value = mixf(value, pale[k] * 0.95f, smooth_step(0.5f, 0.75f, marble) * 0.4f);
				value = mixf(value, pale[k] * 1.1f, speck * 0.5f);
				value = mixf(value, calyx_dark[k] * 2.0f, blemish * 0.7f);
				// (the dimple at the stalk; the very top row the stalk's
				// own brown: the grower colors the stalk from it)
				value = mixf(value, rim[k] * 0.6f, smooth_step(0.08f, 0.0f, v) * 0.7f);
				value = mixf(value, calyx_light[k] * 0.9f, smooth_step(0.035f, 0.02f, v));
				// (the crown)
				value = mixf(value, mixf(calyx_dark[k], calyx_light[k], point * smooth_step(crown_edge, 1.0f, v) * 0.9f), crown);
				pixel[k] = value;
			}
			pixel[3] = 1.0f;
		}
	}
}

static float wrapped_noise(float u, float down, float frequency, float seed, int octaves);

// A tomato's skin for the round fruit, as the berry skin (its top at the
// stalk, its bottom at the foot, tiling across), by how ripe (0: green,
// 0.5: turning orange, 1: red): smooth and even, a faint marbling, a little
// lighter in streaks down from the stalk (the shoulders' ribs), greener
// round the stalk the less ripe; at the top the calyx, a green star of
// five or six pointed sepals lying on it, the very top row the stalk's
// green; a small pale dot at the foot
static void draw_tomato_skin(canvas_t *canvas, random_t *random, float ripeness)
{
	const float red[3] = { 0.78f, 0.1f, 0.05f };
	const float orange[3] = { 0.92f, 0.45f, 0.1f };
	const float green[3] = { 0.42f, 0.62f, 0.2f };
	const float black[3] = { 0.06f, 0.045f, 0.07f };
	const float sepal_dark[3] = { 0.16f, 0.3f, 0.08f };
	const float sepal_light[3] = { 0.34f, 0.52f, 0.18f };
	float seed = random_range(random, 0.0f, 100.0f);
	int sepals = 5 + (int)(random_float(random) * 2.0f);
	float sepal_turn = random_float(random);
	int width = canvas->width;
	int height = canvas->height;

	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			float u = ((float)x + 0.5f) / (float)width;
			float v = ((float)y + 0.5f) / (float)height;
			float marble = wrapped_noise(u, v * 2.0f, 2.5f, seed, 3);
			float ribs = 0.5f + 0.5f * cosf((u + sepal_turn * 0.3f) * (float)sepals * 2.0f * PI_F);
			// (the sepals: a star round the top, each a point reaching down
			// to about a fifth of the way)
			float sepal_wave = powf(fabsf(cosf((u + sepal_turn) * (float)sepals * PI_F)), 6.0f);
			float sepal_reach = ripeness < 0.0f ? 0.05f + 0.3f * sepal_wave : 0.04f + 0.17f * sepal_wave;
			float sepal = 1.0f - smooth_step(sepal_reach - 0.01f, sepal_reach + 0.005f, v);
			// (green round the stalk, wider the less ripe)
			float shoulder = ripeness < 0.0f ? 0.0f : smooth_step(0.15f + 0.6f * (1.0f - ripeness), 0.0f, v) * (1.0f - ripeness * 0.85f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)width + (size_t)x) * 4];

			for (int k = 0; k < 3; k++)
			{
				// (below 0: a belladonna's berry, glossy black, a little purple)
				float body = ripeness < 0.0f ? black[k] : ripeness < 0.5f ? mixf(green[k], orange[k], ripeness * 2.0f) : mixf(orange[k], red[k], (ripeness - 0.5f) * 2.0f);
				float value = body * (0.94f + 0.12f * marble);

				value = mixf(value, green[k], clampf(shoulder, 0.0f, 1.0f));
				value *= 1.0f + 0.08f * ribs * smooth_step(0.5f, 0.05f, v);
				// (a little paler at the foot, the dot of the dry flower)
				value = mixf(value, value * 1.25f + 0.05f, smooth_step(0.97f, 1.0f, v) * 0.6f);
				value = mixf(value, mixf(sepal_dark[k], sepal_light[k], 0.4f + 0.6f * sepal_wave * (1.0f - v * 3.0f)), sepal);
				// (the very top row the stalk's green: the grower colors
				// the stalk from it)
				value = mixf(value, sepal_light[k], smooth_step(0.03f, 0.015f, v));
				pixel[k] = value;
			}
			pixel[3] = 1.0f;
		}
	}
}

// Noise round a band that tiles across: u round it (0 .. 1), down along
// it, in the same units as round (the band's height over its width times
// 2 pi, at most): three flat noises, each seen from one of three ways
// round the band, mixed by how much the point faces each (no seam, no
// stretch, and no one mirror showing)
static float wrapped_noise(float u, float down, float frequency, float seed, int octaves)
{
	float sum = 0.0f;
	float weights = 0.0f;

	for (int k = 0; k < 3; k++)
	{
		float angle = u * 2.0f * PI_F - (float)k * PI_F / 3.0f;
		float weight = cosf(angle) * cosf(angle);

		sum += weight * fractal_noise(sinf(angle) * frequency + seed + (float)k * 37.0f, down * frequency + (float)k * 11.0f, octaves);
		weights += weight;
	}
	return sum / weights;
}

// A blueberry's skin, as the berry skin above (the top at the stalk, the
// bottom at the foot, tiling across): dark blue-purple under a dusty pale
// bloom, patchy, rubbed off here and there in streaks (the dark showing);
// a small scar at the stalk, the very top row the stalk's own reddish
// brown; at the foot a sunken ring and the dry flower's crown of five
// upturned lobes, dusty at their edges, dark down inside
static void draw_blueberry_skin(canvas_t *canvas, random_t *random)
{
	const float under[3] = { 0.12f, 0.13f, 0.30f };
	const float bloom[3] = { 0.48f, 0.57f, 0.76f };
	const float deep[3] = { 0.08f, 0.06f, 0.12f };
	const float stalk[3] = { 0.42f, 0.27f, 0.20f };
	float seed = random_range(random, 0.0f, 100.0f);
	float crown_turn = random_range(random, 0.0f, 1.0f);
	float bloom_amount = random_range(random, 0.6f, 0.8f);
	int width = canvas->width;
	int height = canvas->height;

	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			float u = ((float)x + 0.5f) / (float)width;
			float v = ((float)y + 0.5f) / (float)height;
			// (down it as far in the noise as round it: half round)
			float down = v * PI_F;
			float patches = wrapped_noise(u, down, 1.6f, seed, 4);
			float fine = wrapped_noise(u, down, 9.0f, seed * 2.0f, 3);
			// (rubbed: patches, from a touch)
			float rub = smooth_step(0.64f, 0.78f, wrapped_noise(u, down, 2.5f, seed * 3.0f, 3));
			float lobe = powf(fabsf(cosf((u + crown_turn) * 5.0f * PI_F)), 2.5f);
			float crown_edge = 1.0f - (0.06f + 0.06f * lobe);
			float bloom_here;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)width + (size_t)x) * 4];

			bloom_here = bloom_amount * (0.8f + 0.7f * (patches - 0.5f) + 0.4f * (fine - 0.5f)) * (1.0f - rub * 0.55f);
			// (less on the crown, none down inside it)
			bloom_here *= 1.0f - smooth_step(crown_edge, crown_edge + 0.04f, v) * 0.85f;
			for (int k = 0; k < 3; k++)
			{
				float value = under[k] * (0.9f + 0.25f * (patches - 0.5f));

				value = mixf(value, bloom[k] * (0.92f + 0.16f * fine), clampf(bloom_here, 0.0f, 1.0f));
				// (round the stalk: a little darker, the scar a dark ring
				// with a paler middle, the top row the stalk's brown)
				value = mixf(value, under[k] * 0.8f, smooth_step(0.12f, 0.0f, v) * 0.5f);
				value = mixf(value, deep[k], clampf(1.0f - fabsf(v - 0.025f) / 0.012f, 0.0f, 1.0f) * 0.5f);
				value = mixf(value, stalk[k], smooth_step(0.016f, 0.008f, v));
				// (the sunken ring just outside the crown: darker)
				value = mixf(value, under[k] * 0.7f, clampf(1.0f - fabsf(v - (crown_edge - 0.03f)) / 0.035f, 0.0f, 1.0f) * 0.45f);
				// (the lobes: a dusty lip at their edge, then dark inside,
				// darkest in the middle)
				if (v > crown_edge)
				{
					float inside = (v - crown_edge) / (1.0f - crown_edge);

					value = mixf(value, bloom[k] * 0.85f, (1.0f - smooth_step(0.0f, 0.25f, inside)) * 0.6f);
					value = mixf(value, deep[k] * (0.8f + 0.4f * fine), smooth_step(0.15f, 0.6f, inside));
				}
				pixel[k] = value;
			}
			pixel[3] = 1.0f;
		}
	}
}

// A point on a quadratic curve, and its heading (radians, 0 up)
static void quadratic_at(float ax, float ay, float cx, float cy, float bx, float by, float t, float *x, float *y, float *heading)
{
	float u = 1.0f - t;

	*x = u * u * ax + 2.0f * u * t * cx + t * t * bx;
	*y = u * u * ay + 2.0f * u * t * cy + t * t * by;
	*heading = atan2f(2.0f * u * (cx - ax) + 2.0f * t * (bx - cx), -(2.0f * u * (cy - ay) + 2.0f * t * (by - cy)));
}

// A bud at (x, y) pointing at angle (radians, 0 up), length long: a
// pointed egg, a little bent and uneven (each its own), of three scales:
// two outer ones wrapping it from either side, their edges overlapping
// (a pale lip on the one over, a dark crease under it), a third peeping
// out at the tip. The stem's brown with a little red in it, darker at its
// foot, its tip and in the creases, finely streaked along; round across.
// Darkens what lies under it a little round its outline. No light baked in
static void draw_bud(canvas_t *canvas, float x0, float y0, float angle, float length, float shade)
{
	const float bud_color[3] = { 0.46f, 0.30f, 0.18f };
	const float bud_red[3] = { 0.52f, 0.24f, 0.14f };
	const float bud_dark[3] = { 0.22f, 0.13f, 0.08f };
	const float bud_lip[3] = { 0.64f, 0.48f, 0.32f };
	float s = canvas->scale;
	float reach = length * 1.4f * s + 2.0f;
	int left = (int)floorf(x0 * s - reach);
	int right = (int)ceilf(x0 * s + reach);
	int top = (int)floorf(y0 * s - reach);
	int bottom = (int)ceilf(y0 * s + reach);
	float along_x = sinf(angle);
	float along_y = -cosf(angle);
	float half_width = length * 0.36f;
	// (its own: how it bends, which side is fuller, where its scales meet)
	float seed = hash_unit((int)(x0 * 2311.0f), (int)(y0 * 1709.0f)) * 100.0f;
	float bend = (hash_unit((int)(y0 * 997.0f), (int)(x0 * 1453.0f)) - 0.5f) * 0.9f;
	float fuller = (hash_unit((int)(x0 * 613.0f), (int)(y0 * 389.0f)) - 0.5f) * 0.5f;
	float meet = (hash_unit((int)(y0 * 271.0f), (int)(x0 * 829.0f)) - 0.5f) * 0.4f;

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float u = px * along_x + py * along_y;
			float v = px * -along_y + py * along_x;
			float t = u / length;
			float width;
			float coverage;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (t < -0.15f || t > 1.15f)
			{
				continue;
			}
			// (bent: more towards its tip; one side fuller; its outline a
			// little lumpy)
			v -= bend * length * t * t;
			width = t <= 0.0f || t >= 1.0f ? 0.0f : half_width * powf(sinf(PI_F * powf(t, 0.7f)), 0.75f) * (1.0f - 0.4f * t);
			width *= (v > 0.0f ? 1.0f + fuller : 1.0f - fuller) * (1.0f + (fractal_noise(t * 5.0f + seed, v > 0.0f ? 3.0f : -3.0f, 2) - 0.5f) * 0.4f);
			coverage = width > 0.0f ? clampf((width - fabsf(v)) * s + 0.5f, 0.0f, 1.0f) : 0.0f;
			if (t > -0.1f && t < 1.1f && fabsf(v) - width < half_width * 0.4f)
			{
				darken_under(pixel, fmaxf(fabsf(v) - width, 0.0f), half_width * 0.4f, 0.4f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float across = v / fmaxf(width, 1e-5f);
				// (round across, fuller a little below its middle)
				float round = 0.7f + 0.36f * sqrtf(fmaxf(1.0f - across * across, 0.0f)) + 0.06f * (1.0f - fabsf(t - 0.4f) * 2.0f);
				float streak = fractal_noise(across * 9.0f + seed, t * 2.0f, 2);
				float grain = value_noise((float)x / 1.5f, (float)y / 1.5f);
				// (its own blotches, scaled with it, and fine specks: darker
				// and paler dots)
				float blotch = fractal_noise(t * 7.0f + seed, across * 3.5f + seed, 3);
				float speck = fractal_noise((float)x / 2.2f + seed * 10.0f, (float)y / 2.2f, 2);
				// (the outer scale from the right over the left one: its
				// edge a curve leaning across, up to near the tip)
				float edge_a = across - (meet + 0.35f - 0.55f * t);
				// (the left one's own edge, low on the right: a round top)
				float edge_b = (t - (0.42f + 0.18f * across * across + meet * 0.2f)) / 0.4f;
				// (the inner scale out at the tip, between them)
				float inner = smooth_step(0.78f, 0.86f, t) * (1.0f - smooth_step(0.18f, 0.3f, fabsf(across - meet * 0.5f)));
				float lip = 0.0f;
				float crease = 0.0f;
				float dark;

				if (t > 0.1f && t < 0.92f)
				{
					// (over the edge: a pale lip; past it, under: a crease)
					lip += clampf(1.0f - fabsf(edge_a + 0.05f) / 0.05f, 0.0f, 1.0f) * 0.75f;
					crease += clampf(1.0f - fabsf(edge_a - 0.04f) / 0.06f, 0.0f, 1.0f);
				}
				if (across > 0.15f)
				{
					lip += clampf(1.0f - fabsf(edge_b + 0.06f) / 0.06f, 0.0f, 1.0f) * 0.45f * smooth_step(0.15f, 0.35f, across);
					crease += clampf(1.0f - fabsf(edge_b - 0.05f) / 0.07f, 0.0f, 1.0f) * 0.8f * smooth_step(0.15f, 0.35f, across);
				}
				dark = (1.0f - smooth_step(0.0f, 0.25f, t)) * 0.55f + smooth_step(0.8f, 1.0f, t) * 0.45f + crease * 0.85f + inner * 0.4f;
				for (int k = 0; k < 3; k++)
				{
					float color = mixf(bud_color[k], bud_red[k], smooth_step(0.4f, 0.9f, t) * 0.6f + (streak - 0.5f) * 0.5f);

					color = mixf(color, bud_lip[k], clampf(lip, 0.0f, 1.0f));
					color = mixf(color, bud_dark[k], clampf(dark, 0.0f, 1.0f));
					color *= round * (0.88f + 0.24f * streak) * (0.85f + 0.3f * grain) * (0.75f + 0.5f * blotch) * shade;
					color = mixf(color, bud_dark[k], smooth_step(0.68f, 0.78f, speck) * 0.6f);
					color = mixf(color, bud_lip[k], (1.0f - smooth_step(0.22f, 0.3f, speck)) * 0.5f);
					pixel[k] = color * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// A stem's own marks along a quadratic curve from a to b over c, radius
// ra .. rb: small pale lenticels drawn out along it, fine dark streaks,
// now and then a pale fleck of old bark; drawn over the stem, under what
// comes after
static void stem_marks(canvas_t *canvas, random_t *random, float ax, float ay, float cx, float cy, float bx, float by, float ra, float rb,
	int count)
{
	paint_t lenticel = { .dark = { 0.58f, 0.52f, 0.40f }, .light = { 0.72f, 0.66f, 0.50f }, .tip = { 0.70f, 0.64f, 0.48f }, .tip_from = 1.0f };
	paint_t streak = { .dark = { 0.14f, 0.09f, 0.06f }, .light = { 0.22f, 0.15f, 0.10f }, .tip = { 0.20f, 0.14f, 0.09f }, .tip_from = 1.0f };

	for (int i = 0; i < count; i++)
	{
		float t = random_range(random, 0.03f, 0.97f);
		float u = 1.0f - t;
		float x = u * u * ax + 2.0f * u * t * cx + t * t * bx;
		float y = u * u * ay + 2.0f * u * t * cy + t * t * by;
		float dx = 2.0f * u * (cx - ax) + 2.0f * t * (bx - cx);
		float dy = 2.0f * u * (cy - ay) + 2.0f * t * (by - cy);
		float d = sqrtf(dx * dx + dy * dy);
		float radius = mixf(ra, rb, t);
		float off = random_range(random, -0.65f, 0.65f) * radius;
		float length = radius * random_range(random, 0.5f, 1.2f);
		bool dark = random_float(random) < 0.45f;

		if (d < 1e-6f)
		{
			continue;
		}
		dx /= d;
		dy /= d;
		x += -dy * off;
		y += dx * off;
		draw_segment(canvas, x - dx * length * 0.5f, y - dy * length * 0.5f, radius * (dark ? 0.08f : 0.14f), x + dx * length * 0.5f,
			y + dy * length * 0.5f, radius * (dark ? 0.06f : 0.1f), 0.0f, 1.0f, dark ? &streak : &lenticel);
	}
}

// A shoot's leaves: alternate, out each side in turn, the lower ones
// longer, those at the tip small, young and close; turned this way and
// that (some seen edge on). first_side: the first leaf's side (-1 left, 1
// right, 0 either); gives the side the next one would go
static float draw_shoot_leaves(canvas_t *canvas, random_t *random, float ax, float ay, float cx, float cy, float bx, float by, float ra,
	float rb, float from, int count, float length, float behind_chance, float first_side, const oval_leaf_paint_t *paint)
{
	float side = first_side != 0.0f ? first_side : random_float(random) < 0.5f ? -1.0f : 1.0f;

	// (with depths: the shoot's points kept, leaves kept off them)
	for (int i = 0; i <= 10 && behind_chance > 0.0f && wood_sample_count < WOOD_SAMPLES_SIZE; i++)
	{
		float heading;

		quadratic_at(ax, ay, cx, cy, bx, by, from + (1.0f - from) * (float)i / 10.0f, &wood_samples[wood_sample_count][0],
			&wood_samples[wood_sample_count][1], &heading);
		wood_sample_count++;
	}

	for (int i = 0; i < count; i++)
	{
		// (closer towards the tip: the last ones bunched round it)
		float f = ((float)i + random_range(random, -0.25f, 0.25f)) / (float)count;
		float t = from + (1.0f - from) * clampf(1.0f - (1.0f - f) * (1.0f - f) * 0.85f - 0.15f * (1.0f - f), 0.0f, 1.0f);
		float tip = clampf((t - 0.8f) / 0.2f, 0.0f, 1.0f);
		float x;
		float y;
		float heading;
		float out = random_range(random, 0.45f, 0.9f) * mixf(1.0f, 0.6f, tip);
		float leaf_length = length * random_range(random, 0.8f, 1.15f) * mixf(1.0f, 0.6f, tip * tip);
		// (now and then one turned over: its pale underside, seen edge on)
		bool over = random_float(random) < 0.2f;
		float seen = over ? random_range(random, 0.45f, 0.7f) : random_range(random, 0.78f, 1.0f);

		quadratic_at(ax, ay, cx, cy, bx, by, fminf(t, 1.0f), &x, &y, &heading);
		// (its stalk from the shoot's side, not from its middle: ra .. rb
		// the shoot's radius)
		{
			float stem_radius = mixf(ra, rb, fminf(t, 1.0f)) * 0.85f;

			x += sinf(heading + side * out) * stem_radius;
			y -= cosf(heading + side * out) * stem_radius;
		}
		queue_oval_leaf(canvas, x, y, heading + side * out, leaf_length, leaf_length * random_range(random, 0.26f, 0.31f),
			-side * random_range(random, -0.15f, 0.45f), seen, tip * 0.8f, random_range(random, 0.85f, 1.18f),
			over ? random_range(random, 0.5f, 0.8f) : 0.0f, paint,
			behind_chance > 0.0f ? (random_float(random) < behind_chance ? -1.0f : 1.0f) * random_range(random, 0.15f, 1.0f) : 0.0f);
		// (with depths: a little bud in its axil, between its stalk and
		// the shoot, leaning out with it)
		if (behind_chance > 0.0f && leaf_queue_count > 0)
		{
			leaf_queue[leaf_queue_count - 1].bud_angle = heading + side * out * 0.4f;
			leaf_queue[leaf_queue_count - 1].bud_length = length * random_range(random, 0.05f, 0.07f) * mixf(1.0f, 0.6f, tip);
		}
		side = -side;
	}
	return side;
}

static void draw_cranberry(canvas_t *canvas, random_t *random, bool with_berries)
{
	// (lingonberry's: dark glossy green, a pale midrib, the rim rolled
	// under darker; the young leaves lighter, yellower)
	oval_leaf_paint_t leaf = {
		.blade = { 0.13f, 0.29f, 0.11f }, .midrib = { 0.34f, 0.46f, 0.17f }, .rim = { 0.08f, 0.19f, 0.07f },
		.young = { 0.36f, 0.52f, 0.18f }, .under = { 0.46f, 0.56f, 0.30f }, .mottle = 0.35f,
	};
	paint_t bark = { .dark = { 0.24f, 0.17f, 0.11f }, .light = { 0.50f, 0.38f, 0.26f }, .tip = { 0.42f, 0.28f, 0.14f }, .tip_from = 0.6f,
		.rough = 0.9f, .bumps = 0.6f };
	paint_t young_stem = { .dark = { 0.26f, 0.15f, 0.09f }, .light = { 0.52f, 0.36f, 0.22f }, .tip = { 0.40f, 0.42f, 0.16f }, .tip_from = 0.75f,
		.rough = 0.7f, .bumps = 0.5f };
	paint_t stalk = { .dark = { 0.24f, 0.11f, 0.07f }, .light = { 0.44f, 0.24f, 0.15f }, .tip = { 0.40f, 0.18f, 0.12f }, .tip_from = 0.8f,
		.rough = 0.4f };
	float berry_color[3] = { 0.86f, 0.22f, 0.22f };
	float berry_rim[3] = { 0.58f, 0.08f, 0.15f };
	float lean = random_range(random, -0.08f, 0.08f);
	// The stem: from the foot up, woody below, the young shoot above
	float ax = 0.5f;
	float ay = canvas->tall - 0.03f;
	float bx = 0.5f + lean * 2.0f + random_range(random, -0.05f, 0.05f);
	float by = 0.18f;
	float cx = 0.5f + random_range(random, -0.12f, 0.12f);
	float cy = (ay + by) * 0.5f;
	// (the leaves-only twig, on its plant's own branches: leafy from its foot)
	float wood_t = with_berries ? random_range(random, 0.2f, 0.26f) : random_range(random, 0.03f, 0.05f);
	float mx;
	float my;
	float heading;
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	quadratic_at(ax, ay, cx, cy, bx, by, wood_t, &mx, &my, &heading);
	// (the old wood in a few crooked pieces, a knob at each joint: last
	// years' growth)
	{
		const int pieces = 2;
		float last_x = ax;
		float last_y = ay;

		for (int p = 1; p <= pieces; p++)
		{
			float f = (float)p / (float)pieces;
			float x = mixf(ax, mx, f) + (p < pieces ? random_range(random, -0.035f, 0.035f) : 0.0f);
			float y = mixf(ay, my, f);
			float r0 = mixf(0.034f, 0.026f, (float)(p - 1) / (float)pieces);
			float r1 = mixf(0.034f, 0.026f, f);

			draw_curve(canvas, last_x, last_y, (last_x + x) * 0.5f + random_range(random, -0.012f, 0.012f), (last_y + y) * 0.5f, x, y, r0, r1, &bark);
			if (p < pieces)
			{
				draw_segment(canvas, x, y - 0.012f, r1 * 1.35f, x, y + 0.012f, r1 * 1.35f, 0.0f, 1.0f, &bark);
				// (a stub of a shoot that fell, now and then)
				if (random_float(random) < 0.5f)
				{
					float stub_side = random_float(random) < 0.5f ? -1.0f : 1.0f;

					draw_segment(canvas, x, y, r1 * 0.8f, x + stub_side * 0.035f, y - 0.025f, r1 * 0.5f, 0.0f, 1.0f, &bark);
				}
			}
			last_x = x;
			last_y = y;
		}
	}
	// The young stem, bowed (its bow where its leaves go too)
	float young_cx = (mx + bx) * 0.5f + (cx - 0.5f) * 0.4f + random_range(random, -0.07f, 0.07f);
	float young_cy = (my + by) * 0.5f;

	draw_curve(canvas, mx, my, young_cx, young_cy, bx, by, 0.025f, 0.011f, &young_stem);
	// A side shoot out of the young part, the other way from the berries,
	// and now and then a second, higher, on the berries' side; each bowed
	// its own way. Their wood first, then their leaves over all of it
	{
		float shoot_points[2][6];
		int shoot_leaves[2];
		float shoot_leaf_length[2];
		int shoot_count = random_float(random) < 0.7f ? 2 : 1;

		for (int k = 0; k < shoot_count; k++)
		{
			float t = k == 0 ? random_range(random, 0.15f, 0.3f) : random_range(random, 0.5f, 0.62f);
			float out = (k == 0 ? side : -side) * (k == 0 ? random_range(random, 0.55f, 0.75f) : random_range(random, 0.5f, 0.7f));
			float shoot_length = k == 0 ? random_range(random, 0.38f, 0.48f) : random_range(random, 0.26f, 0.34f);
			float bow = random_range(random, -0.3f, 0.3f) * shoot_length;
			float sx;
			float sy;
			float *point = shoot_points[k];

			quadratic_at(mx, my, young_cx, young_cy, bx, by, t, &sx, &sy, &heading);
			point[0] = sx;
			point[1] = sy;
			point[4] = sx + sinf(heading + out) * shoot_length;
			point[5] = sy - cosf(heading + out) * shoot_length;
			point[2] = sx + sinf(heading + out * 1.3f) * shoot_length * 0.5f + cosf(heading + out) * bow;
			point[3] = sy - cosf(heading + out * 1.3f) * shoot_length * 0.5f + sinf(heading + out) * bow;
			shoot_leaves[k] = k == 0 ? 10 : 7;
			shoot_leaf_length[k] = k == 0 ? 0.2f : 0.18f;
			draw_curve(canvas, point[0], point[1], point[2], point[3], point[4], point[5], 0.014f, 0.0075f, &young_stem);
		}
		for (int k = 0; k < shoot_count; k++)
		{
			const float *point = shoot_points[k];

			draw_shoot_leaves(canvas, random, point[0], point[1], point[2], point[3], point[4], point[5], 0.014f, 0.0075f, 0.12f, shoot_leaves[k], 0.0f, 0.0f,
				shoot_leaf_length[k], &leaf);
		}
	}
	// The stem's leaves, on its young part
	draw_shoot_leaves(canvas, random, mx, my, young_cx, young_cy, bx, by, 0.025f, 0.011f, 0.02f, 19, 0.24f, 0.0f, 0.0f, &leaf);
	flush_oval_leaves(canvas, NULL);
	// The berries: two or three hanging off a short stalk out of the stem,
	// on the side away from the shoot
	if (random_float(random) < 0.85f && with_berries)
	{
		// (anywhere from low on the young shoot to near its tip)
		float t = random_range(random, 0.08f, 0.72f);
		float nx;
		float ny;
		int berries = 2 + (random_float(random) < 0.5f ? 1 : 0);
		float out = -side;
		float base_x;
		float base_y;

		quadratic_at(mx, my, young_cx, young_cy, bx, by, t, &nx, &ny, &heading);
		base_x = nx + out * 0.1f;
		base_y = ny + 0.02f;
		draw_curve(canvas, nx, ny, nx + out * 0.06f, ny - 0.015f, base_x, base_y, 0.008f, 0.006f, &stalk);
		// (each its own way down off the stalk's end, bunched: the first
		// out, the next under it and in, the third further out; the
		// stalks first, the berries over them)
		float berry_x[3];
		float berry_y[3];
		float berry_radius[3];
		float berry_tint[3];

		for (int b = 0; b < berries; b++)
		{
			berry_radius[b] = random_range(random, 0.1f, 0.12f);
			berry_x[b] = base_x + out * (0.04f + (b == 1 ? 0.03f : (float)b * 0.05f)) + random_range(random, -0.015f, 0.015f);
			berry_y[b] = base_y + 0.1f + (float)b * 0.12f * (b == 2 ? 0.55f : 1.0f) + random_range(random, -0.01f, 0.01f);
			berry_tint[b] = random_range(random, -0.25f, 0.15f);
			{
				float dx = berry_x[b] - base_x;
				float dy = berry_y[b] - base_y;
				float d = sqrtf(dx * dx + dy * dy);

				draw_curve(canvas, base_x, base_y, base_x + dx * 0.4f, base_y + dy * 0.3f, berry_x[b] - dx / d * berry_radius[b] * 0.9f,
					berry_y[b] - dy / d * berry_radius[b] * 0.9f, 0.0055f, 0.0045f, &stalk);
			}
		}
		for (int b = berries - 1; b >= 0; b--)
		{
			float dx = berry_x[b] - base_x;
			float dy = berry_y[b] - base_y;
			float d = sqrtf(dx * dx + dy * dy);
			float color_here[3] = { berry_color[0] * (1.0f + berry_tint[b]), berry_color[1] * (1.0f + 2.0f * berry_tint[b]), berry_color[2] };

			draw_berry(canvas, berry_x[b], berry_y[b], berry_radius[b], dx / d, dy / d, color_here, berry_rim, random_range(random, 0.88f, 1.08f));
		}
	}
}

// A blueberry's leafy twig (leaves only: the fruit the grower's round
// ones): a brownish green stem, red brown buds at its joints, side shoots
// out of it alternately, the lower longer; elliptic leaves drawn to a
// point, fresh mid green, their veins showing, alternate along each shoot
static void draw_blueberry_leaves(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.22f, 0.40f, 0.18f }, .midrib = { 0.68f, 0.76f, 0.48f }, .rim = { 0.15f, 0.30f, 0.12f },
		.young = { 0.34f, 0.50f, 0.18f }, .under = { 0.44f, 0.54f, 0.32f }, .mottle = 0.3f, .pointed = 1.0f, .veins = 0.4f,
		.widest = 0.5f, .slender = 0.88f, .smooth = 1.0f, .matte = 1.0f, .stalk = 0.009f,
		.net = 1.0f,
	};
	paint_t stem = { .dark = { 0.24f, 0.17f, 0.10f }, .light = { 0.50f, 0.40f, 0.24f }, .tip = { 0.36f, 0.42f, 0.18f }, .tip_from = 0.55f,
		.rough = 0.7f, .bumps = 0.6f };
	paint_t young_stem = { .dark = { 0.24f, 0.28f, 0.11f }, .light = { 0.42f, 0.50f, 0.22f }, .tip = { 0.40f, 0.52f, 0.20f }, .tip_from = 0.3f,
		.rough = 0.3f, .bumps = 0.3f };
	paint_t shoot_stem = { .dark = { 0.26f, 0.22f, 0.10f }, .light = { 0.48f, 0.46f, 0.22f }, .tip = { 0.36f, 0.44f, 0.16f }, .tip_from = 0.4f,
		.rough = 0.5f, .bumps = 0.4f };
	float ax = 0.5f;
	float ay = canvas->tall - 0.03f;
	float bx = 0.5f + random_range(random, -0.12f, 0.12f);
	float by = 0.36f;
	float cx = 0.5f + random_range(random, -0.18f, 0.18f);
	float cy = (ay + by) * 0.5f;
	int shoots = 3;
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	float heading;
	// (the wood drawn on its own layer: some leaves go behind it)
	canvas_t wood = *canvas;

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}

	// The side shoots, alternately, the lower longer, out and up; a bud at
	// each joint. All the wood first, then the leaves over it (a shoot
	// drawn after another's leaves crossed over them)
	float shoot_points[4][6];
	int leaf_counts[4];

	for (int i = 0; i < shoots; i++)
	{
		float t = 0.07f + 0.55f * ((float)i + random_range(random, 0.0f, 0.4f)) / (float)shoots;
		float sx;
		float sy;
		float out = side * random_range(random, 0.55f, 0.8f);
		float shoot_length = random_range(random, 0.38f, 0.48f) * (1.0f - 0.45f * t);
		float bow = random_range(random, -0.3f, 0.3f) * shoot_length;
		float *point = shoot_points[i];

		quadratic_at(ax, ay, cx, cy, bx, by, t, &sx, &sy, &heading);
		// (the stem bent at the node, away from the shoot)
		sx -= side * random_range(random, 0.015f, 0.035f);
		point[0] = sx;
		point[1] = sy;
		point[2] = sx + sinf(heading + out * 1.25f) * shoot_length * 0.5f + cosf(heading + out) * bow;
		point[3] = sy - cosf(heading + out * 1.25f) * shoot_length * 0.5f + sinf(heading + out) * bow;
		point[4] = sx + sinf(heading + out) * shoot_length;
		point[5] = sy - cosf(heading + out) * shoot_length;
		leaf_counts[i] = 3 + (int)(random_float(random) * 2.99f);
		draw_curve(&wood, point[0], point[1], point[2], point[3], point[4], point[5], 0.014f, 0.006f, &shoot_stem);
		stem_marks(&wood, random, point[0], point[1], point[2], point[3], point[4], point[5], 0.014f, 0.006f, 10);
		// (a bud in the shoot's angle, another at its tip)
		draw_bud(&wood, sx + sinf(heading + out * 0.45f) * 0.012f, sy - cosf(heading + out * 0.45f) * 0.012f, heading + out * 0.45f,
			random_range(random, 0.06f, 0.075f), random_range(random, 0.85f, 1.1f));
		draw_bud(&wood, point[4], point[5], heading + out * 0.8f, random_range(random, 0.05f, 0.065f), random_range(random, 0.85f, 1.1f));
		side = -side;
	}
	// The stem: from node to node, bent a little at each, away from the
	// shoot out of it (drawn now: the leaves still to come over it); its
	// last piece kept, its own leaves go along it
	float top_piece[11];

	{
		float last_x = ax;
		float last_y = ay;

		for (int i = 0; i <= shoots; i++)
		{
			float x = i < shoots ? shoot_points[i][0] : bx;
			float y = i < shoots ? shoot_points[i][1] : by;
			float r0 = mixf(0.028f, 0.01f, (ay - last_y) / (ay - by));
			float r1 = mixf(0.028f, 0.01f, (ay - y) / (ay - by));

			float mid_x = (last_x + x) * 0.5f + random_range(random, -0.02f, 0.02f);

			if (i == shoots)
			{
				// (the last piece: a twist in its middle, a node there, and
				// greener past it, young)
				float twist_x = (last_x + x) * 0.5f + side * random_range(random, 0.04f, 0.06f);
				float twist_y = (last_y + y) * 0.5f;
				float r_mid = (r0 + r1) * 0.5f;

				draw_curve(&wood, last_x, last_y, (last_x + twist_x) * 0.5f - side * 0.01f, (last_y + twist_y) * 0.5f, twist_x, twist_y, r0, r_mid,
					&stem);
				stem_marks(&wood, random, last_x, last_y, (last_x + twist_x) * 0.5f, (last_y + twist_y) * 0.5f, twist_x, twist_y, r0, r_mid, 7);
				draw_curve(&wood, twist_x, twist_y, (twist_x + x) * 0.5f + side * 0.012f, (twist_y + y) * 0.5f, x, y, r_mid, r1, &young_stem);
				draw_segment(&wood, twist_x, twist_y + r_mid * 0.5f, r_mid * 1.15f, twist_x, twist_y - r_mid * 0.5f, r_mid * 1.1f, 0.4f, 0.6f,
					&stem);
				top_piece[0] = last_x;
				top_piece[1] = last_y;
				top_piece[2] = twist_x;
				top_piece[3] = twist_y;
				top_piece[4] = x;
				top_piece[5] = y;
				top_piece[6] = r0;
				top_piece[7] = r_mid;
				top_piece[8] = (twist_x + x) * 0.5f + side * 0.012f;
				top_piece[9] = (twist_y + y) * 0.5f;
				top_piece[10] = r1;
				break;
			}
			draw_curve(&wood, last_x, last_y, mid_x, (last_y + y) * 0.5f, x, y, r0, r1, &stem);
			stem_marks(&wood, random, last_x, last_y, mid_x, (last_y + y) * 0.5f, x, y, r0, r1, 14);
			// (the node: a little swollen, a leaf's scar under it)
			if (i < shoots)
			{
				draw_segment(&wood, x, y + r1 * 0.6f, r1 * 1.25f, x, y - r1 * 0.6f, r1 * 1.15f, 0.4f, 0.6f, &stem);
			}
			last_x = x;
			last_y = y;
		}
	}
	draw_bud(&wood, bx, by, 0.0f, 0.065f, 1.0f);
	for (int i = 0; i < shoots; i++)
	{
		const float *point = shoot_points[i];

		draw_shoot_leaves(canvas, random, point[0], point[1], point[2], point[3], point[4], point[5], 0.014f, 0.006f, 0.2f, leaf_counts[i], 0.36f,
			0.4f, 0.0f, &leaf);
	}
	// The stem's own leaves, along its last piece (past its last shoot)
	// (each half of it, the twist between them)
	// (one side then the other, on across the twist: no two at one place
	// on one side)
	{
		float next_side = draw_shoot_leaves(canvas, random, top_piece[0], top_piece[1], (top_piece[0] + top_piece[2]) * 0.5f,
			(top_piece[1] + top_piece[3]) * 0.5f, top_piece[2], top_piece[3], top_piece[6], top_piece[7], 0.15f, 2, 0.4f, 0.4f, 0.0f, &leaf);

		draw_shoot_leaves(canvas, random, top_piece[2], top_piece[3], top_piece[8], top_piece[9], top_piece[4], top_piece[5], top_piece[7],
			top_piece[10], 0.3f, 4, 0.36f, 0.4f, next_side, &leaf);
	}
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// --- Beech -----------------------------------------------------------------------------

// A beech's twig (Fagus sylvatica), a flat spray: a thin zigzag shoot, gray
// brown, bent at each node; a leaf at each node, alternately left and
// right, all spread flat in the one plane (as a beech's sprays lie, layered
// to the light); side shoots the same, shorter; long slender pointed buds
// in the leaves' angles and at the tips. The leaves oval, pointed, their
// rims a little wavy, seven or so pairs of straight parallel side veins
// sunk in them; fresh glossy green, paler beneath
static void beech_shoot(canvas_t *canvas, canvas_t *wood, random_t *random, float x, float y, float angle, int nodes, float length, float ra, float rb,
	float leaf_size, const paint_t *stem, const oval_leaf_paint_t *leaf, int depth)
{
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	float piece = length / (float)nodes;

	for (int i = 0; i < nodes; i++)
	{
		float t0 = (float)i / (float)nodes;
		float t1 = (float)(i + 1) / (float)nodes;
		// (the zigzag: each piece bent away from the leaf at its node)
		float heading = angle - side * random_range(random, 0.08f, 0.18f);
		float nx = x + sinf(heading) * piece;
		float ny = y - cosf(heading) * piece;
		float leaf_angle = heading + side * random_range(random, 0.75f, 1.15f);
		float size = leaf_size * random_range(random, 0.85f, 1.1f) * (1.0f - 0.3f * t1) * (i == nodes - 1 ? 0.8f : 1.0f);

		draw_curve(wood, x, y, (x + nx) * 0.5f, (y + ny) * 0.5f, nx, ny, mixf(ra, rb, t0), mixf(ra, rb, t1), stem);
		// (its leaf: flat in the spray, a short stalk)
		queue_oval_leaf(canvas, nx, ny, leaf_angle, size, size * random_range(random, 0.3f, 0.36f), random_range(random, -0.12f, 0.12f),
			random_range(random, 0.75f, 1.0f), t1 * t1 * 0.6f, random_range(random, 0.9f, 1.08f), random_float(random) < 0.08f ? 1.0f : 0.0f, leaf, 0.0f);
		// (a bud in its angle)
		draw_bud(wood, nx + sinf(heading + side * 0.4f) * 0.01f, ny - cosf(heading + side * 0.4f) * 0.01f, heading + side * 0.4f,
			random_range(random, 0.05f, 0.065f), random_range(random, 0.85f, 1.1f));
		// (a side shoot out of some nodes, low down, flat in the spray too)
		if (depth == 0 && i >= 1 && i < nodes - 2 && random_float(random) < 0.55f)
		{
			beech_shoot(canvas, wood, random, nx, ny, heading + side * random_range(random, 0.5f, 0.8f), 3 + (int)(random_float(random) * 2.0f),
				length * random_range(random, 0.35f, 0.5f), mixf(ra, rb, t1) * 0.7f, rb * 0.8f, leaf_size * 0.85f, stem, leaf, depth + 1);
		}
		x = nx;
		y = ny;
		angle = heading + side * random_range(random, 0.16f, 0.3f);
		side = -side;
	}
	// The tip's bud: long, slender, pointed
	draw_bud(wood, x, y, angle, random_range(random, 0.09f, 0.11f), random_range(random, 0.9f, 1.1f));
}

static void draw_beech_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.24f, 0.42f, 0.12f }, .midrib = { 0.48f, 0.60f, 0.24f }, .rim = { 0.18f, 0.32f, 0.08f },
		.young = { 0.40f, 0.58f, 0.16f }, .under = { 0.46f, 0.58f, 0.30f }, .mottle = 0.2f, .pointed = 0.6f, .veins = 0.8f,
		.widest = 0.45f, .slender = 1.0f, .smooth = 0.7f, .matte = 0.25f, .stalk = 0.05f, .net = 0.2f,
	};
	paint_t stem = { .dark = { 0.26f, 0.20f, 0.15f }, .light = { 0.52f, 0.44f, 0.36f }, .tip = { 0.46f, 0.36f, 0.26f }, .tip_from = 0.6f,
		.rough = 0.3f, .bumps = 0.3f };
	canvas_t wood = *canvas;

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	beech_shoot(canvas, &wood, random, 0.5f, canvas->tall - 0.03f, random_range(random, -0.1f, 0.1f), 7, canvas->tall - 0.3f, 0.022f, 0.008f, 0.42f,
		&stem, &leaf, 0);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// --- Oak -------------------------------------------------------------------------------

// A horse chestnut's leaf: from (x, y) its long stalk out at angle,
// stalk_length long, bowed by bend; at its end its leaflets in a fan,
// seven (or five), the middle one the biggest, the outer ones a little
// more than half as long; each an egg widest past two thirds, drawn to a
// short point, finely toothed, many straight side veins
static void chestnut_leaf(canvas_t *canvas, canvas_t *wood, random_t *random, float x, float y, float angle, float stalk_length, float bend,
	float leaflet_length, const paint_t *stalk, const oval_leaf_paint_t *leaf)
{
	int leaflets = random_float(random) < 0.75f ? 7 : 5;
	float fan = random_range(random, 3.9f, 4.3f) * (leaflets == 7 ? 1.0f : 0.8f);
	float mid_angle;
	float hx;
	float hy;
	float cx;
	float cy;

	// (kept on the picture: turned up toward the middle, and smaller, as
	// far as needs)
	for (int turn = 0; turn < 8; turn++)
	{
		hx = x + sinf(angle + bend * 0.5f) * stalk_length;
		hy = y - cosf(angle + bend * 0.5f) * stalk_length;
		if (hx - leaflet_length * 0.95f > 0.02f && hx + leaflet_length * 0.95f < 0.98f && hy - leaflet_length > 0.02f)
		{
			break;
		}
		angle *= 0.75f;
		bend *= 0.75f;
		leaflet_length *= turn < 3 ? 0.96f : 1.0f;
	}
	mid_angle = angle + bend;
	cx = x + sinf(angle) * stalk_length * 0.5f;
	cy = y - cosf(angle) * stalk_length * 0.5f;

	draw_curve(wood, x, y, cx, cy, hx, hy, 0.009f, 0.006f, stalk);
	for (int i = 0; i < leaflets; i++)
	{
		float place = (float)i / (float)(leaflets - 1) - 0.5f;
		float leaflet_angle = mid_angle + place * fan + random_range(random, -0.06f, 0.06f);
		float size = leaflet_length * (1.0f - 0.85f * place * place * (leaflets == 7 ? 1.0f : 0.7f)) * random_range(random, 0.94f, 1.05f);

		// (narrower than they look at a glance: a wedge into the middle,
		// gaps between them there; each a little turned, seen narrower)
		queue_oval_leaf(canvas, hx, hy, leaflet_angle, size, size * random_range(random, 0.25f, 0.28f), random_range(random, -0.12f, 0.12f),
			random_range(random, 0.7f, 1.0f), 0.0f, random_range(random, 0.9f, 1.07f), random_float(random) < 0.06f ? 1.0f : 0.0f, leaf, 0.0f);
	}
}

// A horse chestnut's shoot: from (x, y) heading at angle (0 up), length
// long, bending by bend over it, radius ra at its foot rb at its tip; a
// lone leaf (its pair behind the shoot) part way up if lone is set, out
// to one side; at its tip a pair out to its sides and its big sticky bud
static void chestnut_shoot(canvas_t *canvas, canvas_t *wood, random_t *random, float x, float y, float angle, float length, float bend, float ra,
	float rb, bool lone, float leaflet, const paint_t *stem, const paint_t *stalk, const oval_leaf_paint_t *leaf)
{
	const int pieces = 6;
	float px[7];
	float py[7];
	float lone_side = hash_unit((int)(x * 10007.0f), (int)(length * 7919.0f)) < 0.5f ? -1.0f : 1.0f;

	px[0] = x;
	py[0] = y;
	for (int i = 1; i <= pieces; i++)
	{
		float way = angle + bend * ((float)i - 0.5f) / (float)pieces;

		px[i] = px[i - 1] + sinf(way) * length / (float)pieces;
		py[i] = py[i - 1] - cosf(way) * length / (float)pieces;
	}
	for (int i = 0; i < pieces; i++)
	{
		float way = angle + bend * (float)i / (float)pieces;

		draw_curve(wood, px[i], py[i], px[i] + sinf(way) * length / (float)pieces * 0.5f, py[i] - cosf(way) * length / (float)pieces * 0.5f,
			px[i + 1], py[i + 1], mixf(ra, rb, (float)i / (float)pieces), mixf(ra, rb, (float)(i + 1) / (float)pieces), stem);
	}
	// (lone leaves up it, their pairs behind: two on a long one, by turns
	// each side, one on a short one)
	for (int i = 0; i < (lone ? 2 : 1); i++)
	{
		int at = lone ? (i == 0 ? 2 : 4) : 3;
		float way = angle + bend * (float)at / (float)pieces;
		float side = i == 0 ? lone_side : -lone_side;

		chestnut_leaf(canvas, wood, random, px[at], py[at], way + side * random_range(random, 0.85f, 1.05f), leaflet * random_range(random, 0.45f, 0.55f),
			side * random_range(random, 0.1f, 0.25f), leaflet * random_range(random, 0.92f, 1.0f), stalk, leaf);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		float way = angle + bend;

		chestnut_leaf(canvas, wood, random, px[pieces], py[pieces], way + (float)side * random_range(random, 0.6f, 0.85f),
			leaflet * random_range(random, 0.45f, 0.55f), (float)side * random_range(random, 0.1f, 0.2f), leaflet * random_range(random, 0.85f, 0.95f), stalk,
			leaf);
	}
	draw_bud(wood, px[pieces], py[pieces], angle + bend, ra * 2.2f, 1.0f);
}

// A horse chestnut's twig: a stout main shoot, gray brown, and two side
// shoots off it, one each side; its leaves in pairs across from each
// other, each a hand of five or seven toothed leaflets on a long stalk; a
// pair at each shoot's tip round its big sticky bud, a lone one (its pair
// behind) part way up some
static void draw_chestnut_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.24f, 0.42f, 0.10f }, .midrib = { 0.52f, 0.62f, 0.26f }, .rim = { 0.18f, 0.32f, 0.07f },
		.young = { 0.36f, 0.56f, 0.14f }, .under = { 0.46f, 0.58f, 0.30f }, .mottle = 0.25f, .pointed = 0.85f, .veins = 0.4f,
		.widest = 0.72f, .slender = 1.0f, .smooth = 0.65f, .matte = 0.35f, .stalk = 0.08f, .net = 0.1f, .teeth = 55.0f, .teeth_depth = 0.035f,
	};
	paint_t stem = { .dark = { 0.26f, 0.21f, 0.16f }, .light = { 0.50f, 0.42f, 0.33f }, .tip = { 0.44f, 0.36f, 0.26f }, .tip_from = 0.6f,
		.rough = 0.35f, .bumps = 0.3f };
	paint_t stalk = { .dark = { 0.30f, 0.36f, 0.16f }, .light = { 0.52f, 0.60f, 0.30f }, .tip = { 0.48f, 0.56f, 0.26f }, .tip_from = 0.7f,
		.rough = 0.1f, .bumps = 0.05f };
	canvas_t wood = *canvas;
	float foot_y = canvas->tall - 0.03f;
	float leaflet = random_range(random, 0.21f, 0.23f);
	float main_length = foot_y - leaflet * 1.5f - 0.05f;
	float main_bend = random_range(random, 0.1f, 0.22f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float main_angle = -main_bend * 0.5f;
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	// The two side shoots, off the main one, one each side, under it
	for (int i = 0; i < 2; i++)
	{
		float along = i == 0 ? random_range(random, 0.1f, 0.16f) : random_range(random, 0.32f, 0.4f);
		float side = i == 0 ? first_side : -first_side;
		float way_there = main_angle + main_bend * along;
		float sx = 0.5f;
		float sy = foot_y;

		for (int k = 0; k < 16; k++)
		{
			float step_way = main_angle + main_bend * ((float)k + 0.5f) / 16.0f * along;

			sx += sinf(step_way) * main_length * along / 16.0f;
			sy -= cosf(step_way) * main_length * along / 16.0f;
		}
		{
			float shoot_angle = way_there + side * random_range(random, 0.55f, 0.75f);
			float shoot_length = main_length * random_range(random, 0.42f, 0.5f);
			float shoot_bend = -side * random_range(random, 0.2f, 0.4f);

			// (its tip not out near the picture's side: its leaves would
			// have no room there)
			for (int turn = 0; turn < 8 && fabsf(sx + sinf(shoot_angle + shoot_bend * 0.5f) * shoot_length - 0.5f) > 0.5f - leaflet * 1.6f; turn++)
			{
				shoot_angle = way_there + (shoot_angle - way_there) * 0.8f;
			}
			chestnut_shoot(canvas, &wood, random, sx, sy, shoot_angle, shoot_length, shoot_bend, 0.013f, 0.009f, i == 0, leaflet * 0.95f, &stem, &stalk, &leaf);
		}
	}
	chestnut_shoot(canvas, &wood, random, 0.5f, foot_y, main_angle, main_length, main_bend, 0.02f, 0.012f, true, leaflet, &stem, &stalk, &leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// An oak's shoot: from (x, y) heading at angle (0 up), length long,
// bending by bend (radians, over all of it), radius ra at its foot rb at
// its tip; side_leaves leaves along it by turns, from start of the way on,
// and one at its tip, each about leaf_size long, kept on the picture
static void oak_shoot(canvas_t *canvas, canvas_t *wood, random_t *random, float x, float y, float angle, float length, float bend, float ra, float rb,
	int side_leaves, float start, float leaf_size, float leaf_width, float yellow_chance, float out_angle, const paint_t *stem, const oval_leaf_paint_t *leaf)
{
	const int pieces = 8;
	float px[9];
	float py[9];
	float heading[9];
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	// The shoot: its points, the way turning evenly along it
	px[0] = x;
	py[0] = y;
	heading[0] = angle;
	for (int i = 1; i <= pieces; i++)
	{
		float way = angle + bend * ((float)i - 0.5f) / (float)pieces;

		px[i] = px[i - 1] + sinf(way) * length / (float)pieces;
		py[i] = py[i - 1] - cosf(way) * length / (float)pieces;
		heading[i] = angle + bend * (float)i / (float)pieces;
	}
	for (int i = 0; i < pieces; i++)
	{
		float s0 = (float)i / (float)pieces;
		float s1 = (float)(i + 1) / (float)pieces;
		// (through the middle of the turn: smooth from piece to piece)
		float mx = px[i] + sinf(heading[i]) * length / (float)pieces * 0.5f;
		float my = py[i] - cosf(heading[i]) * length / (float)pieces * 0.5f;

		draw_curve(wood, px[i], py[i], mx, my, px[i + 1], py[i + 1], mixf(ra, rb, s0), mixf(ra, rb, s1), stem);
	}
	// The leaves: by turns each side, and one at the tip
	for (int i = 0; i <= side_leaves * 2; i++)
	{
		bool tip = i == side_leaves * 2;
		float along = tip ? 1.0f : mixf(start, 0.9f, (float)i / (float)(side_leaves * 2 - 1 > 0 ? side_leaves * 2 - 1 : 1)) + random_range(random, -0.02f, 0.02f);
		float place = along * (float)pieces;
		int at = (int)fminf(place, (float)pieces - 0.001f);
		float within = place - (float)at;
		float lx = mixf(px[at], px[at + 1], within);
		float ly = mixf(py[at], py[at + 1], within);
		float way = angle + bend * along;
		float side = i % 2 == 0 ? first_side : -first_side;
		float leaf_angle = tip ? way + random_range(random, -0.1f, 0.1f) : way + side * (random_range(random, out_angle - 0.125f, out_angle + 0.125f) - 0.3f * along);
		float size = leaf_size * random_range(random, 0.88f, 1.08f);
		float reach_x = lx + sinf(leaf_angle) * size;
		float reach_y = ly - cosf(leaf_angle) * size;

		// (kept on the picture: turned toward the shoot's way, or smaller)
		for (int turn = 0; turn < 6 && (reach_x < 0.04f || reach_x > 0.96f || reach_y < 0.03f); turn++)
		{
			leaf_angle = mixf(leaf_angle, way, 0.35f);
			size *= 0.93f;
			reach_x = lx + sinf(leaf_angle) * size;
			reach_y = ly - cosf(leaf_angle) * size;
		}
		// (a few yellower: their young color, yellow on a linden)
		float young = yellow_chance > 0.0f && random_float(random) < yellow_chance ? random_range(random, 0.6f, 1.0f) : 0.0f;

		queue_oval_leaf(canvas, lx, ly, leaf_angle, size, size * random_range(random, leaf_width - 0.015f, leaf_width + 0.015f), random_range(random, -0.1f, 0.1f),
			random_range(random, 0.75f, 1.0f), young, random_range(random, 0.9f, 1.05f), random_float(random) < 0.08f ? 1.0f : 0.0f, leaf, 0.0f);
	}
	// (round buds at its tip)
	for (int i = 0; i < 2; i++)
	{
		draw_bud(wood, px[pieces], py[pieces], heading[pieces] + random_range(random, -0.6f, 0.6f), random_range(random, 0.025f, 0.035f),
			random_range(random, 0.85f, 1.05f));
	}
}

#define OAK_PIECES 7

// An oak's year's growth: its points, and which way it heads at its foot
// and by how much that turns over it
typedef struct
{
	float x[OAK_PIECES + 1];
	float y[OAK_PIECES + 1];
	float angle;
	float bend;
} oak_shoot_t;

// One from (x, y) heading at angle, length long, bending by bend, a little
// crooked at each leaf it has or had
static oak_shoot_t grow_oak_shoot(random_t *random, float x, float y, float angle, float length, float bend)
{
	oak_shoot_t shoot = { .angle = angle, .bend = bend };
	float crook = random_float(random) < 0.5f ? -1.0f : 1.0f;

	shoot.x[0] = x;
	shoot.y[0] = y;
	for (int i = 0; i < OAK_PIECES; i++)
	{
		float heading = angle + bend * ((float)i + 0.5f) / (float)OAK_PIECES + crook * random_range(random, 0.05f, 0.13f);

		crook = -crook;
		shoot.x[i + 1] = shoot.x[i] + sinf(heading) * length / (float)OAK_PIECES;
		shoot.y[i + 1] = shoot.y[i] - cosf(heading) * length / (float)OAK_PIECES;
	}
	return shoot;
}

// Where it is, along of its way (0 its foot, 1 its tip)
static void oak_shoot_point(const oak_shoot_t *shoot, float along, float *x, float *y)
{
	float place = clampf(along, 0.0f, 1.0f) * (float)OAK_PIECES;
	int at = (int)fminf(place, (float)OAK_PIECES - 0.001f);

	*x = mixf(shoot->x[at], shoot->x[at + 1], place - (float)at);
	*y = mixf(shoot->y[at], shoot->y[at + 1], place - (float)at);
}

// It drawn, radius ra at its foot, rb at its tip; along_count leaves along
// it by turns, and crowd crowded at its end, all round it (an oak's stand
// so), each about leaf_size long
static void draw_oak_year(canvas_t *canvas, canvas_t *wood, random_t *random, const oak_shoot_t *shoot, float ra, float rb,
	int along_count, int crowd, float leaf_size, const paint_t *stem, const oval_leaf_paint_t *leaves)
{
	float way = shoot->angle + shoot->bend;

	for (int i = 0; i < OAK_PIECES; i++)
	{
		draw_curve(wood, shoot->x[i], shoot->y[i], 0.5f * (shoot->x[i] + shoot->x[i + 1]), 0.5f * (shoot->y[i] + shoot->y[i + 1]),
			shoot->x[i + 1], shoot->y[i + 1], mixf(ra, rb, (float)i / (float)OAK_PIECES), mixf(ra, rb, (float)(i + 1) / (float)OAK_PIECES), stem);
	}
	for (int i = 0; i < along_count + crowd; i++)
	{
		bool in_crowd = i >= along_count;
		// (the crowd's: out to the sides first, the last of them on ahead)
		float share = in_crowd ? (crowd > 1 ? (float)(i - along_count) / (float)(crowd - 1) : 1.0f) : 0.0f;
		float place = in_crowd ? mixf(0.8f, 1.0f, share) : mixf(0.25f, 0.72f, along_count > 1 ? (float)i / (float)(along_count - 1) : 0.5f)
			+ random_range(random, -0.04f, 0.04f);
		float lx;
		float ly;
		float side = i % 2 == 0 ? 1.0f : -1.0f;
		float out = in_crowd ? mixf(1.45f, 0.12f, share) : random_range(random, 0.8f, 1.1f);
		float leaf_angle = (in_crowd ? way : shoot->angle + shoot->bend * place) + side * out + random_range(random, -0.14f, 0.14f);
		float size = leaf_size * random_range(random, 0.82f, 1.12f) * (in_crowd ? 1.0f : 0.92f);
		float ahead = in_crowd ? share : 0.0f;

		oak_shoot_point(shoot, place, &lx, &ly);
		// (kept on the picture: turned towards its middle, then smaller)
		for (int turn = 0; turn < 10; turn++)
		{
			float reach_x = lx + sinf(leaf_angle) * size;
			float reach_y = ly - cosf(leaf_angle) * size;

			if (reach_x > 0.025f && reach_x < 0.975f && reach_y > 0.02f && reach_y < canvas->tall - 0.02f)
			{
				break;
			}
			leaf_angle = mixf(leaf_angle, 0.0f, reach_x <= 0.025f || reach_x >= 0.975f ? 0.22f : 0.0f);
			size *= 0.95f;
		}
		queue_oval_leaf(canvas, lx, ly, leaf_angle, size, size * random_range(random, 0.27f, 0.315f), random_range(random, -0.35f, 0.35f),
			random_range(random, 0.72f, 1.0f), clampf(ahead * 0.5f + random_range(random, -0.2f, 0.35f), 0.0f, 1.0f), random_range(random, 0.86f, 1.08f),
			random_float(random) < 0.07f ? random_range(random, 0.5f, 0.9f) : 0.0f, &leaves[random_float(random) < 0.55f ? 0 : 1], 0.0f);
	}
	for (int i = 0; i < 3; i++)
	{
		draw_bud(wood, shoot->x[OAK_PIECES], shoot->y[OAK_PIECES], way + random_range(random, -0.7f, 0.7f), random_range(random, 0.018f, 0.026f), random_range(random, 0.85f, 1.05f));
	}
}

// An (English) oak's twig: a stout crooked shoot and others out of it by
// turns each side, all the way up the picture, each with its leaves crowded
// at its end; the picture full of them down to its short bare foot
static void draw_oak_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaves[OAK_LEAVES] = { {
		.blade = { 0.250f, 0.392f, 0.125f }, .midrib = { 0.52f, 0.61f, 0.32f }, .rim = { 0.19f, 0.31f, 0.10f },
		.young = { 0.35f, 0.48f, 0.165f }, .under = { 0.38f, 0.48f, 0.27f }, .mottle = 0.3f, .pointed = 0.0f, .veins = 0.55f,
		.widest = 0.6f, .slender = 1.0f, .smooth = 0.6f, .matte = 0.35f, .stalk = 0.04f, .net = 0.2f,
	} };
	paint_t stem = { .dark = { 0.26f, 0.21f, 0.15f }, .light = { 0.50f, 0.43f, 0.33f }, .tip = { 0.42f, 0.40f, 0.24f }, .tip_from = 0.55f,
		.rough = 0.45f, .bumps = 0.4f };
	canvas_t wood = *canvas;
	const int side_count = 6;
	float foot_y = canvas->tall - 0.02f;
	float leaf_size = random_range(random, 0.235f, 0.255f);
	float main_length = foot_y - leaf_size * 0.95f;
	float main_bend = random_range(random, 0.1f, 0.2f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	oak_shoot_t main_shoot;

	leaves[1] = leaves[0];
	for (int n = 0; n < OAK_LEAVES; n++)
	{
		leaves[n].outline = &oak_leaves()[n];
	}
	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	main_shoot = grow_oak_shoot(random, 0.5f, foot_y, -main_bend * 0.5f, main_length, main_bend);
	// (those out of its sides drawn first, under it)
	for (int i = 0; i < side_count; i++)
	{
		float along = mixf(0.08f, 0.8f, (float)i / (float)(side_count - 1)) + random_range(random, -0.02f, 0.02f);
		float side = i % 2 == 0 ? first_side : -first_side;
		float length = mixf(0.52f, 0.2f, along) * random_range(random, 0.92f, 1.08f);
		float angle = main_bend * (along - 0.5f) + side * random_range(random, 0.8f, 0.98f);
		oak_shoot_t shoot;
		float x;
		float y;

		oak_shoot_point(&main_shoot, along, &x, &y);
		shoot = grow_oak_shoot(random, x, y, angle, length, -side * random_range(random, 0.35f, 0.55f));
		draw_oak_year(canvas, &wood, random, &shoot, 0.0095f, 0.005f, 2, 6, leaf_size * 0.95f, &stem, leaves);
		// (the lower, longer ones with a short one of their own)
		if (i < 3)
		{
			oak_shoot_t small;

			oak_shoot_point(&shoot, 0.5f, &x, &y);
			small = grow_oak_shoot(random, x, y, shoot.angle + shoot.bend * 0.5f + side * 0.65f, length * 0.32f, -side * 0.3f);
			draw_oak_year(canvas, &wood, random, &small, 0.006f, 0.004f, 0, 4, leaf_size * 0.85f, &stem, leaves);
		}
	}
	draw_oak_year(canvas, &wood, random, &main_shoot, 0.016f, 0.006f, 4, 7, leaf_size, &stem, leaves);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// --- Linden ----------------------------------------------------------------------------

// A linden's shoot (grow_oak_shoot's) drawn, its leaves by turns each side,
// from start of the way on, and one at its tip: out on long stalks, held
// flat, hanging a little; each its own green, some of them yellower. wide:
// their half width, of their length; out: how far off the shoot's way they
// point at the least (radians)
static void draw_linden_shoot(canvas_t *canvas, canvas_t *wood, random_t *random, const oak_shoot_t *shoot, float ra, float rb, int count, float start,
	float leaf_size, float wide, float out, const paint_t *stem, const oval_leaf_paint_t *leaf)
{
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	for (int i = 0; i < OAK_PIECES; i++)
	{
		draw_curve(wood, shoot->x[i], shoot->y[i], 0.5f * (shoot->x[i] + shoot->x[i + 1]), 0.5f * (shoot->y[i] + shoot->y[i + 1]),
			shoot->x[i + 1], shoot->y[i + 1], mixf(ra, rb, (float)i / (float)OAK_PIECES), mixf(ra, rb, (float)(i + 1) / (float)OAK_PIECES), stem);
	}
	for (int i = 0; i <= count; i++)
	{
		bool tip = i == count;
		float along = tip ? 1.0f : mixf(start, 0.93f, count > 1 ? (float)i / (float)(count - 1) : 1.0f);
		float way = shoot->angle + shoot->bend * along;
		float side = i % 2 == 0 ? first_side : -first_side;
		float angle = way + (tip ? random_range(random, -0.3f, 0.3f) : side * random_range(random, out, out + 0.5f));
		// (smaller at the shoot's end, the last ones)
		float size = leaf_size * random_range(random, 0.82f, 1.12f) * (1.0f - 0.15f * along);
		float pick = random_float(random);
		float yellower = pick < 0.2f ? random_range(random, 0.5f, 0.95f) : random_range(random, 0.0f, 0.3f);
		float x;
		float y;

		oak_shoot_point(shoot, along, &x, &y);
		// (kept on the picture: turned towards its middle, then smaller)
		for (int turn = 0; turn < 10; turn++)
		{
			float reach_x = x + sinf(angle) * size;
			float reach_y = y - cosf(angle) * size;
			float wide = 0.25f * size;

			if (reach_x > 0.02f + wide * fabsf(cosf(angle)) && reach_x < 0.98f - wide * fabsf(cosf(angle)) && reach_y > 0.02f && reach_y < canvas->tall - 0.02f)
			{
				break;
			}
			angle = mixf(angle, 0.0f, reach_x < 0.1f || reach_x > 0.9f ? 0.15f : 0.0f);
			size *= 0.955f;
		}
		queue_oval_leaf(canvas, x, y, angle, size, size * random_range(random, wide, wide + 0.035f), random_range(random, -0.22f, 0.22f), random_range(random, 0.86f, 1.0f),
			yellower, random_range(random, 0.88f, 1.08f), random_float(random) < 0.05f ? random_range(random, 0.4f, 0.8f) : 0.0f, leaf, 0.0f);
	}
	draw_bud(wood, shoot->x[OAK_PIECES], shoot->y[OAK_PIECES], shoot->angle + shoot->bend, random_range(random, 0.018f, 0.024f), 1.0f);
}

// A linden's twig: a thin crooked shoot, red brown, and others off it by
// turns each side all the way up the picture, full of round heart shaped
// leaves on long stalks, lying over one another; dull, fresh green, some
// a little yellower
static void draw_linden_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.285f, 0.435f, 0.155f }, .midrib = { 0.52f, 0.65f, 0.34f }, .rim = { 0.23f, 0.36f, 0.12f },
		.young = { 0.425f, 0.55f, 0.155f }, .under = { 0.40f, 0.52f, 0.27f }, .mottle = 0.22f, .pointed = 0.0f, .veins = 0.6f,
		.widest = 0.5f, .slender = 1.0f, .smooth = 0.6f, .matte = 0.6f, .stalk = 0.17f, .net = 0.35f,
		.outline = linden_leaf(),
	};
	paint_t stem = { .dark = { 0.28f, 0.17f, 0.12f }, .light = { 0.50f, 0.35f, 0.26f }, .tip = { 0.48f, 0.32f, 0.20f }, .tip_from = 0.6f,
		.rough = 0.3f, .bumps = 0.3f };
	canvas_t wood = *canvas;
	const int side_count = 5;
	float foot_y = canvas->tall - 0.02f;
	float leaf_size = random_range(random, 0.36f, 0.38f);
	float main_length = foot_y - leaf_size * 0.72f;
	float main_bend = random_range(random, 0.1f, 0.22f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	oak_shoot_t main_shoot = grow_oak_shoot(random, 0.5f, foot_y, -main_bend * 0.5f, main_length, main_bend);

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < side_count; i++)
	{
		float along = mixf(0.1f, 0.74f, (float)i / (float)(side_count - 1)) + random_range(random, -0.02f, 0.02f);
		float side = i % 2 == 0 ? first_side : -first_side;
		float length = mixf(0.56f, 0.26f, along) * random_range(random, 0.92f, 1.08f);
		oak_shoot_t shoot;
		float x;
		float y;

		oak_shoot_point(&main_shoot, along, &x, &y);
		shoot = grow_oak_shoot(random, x, y, main_bend * (along - 0.5f) + side * random_range(random, 0.75f, 0.92f), length, -side * random_range(random, 0.35f, 0.55f));
		draw_linden_shoot(canvas, &wood, random, &shoot, 0.0085f, 0.004f, i < 2 ? 5 : (i < 4 ? 4 : 3), 0.3f, leaf_size * 0.93f, 0.365f, 0.85f, &stem, &leaf);
	}
	draw_linden_shoot(canvas, &wood, random, &main_shoot, 0.014f, 0.005f, 8, 0.2f, leaf_size, 0.365f, 0.85f, &stem, &leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// A poplar's twig: a thin zigzag shoot, red brown, and two side shoots off
// it, one each side; its leaves one by one, by turns each side, out flat
// to the sides on long stalks; each a heart, a little lopsided, drawn to a
// short point, finely toothed (its rim traced off a photograph of a
// linden's); a few yellower than the rest; glossy
static void draw_poplar_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.26f, 0.44f, 0.12f }, .midrib = { 0.50f, 0.62f, 0.26f }, .rim = { 0.18f, 0.32f, 0.08f },
		.young = { 0.50f, 0.56f, 0.15f }, .under = { 0.40f, 0.52f, 0.24f }, .mottle = 0.25f, .pointed = 0.0f, .veins = 0.45f,
		.widest = 0.5f, .slender = 1.0f, .smooth = 0.7f, .matte = 0.3f, .stalk = 0.18f, .net = 0.1f,
		.outline = &LINDEN_LEAF,
	};

	paint_t stem = { .dark = { 0.28f, 0.16f, 0.12f }, .light = { 0.52f, 0.34f, 0.26f }, .tip = { 0.50f, 0.30f, 0.20f }, .tip_from = 0.6f,
		.rough = 0.3f, .bumps = 0.3f };
	canvas_t wood = *canvas;
	float foot_y = canvas->tall - 0.03f;
	float leaf_size = random_range(random, 0.3f, 0.33f);
	float main_length = foot_y - leaf_size - 0.04f;
	float main_bend = random_range(random, 0.12f, 0.25f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float main_angle = -main_bend * 0.5f;
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	// (a heart about as wide as long: its half width, of the leaf with its
	// stalk)
	float width = LINDEN_LEAF.half_width * (1.0f - 0.18f);

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < 2; i++)
	{
		float along = i == 0 ? random_range(random, 0.15f, 0.22f) : random_range(random, 0.38f, 0.46f);
		float side = i == 0 ? first_side : -first_side;
		float way_there = main_angle + main_bend * along;
		float sx = 0.5f;
		float sy = foot_y;

		for (int k = 0; k < 16; k++)
		{
			float step_way = main_angle + main_bend * ((float)k + 0.5f) / 16.0f * along;

			sx += sinf(step_way) * main_length * along / 16.0f;
			sy -= cosf(step_way) * main_length * along / 16.0f;
		}
		oak_shoot(canvas, &wood, random, sx, sy, way_there + side * random_range(random, 0.5f, 0.7f), main_length * random_range(random, 0.42f, 0.5f),
			-side * random_range(random, 0.25f, 0.45f), 0.01f, 0.005f, 3, 0.3f, leaf_size * 0.92f, width, 0.15f, 1.2f, &stem, &leaf);
	}
	oak_shoot(canvas, &wood, random, 0.5f, foot_y, main_angle, main_length, main_bend, 0.016f, 0.007f, 4, 0.35f, leaf_size, width, 0.15f, 1.2f, &stem,
		&leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// --- Birch -----------------------------------------------------------------------------

// A (silver) birch's twig: thin dark red brown shoots, a main one and two
// side ones, hanging a little; small leaves one by one each side, each a
// triangle drawn to a point, broad at its foot, doubly toothed, fresh
// green
static void draw_birch_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.28f, 0.46f, 0.12f }, .midrib = { 0.50f, 0.60f, 0.26f }, .rim = { 0.20f, 0.34f, 0.08f },
		.young = { 0.42f, 0.58f, 0.16f }, .under = { 0.46f, 0.58f, 0.30f }, .mottle = 0.15f, .pointed = 1.0f, .veins = 0.45f,
		.widest = 0.3f, .slender = 1.0f, .smooth = 0.6f, .matte = 0.5f, .stalk = 0.2f, .net = 0.05f, .teeth = 30.0f, .teeth_depth = 0.07f,
	};
	paint_t stem = { .dark = { 0.22f, 0.13f, 0.10f }, .light = { 0.44f, 0.28f, 0.22f }, .tip = { 0.40f, 0.24f, 0.18f }, .tip_from = 0.6f,
		.rough = 0.2f, .bumps = 0.2f };
	canvas_t wood = *canvas;
	float foot_y = canvas->tall - 0.03f;
	float leaf_size = random_range(random, 0.2f, 0.23f);
	float main_length = foot_y - leaf_size - 0.04f;
	float main_bend = random_range(random, 0.15f, 0.3f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float main_angle = -main_bend * 0.5f;
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < 2; i++)
	{
		float along = i == 0 ? random_range(random, 0.1f, 0.16f) : random_range(random, 0.3f, 0.38f);
		float side = i == 0 ? first_side : -first_side;
		float way_there = main_angle + main_bend * along;
		float sx = 0.5f;
		float sy = foot_y;

		for (int k = 0; k < 16; k++)
		{
			float step_way = main_angle + main_bend * ((float)k + 0.5f) / 16.0f * along;

			sx += sinf(step_way) * main_length * along / 16.0f;
			sy -= cosf(step_way) * main_length * along / 16.0f;
		}
		oak_shoot(canvas, &wood, random, sx, sy, way_there + side * random_range(random, 0.45f, 0.65f), main_length * random_range(random, 0.5f, 0.6f),
			-side * random_range(random, 0.3f, 0.5f), 0.007f, 0.003f, 5, 0.15f, leaf_size * 0.92f, 0.3f, 0.0f, 0.95f, &stem, &leaf);
	}
	oak_shoot(canvas, &wood, random, 0.5f, foot_y, main_angle, main_length, main_bend, 0.011f, 0.004f, 6, 0.25f, leaf_size, 0.3f, 0.0f, 0.95f, &stem, &leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// --- Maple -----------------------------------------------------------------------------

// A maple's shoot: from (x, y) heading at angle (0 up), length long,
// bending by bend over it; its leaves in pairs across from each other on
// long stalks, at nodes up it (nodes of them, the last at its tip, round
// its bud)
static void maple_shoot(canvas_t *canvas, canvas_t *wood, random_t *random, float x, float y, float angle, float length, float bend, float ra,
	float rb, int nodes, float leaf_size, const paint_t *stem, const oval_leaf_paint_t *leaf)
{
	const int pieces = 6;
	float px[7];
	float py[7];

	px[0] = x;
	py[0] = y;
	for (int i = 1; i <= pieces; i++)
	{
		float way = angle + bend * ((float)i - 0.5f) / (float)pieces;

		px[i] = px[i - 1] + sinf(way) * length / (float)pieces;
		py[i] = py[i - 1] - cosf(way) * length / (float)pieces;
	}
	for (int i = 0; i < pieces; i++)
	{
		float way = angle + bend * (float)i / (float)pieces;

		draw_curve(wood, px[i], py[i], px[i] + sinf(way) * length / (float)pieces * 0.5f, py[i] - cosf(way) * length / (float)pieces * 0.5f,
			px[i + 1], py[i + 1], mixf(ra, rb, (float)i / (float)pieces), mixf(ra, rb, (float)(i + 1) / (float)pieces), stem);
	}
	for (int n = 0; n < nodes; n++)
	{
		// (closer together toward the tip: its top not bare)
		float along = nodes == 1 ? 1.0f : mixf(0.25f, 1.0f, powf((float)n / (float)(nodes - 1), 0.75f));
		float place = along * (float)pieces;
		int at = (int)fminf(place, (float)pieces - 0.001f);
		float within = place - (float)at;
		float nx = mixf(px[at], px[at + 1], within);
		float ny = mixf(py[at], py[at + 1], within);
		float way = angle + bend * along;
		// (the pair at the tip more up than the ones below)
		float out = along >= 1.0f ? random_range(random, 0.6f, 0.8f) : (along > 0.8f ? random_range(random, 1.15f, 1.35f) : random_range(random, 0.95f, 1.2f));

		for (int side = -1; side <= 1; side += 2)
		{
			float leaf_angle = way + (float)side * out + random_range(random, -0.1f, 0.1f);
			float size = leaf_size * random_range(random, 0.9f, 1.06f) * (along >= 1.0f ? 0.9f : 1.0f);
			float reach_x = nx + sinf(leaf_angle) * size;
			float reach_y = ny - cosf(leaf_angle) * size;

			// (kept on the picture: turned toward the shoot's way)
			for (int turn = 0; turn < 6 && (reach_x < 0.04f || reach_x > 0.96f || reach_y < 0.03f); turn++)
			{
				leaf_angle = mixf(leaf_angle, way, 0.3f);
				size *= 0.96f;
				reach_x = nx + sinf(leaf_angle) * size;
				reach_y = ny - cosf(leaf_angle) * size;
			}
			queue_oval_leaf(canvas, nx, ny, leaf_angle, size, size * MAPLE_LEAF.half_width * (1.0f - leaf->stalk) * random_range(random, 0.95f, 1.05f),
				random_range(random, -0.1f, 0.1f), random_range(random, 0.75f, 1.0f), 0.0f, random_range(random, 0.92f, 1.05f),
				random_float(random) < 0.06f ? 1.0f : 0.0f, leaf, 0.0f);
		}
	}
	draw_bud(wood, px[pieces], py[pieces], angle + bend, ra * 1.8f, 1.0f);
}

// A (Norway) maple's twig: a main shoot and two side shoots off it, one
// each side; its leaves in pairs across from each other on long stalks,
// each five broad pointed lobes (a heart's notch at its stalk), fresh
// green, a little sheen
static void draw_maple_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.26f, 0.46f, 0.12f }, .midrib = { 0.52f, 0.62f, 0.28f }, .rim = { 0.18f, 0.34f, 0.08f },
		.young = { 0.40f, 0.58f, 0.16f }, .under = { 0.44f, 0.56f, 0.30f }, .mottle = 0.2f, .pointed = 0.0f, .veins = 0.5f,
		.widest = 0.5f, .slender = 1.0f, .smooth = 0.6f, .matte = 0.55f, .stalk = 0.35f, .net = 0.12f,
		.outline = &MAPLE_LEAF,
	};
	paint_t stem = { .dark = { 0.28f, 0.24f, 0.18f }, .light = { 0.52f, 0.46f, 0.36f }, .tip = { 0.50f, 0.36f, 0.24f }, .tip_from = 0.6f,
		.rough = 0.3f, .bumps = 0.3f };
	canvas_t wood = *canvas;
	float foot_y = canvas->tall - 0.03f;
	float leaf_size = random_range(random, 0.32f, 0.35f);
	float main_length = foot_y - leaf_size * 0.8f - 0.04f;
	float main_bend = random_range(random, 0.1f, 0.2f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float main_angle = -main_bend * 0.5f;
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < 2; i++)
	{
		// (low on it: hardly a bare tail below them)
		float along = i == 0 ? random_range(random, 0.08f, 0.14f) : random_range(random, 0.28f, 0.36f);
		float side = i == 0 ? first_side : -first_side;
		float way_there = main_angle + main_bend * along;
		float sx = 0.5f;
		float sy = foot_y;

		for (int k = 0; k < 16; k++)
		{
			float step_way = main_angle + main_bend * ((float)k + 0.5f) / 16.0f * along;

			sx += sinf(step_way) * main_length * along / 16.0f;
			sy -= cosf(step_way) * main_length * along / 16.0f;
		}
		maple_shoot(canvas, &wood, random, sx, sy, way_there + side * random_range(random, 0.5f, 0.7f), main_length * random_range(random, 0.45f, 0.55f),
			-side * random_range(random, 0.2f, 0.4f), 0.011f, 0.006f, 3, leaf_size * 0.92f, &stem, &leaf);
	}
	maple_shoot(canvas, &wood, random, 0.5f, foot_y, main_angle, main_length, main_bend, 0.017f, 0.008f, 5, leaf_size, &stem, &leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// --- Hornbeam --------------------------------------------------------------------------

// A hornbeam's twig (after a photograph): a thin shoot, olive brown, and
// others off it by turns each side, full of leaves, by turns too, held flat,
// over one another; each an egg drawn to a point, its rim doubly toothed,
// its many straight side veins close together, the blade pleated along
// them; a fresh green, the shoots' last ones lighter
static void draw_hornbeam_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.31f, 0.45f, 0.185f }, .midrib = { 0.56f, 0.70f, 0.34f }, .rim = { 0.42f, 0.53f, 0.18f },
		.young = { 0.435f, 0.57f, 0.205f }, .under = { 0.40f, 0.52f, 0.27f }, .mottle = 0.16f, .pointed = 1.0f, .veins = 0.5f,
		.widest = 0.42f, .slender = 1.0f, .smooth = 0.6f, .matte = 0.6f, .stalk = 0.09f, .net = 0.1f, .outline = hornbeam_leaf(), .pleats = HORNBEAM_VEINS,
	};
	paint_t stem = { .dark = { 0.28f, 0.22f, 0.13f }, .light = { 0.52f, 0.44f, 0.27f }, .tip = { 0.50f, 0.47f, 0.24f }, .tip_from = 0.5f,
		.rough = 0.3f, .bumps = 0.3f };
	canvas_t wood = *canvas;
	const int side_count = 5;
	float foot_y = canvas->tall - 0.02f;
	float leaf_size = random_range(random, 0.37f, 0.39f);
	float main_length = foot_y - leaf_size * 0.8f;
	float main_bend = random_range(random, 0.1f, 0.22f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	oak_shoot_t main_shoot = grow_oak_shoot(random, 0.5f, foot_y, -main_bend * 0.5f, main_length, main_bend);

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < side_count; i++)
	{
		float along = mixf(0.08f, 0.72f, (float)i / (float)(side_count - 1)) + random_range(random, -0.02f, 0.02f);
		float side = i % 2 == 0 ? first_side : -first_side;
		float length = mixf(0.6f, 0.26f, along) * random_range(random, 0.92f, 1.08f);
		oak_shoot_t shoot;
		float x;
		float y;

		oak_shoot_point(&main_shoot, along, &x, &y);
		shoot = grow_oak_shoot(random, x, y, main_bend * (along - 0.5f) + side * random_range(random, 0.68f, 0.86f), length, -side * random_range(random, 0.3f, 0.5f));
		draw_linden_shoot(canvas, &wood, random, &shoot, 0.0075f, 0.0035f, i < 2 ? 7 : (i < 4 ? 5 : 4), 0.22f, leaf_size * 0.92f, 0.25f, 0.62f, &stem, &leaf);
	}
	draw_linden_shoot(canvas, &wood, random, &main_shoot, 0.012f, 0.0045f, 10, 0.14f, leaf_size, 0.25f, 0.62f, &stem, &leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// --- Spreading juniper ---------------------------------------------------------------

// A spreading juniper's colors: its scales, their pale bloom, the young
// tips' paler green
typedef struct
{
	float green[3];
	float pale[3];
	float young[3];
} scale_paint_t;

// One of a cord's scale leaves at (x, y), pointing at angle (radians, 0
// up), length long, width wide (each side half): a pointed egg, round
// across (its middle raised, its sides down to a thin pale rim), a dark
// gland down its back; spike: its point drawn out free past that much of
// its length (an awl leaf, the juvenile kind). bloom: how much of the
// pale waxy bloom over it, young: of the young tips' green. Darkens a
// little what lies under its edge. No light baked in
static void draw_scale(canvas_t *canvas, float x0, float y0, float angle, float length, float width, float spike, float bloom, float young,
	const scale_paint_t *paint)
{
	float s = canvas->scale;
	float total = length * (1.0f + spike);
	float reach = (total + width) * s + 2.0f;
	int left = (int)floorf(x0 * s - reach);
	int right = (int)ceilf(x0 * s + reach);
	int top = (int)floorf(y0 * s - reach);
	int bottom = (int)ceilf(y0 * s + reach);
	float along_x = sinf(angle);
	float along_y = -cosf(angle);
	float seed = hash_unit((int)(x0 * 3301.0f), (int)(y0 * 2203.0f));

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float u = px * along_x + py * along_y;
			float v = px * -along_y + py * along_x;
			float t = u / length;
			float half;
			float coverage;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (t < -0.2f || t > 1.0f + spike + 0.1f)
			{
				continue;
			}
			// (an egg widest low, drawn to its point; the spike thin past it)
			if (t <= 0.0f)
			{
				half = 0.0f;
			}
			else if (t < 1.0f)
			{
				half = 0.5f * width * powf(sinf(PI_F * powf(t, 0.7f)), 0.7f) * (1.0f - 0.25f * t);
				half = t > 0.75f && spike > 0.0f ? fmaxf(half, 0.5f * width * 0.18f) : half;
			}
			else
			{
				half = spike > 0.0f ? 0.5f * width * 0.18f * clampf(1.0f - (t - 1.0f) / spike, 0.0f, 1.0f) : 0.0f;
			}
			coverage = half > 0.0f ? clampf((half - fabsf(v)) * s + 0.5f, 0.0f, 1.0f) : 0.0f;
			if (t > -0.1f && t < 1.0f && fabsf(v) - half < width * 0.35f)
			{
				darken_under(pixel, fmaxf(fabsf(v) - half, 0.0f), width * 0.35f, 0.45f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float across = fabsf(v) / fmaxf(half, 1e-5f);
				float round = 0.78f + 0.3f * sqrtf(fmaxf(1.0f - across * across, 0.0f));
				float gland = clampf(1.0f - (across / 0.25f), 0.0f, 1.0f) * clampf(1.0f - fabsf(t - 0.45f) / 0.2f, 0.0f, 1.0f);
				float speck = value_noise((float)x / 1.3f + seed * 50.0f, (float)y / 1.3f);
				for (int k = 0; k < 3; k++)
				{
					float color = mixf(paint->green[k], paint->young[k], young);

					color = mixf(color, paint->pale[k], clampf(bloom * (0.7f + 0.6f * speck), 0.0f, 1.0f));
					color = mixf(color, paint->pale[k] * 1.08f, smooth_step(0.78f, 0.95f, across) * 0.5f);
					color *= round * (1.0f - gland * 0.22f) * (0.94f + 0.12f * seed);
					pixel[k] = color * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// A cord of scale leaves along a quadratic curve (a to b over c), width
// wide at a to width_b at b: its scales in pairs crosswise, one seen face
// on down its middle, the next pair seen from the side, out each edge;
// drawn from its tip back, each lower one over the foot of the one above
// it. young: the young green towards its tip from this far along (1:
// none); bloom as draw_scale's
static void draw_scale_cord(canvas_t *canvas, random_t *random, float ax, float ay, float cx, float cy, float bx, float by, float width_a,
	float width_b, float spike, float bloom, float young_from, const scale_paint_t *cord_paint)
{
	const scale_paint_t *paint = cord_paint;
	float length = 0.0f;
	float last_x = ax;
	float last_y = ay;
	int steps;

	for (int i = 1; i <= 16; i++)
	{
		float x;
		float y;
		float heading;

		quadratic_at(ax, ay, cx, cy, bx, by, (float)i / 16.0f, &x, &y, &heading);
		length += sqrtf((x - last_x) * (x - last_x) + (y - last_y) * (y - last_y));
		last_x = x;
		last_y = y;
	}
	steps = (int)(length / (0.3f * (width_a + width_b) * 0.5f)) + 2;
	for (int i = steps; i >= 0; i--)
	{
		float t = (float)i / (float)steps;
		float x;
		float y;
		float heading;
		float width = mixf(width_a, width_b, t);
		// (only its last bit: new growth, a short step, not a gradient
		// all along it)
		float young = young_from < 1.0f ? smooth_step(0.8f, 0.88f, t) : 0.0f;
		// (the bloom thicker towards its tip, where it is fresh)
		float here_bloom = bloom * random_range(random, 0.6f, 1.3f) * (0.5f + 0.9f * t);
		// (darker towards its foot, in the shade of what is over it,
		// brighter out at its tip: the contrast of a thick cushion)
		float shade = mixf(0.62f, 1.18f, smooth_step(0.0f, 0.9f, t)) *
			random_range(random, 0.92f, 1.08f);
		scale_paint_t here = *cord_paint;

		for (int k = 0; k < 3; k++)
		{
			here.green[k] *= shade;
			here.pale[k] *= mixf(0.8f, 1.05f, t);
		}
		paint = &here;

		quadratic_at(ax, ay, cx, cy, bx, by, t, &x, &y, &heading);
		if ((i & 1) == 0)
		{
			// (the face-on one, along the middle)
			draw_scale(canvas, x, y, heading + random_range(random, -0.06f, 0.06f), width * 1.25f,
				width * 0.95f, spike * 0.5f, here_bloom, young, paint);
		}
		else
		{
			// (the pair from the side: out each edge, leaning out a little)
			for (int side = -1; side <= 1; side += 2)
			{
				float out_x = cosf(heading) * (float)side * width * 0.28f;
				float out_y = sinf(heading) * (float)side * width * 0.28f;
				float lean;

				// (a number passed over: a seed's twig stays what it was)
				random_float(random);
				lean = random_range(random, 0.25f, 0.4f) * (1.0f + spike);

				draw_scale(canvas, x + out_x, y + out_y, heading + (float)side * lean, width * 1.3f,
					width * 0.5f, spike, here_bloom * 0.8f, young, paint);
			}
		}
	}
}

// A spreading juniper's shoot from (x, y) at angle, length long: a cord
// of scales bowed a little, cords out of it alternately, the last two a
// fork round its tip (no bare end), each of those with a twig or two and
// a little fork of its own at its end. The smaller first, the shoot over
// them
static void draw_juniper_shoot(canvas_t *canvas, random_t *random, float x, float y, float angle, float length, float width, float spike,
	float bloom, const scale_paint_t *paint)
{
	float bow = random_range(random, -0.22f, 0.22f) * length;
	float point[6] = { x, y, x + sinf(angle) * length * 0.5f + cosf(angle) * bow, y - cosf(angle) * length * 0.5f + sinf(angle) * bow,
		x + sinf(angle) * length, y - cosf(angle) * length };
	// (as many as its length needs: the long low ones as full as the
	// short ones up top)
	int branchlets = (int)((8.0f + random_float(random) * 3.99f) * fmaxf(length / 0.33f, 0.8f));

	branchlets = branchlets > 18 ? 18 : branchlets;
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	for (int k = branchlets - 1; k >= 0; k--)
	{
		// (the last two: a fork round the tip, closer in, shorter)
		bool fork = k >= branchlets - 2;
		float bt = fork ? random_range(random, 0.84f, 0.92f) : 0.15f + 0.65f * ((float)k + random_range(random, 0.1f, 0.8f)) / (float)(branchlets - 2);
		float lside = (k & 1) != 0 ? side : -side;
		float lout = lside * (fork ? random_range(random, 0.35f, 0.55f) : random_range(random, 0.5f, 0.9f));
		float llength = length * (fork ? random_range(random, 0.2f, 0.28f) : random_range(random, 0.52f, 0.7f) * (1.0f - 0.45f * bt));
		float lbow = random_range(random, -0.2f, 0.2f) * llength;
		float lx;
		float ly;
		float lheading;
		float l[6];
		float lwidth = width * 0.8f;

		quadratic_at(point[0], point[1], point[2], point[3], point[4], point[5], bt, &lx, &ly, &lheading);
		l[0] = lx;
		l[1] = ly;
		l[2] = lx + sinf(lheading + lout * 1.1f) * llength * 0.5f + cosf(lheading + lout) * lbow;
		l[3] = ly - cosf(lheading + lout * 1.1f) * llength * 0.5f + sinf(lheading + lout) * lbow;
		l[4] = lx + sinf(lheading + lout) * llength;
		l[5] = ly - cosf(lheading + lout) * llength;
		{
			// (its twigs: one or two along a longer one, and a little
			// fork at its end)
			int twigs = llength > 0.1f ? 6 : (llength > 0.06f ? 4 : 2);

			for (int m = 0; m < twigs; m++)
			{
				bool end = m < 2;
				float mt = end ? random_range(random, 0.78f, 0.9f) : 0.2f + 0.5f * ((float)(m - 2) + random_range(random, 0.1f, 0.9f)) / (float)(twigs - 2);
				float mout = (m & 1 ? 1.0f : -1.0f) * (end ? random_range(random, 0.35f, 0.55f) : random_range(random, 0.5f, 0.8f));
				float mlength = llength * (end ? random_range(random, 0.22f, 0.3f) : random_range(random, 0.4f, 0.55f));
				float mx;
				float my;
				float mheading;

				quadratic_at(l[0], l[1], l[2], l[3], l[4], l[5], mt, &mx, &my, &mheading);
				draw_scale_cord(canvas, random, mx, my, mx + sinf(mheading + mout) * mlength * 0.5f, my - cosf(mheading + mout) * mlength * 0.5f,
					mx + sinf(mheading + mout * 0.8f) * mlength, my - cosf(mheading + mout * 0.8f) * mlength, lwidth * 0.8f, lwidth * 0.6f, spike,
					bloom, 0.5f, paint);
			}
		}
		draw_scale_cord(canvas, random, l[0], l[1], l[2], l[3], l[4], l[5], lwidth, lwidth * 0.62f, spike, bloom, 0.65f, paint);
	}
	draw_scale_cord(canvas, random, point[0], point[1], point[2], point[3], point[4], point[5], width, width * 0.62f, spike, bloom, 0.75f, paint);
}

// A spreading juniper's branch (Juniperus horizontalis and the like): a
// woody stem bent at each shoot, its bark peeling in strips low down,
// browner to greener up it and clad in scales from its middle (dry brown
// ones first, then green); shoots out of it alternately, the last its
// leader, out of its end; blue green under a pale bloom, the young tips
// paler. awl: all its leaves awls, spiky, drawn out free (the juvenile
// kind, a softer, fuzzier look), else scales pressed to the cords
static void draw_juniper_spread(canvas_t *canvas, random_t *random, bool awl)
{
	scale_paint_t paint = { .green = { 0.15f, 0.30f, 0.24f }, .pale = { 0.58f, 0.70f, 0.68f }, .young = { 0.70f, 0.78f, 0.30f } };
	const float bark_dark[3] = { 0.30f, 0.18f, 0.11f };
	const float bark_light[3] = { 0.66f, 0.50f, 0.36f };
	const float young_dark[3] = { 0.26f, 0.26f, 0.15f };
	const float young_light[3] = { 0.52f, 0.52f, 0.34f };
	float ax = 0.5f;
	float ay = canvas->tall - 0.03f;
	float bx = 0.5f + random_range(random, -0.1f, 0.1f);
	float by = 0.5f;
	float cx = 0.5f + random_range(random, -0.14f, 0.14f);
	float cy = (ay + by) * 0.5f;
	// (never few: the sparse ones looked thin)
	int shoots = 11 + (int)(random_float(random) * 2.99f);
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	float node_x[16] = { 0 };
	float node_y[16] = { 0 };
	float node_t[16];
	float shoot_out[16];
	float heading;

	// The nodes: up the stem, on its smooth curve (a gentle S: a slow
	// sideways wave over the quadratic), a shoot out of each
	float wave = random_range(random, -0.035f, 0.035f);
	float wave_phase = random_range(random, 0.0f, 2.0f * PI_F);

	for (int n = 0; n < shoots; n++)
	{
		float t = 0.04f + 0.9f * ((float)n + random_range(random, 0.2f, 0.8f)) / (float)shoots;
		float my_side = (n & 1) != 0 ? side : -side;

		quadratic_at(ax, ay, cx, cy, bx, by, t, &node_x[n], &node_y[n], &heading);
		node_x[n] += wave * sinf(t * 1.6f * PI_F + wave_phase);
		node_t[n] = t;
		shoot_out[n] = my_side * random_range(random, 0.8f, 1.2f) * (1.0f - 0.35f * t);
	}
	// The stem first, node to node: wood, browner low and greener up,
	// thinning; peeling strips low; scales from its middle up
	{
		float last_x = ax;
		float last_y = ay;
		float stem_length = ay - node_y[shoots - 1];

		for (int n = 0; n < shoots; n++)
		{
			float f0 = (ay - last_y) / stem_length;
			float f1 = (ay - node_y[n]) / stem_length;
			float r0 = mixf(0.022f, 0.009f, f0);
			float r1 = mixf(0.022f, 0.009f, f1);
			// (the control point where the piece's tangents at its ends
			// meet: the next node's way and the last one's, so the stem
			// runs on smooth through each node, no corner)
			float next_x = n + 1 < shoots ? node_x[n + 1] : bx;
			float before_x = n > 0 ? (n > 1 ? node_x[n - 2] : ax) : ax;
			float mid_x = (last_x + node_x[n]) * 0.5f + ((last_x - before_x) - (next_x - node_x[n])) * 0.12f;
			float mid_y = (last_y + node_y[n]) * 0.5f;
			float green = smooth_step(0.3f, 0.9f, (f0 + f1) * 0.5f);
			paint_t wood = { .rough = mixf(0.9f, 0.4f, green), .bumps = 0.3f, .tip_from = 1.0f };

			for (int k = 0; k < 3; k++)
			{
				wood.dark[k] = mixf(bark_dark[k], young_dark[k], green);
				wood.light[k] = mixf(bark_light[k], young_light[k], green);
				wood.tip[k] = wood.light[k];
			}
			draw_curve(canvas, last_x, last_y, mid_x, mid_y, node_x[n], node_y[n], r0, r1, &wood);
			if (f1 < 0.45f)
			{
				// (bark peeling in strips)
				paint_t strip = { .dark = { 0.50f, 0.38f, 0.28f }, .light = { 0.78f, 0.66f, 0.52f }, .tip = { 0.70f, 0.58f, 0.44f },
					.tip_from = 1.0f, .rough = 0.4f };

				for (int i = 0; i < 2; i++)
				{
					float t0 = random_range(random, 0.0f, 0.6f);
					float t1 = fminf(t0 + random_range(random, 0.2f, 0.4f), 1.0f);
					float x0;
					float y0;
					float x1;
					float y1;
					float off = random_range(random, -0.6f, 0.6f) * r0;

					quadratic_at(last_x, last_y, mid_x, mid_y, node_x[n], node_y[n], t0, &x0, &y0, &heading);
					quadratic_at(last_x, last_y, mid_x, mid_y, node_x[n], node_y[n], t1, &x1, &y1, &heading);
					draw_curve(canvas, x0 + off, y0, x0 + off, (y0 + y1) * 0.5f, x1 + off, y1, r0 * 0.22f, r1 * 0.15f, &strip);
				}
			}
			if (f1 > 0.35f)
			{
				// (scales over it: dry and brown, then green up it; sparse
				// at first, the wood showing between)
				float fresh = smooth_step(0.5f, 0.85f, (f0 + f1) * 0.5f);
				scale_paint_t clad = paint;
				const float dry[3] = { 0.42f, 0.32f, 0.22f };
				const float dry_pale[3] = { 0.64f, 0.54f, 0.42f };

				for (int k = 0; k < 3; k++)
				{
					clad.green[k] = mixf(dry[k], paint.green[k], fresh);
					clad.pale[k] = mixf(dry_pale[k], paint.pale[k], fresh);
				}
				draw_scale_cord(canvas, random, last_x, last_y, mid_x, mid_y, node_x[n], node_y[n], mixf(1.3f, 2.1f, fresh) * r0,
					mixf(1.3f, 2.1f, fresh) * r1, 0.0f, 0.15f * fresh, 1.0f, &clad);
			}
			last_x = node_x[n];
			last_y = node_y[n];
		}
	}
	// The shoots over the stem (it shows between them), from the top down
	// (the lower over those above)
	for (int n = shoots - 1; n >= 0; n--)
	{
		float t = node_t[n];
		float shoot_length = random_range(random, 0.36f, 0.47f) * (1.0f - 0.45f * t);
		float spike = awl ? random_range(random, 0.6f, 0.8f) : 0.0f;
		// (each shoot a little paler or greener, not much)
		float bloom = random_range(random, 0.22f, 0.34f);
		float local_heading = n + 1 < shoots ? atan2f(node_x[n + 1] - node_x[n], -(node_y[n + 1] - node_y[n])) : 0.0f;
		// (each shoot its own green: bluer or yellower, darker or paler)
		scale_paint_t own = paint;
		float warm = random_range(random, -1.0f, 1.0f);
		float light = random_range(random, 0.82f, 1.15f);

		own.green[0] = (paint.green[0] + warm * 0.035f) * light;
		own.green[1] = (paint.green[1] + warm * 0.02f) * light;
		own.green[2] = (paint.green[2] - warm * 0.045f) * light;
		draw_juniper_shoot(canvas, random, node_x[n], node_y[n], local_heading + shoot_out[n], shoot_length, 0.021f, spike, bloom, &own);
	}
	// Its leader, on out of its end, a shoot as the others
	draw_juniper_shoot(canvas, random, node_x[shoots - 1], node_y[shoots - 1], atan2f(bx - cx, -(by - cy)) + random_range(random, -0.15f, 0.15f),
		random_range(random, 0.3f, 0.38f), 0.021f, awl ? 0.7f : 0.0f, random_range(random, 0.22f, 0.34f), &paint);
}

// --- Thuja ---------------------------------------------------------------------------

// A thuja's spray (Thuja occidentalis): all of it in one plane, a fan of
// flat cords of tiny pressed scales, cord out of cord alternately left and
// right, each with a place of its own: they hardly lie over one another,
// and little is left clear between them. So it is grown, not laid out: all
// the tips at once, each putting out side cords as it goes, the finer the
// slower, and one that comes up against another turns off, or stops there

#define THUJA_CORDS_MAX 6000
#define THUJA_POINTS_MAX 260000
#define THUJA_GRID 320                 // the plane's cells a unit
#define THUJA_CORD_WIDTH 0.0200f

typedef struct
{
	float x;
	float y;
	float heading;                 // (radians, 0 up)
} thuja_point_t;

typedef struct
{
	int parent;                    // -1: the stem
	int order;                     // 0 the stem, 1 its side sprays, 2 their branchlets, 3 the last ones
	int first;                     // its points, in the order grown (chained: next)
	int last;
	int count;
	float side;                    // which side of its parent it left on
	float width;
	float way;                     // the heading it bends to, off its parent's where it left
	float speed;
	float most;                    // as long as it may grow
	float length;
	float next_child;              // the length its next side cord leaves at
	float child_side;
	float owed;                    // the growth due to it, not yet a whole step
	float shade;
	float warm;
	bool stopped;
} thuja_cord_t;

typedef struct
{
	thuja_cord_t cords[THUJA_CORDS_MAX];
	int cord_count;
	thuja_point_t points[THUJA_POINTS_MAX];
	int next[THUJA_POINTS_MAX];
	int point_count;
	int *cells;                    // the last cord through each cell, plus one (0: clear)
	int cells_wide;
	int cells_tall;
	int seed;                      // its own, for its outline's and its cords' marks
} thuja_t;

// How far ahead of a tip the way is clear, of the reach asked: another cord
// nearer than room to the way there (its own parent and children left out
// near where they meet)
static bool thuja_clear(const thuja_t *thuja, int cord, float x, float y, float heading, float room)
{
	const thuja_cord_t *mine = &thuja->cords[cord];
	int reach = (int)ceilf(room * THUJA_GRID);
	int cx = (int)(x * THUJA_GRID);
	int cy = (int)(y * THUJA_GRID);
	float way_x = sinf(heading);
	float way_y = -cosf(heading);

	for (int j = -reach; j <= reach; j++)
	{
		for (int i = -reach; i <= reach; i++)
		{
			int gx = cx + i;
			int gy = cy + j;
			int other;
			float dx;
			float dy;

			if (gx < 0 || gy < 0 || gx >= thuja->cells_wide || gy >= thuja->cells_tall)
			{
				continue;
			}
			other = thuja->cells[gy * thuja->cells_wide + gx] - 1;
			if (other < 0 || other == cord || thuja->cords[other].parent == cord)
			{
				continue;
			}
			// (out of its parent it has to get first)
			if (mine->length < THUJA_CORD_WIDTH * 3.0f && (other == mine->parent
				|| (thuja->cords[other].parent == mine->parent && thuja->cords[other].side != mine->side)))
			{
				continue;
			}
			dx = ((float)gx + 0.5f) / THUJA_GRID - x;
			dy = ((float)gy + 0.5f) / THUJA_GRID - y;
			if (dx * dx + dy * dy < room * room && dx * way_x + dy * way_y > -0.2f * room)
			{
				return false;
			}
		}
	}
	return true;
}

static int thuja_add_cord(thuja_t *thuja, random_t *random, int parent, float x, float y, float heading, float side)
{
	thuja_cord_t *cord;
	const thuja_cord_t *from = parent >= 0 ? &thuja->cords[parent] : NULL;
	// The finer the slower, thinner and shorter
	static const float speeds[4] = { 1.0f, 0.66f, 0.40f, 0.2f };
	static const float widths[4] = { 1.15f, 1.0f, 0.92f, 0.84f };
	static const float longest[4] = { 9.0f, 1.05f, 0.34f, 0.10f };
	static const float leave_at[4] = { 0.0f, 0.78f, 0.75f, 0.7f };
	static const float bend_to[4] = { 0.0f, 0.52f, 0.46f, 0.42f };
	int order = from != NULL ? from->order + 1 : 0;

	if (thuja->cord_count >= THUJA_CORDS_MAX || thuja->point_count >= THUJA_POINTS_MAX)
	{
		return -1;
	}
	cord = &thuja->cords[thuja->cord_count];
	memset(cord, 0, sizeof(*cord));
	cord->parent = parent;
	cord->order = order;
	cord->side = side;
	cord->width = THUJA_CORD_WIDTH * widths[order] * random_range(random, 0.94f, 1.06f);
	cord->speed = speeds[order] * random_range(random, 0.82f, 1.12f);
	cord->most = longest[order] * random_range(random, 0.7f, 1.0f);
	cord->way = heading + side * bend_to[order] * random_range(random, 0.85f, 1.15f);
	cord->next_child = THUJA_CORD_WIDTH * random_range(random, 1.5f, 2.6f);
	cord->child_side = from != NULL && random_float(random) < 0.75f ? -side : (random_float(random) < 0.5f ? -1.0f : 1.0f);
	cord->shade = from != NULL ? from->shade + random_range(random, -0.035f, 0.035f) : 1.0f;
	cord->warm = from != NULL ? from->warm + random_range(random, -0.16f, 0.16f) : 0.0f;
	if (order == 1)
	{
		cord->shade += random_range(random, -0.05f, 0.05f);
		cord->warm += random_range(random, -0.3f, 0.3f);
	}
	cord->first = thuja->point_count;
	cord->last = thuja->point_count;
	cord->count = 1;
	thuja->points[thuja->point_count] = (thuja_point_t){ x, y, heading + side * leave_at[order] * random_range(random, 0.88f, 1.12f) };
	thuja->next[thuja->point_count] = -1;
	thuja->point_count++;
	return thuja->cord_count++;
}

// How wide a spray may be at a height (0 its foot .. 1 its tip), each side
// of its stem: full from low on, rounded in to its tip
static float thuja_outline(float up)
{
	return 0.485f * powf(clampf(up / 0.13f, 0.0f, 1.0f), 0.5f) * powf(clampf((0.985f - up) / 0.6f, 0.0f, 1.0f), 0.55f);
}

// A step of a tip's growth; false: it has stopped
static bool thuja_step(thuja_t *thuja, random_t *random, int index, float tall, float step)
{
	thuja_cord_t *cord = &thuja->cords[index];
	thuja_point_t tip = thuja->points[cord->last];
	float gap = THUJA_CORD_WIDTH * 0.10f;
	float room = cord->width * 0.5f + THUJA_CORD_WIDTH * 0.5f + gap;
	float up = (tall - tip.y) / tall;
	bool found = false;

	if (cord->length >= cord->most || thuja->point_count >= THUJA_POINTS_MAX || up > (cord->order == 0 ? 0.955f : 0.978f))
	{
		return false;
	}
	// (its outline, ragged: each side spray to a line of its own, its
	// branchlets a little short of it)
	if (cord->order > 0)
	{
		int spray = index;

		while (thuja->cords[spray].order > 1)
		{
			spray = thuja->cords[spray].parent;
		}
		if (fabsf(tip.x - 0.5f) > thuja_outline(up) * (0.76f + 0.24f * hash_unit(spray, 77 + thuja->seed)) * (0.93f + 0.07f * hash_unit(index, 78)))
		{
			return false;
		}
	}
	// It bends towards its way, wanders a little
	if (cord->order > 0)
	{
		tip.heading += (cord->way - tip.heading) * step * (cord->order == 1 ? 5.0f : 14.0f);
	}
	else
	{
		tip.heading += -tip.heading * step * 2.0f + (0.5f - tip.x) * step * 6.0f;
	}
	tip.heading += random_range(random, -1.0f, 1.0f) * (cord->order == 0 ? 0.035f : 0.045f);
	for (int attempt = 0; attempt < 5 && !found; attempt++)
	{
		static const float turns[5] = { 0.0f, 0.16f, -0.16f, 0.34f, -0.34f };
		float heading = tip.heading + turns[attempt];
		float x = tip.x + sinf(heading) * step;
		float y = tip.y - cosf(heading) * step;

		if (cord->order == 0 || thuja_clear(thuja, index, x, y, heading, room))
		{
			tip = (thuja_point_t){ x, y, heading };
			found = true;
		}
	}
	if (!found)
	{
		return false;
	}
	thuja->points[thuja->point_count] = tip;
	thuja->next[thuja->point_count] = -1;
	thuja->next[cord->last] = thuja->point_count;
	cord->last = thuja->point_count;
	cord->count++;
	cord->length += step;
	thuja->point_count++;
	{
		int gx = (int)(tip.x * THUJA_GRID);
		int gy = (int)(tip.y * THUJA_GRID);

		if (gx >= 0 && gy >= 0 && gx < thuja->cells_wide && gy < thuja->cells_tall)
		{
			thuja->cells[gy * thuja->cells_wide + gx] = index + 1;
		}
	}
	// Its side cords, one after the other left and right
	if (cord->order < 3 && cord->length >= cord->next_child)
	{
		static const float apart[3] = { 2.7f, 2.05f, 1.75f };

		cord->next_child += THUJA_CORD_WIDTH * apart[cord->order] * random_range(random, 0.85f, 1.2f);
		thuja_add_cord(thuja, random, index, tip.x, tip.y, tip.heading, cord->child_side);
		cord->child_side = -cord->child_side;
	}
	return true;
}

// One cord drawn along its points: a flat ribbon of scales in pairs
// crosswise, one seen face on down its middle (a rhomb, a resin gland by
// its point), the next pair folded round its edges, each one's point out a
// little: a finely notched edge. Its tip rounded. Brown, dry and barky
// where it is old wood
static void draw_thuja_cord(canvas_t *canvas, const thuja_t *thuja, int index, float tall, float brightness)
{
	const thuja_cord_t *cord = &thuja->cords[index];
	float s = canvas->scale;
	float at = 0.0f;
	float period = cord->width * 1.55f;
	// (how much its own tip is new growth)
	float seed = hash_unit(index, 311 + thuja->seed);
	int point = cord->first;

	while (point >= 0 && thuja->next[point] >= 0)
	{
		thuja_point_t a = thuja->points[point];
		thuja_point_t b = thuja->points[thuja->next[point]];
		float dx = b.x - a.x;
		float dy = b.y - a.y;
		float length = sqrtf(dx * dx + dy * dy);
		float left_length = cord->length - at;
		float up = (tall - a.y) / tall;
		// (the stem's foot is wood, its scales gone; the green sets in up it)
		float wood = cord->order == 0 ? 1.0f - smooth_step(0.10f, 0.42f, up) : (cord->order == 1 ? 0.75f * (1.0f - smooth_step(0.0f, 0.07f, at)) *
			(1.0f - smooth_step(0.3f, 0.6f, up)) : 0.0f);
		float half = cord->width * 0.5f * (cord->order == 0 ? mixf(1.3f, 0.95f, smooth_step(0.0f, 0.6f, up)) : 1.0f);
		float reach = (half * 1.5f) * s + 2.0f;
		int left = (int)floorf(fminf(a.x, b.x) * s - reach);
		int right = (int)ceilf(fmaxf(a.x, b.x) * s + reach);
		int top = (int)floorf(fminf(a.y, b.y) * s - reach);
		int bottom = (int)ceilf(fmaxf(a.y, b.y) * s + reach);
		bool last = thuja->next[thuja->next[point]] < 0;

		left = left < 0 ? 0 : left;
		top = top < 0 ? 0 : top;
		right = right >= canvas->width ? canvas->width - 1 : right;
		bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
		for (int y = top; y <= bottom; y++)
		{
			for (int x = left; x <= right; x++)
			{
				float px = ((float)x + 0.5f) / s - a.x;
				float py = ((float)y + 0.5f) / s - a.y;
				float raw = (px * dx + py * dy) / fmaxf(length, 1e-6f);
				float u = clampf(raw, 0.0f, length);
				float off_x = px - dx / fmaxf(length, 1e-6f) * u;
				float off_y = py - dy / fmaxf(length, 1e-6f) * u;
				float distance = sqrtf(off_x * off_x + off_y * off_y);
				float v = (px * -dy + py * dx) / fmaxf(length, 1e-6f);
				float along = at + u;
				float phase = along / period - floorf(along / period);
				float face = along / period + 0.5f - floorf(along / period + 0.5f);
				// (a side scale: slim at its foot, fullest near its point,
				// a notch where the next one comes out from under it)
				float edge = mixf(0.86f + 0.2f * smooth_step(0.0f, 0.75f, phase) - 0.2f * smooth_step(0.86f, 1.0f, phase), 1.0f, wood);
				float here = half * edge;
				float coverage;
				float *pixel;
				float color[3];
				static const float green[3] = { 0.285f, 0.405f, 0.150f };
				static const float fresh[3] = { 0.440f, 0.560f, 0.225f };
				static const float dry[3] = { 0.420f, 0.285f, 0.175f };
				float across;
				float lightness;

				if (!last && raw > length)
				{
					// (the next piece's)
					distance = distance > here * 0.8f ? 1.0f : distance;
				}
				// (its tip drawn in, blunt)
				here *= sqrtf(clampf((left_length - u + half * 0.6f) / (half * 1.6f), 0.0f, 1.0f));
				coverage = clampf((here - distance) * s + 0.5f, 0.0f, 1.0f);
				pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				if (coverage <= 0.0f)
				{
					// (a thin shade on what it lies over)
					if (pixel[3] > 0.0f)
					{
						darken_under(pixel, fmaxf(distance - here, 0.0f), half * 0.5f, 0.10f);
					}
					continue;
				}
				across = clampf(fabsf(v) / fmaxf(here, 1e-6f), 0.0f, 1.0f);
				{
					// The middle's scale: how far inside its rhomb
					float rhomb = 0.60f * (face < 0.62f ? smooth_step(0.0f, 0.62f, face) * 0.6f + 0.4f : 1.0f - (face - 0.62f) / 0.38f);
					float inside = rhomb - across;
					float seam = 1.0f - clampf(fabsf(inside) / 0.14f, 0.0f, 1.0f);
					float gland = clampf(1.0f - across / 0.2f, 0.0f, 1.0f) * clampf(1.0f - fabsf(face - 0.72f) / 0.1f, 0.0f, 1.0f);
					float notch = across > 0.55f ? smooth_step(0.8f, 1.0f, phase) + 1.0f - smooth_step(0.0f, 0.12f, phase) : 0.0f;
					// (new growth: its last bit; the finest cords the most)
					float young = (1.0f - smooth_step(0.0f, 0.055f, left_length - u)) * (cord->order >= 2 ? 0.55f : 0.75f) + 0.14f * (float)cord->order / 3.0f;
					float blotch = value_noise((float)x / s * 23.0f + 5.0f, (float)y / s * 23.0f);
					float grain = value_noise((float)x / 2.2f + seed * 90.0f, (float)y / 2.2f);

					lightness = 1.0f + 0.13f * (inside > 0.0f ? 1.0f : 0.0f) * (0.4f + 0.6f * face);
					lightness *= 1.0f - 0.24f * seam;
					lightness *= 1.0f - 0.22f * notch * (across - 0.55f) / 0.45f;
					lightness *= 1.0f - 0.20f * smooth_step(0.72f, 1.0f, across);
					lightness *= brightness * cord->shade * (0.88f + 0.24f * blotch) * (0.94f + 0.12f * grain);
					// (darker down in the spray, towards its stem)
					lightness *= 0.86f + 0.2f * smooth_step(0.05f, 0.42f, fabsf(((float)x + 0.5f) / s - 0.5f) + 0.35f * up);
					for (int k = 0; k < 3; k++)
					{
						static const float warmer[3] = { 0.10f, 0.03f, -0.12f };
						float bark = dry[k] * (0.72f + 0.55f * value_noise(v * s / 2.6f + seed * 40.0f, along * s / 17.0f)) * (1.0f - 0.35f * across * across);

						color[k] = mixf(green[k], fresh[k], clampf(young, 0.0f, 1.0f)) * (1.0f + cord->warm * warmer[k]) * lightness;
						color[k] = mixf(color[k], color[k] * 1.25f + 0.03f, gland * 0.5f);
						color[k] = clampf(mixf(color[k], bark * brightness, wood), 0.0f, 1.0f);
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = pixel[3] > 0.0f ? color[k] * coverage + pixel[k] * (1.0f - coverage) : color[k];
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		at += length;
		point = thuja->next[point];
	}
}

// A whole spray grown and drawn, its foot at (foot_x, the picture's
// bottom), leaning by lean (radians). False: no memory
static bool draw_thuja_spray(canvas_t *canvas, random_t *random, float foot_x, float lean, float brightness)
{
	thuja_t *thuja = calloc(1, sizeof(*thuja));
	float step = THUJA_CORD_WIDTH * 0.25f;
	bool growing = true;

	if (thuja == NULL)
	{
		return false;
	}
	thuja->seed = (int)(random_next(random) & 0xFFFF);
	thuja->cells_wide = THUJA_GRID;
	thuja->cells_tall = (int)ceilf(canvas->tall * THUJA_GRID);
	thuja->cells = calloc((size_t)thuja->cells_wide * (size_t)thuja->cells_tall, sizeof(int));
	if (thuja->cells == NULL)
	{
		free(thuja);
		return false;
	}
	thuja_add_cord(thuja, random, -1, foot_x, canvas->tall - 0.005f, lean, 0.0f);
	thuja->cords[0].next_child = canvas->tall * 0.045f;
	while (growing)
	{
		growing = false;
		for (int c = 0; c < thuja->cord_count; c++)
		{
			thuja_cord_t *cord = &thuja->cords[c];

			if (cord->stopped)
			{
				continue;
			}
			cord->owed += cord->speed;
			while (cord->owed >= 1.0f && !cord->stopped)
			{
				cord->owed -= 1.0f;
				cord->stopped = !thuja_step(thuja, random, c, canvas->tall, step);
			}
			growing = growing || !cord->stopped;
		}
	}
	// The finest first, each under the one it grows from
	for (int order = 3; order >= 0; order--)
	{
		for (int c = 0; c < thuja->cord_count; c++)
		{
			if (thuja->cords[c].order == order)
			{
				draw_thuja_cord(canvas, thuja, c, canvas->tall, brightness);
			}
		}
	}
	free(thuja->cells);
	free(thuja);
	return true;
}

// The twig: a spray, and another a little behind it, in its shade, seen
// through its gaps (a branch's sprays lie one over another)
static bool draw_thuja(canvas_t *canvas, random_t *random)
{
	float lean = random_range(random, 0.08f, 0.16f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);

	return draw_thuja_spray(canvas, random, 0.5f, -lean * 1.6f, 0.62f) && draw_thuja_spray(canvas, random, 0.5f, lean, 1.0f);
}

// --- Thuja, in fans ------------------------------------------------------------------

// One cord of a thuja's fan: where it runs, how wide, how deep in the shade
// it lies, how yellow its tip
typedef struct
{
	float ax;
	float ay;
	float cx;
	float cy;
	float bx;
	float by;
	float width;                   // at its foot (a little less at its tip)
	int order;                     // 0 the fan's own axis, 1 its branchlets, 2 their lobes
	float shade;                   // all of it this bright
	float foot_shade;              // ...and its foot this much of that
	float young;                   // its tip's yellow green, 0..1
	float brown;                   // the brown of its scales' seams near its foot, 0..1
	float dry;                     // dead and brown, 0..1
	float dry_tip;                 // ...or its tip alone
} fan_cord_t;

// Something like chance, 0..1, from a place on the twig: the dry pieces'
// (not the twig's own numbers, so that its shape is the same with them)
static float dry_chance(float x, float y, float salt)
{
	float value = sinf(x * 1271.7f + y * 3117.3f + salt * 74.7f) * 43758.5f;

	return value - floorf(value);
}

// One pressed scale at (x0, y0) pointing at angle (radians, 0 up), length
// long, width wide: an egg, its far end a blunt point; dark at its foot,
// under the one below it, lightest at its far end, a thin pale line round
// that end, a dark one past it on what it lies over
static void draw_fan_scale(canvas_t *canvas, float x0, float y0, float angle, float length, float width, const float color[3], const float seam[3])
{
	float s = canvas->scale;
	float reach = (length + width) * s + 2.0f;
	int left = (int)fmaxf(floorf(x0 * s - reach), 0.0f);
	int right = (int)fminf(ceilf(x0 * s + reach), (float)(canvas->width - 1));
	int top = (int)fmaxf(floorf(y0 * s - reach), 0.0f);
	int bottom = (int)fminf(ceilf(y0 * s + reach), (float)(canvas->height - 1));
	float along_x = sinf(angle);
	float along_y = -cosf(angle);

	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float t = (px * along_x + py * along_y) / length;
			float across = (px * -along_y + py * along_x) / (0.5f * width);
			// (its outline: 1; widest a little under its middle, drawn to a blunt point)
			float up = t < 0.45f ? (t - 0.45f) / 0.52f : (t - 0.45f) / 0.55f;
			float round = t < 0.45f ? 2.2f : 1.55f;
			float out = powf(powf(fabsf(up), round) + powf(fabsf(across), round), 1.0f / round);
			float edge = (1.0f - out) * 0.5f * width * s;
			float coverage = clampf(edge + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (out > 1.0f && out < 1.3f && t > 0.2f)
			{
				darken_under(pixel, (out - 1.0f) / 0.3f, 1.0f, 0.62f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float light = (0.80f + 0.26f * smooth_step(0.1f, 0.8f, t)) * (0.86f + 0.2f * sqrtf(fmaxf(1.0f - across * across, 0.0f)));
				float rim = smooth_step(0.76f, 0.95f, out) * smooth_step(0.45f, 0.85f, t);
				float grain = 0.93f + 0.14f * value_noise((float)x / 2.0f, (float)y / 2.0f);

				for (int k = 0; k < 3; k++)
				{
					float value = mixf(color[k] * light, seam[k], rim * 0.38f) * grain;

					pixel[k] = value * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// A cord of pressed scales, flat, from its foot to its blunt tip: down its
// middle the face-on ones, rhombs, out each edge the folded ones, each
// one's point over the foot of the next. Its tip a small bud of the last
// three, yellow green
static void draw_fan_cord(canvas_t *canvas, random_t *random, const fan_cord_t *cord)
{
	static const float old_green[3] = { 0.35f, 0.525f, 0.165f };
	static const float axis_green[3] = { 0.33f, 0.465f, 0.165f };
	static const float young_green[3] = { 0.67f, 0.745f, 0.19f };
	static const float seam_green[3] = { 0.48f, 0.62f, 0.25f };
	static const float seam_brown[3] = { 0.660f, 0.440f, 0.210f };
	// (rust to straw, from one cord to the next)
	float straw = dry_chance(cord->ax, cord->ay, 3.0f);
	const float dry_brown[3] = { mixf(0.47f, 0.60f, straw), mixf(0.285f, 0.45f, straw), mixf(0.125f, 0.20f, straw) };
	const float dry_seam[3] = { 0.68f, 0.52f, 0.29f };
	float length = 0.0f;
	float last_x = cord->ax;
	float last_y = cord->ay;
	float apart;
	int steps;

	for (int i = 1; i <= 16; i++)
	{
		float x;
		float y;
		float heading;

		quadratic_at(cord->ax, cord->ay, cord->cx, cord->cy, cord->bx, cord->by, (float)i / 16.0f, &x, &y, &heading);
		length += sqrtf((x - last_x) * (x - last_x) + (y - last_y) * (y - last_y));
		last_x = x;
		last_y = y;
	}
	// (what lies under it, in its shade)
	{
		paint_t shadow = { .shadow = 0.42f, .tip_from = 1.0f };
		// (and its own body under its scales: no light through between them)
		paint_t body = { .dark = { 0.12f, 0.20f, 0.07f }, .light = { 0.18f, 0.28f, 0.10f }, .tip_from = 1.0f, .brightness = cord->shade };

		for (int i = 0; i < 6; i++)
		{
			float x0;
			float y0;
			float x1;
			float y1;
			float heading;

			quadratic_at(cord->ax, cord->ay, cord->cx, cord->cy, cord->bx, cord->by, (float)i / 6.0f, &x0, &y0, &heading);
			quadratic_at(cord->ax, cord->ay, cord->cx, cord->cy, cord->bx, cord->by, (float)(i + 1) / 6.0f, &x1, &y1, &heading);
			draw_segment(canvas, x0 + 0.004f, y0 + 0.007f, cord->width * 0.5f, x1 + 0.004f, y1 + 0.007f, cord->width * 0.46f, 0.0f, 1.0f, &shadow);
			draw_segment(canvas, x0, y0, cord->width * 0.36f, x1, y1, cord->width * (i == 5 ? 0.2f : 0.36f), 0.0f, 1.0f, &body);
		}
	}
	apart = cord->width * 0.50f;
	steps = (int)(length / apart) + 1;
	for (int i = steps; i >= 0; i--)
	{
		float t = (float)i / (float)steps;
		float x;
		float y;
		float heading;
		// (fullest past its middle, its last scales a blunt bud)
		float to_tip = (float)(steps - i) * apart / cord->width;
		float width = cord->width * mixf(0.72f, 1.0f, smooth_step(0.0f, 0.55f, t)) * mixf(0.74f, 1.0f, smooth_step(0.0f, 1.5f, to_tip)) * random_range(random, 0.94f, 1.06f);
		float young = cord->young * (1.0f - smooth_step(0.4f, 2.6f, to_tip));
		float shade = cord->shade * mixf(cord->foot_shade, 1.0f, smooth_step(0.0f, 0.75f, t)) * random_range(random, 0.94f, 1.06f);
		float brown = cord->brown * (1.0f - smooth_step(0.2f, 1.0f, t));
		float dry = fmaxf(cord->dry, cord->dry_tip * (1.0f - smooth_step(1.0f, 3.2f, to_tip)));
		float color[3];
		float seam[3];

		for (int k = 0; k < 3; k++)
		{
			float green = cord->order == 0 ? mixf(axis_green[k], old_green[k], smooth_step(0.55f, 0.95f, t)) : old_green[k];

			color[k] = mixf(mixf(green * shade, young_green[k] * fmaxf(shade, 0.9f), young), dry_brown[k] * shade, dry);
			seam[k] = mixf(mixf(seam_green[k] * shade, young_green[k] * 1.1f, young), seam_brown[k] * shade, brown);
			seam[k] = mixf(seam[k], dry_seam[k] * shade, dry);
		}
		quadratic_at(cord->ax, cord->ay, cord->cx, cord->cy, cord->bx, cord->by, t, &x, &y, &heading);
		// (the folded pair first, out each edge, its points standing off it:
		// a toothed edge; the face-on one over their inner halves)
		for (int side = -1; side <= 1; side += 2)
		{
			float slip = random_range(random, -0.28f, 0.28f) * apart;
			float out = width * random_range(random, 0.24f, 0.29f);
			float uneven = random_range(random, 0.74f, 1.14f);
			float own[3] = { color[0] * uneven, color[1] * uneven, color[2] * uneven };

			draw_fan_scale(canvas, x + cosf(heading) * (float)side * out + sinf(heading) * slip, y + sinf(heading) * (float)side * out - cosf(heading) * slip,
				heading + (float)side * mixf(0.16f, random_range(random, 0.34f, 0.5f), smooth_step(0.2f, 1.6f, to_tip)), width * random_range(random, 0.90f, 1.02f), width * 0.52f, own, seam);
		}
		{
			float uneven = random_range(random, 0.84f, 1.16f);
			float own[3] = { color[0] * uneven, color[1] * uneven, color[2] * uneven };

			draw_fan_scale(canvas, x + sinf(heading) * apart * 0.45f, y - cosf(heading) * apart * 0.45f, heading + random_range(random, -0.12f, 0.12f), width * 0.88f,
				width * 0.50f, own, seam);
		}
	}
}

// A cord's far end, from its foot, its way there and how much it bends
static void aim_fan_cord(fan_cord_t *cord, float x, float y, float heading, float bend, float length)
{
	cord->ax = x;
	cord->ay = y;
	cord->cx = x + sinf(heading) * length * 0.5f;
	cord->cy = y - cosf(heading) * length * 0.5f;
	cord->bx = cord->cx + sinf(heading + bend) * length * 0.5f;
	cord->by = cord->cy - cosf(heading + bend) * length * 0.5f;
}

// How long a shoot leaving its axis at leave (radians) is, to end on the
// outline of a pointed frond: a line back from the axis's tip at half_angle
// to it. left: how much of the axis there is past the shoot's foot
static float to_frond_outline(float left, float leave, float half_angle)
{
	return left * sinf(half_angle) / sinf(half_angle + leave);
}

// A fan (a side spray) from (x, y), its axis going off at heading, bending
// by bend, length long: a long pointed frond, its branchlets out of it both
// ways in turn, as long as to end on its outline, so its axis's tip leads;
// each of them a smaller such frond of lobes. shade: how bright, young: how
// yellow its outer tips (its inner ones stay dark). dry: how much of it
// is dry and brown (0 none, 1 a good part), most of that near its foot, a
// tip here and there
static void draw_thuja_fan(canvas_t *canvas, random_t *random, float x, float y, float heading, float bend, float length, float shade, float young, float dry)
{
	const float width = 0.0235f;
	const float half_angle = 0.64f;
	const float lobes_half_angle = 0.50f;
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	int branchlets = (int)lroundf(length / 0.064f);
	fan_cord_t axis = { .width = width, .order = 0, .shade = shade, .foot_shade = 0.82f, .young = young, .brown = 0.75f };

	aim_fan_cord(&axis, x, y, heading, bend, length);
	for (int i = 0; i < branchlets; i++)
	{
		float t = clampf(0.07f + 0.88f * ((float)i + random_range(random, -0.15f, 0.15f)) / (float)branchlets, 0.03f, 0.95f);
		float leave = 0.62f + random_range(random, -0.06f, 0.06f);
		float long_one = to_frond_outline(length * (1.0f - t), leave, half_angle) * random_range(random, 0.86f, 1.08f) * mixf(0.7f, 1.0f, smooth_step(0.05f, 0.22f, t))
			+ 0.012f;
		float outer = smooth_step(0.15f, 0.9f, t);
		float here_x;
		float here_y;
		float here;
		fan_cord_t branchlet = { .width = width * random_range(random, 0.94f, 1.06f), .order = 1, .shade = shade * mixf(0.86f, 1.04f, outer) * random_range(random, 0.94f, 1.05f),
			.foot_shade = 0.62f, .young = young * mixf(0.45f, 1.0f, outer), .brown = 0.1f };
		int lobes = (int)(long_one / 0.032f);
		float lobe_side = side;
		bool dead;

		quadratic_at(axis.ax, axis.ay, axis.cx, axis.cy, axis.bx, axis.by, t, &here_x, &here_y, &here);
		// (dead right through, or half way there)
		dead = dry_chance(here_x, here_y, 1.0f) < dry * mixf(0.38f, 0.04f, smooth_step(0.05f, 0.65f, t));
		branchlet.dry = dead ? 0.65f + 0.35f * dry_chance(here_x, here_y, 2.0f) : 0.0f;
		branchlet.dry_tip = dry_chance(here_x, here_y, 4.0f) < 0.12f * dry ? 0.85f : 0.0f;
		aim_fan_cord(&branchlet, here_x, here_y, here + side * leave, side * random_range(random, -0.05f, 0.22f), long_one);
		for (int j = 0; j < lobes; j++)
		{
			float at = 0.16f + 0.66f * ((float)j + 0.5f) / (float)lobes;
			float lobe_leave = 0.64f + random_range(random, -0.08f, 0.08f);
			float lobe_length = fminf(to_frond_outline(long_one * (1.0f - at), lobe_leave, lobes_half_angle), 0.052f) * random_range(random, 0.88f, 1.1f) + 0.008f;
			float lobe_x;
			float lobe_y;
			float lobe_heading;
			fan_cord_t lobe = { .width = width * 0.92f, .order = 2, .shade = branchlet.shade * random_range(random, 0.94f, 1.04f), .foot_shade = 0.66f,
				.young = branchlet.young * mixf(0.4f, 0.9f, at) };

			quadratic_at(branchlet.ax, branchlet.ay, branchlet.cx, branchlet.cy, branchlet.bx, branchlet.by, at, &lobe_x, &lobe_y, &lobe_heading);
			aim_fan_cord(&lobe, lobe_x, lobe_y, lobe_heading + lobe_side * lobe_leave, -lobe_side * random_range(random, -0.1f, 0.2f), lobe_length);
			lobe.dry = dead ? branchlet.dry * mixf(0.8f, 1.0f, dry_chance(lobe_x, lobe_y, 5.0f)) : dry_chance(lobe_x, lobe_y, 6.0f) < 0.07f * dry ? 0.8f : 0.0f;
			lobe.dry_tip = dry_chance(lobe_x, lobe_y, 7.0f) < 0.10f * dry ? 0.85f : 0.0f;
			draw_fan_cord(canvas, random, &lobe);
			lobe_side = -lobe_side;
		}
		draw_fan_cord(canvas, random, &branchlet);
		side = -side;
	}
	draw_fan_cord(canvas, random, &axis);
}

// A thuja's twig (Thuja occidentalis; after three pictures): a stem, brown
// at its foot, green and scaly further up, fans out of it both ways in
// turn, the lower the longer, a small one its top; others behind them in
// their shade, a young one or two before it. Fewer cords than it has, and
// thicker, a little lighter: its lobes told from afar
static void draw_thuja_fans(canvas_t *canvas, random_t *random)
{
	const float tall = canvas->tall;
	paint_t bark = { .dark = { 0.24f, 0.15f, 0.08f }, .light = { 0.66f, 0.47f, 0.30f }, .tip = { 0.44f, 0.40f, 0.17f }, .tip_from = 0.35f, .rough = 0.9f, .bumps = 0.3f };
	paint_t cut = { .dark = { 0.58f, 0.44f, 0.28f }, .light = { 0.76f, 0.62f, 0.44f }, .tip_from = 1.0f, .rough = 0.3f };
	float first = random_float(random) < 0.5f ? -1.0f : 1.0f;
	float sway = random_range(random, 0.03f, 0.07f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float ax = 0.5f + 0.5f * sway;
	float ay = tall - 0.035f;
	float bx = 0.5f - 0.6f * sway;
	float by = tall * 0.13f;
	float cx = 0.5f + 1.2f * sway;
	float cy = tall * 0.6f;
	// (one twig greener, another with more of it dry)
	float dry = mixf(0.25f, 0.9f, dry_chance(sway, first, 9.0f));
	enum { SIDES = 10, PIECES = 40 };

	// Behind: darker fans between those of the sides
	for (int i = 0; i < 6; i++)
	{
		float t = 0.14f + 0.55f * ((float)i + random_range(random, -0.2f, 0.2f)) / 6.0f;
		float side = i % 2 == 0 ? first : -first;
		float x;
		float y;
		float heading;

		quadratic_at(ax, ay, cx, cy, bx, by, t, &x, &y, &heading);
		draw_thuja_fan(canvas, random, x, y, heading + side * random_range(random, 0.34f, 0.5f), side * 0.1f, 0.40f * (1.0f - 0.4f * t), 0.66f, 0.1f, dry);
	}
	// The top: the stem's own end, a fan
	{
		float x;
		float y;
		float heading;

		quadratic_at(ax, ay, cx, cy, bx, by, 0.97f, &x, &y, &heading);
		draw_thuja_fan(canvas, random, x, y, heading, random_range(random, -0.12f, 0.12f), tall * 0.125f, 1.0f, 0.9f, dry);
	}
	// The sides', from the top down, each over the one above it
	for (int i = SIDES - 1; i >= 0; i--)
	{
		float t = 0.085f + 0.86f * ((float)i + random_range(random, -0.14f, 0.14f)) / (float)(SIDES - 1);
		float side = i % 2 == 0 ? first : -first;
		// (the lowest two small, the next the longest)
		float length = 0.67f * mixf(0.55f, 1.0f, smooth_step(0.0f, 1.6f, (float)i)) * mixf(1.0f, 0.24f, smooth_step(0.25f, 1.0f, t) * 0.55f + clampf((t - 0.25f) / 0.75f, 0.0f, 1.0f) * 0.45f) * random_range(random, 0.94f, 1.05f);
		float x;
		float y;
		float heading;

		quadratic_at(ax, ay, cx, cy, bx, by, t, &x, &y, &heading);
		draw_thuja_fan(canvas, random, x, y, heading + side * mixf(0.66f, 0.46f, t) + random_range(random, -0.07f, 0.07f), side * random_range(random, 0.10f, 0.32f), length,
			mixf(0.92f, 1.10f, t) * random_range(random, 0.92f, 1.08f), random_range(random, 0.75f, 1.0f), dry);
	}
	// The stem over their feet: bark, then its own scales setting in up it
	{
		float last_x = ax;
		float last_y = ay;

		for (int p = 1; p <= PIECES; p++)
		{
			float t = (float)p / (float)PIECES;
			float t0 = (float)(p - 1) / (float)PIECES;
			float x;
			float y;
			float heading;

			quadratic_at(ax, ay, cx, cy, bx, by, t, &x, &y, &heading);
			draw_segment(canvas, last_x, last_y, mixf(0.024f, 0.009f, powf(t0, 0.7f)), x, y, mixf(0.024f, 0.009f, powf(t, 0.7f)), t0, t, &bark);
			last_x = x;
			last_y = y;
		}
		draw_segment(canvas, ax - 0.008f, ay + 0.012f, 0.010f, ax + 0.008f, ay + 0.012f, 0.010f, 0.0f, 1.0f, &cut);
		{
			fan_cord_t scales = { .width = 0.022f, .order = 0, .shade = 0.92f, .foot_shade = 0.9f, .young = 0.0f, .brown = 1.0f };
			float x;
			float y;
			float heading;

			quadratic_at(ax, ay, cx, cy, bx, by, 0.36f, &x, &y, &heading);
			scales.ax = x;
			scales.ay = y;
			scales.cx = mixf(cx, bx, 0.36f);
			scales.cy = mixf(cy, by, 0.36f);
			scales.bx = bx;
			scales.by = by;
			draw_fan_cord(canvas, random, &scales);
		}
	}
	// Before it: a young one or two, lighter
	for (int i = 0; i < 2; i++)
	{
		float t = 0.22f + 0.30f * (float)i + random_range(random, -0.05f, 0.05f);
		float side = i % 2 == 0 ? -first : first;
		float x;
		float y;
		float heading;

		quadratic_at(ax, ay, cx, cy, bx, by, t, &x, &y, &heading);
		draw_thuja_fan(canvas, random, x, y, heading + side * random_range(random, 0.3f, 0.45f), -side * 0.1f, random_range(random, 0.20f, 0.27f), 1.04f, 0.9f, 0.0f);
	}
}

// --- Willow ----------------------------------------------------------------------------

#define WILLOW_STEPS 40                // pieces of a leaf's midrib

// A willow's leaf: from (x, y), its midrib setting off at heading (radians,
// 0 up) and bending by turn on its way, most of it past its middle
// (a sickle), length long and width wide, on a short stalk; long and
// narrow, widest before its middle, drawn out to a fine point, its rim
// finely toothed. shade: how bright, young: how much of the young leaves'
// yellower green
typedef struct
{
	float x;
	float y;
	float heading;
	float turn;
	float length;
	float width;
	float shade;
	float young;
	float seed;
} willow_leaf_t;

// How wide half of it is, 0..1, that far along (0 its stalk's end, 1 its tip)
static float willow_leaf_width(float t)
{
	if (t <= 0.0f || t >= 1.0f)
	{
		return 0.0f;
	}
	return t < 0.40f ? powf(sinf(0.5f * PI_F * t / 0.40f), 0.85f) : powf(1.0f - powf((t - 0.40f) / 0.60f, 1.55f), 1.35f);
}

static void draw_willow_leaf(canvas_t *canvas, const willow_leaf_t *leaf)
{
	static const float blade[3] = { 0.375f, 0.485f, 0.215f };
	static const float young[3] = { 0.575f, 0.650f, 0.285f };
	static const float pale[3] = { 0.62f, 0.68f, 0.33f };
	static const float rim_green[3] = { 0.47f, 0.52f, 0.20f };
	const float stalk = 0.085f;
	const float half_most = 0.5f * leaf->width;
	const int veins = 15;
	float s = canvas->scale;
	float points[WILLOW_STEPS + 1][2];
	float low_x = 1e9f;
	float low_y = 1e9f;
	float high_x = -1e9f;
	float high_y = -1e9f;
	float reach = half_most * 1.5f + 0.01f;

	points[0][0] = leaf->x;
	points[0][1] = leaf->y;
	for (int i = 0; i <= WILLOW_STEPS; i++)
	{
		if (i > 0)
		{
			float t = ((float)i - 0.5f) / (float)WILLOW_STEPS;
			float way = leaf->heading + leaf->turn * (0.22f * t + 0.78f * powf(t, 3.0f));

			points[i][0] = points[i - 1][0] + sinf(way) * leaf->length / (float)WILLOW_STEPS;
			points[i][1] = points[i - 1][1] - cosf(way) * leaf->length / (float)WILLOW_STEPS;
		}
		low_x = fminf(low_x, points[i][0]);
		low_y = fminf(low_y, points[i][1]);
		high_x = fmaxf(high_x, points[i][0]);
		high_y = fmaxf(high_y, points[i][1]);
	}
	for (int y = (int)fmaxf((low_y - reach) * s, 0.0f); y <= (int)fminf((high_y + reach) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low_x - reach) * s, 0.0f); x <= (int)fminf((high_x + reach) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float nearest = 1e9f;
			float along = 0.0f;
			float side = 1.0f;
			float *pixel;
			float t;
			float half;
			float away;
			float teeth;
			float coverage;

			// (the nearest point of its midrib)
			for (int i = 0; i < WILLOW_STEPS; i++)
			{
				float dx = points[i + 1][0] - points[i][0];
				float dy = points[i + 1][1] - points[i][1];
				float at = clampf(((px - points[i][0]) * dx + (py - points[i][1]) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
				float ox = px - points[i][0] - dx * at;
				float oy = py - points[i][1] - dy * at;
				float distance = ox * ox + oy * oy;

				if (distance < nearest)
				{
					nearest = distance;
					along = ((float)i + at) / (float)WILLOW_STEPS;
					side = dx * oy - dy * ox < 0.0f ? -1.0f : 1.0f;
				}
			}
			away = sqrtf(nearest);
			if (away > reach)
			{
				continue;
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			t = (along - stalk) / (1.0f - stalk);
			teeth = along * 64.0f + side * 0.3f;
			teeth -= floorf(teeth);
			half = half_most * willow_leaf_width(t) * (1.0f - 0.035f * teeth) + 0.0022f * smooth_step(1.0f, 0.9f, along);
			// (its stalk running into its midrib)
			half = fmaxf(half, mixf(0.0062f, 0.0f, smooth_step(0.0f, 0.5f, along)));
			coverage = clampf((half - away) * s + 0.5f, 0.0f, 1.0f);
			if (along > 0.02f && along < 0.999f)
			{
				darken_under(pixel, fmaxf(away - half, 0.0f), 0.022f, 0.62f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float out = away / fmaxf(half, 1e-5f);
				float rib_half = mixf(0.0058f, 0.0012f, smooth_step(0.0f, 0.9f, along)) * (leaf->width / 0.11f * 0.5f + 0.35f);
				float rib = 1.0f - smooth_step(rib_half * 0.55f, rib_half * 1.1f, away);
				float rib_shadow = (1.0f - smooth_step(rib_half, rib_half * 3.2f, away)) * (1.0f - rib);
				// (the side veins, curving forward to the rim, by turns each side)
				float vein_at = (t - 0.20f * out * (0.55f + 0.45f * out)) * (float)veins + (side > 0.0f ? 0.5f : 0.0f) + 0.35f * value_noise(t * 9.0f + leaf->seed * 31.0f, side * 3.0f);
				float from_vein = fabsf(vein_at - floorf(vein_at) - 0.5f) * 2.0f;
				float vein = smooth_step(0.84f, 0.98f, from_vein) * (1.0f - 0.75f * out) * smooth_step(0.02f, 0.1f, t) * smooth_step(1.0f, 0.85f, t);
				// (between them the blade puffed up a little)
				float puff = 0.97f + 0.05f * (1.0f - from_vein);
				float net = fractal_noise(t * 90.0f + leaf->seed * 17.0f, out * side * 14.0f, 2);
				float mottle = fractal_noise(px * 26.0f + leaf->seed * 9.0f, py * 26.0f, 3);
				float rim = smooth_step(half - 0.0034f, half - 0.0010f, away) * smooth_step(0.0f, 0.1f, t);
				// (one half of it a little lighter; darker by its foot and
				// along its midrib, lighter outwards and to its tip)
				float light = (side > 0.0f ? 1.03f : 0.965f) * mixf(0.84f, 1.07f, smooth_step(0.0f, 0.55f, t)) * mixf(0.93f, 1.05f, smooth_step(0.0f, 0.8f, out));

				for (int k = 0; k < 3; k++)
				{
					float green = mixf(blade[k], young[k], clampf(leaf->young + 0.22f * smooth_step(0.6f, 1.0f, t), 0.0f, 1.0f));
					float value = green * light * puff * (0.90f + 0.20f * mottle) * (0.94f + 0.12f * net);

					value = mixf(value, pale[k], 0.50f * vein);
					value *= 1.0f - 0.16f * rib_shadow;
					value = mixf(value, rim_green[k], 0.55f * rim);
					value = mixf(value, pale[k] * (0.92f + 0.12f * side * (out > 0.0f ? 1.0f : 0.0f)), along < stalk ? 1.0f : 0.88f * rib);
					value *= leaf->shade;
					pixel[k] = value * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// A willow's twig (after three pictures): a thin olive shoot, swaying, a
// long sickle of a leaf at each of its nodes, by turns each side, going
// out from it and bending up along it; by some a small one bent outwards,
// younger, a bud in some leaves' corners; on a dense one more leaves
// behind and a few hanging over before it
static void draw_willow_twig(canvas_t *canvas, random_t *random)
{
	enum { MOST_LEAVES = 64, PIECES = 60 };
	const float tall = canvas->tall;
	paint_t stem = { .dark = { 0.34f, 0.32f, 0.10f }, .light = { 0.68f, 0.60f, 0.22f }, .tip = { 0.60f, 0.62f, 0.26f }, .tip_from = 0.25f, .rough = 0.12f };
	paint_t cut = { .dark = { 0.55f, 0.48f, 0.27f }, .light = { 0.76f, 0.70f, 0.46f }, .tip_from = 1.0f };
	willow_leaf_t back[MOST_LEAVES];
	willow_leaf_t front[MOST_LEAVES];
	int back_count = 0;
	int front_count = 0;
	float dense = random_float(random);
	int nodes = 9 + (int)(dense * 3.0f);
	float first = random_float(random) < 0.5f ? -1.0f : 1.0f;
	float phase = random_range(random, 0.0f, 6.28f);
	float foot = tall - 0.03f;
	float top = tall * 0.21f;
	float way[PIECES + 1][3];

	for (int i = 0; i <= PIECES; i++)
	{
		float t = (float)i / (float)PIECES;

		way[i][0] = 0.5f + 0.030f * sinf(phase + 5.2f * t) + 0.018f * first * t;
		way[i][1] = mixf(foot, top, t);
		way[i][2] = 0.030f * 5.2f * cosf(phase + 5.2f * t) / (foot - top);
	}
	for (int n = 0; n < nodes; n++)
	{
		float t = 0.10f + 0.88f * ((float)n + random_range(random, -0.12f, 0.12f)) / (float)(nodes - 1);
		int at = (int)(clampf(t, 0.0f, 1.0f) * (float)PIECES);
		float side = n % 2 == 0 ? first : -first;
		float x = way[at][0];
		float y = way[at][1];
		// (the longest a third of the way up, shorter to the tip)
		float size = mixf(0.88f, 1.0f, smooth_step(0.0f, 0.3f, t)) * mixf(1.0f, 0.70f, smooth_step(0.4f, 1.0f, t));
		float length = 0.62f * size * random_range(random, 0.90f, 1.08f);
		float leave = mixf(0.98f, 0.52f, smooth_step(0.5f, 1.0f, t)) + random_range(random, -0.1f, 0.1f);

		front[front_count++] = (willow_leaf_t){ x, y, way[at][2] + side * leave, -side * random_range(random, 1.15f, 1.75f), length,
			length * random_range(random, 0.150f, 0.185f), random_range(random, 0.86f, 1.08f), clampf(0.55f * smooth_step(0.6f, 1.0f, t) + 0.75f * powf(random_float(random), 3.5f), 0.0f, 1.0f),
			random_float(random) };
		// (by its other side a small one, bent outwards)
		if (random_float(random) < 0.45f + 0.5f * dense)
		{
			float small = random_range(random, 0.19f, 0.27f) * mixf(1.0f, 0.85f, t);
			int up = (int)fminf((float)at + 2.0f, (float)PIECES);

			back[back_count++] = (willow_leaf_t){ way[up][0], way[up][1], -side * random_range(random, 0.42f, 0.62f), -side * random_range(random, 0.5f, 1.15f), small,
				small * random_range(random, 0.22f, 0.27f), random_range(random, 0.92f, 1.03f), random_range(random, 0.35f, 0.85f), random_float(random) };
		}
		// (a dense twig: another behind, darker)
		if (random_float(random) < 1.1f * dense - 0.15f && t < 0.85f)
		{
			float other = length * random_range(random, 0.75f, 0.95f);

			back[back_count++] = (willow_leaf_t){ x, y - 0.03f, -side * random_range(random, 0.45f, 0.95f), side * random_range(random, 0.5f, 1.1f), other,
				other * random_range(random, 0.16f, 0.195f), random_range(random, 0.76f, 0.88f), 0.0f, random_float(random) };
		}
	}
	for (int i = 0; i < back_count; i++)
	{
		draw_willow_leaf(canvas, &back[i]);
	}
	for (int i = front_count - 1; i >= 0; i--)
	{
		draw_willow_leaf(canvas, &front[i]);
	}
	for (int i = 1; i <= PIECES; i++)
	{
		float t0 = (float)(i - 1) / (float)PIECES;
		float t1 = (float)i / (float)PIECES;

		draw_segment(canvas, way[i - 1][0], way[i - 1][1], mixf(0.0155f, 0.0060f, powf(t0, 0.8f)), way[i][0], way[i][1], mixf(0.0155f, 0.0060f, powf(t1, 0.8f)), t0, t1, &stem);
	}
	draw_segment(canvas, 0.0f + way[0][0] - 0.007f, foot + 0.006f, 0.0062f, way[0][0] + 0.007f, foot + 0.006f, 0.0062f, 0.0f, 1.0f, &cut);
	// The nodes: a swelling where each leaf's stalk leaves, a bud in some
	for (int i = 0; i < front_count; i++)
	{
		const willow_leaf_t *leaf = &front[i];
		float side = leaf->turn > 0.0f ? -1.0f : 1.0f;

		draw_segment(canvas, leaf->x + side * 0.002f, leaf->y + 0.012f, 0.0085f, leaf->x + sinf(leaf->heading) * 0.022f, leaf->y - cosf(leaf->heading) * 0.022f, 0.0058f, 0.3f, 0.7f, &stem);
		if (random_float(random) < 0.7f)
		{
			draw_segment(canvas, leaf->x + side * 0.009f, leaf->y - 0.010f, 0.0062f, leaf->x + side * 0.020f, leaf->y - 0.042f, 0.0018f, 0.5f, 1.0f, &stem);
		}
	}
	// Hanging over before it, on a dense one
	for (int i = 0; i < 2 && dense > 0.45f; i++)
	{
		int at = (int)((0.30f + 0.26f * (float)i + random_range(random, -0.05f, 0.05f)) * (float)PIECES);
		float side = i == 0 ? first : random_float(random) < 0.5f ? -1.0f : 1.0f;
		float length = random_range(random, 0.48f, 0.56f);
		willow_leaf_t leaf = { way[at][0], way[at][1], side * random_range(random, 1.95f, 2.3f), side * random_range(random, 0.7f, 1.1f), length, length * 0.185f,
			random_range(random, 1.0f, 1.06f), 0.1f, random_float(random) };

		draw_willow_leaf(canvas, &leaf);
	}
}

// --- Sunflower -------------------------------------------------------------------------

// A flat blade along a bending way: a ray (petal) or a bract of a
// sunflower's head. From (x, y) at heading (radians, 0 up), length long,
// half wide at its widest; turn: how far its way bends, the most of it
// (from curl_from on) in its thin tip
typedef struct
{
	float x;
	float y;
	float heading;
	float length;
	float half;
	float turn;
	float curl_from;               // 0..1 along it: the bend from here on (0: all along)
	float shade;
	float seed;
	bool bract;
	bool under;                    // a ray's underside: duller
	float foot;                    // a ray's width at its foot, of its widest
} sunflower_blade_t;

#define SUNFLOWER_STEPS 32

// (a ray: like a flame, narrow at its foot (foot: how much of its width
// there), full before its middle, drawn in to a sharp tip)
static float sunflower_ray_width(float t, float foot)
{
	float tip = (t - 0.46f) / 0.54f;

	return t <= 0.0f || t >= 1.0f ? 0.0f : t < 0.46f ? foot + (1.0f - foot) * smooth_step(-0.10f, 0.46f, t) * (1.0f - 0.08f * (0.46f - t)) : powf(1.0f - powf(tip, 1.75f), 1.12f);
}

// (a bract: broad low, then drawn out into a long thin tail)
static float sunflower_bract_width(float t)
{
	float broad = t < 0.26f ? 0.55f + 0.45f * sinf(0.5f * PI_F * t / 0.26f) : powf(fmaxf(1.0f - (t - 0.26f) / 0.56f, 0.0f), 1.05f);

	return t <= 0.0f || t >= 1.0f ? 0.0f : fmaxf(broad, 0.050f * powf(1.0f - t, 0.7f) + 0.010f);
}

static void draw_sunflower_blade(canvas_t *canvas, const sunflower_blade_t *blade)
{
	static const float gold[3] = { 0.985f, 0.805f, 0.030f };
	static const float gold_foot[3] = { 0.945f, 0.610f, 0.008f };
	static const float gold_vein[3] = { 0.900f, 0.650f, 0.010f };
	static const float under_gold[3] = { 0.950f, 0.735f, 0.020f };
	static const float under_foot[3] = { 0.880f, 0.560f, 0.020f };
	static const float green[3] = { 0.325f, 0.372f, 0.125f };
	static const float green_foot[3] = { 0.500f, 0.560f, 0.280f };
	static const float green_vein[3] = { 0.510f, 0.540f, 0.290f };
	static const float tail[3] = { 0.360f, 0.250f, 0.180f };
	float s = canvas->scale;
	float way[SUNFLOWER_STEPS + 1][2];
	float low_x = blade->x;
	float low_y = blade->y;
	float high_x = blade->x;
	float high_y = blade->y;
	float reach = blade->half + 0.016f;

	way[0][0] = blade->x;
	way[0][1] = blade->y;
	for (int i = 1; i <= SUNFLOWER_STEPS; i++)
	{
		float t = ((float)i - 0.5f) / (float)SUNFLOWER_STEPS;
		float heading = blade->heading + blade->turn * (blade->bract ? powf(fmaxf(t - blade->curl_from, 0.0f) / (1.0f - blade->curl_from), 1.6f)
			: sinf(PI_F * fminf(t * 1.15f, 1.0f)) * 0.55f - 1.15f * powf(t, 4.0f));

		way[i][0] = way[i - 1][0] + sinf(heading) * blade->length / (float)SUNFLOWER_STEPS;
		way[i][1] = way[i - 1][1] - cosf(heading) * blade->length / (float)SUNFLOWER_STEPS;
		low_x = fminf(low_x, way[i][0]);
		low_y = fminf(low_y, way[i][1]);
		high_x = fmaxf(high_x, way[i][0]);
		high_y = fmaxf(high_y, way[i][1]);
	}
	for (int y = (int)fmaxf((low_y - reach) * s, 0.0f); y <= (int)fminf((high_y + reach) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low_x - reach) * s, 0.0f); x <= (int)fminf((high_x + reach) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float nearest = 1e9f;
			float t = 0.0f;
			float side = 1.0f;
			float away;
			float half;
			float coverage;
			float *pixel;

			for (int i = 0; i < SUNFLOWER_STEPS; i++)
			{
				float dx = way[i + 1][0] - way[i][0];
				float dy = way[i + 1][1] - way[i][1];
				float at = clampf(((px - way[i][0]) * dx + (py - way[i][1]) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
				float ox = px - way[i][0] - dx * at;
				float oy = py - way[i][1] - dy * at;

				if (ox * ox + oy * oy < nearest)
				{
					nearest = ox * ox + oy * oy;
					t = ((float)i + at) / (float)SUNFLOWER_STEPS;
					side = dx * oy - dy * ox < 0.0f ? -1.0f : 1.0f;
				}
			}
			away = sqrtf(nearest);
			if (away > reach)
			{
				continue;
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			half = blade->half * (blade->bract ? sunflower_bract_width(t) : sunflower_ray_width(t, blade->foot))
				* (1.0f + 0.05f * sinf(t * 9.0f + blade->seed * 40.0f + side));
			coverage = clampf((half - away) * s + 0.5f, 0.0f, 1.0f);
			if (t > 0.03f && t < 0.995f)
			{
				darken_under(pixel, fmaxf(away - half, 0.0f), blade->bract ? mixf(0.018f, 0.004f, smooth_step(0.45f, 0.8f, t)) : 0.014f, blade->bract ? 0.60f : 0.42f);
			}
			// (a bract's rim: a fringe of short white hairs)
			if (blade->bract && coverage < 1.0f && t > 0.06f && t < 0.72f && away < half + 0.0085f)
			{
				float strand = value_noise((t * 1.25f - (away - half) * 7.0f) * blade->length * 1100.0f + blade->seed * 700.0f, side * 5.0f);
				float hair = smooth_step(0.60f, 0.78f, strand) * (1.0f - smooth_step(0.2f, 1.0f, (away - half) / 0.0085f)) * 0.62f * (1.0f - coverage);

				for (int k = 0; k < 3; k++)
				{
					pixel[k] = mixf(pixel[k], 0.80f - 0.05f * (float)k, hair);
				}
				pixel[3] = pixel[3] + (1.0f - pixel[3]) * hair;
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float out = away / fmaxf(half, 1e-5f) * side;
				float grain = fractal_noise(out * 11.0f + blade->seed * 90.0f, t * 2.2f + blade->seed * 13.0f, 3);
				float fine = value_noise(out * 34.0f + blade->seed * 70.0f, t * 5.0f);
				float patch = fractal_noise(px * 9.0f + blade->seed * 31.0f, py * 9.0f, 3);
				float round = sqrtf(fmaxf(1.0f - out * out, 0.0f));

				for (int k = 0; k < 3; k++)
				{
					float value;

					if (blade->bract)
					{
						// (its veins: a midrib, a pair or two running up along it)
						float rib = 1.0f - smooth_step(0.0010f, 0.0030f, away);
						float along_vein = fabsf(fabsf(out) - (0.52f - 0.25f * t));
						float veins = (1.0f - smooth_step(0.0f, 0.05f, along_vein)) * smooth_step(0.75f, 0.4f, t) * smooth_step(0.02f, 0.12f, t);
						float down = value_noise(px * 420.0f, py * 420.0f);

						value = mixf(green_foot[k], green[k], smooth_step(0.0f, 0.30f, t));
						value *= (0.82f + 0.36f * patch) * (0.88f + 0.16f * round);
						value = mixf(value, green_vein[k], fmaxf(0.75f * rib, 0.38f * veins));
						value = mixf(value, green_vein[k] * 1.15f, 0.45f * smooth_step(0.86f, 0.99f, fabsf(out)) * smooth_step(0.8f, 0.6f, t));
						value = mixf(value, 0.62f, 0.10f * smooth_step(0.6f, 0.9f, down));
						value = mixf(value, tail[k] * (0.8f + 0.4f * fine), smooth_step(0.66f, 0.88f, t));
					}
					else
					{
						const float *body = blade->under ? under_gold : gold;
						const float *foot = blade->under ? under_foot : gold_foot;
						// (two folds up it, veins thin all along)
						float fold = 1.0f - smooth_step(0.0f, 0.10f, fabsf(fabsf(out) - 0.36f));
						float veins = smooth_step(0.55f, 0.85f, fine) * (0.35f + 0.65f * grain);

						value = mixf(foot[k], body[k], smooth_step(0.02f, 0.62f, t));
						value *= (0.955f + 0.09f * grain) * mixf(0.93f, 1.02f, round);
						value = mixf(value, gold_vein[k], 0.30f * veins + 0.20f * fold * (1.0f - 0.6f * t));
						value = mixf(value, foot[k] * 0.93f, 0.5f * smooth_step(0.955f, 1.0f, fabsf(out)) + 0.45f * smooth_step(0.95f, 1.0f, t));
					}
					// (in the shade it goes orange, not green)
					value *= blade->bract ? blade->shade : powf(blade->shade, k == 0 ? 0.55f : 1.6f);
					pixel[k] = value * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// A small egg or a rhomb of the head's middle at (x, y), its point at
// angle; round 1: a bead, 0: a pointed scale. Lit at its far end
static void sunflower_bead(canvas_t *canvas, float x0, float y0, float angle, float length, float width, float round, const float color[3])
{
	float s = canvas->scale;
	float reach = fmaxf(length, width) * s + 2.0f;

	for (int y = (int)fmaxf(y0 * s - reach, 0.0f); y <= (int)fminf(y0 * s + reach, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf(x0 * s - reach, 0.0f); x <= (int)fminf(x0 * s + reach, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float along = (px * sinf(angle) - py * cosf(angle)) / (0.5f * length);
			float out = (px * cosf(angle) + py * sinf(angle)) / (0.5f * width);
			float power = mixf(1.25f, 2.3f, round);
			float edge = powf(powf(fabsf(along), power) + powf(fabsf(out), power), 1.0f / power);
			float coverage = clampf((1.0f - edge) * 0.5f * width * s + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				float light = 0.62f + 0.62f * sqrtf(fmaxf(1.0f - edge * edge, 0.0f)) * (0.75f + 0.25f * along) + 0.30f * clampf(1.0f - hypotf(along - 0.25f, out) / 0.35f, 0.0f, 1.0f);

				pixel[k] = color[k] * light * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A sunflower's head (Helianthus annuus; after a photograph), from above:
// two rings of golden rays; its middle in spirals: the inner florets shut,
// dark beads, pointed scales towards the very middle; round them a broad
// ring of open ones, dark brown tubes leaning outwards, a yellow tuft on
// each, thickest by the rays
static void draw_sunflower_head(canvas_t *canvas, random_t *random)
{
	const float middle = 0.5f;
	const float disc = 0.262f;
	const float shut = 0.160f;
	const float dark[3] = { 0.115f, 0.050f, 0.022f };
	const float bead_brown[3] = { 0.305f, 0.215f, 0.135f };
	const float bead_dark[3] = { 0.225f, 0.165f, 0.145f };
	const float seed_rust[3] = { 0.400f, 0.215f, 0.100f };
	const float seed_straw[3] = { 0.470f, 0.390f, 0.255f };
	const float rust[3] = { 0.50f, 0.235f, 0.045f };
	const float pollen[3] = { 0.93f, 0.71f, 0.045f };
	float s = canvas->scale;
	float turn = random_range(random, 0.0f, 6.28f);

	// (three rings: the lowest broad footed, dark orange, seen only between
	// the feet of the others)
	for (int ring = 0; ring < 3; ring++)
	{
		int count = ring == 0 ? 23 : ring == 1 ? 19 : 21;

		for (int i = 0; i < count; i++)
		{
			float angle = turn * (float)(ring + 1) + ((float)i + random_range(random, -0.30f, 0.30f)) * 2.0f * PI_F / (float)count;
			float from = ring == 0 ? 0.215f : random_range(random, 0.222f, 0.240f);
			sunflower_blade_t ray = { .x = middle + sinf(angle) * from, .y = middle - cosf(angle) * from, .heading = angle + random_range(random, -0.13f, 0.13f),
				.length = random_range(random, 0.225f, 0.272f) * (ring == 0 ? 0.90f : 1.0f), .half = random_range(random, 0.044f, 0.063f), .turn = random_range(random, -0.55f, 0.55f),
				.shade = ring == 0 ? random_range(random, 0.80f, 0.87f) : ring == 1 ? random_range(random, 0.90f, 0.96f) : random_range(random, 0.98f, 1.015f), .seed = random_float(random),
				.foot = ring == 0 ? 0.75f : random_range(random, 0.16f, 0.30f) };

			draw_sunflower_blade(canvas, &ray);
		}
	}
	// The disc's ground: dark, rusty out to its edge, its shade on the rays' feet
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float px = ((float)x + 0.5f) / s - middle;
			float py = ((float)y + 0.5f) / s - middle;
			float r = hypotf(px, py);
			float ragged = 0.016f * value_noise(atan2f(py, px) * 19.0f + 90.0f, 3.0f) + 0.008f * value_noise(atan2f(py, px) * 61.0f + 290.0f, 7.0f);
			float coverage = clampf((disc - 0.030f + ragged - r) * s + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (r > disc + 0.05f)
			{
				continue;
			}
			darken_under(pixel, fmaxf(r - disc + 0.020f - ragged, 0.0f), 0.045f, 0.50f);
			for (int k = 0; k < 3; k++)
			{
				float value = mixf(dark[k], rust[k] * 0.55f, smooth_step(shut - 0.01f, shut + 0.03f, r)) * (0.7f + 0.6f * fractal_noise(px * 130.0f + 40.0f, py * 130.0f + 40.0f, 2));

				pixel[k] = value * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
	// The shut florets, from the outer ones in
	{
		const float step = 0.00585f;
		int count = (int)((shut / step) * (shut / step));

		for (int n = count; n >= 1; n--)
		{
			float r = step * sqrtf((float)n);
			float angle = (float)n * 2.39996323f + turn;
			float inner = 1.0f - smooth_step(0.040f, 0.120f, r);
			float tone = random_range(random, 0.86f, 1.14f) * mixf(0.86f, 1.14f, hash_unit(n, 311));
			float x = middle + sinf(angle) * r;
			float y = middle - cosf(angle) * r;
			float kind_of = hash_unit(n, 149);
			float patch = fractal_noise(x * 17.0f + turn * 10.0f, y * 17.0f, 3);
			float color[3];

			for (int k = 0; k < 3; k++)
			{
				float own = mixf(bead_brown[k], bead_dark[k], clampf(inner + 0.5f * (patch - 0.5f), 0.0f, 1.0f));

				// (no two alike: some rusty, some straw, some nearly black)
				own = mixf(own, seed_rust[k], 0.38f * smooth_step(0.62f, 0.95f, kind_of));
				own = mixf(own, seed_straw[k], 0.30f * smooth_step(0.30f, 0.02f, kind_of));
				own *= mixf(0.68f, 1.0f, smooth_step(0.04f, 0.24f, hash_unit(n, 577))) * mixf(1.0f, 0.80f, inner);
				color[k] = own * tone * (0.68f + 0.64f * patch) * mixf(1.0f, 0.75f, 1.0f - smooth_step(0.0f, 0.03f, r));
			}
			sunflower_bead(canvas, x, y, angle + PI_F, mixf(0.0104f, 0.0175f, inner) * mixf(1.0f, 0.55f, 1.0f - smooth_step(0.0f, 0.03f, r)), mixf(0.0100f, 0.0084f, inner), 1.0f - inner, color);
			if (inner < 0.5f && random_float(random) < 0.16f)
			{
				float speck[3] = { 0.62f, 0.48f, 0.08f };

				sunflower_bead(canvas, x + 0.0050f, y + 0.0030f, 0.0f, 0.0028f, 0.0028f, 1.0f, speck);
			}
		}
	}
	// The open ones: a rusty collar where they start, tubes leaning out, tufts
	for (int n = 0; n < 420; n++)
	{
		float angle = random_range(random, 0.0f, 2.0f * PI_F);
		float r = shut + random_range(random, -0.002f, 0.020f);
		float tone = random_range(random, 0.5f, 1.2f);
		float color[3] = { rust[0] * tone, rust[1] * tone, rust[2] * tone };

		sunflower_bead(canvas, middle + sinf(angle) * r, middle - cosf(angle) * r, angle + random_range(random, -1.2f, 1.2f), random_range(random, 0.006f, 0.011f),
			random_range(random, 0.0026f, 0.0042f), 0.4f, color);
		if (n % 6 == 0)
		{
			sunflower_bead(canvas, middle + sinf(angle) * r, middle - cosf(angle) * r, angle, 0.0052f, 0.0046f, 0.8f, pollen);
		}
	}
	// (the outermost: some further out over the rays' feet, some not there)
	{
		const float step = 0.0122f;
		int from = (int)(((shut + 0.014f) / step) * ((shut + 0.014f) / step));
		int to = (int)(((disc + 0.006f) / step) * ((disc + 0.006f) / step));

		for (int pass = 0; pass < 2; pass++)
		{
			for (int n = from; n <= to; n++)
			{
				float r = step * sqrtf((float)n);
				float angle = (float)n * 2.39996323f + turn;
				float rim = smooth_step(disc - 0.022f, disc, r);
				float edge = disc - 0.010f + 0.022f * (value_noise(sinf(angle) * 7.0f + 50.0f, cosf(angle) * 7.0f + 50.0f) - 0.35f);
				float lean = angle + (0.10f + 0.30f * rim) * (2.0f * hash_unit(n, 71) - 1.0f);
				float x;
				float y;

				if (r > edge)
				{
					continue;
				}
				r += 0.010f * rim * (hash_unit(n, 73) - 0.4f);
				x = middle + sinf(angle) * r;
				y = middle - cosf(angle) * r;
				float outer = smooth_step(shut + 0.045f, disc - 0.010f, r);

				if (pass == 0)
				{
					float tone = random_range(random, 0.75f, 1.25f);
					float tube[3] = { 0.200f * tone, 0.100f * tone, 0.055f * tone };
					float cup[3] = { rust[0] * 0.85f * tone, rust[1] * 0.75f * tone, rust[2] * tone };

					sunflower_bead(canvas, x - sinf(angle) * 0.017f + cosf(angle) * 0.006f, y + cosf(angle) * 0.017f + sinf(angle) * 0.006f, lean + 0.25f, 0.016f, 0.0042f, 0.3f, cup);
					sunflower_bead(canvas, x - sinf(angle) * 0.017f - cosf(angle) * 0.006f, y + cosf(angle) * 0.017f - sinf(angle) * 0.006f, lean - 0.25f, 0.016f, 0.0042f, 0.3f, cup);
					sunflower_bead(canvas, x - sinf(angle) * 0.0085f, y + cosf(angle) * 0.0085f, lean, 0.0200f, 0.0078f, 0.9f, tube);
				}
				else
				{
					// (a tuft: a knot of grains; by the rays a longer one, forked)
					int grains = 6 + (int)(6.0f * outer);

					for (int g = 0; g < grains; g++)
					{
						float at = random_range(random, 0.0f, 1.0f);
						float gx = x + sinf(lean) * (at * mixf(0.0060f, 0.0185f, outer) - 0.002f) + cosf(lean) * random_range(random, -0.0038f, 0.0038f);
						float gy = y - cosf(lean) * (at * mixf(0.0060f, 0.0185f, outer) - 0.002f) + sinf(lean) * random_range(random, -0.0038f, 0.0038f);
						float tone = random_range(random, 0.72f, 1.08f);
						float color[3] = { pollen[0] * tone, pollen[1] * tone, pollen[2] };

						sunflower_bead(canvas, gx, gy, lean, 0.0056f, 0.0052f, 1.0f, color);
					}
				}
			}
		}
	}
}

// ...and from below: the rays' undersides, over them its green bracts in
// three tiers, broad, veined, fringed with white hairs, each drawn out into
// a thin brown tail curling its own way; the stalk's top, pale and downy
static void draw_sunflower_under(canvas_t *canvas, random_t *random)
{
	static const struct { int count; float from; float length; float half; float shade; } tiers[3] = {
		{ 21, 0.150f, 0.215f, 0.052f, 0.84f }, { 11, 0.085f, 0.285f, 0.080f, 0.96f }, { 8, 0.030f, 0.245f, 0.070f, 1.10f },
	};
	const float middle = 0.5f;
	float s = canvas->scale;
	float turn = random_range(random, 0.0f, 6.28f);

	for (int ring = 0; ring < 2; ring++)
	{
		const int count = 17;

		for (int i = 0; i < count; i++)
		{
			float angle = turn + ((float)i + 0.5f * (float)ring + random_range(random, -0.16f, 0.16f)) * 2.0f * PI_F / (float)count;
			sunflower_blade_t ray = { .x = middle + sinf(angle) * 0.225f, .y = middle - cosf(angle) * 0.225f, .heading = angle + random_range(random, -0.08f, 0.08f),
				.length = random_range(random, 0.240f, 0.268f), .half = random_range(random, 0.050f, 0.059f), .turn = random_range(random, -0.3f, 0.3f), .shade = random_range(random, 0.94f, 1.02f),
				.seed = random_float(random), .under = true, .foot = 0.6f };

			draw_sunflower_blade(canvas, &ray);
		}
	}
	// (green under the bracts: no gap in between)
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float r = hypotf(((float)x + 0.5f) / s - middle, ((float)y + 0.5f) / s - middle);
			float coverage = clampf((0.235f - r) * s + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			for (int k = 0; k < 3 && coverage > 0.0f; k++)
			{
				const float ground[3] = { 0.150f, 0.190f, 0.055f };

				pixel[k] = ground[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
	for (int tier = 0; tier < 3; tier++)
	{
		for (int i = 0; i < tiers[tier].count; i++)
		{
			float angle = turn * (float)(tier + 2) + ((float)i + random_range(random, -0.17f, 0.17f)) * 2.0f * PI_F / (float)tiers[tier].count;
			sunflower_blade_t bract = { .x = middle + sinf(angle) * tiers[tier].from, .y = middle - cosf(angle) * tiers[tier].from, .heading = angle + random_range(random, -0.07f, 0.07f),
				.length = tiers[tier].length * random_range(random, 0.9f, 1.1f), .half = tiers[tier].half * random_range(random, 0.92f, 1.12f),
				.turn = random_range(random, 0.4f, 1.9f) * (random_float(random) < 0.5f ? -1.0f : 1.0f), .curl_from = 0.50f, .shade = tiers[tier].shade * random_range(random, 0.93f, 1.07f),
				.seed = random_float(random), .bract = true };

			draw_sunflower_blade(canvas, &bract);
		}
	}
	// The stalk's top: pale green, downy
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float px = ((float)x + 0.5f) / s - middle;
			float py = ((float)y + 0.5f) / s - middle;
			float r = hypotf(px, py);
			float fringe = 0.012f * value_noise(atan2f(py, px) * 46.0f + 300.0f, 1.0f);
			float coverage = clampf((0.040f + fringe - r) * s * 0.4f + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (r > 0.09f)
			{
				continue;
			}
			darken_under(pixel, fmaxf(r - 0.044f, 0.0f), 0.035f, 0.5f);
			for (int k = 0; k < 3; k++)
			{
				const float pale[3] = { 0.62f, 0.67f, 0.42f };
				float value = pale[k] * (0.82f + 0.3f * fractal_noise(px * 160.0f + 60.0f, py * 160.0f + 60.0f, 3)) * (1.05f - 0.25f * smooth_step(0.0f, 0.045f, r));

				pixel[k] = value * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// How far a point is from a line through points (each the one after the
// last's end), and how far along it (0..1) the nearest is
static float from_polyline(const float (*points)[2], int count, float x, float y, float *along)
{
	float nearest = 1e9f;

	for (int i = 0; i + 1 < count; i++)
	{
		float dx = points[i + 1][0] - points[i][0];
		float dy = points[i + 1][1] - points[i][1];
		float t = clampf(((x - points[i][0]) * dx + (y - points[i][1]) * dy) / fmaxf(dx * dx + dy * dy, 1e-9f), 0.0f, 1.0f);
		float away = hypotf(x - points[i][0] - dx * t, y - points[i][1] - dy * t);

		if (away < nearest)
		{
			nearest = away;
			*along = ((float)i + t) / (float)(count - 1);
		}
	}
	return nearest;
}

#define SUNFLOWER_RIM 25               // one side of its leaf's rim, from its tip to its stalk
#define SUNFLOWER_VEINS 24
#define SUNFLOWER_VEIN_POINTS 17

// A sunflower's leaf (after a photograph): a broad heart, drawn out to its
// tip, its rim saw toothed, on a thick stalk; pale veins, a midrib, two
// strong ones up from its foot, others off them, bending up along the
// rim, a fine net between; dark green, puffed up between its veins
static void draw_sunflower_leaf(canvas_t *canvas, random_t *random)
{
	// (across from its midrib, down from its tip)
	static const float rim[SUNFLOWER_RIM][2] = {
		{ 0.000f, 0.012f }, { 0.014f, 0.052f }, { 0.048f, 0.098f }, { 0.095f, 0.150f }, { 0.146f, 0.200f }, { 0.196f, 0.250f }, { 0.240f, 0.300f }, { 0.280f, 0.355f },
		{ 0.314f, 0.415f }, { 0.343f, 0.480f }, { 0.364f, 0.545f }, { 0.376f, 0.605f }, { 0.378f, 0.655f }, { 0.369f, 0.705f }, { 0.350f, 0.752f }, { 0.322f, 0.795f },
		{ 0.285f, 0.830f }, { 0.242f, 0.857f }, { 0.200f, 0.868f }, { 0.160f, 0.856f }, { 0.122f, 0.828f }, { 0.090f, 0.803f }, { 0.060f, 0.795f }, { 0.036f, 0.806f },
		{ 0.018f, 0.832f },
	};
	// Its veins: where from, by way of, to (across, down), how thick
	static const float veins[12][7] = {
		{ 0.000f, 0.815f, 0.150f, 0.690f, 0.245f, 0.260f, 1.0f }, { 0.000f, 0.625f, 0.165f, 0.490f, 0.175f, 0.185f, 0.8f }, { 0.000f, 0.445f, 0.100f, 0.360f, 0.085f, 0.140f, 0.6f },
		{ 0.000f, 0.290f, 0.055f, 0.230f, 0.040f, 0.105f, 0.45f }, { 0.062f, 0.765f, 0.200f, 0.750f, 0.340f, 0.690f, 0.55f }, { 0.105f, 0.715f, 0.250f, 0.700f, 0.355f, 0.590f, 0.5f },
		{ 0.160f, 0.625f, 0.290f, 0.590f, 0.335f, 0.480f, 0.5f }, { 0.198f, 0.510f, 0.275f, 0.470f, 0.290f, 0.390f, 0.4f }, { 0.040f, 0.785f, 0.110f, 0.780f, 0.200f, 0.845f, 0.4f },
		{ 0.000f, 0.700f, 0.055f, 0.660f, 0.115f, 0.640f, 0.3f }, { 0.095f, 0.545f, 0.150f, 0.520f, 0.200f, 0.500f, 0.25f }, { 0.000f, 0.530f, 0.050f, 0.480f, 0.110f, 0.470f, 0.25f },
	};
	// ...and which of them it leaves, how far along that (-1: the midrib)
	static const float off[12][2] = {
		{ -1.0f, 0.0f }, { -1.0f, 0.0f }, { -1.0f, 0.0f }, { -1.0f, 0.0f }, { 0.0f, 0.22f }, { 0.0f, 0.36f }, { 0.0f, 0.52f }, { 0.0f, 0.70f }, { 0.0f, 0.09f }, { -1.0f, 0.0f },
		{ 1.0f, 0.34f }, { -1.0f, 0.0f },
	};
	const float green[3] = { 0.250f, 0.365f, 0.145f };
	const float light_green[3] = { 0.310f, 0.430f, 0.175f };
	const float vein_green[3] = { 0.600f, 0.665f, 0.330f };
	float s = canvas->scale;
	float side_scale[2] = { random_range(random, 0.98f, 1.04f), random_range(random, 0.98f, 1.04f) };
	float seed = random_range(random, 10.0f, 300.0f);
	float lines[SUNFLOWER_VEINS][SUNFLOWER_VEIN_POINTS][2];
	float corners[2 * SUNFLOWER_RIM * 4][2];
	int corner_count = 0;
	const float midrib[2][2] = { { 0.5f, 0.985f }, { 0.5f, 0.018f } };

	for (int v = 0; v < SUNFLOWER_VEINS; v++)
	{
		const float *vein = veins[v / 2];
		float from[6] = { vein[0], vein[1], vein[2], vein[3], vein[4], vein[5] };
		float side = v % 2 == 0 ? -1.0f : 1.0f;
		float slip = vein[0] == 0.0f && v / 2 > 0 ? 0.014f * side : 0.0f;

		// (one off another vein: from where it is on that)
		if (off[v / 2][0] >= 0.0f)
		{
			const float *mother = veins[(int)off[v / 2][0]];
			float heading;

			quadratic_at(mother[0], mother[1], mother[2], mother[3], mother[4], mother[5], off[v / 2][1] + 0.02f * side, &from[0], &from[1], &heading);
		}
		for (int i = 0; i < SUNFLOWER_VEIN_POINTS; i++)
		{
			float x;
			float y;
			float heading;

			quadratic_at(from[0], from[1] + slip, from[2], from[3] + slip, from[4], from[5], (float)i / (float)(SUNFLOWER_VEIN_POINTS - 1), &x, &y, &heading);
			lines[v][i][0] = 0.5f + side * x * side_scale[v % 2];
			lines[v][i][1] = y;
		}
	}
	// The rim with its teeth: each a long back, a short front, towards the tip
	for (int half = 0; half < 2; half++)
	{
		float side = half == 0 ? 1.0f : -1.0f;

		for (int n = 0; n < SUNFLOWER_RIM - 1; n++)
		{
			int i = half == 0 ? n : SUNFLOWER_RIM - 1 - n;
			int next = half == 0 ? i + 1 : i - 1;
			float ax = rim[i][0];
			float ay = rim[i][1];
			int upper = half == 0 ? i : next;
			bool toothed = upper >= 2 && upper <= 18;

			corners[corner_count][0] = 0.5f + side * ax * side_scale[half];
			corners[corner_count++][1] = ay;
			if (toothed)
			{
				// (the tooth's point: near the segment's upper end, out from it)
				float ux = rim[upper][0];
				float uy = rim[upper][1];
				float lx = rim[upper + 1][0];
				float ly = rim[upper + 1][1];
				float long_one = hypotf(lx - ux, ly - uy);
				float out_x = (ly - uy) / long_one;
				float out_y = -(lx - ux) / long_one;
				float tooth = random_range(random, 0.009f, 0.014f);
				float at = random_range(random, 0.10f, 0.24f);
				float mid = random_range(random, 0.50f, 0.60f);
				float first[2] = { mixf(ux, lx, at) + out_x * tooth, mixf(uy, ly, at) + out_y * tooth };
				float dip[2] = { mixf(ux, lx, mid) + out_x * 0.002f, mixf(uy, ly, mid) + out_y * 0.002f };
				float second[2] = { mixf(ux, lx, mid + 0.06f) + out_x * tooth * 0.55f, mixf(uy, ly, mid + 0.06f) + out_y * tooth * 0.55f };
				const float *order[3] = { half == 0 ? first : second, dip, half == 0 ? second : first };

				for (int p = 0; p < 3; p++)
				{
					corners[corner_count][0] = 0.5f + side * order[p][0] * side_scale[half];
					corners[corner_count++][1] = order[p][1];
				}
			}
		}
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float nearest = 1e9f;
			bool inside = false;
			float along;
			float from_mid;
			float stalk;
			float blade;
			float vein = 0.0f;
			float hollow = 1e9f;
			float coverage;

			if (py > 0.90f && fabsf(px - 0.5f) > 0.03f)
			{
				continue;
			}
			for (int i = 0, j = corner_count - 1; i < corner_count; j = i++)
			{
				float dx = corners[j][0] - corners[i][0];
				float dy = corners[j][1] - corners[i][1];
				float t = clampf(((px - corners[i][0]) * dx + (py - corners[i][1]) * dy) / fmaxf(dx * dx + dy * dy, 1e-9f), 0.0f, 1.0f);

				nearest = fminf(nearest, hypotf(px - corners[i][0] - dx * t, py - corners[i][1] - dy * t));
				if ((corners[i][1] > py) != (corners[j][1] > py) && px < dx * (py - corners[i][1]) / dy + corners[i][0])
				{
					inside = !inside;
				}
			}
			blade = clampf((inside ? nearest : -nearest) * s + 0.5f, 0.0f, 1.0f);
			from_mid = from_polyline(midrib, 2, px, py, &along);
			// (its stalk, going over into its midrib)
			{
				float thick = mixf(0.0165f, 0.0052f, smooth_step(0.0f, 0.30f, along)) * mixf(1.0f, 0.22f, smooth_step(0.30f, 1.0f, along));

				stalk = clampf((thick - from_mid) * s + 0.5f, 0.0f, 1.0f) * (along > 0.002f ? 1.0f : 0.0f);
				hollow = fmaxf(from_mid - thick, 0.0f);
			}
			coverage = fmaxf(blade, along < 0.25f ? stalk : 0.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int v = 0; v < SUNFLOWER_VEINS; v++)
			{
				float at = 0.0f;
				float away = from_polyline(lines[v], SUNFLOWER_VEIN_POINTS, px, py, &at);
				float thick = 0.0040f * veins[v / 2][6] * (1.0f - 0.85f * at);

				vein = fmaxf(vein, clampf((thick - away) * s + 0.6f, 0.0f, 1.0f) * (1.0f - 0.80f * at * at));
				hollow = fminf(hollow, fmaxf(away - thick, 0.0f) / (0.4f + 0.6f * veins[v / 2][6]));
			}
			{
				// (the net: cells between the veins, two sizes)
				float net = 0.0f;

				for (int size = 0; size < 2; size++)
				{
					float cells = size == 0 ? 27.0f : 72.0f;
					float gx = px * cells + 1.2f * value_noise(px * 14.0f + seed, py * 14.0f);
					float gy = py * cells + 1.2f * value_noise(px * 14.0f, py * 14.0f + seed);
					float first = 9.0f;
					float second = 9.0f;

					for (int c = 0; c < 9; c++)
					{
						int cx = (int)floorf(gx) + c % 3 - 1;
						int cy = (int)floorf(gy) + c / 3 - 1;
						float d = hypotf((float)cx + hash_unit(cx + 7, cy + size * 91) - gx, (float)cy + hash_unit(cx + 57, cy + 13 + size * 91) - gy);

						if (d < first)
						{
							second = first;
							first = d;
						}
						else
						{
							second = fminf(second, d);
						}
					}
					net = fmaxf(net, (1.0f - smooth_step(0.02f, size == 0 ? 0.085f : 0.14f, second - first)) * (size == 0 ? 0.17f : 0.11f));
				}
				for (int k = 0; k < 3; k++)
				{
					float patch = fractal_noise(px * 6.5f + seed, py * 6.5f + seed, 4);
					float grain = fractal_noise(px * 170.0f + seed, py * 170.0f, 2);
					float puff = mixf(0.84f, 1.05f, smooth_step(0.0f, 0.026f, hollow));
					float value = mixf(green[k], light_green[k], smooth_step(0.38f, 0.72f, patch)) * puff * (0.86f + 0.28f * grain);
					float stem = vein_green[k] * (0.86f + 0.24f * grain) * (0.82f + 0.24f * clampf(1.0f - from_mid / 0.016f, 0.0f, 1.0f));

					value = mixf(value, vein_green[k], net);
					value = mixf(value, light_green[k] * 1.05f, 0.5f * (inside ? 1.0f - smooth_step(0.0f, 0.006f, nearest) : 1.0f));
					value = mixf(value, vein_green[k], 0.88f * vein);
					value = mixf(value, stem, stalk);
					pixel[k] = value * coverage;
				}
				pixel[3] = coverage;
			}
		}
	}
}

static void cell_distances(float x, float y, float cell_size, int seed, float *nearest, float *second);

// --- Cherry ----------------------------------------------------------------------------

// A pixel painted over: its color kept clean where what is under it is clear
static void lay_over(float *pixel, const float color[3], float coverage)
{
	float alpha = coverage + pixel[3] * (1.0f - coverage);

	if (alpha <= 0.0f)
	{
		return;
	}
	for (int k = 0; k < 3; k++)
	{
		pixel[k] = (color[k] * coverage + pixel[k] * pixel[3] * (1.0f - coverage)) / alpha;
	}
	pixel[3] = alpha;
}

#define CHERRY_STEPS 20
#define CHERRY_TEETH 31.0f             // a side
#define CHERRY_VEINS 8.5f

// A cherry's leaf: from its stalk's foot, heading (0 up), turning by turn
// over its length; folded: how much of its half on fold_side is folded up
// along the midrib, narrower, its pale underside showing (0: flat)
typedef struct
{
	float x;
	float y;
	float heading;
	float turn;
	float length;
	float width;
	float shade;
	float young;                   // 0: dark green, 1: yellow green
	float bronze;                  // the first ones out, by the flowers: red brown at their rims
	float folded;
	float fold_side;
	float stalk;                   // its stalk's share of the length
	float seed;
} cherry_leaf_t;

// How wide half of it is, 0..1: an egg, its tip drawn out to a point
static float cherry_leaf_width(float t)
{
	if (t <= 0.0f || t >= 1.0f)
	{
		return 0.0f;
	}
	return t < 0.42f ? powf(sinf(0.5f * PI_F * t / 0.42f), 1.0f) : powf(cosf(0.5f * PI_F * (t - 0.42f) / 0.58f), 1.22f) * mixf(1.0f, 0.62f, smooth_step(0.60f, 0.93f, t));
}

static void draw_cherry_leaf(canvas_t *canvas, const cherry_leaf_t *leaf)
{
	static const float blade[3] = { 0.215f, 0.400f, 0.105f };
	static const float light_green[3] = { 0.320f, 0.500f, 0.115f };
	static const float young_green[3] = { 0.440f, 0.560f, 0.115f };
	static const float under_green[3] = { 0.520f, 0.625f, 0.250f };
	static const float rib_green[3] = { 0.590f, 0.640f, 0.200f };
	static const float vein_green[3] = { 0.450f, 0.560f, 0.200f };
	static const float bronze[3] = { 0.440f, 0.250f, 0.070f };
	const float half_most = 0.5f * leaf->width;
	const float s = canvas->scale;
	const float reach = half_most * 1.25f + 0.02f;
	float points[CHERRY_STEPS + 1][2];
	float low_x = leaf->x;
	float low_y = leaf->y;
	float high_x = leaf->x;
	float high_y = leaf->y;

	points[0][0] = leaf->x;
	points[0][1] = leaf->y;
	for (int i = 1; i <= CHERRY_STEPS; i++)
	{
		float t = ((float)i - 0.5f) / (float)CHERRY_STEPS;
		float way = leaf->heading + leaf->turn * (0.45f * t + 0.55f * t * t);

		points[i][0] = points[i - 1][0] + sinf(way) * leaf->length / (float)CHERRY_STEPS;
		points[i][1] = points[i - 1][1] - cosf(way) * leaf->length / (float)CHERRY_STEPS;
		low_x = fminf(low_x, points[i][0]);
		low_y = fminf(low_y, points[i][1]);
		high_x = fmaxf(high_x, points[i][0]);
		high_y = fmaxf(high_y, points[i][1]);
	}
	for (int y = (int)fmaxf((low_y - reach) * s, 0.0f); y <= (int)fminf((high_y + reach) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low_x - reach) * s, 0.0f); x <= (int)fminf((high_x + reach) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float along = 0.0f;
			float away = from_polyline((const float (*)[2])points, CHERRY_STEPS + 1, px, py, &along);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			int piece = (int)fminf(along * (float)CHERRY_STEPS, (float)CHERRY_STEPS - 1.0f);
			float side;
			float t;
			float half;
			float stalk_half;
			float tooth;
			float fold;
			float coverage;
			float color[3];

			if (away > reach)
			{
				continue;
			}
			side = (points[piece + 1][0] - points[piece][0]) * (py - points[piece][1]) - (points[piece + 1][1] - points[piece][1]) * (px - points[piece][0]) < 0.0f ? -1.0f : 1.0f;
			t = (along - leaf->stalk) / (1.0f - leaf->stalk);
			fold = side == leaf->fold_side ? leaf->folded : 0.0f;
			// (teeth: rising slowly towards the tip, a step back in; every
			// one a little its own)
			tooth = t * CHERRY_TEETH + away / fmaxf(leaf->length, 1e-4f) * 5.0f * (1.0f - fold) + 0.5f * side;
			{
				float one = hash_unit((int)floorf(tooth) + (int)(leaf->seed * 900.0f), side > 0.0f ? 5 : 9);

				tooth -= floorf(tooth);
				tooth = powf(tooth, 1.3f) * (0.65f + 0.7f * one);
			}
			half = half_most * cherry_leaf_width(t) * mixf(1.0f, 0.44f, fold) * (1.0f + 0.05f * (value_noise(t * 5.0f + leaf->seed * 50.0f, side * 3.0f) - 0.5f));
			half += half_most * 0.052f * (tooth - 0.45f) * smooth_step(0.05f, 0.16f, t) * smooth_step(1.0f, 0.93f, t) * (1.0f - 0.45f * fold);
			stalk_half = leaf->length * mixf(0.0110f, 0.0012f, powf(clampf(along, 0.0f, 1.0f), 0.55f)) + 0.0006f;
			half = along < 0.997f ? fmaxf(half, stalk_half) : half;
			coverage = clampf((half - away) * s + 0.5f, 0.0f, 1.0f);
			if (along > 0.01f && along < 0.999f)
			{
				darken_under(pixel, fmaxf(away - half, 0.0f), 0.02f, 0.5f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float out = clampf(away / fmaxf(half, 1e-5f), 0.0f, 1.0f);
				float whole = cherry_leaf_width(t);
				float rib = 1.0f - smooth_step(stalk_half * 0.6f, stalk_half * 1.15f, away);
				float rib_shadow = (1.0f - smooth_step(stalk_half, stalk_half + leaf->length * 0.022f, away)) * (1.0f - rib);
				// (side veins: out of the midrib, bending forward along the rim)
				float vein_at = (t - whole * (0.12f * out + 0.15f * out * out)) * CHERRY_VEINS + (side > 0.0f ? 0.45f : 0.0f)
					+ 0.55f * (value_noise(t * 4.0f + leaf->seed * 31.0f, side * 3.0f + out * 1.3f) - 0.5f);
				float within = vein_at - floorf(vein_at);
				float to_vein = fminf(within, 1.0f - within) / CHERRY_VEINS;
				float vein = (1.0f - smooth_step(0.0016f, 0.0062f, to_vein)) * (1.0f - 0.55f * out) * smooth_step(1.0f, 0.86f, out) * smooth_step(0.015f, 0.05f, t) * smooth_step(0.97f, 0.85f, t);
				float groove = (1.0f - smooth_step(0.006f, 0.028f, to_vein)) * (1.0f - 0.5f * out);
				// (from vein to vein puffed up: lit on the one side)
				float puff = sinf(within * 2.0f * PI_F) * smooth_step(0.05f, 0.4f, out);
				float nearest;
				float second;
				float net;
				float mottle = fractal_noise(px * 24.0f + leaf->seed * 90.0f, py * 24.0f, 3);
				float grain = fractal_noise(px * 160.0f, py * 160.0f + leaf->seed * 70.0f, 2);
				float rim = smooth_step(half - leaf->length * 0.012f, half - leaf->length * 0.003f, away) * smooth_step(0.0f, 0.1f, t);
				float light = (side > 0.0f ? 1.04f : 0.95f) * mixf(0.92f, 1.06f, smooth_step(0.0f, 0.7f, out)) * (1.0f + 0.075f * puff);
				bool on_stalk = along < leaf->stalk;

				cell_distances(along * leaf->length / fmaxf(leaf->length, 1e-4f), side * away / fmaxf(leaf->length, 1e-4f) + 0.020f * mottle, 0.023f, (int)(leaf->seed * 1000.0f), &nearest, &second);
				net = 1.0f - smooth_step(0.0008f, 0.0036f, second - nearest);
				for (int k = 0; k < 3; k++)
				{
					float green = mixf(mixf(blade[k], light_green[k], clampf(0.55f * smooth_step(0.45f, 1.0f, out) + 1.1f * (mottle - 0.42f), 0.0f, 1.0f)), young_green[k], leaf->young);
					float value;

					green = mixf(green, under_green[k], smooth_step(0.0f, 0.3f, fold));
					value = green * light * (0.91f + 0.18f * grain) * (1.0f - 0.10f * groove);
					value = mixf(value, mixf(vein_green[k], young_green[k] * 1.12f, leaf->young), 0.30f * net * (1.0f - 0.5f * fold));
					value = mixf(value, mixf(vein_green[k], young_green[k] * 1.25f, leaf->young), 0.68f * vein);
					value *= 1.0f - 0.20f * rib_shadow;
					value = mixf(value, young_green[k], 0.40f * rim);
					value = mixf(value, bronze[k] * (0.8f + 0.5f * grain), leaf->bronze * clampf(0.12f + 0.95f * smooth_step(0.45f, 1.0f, out) + 0.5f * smooth_step(0.6f, 1.0f, t), 0.0f, 0.9f));
					value = mixf(value, rib_green[k] * (1.04f - 0.22f * away / stalk_half * (side > 0.0f ? 1.0f : 0.2f)), on_stalk ? 1.0f : 0.92f * rib);
					color[k] = value * leaf->shade;
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// Another flower's colors than the cherry's (a hawthorn's, a dog rose's):
// a petal at its palest, deeper, at its foot; the stamens' threads and ends,
// the middle; how wide its petals are (the cherry's: 1); its sepals green
typedef struct
{
	float pale[3];
	float deep[3];
	float foot[3];
	float thread[3];
	float anther[3];
	float heart[3];
	float wide;
	float heart_size;              // (the cherry's: 1)
	int stamens;
} flower_look_t;

// A petal or a sepal of a cherry's flower: flat, its foot at (x, y), along
// (its length on the picture, however much it leans away) and across (as
// much for the same length across it)
typedef struct
{
	float x;
	float y;
	float along[2];
	float across[2];
	float bow;                     // bent sideways
	float shade;
	float deep;                    // 0: the palest pink, 1: a bud's
	float seed;
	bool sepal;                    // red brown, green, pointed
	const flower_look_t *look;     // NULL: the cherry's
} cherry_petal_t;

static void draw_cherry_petal(canvas_t *canvas, const cherry_petal_t *petal)
{
	static const float pale[3] = { 0.985f, 0.865f, 0.900f };
	static const float pink[3] = { 0.940f, 0.660f, 0.745f };
	static const float rose[3] = { 0.860f, 0.390f, 0.510f };
	static const float red_brown[3] = { 0.500f, 0.170f, 0.120f };
	static const float olive[3] = { 0.470f, 0.390f, 0.110f };
	const float *palest = petal->look != NULL ? petal->look->pale : pale;
	const float *deeper = petal->look != NULL ? petal->look->deep : pink;
	const float *deepest = petal->look != NULL ? petal->look->foot : rose;
	const float s = canvas->scale;
	const float widest = petal->sepal ? 0.21f : 0.375f * (petal->look != NULL ? petal->look->wide : 1.0f);
	float det = petal->along[0] * petal->across[1] - petal->along[1] * petal->across[0];
	float long_along = hypotf(petal->along[0], petal->along[1]);
	float long_across = hypotf(petal->across[0], petal->across[1]);
	float reach_x = fabsf(petal->along[0]) + fabsf(petal->across[0]) * 0.55f;
	float reach_y = fabsf(petal->along[1]) + fabsf(petal->across[1]) * 0.55f;
	float least = fabsf(det) / fmaxf(fmaxf(long_along, long_across), 1e-6f);

	if (fabsf(det) < 1e-7f)
	{
		return;
	}
	for (int y = (int)fmaxf((petal->y - reach_y) * s, 0.0f); y <= (int)fminf((petal->y + reach_y) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((petal->x - reach_x) * s, 0.0f); x <= (int)fminf((petal->x + reach_x) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s - petal->x;
			float py = ((float)y + 0.5f) / s - petal->y;
			float t = (px * petal->across[1] - py * petal->across[0]) / det;
			float w = (petal->along[0] * py - petal->along[1] * px) / det;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float half;
			float end;
			float inside;
			float coverage;
			float color[3];

			if (t < -0.05f || t > 1.1f || fabsf(w) > 0.6f)
			{
				continue;
			}
			w -= petal->bow * t * t;
			if (petal->sepal)
			{
				half = t <= 0.0f ? 0.0f : widest * (t < 0.3f ? mixf(0.7f, 1.0f, t / 0.3f) : powf(clampf((1.0f - t) / 0.7f, 0.0f, 1.0f), 0.8f));
				end = 1.0f;
			}
			else
			{
				float past = clampf((t - 0.60f) / 0.40f, 0.0f, 1.0f);
				float wave = fractal_noise(t * 5.0f + petal->seed * 77.0f, w > 0.0f ? 2.0f : 8.0f, 2) - 0.5f;

				half = t <= 0.0f ? 0.0f : widest * (t < 0.60f ? mixf(0.16f, 1.0f, powf(sinf(0.5f * PI_F * t / 0.60f), 1.15f)) : sqrtf(fmaxf(1.0f - powf(past, 2.6f), 0.0f))) * (1.0f + 0.13f * wave);
				// (the notch at its tip, off the middle a little)
				end = 1.0f - (0.030f + 0.060f * hash_unit((int)(petal->seed * 1000.0f), 4)) * clampf(1.0f - fabsf(w - 0.03f * wave) / 0.10f, 0.0f, 1.0f)
					- 0.02f * value_noise(w * 22.0f, petal->seed * 60.0f);
			}
			inside = fminf(half - fabsf(w), end - t);
			coverage = clampf(inside * least * s + 0.5f, 0.0f, 1.0f);
			if (t > 0.05f)
			{
				darken_under(pixel, fmaxf(-inside, 0.0f) * long_across, 0.013f, petal->sepal ? 0.35f : 0.30f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float out = clampf(fabsf(w) / fmaxf(half, 1e-4f), 0.0f, 1.0f);
				// (fine veins, fanning out from its foot)
				float fan = w / (0.12f + 0.88f * powf(clampf(t, 0.0f, 1.0f), 0.8f));
				float veins = fractal_noise(fan * 26.0f + petal->seed * 40.0f, t * 2.2f, 2) - 0.5f;
				// (crumpled a little, like thin paper)
				float crumple = fractal_noise(t * 6.0f + petal->seed * 19.0f, w * 9.0f, 3) - 0.5f;
				float freckle = smooth_step(0.70f, 0.82f, fractal_noise(t * 24.0f + petal->seed * 13.0f, w * 24.0f, 2));
				float foot = 1.0f - smooth_step(0.06f, 0.42f + 0.16f * veins, t);
				float rim = 1.0f - smooth_step(0.0f, 0.035f, inside);
				float roll = w * 0.08f + crumple * 0.09f;

				for (int k = 0; k < 3; k++)
				{
					float value;

					if (petal->sepal)
					{
						value = mixf(red_brown[k], olive[k], clampf(smooth_step(0.75f, 0.1f, out) * 0.9f + 1.2f * crumple, 0.0f, 1.0f)) * (1.0f + 0.7f * veins);
						value = mixf(value, red_brown[k] * 0.8f, 0.6f * smooth_step(0.7f, 1.0f, out));
					}
					else
					{
						value = mixf(palest[k], deeper[k], clampf(petal->deep + 0.30f * smooth_step(0.0f, 0.4f, crumple) + 0.12f * out, 0.0f, 1.0f));
						value = mixf(value, deepest[k], clampf(0.85f * foot * foot + 0.10f * freckle + 0.35f * fmaxf(veins - 0.12f, 0.0f) + 0.10f * rim, 0.0f, 1.0f));
						value *= 1.0f + roll + 0.06f * veins;
					}
					color[k] = clampf(value * petal->shade, 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// A cherry's flower: its middle, how long its petals are, which way it
// leans (to: 0 up the picture) and how far from facing the viewer (tilt: 0
// to him, half a turn: away from him); cup: how far its petals stand up
// from flat; its stalk's foot
typedef struct
{
	float x;
	float y;
	float size;
	float to;
	float tilt;
	float cup;
	float spin;
	float deep;
	float foot_x;
	float foot_y;
	float seed;
	const flower_look_t *look;     // NULL: the cherry's
} cherry_flower_t;

// The flower's own point (its petals' plane's a, b, and up its axis) on the
// picture, and how near
static void cherry_flower_point(const cherry_flower_t *flower, float a, float b, float up, float *x, float *y, float *near)
{
	float leaning = a * cosf(flower->tilt) + up * sinf(flower->tilt);
	float to_x = sinf(flower->to);
	float to_y = -cosf(flower->to);

	*x = (leaning * to_x - b * to_y) * flower->size;
	*y = (leaning * to_y + b * to_x) * flower->size;
	*near = up * cosf(flower->tilt) - a * sinf(flower->tilt);
}

// Its stalk and the cup of its calyx (behind the petals, or before them on
// one that looks away)
static void draw_cherry_stalk(canvas_t *canvas, const cherry_flower_t *flower)
{
	paint_t green = { .dark = { 0.33f, 0.24f, 0.07f }, .light = { 0.62f, 0.52f, 0.17f }, .tip = { 0.52f, 0.22f, 0.13f }, .tip_from = 0.5f, .rough = 0.15f };
	paint_t red = { .dark = { 0.36f, 0.09f, 0.08f }, .light = { 0.68f, 0.25f, 0.22f }, .tip = { 0.62f, 0.20f, 0.19f }, .tip_from = 0.6f, .rough = 0.1f };
	float cup_x;
	float cup_y;
	float near;

	cherry_flower_point(flower, 0.0f, 0.0f, -0.34f, &cup_x, &cup_y, &near);
	cup_x += flower->x;
	cup_y += flower->y;
	draw_curve(canvas, flower->foot_x, flower->foot_y, 0.5f * (flower->foot_x + cup_x) + 0.12f * (cup_x - flower->x), 0.5f * (flower->foot_y + cup_y) + 0.12f * (cup_y - flower->y),
		cup_x, cup_y, 0.0068f, 0.0062f, &green);
	draw_segment(canvas, cup_x, cup_y, flower->size * 0.085f, flower->x, flower->y, flower->size * 0.12f, 0.0f, 1.0f, &red);
}

static void draw_cherry_flower(canvas_t *canvas, random_t *random, const cherry_flower_t *flower)
{
	cherry_petal_t petals[5];
	float near[5];
	int order[5] = { 0, 1, 2, 3, 4 };
	bool away = cosf(flower->tilt) < 0.0f;
	float middle_near = 0.42f * cosf(flower->tilt);

	for (int i = 0; i < 5; i++)
	{
		float turn = flower->spin + (float)i * 2.0f * PI_F / 5.0f + random_range(random, -0.10f, 0.10f);
		float up = flower->cup + random_range(random, -0.16f, 0.16f);
		float size = random_range(random, 0.93f, 1.07f);
		float ignored;

		petals[i] = (cherry_petal_t){ .x = flower->x, .y = flower->y, .bow = random_range(random, -0.07f, 0.07f), .deep = clampf(flower->deep + random_range(random, -0.06f, 0.14f), 0.0f, 1.0f),
			.seed = random_float(random), .look = flower->look };
		cherry_flower_point(flower, cosf(up) * cosf(turn) * size, cosf(up) * sinf(turn) * size, sinf(up) * size, &petals[i].along[0], &petals[i].along[1], &near[i]);
		cherry_flower_point(flower, -sinf(turn) * size, cosf(turn) * size, 0.0f, &petals[i].across[0], &petals[i].across[1], &ignored);
		// (those leaning towards the viewer a little shaded inside, their
		// backs pinker)
		petals[i].shade = 1.0f - 0.10f * fabsf(near[i] - middle_near) * (near[i] > middle_near ? 0.5f : 1.0f) + random_range(random, -0.02f, 0.02f);
		if (petals[i].along[0] * petals[i].across[1] - petals[i].along[1] * petals[i].across[0] < 0.0f)
		{
			petals[i].deep = clampf(petals[i].deep + 0.30f, 0.0f, 1.0f);
			petals[i].shade *= 0.97f;
		}
	}
	for (int i = 0; i < 5; i++)
	{
		for (int j = i + 1; j < 5; j++)
		{
			if (near[order[j]] < near[order[i]])
			{
				int kept = order[i];

				order[i] = order[j];
				order[j] = kept;
			}
		}
	}
	// (with a look of its own: its stalk drawn already, under all the flowers)
	if (!away && flower->look == NULL)
	{
		draw_cherry_stalk(canvas, flower);
	}
	for (int pass = 0; pass < 3; pass++)
	{
		if (pass == (away ? 2 : 0))
		{
			// The calyx: five points between the petals
			for (int i = 0; i < 5; i++)
			{
				float turn = flower->spin + ((float)i + 0.5f) * 2.0f * PI_F / 5.0f;
				cherry_petal_t sepal = { .x = flower->x, .y = flower->y, .shade = random_range(random, 0.9f, 1.1f), .seed = random_float(random), .sepal = true };
				float ignored;

				cherry_flower_point(flower, 0.40f * cosf(turn), 0.40f * sinf(turn), -0.02f, &sepal.along[0], &sepal.along[1], &ignored);
				cherry_flower_point(flower, -0.40f * sinf(turn), 0.40f * cosf(turn), 0.0f, &sepal.across[0], &sepal.across[1], &ignored);
				draw_cherry_petal(canvas, &sepal);
			}
			if (away && flower->look == NULL)
			{
				draw_cherry_stalk(canvas, flower);
			}
		}
		if (pass == 1)
		{
			bool stamens_done = away;

			for (int i = 0; i <= 5; i++)
			{
				if (!stamens_done && (i == 5 || (near[order[i]] > middle_near + 0.25f)))
				{
					paint_t heart = { .dark = { 0.55f, 0.13f, 0.17f }, .light = { 0.78f, 0.30f, 0.32f }, .tip_from = 1.0f };
					int stamens = flower->look != NULL ? flower->look->stamens : 32;
					float heart_size = flower->look != NULL ? flower->look->heart_size : 1.0f;
					float hx;
					float hy;
					float ignored;

					cherry_flower_point(flower, 0.0f, 0.0f, 0.05f, &hx, &hy, &ignored);
					for (int k = 0; k < 3 && flower->look != NULL; k++)
					{
						heart.dark[k] = flower->look->heart[k] * 0.7f;
						heart.light[k] = flower->look->heart[k];
					}
					draw_segment(canvas, flower->x, flower->y, flower->size * 0.075f * heart_size, flower->x + hx, flower->y + hy, flower->size * 0.06f * heart_size, 0.0f, 1.0f, &heart);
					for (int n = 0; n < stamens; n++)
					{
						float turn = ((float)n + random_float(random)) * 2.0f * PI_F / (float)stamens;
						float spread = n % 3 == 0 ? random_range(random, 0.05f, 0.35f) : random_range(random, 0.4f, 0.95f);
						float size = random_range(random, 0.40f, 0.58f);
						float tone = random_range(random, 0.88f, 1.10f);
						paint_t thread = { .dark = { 0.80f, 0.42f, 0.48f }, .light = { 0.95f, 0.70f, 0.70f }, .foot = { 0.72f, 0.18f, 0.28f }, .foot_to = 0.6f, .tip = { 0.95f, 0.80f, 0.66f },
							.tip_from = 0.6f };
						paint_t anther = { .dark = { 0.72f, 0.41f, 0.03f }, .light = { 0.98f, 0.76f, 0.20f }, .tip_from = 1.0f, .brightness = tone };
						float ex;
						float ey;

						for (int k = 0; k < 3 && flower->look != NULL; k++)
						{
							thread.dark[k] = flower->look->thread[k] * 0.85f;
							thread.light[k] = thread.foot[k] = thread.tip[k] = flower->look->thread[k];
							anther.dark[k] = flower->look->anther[k] * 0.7f;
							anther.light[k] = flower->look->anther[k];
						}
						cherry_flower_point(flower, sinf(spread) * cosf(turn) * size, sinf(spread) * sinf(turn) * size, cosf(spread) * size, &ex, &ey, &ignored);
						draw_segment(canvas, flower->x + ex * 0.08f, flower->y + ey * 0.08f, flower->size * 0.017f, flower->x + ex, flower->y + ey, flower->size * 0.009f, 0.0f, 1.0f, &thread);
						draw_segment(canvas, flower->x + ex, flower->y + ey, flower->size * 0.030f, flower->x + ex * 1.03f, flower->y + ey * 1.03f, flower->size * 0.029f, 0.0f, 1.0f, &anther);
					}
					stamens_done = true;
				}
				if (i < 5)
				{
					draw_cherry_petal(canvas, &petals[order[i]]);
				}
			}
		}
	}
}

// A cherry's flower bud on its stalk: an egg of pink petals rolled over one
// another, in its calyx: a red brown and olive cup, its points up round it
static void draw_cherry_flower_bud(canvas_t *canvas, float foot_x, float foot_y, float angle, float length, float stalk, float open, float seed)
{
	static const float pale[3] = { 0.975f, 0.760f, 0.825f };
	static const float pink[3] = { 0.930f, 0.520f, 0.640f };
	static const float rose[3] = { 0.800f, 0.270f, 0.420f };
	static const float red_brown[3] = { 0.500f, 0.175f, 0.110f };
	static const float olive[3] = { 0.500f, 0.410f, 0.120f };
	const float s = canvas->scale;
	const float half_most = length * mixf(0.255f, 0.32f, open);
	paint_t green = { .dark = { 0.34f, 0.20f, 0.06f }, .light = { 0.64f, 0.48f, 0.16f }, .tip = { 0.52f, 0.26f, 0.12f }, .tip_from = 0.4f, .rough = 0.2f };
	float x0 = foot_x + sinf(angle) * stalk;
	float y0 = foot_y - cosf(angle) * stalk;
	float along_x = sinf(angle);
	float along_y = -cosf(angle);
	float reach = length * 1.2f;

	draw_segment(canvas, foot_x, foot_y, 0.0072f, x0 + along_x * length * 0.05f, y0 + along_y * length * 0.05f, length * 0.085f, 0.0f, 1.0f, &green);
	for (int y = (int)fmaxf((y0 - reach) * s, 0.0f); y <= (int)fminf((y0 + reach) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((x0 - reach) * s, 0.0f); x <= (int)fminf((x0 + reach) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float t = (px * along_x + py * along_y) / length;
			float v = (py * along_x - px * along_y) / half_most;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float egg;
			float cup;
			float half;
			float coverage;
			float color[3];

			if (t < 0.0f || t > 1.05f || fabsf(v) > 1.6f)
			{
				continue;
			}
			// (the cup narrow at its foot, the egg out of it)
			egg = t > 0.16f && t < 1.0f ? powf(sinf(PI_F * powf((t - 0.16f) / 0.84f, 0.74f)), 0.52f) : 0.0f;
			cup = t < 0.5f ? 0.34f + 0.72f * smooth_step(0.10f, 0.40f, t) : 0.0f;
			half = t < 0.30f ? cup : fmaxf(egg, t < 0.42f ? cup * smooth_step(0.45f, 0.38f, t) : 0.0f);
			coverage = clampf((half - fabsf(v)) * half_most * s + 0.5f, 0.0f, 1.0f);
			darken_under(pixel, fmaxf(fabsf(v) - half, 0.0f) * half_most, 0.014f, 0.4f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float across = clampf(v / fmaxf(half, 1e-4f), -1.0f, 1.0f);
				float round = 0.80f + 0.26f * sqrtf(fmaxf(1.0f - across * across, 0.0f));
				float veins = fractal_noise(across * 9.0f + seed * 50.0f, t * 3.0f, 2) - 0.5f;
				float crumple = fractal_noise(t * 9.0f + seed * 30.0f, across * 4.0f, 2) - 0.5f;
				// (two petals' edges over the one between, meeting at the tip)
				float edge_a = across - (0.30f + 0.5f * (seed - 0.5f) - 0.75f * (t - 0.55f) * (t < 0.55f ? 0.3f : 1.0f));
				float edge_b = across + (0.42f + 0.4f * (seed - 0.5f) + 0.15f * sinf(t * 5.0f)) - 0.9f * fmaxf(t - 0.7f, 0.0f);
				float crease = fmaxf(clampf(1.0f - fabsf(edge_a - 0.05f) / 0.09f, 0.0f, 1.0f), 0.8f * clampf(1.0f - fabsf(edge_b + 0.05f) / 0.09f, 0.0f, 1.0f));
				float lip = fmaxf(clampf(1.0f - fabsf(edge_a + 0.06f) / 0.07f, 0.0f, 1.0f), clampf(1.0f - fabsf(edge_b - 0.06f) / 0.07f, 0.0f, 1.0f));
				// (the calyx's points: three to be seen, one before)
				float point = fabsf(across * 1.45f + 0.5f * (seed - 0.5f));
				float tip = 0.27f + 0.20f * powf(clampf(1.0f - fabsf(point - roundf(point)) * 2.0f, 0.0f, 1.0f), 1.3f);
				float calyx = 1.0f - smooth_step(tip - 0.010f, tip + 0.010f, t);
				float calyx_rim = calyx * smooth_step(tip - 0.06f, tip, t);
				float under_calyx = (1.0f - smooth_step(tip, tip + 0.08f, t)) * (1.0f - calyx);

				for (int k = 0; k < 3; k++)
				{
					float petal = mixf(pale[k], pink[k], clampf(0.55f - 0.35f * open + 1.1f * crumple + 0.35f * (fabsf(across) - 0.4f) + 0.8f * veins + 0.4f * smooth_step(0.75f, 1.0f, t), 0.0f, 1.0f));
					float green_part = mixf(red_brown[k], olive[k], clampf(0.40f + 2.0f * crumple - 0.6f * calyx_rim, 0.0f, 1.0f)) * (1.0f + 0.7f * veins);

					petal = mixf(petal, rose[k], 0.50f * crease);
					petal = mixf(petal, pale[k], 0.55f * lip * (1.0f - crease));
					petal *= 1.0f - 0.30f * under_calyx;
					color[k] = clampf(mixf(petal, green_part, calyx) * round, 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

#define CHERRY_WAY 40

// A woody shoot's way: its points, swaying a little, a knee at each node
typedef struct
{
	float x[CHERRY_WAY + 1];
	float y[CHERRY_WAY + 1];
	float heading[CHERRY_WAY + 1];
	float foot_radius;
	float tip_radius;
} cherry_shoot_t;

static cherry_shoot_t grow_cherry_shoot(random_t *random, float x, float y, float heading, float bend, float length, float foot_radius, float tip_radius)
{
	cherry_shoot_t shoot = { .foot_radius = foot_radius, .tip_radius = tip_radius };
	float phase = random_range(random, 0.0f, 6.28f);
	float knee = random_float(random) < 0.5f ? -0.10f : 0.10f;

	for (int i = 0; i <= CHERRY_WAY; i++)
	{
		float t = (float)i / (float)CHERRY_WAY;

		if (i > 0 && i % 6 == 0)
		{
			knee = -knee * random_range(random, 0.7f, 1.3f);
		}
		shoot.x[i] = x;
		shoot.y[i] = y;
		shoot.heading[i] = heading + bend * t + 0.09f * sinf(phase + t * 7.0f) + knee;
		x += sinf(shoot.heading[i]) * length / (float)CHERRY_WAY;
		y -= cosf(shoot.heading[i]) * length / (float)CHERRY_WAY;
	}
	return shoot;
}

// It drawn: red brown bark, darker and rough where it is old, knobs where
// its leaves and flowers were
static void draw_cherry_shoot(canvas_t *canvas, const cherry_shoot_t *shoot, float knobs, float old)
{
	paint_t bark = { .dark = { 0.150f, 0.075f, 0.045f }, .light = { 0.690f, 0.480f, 0.340f }, .tip = { 0.480f, 0.240f, 0.150f }, .tip_from = 0.45f, .rough = 0.25f + 0.45f * old, .bumps = 0.7f, .gloss = 0.25f,
		.brightness = 1.05f - 0.27f * old };
	float knob = 0.0f;

	for (int i = 0; i < CHERRY_WAY; i++)
	{
		float t0 = (float)i / (float)CHERRY_WAY;
		float t1 = (float)(i + 1) / (float)CHERRY_WAY;
		float r0 = mixf(shoot->foot_radius, shoot->tip_radius, powf(t0, 0.8f));
		float r1 = mixf(shoot->foot_radius, shoot->tip_radius, powf(t1, 0.8f));
		float next = knobs * fmaxf(value_noise((float)i * 0.42f + shoot->x[0] * 700.0f, shoot->y[0] * 300.0f) - 0.45f, 0.0f);

		draw_segment(canvas, shoot->x[i], shoot->y[i], r0 * (1.0f + knob), shoot->x[i + 1], shoot->y[i + 1], r1 * (1.0f + next), t0, t1, &bark);
		knob = next;
	}
}

// Pale lenticels on it, and the sawn end at its foot
static void finish_cherry_shoot(canvas_t *canvas, random_t *random, const cherry_shoot_t *shoot, int marks)
{
	paint_t lenticel = { .dark = { 0.60f, 0.45f, 0.31f }, .light = { 0.76f, 0.60f, 0.43f }, .tip_from = 1.0f };
	paint_t cut = { .dark = { 0.62f, 0.47f, 0.30f }, .light = { 0.86f, 0.72f, 0.50f }, .tip_from = 1.0f, .rough = 0.2f };
	float r = shoot->foot_radius;

	for (int i = 0; i < marks; i++)
	{
		int at = (int)random_range(random, 1.0f, (float)CHERRY_WAY - 6.0f);
		float radius = mixf(shoot->foot_radius, shoot->tip_radius, powf((float)at / (float)CHERRY_WAY, 0.8f));
		float off = random_range(random, -0.65f, 0.65f) * radius;
		float half = radius * random_range(random, 0.06f, 0.16f);
		float x = shoot->x[at] + cosf(shoot->heading[at]) * off;
		float y = shoot->y[at] + sinf(shoot->heading[at]) * off;

		draw_segment(canvas, x - half, y, radius * 0.07f, x + half, y, radius * 0.07f, 0.0f, 1.0f, &lenticel);
	}
	draw_segment(canvas, shoot->x[0] - r * 0.52f, shoot->y[0], r * 0.42f, shoot->x[0] + r * 0.52f, shoot->y[0], r * 0.42f, 0.0f, 1.0f, &cut);
}

// A leaf's bud, or the scales a flower's stalk comes out of: three pointed
// red brown scales over one another
static void draw_cherry_scales(canvas_t *canvas, random_t *random, float x, float y, float angle, float length)
{
	for (int i = 0; i < 3; i++)
	{
		float way = angle + (i == 0 ? -0.20f : i == 1 ? 0.20f : 0.0f);
		float size = length * (i == 2 ? 0.86f : 1.0f);
		cherry_petal_t scale = { .x = x, .y = y, .along = { sinf(way) * size, -cosf(way) * size }, .across = { cosf(way) * size * 1.15f, sinf(way) * size * 1.15f },
			.bow = i == 0 ? 0.10f : i == 1 ? -0.10f : 0.0f, .shade = random_range(random, 1.0f, 1.3f), .seed = random_float(random), .sepal = true };

		draw_cherry_petal(canvas, &scale);
	}
}

// A cherry's leafy twig (after three pictures): a red brown shoot, a little
// crooked, a broad toothed leaf at each node, by turns each side, out and
// up on its yellow green stalk, a red bud in its corner; a few folded along
// their midrib, one or two hanging; small light ones at its tip
static void draw_cherry_leaf_twig(canvas_t *canvas, random_t *random)
{
	enum { MOST_LEAVES = 16 };
	const float foot = canvas->tall - 0.03f;
	cherry_leaf_t leaves[MOST_LEAVES];
	cherry_shoot_t shoot = grow_cherry_shoot(random, 0.5f, foot, random_range(random, -0.10f, 0.10f), random_range(random, -0.12f, 0.12f), foot - 0.55f, 0.0205f, 0.0110f);
	float first = random_float(random) < 0.5f ? -1.0f : 1.0f;
	int nodes = 7;
	int hanging = random_float(random) < 0.7f ? 1 : -1;
	int folded = 2 + (int)(random_float(random) * 3.0f);
	int count = 0;

	for (int n = 0; n < nodes; n++)
	{
		float t = mixf(0.10f, 0.88f, (float)n / (float)(nodes - 1)) + random_range(random, -0.02f, 0.02f);
		int at = (int)(t * (float)CHERRY_WAY);
		float side = n % 2 == 0 ? first : -first;
		float length = mixf(0.50f, 0.60f, smooth_step(0.0f, 0.35f, t)) * mixf(1.0f, 0.78f, smooth_step(0.6f, 1.0f, t)) * random_range(random, 0.88f, 1.05f);
		cherry_leaf_t leaf = { .x = shoot.x[at], .y = shoot.y[at], .heading = shoot.heading[at] * 0.5f + side * random_range(random, 0.55f, 0.82f), .turn = side * random_range(random, -0.30f, 0.40f),
			.length = length, .width = length * random_range(random, 0.45f, 0.52f), .shade = random_range(random, 0.94f, 1.08f),
			.young = clampf(0.50f * smooth_step(0.65f, 1.0f, t) + 0.25f * powf(random_float(random), 2.0f), 0.0f, 1.0f), .stalk = 0.14f, .seed = random_float(random) };

		if (n == hanging)
		{
			leaf.heading = side * random_range(random, 1.75f, 1.95f);
			leaf.turn = side * random_range(random, 0.7f, 1.0f);
		}
		if (n == folded || random_float(random) < 0.10f)
		{
			leaf.folded = random_range(random, 0.75f, 1.0f);
			leaf.fold_side = side;
			leaf.turn = side * random_range(random, 0.35f, 0.7f);
		}
		// (kept on the picture: turned up, then smaller)
		for (int turn = 0; turn < 12; turn++)
		{
			float end = leaf.x;
			float widest = leaf.x;
			float low = leaf.y;

			for (int i = 0; i < 10; i++)
			{
				float way = leaf.heading + leaf.turn * (((float)i + 0.5f) / 10.0f) * 0.72f;

				end += sinf(way) * leaf.length * 0.1f;
				low -= cosf(way) * leaf.length * 0.1f;
				widest = side > 0.0f ? fmaxf(widest, end + (i < 8 ? 0.35f * leaf.width * fabsf(cosf(way)) : 0.0f)) : fminf(widest, end - (i < 8 ? 0.35f * leaf.width * fabsf(cosf(way)) : 0.0f));
			}
			if (widest > 0.03f && widest < 0.97f && low < canvas->tall - 0.03f)
			{
				break;
			}
			if (n != hanging || low > canvas->tall - 0.03f)
			{
				leaf.heading -= side * 0.03f;
				leaf.turn -= side * 0.05f;
			}
			leaf.length *= 0.975f;
			leaf.width *= 0.975f;
		}
		leaves[count++] = leaf;
	}
	for (int n = 1; n < 3; n++)
	{
		float side = n == 1 ? (nodes % 2 == 0 ? first : -first) : 0.0f;
		float length = (n == 2 ? 0.46f : 0.36f) * random_range(random, 0.9f, 1.1f);

		leaves[count++] = (cherry_leaf_t){ .x = shoot.x[CHERRY_WAY], .y = shoot.y[CHERRY_WAY], .heading = side * random_range(random, 0.55f, 0.85f) + random_range(random, -0.12f, 0.12f),
			.turn = side * random_range(random, 0.0f, 0.4f), .length = length, .width = length * random_range(random, 0.42f, 0.49f), .shade = 1.0f, .young = random_range(random, 0.55f, 0.85f),
			.folded = n < 2 && random_float(random) < 0.5f ? 0.8f : 0.0f, .fold_side = side, .stalk = 0.14f, .seed = random_float(random) };
	}
	// (the lower ones over the upper ones' feet, the shoot over all of them)
	for (int i = count - 1; i >= 0; i--)
	{
		draw_cherry_leaf(canvas, &leaves[i]);
	}
	draw_cherry_shoot(canvas, &shoot, 0.25f, 0.0f);
	finish_cherry_shoot(canvas, random, &shoot, 46);
	for (int i = 0; i < nodes; i++)
	{
		paint_t stalk = { .dark = { 0.40f, 0.36f, 0.09f }, .light = { 0.66f, 0.64f, 0.22f }, .tip = { 0.60f, 0.62f, 0.20f }, .tip_from = 0.5f, .foot = { 0.46f, 0.25f, 0.13f }, .foot_to = 0.5f };
		float side = leaves[i].heading > 0.0f ? 1.0f : -1.0f;
		float out = 0.012f;

		// (a swollen node, the stalk's foot on it, a bud above)
		draw_segment(canvas, leaves[i].x + side * 0.004f, leaves[i].y + 0.008f, 0.0125f, leaves[i].x + sinf(leaves[i].heading) * 0.05f, leaves[i].y - cosf(leaves[i].heading) * 0.05f,
			0.0078f, 0.0f, 1.0f, &stalk);
		draw_cherry_scales(canvas, random, leaves[i].x + side * out, leaves[i].y - 0.012f, side * random_range(random, 0.18f, 0.42f), random_range(random, 0.05f, 0.075f));
	}
	draw_cherry_scales(canvas, random, shoot.x[CHERRY_WAY], shoot.y[CHERRY_WAY] + 0.02f, random_range(random, -0.2f, 0.2f), 0.075f);
}

// A cherry's twig in flower (after three pictures): a dark red brown shoot,
// others off it by turns each side, short; along them the flowers, five
// pale pink notched petals, rose at their feet, the stamens with their
// yellow ends, facing every way, some seen from behind; round pink buds in
// red brown cups; at the shoots' tips the first small leaves, folded, bronze
static void draw_cherry_flower_twig(canvas_t *canvas, random_t *random)
{
	enum { MOST_SHOOTS = 7, MOST_FLOWERS = 18, MOST_BUDS = 22 };
	const float foot = canvas->tall - 0.03f;
	cherry_shoot_t shoots[MOST_SHOOTS];
	cherry_flower_t flowers[MOST_FLOWERS];
	float bud_at[MOST_BUDS][5];
	int shoot_count = 6;
	int flower_count = 0;
	int bud_count = 0;
	int wanted = 14 + (int)(random_float(random) * 3.0f);
	float first = random_float(random) < 0.5f ? -1.0f : 1.0f;

	shoots[0] = grow_cherry_shoot(random, 0.5f, foot, random_range(random, -0.08f, 0.08f), random_range(random, -0.10f, 0.10f), foot - 0.22f, 0.0265f, 0.0105f);
	for (int i = 1; i < shoot_count; i++)
	{
		float t = mixf(0.16f, 0.72f, (float)(i - 1) / (float)(shoot_count - 2)) + random_range(random, -0.03f, 0.03f);
		int at = (int)(t * (float)CHERRY_WAY);
		float side = i % 2 == 0 ? first : -first;

		shoots[i] = grow_cherry_shoot(random, shoots[0].x[at], shoots[0].y[at], shoots[0].heading[at] + side * random_range(random, 0.68f, 0.88f), -side * random_range(random, 0.1f, 0.45f),
			mixf(0.44f, 0.27f, t) * random_range(random, 0.92f, 1.08f), 0.0165f, 0.0095f);
	}
	// The flowers: each on a stalk off a shoot, none too near another
	for (int attempt = 0; attempt < 900 && flower_count < wanted; attempt++)
	{
		const cherry_shoot_t *shoot = &shoots[(int)(random_float(random) * (float)shoot_count) % shoot_count];
		bool main_one = shoot == &shoots[0];
		int at = (int)(random_range(random, main_one ? 0.24f : 0.22f, main_one ? 0.97f : 0.90f) * (float)CHERRY_WAY);
		float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
		float leave = shoot->heading[at] + side * random_range(random, 0.5f, 1.4f);
		float size = random_range(random, 0.118f, 0.142f);
		float stalk = random_range(random, 0.035f, 0.095f);
		float kind = random_float(random);
		cherry_flower_t flower = { .size = size, .foot_x = shoot->x[at], .foot_y = shoot->y[at], .seed = random_float(random), .spin = random_range(random, 0.0f, 6.28f) };
		bool clear = true;

		if (kind < 0.60f)
		{
			flower.to = random_range(random, -2.4f, 2.4f);
			flower.tilt = random_range(random, 0.20f, 0.72f);
			flower.cup = random_range(random, 0.20f, 0.42f);
			flower.deep = random_range(random, 0.0f, 0.16f);
		}
		else if (kind < 0.85f)
		{
			flower.to = leave;
			flower.tilt = random_range(random, 0.95f, 1.30f);
			flower.cup = random_range(random, 0.40f, 0.72f);
			flower.deep = random_range(random, 0.10f, 0.32f);
			stalk += 0.02f;
		}
		else
		{
			flower.to = leave;
			flower.tilt = random_range(random, 1.95f, 2.5f);
			flower.cup = random_range(random, 0.25f, 0.6f);
			flower.deep = random_range(random, 0.18f, 0.35f);
			stalk += 0.03f;
		}
		flower.x = shoot->x[at] + sinf(leave) * stalk;
		flower.y = shoot->y[at] - cosf(leave) * stalk;
		if (flower.x < size + 0.02f || flower.x > 0.98f - size || flower.y < size + 0.10f || flower.y > foot - 0.42f)
		{
			continue;
		}
		for (int i = 0; i < flower_count && clear; i++)
		{
			clear = hypotf(flower.x - flowers[i].x, flower.y - flowers[i].y) > 1.42f * 0.122f;
		}
		// (nor over a side shoot's tip, where its leaves are)
		for (int i = 0; i < shoot_count && clear; i++)
		{
			clear = hypotf(flower.x - shoots[i].x[CHERRY_WAY], flower.y - shoots[i].y[CHERRY_WAY]) > 0.10f;
		}
		if (clear)
		{
			flowers[flower_count++] = flower;
		}
	}
	// The buds: at the shoots' tips and here and there along them
	for (int i = 0; i < shoot_count; i++)
	{
		int tips = random_float(random) < 0.6f ? 2 : 1;

		for (int n = 0; n < tips + 2 && bud_count < MOST_BUDS; n++)
		{
			int at = n < tips ? CHERRY_WAY - n * 3 : (int)(random_range(random, 0.35f, 0.85f) * (float)CHERRY_WAY);
			float side = (n + i) % 2 == 0 ? 1.0f : -1.0f;

			bud_at[bud_count][0] = shoots[i].x[at];
			bud_at[bud_count][1] = shoots[i].y[at];
			bud_at[bud_count][2] = shoots[i].heading[at] + side * random_range(random, 0.35f, 0.95f);
			bud_at[bud_count][3] = random_range(random, 0.085f, 0.135f);
			bud_at[bud_count][4] = random_range(random, 0.020f, 0.050f);
			bud_count++;
		}
	}
	for (int i = 0; i < flower_count; i++)
	{
		if (flowers[i].tilt > 1.6f)
		{
			draw_cherry_flower(canvas, random, &flowers[i]);
		}
	}
	for (int i = shoot_count - 1; i >= 0; i--)
	{
		int tip = CHERRY_WAY;
		int tuft = i == 0 ? 4 : 2 + (int)(random_float(random) * 2.0f);

		// (its first leaves, folded still)
		for (int n = 0; n < tuft; n++)
		{
			float side = n % 2 == 0 ? 1.0f : -1.0f;
			float length = random_range(random, 0.105f, 0.175f);
			cherry_leaf_t leaf = { .x = shoots[i].x[tip - n], .y = shoots[i].y[tip - n], .heading = shoots[i].heading[tip] + side * random_range(random, 0.10f, 0.70f),
				.turn = side * random_range(random, -0.2f, 0.4f), .length = length, .width = length * random_range(random, 0.30f, 0.42f), .shade = random_range(random, 0.95f, 1.12f),
				.young = random_range(random, 0.5f, 0.9f), .bronze = random_range(random, 0.5f, 0.95f), .folded = random_float(random) < 0.5f ? 0.7f : 0.0f, .fold_side = side, .stalk = 0.06f,
				.seed = random_float(random) };

			draw_cherry_leaf(canvas, &leaf);
		}
		draw_cherry_shoot(canvas, &shoots[i], i == 0 ? 0.45f : 0.9f, 1.0f);
	}
	finish_cherry_shoot(canvas, random, &shoots[0], 30);
	for (int i = 0; i < bud_count; i++)
	{
		draw_cherry_flower_bud(canvas, bud_at[i][0], bud_at[i][1], bud_at[i][2], bud_at[i][3], bud_at[i][4], random_float(random), random_float(random));
	}
	// (red brown scales where the stalks leave the shoots, and winter's
	// empty buds low on the main one)
	for (int i = 0; i < bud_count + 3; i++)
	{
		bool low = i >= bud_count;
		int at = low ? 4 + (i - bud_count) * 4 : 0;
		float x = low ? shoots[0].x[at] : bud_at[i][0];
		float y = low ? shoots[0].y[at] : bud_at[i][1];
		float way = low ? (i % 2 == 0 ? 0.7f : -0.7f) : bud_at[i][2];

		for (int n = 0; n < (low ? 1 : 2); n++)
		{
			draw_cherry_scales(canvas, random, x, y, way + (low ? 0.0f : (n == 0 ? 0.35f : -0.35f)), random_range(random, 0.032f, 0.052f));
		}
	}
	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 0; i < flower_count; i++)
		{
			// (those seen from the side before the ones facing out)
			if (flowers[i].tilt <= 1.6f && (flowers[i].tilt > 0.8f) == (pass == 0))
			{
				draw_cherry_flower(canvas, random, &flowers[i]);
			}
		}
	}
}

// --- Dandelion -------------------------------------------------------------------------

// A strap of a dandelion's head along a bending way: a floret (parallel
// sided, cut off at its tip in five small teeth), or a green bract of its
// underside (a narrow pale foot, widest before its middle, its tip brown,
// dry, curled aside)
typedef struct
{
	float x;
	float y;
	float heading;
	float length;
	float half;
	float turn;
	float shade;
	float orange;                  // a floret: 0 lemon (the outer ones), 1 orange (the middle's)
	float seed;
	bool bract;
	bool dull;                     // a floret's back: greenish, gray along its middle
} dandelion_strap_t;

#define DANDELION_STEPS 24

static float dandelion_bract_width(float t)
{
	if (t <= 0.0f || t >= 1.0f)
	{
		return 0.0f;
	}
	return t < 0.46f ? mixf(0.30f, 1.0f, powf(smooth_step(0.06f, 0.46f, t), 0.9f)) : mixf(powf(cosf(0.5f * PI_F * (t - 0.46f) / 0.54f), 0.95f), 0.13f, 0.35f * smooth_step(0.6f, 0.9f, t));
}

static void draw_dandelion_strap(canvas_t *canvas, const dandelion_strap_t *strap)
{
	static const float lemon[3] = { 0.985f, 0.845f, 0.030f };
	static const float lemon_foot[3] = { 0.965f, 0.690f, 0.010f };
	static const float orange[3] = { 0.985f, 0.715f, 0.015f };
	static const float orange_foot[3] = { 0.860f, 0.440f, 0.008f };
	static const float line[3] = { 0.860f, 0.640f, 0.010f };
	static const float back[3] = { 0.690f, 0.610f, 0.160f };
	static const float green[3] = { 0.350f, 0.420f, 0.190f };
	static const float green_pale[3] = { 0.500f, 0.560f, 0.330f };
	static const float foot_pale[3] = { 0.760f, 0.720f, 0.500f };
	static const float dry[3] = { 0.430f, 0.260f, 0.180f };
	static const float pinkish[3] = { 0.660f, 0.500f, 0.390f };
	const float s = canvas->scale;
	const float reach = strap->half * 1.2f + 0.012f;
	// (one step past its end: a cut tip, not a round one)
	float way[DANDELION_STEPS + 2][2];
	float low_x = strap->x;
	float low_y = strap->y;
	float high_x = strap->x;
	float high_y = strap->y;

	way[0][0] = strap->x;
	way[0][1] = strap->y;
	for (int i = 1; i <= DANDELION_STEPS + 1; i++)
	{
		float t = ((float)i - 0.5f) / (float)DANDELION_STEPS;
		float heading = strap->heading + strap->turn * (strap->bract ? 0.25f * sinf(t * PI_F) - 1.1f * powf(fmaxf(t - 0.55f, 0.0f) / 0.45f, 1.7f) : 0.35f * t + 0.65f * t * t);

		way[i][0] = way[i - 1][0] + sinf(heading) * strap->length / (float)DANDELION_STEPS;
		way[i][1] = way[i - 1][1] - cosf(heading) * strap->length / (float)DANDELION_STEPS;
		low_x = fminf(low_x, way[i][0]);
		low_y = fminf(low_y, way[i][1]);
		high_x = fmaxf(high_x, way[i][0]);
		high_y = fmaxf(high_y, way[i][1]);
	}
	for (int y = (int)fmaxf((low_y - reach) * s, 0.0f); y <= (int)fminf((high_y + reach) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low_x - reach) * s, 0.0f); x <= (int)fminf((high_x + reach) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float along = 0.0f;
			float away = from_polyline((const float (*)[2])way, DANDELION_STEPS + 2, px, py, &along);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			int piece = (int)fminf(along * (float)(DANDELION_STEPS + 1), (float)DANDELION_STEPS);
			float t = along * (float)(DANDELION_STEPS + 1) / (float)DANDELION_STEPS;
			float side;
			float out;
			float half;
			float inside;
			float coverage;
			float color[3];

			if (away > reach || along >= 0.9999f)
			{
				continue;
			}
			side = (way[piece + 1][0] - way[piece][0]) * (py - way[piece][1]) - (way[piece + 1][1] - way[piece][1]) * (px - way[piece][0]) < 0.0f ? -1.0f : 1.0f;
			if (strap->bract)
			{
				half = strap->half * dandelion_bract_width(t) * (1.0f + 0.10f * (value_noise(t * 9.0f + strap->seed * 50.0f, side * 4.0f) - 0.5f) * smooth_step(0.3f, 0.9f, t) * 2.0f);
				inside = half - away;
			}
			else
			{
				float teeth;
				float out_there;

				half = strap->half * mixf(0.42f, 1.0f, smooth_step(0.0f, 0.55f, t)) * (1.0f - 0.34f * smooth_step(0.70f, 1.0f, t)) * (1.0f + 0.05f * sinf(t * 8.0f + strap->seed * 40.0f + side));
				// (its five teeth, the middle ones the longer)
				out_there = clampf(away / fmaxf(half, 1e-5f), 0.0f, 1.0f);
				teeth = side * out_there * 2.5f + 0.5f;
				teeth = fabsf(teeth - floorf(teeth) - 0.5f) * 2.0f;
				inside = fminf(half - away, (1.0f - t) * strap->length - strap->half * (0.20f * teeth + 0.05f + 0.22f * out_there * out_there + 0.12f * hash_unit((int)(strap->seed * 999.0f) + (int)(side * out_there * 2.5f + 3.0f), 7)));
			}
			coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);
			if (t > 0.02f)
			{
				darken_under(pixel, fmaxf(-inside, 0.0f), strap->bract ? 0.013f : 0.010f, strap->bract ? 0.55f : 0.46f);
			}
			// (short pale hairs along a bract's rim)
			if (strap->bract && coverage < 1.0f && t < 0.8f && -inside < 0.006f)
			{
				float strand = value_noise(t * strap->length * 900.0f + strap->seed * 700.0f, side * 5.0f);
				float hair = smooth_step(0.68f, 0.82f, strand) * smooth_step(0.006f, 0.0f, -inside) * 0.5f * (1.0f - coverage);
				const float white[3] = { 0.80f, 0.76f, 0.66f };

				lay_over(pixel, white, hair);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			out = side * away / fmaxf(half, 1e-5f);
			{
				float round = sqrtf(fmaxf(1.0f - out * out, 0.0f));
				float grain = fractal_noise(out * 6.0f + strap->seed * 90.0f, t * 2.5f, 3) - 0.5f;
				float fine = value_noise(out * 13.0f + strap->seed * 70.0f, t * 3.0f) - 0.5f;
				float patch = fractal_noise(px * 26.0f + strap->seed * 30.0f, py * 26.0f, 3) - 0.5f;

				for (int k = 0; k < 3; k++)
				{
					float value;

					if (strap->bract)
					{
						float dusty = value_noise(px * 380.0f, py * 380.0f);

						value = mixf(foot_pale[k], mixf(green[k], green_pale[k], clampf(0.35f + 1.3f * patch + 0.9f * grain, 0.0f, 1.0f)), smooth_step(0.05f, 0.34f, t));
						value *= mixf(0.80f, 1.06f, round) * (1.0f + 0.35f * fine);
						value = mixf(value, 0.72f, 0.12f * smooth_step(0.72f, 0.95f, dusty));
						value = mixf(value, pinkish[k], 0.70f * smooth_step(0.80f, 0.97f, fabsf(out)));
						value = mixf(value, dry[k] * (0.9f + 0.9f * fine + 0.3f * round), smooth_step(0.74f, 0.93f, t + 0.10f * patch + 0.06f * (fabsf(out) - 0.5f)));
						value *= strap->shade;
					}
					else
					{
						float veins = 1.0f - smooth_step(0.0f, 0.10f, fabsf(fabsf(out) - 0.42f));

						value = mixf(mixf(lemon_foot[k], lemon[k], smooth_step(0.05f, 0.75f, t)), mixf(orange_foot[k], orange[k], smooth_step(0.10f, 0.95f, t)), strap->orange);
						value *= 1.0f + 0.16f * grain;
						value *= mixf(0.80f + 0.10f * (1.0f - strap->orange), 1.03f, powf(round, 0.7f));
						value = mixf(value, line[k], 0.30f * veins * (1.0f - 0.4f * t) + 0.22f * fmaxf(fine, 0.0f) * 2.0f);
						if (strap->dull)
						{
							value = mixf(value, back[k] * (1.0f + 0.5f * fine), 0.80f);
						}
						// (its teeth thicker, a little orange)
						value = mixf(value, lemon_foot[k] * 0.93f, 0.42f * (1.0f - smooth_step(0.0f, strap->half * 0.75f, (1.0f - t) * strap->length)));
						// (in the shade it goes ochre, not green)
						value *= powf(strap->shade, k == 0 ? 0.8f : 1.15f);
					}
					color[k] = clampf(value, 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// A floret's style, up out of it: its two arms curled back, dusted with
// pollen; closed (one of the middle): a rough yellow club
static void draw_dandelion_style(canvas_t *canvas, random_t *random, float x, float y, float angle, float length, float closed)
{
	paint_t thread = { .dark = { 0.72f, 0.46f, 0.01f }, .light = { 0.94f, 0.68f, 0.04f }, .tip = { 0.70f, 0.52f, 0.05f }, .tip_from = 0.5f };
	paint_t arm = { .dark = { 0.42f, 0.31f, 0.03f }, .light = { 0.74f, 0.58f, 0.10f }, .tip_from = 1.0f, .rough = 0.5f };
	float ex = x + sinf(angle) * length;
	float ey = y - cosf(angle) * length;
	paint_t shadow = { .shadow = 0.35f, .tip_from = 1.0f };

	draw_segment(canvas, x + 0.002f, y + 0.003f, 0.0045f, ex + 0.002f, ey + 0.003f, 0.0045f, 0.0f, 1.0f, &shadow);
	draw_segment(canvas, x, y, 0.0028f, ex, ey, 0.0021f, 0.0f, 1.0f, &thread);
	if (closed > 0.5f)
	{
		for (int i = 0; i < 17; i++)
		{
			float t = random_range(random, 0.25f, 1.05f);
			float off = random_range(random, -1.0f, 1.0f) * 0.0048f * (0.6f + 0.4f * t);
			float tone = random_range(random, 0.78f, 1.08f);
			paint_t dust = { .dark = { 0.84f, 0.58f, 0.02f }, .light = { 1.0f, 0.86f, 0.20f }, .tip_from = 1.0f, .brightness = tone };
			float dx = mixf(x, ex, t) + cosf(angle) * off;
			float dy = mixf(y, ey, t) + sinf(angle) * off;

			draw_segment(canvas, dx, dy, random_range(random, 0.0016f, 0.0028f), dx + 0.0008f, dy, 0.0018f, 0.0f, 1.0f, &dust);
		}
		return;
	}
	for (int side = -1; side <= 1; side += 2)
	{
		float px = ex;
		float py = ey;
		float way = angle + (float)side * 0.55f;
		float curl = random_range(random, 0.30f, 0.50f);

		for (int i = 0; i < 9; i++)
		{
			float step = 0.0036f * (1.0f - 0.05f * (float)i);
			float nx = px + sinf(way) * step;
			float ny = py - cosf(way) * step;

			draw_segment(canvas, px, py, 0.0021f, nx, ny, 0.0020f, 0.0f, 1.0f, &arm);
			px = nx;
			py = ny;
			way += (float)side * curl;
		}
	}
}

// A dandelion's head from above (after a photograph): a dome of straps,
// the outer long, flat, lemon, the inner shorter and shorter, orange,
// curled in; out of them the styles with their curled arms, in the middle
// still closed
static void draw_dandelion_flower(canvas_t *canvas, random_t *random)
{
	enum { FLORETS = 260 };
	paint_t ground = { .dark = { 0.66f, 0.36f, 0.005f }, .light = { 0.76f, 0.45f, 0.01f }, .tip_from = 1.0f };
	const float outer = 0.475f;
	float first = random_range(random, 0.0f, 6.28f);

	draw_segment(canvas, 0.5f, 0.5f, 0.19f, 0.5005f, 0.5f, 0.19f, 0.0f, 1.0f, &ground);
	for (int i = 0; i < FLORETS; i++)
	{
		float u = (float)i / (float)(FLORETS - 1);
		float turn = first + (u < 0.17f ? (float)(i * 23 % 40) * 2.0f * PI_F / 40.0f + random_range(random, -0.05f, 0.05f) : (float)i * 2.399963f + random_range(random, -0.10f, 0.10f));
		float tip = (u < 0.17f ? outer * random_range(random, 0.94f, 1.025f) : mixf(outer * 0.95f, 0.045f, powf((u - 0.17f) / 0.83f, 0.92f)) * random_range(random, 0.92f, 1.06f));
		float length = mixf(0.29f, 0.085f, u) * random_range(random, 0.92f, 1.06f);
		float base = fmaxf(tip - length, 0.010f);
		float aside = random_range(random, -0.20f, 0.20f) * (0.5f + u);
		dandelion_strap_t strap = { .x = 0.5f + sinf(turn) * base, .y = 0.5f - cosf(turn) * base, .heading = turn + aside, .length = tip - base,
			.half = mixf(0.0235f, 0.0125f, smooth_step(0.1f, 1.0f, u)) * random_range(random, 0.86f, 1.12f), .turn = random_range(random, -0.35f, 0.35f) * (1.0f + 2.4f * u * u) - 1.4f * aside,
			.shade = (u < 0.35f ? random_range(random, 0.86f, 0.99f) : mixf(1.0f, 0.93f, smooth_step(0.75f, 1.0f, u)) * random_range(random, 0.92f, 1.04f)), .orange = smooth_step(0.05f, 0.62f, u + random_range(random, -0.08f, 0.08f)), .seed = random_float(random) };

		draw_dandelion_strap(canvas, &strap);
		if (u > 0.30f && random_float(random) < mixf(0.36f, 0.62f, u))
		{
			// (its own style: over its neighbours further out)
			float at = turn + random_range(random, -0.12f, 0.12f);
			float from = tip * random_range(random, 0.55f, 0.75f);
			float long_style = mixf(0.085f, 0.030f, u) * random_range(random, 0.8f, 1.15f);

			draw_dandelion_style(canvas, random, 0.5f + sinf(at) * from, 0.5f - cosf(at) * from, at + random_range(random, -0.25f, 0.25f), long_style, u > 0.66f + random_range(random, -0.14f, 0.14f) ? 1.0f : 0.0f);
		}
	}
	// The middle's: short, curled in over one another, clubs among them
	for (int i = 0; i < 30; i++)
	{
		float away = 0.062f * sqrtf(1.0f - (float)i / 30.0f);
		float turn = first + (float)i * 2.399963f;
		float x = 0.5f + sinf(turn) * away;
		float y = 0.5f - cosf(turn) * away;
		dandelion_strap_t strap = { .x = x, .y = y, .heading = turn + random_range(random, -0.9f, 0.9f), .length = random_range(random, 0.030f, 0.046f), .half = random_range(random, 0.0085f, 0.0115f),
			.turn = random_range(random, 0.8f, 1.9f) * (random_float(random) < 0.5f ? -1.0f : 1.0f), .shade = random_range(random, 0.88f, 1.02f), .orange = random_range(random, 0.8f, 1.0f),
			.seed = random_float(random) };

		draw_dandelion_strap(canvas, &strap);
		if (i % 2 == 0)
		{
			draw_dandelion_style(canvas, random, x, y, turn + random_range(random, -0.5f, 0.5f), random_range(random, 0.018f, 0.028f), 1.0f);
		}
	}
}

// Its underside: the outer florets' backs, some narrow greenish ones, two
// rings of gray green bracts with dry curled tips, the stalk's pale end
static void draw_dandelion_under(canvas_t *canvas, random_t *random)
{
	const int rings[3] = { 46, 40, 34 };
	const float green_middle[3] = { 0.660f, 0.720f, 0.420f };
	const float green_rim[3] = { 0.450f, 0.540f, 0.240f };
	paint_t ground = { .dark = { 0.27f, 0.24f, 0.10f }, .light = { 0.36f, 0.32f, 0.15f }, .tip_from = 1.0f, .rough = 0.6f };
	const float s = canvas->scale;
	const float radius = 0.077f;
	float first = random_range(random, 0.0f, 6.28f);

	for (int ring = 0; ring < 3; ring++)
	{
		for (int i = 0; i < rings[ring]; i++)
		{
			float turn = first + ((float)i + 0.37f * (float)ring + random_range(random, -0.28f, 0.28f)) * 2.0f * PI_F / (float)rings[ring];
			bool dull = ring == 2;
			float tip = (ring == 0 ? 0.470f : ring == 1 ? 0.445f : 0.385f) * random_range(random, 0.95f, 1.025f);
			dandelion_strap_t strap = { .x = 0.5f + sinf(turn) * 0.15f, .y = 0.5f - cosf(turn) * 0.15f, .heading = turn + random_range(random, -0.06f, 0.06f), .length = tip - 0.15f,
				.half = (dull ? 0.0115f : 0.0245f) * random_range(random, 0.88f, 1.12f), .turn = random_range(random, -0.22f, 0.22f), .shade = random_range(random, 0.93f, 1.03f),
				.orange = random_range(random, 0.05f, 0.30f), .seed = random_float(random), .dull = dull };

			draw_dandelion_strap(canvas, &strap);
		}
	}
	draw_segment(canvas, 0.5f, 0.5f, 0.145f, 0.5005f, 0.5f, 0.145f, 0.0f, 1.0f, &ground);
	for (int ring = 0; ring < 2; ring++)
	{
		const int count = ring == 0 ? 15 : 16;

		for (int i = 0; i < count; i++)
		{
			float turn = first + ((float)i + 0.5f * (float)ring + random_range(random, -0.16f, 0.16f)) * 2.0f * PI_F / (float)count;
			float base = ring == 0 ? 0.105f : 0.066f;
			dandelion_strap_t strap = { .x = 0.5f + sinf(turn) * base, .y = 0.5f - cosf(turn) * base, .heading = turn + random_range(random, -0.10f, 0.10f),
				.length = (ring == 0 ? 0.290f : 0.300f) * random_range(random, 0.86f, 1.08f), .half = random_range(random, 0.030f, 0.043f),
				.turn = (random_float(random) < 0.5f ? -1.0f : 1.0f) * random_range(random, 0.35f, 1.15f), .shade = ring == 0 ? random_range(random, 0.78f, 0.90f) : random_range(random, 0.96f, 1.08f),
				.seed = random_float(random), .bract = true };

			draw_dandelion_strap(canvas, &strap);
		}
	}
	// The stalk's end: a pale green dome, pitted in its middle
	for (int y = (int)((0.5f - radius * 1.3f) * s); y <= (int)((0.5f + radius * 1.3f) * s); y++)
	{
		for (int x = (int)((0.5f - radius * 1.3f) * s); x <= (int)((0.5f + radius * 1.3f) * s); x++)
		{
			float dx = (((float)x + 0.5f) / s - 0.5f) / radius;
			float dy = (((float)y + 0.5f) / s - 0.5f) / radius;
			float turn = atan2f(dy, dx);
			float away = hypotf(dx, dy) * (1.0f + 0.07f * (value_noise(turn * 4.0f + 20.0f, 3.0f) - 0.5f));
			float coverage = clampf((1.0f - away) * radius * s + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float hair = value_noise(turn * 26.0f + 90.0f, away * 3.0f);
			float pit = smooth_step(0.70f, 0.82f, value_noise((float)x / s * 260.0f, (float)y / s * 260.0f)) * smooth_step(0.62f, 0.30f, away);
			float color[3];

			darken_under(pixel, fmaxf(away - 1.0f, 0.0f) * radius, 0.012f, 0.45f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				color[k] = mixf(green_middle[k], green_rim[k], smooth_step(0.35f, 1.0f, away)) * (0.90f + 0.20f * hair) * (1.02f - 0.20f * powf(away, 4.0f));
				color[k] = mixf(color[k], 0.42f - 0.09f * (float)k, 0.55f * pit);
				color[k] = mixf(color[k], 0.80f, 0.22f * smooth_step(0.75f, 0.95f, hair) * smooth_step(0.3f, 0.8f, away));
			}
			lay_over(pixel, color, coverage);
		}
	}
}

// (its leaf's rim traced off a photograph 1024 wide, from its tip down each
// side; the third: 1 a sharp point, 0 a curve on through)
static const float DANDELION_RIGHT[][3] = {
	{ 513, 16, 1 }, { 530, 62, 0 }, { 550, 102, 0 }, { 582, 142, 0 }, { 608, 182, 0 }, { 636, 204, 0 }, { 653, 227, 1 }, { 612, 224, 0 }, { 595, 236, 0 }, { 608, 270, 0 },
	{ 640, 320, 0 }, { 672, 368, 0 }, { 704, 411, 1 }, { 662, 394, 0 }, { 626, 383, 0 }, { 602, 400, 0 }, { 617, 434, 0 }, { 646, 470, 0 }, { 683, 499, 1 }, { 686, 516, 0 },
	{ 724, 550, 0 }, { 765, 598, 1 }, { 715, 582, 0 }, { 665, 580, 0 }, { 641, 597, 0 }, { 631, 636, 0 }, { 647, 675, 1 }, { 664, 706, 0 }, { 692, 726, 1 }, { 676, 745, 0 },
	{ 704, 788, 0 }, { 770, 849, 1 }, { 705, 843, 0 }, { 648, 833, 0 }, { 612, 845, 0 }, { 604, 870, 0 }, { 635, 901, 1 }, { 622, 925, 0 }, { 632, 952, 0 }, { 656, 965, 1 },
	{ 650, 990, 0 }, { 675, 1020, 1 }, { 688, 1044, 0 }, { 698, 1078, 1 }, { 668, 1052, 0 }, { 630, 1049, 0 }, { 602, 1064, 0 }, { 597, 1090, 0 }, { 609, 1115, 1 }, { 590, 1120, 0 },
	{ 594, 1142, 0 }, { 623, 1151, 1 }, { 620, 1166, 0 }, { 658, 1193, 1 }, { 668, 1241, 1 }, { 645, 1214, 0 }, { 605, 1202, 0 }, { 580, 1212, 0 }, { 593, 1233, 1 }, { 574, 1245, 0 },
	{ 578, 1281, 1 }, { 566, 1290, 0 }, { 562, 1340, 0 }, { 566, 1400, 0 },
};
static const float DANDELION_LEFT[][3] = {
	{ 513, 16, 1 }, { 480, 60, 0 }, { 462, 102, 0 }, { 446, 148, 0 }, { 421, 172, 1 }, { 448, 182, 0 }, { 452, 206, 0 }, { 430, 236, 0 }, { 382, 268, 0 }, { 341, 314, 1 },
	{ 385, 305, 0 }, { 420, 308, 0 }, { 429, 340, 0 }, { 410, 380, 0 }, { 352, 442, 0 }, { 284, 542, 1 }, { 340, 520, 0 }, { 390, 527, 1 }, { 424, 525, 0 }, { 430, 548, 0 },
	{ 405, 585, 0 }, { 356, 613, 1 }, { 361, 642, 0 }, { 335, 692, 0 }, { 266, 732, 1 }, { 310, 730, 0 }, { 352, 742, 1 }, { 385, 719, 0 }, { 425, 718, 0 }, { 438, 746, 0 },
	{ 426, 765, 1 }, { 437, 782, 0 }, { 386, 806, 1 }, { 387, 830, 0 }, { 335, 890, 0 }, { 284, 972, 1 }, { 339, 950, 1 }, { 390, 922, 0 }, { 425, 925, 0 }, { 434, 941, 1 },
	{ 458, 965, 0 }, { 435, 985, 1 }, { 430, 1003, 0 }, { 395, 1019, 1 }, { 412, 1031, 0 }, { 389, 1048, 1 }, { 375, 1075, 0 }, { 334, 1115, 1 }, { 385, 1090, 0 }, { 425, 1088, 0 },
	{ 452, 1110, 0 }, { 435, 1130, 1 }, { 441, 1147, 0 }, { 424, 1177, 0 }, { 389, 1208, 1 }, { 440, 1189, 0 }, { 465, 1200, 0 }, { 453, 1233, 1 }, { 482, 1228, 0 }, { 500, 1265, 0 },
	{ 517, 1330, 0 }, { 536, 1400, 0 },
};
// (its veins: off its midrib, a knee, on out into a lobe; how thick)
static const float DANDELION_VEINS[][7] = {
	{ 518, 257, 572, 205, 640, 217, 0.7f }, { 527, 407, 592, 350, 692, 402, 0.9f }, { 531, 530, 598, 482, 632, 528, 0.6f }, { 534, 645, 628, 562, 750, 592, 1.0f },
	{ 536, 770, 610, 711, 640, 735, 0.6f }, { 538, 857, 616, 803, 756, 845, 1.0f }, { 539, 962, 590, 932, 620, 960, 0.6f }, { 539, 1068, 600, 1027, 688, 1068, 0.9f },
	{ 540, 1215, 580, 1184, 655, 1215, 0.7f }, { 515, 270, 455, 237, 435, 240, 0.6f }, { 517, 360, 428, 290, 352, 311, 0.8f }, { 520, 447, 420, 402, 400, 440, 0.6f },
	{ 520, 550, 432, 488, 298, 534, 1.0f }, { 519, 617, 427, 585, 400, 600, 0.5f }, { 517, 737, 440, 680, 285, 729, 1.0f }, { 513, 860, 425, 829, 405, 850, 0.6f },
	{ 512, 950, 432, 895, 298, 962, 1.0f }, { 511, 1020, 460, 1003, 432, 1004, 0.5f }, { 510, 1092, 455, 1063, 347, 1108, 0.8f }, { 513, 1190, 465, 1172, 400, 1203, 0.7f },
	{ 515, 190, 540, 150, 545, 115, 0.4f }, { 516, 155, 480, 130, 470, 110, 0.4f }, { 529, 460, 565, 432, 600, 430, 0.35f }, { 519, 800, 470, 770, 445, 775, 0.35f },
};

// A side of it, smooth through its points but for the sharp ones, into
// corners (width: this much to and fro along it, its lobes' reach)
static int dandelion_side(const float (*rim)[3], int count, float seed, float (*corners)[2], int at)
{
	const int steps = 6;

	for (int i = 0; i + 1 < count; i++)
	{
		const float *b = rim[i];
		const float *c = rim[i + 1];
		// (at a sharp point: no way on through it)
		const float *a = b[2] > 0.5f || i == 0 ? b : rim[i - 1];
		const float *d = c[2] > 0.5f || i + 2 >= count ? c : rim[i + 2];

		for (int n = 0; n < steps; n++)
		{
			float t = (float)n / (float)steps;
			float point[2];
			float reach;

			for (int k = 0; k < 2; k++)
			{
				point[k] = 0.5f * (2.0f * b[k] + (c[k] - a[k]) * t + (2.0f * a[k] - 5.0f * b[k] + 4.0f * c[k] - d[k]) * t * t + (3.0f * b[k] - a[k] - 3.0f * c[k] + d[k]) * t * t * t);
			}
			reach = 1.0f + 0.22f * (value_noise(point[1] / 170.0f + seed, seed) - 0.5f) * smooth_step(20.0f, 120.0f, point[1]);
			corners[at][0] = 0.5f + (point[0] - 512.0f) * reach / 1024.0f;
			corners[at++][1] = point[1] / 1024.0f;
		}
	}
	return at;
}

// A dandelion's leaf (after a photograph): long, its lobes pointing back
// down to its stalk, small teeth between them; a pale thick midrib going
// over into its stalk, veins off it that bend at a knee out into the lobes
static void draw_dandelion_leaf(canvas_t *canvas, random_t *random)
{
	enum { RIGHT = sizeof(DANDELION_RIGHT) / sizeof(DANDELION_RIGHT[0]), LEFT = sizeof(DANDELION_LEFT) / sizeof(DANDELION_LEFT[0]), VEINS = sizeof(DANDELION_VEINS) / sizeof(DANDELION_VEINS[0]) };
	const float midrib[10][2] = { { 513, 20 }, { 516, 200 }, { 521, 400 }, { 525, 600 }, { 526, 800 }, { 524, 1000 }, { 526, 1180 }, { 534, 1300 }, { 553, 1410 }, { 580, 1505 } };
	const float thick_at[10] = { 1.2f, 2.4f, 4.0f, 6.5f, 9.5f, 12.5f, 14.5f, 16.5f, 18.5f, 19.0f };
	const float green[3] = { 0.310f, 0.480f, 0.135f };
	const float light_green[3] = { 0.375f, 0.555f, 0.130f };
	const float vein_green[3] = { 0.550f, 0.720f, 0.260f };
	const float rib_green[3] = { 0.660f, 0.780f, 0.330f };
	const float stalk_pale[3] = { 0.720f, 0.760f, 0.430f };
	const float s = canvas->scale;
	const float seed = random_range(random, 10.0f, 300.0f);
	float corners[(RIGHT + LEFT) * 6][2];
	float turned[LEFT * 6][2];
	float rib[10][2];
	float lines[VEINS][5][2];
	int count = dandelion_side(DANDELION_RIGHT, RIGHT, seed, corners, 0);
	int left_count = dandelion_side(DANDELION_LEFT, LEFT, seed + 40.0f, turned, 0);

	for (int i = left_count - 1; i >= 0; i--)
	{
		corners[count][0] = turned[i][0];
		corners[count++][1] = turned[i][1];
	}
	for (int i = 0; i < 10; i++)
	{
		rib[i][0] = 0.5f + (midrib[i][0] - 512.0f) / 1024.0f;
		rib[i][1] = midrib[i][1] / 1024.0f;
	}
	for (int v = 0; v < VEINS; v++)
	{
		for (int k = 0; k < 2; k++)
		{
			float from = DANDELION_VEINS[v][k];
			float knee = DANDELION_VEINS[v][2 + k];
			float to = DANDELION_VEINS[v][4 + k];
			// (its knee rounded off)
			float before = mixf(from, knee, 0.74f);
			float after = mixf(knee, to, 0.22f);
			float at[5] = { from, before, 0.5f * knee + 0.25f * (before + after), after, to };

			for (int i = 0; i < 5; i++)
			{
				lines[v][i][k] = at[i] / 1024.0f;
			}
		}
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			// (a little to and fro for its veins, nothing ruled)
			float wx = px + 0.006f * (value_noise(px * 30.0f + seed, py * 30.0f) - 0.5f);
			float wy = py + 0.006f * (value_noise(px * 30.0f, py * 30.0f + seed) - 0.5f);
			float nearest = 1e9f;
			bool inside = false;
			float along = 0.0f;
			float from_mid;
			float thick;
			float stalk;
			float blade;
			float vein = 0.0f;
			float hollow;
			float coverage;
			float color[3];
			float first;
			float second;
			float net;

			if (px < 0.22f || px > 0.80f)
			{
				continue;
			}
			for (int i = 0, j = count - 1; i < count; j = i++)
			{
				float dx = corners[j][0] - corners[i][0];
				float dy = corners[j][1] - corners[i][1];
				float t = clampf(((px - corners[i][0]) * dx + (py - corners[i][1]) * dy) / fmaxf(dx * dx + dy * dy, 1e-9f), 0.0f, 1.0f);

				nearest = fminf(nearest, hypotf(px - corners[i][0] - dx * t, py - corners[i][1] - dy * t));
				if ((corners[i][1] > py) != (corners[j][1] > py) && px < dx * (py - corners[i][1]) / dy + corners[i][0])
				{
					inside = !inside;
				}
			}
			blade = clampf((inside ? nearest : -nearest) * s + 0.5f, 0.0f, 1.0f);
			from_mid = from_polyline((const float (*)[2])rib, 10, px, py, &along);
			{
				int at = (int)fminf(along * 9.0f, 8.0f);

				thick = mixf(thick_at[at], thick_at[at + 1], along * 9.0f - (float)at) / 1024.0f;
			}
			stalk = clampf((thick - from_mid) * s + 0.5f, 0.0f, 1.0f) * (along < 0.9995f ? 1.0f : 0.0f);
			coverage = fmaxf(blade, along > 0.75f ? stalk : 0.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			hollow = fmaxf(from_mid - thick, 0.0f);
			for (int v = 0; v < VEINS; v++)
			{
				float at = 0.0f;
				float away = from_polyline((const float (*)[2])lines[v], 5, wx, wy, &at);
				float wide = 0.0027f * DANDELION_VEINS[v][6] * (1.0f - 0.70f * at);

				vein = fmaxf(vein, (1.0f - smooth_step(wide * 0.5f, wide * 1.6f, away)) * (1.0f - 0.65f * at));
				hollow = fminf(hollow, fmaxf(away - wide, 0.0f) / (0.5f + 0.5f * DANDELION_VEINS[v][6]));
			}
			cell_distances(wx + 0.012f * value_noise(px * 40.0f, py * 40.0f), wy, 0.046f, (int)seed, &first, &second);
			net = 0.42f * (1.0f - smooth_step(0.0006f, 0.0032f, second - first));
			cell_distances(wx, wy + 0.006f * value_noise(px * 70.0f, py * 70.0f), 0.014f, (int)seed + 7, &first, &second);
			net = fmaxf(net, 0.17f * (1.0f - smooth_step(0.0004f, 0.0024f, second - first)));
			{
				float patch = fractal_noise(px * 9.0f + seed, py * 9.0f, 4) - 0.5f;
				float grain = fractal_noise(px * 190.0f, py * 190.0f + seed, 2) - 0.5f;
				float strings = value_noise((px - 0.5f) * 420.0f, py * 14.0f) - 0.5f;
				float rim = inside ? 1.0f - smooth_step(0.0f, 0.05f, nearest) : 1.0f;
				float round = clampf(1.0f - from_mid / fmaxf(thick, 1e-5f), 0.0f, 1.0f);

				for (int k = 0; k < 3; k++)
				{
					float value = mixf(green[k], light_green[k], clampf(0.62f * rim + 1.4f * patch, 0.0f, 1.0f));
					float stem = mixf(rib_green[k], stalk_pale[k], smooth_step(0.80f, 1.0f, along));

					value *= mixf(0.90f, 1.04f, smooth_step(0.0f, 0.022f, hollow)) * (1.0f + 0.30f * grain);
					value = mixf(value, vein_green[k], net * 0.45f);
					value = mixf(value, vein_green[k] * 1.04f, 0.88f * vein);
					stem *= (0.78f + 0.30f * sqrtf(round)) * (1.0f + 0.20f * strings) * (1.0f + 0.10f * grain);
					color[k] = clampf(mixf(value, stem, stalk), 0.0f, 1.0f);
				}
				lay_over(&canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4], color, coverage);
			}
		}
	}
}

// --- Mugwort ---------------------------------------------------------------------------

#define MUGWORT_LOBES 64
#define MUGWORT_POINTS 5

// One lobe of a mugwort's leaf: a blade along its own vein
typedef struct
{
	float way[MUGWORT_POINTS][2];
	float half;                    // at its widest
	float vein;                    // its vein's half width at its foot
	float low[2];                  // the box round it
	float high[2];
} mugwort_lobe_t;

// A leaf of it: its foot, heading (0 up), turning by turn over its length
typedef struct
{
	float x;
	float y;
	float heading;
	float turn;
	float length;
	float spread;                  // how far its lobes stand out, of the photograph's
	float slender;                 // its lobes' width, likewise
	float under;                   // 0: dark green, 1: its felted gray underside
	float shade;
	float fine;                    // 0: the big leaf, all its small lobes; 1: a small one, simpler
	bool lone;                     // a lobe alone, no stalk
	float seed;
} mugwort_leaf_t;

typedef struct
{
	const mugwort_leaf_t *leaf;
	mugwort_lobe_t lobes[MUGWORT_LOBES];
	int count;
} mugwort_shape_t;

// The leaf's own point (along it 0..1, across it) on the picture
static void mugwort_place(const mugwort_leaf_t *leaf, float along, float across, float *x, float *y)
{
	float way = leaf->heading + leaf->turn * along;
	// (its middle line: an arc)
	float middle = leaf->heading + 0.5f * leaf->turn * along;

	*x = leaf->x + (sinf(middle) * along + cosf(way) * across) * leaf->length;
	*y = leaf->y + (-cosf(middle) * along + sinf(way) * across) * leaf->length;
}

static void mugwort_lobe(mugwort_shape_t *shape, float a0, float c0, float a1, float c1, float bow, float half, float vein)
{
	mugwort_lobe_t *lobe;
	float along = a1 - a0;
	float across = c1 - c0;

	if (shape->count >= MUGWORT_LOBES)
	{
		return;
	}
	lobe = &shape->lobes[shape->count++];
	lobe->half = half * shape->leaf->length;
	lobe->vein = vein * shape->leaf->length;
	for (int k = 0; k < 2; k++)
	{
		lobe->low[k] = 1e9f;
		lobe->high[k] = -1e9f;
	}
	for (int i = 0; i < MUGWORT_POINTS; i++)
	{
		float t = (float)i / (float)(MUGWORT_POINTS - 1);
		float off = bow * 4.0f * t * (1.0f - t);

		mugwort_place(shape->leaf, a0 + along * t - across * off, c0 + across * t + along * off, &lobe->way[i][0], &lobe->way[i][1]);
		for (int k = 0; k < 2; k++)
		{
			lobe->low[k] = fminf(lobe->low[k], lobe->way[i][k]);
			lobe->high[k] = fmaxf(lobe->high[k], lobe->way[i][k]);
		}
	}
}

// A lobe with its own small ones by turns along it (pairs), pointing on
static void mugwort_branch(mugwort_shape_t *shape, random_t *random, float a0, float c0, float a1, float c1, float half, float vein, int pairs, float first, float reach)
{
	float along = a1 - a0;
	float across = c1 - c0;
	float length = hypotf(along, across);
	float bow = random_range(random, -0.05f, 0.05f);

	mugwort_lobe(shape, a0, c0, a1, c1, bow, half, vein);
	for (int i = 0; i < pairs; i++)
	{
		for (int side = -1; side <= 1; side += 2)
		{
			float at = first + (0.83f - first) * ((float)i + (side > 0 ? 0.18f : 0.0f) + random_range(random, -0.12f, 0.12f)) / (float)pairs;
			float lean = (float)side * random_range(random, 0.44f, 0.64f);
			float size = length * reach * mixf(1.0f, 0.55f, (float)i / (float)pairs) * random_range(random, 0.80f, 1.12f);
			float ua = along / length;
			float uc = across / length;
			float off = bow * 4.0f * at * (1.0f - at);
			float from_a = a0 + along * at - across * off;
			float from_c = c0 + across * at + along * off;

			mugwort_lobe(shape, from_a, from_c, from_a + (ua * cosf(lean) - uc * sinf(lean)) * size, from_c + (uc * cosf(lean) + ua * sinf(lean)) * size, 0.05f * (float)side, size * 0.170f * shape->leaf->slender,
				vein * 0.36f);
		}
	}
}

// A mugwort's leaf (after a photograph): cut nearly to its midrib in lobes,
// each cut again, all pointing on; dark green above with a gray bloom, pale
// gray felt beneath; its veins pale
static void draw_mugwort_leaf(canvas_t *canvas, random_t *random, const mugwort_leaf_t *leaf)
{
	static const float dark[3] = { 0.235f, 0.335f, 0.135f };
	static const float bloom[3] = { 0.400f, 0.495f, 0.300f };
	static const float felt[3] = { 0.620f, 0.655f, 0.540f };
	static const float felt_dark[3] = { 0.480f, 0.535f, 0.390f };
	static const float rib[3] = { 0.540f, 0.590f, 0.355f };
	static const float stalk_pale[3] = { 0.630f, 0.650f, 0.480f };
	const float s = canvas->scale;
	const float w = leaf->slender;
	const float spread = leaf->spread;
	const float melt = 0.010f * leaf->length;
	const int pairs = leaf->fine > 0.5f ? 1 : 2;
	mugwort_shape_t shape = { .leaf = leaf };
	float low[2] = { 1e9f, 1e9f };
	float high[2] = { -1e9f, -1e9f };
	float stalk[7][2];

	if (leaf->lone)
	{
		mugwort_branch(&shape, random, 0.0f, 0.0f, 1.0f, 0.0f, 0.17f * w, 0.014f, 2, 0.34f, 0.50f);
	}
	else
	{
		// (its three pairs of lobes, the lowest shorter, and the last lobe)
		static const float pair_at[3] = { 0.165f, 0.240f, 0.480f };
		static const float pair_to[3][2] = { { 0.375f, 0.310f }, { 0.625f, 0.275f }, { 0.770f, 0.200f } };

		mugwort_lobe(&shape, 0.10f, 0.0f, 0.70f, 0.0f, 0.0f, 0.030f * w, 0.0f);
		mugwort_branch(&shape, random, 0.42f, 0.0f, 1.0f, 0.0f, 0.062f * w, 0.0f, leaf->fine > 0.5f ? 2 : 3, 0.30f, 0.40f);
		for (int i = 0; i < 3; i++)
		{
			for (int side = -1; side <= 1; side += 2)
			{
				float at = pair_at[i] + random_range(random, -0.018f, 0.018f);

				mugwort_branch(&shape, random, at, 0.0f, pair_to[i][0] + random_range(random, -0.05f, 0.05f), (float)side * pair_to[i][1] * spread * random_range(random, 0.88f, 1.08f),
					(i == 1 ? 0.052f : 0.040f) * w, 0.0046f, pairs, 0.42f, i == 1 ? 0.46f : 0.44f);
			}
		}
		if (leaf->fine > 0.5f)
		{
			// (two little ones by its stalk's foot)
			mugwort_lobe(&shape, 0.10f, 0.0f, 0.17f, -0.085f * spread, 0.0f, 0.020f, 0.003f);
			mugwort_lobe(&shape, 0.07f, 0.0f, 0.15f, 0.080f * spread, 0.0f, 0.020f, 0.003f);
		}
	}
	for (int i = 0; i < 7; i++)
	{
		mugwort_place(leaf, (float)i / 6.0f, 0.0f, &stalk[i][0], &stalk[i][1]);
	}
	for (int i = 0; i < shape.count; i++)
	{
		for (int k = 0; k < 2; k++)
		{
			low[k] = fminf(low[k], fminf(shape.lobes[i].low[k] - shape.lobes[i].half, leaf->x * (k == 0 ? 1.0f : 0.0f) + leaf->y * (k == 1 ? 1.0f : 0.0f)));
			high[k] = fmaxf(high[k], fmaxf(shape.lobes[i].high[k] + shape.lobes[i].half, k == 0 ? leaf->x : leaf->y));
		}
	}
	for (int y = (int)fmaxf((low[1] - 0.012f) * s, 0.0f); y <= (int)fminf((high[1] + 0.012f) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low[0] - 0.012f) * s, 0.0f); x <= (int)fminf((high[0] + 0.012f) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float ragged = (value_noise(px / leaf->length * 34.0f + leaf->seed * 60.0f, py / leaf->length * 34.0f) - 0.5f) * 0.006f * leaf->length;
			float field = -1.0f;
			float vein = 0.0f;
			float groove = 1e9f;
			float along = 0.0f;
			float from_stalk = from_polyline((const float (*)[2])stalk, 7, px, py, &along);
			float thick = leaf->length * (leaf->lone ? 0.010f : mixf(mixf(0.0170f, 0.0070f, smooth_step(0.0f, 0.36f, along)), 0.0010f, smooth_step(0.30f, 0.95f, along)));
			float on_stalk;
			float blade;
			float coverage;
			float color[3];

			for (int i = 0; i < shape.count; i++)
			{
				const mugwort_lobe_t *lobe = &shape.lobes[i];
				float margin = lobe->half + 0.02f;
				float t = 0.0f;
				float away;
				float half;
				float one;

				if (px < lobe->low[0] - margin || px > lobe->high[0] + margin || py < lobe->low[1] - margin || py > lobe->high[1] + margin)
				{
					continue;
				}
				away = from_polyline((const float (*)[2])lobe->way, MUGWORT_POINTS, px, py, &t);
				half = lobe->half * (t < 0.50f ? mixf(0.40f, 1.0f, smooth_step(0.0f, 0.50f, t)) : powf(fmaxf(1.0f - powf((t - 0.50f) / 0.50f, 1.9f), 0.0f), 0.95f));
				one = half - away;
								// (melted into the rest: round hollows between lobes)
				{
					float mix = clampf(0.5f + 0.5f * (one - field) / melt, 0.0f, 1.0f);

					field = mixf(field, one, mix) + melt * mix * (1.0f - mix);
				}
				if (lobe->vein > 0.0f)
				{
					float wide = fmaxf(lobe->vein * (1.0f - 0.85f * t), 0.0f);

					vein = fmaxf(vein, clampf((wide - away) * s + 0.55f, 0.0f, 1.0f) * (1.0f - 0.75f * t * t));
					groove = fminf(groove, fmaxf(away - wide, 0.0f));
				}
			}
			field += ragged * smooth_step(0.0f, 0.4f, along);
			on_stalk = clampf((thick - from_stalk) * s + 0.5f, 0.0f, 1.0f) * (along > 0.001f ? 1.0f : 0.0f);
			blade = clampf(field * s + 0.5f, 0.0f, 1.0f);
			coverage = fmaxf(blade, on_stalk);
			if (along > 0.02f)
			{
				darken_under(pixel, fmaxf(fminf(-field, from_stalk - thick), 0.0f), 0.010f, 0.42f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			groove = fminf(groove, fmaxf(from_stalk - thick, 0.0f));
			{
				float lx = (px - leaf->x) / leaf->length;
				float ly = (py - leaf->y) / leaf->length;
				float patch = fractal_noise(lx * 5.0f + leaf->seed * 90.0f, ly * 5.0f, 3) - 0.5f;
				// (short hairs lying all over it, pale)
				float lie = 6.0f * fractal_noise(px * 38.0f + leaf->seed * 20.0f, py * 38.0f, 2);
				float hairs = fractal_noise((px * cosf(lie) + py * sinf(lie)) * 330.0f + leaf->seed * 30.0f, (py * cosf(lie) - px * sinf(lie)) * 120.0f, 2) - 0.5f;
				float felted = 0.6f * hairs + 0.4f * (value_noise(px * 420.0f, py * 420.0f) - 0.5f);
				float cloth = smooth_step(0.10f, 0.24f, hairs);
				float rim = 1.0f - smooth_step(0.0f, 0.0045f, field);
				float puff = smooth_step(0.0f, 0.020f * leaf->length + 0.002f, groove);
				float round = sqrtf(clampf(1.0f - from_stalk / fmaxf(thick, 1e-5f), 0.0f, 1.0f));

				for (int k = 0; k < 3; k++)
				{
					float upper = mixf(dark[k], bloom[k], clampf(0.38f + 1.5f * patch + 0.10f * leaf->fine, 0.0f, 1.0f));
					float lower = mixf(felt_dark[k], felt[k], clampf(0.62f + 1.4f * patch, 0.0f, 1.0f));
					float value = mixf(mixf(upper, bloom[k] * 1.15f, 0.38f * cloth), lower, leaf->under);
					float pale = mixf(rib[k], felt[k] * 1.10f, leaf->under);

					value *= mixf(0.86f, 1.03f, puff) * (1.0f + 0.42f * felted);
					value = mixf(value, pale * 0.88f, 0.42f * rim);
					value = mixf(value, pale, 0.80f * vein);
					value = mixf(value, mixf(stalk_pale[k], pale, smooth_step(0.1f, 0.5f, along)) * (0.76f + 0.30f * round) * (1.0f + 0.5f * felted), on_stalk * mixf(1.0f, 0.8f, smooth_step(0.6f, 1.0f, along)));
					color[k] = clampf(value * leaf->shade, 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// One leaf alone, its foot at the bottom, one lobe turned over
static void draw_mugwort_single(canvas_t *canvas, random_t *random)
{
	mugwort_leaf_t leaf = { .x = 0.518f, .y = 0.985f, .heading = -0.02f, .turn = random_range(random, -0.10f, 0.02f), .length = 0.965f, .spread = 1.0f, .slender = 1.0f, .shade = 1.0f, .seed = random_float(random) };
	mugwort_leaf_t turned = { .length = 0.265f, .slender = 1.0f, .under = 0.85f, .shade = 0.98f, .lone = true, .seed = random_float(random) };
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	draw_mugwort_leaf(canvas, random, &leaf);
	mugwort_place(&leaf, 0.54f, side * 0.035f, &turned.x, &turned.y);
	turned.heading = side * 0.52f;
	turned.turn = side * 0.25f;
	draw_mugwort_leaf(canvas, random, &turned);
}

// A stem of it: ribbed, olive, brown red here and there
static void draw_mugwort_stem(canvas_t *canvas, float ax, float ay, float cx, float cy, float bx, float by, float foot, float tip, float seed)
{
	static const float olive[3] = { 0.500f, 0.510f, 0.240f };
	static const float brown[3] = { 0.530f, 0.415f, 0.290f };
	static const float pale[3] = { 0.740f, 0.690f, 0.500f };
	const float s = canvas->scale;
	float way[17][2];
	float low[2] = { 1e9f, 1e9f };
	float high[2] = { -1e9f, -1e9f };

	for (int i = 0; i < 17; i++)
	{
		float heading;

		quadratic_at(ax, ay, cx, cy, bx, by, (float)i / 16.0f, &way[i][0], &way[i][1], &heading);
		for (int k = 0; k < 2; k++)
		{
			low[k] = fminf(low[k], way[i][k]);
			high[k] = fmaxf(high[k], way[i][k]);
		}
	}
	for (int y = (int)fmaxf((low[1] - 0.03f) * s, 0.0f); y <= (int)fminf((high[1] + 0.03f) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low[0] - 0.03f) * s, 0.0f); x <= (int)fminf((high[0] + 0.03f) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float along = 0.0f;
			float away = from_polyline((const float (*)[2])way, 17, px, py, &along);
			float half = mixf(foot, tip, along);
			float coverage = clampf((half - away) * s + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			int piece = (int)fminf(along * 16.0f, 15.0f);
			float out;
			float ribs;
			float tint;
			float color[3];

			if (along > 0.01f && along < 0.995f)
			{
				darken_under(pixel, fmaxf(away - half, 0.0f), 0.007f, 0.4f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			out = clampf(away / half, 0.0f, 1.0f) * ((way[piece + 1][0] - way[piece][0]) * (py - way[piece][1]) - (way[piece + 1][1] - way[piece][1]) * (px - way[piece][0]) < 0.0f ? -1.0f : 1.0f);
			ribs = value_noise(out * 3.6f + seed * 40.0f, along * 3.0f) - 0.5f;
			tint = smooth_step(0.35f, 0.70f, fractal_noise(along * 5.0f + seed * 70.0f, out * 1.2f + 3.0f, 3) + 0.25f * ribs);
			for (int k = 0; k < 3; k++)
			{
				float value = mixf(olive[k], brown[k], tint);

				value = mixf(value, pale[k], clampf(2.0f * ribs + 0.15f, 0.0f, 0.80f));
				value *= (0.62f + 0.46f * sqrtf(fmaxf(1.0f - (out + 0.25f) * (out + 0.25f) * 0.64f, 0.0f))) * (1.0f + 0.22f * (value_noise(px * 300.0f, py * 120.0f) - 0.5f));
				color[k] = clampf(value, 0.0f, 1.0f);
			}
			lay_over(pixel, color, coverage);
		}
	}
}

// One of its small flower heads, an egg of green scales with pale rims, the
// florets' yellow at its mouth, rust brown at their tips; pointing at angle
static void draw_mugwort_bead(canvas_t *canvas, float x0, float y0, float angle, float length, float shade, float yellow, float seed)
{
	static const float green[3] = { 0.660f, 0.625f, 0.300f };
	static const float deep[3] = { 0.370f, 0.385f, 0.170f };
	static const float gold[3] = { 0.900f, 0.780f, 0.380f };
	static const float cream[3] = { 0.900f, 0.820f, 0.620f };
	static const float rust[3] = { 0.590f, 0.350f, 0.200f };
	const float s = canvas->scale;
	const float half_most = length * 0.35f;
	const float reach = length * 0.75f;
	const float cx = x0 + sinf(angle) * length * 0.5f;
	const float cy = y0 - cosf(angle) * length * 0.5f;

	for (int y = (int)fmaxf((cy - reach) * s, 0.0f); y <= (int)fminf((cy + reach) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((cx - reach) * s, 0.0f); x <= (int)fminf((cx + reach) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float t = (px * sinf(angle) - py * cosf(angle)) / length;
			float v = (px * cosf(angle) + py * sinf(angle)) / half_most;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float half = t > 0.0f && t < 1.0f ? powf(sinf(PI_F * powf(t, 0.92f)), 0.60f) * (1.0f + 0.08f * sinf(t * 30.0f + v * 3.0f + seed * 20.0f) * smooth_step(0.6f, 0.9f, t)) : 0.0f;
			float inside = (half - fabsf(v)) * half_most;
			float coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);
			float color[3];

			if (t <= 0.0f || t >= 1.0f)
			{
				continue;
			}
			darken_under(pixel, fmaxf(-inside, 0.0f), 0.0040f, 0.55f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float across = clampf(v / fmaxf(half, 1e-4f), -1.0f, 1.0f);
				// (its scales, in rows, by turns)
				float row = t * 2.6f;
				float in_row = row - floorf(row);
				float place = across * 1.3f + 0.5f * floorf(row) + seed;
				float scale = fabsf(place - floorf(place) - 0.5f) * 2.0f;
				float edge = 1.0f - smooth_step(0.0f, 0.16f, fabsf(in_row - 0.95f + 0.45f * scale * scale));
				float light = 0.70f + 0.42f * sqrtf(fmaxf(1.0f - (across + 0.3f) * (across + 0.3f) * 0.6f, 0.0f));
				float mouth = smooth_step(0.55f, 0.85f, t + 0.12f * (value_noise(px * 420.0f, py * 420.0f + seed * 9.0f) - 0.5f));
				float specks = value_noise(px * 520.0f + seed * 70.0f, py * 520.0f);

				for (int k = 0; k < 3; k++)
				{
					float value = mixf(deep[k], green[k], smooth_step(0.0f, 0.5f, t));

					value = mixf(value, cream[k], 0.70f * edge * (1.0f - mouth));
					value = mixf(value, mixf(green[k] * 1.1f, gold[k], yellow), mouth * 0.9f);
					value = mixf(value, rust[k], smooth_step(0.42f, 0.62f, specks) * smooth_step(0.62f, 0.90f, t) * 0.85f);
					value = mixf(value, cream[k], smooth_step(0.68f, 0.84f, 1.0f - specks) * 0.60f);
					color[k] = clampf(value * light * shade, 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// A knot of them, across its middle size wide, facing way
static void draw_mugwort_knot(canvas_t *canvas, random_t *random, float x, float y, float way, float size)
{
	const int count = 14;

	for (int i = 0; i < count; i++)
	{
		// (from its rim in to its middle: those last on top, lit)
		float in = (float)i / (float)(count - 1);
		float away = 0.38f * size * sqrtf(1.0f - 0.97f * in);
		float turn = (float)i * 2.399963f + random_range(random, -0.3f, 0.3f);
		float bx = x + sinf(turn) * away;
		float by = y - cosf(turn) * away;
		float length = size * random_range(random, 0.33f, 0.42f);
		float lean = way + sinf(turn - way) * 1.1f * (1.0f - in) + random_range(random, -0.30f, 0.30f);

		draw_mugwort_bead(canvas, bx - sinf(lean) * length * 0.5f, by + cosf(lean) * length * 0.5f, lean, length, mixf(0.74f, 1.14f, in) * random_range(random, 0.93f, 1.06f), random_range(random, 0.45f, 1.0f),
			random_float(random));
	}
}

// Knots along a shoot, by turns each side of it, thicker towards its tip
static void draw_mugwort_spike(canvas_t *canvas, random_t *random, float ax, float ay, float cx, float cy, float bx, float by, float from, float gap, float size)
{
	float length = hypotf(bx - ax, by - ay);
	int count = (int)fmaxf(length * (1.0f - from) / gap, 1.0f);

	for (int i = 0; i <= count; i++)
	{
		float t = mixf(from, 1.0f, (float)i / (float)count);
		float side = i == count || i % 5 == 4 ? 0.0f : (i % 2 == 0 ? -1.0f : 1.0f);
		float x;
		float y;
		float heading;
		float one = size * random_range(random, 0.84f, 1.10f) * mixf(1.0f, 0.80f, t);
		float off = side * one * random_range(random, 0.42f, 0.66f) * mixf(1.0f, 0.55f, t);

		quadratic_at(ax, ay, cx, cy, bx, by, t, &x, &y, &heading);
		if (side != 0.0f)
		{
			float ex = x + cosf(heading) * off + sinf(heading) * one * 0.35f;
			float ey = y + sinf(heading) * off - cosf(heading) * one * 0.35f;

			draw_mugwort_stem(canvas, x, y, 0.5f * (x + ex), 0.5f * (y + ey) - 0.002f, ex, ey, 0.0030f, 0.0026f, random_float(random));
			x = ex;
			y = ey;
		}
		draw_mugwort_knot(canvas, random, x, y, heading + side * 0.55f, one);
	}
}

// Its flowering top (after a photograph): a ribbed stem, shoots off it by
// turns, shorter and shorter, knots of small heads along them, narrow cut
// leaves in their corners, the knots close together at the top
static void draw_mugwort_flowers(canvas_t *canvas, random_t *random)
{
	const float foot = 0.985f;
	const float top = 0.052f;
	const float lean = random_range(random, -0.02f, 0.02f);
	const float seed = random_float(random);
	const int shoots = 8;
	float first = random_float(random) < 0.5f ? -1.0f : 1.0f;
	float at_x[9];
	float at_y[9];
	float to[9][4];

	for (int i = 0; i < shoots; i++)
	{
		float t = mixf(0.150f, 0.780f, powf((float)i / (float)(shoots - 1), 0.92f));
		float side = i % 2 == 0 ? first : -first;
		float length = mixf(0.345f, 0.080f, powf((float)i / (float)(shoots - 1), 0.80f)) * random_range(random, 0.92f, 1.06f);
		float way = side * random_range(random, 0.46f, 0.58f);
		float heading;

		quadratic_at(0.5f, foot, 0.5f + lean, 0.5f, 0.5f, top, t, &at_x[i], &at_y[i], &heading);
		to[i][2] = at_x[i] + sinf(way) * length;
		to[i][3] = at_y[i] - cosf(way) * length;
		to[i][0] = at_x[i] + sinf(way * 0.75f) * length * 0.55f;
		to[i][1] = at_y[i] - cosf(way * 0.75f) * length * 0.55f;
	}
	// The leaves first, behind it all: one in each corner, two hanging below
	for (int i = -2; i < shoots; i++)
	{
		int n = i < 0 ? 0 : i;
		float side = i < 0 ? (i == -2 ? -first : first) : (i % 2 == 0 ? first : -first);
		mugwort_leaf_t leaf = { .x = at_x[n], .y = at_y[n] + (i < 0 ? 0.030f * (float)(-i) : 0.004f), .heading = side * (i < 0 ? 0.85f : random_range(random, 0.75f, 1.15f)),
			.turn = side * (i < 0 ? 1.35f : random_range(random, -0.1f, 0.45f)), .length = (i < 0 ? 0.205f : mixf(0.225f, 0.135f, (float)n / (float)(shoots - 1))) * random_range(random, 0.88f, 1.1f), .spread = 0.62f,
			.slender = 0.95f, .shade = random_range(random, 0.94f, 1.08f), .fine = 1.0f, .seed = random_float(random) };

		draw_mugwort_leaf(canvas, random, &leaf);
	}
	for (int i = 0; i < shoots; i++)
	{
		draw_mugwort_stem(canvas, at_x[i], at_y[i], to[i][0], to[i][1], to[i][2], to[i][3], 0.0068f, 0.0036f, seed + (float)i);
	}
	draw_mugwort_stem(canvas, 0.5f, foot, 0.5f + lean, 0.5f, 0.5f, top, 0.0106f, 0.0046f, seed);
	for (int i = 0; i < shoots; i++)
	{
		draw_mugwort_spike(canvas, random, at_x[i], at_y[i], to[i][0], to[i][1], to[i][2], to[i][3], i > 5 ? 0.60f : 0.36f, 0.026f, i > 4 ? 0.047f : 0.053f);
	}
	{
		float x;
		float y;
		float heading;

		quadratic_at(0.5f, foot, 0.5f + lean, 0.5f, 0.5f, top, 0.80f, &x, &y, &heading);
		draw_mugwort_spike(canvas, random, x, y, 0.5f, 0.5f * (y + top), 0.5f, top, 0.0f, 0.0125f, 0.050f);
	}
}

// A leafy top of it, before it flowers (after a photograph): leaves by turns
// each side, up and out, some seen from their pale felted underside; small
// gray ones folded together at its tip
static void draw_mugwort_sprig(canvas_t *canvas, random_t *random)
{
	const float foot = 0.985f;
	const float top = 0.150f;
	const float lean = random_range(random, -0.02f, 0.02f);
	const float seed = random_float(random);
	const int nodes = 9;
	float first = random_float(random) < 0.5f ? -1.0f : 1.0f;

	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 0; i < nodes; i++)
		{
			float t = mixf(0.060f, 0.88f, (float)i / (float)(nodes - 1));
			float side = i % 2 == 0 ? first : -first;
			float x;
			float y;
			float heading;

			quadratic_at(0.5f, foot, 0.5f + lean, 0.55f, 0.5f, top, t, &x, &y, &heading);
			if (pass == 0)
			{
				// (the small ones of the shoot in its corner, some turned over)
				mugwort_leaf_t small = { .x = x, .y = y - 0.01f, .heading = side * random_range(random, 0.15f, 0.42f), .turn = side * random_range(random, -0.1f, 0.5f),
					.length = mixf(0.235f, 0.140f, t) * random_range(random, 0.85f, 1.1f), .spread = 0.75f, .slender = 0.95f, .under = random_float(random) < 0.45f ? 1.0f : 0.0f, .shade = random_range(random, 0.88f, 1.0f),
					.fine = 1.0f, .seed = random_float(random) };

				draw_mugwort_leaf(canvas, random, &small);
			}
			else
			{
				mugwort_leaf_t leaf = { .x = x, .y = y, .heading = side * random_range(random, 0.38f, 0.55f), .turn = side * random_range(random, 0.55f, 1.05f),
					.length = mixf(0.360f, 0.215f, smooth_step(0.35f, 1.0f, t)) * (i == 0 ? 0.86f : 1.0f) * random_range(random, 0.92f, 1.06f), .spread = random_range(random, 0.88f, 1.05f), .slender = 1.0f,
					.under = i > 3 && random_float(random) < 0.15f ? 0.8f : 0.0f, .shade = random_range(random, 0.96f, 1.08f), .fine = 1.0f, .seed = random_float(random) };

				draw_mugwort_leaf(canvas, random, &leaf);
			}
		}
	}
	draw_mugwort_stem(canvas, 0.5f, foot, 0.5f + lean, 0.55f, 0.5f, top, 0.0118f, 0.0052f, seed);
	for (int i = 0; i < 7; i++)
	{
		float in = (float)i / 6.0f;
		float side = i % 2 == 0 ? 1.0f : -1.0f;
		mugwort_leaf_t leaf = { .x = 0.5f + side * 0.003f, .y = top + mixf(0.055f, 0.0f, in), .heading = side * mixf(0.75f, 0.05f, in), .turn = side * random_range(random, -0.3f, 0.2f),
			.length = mixf(0.150f, 0.120f, in), .spread = mixf(0.75f, 0.5f, in), .slender = 0.9f, .under = mixf(0.80f, 0.25f, in) * random_range(random, 0.6f, 1.1f), .shade = random_range(random, 0.95f, 1.08f), .fine = 1.0f,
			.seed = random_float(random) };

		draw_mugwort_leaf(canvas, random, &leaf);
	}
}

// --- Fancy ferns -----------------------------------------------------------------------

#define FROND_WAY 14
#define FROND_PINNAE 14

// A fern's frond twice cut, traced off a photograph 887 wide: its stem's
// way from its foot up, its pinnae each side (where from, to), how far
// they bow off a straight line (of their length, up the frond), its colors
typedef struct
{
	float way[FROND_WAY][2];
	float pinnae[2][FROND_PINNAE][4];
	int pinna_count;
	float bow[2];
	float dark[3];
	float light[3];
	float vein[3];
	float stem[3];
	float stem_dark[3];
	float stem_half;               // at its foot
	int pinnules;                  // pairs along the longest pinna
	float gap;                     // between one pinnule and the next (of their width)
} frond_t;

static const frond_t FROND_BROAD = {
	.way = { { 510, 1735 }, { 478, 1605 }, { 455, 1490 }, { 432, 1395 }, { 421, 1250 }, { 424, 1090 }, { 440, 930 }, { 462, 770 }, { 492, 620 }, { 530, 460 }, { 580, 335 }, { 640, 215 }, { 710, 120 },
		{ 783, 40 } },
	.pinnae = { { { 425, 1390, 42, 1085 }, { 418, 1200, 36, 927 }, { 422, 1023, 78, 762 }, { 440, 873, 150, 616 }, { 462, 752, 221, 500 }, { 487, 628, 280, 430 }, { 510, 527, 371, 324 }, { 538, 430, 433, 250 },
			{ 571, 352, 495, 200 }, { 597, 293, 538, 168 }, { 620, 248, 590, 139 }, { 640, 212, 625, 122 }, { 662, 180, 645, 110 }, { 682, 153, 668, 97 } },
		{ { 455, 1485, 853, 1218 }, { 428, 1280, 846, 1056 }, { 426, 1093, 848, 900 }, { 441, 935, 850, 783 }, { 461, 787, 807, 675 }, { 483, 662, 783, 556 }, { 510, 552, 764, 463 }, { 532, 464, 744, 397 },
			{ 566, 370, 742, 344 }, { 593, 308, 741, 286 }, { 612, 268, 732, 245 }, { 632, 230, 723, 206 }, { 652, 197, 718, 182 }, { 672, 168, 721, 156 } } },
	.pinna_count = 14, .bow = { -0.075f, -0.045f }, .dark = { 0.215f, 0.340f, 0.085f }, .light = { 0.350f, 0.495f, 0.150f }, .vein = { 0.190f, 0.290f, 0.060f }, .stem = { 0.540f, 0.590f, 0.230f },
	.stem_dark = { 0.270f, 0.305f, 0.085f }, .stem_half = 9.0f, .pinnules = 15, .gap = 0.06f,
};

static const frond_t FROND_SLENDER = {
	.way = { { 428, 1741 }, { 398, 1610 }, { 402, 1500 }, { 430, 1335 }, { 470, 1180 }, { 507, 1020 }, { 530, 870 }, { 537, 720 }, { 520, 580 }, { 490, 430 }, { 445, 310 }, { 380, 210 }, { 310, 130 }, { 232, 33 } },
	.pinnae = { { { 400, 1532, 134, 1437 }, { 415, 1412, 62, 1276 }, { 441, 1272, 83, 1122 }, { 479, 1140, 156, 944 }, { 509, 1010, 206, 819 }, { 527, 893, 230, 741 }, { 535, 777, 276, 651 }, { 531, 668, 318, 559 },
			{ 519, 573, 326, 492 }, { 502, 488, 366, 407 }, { 485, 415, 360, 366 }, { 466, 363, 363, 340 }, { 448, 318, 353, 303 }, { 428, 283, 340, 270 } },
		{ { 402, 1497, 754, 1455 }, { 427, 1355, 785, 1227 }, { 462, 1210, 808, 1048 }, { 495, 1073, 786, 862 }, { 519, 948, 746, 758 }, { 532, 835, 730, 656 }, { 537, 720, 672, 558 }, { 526, 622, 636, 438 },
			{ 509, 525, 586, 376 }, { 494, 455, 550, 320 }, { 478, 393, 515, 276 }, { 459, 345, 478, 240 }, { 441, 310, 461, 218 }, { 423, 275, 432, 195 } } },
	.pinna_count = 14, .bow = { 0.115f, -0.090f }, .dark = { 0.225f, 0.315f, 0.070f }, .light = { 0.355f, 0.440f, 0.125f }, .vein = { 0.215f, 0.225f, 0.045f }, .stem = { 0.560f, 0.530f, 0.160f },
	.stem_dark = { 0.270f, 0.245f, 0.045f }, .stem_half = 9.0f, .pinnules = 15, .gap = 0.12f,
};

// One pinnule: a small toothed blade from (x, y) at heading, bending by turn;
// lobed: how deep its rim is cut; seat: how broad it sits on its pinna's
// middle (0: on a point, 1: as broad as it is)
typedef struct
{
	float x;
	float y;
	float heading;
	float turn;
	float length;
	float half;
	float lobed;
	float seat;
	float shade;
	float light;
	float seed;
} frond_pinnule_t;

#define FROND_PINNULE_STEPS 8

static void draw_frond_pinnule(canvas_t *canvas, const frond_t *frond, const frond_pinnule_t *pinnule)
{
	const float s = canvas->scale;
	const float reach = pinnule->half * 1.25f + 0.006f;
	const float teeth = clampf(roundf(pinnule->length / 0.0135f), 3.0f, 9.0f);
	float way[FROND_PINNULE_STEPS + 1][2];
	float low[2] = { pinnule->x, pinnule->y };
	float high[2] = { pinnule->x, pinnule->y };

	way[0][0] = pinnule->x;
	way[0][1] = pinnule->y;
	for (int i = 1; i <= FROND_PINNULE_STEPS; i++)
	{
		float t = ((float)i - 0.5f) / (float)FROND_PINNULE_STEPS;
		float heading = pinnule->heading + pinnule->turn * t;

		way[i][0] = way[i - 1][0] + sinf(heading) * pinnule->length / (float)FROND_PINNULE_STEPS;
		way[i][1] = way[i - 1][1] - cosf(heading) * pinnule->length / (float)FROND_PINNULE_STEPS;
		for (int k = 0; k < 2; k++)
		{
			low[k] = fminf(low[k], way[i][k]);
			high[k] = fmaxf(high[k], way[i][k]);
		}
	}
	for (int y = (int)fmaxf((low[1] - reach) * s, 0.0f); y <= (int)fminf((high[1] + reach) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low[0] - reach) * s, 0.0f); x <= (int)fminf((high[0] + reach) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float t = 0.0f;
			float away = from_polyline((const float (*)[2])way, FROND_PINNULE_STEPS + 1, px, py, &t);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			int piece = (int)fminf(t * (float)FROND_PINNULE_STEPS, (float)FROND_PINNULE_STEPS - 1.0f);
			float side;
			float half;
			float tooth;
			float in_tooth;
			float coverage;
			float color[3];

			if (away > reach)
			{
				continue;
			}
			side = (way[piece + 1][0] - way[piece][0]) * (py - way[piece][1]) - (way[piece + 1][1] - way[piece][1]) * (px - way[piece][0]) < 0.0f ? -1.0f : 1.0f;
			half = t < 0.36f ? mixf(mixf(0.20f, 0.90f, pinnule->seat), 1.0f, powf(smooth_step(0.0f, 0.36f, t), 0.75f)) : powf(fmaxf(1.0f - powf((t - 0.36f) / 0.64f, 2.3f), 0.0f), 0.72f);
			// (its teeth: long backs, short fronts, pointing on to its tip;
			// deep ones low on the biggest: small lobes)
			tooth = t * teeth - 0.75f * away / fmaxf(pinnule->half, 1e-5f) + (side > 0.0f ? 0.35f : 0.0f) + pinnule->seed;
			in_tooth = tooth - floorf(tooth);
			half *= 1.0f - (0.130f + 0.30f * pinnule->lobed * smooth_step(0.75f, 0.15f, t)) * smooth_step(0.0f, 0.16f, t) * (in_tooth > 0.90f ? (in_tooth - 0.90f) / 0.10f : powf(1.0f - in_tooth / 0.90f, 1.35f));
			half *= pinnule->half;
			coverage = clampf((half - away) * s + 0.5f, 0.0f, 1.0f);
			if (t > 0.05f)
			{
				darken_under(pixel, fmaxf(away - half, 0.0f), 0.0055f, 0.42f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float out = clampf(away / fmaxf(half, 1e-5f), 0.0f, 1.0f);
				float rib_half = 0.0010f * (1.0f - 0.6f * t);
				float rib = 1.0f - smooth_step(rib_half, rib_half + 0.0010f, away);
				float rib_lit = smooth_step(rib_half, rib_half + 0.0010f, away) * (1.0f - smooth_step(rib_half + 0.0012f, rib_half + 0.0034f, away)) * (side > 0.0f ? 1.0f : 0.25f);
				// (a vein out into each tooth, the blade puffed between)
				float veins = 0.5f + 0.5f * cosf((tooth - 0.05f) * 2.0f * PI_F);
				float mottle = fractal_noise(px * 60.0f + pinnule->seed * 30.0f, py * 60.0f, 3) - 0.5f;
				// (fine wrinkles, along the veins)
				float lie = pinnule->heading + side * 0.75f;
				float wrinkle = fractal_noise((px * sinf(lie) - py * cosf(lie)) * 120.0f, (px * cosf(lie) + py * sinf(lie)) * 420.0f + pinnule->seed * 40.0f, 2) - 0.5f;
				float grain = value_noise(px * 480.0f, py * 480.0f) - 0.5f;
				float rim = smooth_step(half - 0.0024f, half, away);
				float tone = clampf(pinnule->light + 1.2f * mottle + 1.10f * wrinkle + 0.18f * (0.5f - veins) * smooth_step(0.1f, 0.5f, out), 0.0f, 1.0f);

				for (int k = 0; k < 3; k++)
				{
					float value = mixf(frond->dark[k], frond->light[k], tone);

					value *= (1.0f + 0.20f * grain) * mixf(0.88f, 1.0f, smooth_step(0.0f, 0.35f, out)) * mixf(0.86f, 1.0f, smooth_step(0.0f, 0.22f, t));
					value *= 1.0f - 0.22f * rim;
					value = mixf(value, frond->light[k] * 1.12f, 0.42f * rib_lit);
					value = mixf(value, frond->vein[k], 0.80f * rib * smooth_step(0.012f, 0.05f, pinnule->length));
					color[k] = clampf(value * pinnule->shade, 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// A stalk along points: ribbed, lit on the one side
static void draw_frond_stem(canvas_t *canvas, const frond_t *frond, const float (*way)[2], int count, float foot, float tip, float seed)
{
	const float s = canvas->scale;
	float low[2] = { 1e9f, 1e9f };
	float high[2] = { -1e9f, -1e9f };

	for (int i = 0; i < count; i++)
	{
		for (int k = 0; k < 2; k++)
		{
			low[k] = fminf(low[k], way[i][k]);
			high[k] = fmaxf(high[k], way[i][k]);
		}
	}
	for (int y = (int)fmaxf((low[1] - 0.02f) * s, 0.0f); y <= (int)fminf((high[1] + 0.02f) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low[0] - 0.02f) * s, 0.0f); x <= (int)fminf((high[0] + 0.02f) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float along = 0.0f;
			float away = from_polyline(way, count, px, py, &along);
			float half = mixf(foot, tip, powf(along, 0.85f));
			float coverage = clampf((half - away) * s + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			int piece = (int)fminf(along * (float)(count - 1), (float)count - 2.0f);
			float out;
			float ribs;
			float color[3];

			if (away > half + 0.006f)
			{
				continue;
			}
			darken_under(pixel, fmaxf(away - half, 0.0f), 0.0045f, 0.40f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			out = clampf(away / half, 0.0f, 1.0f) * ((way[piece + 1][0] - way[piece][0]) * (py - way[piece][1]) - (way[piece + 1][1] - way[piece][1]) * (px - way[piece][0]) < 0.0f ? -1.0f : 1.0f);
			ribs = value_noise(out * 2.6f + 7.0f + seed * 30.0f, along * 14.0f) - 0.5f;
			for (int k = 0; k < 3; k++)
			{
				float value = mixf(frond->stem_dark[k], frond->stem[k], clampf(0.60f - 0.42f * out * out + 0.30f * out + 0.9f * ribs, 0.0f, 1.0f));

				color[k] = clampf(value * (1.0f + 0.16f * (value_noise(px * 400.0f, py * 160.0f) - 0.5f)), 0.0f, 1.0f);
			}
			lay_over(pixel, color, coverage);
		}
	}
}

// A pinna: its middle from (ax, ay) to (bx, by) through (cx, cy), toothed
// pinnules each side of it, close, shorter and shorter, run together into
// its pointed tip; up: which side of it looks up the frond; slim: its
// pinnules' length, of what it would be
static void draw_frond_pinna(canvas_t *canvas, random_t *random, const frond_t *frond, float ax, float ay, float cx, float cy, float bx, float by, float up, float slim)
{
	const float length = hypotf(bx - ax, by - ay);
	const float shade = random_range(random, 0.95f, 1.05f);
	const float light = random_range(random, 0.60f, 0.76f);
	const int pairs = (int)clampf(roundf((float)frond->pinnules * powf(length / 0.52f, 0.42f)), 5.0f, 18.0f);
	const float ease = 1.38f;
	// (a small one: its pinnules run together into teeth)
	const float run = smooth_step(0.26f, 0.09f, length);
	frond_t green = *frond;
	float way[13][2];
	float heading;

	for (int k = 0; k < 3; k++)
	{
		green.stem[k] = mixf(frond->stem[k], frond->light[k], 0.50f) * 1.15f;
		green.stem_dark[k] = mixf(frond->stem_dark[k], frond->dark[k], 0.65f);
	}
	// (its tip run together into one toothed point; a small one: all of it)
	for (int i = 0; i < 2; i++)
	{
		float from = i == 0 ? mixf(0.34f, 0.02f, run) : 0.84f;
		float x;
		float y;
		float end_x;
		float end_y;
		frond_pinnule_t tip = { .seat = i == 0 ? 0.6f : 1.0f, .shade = shade, .light = light, .lobed = 0.0f, .seed = random_float(random) };

		quadratic_at(ax, ay, cx, cy, bx, by, from, &tip.x, &tip.y, &heading);
		quadratic_at(ax, ay, cx, cy, bx, by, 1.0f, &end_x, &end_y, &heading);
		quadratic_at(ax, ay, cx, cy, bx, by, 0.5f * (from + 1.0f), &x, &y, &heading);
		// (an arc through its middle)
		tip.length = hypotf(end_x - tip.x, end_y - tip.y);
		tip.turn = 2.0f * (atan2f(end_x - x, y - end_y) - atan2f(x - tip.x, tip.y - y));
		tip.turn = clampf(tip.turn, -1.2f, 1.2f);
		tip.heading = atan2f(end_x - tip.x, tip.y - end_y) - 0.5f * tip.turn;
		tip.half = length * (i == 0 ? mixf(0.040f, 0.085f, run) : 0.018f);
		draw_frond_pinnule(canvas, frond, &tip);
	}
	// (from its tip in, each over the next one's foot)
	for (int i = pairs - 1; i >= 0; i--)
	{
		for (int n = 0; n < 2; n++)
		{
			float side = n == 0 ? -up : up;
			float slip = n == 0 ? 0.38f : 0.0f;
			float at = 1.0f - powf(1.0f - ((float)i + 0.30f + slip) / ((float)pairs + 0.45f), ease);
			float next = 1.0f - powf(1.0f - ((float)i + 1.30f + slip) / ((float)pairs + 1.0f), ease);
			float room = (next - at) * length;
			// (the lowest pair a little shorter below; the tip's tiny)
			float size = length * (n == 1 ? 0.272f : 0.255f) * mixf(1.0f, 0.86f, run) * slim * mixf(1.0f, 0.86f, smooth_step(0.15f, 0.5f, length)) * powf(1.0f - at, 0.72f) * (0.90f + 0.10f * smooth_step(0.0f, 0.10f, at)) * random_range(random, 0.95f, 1.05f);
			float lean = mixf(n == 1 ? 1.20f : 1.12f, 0.62f, powf(at, 1.4f)) + random_range(random, -0.05f, 0.05f);
			frond_pinnule_t pinnule = { .length = size, .turn = -side * random_range(random, 0.18f, 0.36f), .lobed = smooth_step(0.10f, 0.17f, size) * smooth_step(0.40f, 0.0f, at),
				.seat = fmaxf(run, mixf(0.10f, 1.0f, smooth_step(0.04f, 0.40f, at))), .shade = shade * random_range(random, 0.94f, 1.06f), .light = light - 0.20f + 0.50f * at + (n == 1 ? 0.05f : -0.05f), .seed = random_float(random) };

			quadratic_at(ax, ay, cx, cy, bx, by, at, &pinnule.x, &pinnule.y, &heading);
			pinnule.half = fminf(room * sinf(lean) * (0.61f - 0.5f * frond->gap + 0.27f * fmaxf(run, smooth_step(0.35f, 0.85f, at))) * mixf(1.10f, 1.0f, at), size * mixf(0.42f, 0.50f, fmaxf(run, at)));
			pinnule.heading = heading + side * lean;
			draw_frond_pinnule(canvas, frond, &pinnule);
		}
	}
	for (int i = 0; i < 13; i++)
	{
		quadratic_at(ax, ay, cx, cy, bx, by, 0.94f * (float)i / 12.0f, &way[i][0], &way[i][1], &heading);
	}
	draw_frond_stem(canvas, &green, (const float (*)[2])way, 13, 0.0016f + 0.0050f * length, 0.0007f, random_float(random));
}

static void draw_frond(canvas_t *canvas, random_t *random, const frond_t *frond)
{
	enum { FINE = (FROND_WAY - 1) * 5 + 1 };
	float way[FINE][2];

	// (its stem, smooth through the traced points)
	for (int i = 0; i < FINE; i++)
	{
		int at = i / 5 < FROND_WAY - 1 ? i / 5 : FROND_WAY - 2;
		float t = (float)(i - at * 5) / 5.0f;

		for (int k = 0; k < 2; k++)
		{
			float b = frond->way[at][k];
			float c = frond->way[at + 1][k];
			float a = at > 0 ? frond->way[at - 1][k] : 2.0f * b - c;
			float d = at + 2 < FROND_WAY ? frond->way[at + 2][k] : 2.0f * c - b;

			way[i][k] = 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t + (3.0f * b - a - 3.0f * c + d) * t * t * t) / 887.0f;
		}
	}
	// Its tip past the last pinnae: one more, straight on
	{
		const float *left = frond->pinnae[0][frond->pinna_count - 1];
		const float *right = frond->pinnae[1][frond->pinna_count - 1];
		float from = 0.0f;
		int at;
		int middle;

		(void)from_polyline((const float (*)[2])way, FINE, 0.5f * (left[0] + right[0]) / 887.0f, 0.5f * (left[1] + right[1]) / 887.0f, &from);
		at = (int)(from * (float)(FINE - 1)) + 1;
		middle = (at + FINE - 1) / 2;
		draw_frond_pinna(canvas, random, frond, way[at][0], way[at][1], 2.0f * way[middle][0] - 0.5f * (way[at][0] + way[FINE - 1][0]), 2.0f * way[middle][1] - 0.5f * (way[at][1] + way[FINE - 1][1]),
			way[FINE - 1][0], way[FINE - 1][1], 1.0f, 0.72f);
	}
	for (int i = frond->pinna_count - 1; i >= 0; i--)
	{
		for (int n = 0; n < 2; n++)
		{
			const float *pinna = frond->pinnae[n][i];
			float ax = pinna[0] / 887.0f;
			float ay = pinna[1] / 887.0f;
			float grown = random_range(random, 0.965f, 1.02f);
			float bx = ax + (pinna[2] / 887.0f - ax) * grown;
			float by = ay + (pinna[3] / 887.0f - ay) * grown;
			float along_x = bx - ax;
			float along_y = by - ay;
			float bow = 2.0f * (frond->bow[n] + random_range(random, -0.018f, 0.018f));
			// (up: to the left of a pinna going right)
			float up_x = n == 1 ? along_y : -along_y;
			float up_y = n == 1 ? -along_x : along_x;

			draw_frond_pinna(canvas, random, frond, ax, ay, 0.5f * (ax + bx) + up_x * bow, 0.5f * (ay + by) + up_y * bow, bx, by, n == 1 ? -1.0f : 1.0f, 1.0f);
		}
	}
	draw_frond_stem(canvas, frond, (const float (*)[2])way, FINE, frond->stem_half / 887.0f, 0.0008f, random_float(random));
}

// --- Tall grasses ----------------------------------------------------------------------

#define TALL_WAY 17
#define TALL_LEAVES 5
#define TALL_BRANCHES 20

// A grass's stem with its leaves and its panicle, traced off a photograph
// 1024 wide: points from the foot up, how many of them
typedef struct
{
	float way[TALL_WAY][2];
	int count;
	float half;                    // its widest
	float dry;                     // 0: green, 1: straw; its tip dries first
} tall_leaf_t;

// A branch of its panicle: from, by way of, to; spikelets from this far
// along it on; how many (0: as many as fit close together)
typedef struct
{
	float line[6];
	float from;
	int spikelets;
} tall_branch_t;

typedef struct
{
	float stem[TALL_WAY][2];
	int stem_count;
	float stem_half[2];            // at its foot, at its top
	float stem_dry;                // this far up it straw colored
	tall_leaf_t leaves[TALL_LEAVES];
	int leaf_count;
	tall_branch_t branches[TALL_BRANCHES];
	int branch_count;
	float nodes[4];                // where up the stem its knots are (0: none; found, not traced)
	float scale_long;              // a spikelet's scale
	float scale_half;
	int scales;                    // to a spikelet
	float hairs;                   // 0: smooth, 1: silky all round
	float green[3];                // the leaves
	float deep[3];
	float stem_green[3];
	float glume[3];                // the scales: their middle, rim, tip
	float glume_rim[3];
	float glume_tip[3];
} tall_grass_t;

static const tall_grass_t GRASS_FESCUE = {
	.stem = { { 542, 1513 }, { 530, 1420 }, { 515, 1320 }, { 503, 1230 }, { 495, 1100 }, { 488, 960 }, { 484, 880 }, { 486, 800 }, { 493, 690 }, { 508, 560 }, { 530, 435 }, { 560, 322 }, { 600, 243 },
		{ 650, 165 }, { 712, 95 }, { 780, 40 } },
	.stem_count = 16, .stem_half = { 5.9f, 1.0f }, .stem_dry = 0.045f,
	.leaves = { { .way = { { 485, 884 }, { 463, 772 }, { 432, 660 }, { 385, 556 }, { 320, 476 }, { 240, 432 } }, .count = 6, .half = 9.5f, .dry = 0.05f },
		{ .way = { { 514, 1310 }, { 506, 1180 }, { 502, 1060 }, { 501, 940 }, { 513, 820 }, { 548, 705 } }, .count = 6, .half = 7.0f, .dry = 0.05f },
		{ .way = { { 517, 1332 }, { 495, 1235 }, { 463, 1152 }, { 417, 1085 } }, .count = 4, .half = 8.5f, .dry = 0.12f } },
	.leaf_count = 3,
	.branches = { { { 530, 432, 585, 335, 735, 298 }, 0.24f, 7 }, { { 562, 382, 584, 377, 612, 369 }, 0.1f, 2 }, { { 562, 330, 590, 283, 666, 247 }, 0.25f, 4 }, { { 602, 247, 640, 203, 722, 194 }, 0.12f, 6 },
		{ { 645, 175, 675, 158, 710, 143 }, 0.2f, 2 }, { { 668, 146, 680, 135, 697, 125 }, 0.2f, 1 }, { { 690, 121, 715, 105, 744, 96 }, 0.1f, 3 }, { { 559, 322, 566, 280, 562, 235 }, 0.15f, 3 },
		{ { 566, 305, 592, 215, 598, 148 }, 0.25f, 4 }, { { 630, 195, 636, 150, 633, 128 }, 0.2f, 2 }, { { 640, 178, 655, 120, 670, 87 }, 0.25f, 3 }, { { 684, 125, 690, 90, 697, 72 }, 0.2f, 1 },
		{ { 605, 236, 612, 205, 615, 188 }, 0.3f, 1 }, { { 625, 205, 640, 190, 650, 178 }, 0.2f, 1 }, { { 700, 107, 740, 70, 788, 34 }, 0.0f, 7 } },
	.branch_count = 15, .scale_long = 23.0f, .scale_half = 4.1f, .scales = 6, .hairs = 0.0f,
	.green = { 0.400f, 0.530f, 0.185f }, .deep = { 0.270f, 0.400f, 0.070f }, .stem_green = { 0.620f, 0.665f, 0.230f }, .glume = { 0.470f, 0.490f, 0.110f }, .glume_rim = { 0.850f, 0.790f, 0.500f },
	.glume_tip = { 0.740f, 0.560f, 0.510f },
};

static const tall_grass_t GRASS_REED = {
	.stem = { { 489, 1515 }, { 478, 1440 }, { 466, 1360 }, { 458, 1300 }, { 450, 1200 }, { 446, 1090 }, { 445, 980 }, { 449, 880 }, { 458, 780 }, { 472, 660 }, { 486, 580 }, { 506, 490 }, { 530, 395 },
		{ 565, 290 }, { 610, 190 }, { 655, 108 }, { 725, 38 } },
	.stem_count = 17, .stem_half = { 5.0f, 0.9f }, .stem_dry = 0.035f,
	.leaves = { { .way = { { 460, 789 }, { 478, 716 }, { 505, 650 }, { 537, 585 } }, .count = 4, .half = 8.0f, .dry = 0.35f },
		{ .way = { { 449, 1094 }, { 462, 1000 }, { 490, 900 }, { 540, 832 }, { 602, 807 }, { 680, 815 }, { 770, 858 } }, .count = 7, .half = 10.5f, .dry = 0.18f },
		{ .way = { { 459, 1314 }, { 446, 1232 }, { 433, 1160 }, { 402, 1102 }, { 360, 1062 } }, .count = 5, .half = 8.0f, .dry = 0.35f },
		{ .way = { { 483, 1460 }, { 474, 1375 }, { 480, 1312 }, { 502, 1260 } }, .count = 4, .half = 5.0f, .dry = 1.3f }, { .way = { { 488, 1505 }, { 473, 1455 }, { 464, 1412 } }, .count = 3, .half = 5.0f, .dry = 1.4f } },
	.leaf_count = 5,
	.branches = { { { 508, 490, 540, 448, 645, 425 }, 0.42f, 0 }, { { 510, 487, 540, 430, 604, 378 }, 0.45f, 0 }, { { 538, 387, 560, 358, 586, 345 }, 0.12f, 0 }, { { 545, 372, 590, 322, 684, 285 }, 0.36f, 0 },
		{ { 598, 322, 622, 321, 650, 316 }, 0.10f, 0 }, { { 562, 354, 577, 326, 592, 300 }, 0.45f, 0 }, { { 566, 290, 600, 258, 710, 216 }, 0.06f, 0 }, { { 612, 208, 640, 185, 677, 170 }, 0.12f, 0 },
		{ { 605, 218, 625, 170, 694, 128 }, 0.15f, 0 }, { { 642, 134, 668, 115, 702, 102 }, 0.25f, 0 }, { { 510, 468, 508, 445, 506, 425 }, 0.0f, 0 }, { { 508, 430, 494, 385, 481, 330 }, 0.06f, 0 },
		{ { 523, 402, 522, 360, 516, 302 }, 0.42f, 0 }, { { 537, 352, 545, 280, 562, 215 }, 0.0f, 0 }, { { 542, 300, 524, 250, 525, 195 }, 0.05f, 0 }, { { 577, 240, 564, 190, 573, 133 }, 0.15f, 0 },
		{ { 588, 230, 608, 180, 613, 110 }, 0.0f, 0 }, { { 632, 135, 633, 100, 655, 55 }, 0.08f, 0 }, { { 652, 110, 690, 62, 737, 30 }, 0.0f, 0 }, { { 527, 390, 540, 350, 548, 312 }, 0.0f, 0 } },
	.branch_count = 20, .scale_long = 15.0f, .scale_half = 2.1f, .scales = 1, .hairs = 1.0f,
	.green = { 0.440f, 0.500f, 0.170f }, .deep = { 0.300f, 0.360f, 0.050f }, .stem_green = { 0.640f, 0.620f, 0.220f }, .glume = { 0.480f, 0.425f, 0.140f }, .glume_rim = { 0.800f, 0.720f, 0.460f },
	.glume_tip = { 0.740f, 0.620f, 0.450f },
};

#define TALL_FINE 72

// Traced points made smooth, evenly many of them, on the canvas
static void tall_smooth(const float (*points)[2], int count, float (*way)[2])
{
	for (int i = 0; i < TALL_FINE; i++)
	{
		float place = (float)i / (float)(TALL_FINE - 1) * (float)(count - 1);
		int at = (int)fminf(place, (float)count - 2.0f);
		float t = place - (float)at;

		for (int k = 0; k < 2; k++)
		{
			float b = points[at][k];
			float c = points[at + 1][k];
			float a = at > 0 ? points[at - 1][k] : 2.0f * b - c;
			float d = at + 2 < count ? points[at + 2][k] : 2.0f * c - b;

			way[i][k] = 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t + (3.0f * b - a - 3.0f * c + d) * t * t * t) / 1024.0f;
		}
	}
}

// A strip along way: a leaf (leaf not NULL: ribbed along, a pale midrib, to
// a long point) or the stem itself (round, thinning from foot to tip)
static void draw_tall_strip(canvas_t *canvas, const tall_grass_t *grass, const float (*way)[2], const tall_leaf_t *leaf, float foot, float tip, float seed)
{
	static const float straw[3] = { 0.700f, 0.560f, 0.350f };
	static const float straw_dark[3] = { 0.500f, 0.350f, 0.200f };
	const float s = canvas->scale;
	const float widest = leaf != NULL ? leaf->half / 1024.0f : foot;
	float low[2] = { 1e9f, 1e9f };
	float high[2] = { -1e9f, -1e9f };

	for (int i = 0; i < TALL_FINE; i++)
	{
		for (int k = 0; k < 2; k++)
		{
			low[k] = fminf(low[k], way[i][k]);
			high[k] = fmaxf(high[k], way[i][k]);
		}
	}
	for (int y = (int)fmaxf((low[1] - 0.02f) * s, 0.0f); y <= (int)fminf((high[1] + 0.02f) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((low[0] - 0.02f) * s, 0.0f); x <= (int)fminf((high[0] + 0.02f) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float along = 0.0f;
			float away = from_polyline(way, TALL_FINE, px, py, &along);
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			int piece = (int)fminf(along * (float)(TALL_FINE - 1), (float)TALL_FINE - 2.0f);
			float side;
			float half;
			float out;
			float coverage;
			float dry;
			float color[3];

			if (away > widest + 0.006f)
			{
				continue;
			}
			side = (way[piece + 1][0] - way[piece][0]) * (py - way[piece][1]) - (way[piece + 1][1] - way[piece][1]) * (px - way[piece][0]) < 0.0f ? -1.0f : 1.0f;
			if (leaf != NULL)
			{
				half = widest * mixf(0.14f, 1.0f, powf(smooth_step(0.0f, 0.36f, along), 0.7f)) * powf(fmaxf(1.0f - powf(along, 1.7f), 0.0f), 0.95f) + 0.0004f * (1.0f - along);
			}
			else
			{
				half = mixf(foot, tip, powf(along, 1.25f));
				for (int i = 0; i < 4 && grass->nodes[i] > 0.0f; i++)
				{
					half *= 1.0f + 0.28f * clampf(1.0f - fabsf(along - grass->nodes[i]) / 0.006f, 0.0f, 1.0f);
				}
			}
			coverage = clampf((half - away) * s + 0.5f, 0.0f, 1.0f);
			darken_under(pixel, fmaxf(away - half, 0.0f), 0.0035f, 0.35f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			out = clampf(away / half, 0.0f, 1.0f) * side;
			dry = leaf != NULL ? smooth_step(1.0f - leaf->dry, 1.0f - leaf->dry + 0.25f, along + 0.15f * (value_noise(along * 9.0f + seed * 40.0f, out * 2.0f) - 0.5f))
				: 0.70f * (1.0f - smooth_step(grass->stem_dry * 0.1f, grass->stem_dry * 2.2f, along + 0.02f * out));
			{
				float ribs = value_noise(out * (leaf != NULL ? 6.5f : 2.5f) + seed * 60.0f, along * 9.0f) - 0.5f;
				float grain = value_noise(px * 420.0f, py * 130.0f) - 0.5f;
				float round = sqrtf(fmaxf(1.0f - out * out, 0.0f));

				for (int k = 0; k < 3; k++)
				{
					float value;

					if (leaf != NULL)
					{
						float rib = 1.0f - smooth_step(0.06f, 0.20f, fabsf(out));

						// (folded a little along its middle: one half in the light)
						value = mixf(grass->deep[k], grass->green[k], clampf(0.55f + 0.38f * side * smooth_step(0.0f, 0.2f, fabsf(out)) + 0.9f * ribs, 0.0f, 1.0f));
						value = mixf(value, grass->stem_green[k] * 1.12f, 0.60f * rib * (1.0f - 0.6f * along) + 0.28f * smooth_step(0.86f, 1.0f, fabsf(out)));
						value = mixf(value, mixf(straw_dark[k], straw[k], clampf(0.6f + 1.4f * ribs, 0.0f, 1.0f)), dry);
					}
					else
					{
						value = mixf(grass->deep[k], grass->stem_green[k], clampf(0.18f + 0.80f * round + 0.28f * out + 0.6f * ribs, 0.0f, 1.0f));
						for (int i = 0; i < 4 && grass->nodes[i] > 0.0f; i++)
						{
							value = mixf(value, straw[k], 0.75f * clampf(1.0f - fabsf(along - grass->nodes[i]) / 0.005f, 0.0f, 1.0f));
						}
						value = mixf(value, mixf(straw_dark[k], straw[k], clampf(0.30f + 0.6f * round + ribs, 0.0f, 1.0f)), dry);
					}
					color[k] = clampf(value * (1.0f + 0.14f * grain), 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// One scale of a spikelet: a narrow boat, green along its keel, pale and
// thin at its rim, its point another color; silky: hairs off it, past it
static void draw_tall_scale(canvas_t *canvas, random_t *random, const tall_grass_t *grass, float x0, float y0, float angle, float length, float half_most, float shade)
{
	const float s = canvas->scale;
	const float sin_way = sinf(angle);
	const float cos_way = cosf(angle);
	const float seed = random_float(random);

	for (int i = 0; i < (int)(7.0f * grass->hairs); i++)
	{
		float t = random_range(random, 0.15f, 0.9f);
		float way = angle + random_range(random, -0.30f, 0.30f);
		float size = length * random_range(random, 0.45f, 0.95f);
		float x = x0 + sin_way * length * t;
		float y = y0 - cos_way * length * t;
		paint_t hair = { .dark = { 0.70f, 0.60f, 0.40f }, .light = { 0.87f, 0.80f, 0.60f }, .tip_from = 1.0f, .brightness = random_range(random, 0.85f, 1.1f) };

		draw_segment(canvas, x, y, 0.00055f, x + sinf(way) * size, y - cosf(way) * size, 0.00012f, 0.0f, 1.0f, &hair);
	}
	for (int y = (int)fmaxf((y0 - length * 1.1f) * s, 0.0f); y <= (int)fminf((y0 + length * 1.1f) * s, (float)(canvas->height - 1)); y++)
	{
		for (int x = (int)fmaxf((x0 - length * 1.1f) * s, 0.0f); x <= (int)fminf((x0 + length * 1.1f) * s, (float)(canvas->width - 1)); x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float t = (px * sin_way - py * cos_way) / length;
			float v = (px * cos_way + py * sin_way) / half_most;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float half;
			float coverage;
			float color[3];

			if (t <= 0.0f || t >= 1.0f || fabsf(v) > 1.8f)
			{
				continue;
			}
			half = t < 0.35f ? mixf(0.45f, 1.0f, smooth_step(0.0f, 0.35f, t)) : powf(1.0f - (t - 0.35f) / 0.65f, 0.85f);
			coverage = clampf((half - fabsf(v)) * half_most * s + 0.5f, 0.0f, 1.0f);
			darken_under(pixel, fmaxf(fabsf(v) - half, 0.0f) * half_most, 0.0022f, 0.45f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float out = clampf(fabsf(v) / fmaxf(half, 1e-4f), 0.0f, 1.0f);
				float streak = value_noise(v * 3.0f + seed * 50.0f, t * 3.0f) - 0.5f;

				for (int k = 0; k < 3; k++)
				{
					float value = grass->glume[k] * (0.86f + 0.35f * streak + 0.22f * (1.0f - out));

					value = mixf(value, grass->glume_rim[k], 0.85f * smooth_step(0.40f, 0.95f, out) * smooth_step(0.05f, 0.4f, t));
					value = mixf(value, grass->glume_tip[k], 0.85f * smooth_step(0.48f, 0.85f, t + 0.25f * streak));
					color[k] = clampf(value * shade * (v < 0.0f ? 1.08f : 0.86f), 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

// A spikelet at (x, y): its scales by turns each side, one out of another
static void draw_tall_spikelet(canvas_t *canvas, random_t *random, const tall_grass_t *grass, float x, float y, float angle, float size)
{
	const float length = grass->scale_long / 1024.0f * size;
	const float half = grass->scale_half / 1024.0f * size;

	// (its tip's first, the lower ones over their feet)
	for (int i = grass->scales - 1; i >= 0; i--)
	{
		float side = i % 2 == 0 ? 1.0f : -1.0f;
		float up = (float)i * length * 0.27f;
		float lean = side * (i == grass->scales - 1 ? 0.04f : random_range(random, 0.06f, 0.16f));

		draw_tall_scale(canvas, random, grass, x + sinf(angle) * up + cosf(angle) * side * half * 0.45f, y - cosf(angle) * up + sinf(angle) * side * half * 0.45f, angle + lean,
			length * random_range(random, 0.9f, 1.08f) * mixf(1.0f, 0.82f, (float)i / (float)fmaxf((float)grass->scales, 1.0f)), half * random_range(random, 0.9f, 1.1f), random_range(random, 0.80f, 1.14f));
	}
}

static void draw_tall_branch(canvas_t *canvas, random_t *random, const tall_grass_t *grass, const tall_branch_t *branch)
{
	float line[6];
	float length;
	int count = branch->spikelets;
	bool close = count == 0;
	paint_t stalk = { .dark = { grass->deep[0], grass->deep[1], grass->deep[2] }, .light = { grass->stem_green[0], grass->stem_green[1], grass->stem_green[2] }, .tip_from = 1.0f };

	for (int i = 0; i < 6; i++)
	{
		line[i] = (branch->line[i] + (i > 1 ? random_range(random, -4.0f, 4.0f) : 0.0f)) / 1024.0f;
	}
	length = hypotf(line[4] - line[0], line[5] - line[1]);
	draw_curve(canvas, line[0], line[1], line[2], line[3], mixf(line[2], line[4], 0.85f), mixf(line[3], line[5], 0.85f), 0.0015f, 0.0007f, &stalk);
	if (close)
	{
		count = (int)fmaxf(length * (1.0f - branch->from) / 0.0019f, 6.0f);
	}
	for (int i = count - 1; i >= 0; i--)
	{
		float in = ((float)i + 0.2f) / (float)count;
		// (the last one's own length ends where the branch does)
		float reach = grass->scale_long / 1024.0f * (close ? 1.0f : 1.0f + 0.27f * (float)(grass->scales - 1)) / fmaxf(length, 1e-4f);
		float t = mixf(branch->from, fmaxf(1.0f - 0.92f * reach, branch->from), count > 1 ? (float)i / (float)(count - 1) : 1.0f);
		float side = i == count - 1 ? 0.0f : (i % 2 == 0 ? 1.0f : -1.0f);
		float x;
		float y;
		float heading;

		quadratic_at(line[0], line[1], line[2], line[3], line[4], line[5], t, &x, &y, &heading);
		if (close)
		{
			// (a dense spike, fullest below its middle)
			float full = powf(sinf(PI_F * powf(clampf(mixf(0.10f, 0.96f, in), 0.0f, 1.0f), 0.75f)), 0.7f);
			float off = random_range(random, -1.0f, 1.0f) * 0.0042f * full;

			draw_tall_spikelet(canvas, random, grass, x + cosf(heading) * off, y + sinf(heading) * off, heading + off * 62.0f + random_range(random, -0.10f, 0.10f), random_range(random, 0.80f, 1.12f));
		}
		else
		{
			float lean = side * random_range(random, 0.16f, 0.32f);

			draw_tall_spikelet(canvas, random, grass, x, y, heading + lean, (count > 1 ? random_range(random, 0.84f, 1.02f) : 0.80f) * (length < 0.05f ? 0.80f : 1.0f));
		}
	}
}

static void draw_tall_grass(canvas_t *canvas, random_t *random, const tall_grass_t *traced)
{
	float way[TALL_FINE][2];
	tall_grass_t with_nodes = *traced;
	const tall_grass_t *grass = &with_nodes;

	tall_smooth(grass->stem, grass->stem_count, way);
	// (its knots: where its leaves leave it; its branches' feet: on it)
	for (int i = 0; i < 4; i++)
	{
		with_nodes.nodes[i] = 0.0f;
		if (i < with_nodes.leaf_count && with_nodes.leaves[i].dry < 1.0f)
		{
			(void)from_polyline((const float (*)[2])way, TALL_FINE, with_nodes.leaves[i].way[0][0] / 1024.0f, with_nodes.leaves[i].way[0][1] / 1024.0f, &with_nodes.nodes[i]);
		}
	}
	for (int i = 0; i < with_nodes.branch_count; i++)
	{
		float *line = with_nodes.branches[i].line;
		float at = 0.0f;
		int piece;

		// (one further off stands on another branch: left where it is)
		if (from_polyline((const float (*)[2])way, TALL_FINE, line[0] / 1024.0f, line[1] / 1024.0f, &at) * 1024.0f > 9.0f)
		{
			continue;
		}
		piece = (int)fmaxf(at * (float)(TALL_FINE - 1) - 0.4f, 0.0f);
		line[0] = way[piece][0] * 1024.0f;
		line[1] = way[piece][1] * 1024.0f;
	}
	// (half its panicle behind the stem, half before it)
	for (int i = 0; i < grass->branch_count; i += 2)
	{
		draw_tall_branch(canvas, random, grass, &grass->branches[i]);
	}
	draw_tall_strip(canvas, grass, (const float (*)[2])way, NULL, grass->stem_half[0] / 1024.0f, grass->stem_half[1] / 1024.0f, random_float(random));
	for (int i = 1; i < grass->branch_count; i += 2)
	{
		draw_tall_branch(canvas, random, grass, &grass->branches[i]);
	}
	for (int i = 0; i < grass->leaf_count; i++)
	{
		tall_leaf_t leaf = grass->leaves[i];
		float slip = random_range(random, -14.0f, 14.0f);

		for (int n = 1; n < leaf.count; n++)
		{
			float in = (float)n / (float)(leaf.count - 1);

			leaf.way[n][0] += slip * in * in;
			leaf.way[n][1] += 0.5f * slip * in * in;
		}
		tall_smooth((const float (*)[2])leaf.way, leaf.count, way);
		draw_tall_strip(canvas, grass, (const float (*)[2])way, &leaf, 0.0f, 0.0f, random_float(random));
	}
}

// --- Broad grass blades ----------------------------------------------------------------

#define BLADE_ROWS 26

// A broad blade of grass, traced off a photograph row by row down it: y,
// its left rim, its midrib, its right rim, and how the light falls on each
// half there (-1: in the shade, 1: shining)
typedef struct
{
	float rows[BLADE_ROWS][6];
	int count;
} blade_ribbon_t;

typedef struct
{
	blade_ribbon_t ribbons[2];     // a blade twisted over: its lower part, then its upper
	int ribbon_count;
	float wide;                    // the photograph's width
	float dark[3];
	float light[3];
	float shine[3];
	float yellow[3];
	float vein[3];
	float foot[3];                 // its foot's color, from foot_from down (of y) on
	float foot_from;
	float veins;                   // strong ones to a half
	float vein_strong;
	float yellowed;                // how much of it yellow green
	float stained;                 // brown spots
	float fibrous;                 // its veins' own cross hatch, rough
} blade_photo_t;

static const blade_photo_t TALL_GRASS_1 = {
	.ribbons = { { .rows = { { 19, 610, 611, 612, 0, 0 }, { 86, 574, 581, 586, -0.4f, 0 }, { 151, 547, 561, 570, -0.3f, 0.2f }, { 216, 525, 549, 561, -0.3f, 0.3f }, { 281, 506, 540, 557, -0.2f, 0.4f },
		{ 346, 489, 534, 557, -0.2f, 0.6f }, { 411, 472, 530, 559, 0.1f, 0.6f }, { 476, 458, 526, 568, 0.2f, 0.7f }, { 541, 448, 523, 578, 0.2f, 0.7f }, { 606, 442, 524, 589, 0.2f, 0.6f },
		{ 671, 438, 528, 602, 0.1f, 0.5f }, { 736, 436, 533, 613, 0.0f, 0.4f }, { 802, 438, 537, 617, -0.2f, 0.4f }, { 867, 446, 540, 614, -0.3f, 0.2f }, { 932, 455, 541, 604, -0.4f, 0.0f },
		{ 997, 463, 540, 595, -0.3f, -0.2f }, { 1062, 472, 538, 588, -0.2f, -0.3f }, { 1127, 480, 536, 580, -0.1f, -0.3f }, { 1192, 485, 532, 575, -0.2f, -0.1f }, { 1257, 488, 526, 568, -0.2f, 0.2f },
		{ 1322, 489, 519, 550, -0.1f, 0.2f }, { 1387, 495, 513, 541, 0, 0 }, { 1452, 498, 512, 536, 0, 0 }, { 1519, 500, 514, 531, 0, 0 } }, .count = 24 } },
	.ribbon_count = 1, .wide = 1024.0f, .dark = { 0.165f, 0.335f, 0.045f }, .light = { 0.330f, 0.515f, 0.125f }, .shine = { 0.540f, 0.690f, 0.400f }, .yellow = { 0.530f, 0.650f, 0.060f },
	.vein = { 0.640f, 0.750f, 0.400f }, .foot = { 0.740f, 0.650f, 0.400f }, .foot_from = 0.905f, .veins = 4.6f, .vein_strong = 0.55f, .yellowed = 0.75f, .stained = 0.0f, .fibrous = 1.0f,
};

static const blade_photo_t TALL_GRASS_2 = {
	.ribbons = { { .rows = { { 12, 650, 651, 652, 0, 0 }, { 80, 628, 634, 640, -0.2f, 0.1f }, { 145, 603, 617, 627, -0.2f, 0.3f }, { 211, 575, 598, 614, -0.3f, 0.4f }, { 276, 546, 580, 604, -0.4f, 0.5f },
		{ 342, 516, 565, 599, -0.4f, 0.6f }, { 407, 492, 553, 597, -0.3f, 0.7f }, { 473, 475, 546, 601, -0.1f, 0.6f }, { 539, 469, 546, 610, 0.3f, 0.3f }, { 604, 473, 549, 622, 0.6f, 0.0f },
		{ 670, 483, 554, 631, 0.6f, -0.3f }, { 735, 490, 557, 635, 0.4f, -0.4f }, { 801, 493, 556, 633, 0.0f, -0.4f }, { 866, 487, 550, 627, -0.3f, -0.2f }, { 932, 475, 541, 616, -0.4f, 0.1f },
		{ 997, 463, 527, 601, -0.4f, 0.4f }, { 1063, 450, 513, 583, -0.2f, 0.4f }, { 1129, 436, 497, 561, 0.1f, 0.2f }, { 1194, 427, 484, 535, 0.3f, 0.0f }, { 1260, 427, 475, 506, 0.3f, -0.1f },
		{ 1325, 434, 469, 485, 0.2f, -0.2f }, { 1391, 446, 466, 480, 0, 0 }, { 1456, 453, 468, 484, 0, 0 }, { 1524, 457, 473, 488, 0, 0 } }, .count = 24 } },
	.ribbon_count = 1, .wide = 1024.0f, .dark = { 0.170f, 0.330f, 0.040f }, .light = { 0.345f, 0.520f, 0.105f }, .shine = { 0.510f, 0.660f, 0.330f }, .yellow = { 0.560f, 0.690f, 0.060f },
	.vein = { 0.600f, 0.720f, 0.320f }, .foot = { 0.660f, 0.590f, 0.270f }, .foot_from = 0.905f, .veins = 6.5f, .vein_strong = 0.50f, .yellowed = 0.80f, .stained = 0.0f, .fibrous = 1.0f,
};

static const blade_photo_t TALL_GRASS_3 = {
	.ribbons = { { .rows = { { 20, 936, 937, 938, 0, 0 }, { 78, 867, 873, 878, -0.2f, 0 }, { 130, 818, 829, 840, -0.2f, 0.2f }, { 183, 776, 795, 809, -0.1f, 0.3f }, { 235, 739, 764, 783, 0.1f, 0.4f },
		{ 288, 707, 736, 759, 0.2f, 0.6f }, { 340, 678, 709, 740, 0.1f, 0.8f }, { 393, 652, 690, 723, -0.1f, 0.8f }, { 446, 629, 671, 708, -0.1f, 0.3f }, { 498, 610, 651, 695, 0.3f, -0.3f },
		{ 551, 589, 634, 682, 0.8f, -0.6f }, { 603, 569, 620, 669, 0.8f, -0.8f }, { 656, 551, 607, 651, 0.5f, -0.6f }, { 708, 536, 593, 632, 0.3f, -0.2f }, { 761, 522, 578, 608, 0.0f, 0.5f },
		{ 813, 509, 562, 582, -0.3f, 0.8f }, { 866, 499, 545, 558, -0.5f, 0.5f }, { 919, 492, 528, 540, -0.6f, 0.2f }, { 971, 487, 514, 528, -0.6f, 0.2f }, { 1024, 485, 505, 521, -0.4f, 0.2f },
		{ 1076, 486, 501, 518, -0.3f, 0.1f }, { 1129, 492, 503, 522, -0.1f, 0.2f }, { 1181, 503, 512, 530, 0, 0.3f }, { 1236, 517, 524, 538, 0.2f, 0.3f } }, .count = 24 } },
	.ribbon_count = 1, .wide = 1254.0f, .dark = { 0.225f, 0.460f, 0.035f }, .light = { 0.400f, 0.600f, 0.110f }, .shine = { 0.600f, 0.755f, 0.360f }, .yellow = { 0.640f, 0.750f, 0.110f },
	.vein = { 0.740f, 0.850f, 0.420f }, .foot = { 0.780f, 0.830f, 0.560f }, .foot_from = 0.930f, .veins = 13.0f, .vein_strong = 0.16f, .yellowed = 0.55f, .stained = 0.0f, .fibrous = 0.25f,
};

static const blade_photo_t TALL_GRASS_4 = {
	.ribbons = { { .rows = { { 652, 469, 470, 471, 0, 0 }, { 690, 466, 474, 485, -0.6f, -0.3f }, { 729, 464, 477, 503, -0.6f, 0.0f }, { 800, 460, 484, 533, -0.4f, 0.2f }, { 871, 457, 494, 556, -0.2f, 0.2f },
			{ 942, 458, 505, 572, -0.1f, 0.2f }, { 1014, 460, 514, 584, 0.1f, 0.1f }, { 1085, 459, 521, 591, 0.1f, 0.2f }, { 1156, 456, 526, 591, 0.0f, 0.2f }, { 1227, 454, 527, 584, -0.1f, 0.1f },
			{ 1299, 454, 525, 574, -0.1f, 0.0f }, { 1370, 457, 521, 562, -0.1f, 0.0f }, { 1441, 461, 518, 551, 0.0f, -0.1f }, { 1512, 468, 515, 542, 0.0f, 0.0f }, { 1584, 476, 512, 536, 0.1f, 0.1f },
			{ 1657, 484, 509, 530, 0.2f, 0.2f } }, .count = 16 },
		{ .rows = { { 14, 598, 599, 600, 0, 0 }, { 87, 556, 564, 571, -0.2f, -0.1f }, { 159, 523, 539, 551, -0.1f, -0.1f }, { 230, 485, 511, 534, 0.1f, 0.0f }, { 301, 456, 491, 517, 0.0f, 0.3f },
			{ 372, 431, 473, 504, -0.1f, 0.5f }, { 444, 410, 457, 495, 0.0f, 0.6f }, { 515, 398, 442, 483, 0.1f, 0.5f }, { 586, 400, 433, 474, 0.0f, 0.2f }, { 657, 418, 435, 471, -0.1f, 0.0f },
			{ 729, 438, 447, 467, -0.2f, 0.0f }, { 800, 452, 456, 462, -0.2f, 0.0f }, { 885, 457, 458, 459, 0, 0 } }, .count = 13 } },
	.ribbon_count = 2, .wide = 941.0f, .dark = { 0.270f, 0.420f, 0.110f }, .light = { 0.440f, 0.580f, 0.190f }, .shine = { 0.560f, 0.650f, 0.360f }, .yellow = { 0.560f, 0.620f, 0.110f },
	.vein = { 0.640f, 0.710f, 0.340f }, .foot = { 0.750f, 0.700f, 0.480f }, .foot_from = 0.994f, .veins = 5.0f, .vein_strong = 0.40f, .yellowed = 0.35f, .stained = 1.0f, .fibrous = 0.45f,
};

// A traced value of the ribbon at y, smooth through its rows
static float blade_at(const blade_ribbon_t *ribbon, float y, int column)
{
	int at = 0;
	float t;
	float a;
	float b;
	float c;
	float d;

	while (at < ribbon->count - 2 && y > ribbon->rows[at + 1][0])
	{
		at++;
	}
	t = clampf((y - ribbon->rows[at][0]) / (ribbon->rows[at + 1][0] - ribbon->rows[at][0]), 0.0f, 1.0f);
	b = ribbon->rows[at][column];
	c = ribbon->rows[at + 1][column];
	a = at > 0 ? ribbon->rows[at - 1][column] : 2.0f * b - c;
	d = at + 2 < ribbon->count ? ribbon->rows[at + 2][column] : 2.0f * c - b;
	return 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t + (3.0f * b - a - 3.0f * c + d) * t * t * t);
}

static void draw_blade_ribbon(canvas_t *canvas, const blade_photo_t *photo, const blade_ribbon_t *ribbon, float whole, float sway, float seed)
{
	static const float brown[3] = { 0.450f, 0.340f, 0.120f };
	static const float ochre[3] = { 0.680f, 0.610f, 0.160f };
	const float s = canvas->scale;
	const float wide = photo->wide;
	const float top = ribbon->rows[0][0];
	const float bottom = ribbon->rows[ribbon->count - 1][0];

	for (int row = (int)fmaxf(top / wide * s, 0.0f); row <= (int)fminf(bottom / wide * s, (float)(canvas->height - 1)); row++)
	{
		float y = ((float)row + 0.5f) / s * wide;
		float down = y / whole;
		// (a seed's own sway, none at its foot)
		float slip = sway * powf(1.0f - down, 1.6f);
		float left = blade_at(ribbon, y, 1) + slip;
		float middle = blade_at(ribbon, y, 2) + slip;
		float right = blade_at(ribbon, y, 3) + slip;
		float light[2] = { blade_at(ribbon, y, 4), blade_at(ribbon, y, 5) };
		// (across its slant a rim's nearer than along the row)
		float slant_left = (blade_at(ribbon, fminf(y + 6.0f, bottom), 1) - blade_at(ribbon, fmaxf(y - 6.0f, top), 1)) / 12.0f;
		float slant_right = (blade_at(ribbon, fminf(y + 6.0f, bottom), 3) - blade_at(ribbon, fmaxf(y - 6.0f, top), 3)) / 12.0f;
		float square_left = 1.0f / sqrtf(1.0f + slant_left * slant_left);
		float square_right = 1.0f / sqrtf(1.0f + slant_right * slant_right);

		if (y < top || y > bottom)
		{
			continue;
		}
		for (int column = (int)fmaxf((left - 14.0f) / wide * s, 0.0f); column <= (int)fminf((right + 14.0f) / wide * s, (float)(canvas->width - 1)); column++)
		{
			float x = ((float)column + 0.5f) / s * wide;
			float from_left = (x - left) * square_left;
			float from_right = (right - x) * square_right;
			float across_end = (x - 0.5f * (left + right)) / fmaxf(0.5f * (right - left), 1.0f);
			// (its cut end a little round)
			float inside = fminf(fminf(from_left, from_right), bottom - y - 5.0f * across_end * across_end * across_end * across_end + 0.5f);
			float coverage = clampf(inside / wide * s + 0.5f, 0.0f, 1.0f);
			float *pixel = &canvas->pixels[((size_t)row * (size_t)canvas->width + (size_t)column) * 4];
			bool on_right = x > middle;
			float half = on_right ? fmaxf(right - middle, 0.5f) : fmaxf(middle - left, 0.5f);
			float out = clampf(fabsf(x - middle) / half, 0.0f, 1.0f);
			float side = on_right ? 1.0f : -1.0f;
			float across = side * out;
			float color[3];

			darken_under(pixel, fmaxf(-inside, 0.0f) / wide, 0.010f, 0.45f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float broad = fractal_noise(across * 1.3f + seed * 30.0f, down * 7.0f, 3) - 0.5f;
				float streaks = fractal_noise(across * 9.0f + seed * 50.0f, down * 9.0f, 3) - 0.5f;
				float fibres = value_noise(across * 34.0f + seed * 70.0f, down * 26.0f) - 0.5f;
				float hatch = fractal_noise(across * 26.0f + seed * 20.0f, y / 17.0f, 3) - 0.5f;
				float grain = value_noise(x / 2.3f, y / 4.5f) - 0.5f;
				// (its strong veins: pale, thin, broken here and there)
				float vein_at = out * photo->veins + 0.10f * (value_noise(down * 9.0f, floorf(out * photo->veins + 0.5f) * 3.0f + side) - 0.5f);
				float to_vein = fabsf(vein_at - roundf(vein_at)) * half / photo->veins;
				float whole_vein = smooth_step(0.35f, 0.65f, value_noise(y / 13.0f, roundf(vein_at) * 7.0f + side * 3.0f + seed * 40.0f));
				float vein = (1.0f - smooth_step(0.25f, 1.05f, to_vein)) * (0.25f + 1.0f * whole_vein) * (roundf(vein_at) > 0.5f ? 1.0f : 0.0f) * smooth_step(4.0f, 14.0f, half);
				float groove = (1.0f - smooth_step(1.0f, 5.0f, to_vein)) * (1.0f - vein) * smooth_step(4.0f, 14.0f, half);
				float rib_half = mixf(0.8f, 3.4f, smooth_step(0.02f, 0.75f, down)) * (photo->veins > 9.0f ? 0.55f : 1.0f);
				float rib = 1.0f - smooth_step(rib_half * 0.5f, rib_half * 1.2f, fabsf(x - middle));
				float rib_shade = (1.0f - smooth_step(rib_half, rib_half * 5.0f, fabsf(x - middle))) * (1.0f - rib) * (on_right ? 0.4f : 1.0f);
				float shining = clampf(light[on_right ? 1 : 0] * smooth_step(1.15f, 0.45f, fabsf(out - 0.45f) * 1.5f) + 0.55f * broad, -1.0f, 1.0f);
				float yellowish = photo->yellowed * smooth_step(0.02f, 0.20f, fractal_noise(across * 2.2f + seed * 11.0f, down * 5.0f, 3) - 0.5f + 0.30f * streaks + 0.10f * smooth_step(0.4f, 0.8f, down) - 0.02f);
				float rim = 1.0f - smooth_step(0.8f, 2.6f, inside);
				float low = smooth_step(photo->foot_from - 0.030f, photo->foot_from + 0.022f, down + 0.05f * streaks - 0.018f * out);
				float spot = photo->stained * smooth_step(0.70f, 0.80f, fractal_noise(across * 2.6f + seed * 17.0f, down * 17.0f, 3) + 0.15f * grain);

				for (int k = 0; k < 3; k++)
				{
					float value = mixf(photo->dark[k], photo->light[k], clampf(0.56f + 0.85f * shining + 0.95f * streaks + 0.45f * broad, 0.0f, 1.0f));

					value = mixf(value, photo->shine[k], clampf(1.35f * shining - 0.10f + 0.70f * streaks, 0.0f, 0.88f));
					value = mixf(value, photo->yellow[k], 0.85f * yellowish);
					value *= (1.06f + 0.30f * fibres) * (1.0f + 0.10f * grain) * (1.0f + 0.42f * photo->fibrous * hatch);
					value *= 1.0f - 0.30f * groove * (0.4f + photo->vein_strong);
					value = mixf(value, photo->vein[k], photo->vein_strong * vein);
					value = mixf(value, photo->vein[k] * 0.95f, 0.30f * photo->fibrous * smooth_step(0.15f, 0.30f, hatch + 0.15f * grain));
					value *= 1.0f - 0.36f * rib_shade;
					value = mixf(value, mixf(photo->vein[k], photo->foot[k], smooth_step(0.5f, 0.85f, down)) * (1.0f + 0.2f * fibres), 0.80f * rib * (photo->ribbon_count > 1 ? 0.75f : 1.0f));
					value = mixf(value, ochre[k], 0.55f * spot);
					value = mixf(value, brown[k], 0.60f * photo->stained * smooth_step(0.80f, 0.88f, fractal_noise(across * 2.6f + seed * 17.0f, down * 17.0f, 3) + 0.2f * grain));
					value = mixf(value, mixf(photo->foot[k], photo->yellow[k], clampf(0.12f + 2.0f * streaks, 0.0f, 0.6f)) * (1.0f + 0.80f * streaks + 0.45f * hatch) * mixf(1.0f, 0.78f, smooth_step(0.5f, 1.0f, out)), low);
					value = mixf(value, photo->yellow[k] * 1.05f, 0.75f * rim * (1.0f - low));
					color[k] = clampf(value, 0.0f, 1.0f);
				}
				lay_over(pixel, color, coverage);
			}
		}
	}
}

static void draw_broad_blade(canvas_t *canvas, random_t *random, const blade_photo_t *photo)
{
	float whole = photo->ribbons[0].rows[photo->ribbons[0].count - 1][0];
	float sway = random_range(random, -14.0f, 14.0f);
	float seed = random_float(random);

	for (int i = 0; i < photo->ribbon_count; i++)
	{
		draw_blade_ribbon(canvas, photo, &photo->ribbons[i], whole, sway, seed + 0.37f * (float)i);
	}
}

// --- Bald cypress --------------------------------------------------------------------

// A soft flat needle at (x0, y0) pointing at angle (radians, 0 up),
// length long, half_width each side: narrow at its foot, as wide most of
// its length, drawn to a blunt point; a faint darker line down its
// middle, paler at its rim; darkens a little what lies under its edge.
// No light baked in
static void draw_flat_needle(canvas_t *canvas, float x0, float y0, float angle, float length, float half_width, const float color[3])
{
	float s = canvas->scale;
	float reach = (length + half_width) * s + 2.0f;
	int left = (int)floorf(x0 * s - reach);
	int right = (int)ceilf(x0 * s + reach);
	int top = (int)floorf(y0 * s - reach);
	int bottom = (int)ceilf(y0 * s + reach);
	float along_x = sinf(angle);
	float along_y = -cosf(angle);

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - x0;
			float py = ((float)y + 0.5f) / s - y0;
			float u = px * along_x + py * along_y;
			float v = px * -along_y + py * along_x;
			float t = u / length;
			float half;
			float coverage;
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (t < -0.1f || t > 1.05f)
			{
				continue;
			}
			half = t <= 0.0f || t >= 1.0f ? 0.0f : half_width * smooth_step(0.0f, 0.12f, t) * (1.0f - smooth_step(0.78f, 1.0f, t) * 0.9f);
			coverage = half > 0.0f ? clampf((half - fabsf(v)) * s + 0.5f, 0.0f, 1.0f) : 0.0f;
			if (fabsf(v) - half < half_width * 1.2f && t > 0.0f && t < 1.0f)
			{
				darken_under(pixel, fmaxf(fabsf(v) - half, 0.0f), half_width * 1.2f, 0.3f);
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float across = fabsf(v) / fmaxf(half, 1e-5f);
				float shade = (0.86f + 0.2f * sqrtf(fmaxf(1.0f - across * across, 0.0f))) * (1.0f - 0.12f * clampf(1.0f - across / 0.25f, 0.0f, 1.0f));

				for (int k = 0; k < 3; k++)
				{
					float value = color[k] * shade;

					value = mixf(value, value * 1.12f + 0.03f, smooth_step(0.75f, 1.0f, across) * 0.5f);
					pixel[k] = value * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// A bald cypress's branchlet from (x, y) at angle, length long: a thin
// green stalk, its needles in two flat ranks out each side, alternate,
// spreading nearly square to it, the longest in its middle, short at its
// foot and its tip (none bare); its own green, the very tip's needles the
// new growth's yellower green
static void draw_cypress_branchlet(canvas_t *canvas, random_t *random, float x, float y, float angle, float length, const float green[3],
	const float young[3])
{
	paint_t stalk = { .dark = { 0.24f, 0.30f, 0.12f }, .light = { 0.46f, 0.52f, 0.24f }, .tip = { 0.44f, 0.54f, 0.22f }, .tip_from = 1.0f };
	float bow = random_range(random, -0.12f, 0.12f) * length;
	float ax = x;
	float ay = y;
	float cx = x + sinf(angle) * length * 0.5f + cosf(angle) * bow;
	float cy = y - cosf(angle) * length * 0.5f + sinf(angle) * bow;
	float bx = x + sinf(angle) * length;
	float by = y - cosf(angle) * length;
	float needle_length = length * random_range(random, 0.2f, 0.26f);
	float spacing = needle_length * 0.11f;
	int count = (int)(length / spacing);
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;

	draw_curve(canvas, ax, ay, cx, cy, bx, by, 0.0028f, 0.0012f, &stalk);
	// (from the tip back: each lower pair over the foot of the one above)
	for (int i = count; i >= 1; i--)
	{
		float t = ((float)i - random_range(random, 0.0f, 0.5f)) / (float)count;
		float px;
		float py;
		float heading;
		float here = needle_length * (0.45f + 0.55f * sinf(PI_F * fminf(0.15f + t * 0.95f, 1.0f))) * random_range(random, 0.9f, 1.1f);
		float spread = random_range(random, 1.0f, 1.25f) - 0.35f * smooth_step(0.75f, 1.0f, t);
		float tone = random_range(random, 0.9f, 1.1f);
		float color[3];
		float this_side = (i & 1) != 0 ? side : -side;

		quadratic_at(ax, ay, cx, cy, bx, by, fminf(t, 1.0f), &px, &py, &heading);
		for (int k = 0; k < 3; k++)
		{
			// (darker in at the foot, brighter out: the spray's depth)
			color[k] = mixf(green[k] * mixf(0.7f, 1.12f, t), young[k], smooth_step(0.84f, 0.94f, t)) * tone;
		}
		draw_flat_needle(canvas, px, py, heading + this_side * spread, here, here * 0.06f, color);
	}
	// (its tip: a little tuft, two short ones forward)
	{
		float color[3];

		for (int k = 0; k < 3; k++)
		{
			color[k] = young[k];
		}
		draw_flat_needle(canvas, bx, by, angle - 0.35f, needle_length * 0.5f, needle_length * 0.04f, color);
		draw_flat_needle(canvas, bx, by, angle + 0.35f, needle_length * 0.5f, needle_length * 0.04f, color);
	}
}

// A bald cypress's spray (Taxodium distichum): a thin woody shoot,
// browner low, bent a little at each branchlet; the branchlets out of it
// alternately, level, the longest low, the shortest up by its tip, and one
// on out of its end (no bare tip): feathery, flat, a fresh light green,
// each branchlet its own shade
static void draw_bald_cypress(canvas_t *canvas, random_t *random)
{
	const float green[3] = { 0.36f, 0.52f, 0.20f };
	const float young[3] = { 0.62f, 0.74f, 0.30f };
	paint_t shoot = { .dark = { 0.26f, 0.18f, 0.10f }, .light = { 0.56f, 0.42f, 0.26f }, .tip = { 0.40f, 0.44f, 0.20f }, .tip_from = 0.4f,
		.rough = 0.5f, .bumps = 0.3f };
	float ax = 0.5f;
	float ay = canvas->tall - 0.03f;
	float bx = 0.5f + random_range(random, -0.08f, 0.08f);
	float by = 0.28f;
	float cx = 0.5f + random_range(random, -0.1f, 0.1f);
	float cy = (ay + by) * 0.5f;
	int branchlets = 20 + (int)(random_float(random) * 5.99f);
	float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	float heading;

	draw_curve(canvas, ax, ay, cx, cy, bx, by, 0.009f, 0.003f, &shoot);
	for (int n = branchlets - 1; n >= 0; n--)
	{
		float t = 0.06f + 0.92f * ((float)n + random_range(random, 0.2f, 0.8f)) / (float)branchlets;
		float x;
		float y;
		float this_side = (n & 1) != 0 ? side : -side;
		float length = random_range(random, 0.4f, 0.52f) * (1.0f - 0.55f * t);
		float out = this_side * random_range(random, 0.95f, 1.25f) * (1.0f - 0.3f * t);
		float tone = random_range(random, 0.86f, 1.12f);
		float warm = random_range(random, -1.0f, 1.0f);
		float own[3] = { (green[0] + warm * 0.03f) * tone, (green[1] + warm * 0.015f) * tone, (green[2] - warm * 0.03f) * tone };

		quadratic_at(ax, ay, cx, cy, bx, by, t, &x, &y, &heading);
		draw_cypress_branchlet(canvas, random, x, y, heading + out, length, own, young);
	}
	draw_cypress_branchlet(canvas, random, bx, by, atan2f(bx - cx, -(by - cy)), random_range(random, 0.2f, 0.26f), green, young);
}

// --- Black-eyed Susans ------------------------------------------------------------------

// A black-eyed Susan (Rudbeckia hirta): part 0 its head from above, 1 from
// below, 2 a leaf. Its head: a dark dome of florets (the eye), brown going
// black, packed in spirals, the outer ring of them open and yellow with
// pollen; round it a dozen or more golden rays, orange at their feet, long
// straps with fine veins along them, each notched at its tip, overlapping
// a little, a few turned (narrower). From below: the rays paler and duller,
// a ring of narrow hairy green bracts over them, the green under the dome
// in the middle. Its leaf: lance-shaped, dark green, rough with white
// hairs, a few shallow teeth, a midrib and curving side veins
#define RUDBECKIA_MAX_RAYS 24

// One of a black-eyed Susan's leaf blades from (bx, by) heading at angle
// (radians, 0 up the picture), length long, half_width at its widest
// (widest: how far out along it): narrow at its foot, tapering to a point
// (teeth below 0: round at its tip, no teeth),
// a few shallow teeth leaning to its tip, its midrib bowed by bend; dark
// green, rough with white hairs, side veins curving up to its rim,
// puckered between them. Drawn over what is there
static void draw_rudbeckia_blade(canvas_t *canvas, float bx, float by, float angle, float length, float half_width, float widest, int teeth,
	float bend, float noise_x, float noise_y)
{
	float s = canvas->scale;
	float along_x = sinf(angle);
	float along_y = -cosf(angle);
	float reach = (length + half_width) * s + 2.0f;
	int left = (int)fmaxf(floorf(bx * s - reach), 0.0f);
	int right = (int)fminf(ceilf(bx * s + reach), (float)canvas->width - 1.0f);
	int top = (int)fmaxf(floorf(by * s - reach), 0.0f);
	int bottom = (int)fminf(ceilf(by * s + reach), (float)canvas->height - 1.0f);
	const float blade[3] = { 0.19f, 0.32f, 0.10f };
	const float vein_color[3] = { 0.34f, 0.46f, 0.20f };
	const float hair[3] = { 0.62f, 0.68f, 0.55f };

	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s - bx;
			float py = ((float)y + 0.5f) / s - by;
			float along = px * along_x + py * along_y;
			float side_off = px * -along_y + py * along_x;
			float t = along / length;
			float middle;
			float width;
			float across;
			float coverage;
			float color[3];

			if (t < -0.02f || t > 1.0f)
			{
				continue;
			}
			// (its midrib bowed a little)
			middle = bend * sinf(PI_F * fmaxf(t, 0.0f));
			width = t < widest ? half_width * (0.18f + 0.82f * sinf(0.5f * PI_F * fmaxf(t, 0.0f) / widest))
				: half_width * powf(fmaxf((1.0f - t) / (1.0f - widest), 0.0f), teeth < 0 ? 0.45f : 0.85f);
			if (teeth > 0)
			{
				float tooth_phase = t * (float)teeth * 2.0f;
				float tooth = tooth_phase - floorf(tooth_phase);

				width *= 1.0f - 0.07f * smooth_step(0.15f, 0.4f, t) * (1.0f - smooth_step(0.85f, 0.98f, t)) * tooth * tooth;
			}
			across = (side_off - middle) / fmaxf(width, 1e-5f);
			coverage = clampf((width - fabsf(side_off - middle)) * s + 0.5f, 0.0f, 1.0f) * clampf((t + 0.02f) * s * length + 0.5f, 0.0f, 1.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float wx = ((float)x + 0.5f) / s;
				float wy = ((float)y + 0.5f) / s;
				float midrib = 1.0f - smooth_step(0.015f, 0.05f, fabsf(across));
				float side_phase = (t - fabsf(across) * 0.28f) * 9.0f;
				float side = (1.0f - smooth_step(0.0f, 0.09f, fabsf(side_phase - roundf(side_phase)))) * smooth_step(0.08f, 0.2f, fabsf(across))
					* (1.0f - smooth_step(0.75f, 0.95f, fabsf(across))) * 0.6f;
				float hairs = smooth_step(0.72f, 0.9f, value_noise(noise_x + wx * 900.0f, noise_y + wy * 900.0f));
				float mottle = fractal_noise(noise_x + wx * 30.0f, noise_y + wy * 30.0f, 3);
				float pucker = 0.5f + 0.5f * cosf(side_phase * 2.0f * PI_F);

				for (int k = 0; k < 3; k++)
				{
					float c = blade[k] * (0.85f + 0.3f * mottle) * (0.94f + 0.1f * pucker);

					c = mixf(c, vein_color[k], fmaxf(midrib, side));
					c *= 1.0f - 0.18f * smooth_step(0.75f, 1.0f, fabsf(across));
					c = mixf(c, hair[k], hairs * 0.35f + 0.12f * smooth_step(0.85f, 1.0f, fabsf(across)));
					color[k] = c;
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}


// variant 1: a purple coneflower's (Echinacea purpurea) instead: its rays
// pink-purple, longer, their tips notched deeper; its cone orange-brown,
// its florets' spines orange at their tips. 2: an ox-eye daisy's
// (Leucanthemum vulgare): many white rays round a yellow eye. 3: a
// chicory's (Cichorium intybus): pale blue rays, square at their tips,
// five teeth there, a small blue eye
enum { RUDBECKIA_VARIANTS = 4 };

static void draw_rudbeckia(canvas_t *canvas, random_t *random, int part, int variant)
{
	bool echinacea = variant == 1;
	static const float variant_colors[RUDBECKIA_VARIANTS][7][3] =
	{
		// gold, orange (a ray's foot), under, floret dark, floret brown, pollen, (unused)
		{ { 0.99f, 0.74f, 0.07f }, { 0.94f, 0.60f, 0.04f }, { 0.86f, 0.66f, 0.18f }, { 0.13f, 0.065f, 0.03f }, { 0.30f, 0.16f, 0.06f }, { 0.85f, 0.62f, 0.12f }, { 0 } },
		{ { 0.88f, 0.44f, 0.66f }, { 0.72f, 0.24f, 0.46f }, { 0.78f, 0.50f, 0.64f }, { 0.40f, 0.16f, 0.05f }, { 0.70f, 0.34f, 0.08f }, { 0.98f, 0.58f, 0.12f }, { 0 } },
		{ { 0.97f, 0.97f, 0.95f }, { 0.90f, 0.90f, 0.80f }, { 0.86f, 0.87f, 0.84f }, { 0.82f, 0.58f, 0.04f }, { 0.98f, 0.80f, 0.14f }, { 1.00f, 0.92f, 0.45f }, { 0 } },
		{ { 0.56f, 0.68f, 0.98f }, { 0.42f, 0.54f, 0.92f }, { 0.58f, 0.66f, 0.86f }, { 0.28f, 0.36f, 0.78f }, { 0.46f, 0.56f, 0.95f }, { 0.88f, 0.90f, 1.00f }, { 0 } },
	};
	const float (*palette)[3] = variant_colors[variant >= 0 && variant < RUDBECKIA_VARIANTS ? variant : 0];
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2)
	{
		// The leaf: its foot at the picture's bottom, its tip near its top
		draw_rudbeckia_blade(canvas, 0.5f, canvas->tall - 0.03f, 0.0f, canvas->tall - 0.08f, random_range(random, 0.3f, 0.36f), random_range(random, 0.36f, 0.44f),
			5 + (int)(random_float(random) * 4.0f), random_range(random, -0.05f, 0.05f), noise_x, noise_y);
		return;
	}
	{
		// The head, its middle the picture's
		const float radius = 0.47f;
		float eye = radius * (echinacea ? random_range(random, 0.33f, 0.37f) : variant == 2 ? random_range(random, 0.24f, 0.27f)
			: variant == 3 ? random_range(random, 0.12f, 0.14f) : random_range(random, 0.29f, 0.33f));
		int ray_count = (echinacea ? 14 : variant == 2 ? 20 : variant == 3 ? 14 : 11) + (int)(random_float(random) * 4.0f);
		float ray_angle[RUDBECKIA_MAX_RAYS];
		float ray_length[RUDBECKIA_MAX_RAYS];
		float ray_width[RUDBECKIA_MAX_RAYS];
		float ray_tone[RUDBECKIA_MAX_RAYS];
		float ray_notch[RUDBECKIA_MAX_RAYS];
		int order[RUDBECKIA_MAX_RAYS];
		const float *gold = palette[0];
		const float *orange = palette[1];
		const float *under_gold = palette[2];
		const float bract[3] = { 0.22f, 0.36f, 0.12f };
		const float *floret_dark = palette[3];
		const float *floret_brown = palette[4];
		const float *pollen = palette[5];
		float turn = random_range(random, 0.0f, 2.0f * PI_F);
		// (the florets: c of the spiral, each this far from the next)
		float spacing = eye * 0.075f;

		for (int i = 0; i < ray_count; i++)
		{
			ray_angle[i] = turn + 2.0f * PI_F * ((float)i + random_range(random, -0.25f, 0.25f)) / (float)ray_count;
			// (some drooping: seen shorter; some turned: seen narrower)
			ray_length[i] = radius * (random_float(random) < 0.25f ? random_range(random, 0.72f, 0.86f) : random_range(random, 0.9f, 1.0f));
			ray_width[i] = PI_F * radius * (variant == 3 ? 0.55f : 0.5f) / (float)ray_count * random_range(random, 0.9f, 1.15f)
				* (random_float(random) < 0.2f ? random_range(random, 0.55f, 0.75f) : 1.0f);
			ray_tone[i] = random_range(random, 0.9f, 1.08f);
			ray_notch[i] = echinacea ? random_range(random, 0.015f, 0.03f) : variant == 3 ? random_range(random, 0.02f, 0.03f) : random_range(random, 0.0f, 0.012f);
			order[i] = i;
		}
		// (drawn in a muddled order: each over some, under others)
		for (int i = ray_count - 1; i > 0; i--)
		{
			int j = (int)(random_float(random) * (float)(i + 1)) % (i + 1);
			int swap = order[i];

			order[i] = order[j];
			order[j] = swap;
		}
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float color[3] = { 0.0f, 0.0f, 0.0f };
				float alpha = 0.0f;

				if (r > radius * 1.02f)
				{
					continue;
				}
				// The rays, each over what is under it
				for (int n = 0; n < ray_count; n++)
				{
					int i = order[n];
					float c = cosf(ray_angle[i]);
					float sn = sinf(ray_angle[i]);
					float along = dx * c + dy * sn;
					float across = -dx * sn + dy * c;
					float start = eye * 0.8f;
					float t = (along - start) / (ray_length[i] - start);
					float width;
					float tip;
					float coverage;
					float lateral;

					if (t < 0.0f || t > 1.05f)
					{
						continue;
					}
					// (an oblong: narrow at its foot, widest past its middle,
					// round at its tip, maybe two shallow lobes there)
					{
						float foot = 0.3f + 0.7f * smooth_step(0.0f, 0.45f, t);
						float end = fmaxf((t - 0.6f) / 0.4f, 0.0f);
						// (a chicory's square, not round)
						float round = variant == 3 ? 1.0f : sqrtf(fmaxf(1.0f - end * end * end * end, 0.0f));

						width = ray_width[i] * foot * fmaxf(round, 0.0f);
					}
					lateral = across / fmaxf(ray_width[i], 1e-5f);
					// (a chicory's: five teeth across its tip)
					tip = ray_length[i] - ray_notch[i] * radius * (1.0f - fabsf(cosf(lateral * PI_F * (variant == 3 ? 2.5f : 1.0f))));
					coverage = clampf((width - fabsf(across)) * s + 0.5f, 0.0f, 1.0f) * clampf((tip - along) * s + 0.5f, 0.0f, 1.0f);
					if (coverage <= 0.0f)
					{
						continue;
					}
					{
						// (fine veins along it, wavering a little; a crease down its middle)
						float veins = 0.5f + 0.5f * cosf((lateral + 0.015f * sinf(t * 5.0f + (float)i)) * PI_F * 3.5f);
						float crease = 1.0f - smooth_step(0.0f, 0.18f, fabsf(lateral));
						float grain = fractal_noise(noise_x + across * 120.0f + (float)i * 13.0f, noise_y + along * 5.0f, 2);
						// (orange at the foot, golden out along it, paler at the tip)
						float foot = 1.0f - smooth_step(0.0f, 0.3f, t);

						for (int k = 0; k < 3; k++)
						{
							float ray = part == 0 ? mixf(gold[k], orange[k], foot * 0.85f) : mixf(under_gold[k], under_gold[k] * 0.8f + bract[k] * 0.2f, foot);
							float shaded = ray * ray_tone[i] * (1.0f - 0.06f * veins) * (1.0f - 0.1f * crease) * (0.96f + 0.06f * grain)
								* (1.0f - 0.1f * smooth_step(0.7f, 1.0f, fabsf(across) / fmaxf(width, 1e-5f)));

							// (shaded where the one over it lies)
							color[k] = shaded * coverage + color[k] * (1.0f - coverage) * (1.0f - 0.2f * coverage);
						}
						alpha = coverage + alpha * (1.0f - coverage);
					}
				}
				if (part == 0)
				{
					// The eye: a dome of florets in spirals, near black in
					// its middle, browner out, the outer ring open with
					// pollen; a shadow round it on the rays
					float shadow = 1.0f - smooth_step(eye, eye * 1.35f, r);

					for (int k = 0; k < 3; k++)
					{
						color[k] *= 1.0f - 0.35f * shadow * alpha;
					}
					if (r < eye * 1.02f)
					{
						float coverage = clampf((eye - r) * s + 0.5f, 0.0f, 1.0f);
						float out = r / eye;
						// (the nearest floret: n of them inside a circle
						// through it, each a golden angle round)
						float guess = (r / spacing) * (r / spacing);
						float nearest = 1e9f;
						float nearest_n = 0.0f;
						float floret[3];

						for (int n = (int)fmaxf(guess - 40.0f, 0.0f); n <= (int)(guess + 40.0f); n++)
						{
							float floret_r = spacing * sqrtf((float)n + 0.5f);
							float floret_a = (float)n * 2.39996323f;
							float fx = cosf(floret_a) * floret_r - dx;
							float fy = sinf(floret_a) * floret_r - dy;
							float distance = fx * fx + fy * fy;

							if (distance < nearest)
							{
								nearest = distance;
								nearest_n = (float)n;
							}
						}
						nearest = sqrtf(nearest) / spacing;
						{
							float bump = 1.0f - smooth_step(0.15f, 0.62f, nearest);
							// (each floret's top catching a little light)
							float shine = (1.0f - smooth_step(0.0f, 0.22f, nearest)) * 0.6f;
							float open = smooth_step(0.72f, 0.86f, out) * (hash_unit((int)nearest_n, 17) < 0.7f ? 1.0f : 0.0f);
							float dots = open * (1.0f - smooth_step(0.12f, 0.3f, nearest));
							// (the dome: its edge falling away, darker)
							float dome = 1.0f - 0.45f * smooth_step(0.75f, 1.0f, out);

							for (int k = 0; k < 3; k++)
							{
								floret[k] = mixf(floret_dark[k], floret_brown[k], smooth_step(0.2f, 0.9f, out) * (0.6f + 0.4f * hash_unit((int)nearest_n, 3)));
								floret[k] *= (0.5f + 0.8f * bump) * dome;
								floret[k] += shine * 0.08f * dome;
								floret[k] = mixf(floret[k], pollen[k], dots * 0.9f);
								color[k] = floret[k] * coverage + color[k] * (1.0f - coverage);
							}
							alpha = coverage + alpha * (1.0f - coverage);
						}
					}
				}
				else
				{
					// From below: the bracts, narrow and hairy, out over the
					// rays' feet; the green under the dome
					int bracts = 13;

					for (int i = 0; i < bracts; i++)
					{
						float a = turn + 0.3f + 2.0f * PI_F * ((float)i + 0.3f * sinf((float)i * 7.1f)) / (float)bracts;
						float c = cosf(a);
						float sn = sinf(a);
						float along = dx * c + dy * sn;
						float across = -dx * sn + dy * c;
						float length = eye * (1.6f + 0.4f * hash_unit(i, 5));
						float t = along / length;
						float width = eye * 0.16f * (1.0f - t) * smooth_step(-0.1f, 0.25f, t);
						float coverage;

						if (t < 0.0f || t > 1.0f)
						{
							continue;
						}
						coverage = clampf((width - fabsf(across)) * s + 0.5f, 0.0f, 1.0f);
						if (coverage > 0.0f)
						{
							float hairs = smooth_step(0.7f, 0.9f, value_noise(noise_x + dx * 700.0f, noise_y + dy * 700.0f));

							for (int k = 0; k < 3; k++)
							{
								float g = bract[k] * (0.9f + 0.25f * (1.0f - t)) * (1.0f - 0.25f * smooth_step(0.5f, 1.0f, fabsf(across) / fmaxf(width, 1e-5f)));

								g = mixf(g, 0.65f, hairs * 0.3f);
								color[k] = g * coverage + color[k] * (1.0f - coverage);
							}
							alpha = coverage + alpha * (1.0f - coverage);
						}
					}
					if (r < eye * 0.7f)
					{
						float coverage = clampf((eye * 0.7f - r) * s + 0.5f, 0.0f, 1.0f);

						for (int k = 0; k < 3; k++)
						{
							color[k] = bract[k] * (0.75f + 0.25f * r / eye) * coverage + color[k] * (1.0f - coverage);
						}
						alpha = coverage + alpha * (1.0f - coverage);
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k];
				}
				pixel[3] = alpha;
			}
		}
	}
}

// --- Yarrow -----------------------------------------------------------------------------

// A capsule painted over the canvas: from (ax, ay) radius ra to (bx, by)
// radius rb, one color
static void paint_capsule(canvas_t *canvas, float ax, float ay, float ra, float bx, float by, float rb, const float color[3])
{
	float s = canvas->scale;
	float reach = fmaxf(ra, rb) + 2.0f / s;
	int left = (int)fmaxf(floorf((fminf(ax, bx) - reach) * s), 0.0f);
	int right = (int)fminf(ceilf((fmaxf(ax, bx) + reach) * s), (float)canvas->width - 1.0f);
	int top = (int)fmaxf(floorf((fminf(ay, by) - reach) * s), 0.0f);
	int bottom = (int)fminf(ceilf((fmaxf(ay, by) + reach) * s), (float)canvas->height - 1.0f);
	float dx = bx - ax;
	float dy = by - ay;
	float length_squared = fmaxf(dx * dx + dy * dy, 1e-12f);

	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s - ax;
			float py = ((float)y + 0.5f) / s - ay;
			float t = clampf((px * dx + py * dy) / length_squared, 0.0f, 1.0f);
			float ex = px - dx * t;
			float ey = py - dy * t;
			float radius = ra + (rb - ra) * t;
			float coverage = clampf((radius - sqrtf(ex * ex + ey * ey)) * s + 0.5f, 0.0f, 1.0f);

			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// One of a yarrow's tiny flowers seen from above (or its back, from below):
// five broad rays round, each a little notched, round a cream middle of
// minute disc florets
// (pink: a valerian's, pale pink with a rosy throat)
static void paint_yarrow_floret(canvas_t *canvas, float cx, float cy, float radius, float turn, float tone, bool back, bool pink)
{
	float s = canvas->scale;
	int left = (int)fmaxf(floorf((cx - radius) * s), 0.0f);
	int right = (int)fminf(ceilf((cx + radius) * s), (float)canvas->width - 1.0f);
	int top = (int)fmaxf(floorf((cy - radius) * s), 0.0f);
	int bottom = (int)fminf(ceilf((cy + radius) * s), (float)canvas->height - 1.0f);
	const float white[3] = { pink ? 0.97f : 0.95f, pink ? 0.88f : 0.94f, pink ? 0.90f : 0.90f };
	const float back_white[3] = { pink ? 0.86f : 0.80f, pink ? 0.78f : 0.82f, pink ? 0.76f : 0.72f };
	const float cream[3] = { pink ? 0.90f : 0.96f, pink ? 0.60f : 0.82f, pink ? 0.70f : 0.32f };
	const float dots[3] = { pink ? 0.62f : 0.82f, pink ? 0.32f : 0.60f, pink ? 0.45f : 0.12f };

	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s - cx;
			float py = ((float)y + 0.5f) / s - cy;
			float r = sqrtf(px * px + py * py) / radius;
			float angle = atan2f(py, px) - turn;
			// (five rays: the outline bulging out at each, a notch in its tip)
			float lobe = fabsf(cosf(2.5f * angle));
			float notch = 1.0f - 0.12f * powf(fabsf(cosf(5.0f * angle)), 8.0f) * smooth_step(0.6f, 1.0f, lobe);
			float edge = (0.62f + 0.38f * powf(lobe, 0.6f)) * notch;
			float coverage = clampf((edge - r) * radius * s + 0.5f, 0.0f, 1.0f);
			float color[3];

			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				float petal = (back ? back_white[k] : white[k]) * tone * (1.0f - 0.12f * smooth_step(0.6f, 1.0f, r / edge)) * (0.94f + 0.06f * lobe);
				float middle = 1.0f - smooth_step(0.34f, 0.47f, r);

				color[k] = back ? petal : mixf(petal, cream[k] * (0.85f + 0.3f * hash_unit((int)(px * 9000.0f), (int)(py * 9000.0f))), middle);
				color[k] = back ? color[k] : mixf(color[k], dots[k], middle * smooth_step(0.75f, 0.95f, hash_unit((int)(px * s * 0.7f), (int)(py * s * 0.7f))) * 0.6f);
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A yarrow (Achillea millefolium): part 0 its flat head from above, 1 from
// below, 2 a leaf. Its head: a corymb, a dozen and more tight clusters of
// tiny white five-rayed flowers with cream middles, gaps between them;
// from below the green stalks branching out to the clusters, the
// flowers' greener backs. Its leaf: a long narrow feather, its pairs of
// leaflets cut again into fine thread-like segments, gray-green
#define YARROW_MAX_CLUSTERS 40

static void draw_yarrow(canvas_t *canvas, random_t *random, int part, bool valerian)
{
	if (part == 2 && valerian)
	{
		// A valerian's leaf: a rachis up the picture, pairs of lance-shaped
		// toothed leaflets off it leaning to its tip, one at its tip
		float foot_y = canvas->tall - 0.02f;
		float tip_y = 0.04f;
		float length = foot_y - tip_y;
		int pairs = 6 + (int)(random_float(random) * 4.0f);
		float noise_x = random_range(random, 0.0f, 500.0f);
		float noise_y = random_range(random, 0.0f, 500.0f);
		const float rachis[3] = { 0.26f, 0.38f, 0.16f };

		paint_capsule(canvas, 0.5f, foot_y, 0.012f, 0.5f, tip_y + 0.2f, 0.006f, rachis);
		for (int i = 0; i < pairs; i++)
		{
			float t = 0.12f + 0.78f * (float)i / (float)pairs;
			float y = foot_y - length * t;
			float leaflet = (0.42f - 0.1f * t) * random_range(random, 0.9f, 1.1f);

			for (int side = -1; side <= 1; side += 2)
			{
				draw_rudbeckia_blade(canvas, 0.5f, y, (float)side * random_range(random, 0.85f, 1.05f), leaflet, leaflet * 0.13f, 0.4f,
					4 + (int)(random_float(random) * 3.0f), random_range(random, -0.02f, 0.02f), noise_x + (float)i * 3.0f + (float)side, noise_y);
			}
		}
		draw_rudbeckia_blade(canvas, 0.5f, tip_y + 0.36f, 0.0f, 0.34f, 0.05f, 0.4f, 5, 0.0f, noise_x + 50.0f, noise_y);
		return;
	}
	if (part == 2)
	{
		// The leaf: a rachis up the picture, bowed a little, leaflets in
		// pairs off it leaning to its tip, longest past its middle, each
		// cut into short segments off its own midrib
		float foot_y = canvas->tall - 0.02f;
		float tip_y = 0.04f;
		float length = foot_y - tip_y;
		float bend = random_range(random, -0.04f, 0.04f);
		int pairs = 30 + (int)(random_float(random) * 8.0f);
		const float green[3] = { 0.29f, 0.43f, 0.19f };
		const float rachis[3] = { 0.30f, 0.42f, 0.22f };

		for (int i = 0; i < pairs; i++)
		{
			float t = ((float)i + 0.5f) / (float)pairs;
			float y = foot_y - length * (0.04f + 0.95f * t);
			float x = 0.5f + bend * sinf(PI_F * t);
			// (short at its foot and at its tip)
			float leaflet = 0.3f * powf(sinf(PI_F * fminf(t * 1.08f, 1.0f)), 0.6f) * random_range(random, 0.85f, 1.1f) + 0.04f;

			for (int side = -1; side <= 1; side += 2)
			{
				float lean = random_range(random, 0.75f, 0.95f);
				float way_x = (float)side * sinf(lean);
				float way_y = -cosf(lean);
				int segments = 4 + (int)(leaflet * 30.0f);
				float tone = random_range(random, 0.9f, 1.1f);
				float shade[3];

				for (int k = 0; k < 3; k++)
				{
					shade[k] = green[k] * tone;
				}
				// (its midrib, then its segments in pairs off it)
				paint_capsule(canvas, x, y, 0.009f, x + way_x * leaflet, y + way_y * leaflet, 0.005f, shade);
				for (int j = 0; j < segments; j++)
				{
					float u = ((float)j + 0.7f) / ((float)segments + 0.5f);
					float bx = x + way_x * leaflet * u;
					float by = y + way_y * leaflet * u;
					float segment = (0.075f - 0.04f * u) * random_range(random, 0.8f, 1.15f);

					for (int sub = -1; sub <= 1; sub += 2)
					{
						float turn = lean * (float)side + (float)sub * random_range(random, 0.6f, 0.9f);
						float sx = sinf(turn);
						float sy = -cosf(turn);

						float segment_shade[3];

						for (int k = 0; k < 3; k++)
						{
							segment_shade[k] = shade[k] * random_range(random, 0.92f, 1.08f);
						}
						paint_capsule(canvas, bx, by, 0.008f, bx + sx * segment, by + sy * segment, 0.0045f, segment_shade);
					}
				}
			}
		}
		// The rachis over them
		for (int i = 0; i < 40; i++)
		{
			float t0 = (float)i / 40.0f;
			float t1 = (float)(i + 1) / 40.0f;

			paint_capsule(canvas, 0.5f + bend * sinf(PI_F * t0), foot_y - length * t0, 0.01f * (1.0f - 0.7f * t0), 0.5f + bend * sinf(PI_F * t1),
				foot_y - length * t1, 0.01f * (1.0f - 0.7f * t1), rachis);
		}
		return;
	}
	{
		// The head: clusters packed in a circle (none too close to the
		// next), each a tight dome of tiny flowers
		const float radius = 0.46f;
		// (a valerian's clusters looser, rounder, its flowers smaller)
		float spacing = valerian ? 0.95f : 0.82f;
		float cluster_x[YARROW_MAX_CLUSTERS];
		float cluster_y[YARROW_MAX_CLUSTERS];
		float cluster_r[YARROW_MAX_CLUSTERS];
		int clusters = 0;
		const float stalk[3] = { 0.32f, 0.44f, 0.22f };

		for (int attempt = 0; attempt < 3000 && clusters < YARROW_MAX_CLUSTERS; attempt++)
		{
			float r = sqrtf(random_float(random)) * (radius - 0.06f);
			float a = random_range(random, 0.0f, 2.0f * PI_F);
			float x = 0.5f + cosf(a) * r;
			float y = 0.5f + sinf(a) * r;
			float size = random_range(random, 0.045f, 0.095f);
			bool fits = true;

			for (int c = 0; c < clusters; c++)
			{
				float dx = cluster_x[c] - x;
				float dy = cluster_y[c] - y;

				if (sqrtf(dx * dx + dy * dy) < (cluster_r[c] + size) * spacing)
				{
					fits = false;
					break;
				}
			}
			if (fits)
			{
				cluster_x[clusters] = x;
				cluster_y[clusters] = y;
				cluster_r[clusters++] = size;
			}
		}
		if (part == 1)
		{
			// From below: the stalks, the center out to a few forks, the
			// forks out to the clusters
			int forks = 5;
			float fork_x[5];
			float fork_y[5];
			float turn = random_range(random, 0.0f, 2.0f * PI_F);

			for (int f = 0; f < forks; f++)
			{
				float a = turn + 2.0f * PI_F * (float)f / (float)forks + random_range(random, -0.3f, 0.3f);
				float r = radius * random_range(random, 0.3f, 0.42f);

				fork_x[f] = 0.5f + cosf(a) * r;
				fork_y[f] = 0.5f + sinf(a) * r;
				paint_capsule(canvas, 0.5f, 0.5f, 0.012f, fork_x[f], fork_y[f], 0.008f, stalk);
			}
			for (int c = 0; c < clusters; c++)
			{
				int nearest = 0;
				float best = 1e9f;

				for (int f = 0; f < forks; f++)
				{
					float dx = fork_x[f] - cluster_x[c];
					float dy = fork_y[f] - cluster_y[c];

					if (dx * dx + dy * dy < best)
					{
						best = dx * dx + dy * dy;
						nearest = f;
					}
				}
				paint_capsule(canvas, fork_x[nearest], fork_y[nearest], 0.007f, cluster_x[c], cluster_y[c], 0.005f, stalk);
			}
		}
		// The clusters' flowers (from below: their backs, under the stalks'
		// tips mostly, drawn first)
		for (int c = 0; c < clusters; c++)
		{
			int florets = 9 + (int)(cluster_r[c] * 140.0f);
			float floret_radius = cluster_r[c] * 0.34f;

			for (int n = florets - 1; n >= 0; n--)
			{
				// (spiraled in the cluster, the middle ones last: on top)
				float r = cluster_r[c] * 0.78f * sqrtf(((float)n + 0.5f) / (float)florets);
				float a = (float)n * 2.39996323f + (float)c;
				float x = cluster_x[c] + cosf(a) * r;
				float y = cluster_y[c] + sinf(a) * r;
				// (the dome: the outer ones a little darker)
				float tone = (1.0f - 0.12f * r / cluster_r[c]) * random_range(random, 0.94f, 1.04f);

				paint_yarrow_floret(canvas, x, y, floret_radius * random_range(random, 0.85f, 1.1f), random_range(random, 0.0f, 2.0f * PI_F), tone, part == 1,
					valerian);
			}
		}
	}
}

// --- Henbane ----------------------------------------------------------------------------

// A henbane (Hyoscyamus niger): part 0 its flower from above, 1 from below,
// 2 a leaf. Its flower: a shallow funnel of five broad round lobes, a
// dull creamy yellow netted all over with purple veins, the net denser and
// darker in to its throat, deep purple near black. From below: the
// corolla's back paler, its veins faint, the green hairy calyx in its
// middle, five pointed teeth. Its leaf: big, oblong, cut into a few pairs
// of coarse pointed lobes, gray-green, sticky with hairs, its veins pale,
// out to the lobes' points
// (belladonna: a deadly nightshade's instead: its bell's lobes a dull
// purple-brown, inside it paler, a yellowish green netted with purple
// down in its throat; outside purple-brown, its calyx a big green star;
// its leaf oval, whole, pointed)
static void draw_henbane(canvas_t *canvas, random_t *random, int part, bool belladonna)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2 && belladonna)
	{
		draw_rudbeckia_blade(canvas, 0.5f, canvas->tall - 0.02f, 0.0f, canvas->tall - 0.06f, random_range(random, 0.36f, 0.42f), random_range(random, 0.38f, 0.45f),
			0, random_range(random, -0.03f, 0.03f), noise_x, noise_y);
		return;
	}
	if (part == 2)
	{
		float tall = canvas->tall;
		float foot_y = tall - 0.02f;
		float tip_y = 0.04f;
		float length = foot_y - tip_y;
		int lobes = 4 + (int)(random_float(random) * 2.0f);
		float half_width = random_range(random, 0.4f, 0.46f);
		float lobe_shift = random_range(random, 0.0f, 0.3f);
		const float blade[3] = { 0.33f, 0.43f, 0.25f };
		const float vein_color[3] = { 0.56f, 0.62f, 0.44f };
		const float hair[3] = { 0.70f, 0.74f, 0.62f };

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / length;
				float side = px - 0.5f;
				float width;
				float lobe_phase;
				float lobe;
				float across;
				float coverage;
				float color[3];

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				// (oblong: narrowing to its foot, clasping wings there; a point)
				width = half_width * powf(sinf(PI_F * fminf(t * 0.95f + 0.05f, 1.0f)), 0.6f) * (1.0f - 0.25f * t);
				// (the lobes: each a point leaning to the tip, deep bays
				// between them, on each side at its own places)
				lobe_phase = t * (float)lobes + (side > 0.0f ? lobe_shift : 0.0f);
				lobe = lobe_phase - floorf(lobe_phase);
				// (0 at a lobe's point, out to the side, most in the bay
				// between two; its sides bulging, round)
				width *= 1.0f - 0.5f * smooth_step(0.06f, 0.25f, t) * (1.0f - smooth_step(0.85f, 0.97f, t))
					* powf(fabsf(2.0f * lobe - 1.0f), 1.15f);
				across = side / fmaxf(width, 1e-5f);
				coverage = clampf((width - fabsf(side)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					// The veins: the midrib, one out to each lobe's point
					float midrib = 1.0f - smooth_step(0.012f, 0.04f, fabsf(across));
					float out_phase = (t - fabsf(side) * 0.35f) * (float)lobes + (side > 0.0f ? lobe_shift : 0.0f) - 0.5f;
					float vein = (1.0f - smooth_step(0.0f, 0.05f, fabsf(out_phase - roundf(out_phase)))) * smooth_step(0.05f, 0.15f, fabsf(across)) * 0.8f;
					float fine = (1.0f - smooth_step(0.0f, 0.12f, fabsf(fractal_noise(noise_x + px * 18.0f, noise_y + py * 18.0f, 3) - 0.5f) * 4.0f)) * 0.25f;
					float hairs = smooth_step(0.7f, 0.88f, value_noise(noise_x + px * 1000.0f, noise_y + py * 1000.0f));
					float mottle = fractal_noise(noise_x + px * 25.0f, noise_y + py * 25.0f, 3);

					for (int k = 0; k < 3; k++)
					{
						float c = blade[k] * (0.85f + 0.3f * mottle);

						c = mixf(c, vein_color[k], fmaxf(fmaxf(midrib, vein), fine));
						c *= 1.0f - 0.15f * smooth_step(0.8f, 1.0f, fabsf(across));
						c = mixf(c, hair[k], hairs * 0.4f + 0.15f * smooth_step(0.85f, 1.0f, fabsf(across)));
						color[k] = c;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		const float radius = 0.47f;
		float turn = random_range(random, 0.0f, 2.0f * PI_F);
		const float cream[3] = { belladonna ? 0.40f : 0.90f, belladonna ? 0.20f : 0.84f, belladonna ? 0.26f : 0.56f };
		const float cream_back[3] = { belladonna ? 0.36f : 0.86f, belladonna ? 0.20f : 0.84f, belladonna ? 0.24f : 0.62f };
		const float vein_color[3] = { belladonna ? 0.30f : 0.40f, belladonna ? 0.08f : 0.12f, belladonna ? 0.20f : 0.30f };
		const float throat[3] = { belladonna ? 0.62f : 0.16f, belladonna ? 0.58f : 0.04f, belladonna ? 0.30f : 0.10f };
		const float calyx[3] = { 0.30f, 0.42f, 0.20f };
		const float anther[3] = { 0.62f, 0.45f, 0.62f };

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float angle = atan2f(dy, dx) - turn;
				// (five broad round lobes, shallow bays between them)
				float lobe = fabsf(cosf(2.5f * angle));
				float edge = radius * (0.84f + 0.16f * powf(lobe, 0.45f)) * (1.0f + 0.03f * (value_noise(noise_x + angle * 3.0f, noise_y) - 0.5f));
				float coverage = clampf((edge - r) * s + 0.5f, 0.0f, 1.0f);
				float out = r / radius;
				float color[3];

				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					// The veins: many out from the throat, branching, joined
					// across by a finer net
					float wobble = (fractal_noise(noise_x + dx * 10.0f, noise_y + dy * 10.0f, 3) - 0.5f) * 0.18f;
					float rays = 1.0f - smooth_step(0.05f, 0.3f + 0.15f * out, fabsf(sinf((angle + wobble) * 16.0f)));
					float branch = 1.0f - smooth_step(0.04f, 0.22f, fabsf(sinf((angle + wobble * 1.3f) * 32.0f)));
					// (the net across: rings wavering between the veins)
					float cross = 1.0f - smooth_step(0.05f, 0.25f, fabsf(sinf((out + wobble * 0.3f) * 55.0f + sinf(angle * 16.0f) * 1.5f)));
					float net = fmaxf(fmaxf(rays, branch * smooth_step(0.35f, 0.6f, out) * 0.85f), cross * 0.6f * smooth_step(0.25f, 0.4f, out));
					// (denser, darker in; out at the rim the cream through)
					float strength = 0.95f - 0.55f * smooth_step(0.3f, 0.95f, out);
					float throat_share = belladonna ? 0.85f * (1.0f - smooth_step(0.25f, 0.65f, out + wobble * 0.15f))
						: 1.0f - smooth_step(0.18f, 0.36f, out + wobble * 0.15f);

					for (int k = 0; k < 3; k++)
					{
						if (part == 0)
						{
							float c = cream[k] * (0.92f + 0.12f * value_noise(noise_x + dx * 80.0f, noise_y + dy * 80.0f));

							if (belladonna)
							{
								// (the throat pale, its veins over it)
								c = mixf(c, throat[k], throat_share);
								c = mixf(c, vein_color[k], net * strength * (0.3f + 0.6f * throat_share));
							}
							else
							{
								c = mixf(c, vein_color[k], net * strength);
								c = mixf(c, throat[k], throat_share);
							}
							c *= 1.0f - 0.12f * smooth_step(0.85f, 1.0f, out / (edge / radius));
							color[k] = c;
						}
						else
						{
							float c = cream_back[k] * (0.92f + 0.1f * value_noise(noise_x + dx * 80.0f, noise_y + dy * 80.0f));

							c = mixf(c, vein_color[k] * 1.4f, net * strength * 0.3f);
							color[k] = c;
						}
					}
					// (the anthers round the throat, pale violet)
					if (part == 0)
					{
						for (int n = 0; n < 5; n++)
						{
							float a = turn + 2.0f * PI_F * ((float)n + 0.5f) / 5.0f;
							float ax = cosf(a) * radius * 0.2f - dx;
							float ay = sinf(a) * radius * 0.2f - dy;
							float dot_coverage = clampf((radius * 0.025f - sqrtf(ax * ax + ay * ay)) * s + 0.5f, 0.0f, 1.0f) * 0.8f;

							for (int k = 0; k < 3; k++)
							{
								color[k] = mixf(color[k], anther[k], dot_coverage);
							}
						}
					}
					else
					{
						// The calyx: a hairy green star of five teeth
						float tooth = fabsf(cosf(2.5f * (angle + 0.63f)));
						float calyx_edge = radius * (belladonna ? 0.3f + 0.42f * powf(tooth, 3.0f) : 0.28f + 0.2f * powf(tooth, 6.0f));
						float calyx_coverage = clampf((calyx_edge - r) * s + 0.5f, 0.0f, 1.0f);
						float hairs = smooth_step(0.7f, 0.9f, value_noise(noise_x + dx * 600.0f, noise_y + dy * 600.0f));

						for (int k = 0; k < 3; k++)
						{
							float g = calyx[k] * (0.85f + 0.25f * out / 0.5f);

							g = mixf(g, 0.7f, hairs * 0.3f);
							color[k] = mixf(color[k], g, calyx_coverage);
						}
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- Mullein ----------------------------------------------------------------------------

// A mullein (Verbascum thapsus): part 0 its flower from above, 1 from below,
// 2 a leaf. Its flower: flat, five broad round petals (the lower three a
// little bigger), a clear lemon yellow, a little deeper in its middle; its
// five stamens there, the upper three furred with white-yellow wool, the
// anthers orange, the green style between them. From below: the petals'
// backs paler, a small woolly gray-green calyx of five pointed teeth. Its
// leaf: big, oblong, a blunt point, its rim finely scalloped, gray-green
// and thick with felt (a pale bloom over it, paler at its rim), its midrib
// broad and pale, a net of sunk veins
static void draw_mullein(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2)
	{
		float tall = canvas->tall;
		float foot_y = tall - 0.02f;
		float tip_y = 0.03f;
		float length = foot_y - tip_y;
		float half_width = random_range(random, 0.42f, 0.47f);
		float widest = random_range(random, 0.4f, 0.5f);
		int scallops = 22 + (int)(random_float(random) * 8.0f);
		const float blade[3] = { 0.33f, 0.44f, 0.26f };
		const float felt[3] = { 0.68f, 0.72f, 0.62f };
		const float vein_color[3] = { 0.62f, 0.67f, 0.52f };

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / length;
				float side = px - 0.5f;
				float width;
				float across;
				float coverage;
				float color[3];

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				// (oblong: narrowing slowly to its foot, a winged stalk; its
				// widest at widest, a blunt point)
				if (t < widest)
				{
					float a = t / widest;

					width = half_width * (0.08f + 0.92f * powf(sinf(0.5f * PI_F * a), 0.8f));
				}
				else
				{
					float a = (t - widest) / (1.0f - widest);

					width = half_width * powf(fmaxf(1.0f - a * a, 0.0f), 0.62f);
				}
				// (scalloped: shallow round bays along its rim)
				{
					float phase = t * (float)scallops + (side > 0.0f ? 0.37f : 0.0f);
					float bay = phase - floorf(phase);

					width *= 1.0f - 0.035f * (1.0f - sqrtf(fmaxf(1.0f - powf(2.0f * bay - 1.0f, 2.0f), 0.0f))) * smooth_step(0.08f, 0.2f, t);
				}
				across = side / fmaxf(width, 1e-5f);
				coverage = clampf((width - fabsf(side)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					// The veins: the broad midrib, side veins curving up to the
					// tip, a net between them, all sunk into the felt
					float midrib = 1.0f - smooth_step(0.025f, 0.07f, fabsf(across));
					float rise = (t - powf(fabsf(across), 1.3f) * 0.22f) * 9.0f;
					float side_vein = (1.0f - smooth_step(0.0f, 0.07f, fabsf(rise - roundf(rise)))) * smooth_step(0.06f, 0.16f, fabsf(across))
						* (1.0f - smooth_step(0.75f, 0.95f, fabsf(across)));
					float net = (1.0f - smooth_step(0.0f, 0.1f, fabsf(fractal_noise(noise_x + px * 22.0f, noise_y + py * 22.0f, 3) - 0.5f) * 4.0f)) * 0.3f;
					float wool = value_noise(noise_x + px * 700.0f, noise_y + py * 700.0f);
					float mottle = fractal_noise(noise_x + px * 18.0f, noise_y + py * 18.0f, 3);
					// (the felt thicker towards its rim, lifting off it)
					float bloom = 0.32f + 0.15f * mottle + 0.25f * smooth_step(0.75f, 1.0f, fabsf(across)) + 0.12f * (wool - 0.5f);

					for (int k = 0; k < 3; k++)
					{
						float c = blade[k] * (0.85f + 0.3f * mottle);

						c = mixf(c, felt[k], clampf(bloom, 0.0f, 1.0f));
						// (the side veins sunk: a pale line in a darker groove)
						c *= 1.0f - 0.2f * side_vein - 0.12f * net;
						c = mixf(c, vein_color[k], fmaxf(midrib * 0.85f, side_vein * 0.35f));
						color[k] = c;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		const float radius = 0.47f;
		// (the flower's upper side, its three woolly stamens, towards the
		// picture's top)
		float turn = -0.5f * PI_F + random_range(random, -0.15f, 0.15f);
		const float yellow[3] = { 0.98f, 0.84f, 0.18f };
		const float deep[3] = { 0.96f, 0.70f, 0.10f };
		const float back[3] = { 0.92f, 0.84f, 0.42f };
		const float calyx[3] = { 0.48f, 0.54f, 0.38f };
		const float wool[3] = { 0.98f, 0.95f, 0.78f };
		const float anther[3] = { 0.92f, 0.45f, 0.08f };
		const float style[3] = { 0.40f, 0.55f, 0.18f };
		float petal_size[5];

		for (int n = 0; n < 5; n++)
		{
			// (petal 0 at the top; the lower three, 2, 3 and 1/4 between,
			// bigger)
			float low = 0.5f - 0.5f * cosf(2.0f * PI_F * (float)n / 5.0f);

			petal_size[n] = (0.86f + 0.14f * low) * random_range(random, 0.96f, 1.03f);
		}
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float angle = atan2f(dy, dx) - turn;
				float sector = angle * 5.0f / (2.0f * PI_F);
				int petal = ((int)floorf(sector + 0.5f) % 5 + 5) % 5;
				float in_petal = sector - roundf(sector);
				// (each petal round: its edge out far across its middle,
				// sharp narrow bays where two overlap)
				float lobe = cosf(in_petal * PI_F);
				float edge = radius * petal_size[petal] * (0.66f + 0.34f * powf(fmaxf(lobe, 0.0f), 0.3f))
					* (1.0f + 0.025f * (value_noise(noise_x + angle * 4.0f, noise_y) - 0.5f));
				float coverage = clampf((edge - r) * s + 0.5f, 0.0f, 1.0f);
				float out = r / radius;
				float color[3];

				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					// Fine veins out along each petal, faint
					float wobble = (fractal_noise(noise_x + dx * 9.0f, noise_y + dy * 9.0f, 3) - 0.5f) * 0.12f;
					float veins = (1.0f - smooth_step(0.1f, 0.5f, fabsf(sinf((angle + wobble) * 30.0f)))) * smooth_step(0.15f, 0.4f, out) * 0.12f;
					// (the line between two overlapping petals, a little
					// shadow)
					float seam = (1.0f - smooth_step(0.0f, 0.05f, fabsf(in_petal) > 0.45f ? 0.5f - fabsf(in_petal) : 1.0f)) * smooth_step(0.2f, 0.4f, out) * 0.25f;
					float grain = value_noise(noise_x + dx * 90.0f, noise_y + dy * 90.0f);

					for (int k = 0; k < 3; k++)
					{
						float c;

						if (part == 0)
						{
							c = mixf(deep[k], yellow[k], smooth_step(0.1f, 0.45f, out));
							c *= 0.95f + 0.08f * grain;
							c *= 1.0f - veins - seam;
							c *= 1.0f - 0.08f * smooth_step(0.85f, 1.0f, out / (edge / radius));
						}
						else
						{
							c = back[k] * (0.92f + 0.08f * grain) * (1.0f - 0.6f * veins - 0.5f * seam);
						}
						color[k] = c;
					}
				}
				if (part == 0)
				{
					// The style in the middle, a green stub
					float style_coverage = clampf((radius * 0.035f - r) * s + 0.5f, 0.0f, 1.0f);

					// The stamens: three short ones up, furred, two longer
					// ones down, bare; an orange anther at each one's end
					for (int n = 0; n < 5; n++)
					{
						bool woolly = n == 0 || n == 1 || n == 4;
						float a = turn + 2.0f * PI_F * (float)n / 5.0f + (n == 2 ? 0.25f : (n == 3 ? -0.25f : 0.0f));
						float reach = radius * (woolly ? 0.2f : 0.28f);
						float ax = cosf(a);
						float ay = sinf(a);
						// (along the filament from the middle, how far)
						float u = dx * ax + dy * ay;
						float v = -dx * ay + dy * ax;
						float on_filament = u > radius * 0.03f && u < reach ? 1.0f : 0.0f;
						float filament_width = woolly ? radius * (0.07f + 0.03f * value_noise(noise_x + u * 400.0f, noise_y + (float)n * 7.0f)) : radius * 0.012f;
						float filament = on_filament * clampf((filament_width - fabsf(v)) * s + 0.5f, 0.0f, 1.0f);
						float hx = dx - ax * reach;
						float hy = dy - ay * reach;
						float anther_coverage = clampf((radius * 0.045f - sqrtf(hx * hx * 0.6f + hy * hy * 0.6f + 0.0f)) * s + 0.5f, 0.0f, 1.0f);

						if (woolly)
						{
							// (the wool: fine, fluffy, broken)
							filament *= 0.55f + 0.45f * smooth_step(0.3f, 0.7f, value_noise(noise_x + dx * 900.0f, noise_y + dy * 900.0f));
						}
						for (int k = 0; k < 3; k++)
						{
							color[k] = mixf(color[k], woolly ? wool[k] : style[k] * 1.6f, filament * 0.9f);
							color[k] = mixf(color[k], anther[k] * (0.85f + 0.2f * value_noise(noise_x + dx * 300.0f, noise_y + dy * 300.0f)), anther_coverage);
						}
					}
					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], style[k], style_coverage);
					}
				}
				else
				{
					// The calyx: small, woolly, gray-green, five pointed teeth
					float tooth = fabsf(cosf(2.5f * (angle + 0.63f)));
					float calyx_edge = radius * (0.17f + 0.13f * powf(tooth, 4.0f));
					float calyx_coverage = clampf((calyx_edge - r) * s + 0.5f, 0.0f, 1.0f);
					float hairs = smooth_step(0.55f, 0.85f, value_noise(noise_x + dx * 600.0f, noise_y + dy * 600.0f));

					for (int k = 0; k < 3; k++)
					{
						float g = calyx[k] * (0.85f + 0.3f * out / 0.3f);

						g = mixf(g, 0.78f, hairs * 0.4f);
						color[k] = mixf(color[k], g, calyx_coverage);
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- Cattail -----------------------------------------------------------------------------

// A cattail (Typha latifolia): part 0 its leaf, 1 its spike's skin, 2 its
// male spike. Its leaf: a long flat strap, as wide all along, a slow point
// at its tip, gray-green, fine parallel veins, its tip a little dry and
// brown. Its spike's skin (the round fruit wraps it, fruit_shape = rod):
// dense dark brown velvet, a fine fuzz of paler hairs over it, the whole
// picture. Its male spike (crossed cards over the brown one): a thin
// stalk up the middle, a slim tuft of golden-tan pollen flowers round it,
// fuzzy, thinning to the tip
static void draw_cattail(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float coverage = 1.0f;
			float color[3];

			if (part == 0)
			{
				const float green[3] = { 0.34f, 0.46f, 0.24f };
				const float dry[3] = { 0.55f, 0.46f, 0.28f };
				const float pale[3] = { 0.80f, 0.82f, 0.60f };
				const float vein_color[3] = { 0.44f, 0.56f, 0.32f };
				float foot_y = canvas->tall - 0.01f;
				float t = (foot_y - py) / (canvas->tall - 0.02f);
				float width;
				float across;

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				// (as wide all along, a little narrower at its foot, a long
				// slow point over its last tenth)
				width = 0.16f * (0.85f + 0.15f * smooth_step(0.0f, 0.1f, t)) * powf(fmaxf(1.0f - smooth_step(0.86f, 1.0f, t), 0.0f), 0.7f);
				width = fmaxf(width, 0.0f);
				across = (px - 0.5f) / fmaxf(width, 1e-5f);
				coverage = clampf((width - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					float veins = 1.0f - smooth_step(0.15f, 0.45f, fabsf(sinf(across * 5.0f * PI_F)));
					float mottle = fractal_noise(noise_x + px * 4.0f, noise_y + py * 1.5f, 3);
					float streak = value_noise(noise_x + px * 30.0f, noise_y + py * 0.8f);
					// (dry at its tip: browner up from 0.9, unevenly)
					float dried = smooth_step(0.88f, 0.99f, t + 0.05f * (mottle - 0.5f));

					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.85f + 0.25f * mottle + 0.08f * (streak - 0.5f));

						c = mixf(c, vein_color[k], veins * 0.35f);
						// (its rim a hair paler, its middle a shallow fold)
						c *= 1.0f - 0.08f * (1.0f - smooth_step(0.0f, 0.2f, fabsf(across)));
						c = mixf(c, dry[k] * (0.9f + 0.2f * mottle), dried);
						// (paler at its foot: out of the water, the sheath a
						// whitish yellow-green, fading up its first third)
						c = mixf(c, pale[k] * (0.92f + 0.12f * streak), 0.95f * (1.0f - smooth_step(0.04f, 0.3f, t + 0.04f * (mottle - 0.5f))));
						color[k] = c;
					}
				}
			}
			else if (part == 1)
			{
				const float brown[3] = { 0.44f, 0.28f, 0.16f };
				const float fuzz[3] = { 0.52f, 0.40f, 0.28f };
				float velvet = fractal_noise(noise_x + px * 40.0f, noise_y + py * 40.0f, 4);
				float hairs = smooth_step(0.62f, 0.9f, value_noise(noise_x + px * 260.0f, noise_y + py * 260.0f));
				float patch = fractal_noise(noise_x + px * 6.0f, noise_y + py * 3.0f, 3);

				for (int k = 0; k < 3; k++)
				{
					float c = brown[k] * (0.75f + 0.45f * velvet) * (0.9f + 0.2f * patch);

					color[k] = mixf(c, fuzz[k], hairs * 0.45f);
				}
			}
			else
			{
				const float pollen[3] = { 0.78f, 0.64f, 0.36f };
				const float stem[3] = { 0.42f, 0.46f, 0.26f };
				float foot_y = canvas->tall;
				float t = (foot_y - py) / canvas->tall;
				float side = fabsf(px - 0.5f);
				// (the tuft: from just over its foot to near its top, a ragged
				// outline, thinner at its tip)
				float ragged = value_noise(noise_x + py * 30.0f, noise_y + (px > 0.5f ? 3.0f : 0.0f));
				float tuft = 0.34f * smooth_step(0.0f, 0.06f, t) * (1.0f - smooth_step(0.75f, 0.98f, t) * 0.8f) * (0.75f + 0.35f * ragged);
				float fluff = smooth_step(0.3f, 0.75f, value_noise(noise_x + px * 160.0f, noise_y + py * 160.0f));
				float tuft_coverage = clampf((tuft - side) * s + 0.5f, 0.0f, 1.0f) * (0.55f + 0.45f * fluff + 0.4f * (1.0f - side / fmaxf(tuft, 1e-4f)));
				float stem_coverage = t > 0.0f && t < 1.0f ? clampf((0.05f - side) * s + 0.5f, 0.0f, 1.0f) : 0.0f;

				tuft_coverage = clampf(tuft_coverage, 0.0f, 1.0f);
				coverage = fmaxf(tuft_coverage, stem_coverage);
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = pollen[k] * (0.75f + 0.4f * fluff) * (0.85f + 0.15f * (1.0f - side / 0.4f));

					color[k] = mixf(stem[k], c, tuft_coverage);
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// --- Water lily -------------------------------------------------------------------------

// A white water lily (Nymphaea alba): part 0 its flower from above (the
// inside of its bowl: rings of white pointed petals, the inner ones
// smaller, a cream flush at their feet, a yellow-orange crowd of stamens
// in the middle), 1 from below (its outside: four broad olive sepals,
// flushed red-brown at their rims, white petals' tips between them), 2 its
// pad (round, a narrow slit from its rim to its middle at the picture's
// foot, dark glossy green, veins out from the middle, a thin red-brown rim)
static float lily_petal(float dx, float dy, float angle, float start, float length, float width, float *along)
{
	float ax = cosf(angle);
	float ay = sinf(angle);
	float u = (dx * ax + dy * ay - start) / length;
	float v = -dx * ay + dy * ax;
	float half;

	*along = u;
	if (u <= 0.0f || u >= 1.0f)
	{
		return -1.0f;
	}
	// (broadest past its middle, a blunt point)
	half = width * powf(sinf(PI_F * powf(u, 0.8f)), 0.75f);
	return half - fabsf(v);
}

static void draw_water_lily(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2)
	{
		const float green[3] = { 0.16f, 0.30f, 0.10f };
		const float vein_color[3] = { 0.26f, 0.40f, 0.16f };
		const float rim_color[3] = { 0.40f, 0.18f, 0.12f };
		const float radius = 0.48f;
		float slit = random_range(random, 0.035f, 0.06f);

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				// (from straight down, the slit's way, round)
				float from_slit = atan2f(fabsf(dx), dy);
				float edge = radius * (1.0f + 0.015f * (value_noise(noise_x + atan2f(dy, dx) * 5.0f, noise_y) - 0.5f));
				float coverage = clampf((edge - r) * s + 0.5f, 0.0f, 1.0f);
				float out = r / radius;
				float color[3];

				// The slit: a narrow wedge down from the middle, its lobes'
				// tips a little round
				if (dy > 0.0f)
				{
					float gap = slit * out;

					coverage *= clampf((fabsf(dx) - gap) * s + 0.5f, 0.0f, 1.0f);
				}
				(void)from_slit;
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					float angle = atan2f(dy, dx);
					float wobble = (fractal_noise(noise_x + dx * 6.0f, noise_y + dy * 6.0f, 3) - 0.5f) * 0.12f;
					// Veins out from the middle, forking: more of them
					// farther out
					float veins = (1.0f - smooth_step(0.0f, 0.35f, fabsf(sinf((angle + wobble) * (out < 0.5f ? 11.0f : 22.0f))))) * smooth_step(0.05f, 0.2f, out) * 0.6f;
					float mottle = fractal_noise(noise_x + dx * 9.0f, noise_y + dy * 9.0f, 4);
					// (its gloss: a broad pale sheen, the water's light)
					float sheen = smooth_step(0.5f, 0.85f, fractal_noise(noise_x + 40.0f + dx * 2.5f, noise_y + dy * 2.5f, 2)) * 0.12f;
					float rim = smooth_step(0.93f, 0.99f, out);
					// (a yellowed patch here and there)
					float old = smooth_step(0.68f, 0.8f, fractal_noise(noise_x + 90.0f + dx * 4.0f, noise_y + dy * 4.0f, 3)) * 0.3f;

					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.8f + 0.45f * mottle);
						const float yellowed[3] = { 0.45f, 0.42f, 0.16f };

						c = mixf(c, vein_color[k], veins * 0.5f);
						c = mixf(c, yellowed[k], old);
						c = mixf(c, 0.75f, sheen);
						c = mixf(c, rim_color[k], rim * 0.8f);
						color[k] = c;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		// The petals in rings, outer first (the inner ones over them)
		enum { RINGS = 4 };
		const int counts[RINGS] = { 12, 10, 9, 7 };
		const float lengths[RINGS] = { 0.40f, 0.34f, 0.27f, 0.19f };
		const float widths[RINGS] = { 0.085f, 0.075f, 0.06f, 0.05f };
		float turns[RINGS];
		const float white[3] = { 0.97f, 0.97f, 0.94f };
		const float cream[3] = { 0.94f, 0.90f, 0.70f };
		const float sepal[3] = { 0.34f, 0.40f, 0.18f };
		const float sepal_rim[3] = { 0.48f, 0.24f, 0.16f };
		const float stamen[3] = { 0.98f, 0.76f, 0.14f };
		const float stigma[3] = { 0.95f, 0.62f, 0.10f };
		float sepal_turn = random_range(random, 0.0f, 2.0f * PI_F);

		for (int ring = 0; ring < RINGS; ring++)
		{
			turns[ring] = random_range(random, 0.0f, 2.0f * PI_F);
		}
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float coverage = 0.0f;
				float color[3] = { 0.0f, 0.0f, 0.0f };
				int first_ring = part == 0 ? 0 : 0;

				// From below: the sepals under all (drawn last, over the
				// petals' backs), only the outer ring's petals show past
				for (int ring = first_ring; ring < (part == 0 ? RINGS : 1); ring++)
				{
					for (int n = 0; n < counts[ring]; n++)
					{
						float angle = turns[ring] + 2.0f * PI_F * ((float)n + 0.5f * (float)(ring & 1)) / (float)counts[ring];
						float along;
						float length = lengths[ring] * (0.94f + 0.12f * value_noise(noise_x + (float)(ring * 20 + n), noise_y));
						float inside = lily_petal(dx, dy, angle, 0.03f, length, widths[ring], &along);
						float petal_coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);

						if (petal_coverage <= 0.0f)
						{
							continue;
						}
						{
							// (each petal: a shadow along its rim where the
							// ones over it cast one, fine veins along it,
							// cream at its foot)
							float edge_shade = 1.0f - 0.18f * (1.0f - smooth_step(0.0f, 0.02f, inside));
							float veins = (1.0f - smooth_step(0.1f, 0.5f, fabsf(sinf((atan2f(dy, dx) - angle) * 90.0f)))) * 0.04f;
							float ring_shade = 1.0f - 0.05f * (float)(RINGS - 1 - ring);

							for (int k = 0; k < 3; k++)
							{
								float c = mixf(cream[k], white[k], smooth_step(0.0f, 0.45f, along));

								if (part == 1)
								{
									// (their backs: a faint green flush)
									c = mixf(c, 0.85f * sepal[k] + 0.5f, 0.15f);
								}
								c *= edge_shade * ring_shade * (1.0f - veins);
								color[k] = mixf(color[k], c, petal_coverage);
							}
							coverage = coverage + petal_coverage * (1.0f - coverage);
						}
					}
				}
				if (part == 1)
				{
					for (int n = 0; n < 4; n++)
					{
						float angle = sepal_turn + 0.5f * PI_F * (float)n;
						float along;
						float inside = lily_petal(dx, dy, angle, 0.02f, 0.38f, 0.11f, &along);
						float sepal_coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);

						if (sepal_coverage <= 0.0f)
						{
							continue;
						}
						for (int k = 0; k < 3; k++)
						{
							float mottle = fractal_noise(noise_x + dx * 14.0f, noise_y + dy * 14.0f, 3);
							float c = sepal[k] * (0.8f + 0.4f * mottle);

							c = mixf(c, sepal_rim[k], (1.0f - smooth_step(0.0f, 0.03f, inside)) * 0.8f + 0.3f * smooth_step(0.7f, 1.0f, along));
							color[k] = mixf(color[k], c, sepal_coverage);
						}
						coverage = coverage + sepal_coverage * (1.0f - coverage);
					}
					{
						// The stalk's foot in the middle
						float foot = clampf((0.035f - r) * s + 0.5f, 0.0f, 1.0f);

						for (int k = 0; k < 3; k++)
						{
							color[k] = mixf(color[k], sepal[k] * 0.9f, foot);
						}
						coverage = coverage + foot * (1.0f - coverage);
					}
				}
				else
				{
					// The stamens: a crowd of yellow-orange strands round the
					// stigma's disc, their tips paler
					float strands = smooth_step(0.3f, 0.7f, value_noise(noise_x + atan2f(dy, dx) * 40.0f, noise_y + r * 30.0f));
					float crowd = clampf((0.11f + 0.01f * strands - r) * s + 0.5f, 0.0f, 1.0f);
					float disc = clampf((0.04f - r) * s + 0.5f, 0.0f, 1.0f);

					for (int k = 0; k < 3; k++)
					{
						float c = stamen[k] * (0.8f + 0.25f * strands) * (0.85f + 0.15f * r / 0.11f);

						color[k] = mixf(color[k], c, crowd);
						color[k] = mixf(color[k], stigma[k] * (0.9f + 0.1f * strands), disc);
					}
					coverage = coverage + crowd * (1.0f - coverage);
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					// (color was mixed over black: over the coverage)
					float c = color[k] / fmaxf(coverage, 1e-4f);

					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- Lotus ------------------------------------------------------------------------------

// A sacred lotus (Nelumbo nucifera): part 0 its flower from above (the
// inside of its bowl: rings of broad pink petals, white flushed to their
// feet, a deeper pink at their tips, fine veins along them; in the middle
// the flat yellow-green seed head, its holes, ringed by golden stamens),
// 1 from below (the outer petals' backs, their veins darker, small green
// sepals at the foot), 2 its leaf (round, whole, its stalk under its
// middle: blue-green and waxy, a pale spot in its middle, veins out from
// it forking to the rim, the rim a little paler)
static void draw_lotus(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2)
	{
		const float green[3] = { 0.20f, 0.42f, 0.17f };
		const float waxy[3] = { 0.40f, 0.58f, 0.38f };
		const float vein_color[3] = { 0.42f, 0.60f, 0.30f };
		const float radius = 0.48f;

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float angle = atan2f(dy, dx);
				float edge = radius * (1.0f + 0.02f * (value_noise(noise_x + angle * 6.0f, noise_y) - 0.5f));
				float coverage = clampf((edge - r) * s + 0.5f, 0.0f, 1.0f);
				float out = r / radius;
				float color[3];

				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					float wobble = (fractal_noise(noise_x + dx * 5.0f, noise_y + dy * 5.0f, 3) - 0.5f) * 0.1f;
					// (some 20 main veins out from the middle, each forking
					// twice on its way out)
					float main_veins = 1.0f - smooth_step(0.0f, 0.06f, fabsf(sinf((angle + wobble) * 10.0f)));
					float forks = (1.0f - smooth_step(0.0f, 0.1f, fabsf(sinf((angle + wobble) * 20.0f)))) * smooth_step(0.35f, 0.5f, out)
						+ (1.0f - smooth_step(0.0f, 0.15f, fabsf(sinf((angle + wobble) * 40.0f)))) * smooth_step(0.7f, 0.85f, out) * 0.6f;
					float veins = fminf(main_veins + forks * 0.7f, 1.0f) * smooth_step(0.06f, 0.14f, out) * 0.55f;
					float mottle = fractal_noise(noise_x + dx * 8.0f, noise_y + dy * 8.0f, 4);
					float bloom = 0.12f + 0.2f * fractal_noise(noise_x + 30.0f + dx * 3.0f, noise_y + dy * 3.0f, 3);
					float spot = 1.0f - smooth_step(0.03f, 0.09f, r);
					float rim = smooth_step(0.9f, 0.99f, out) * 0.4f;

					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.82f + 0.35f * mottle);

						c = mixf(c, waxy[k], bloom);
						c = mixf(c, vein_color[k], veins);
						c = mixf(c, 0.78f * waxy[k] + 0.15f, fmaxf(spot * 0.8f, rim));
						color[k] = c;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		enum { RINGS = 3 };
		const int counts[RINGS] = { 8, 7, 6 };
		const float lengths[RINGS] = { 0.44f, 0.38f, 0.30f };
		const float widths[RINGS] = { 0.15f, 0.13f, 0.11f };
		float turns[RINGS];
		const float pink[3] = { 0.93f, 0.48f, 0.66f };
		const float white[3] = { 0.98f, 0.92f, 0.93f };
		const float sepal[3] = { 0.34f, 0.46f, 0.22f };
		const float pod[3] = { 0.80f, 0.82f, 0.36f };
		const float stamen[3] = { 0.98f, 0.80f, 0.22f };

		for (int ring = 0; ring < RINGS; ring++)
		{
			turns[ring] = random_range(random, 0.0f, 2.0f * PI_F);
		}
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float coverage = 0.0f;
				float color[3] = { 0.0f, 0.0f, 0.0f };

				for (int ring = 0; ring < (part == 0 ? RINGS : 2); ring++)
				{
					for (int n = 0; n < counts[ring]; n++)
					{
						float angle = turns[ring] + 2.0f * PI_F * ((float)n + 0.5f * (float)(ring & 1)) / (float)counts[ring];
						float along;
						float length = lengths[ring] * (0.93f + 0.12f * value_noise(noise_x + (float)(ring * 20 + n), noise_y));
						float inside = lily_petal(dx, dy, angle, 0.02f, length, widths[ring], &along);
						float petal_coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);

						if (petal_coverage <= 0.0f)
						{
							continue;
						}
						{
							float edge_shade = 1.0f - 0.2f * (1.0f - smooth_step(0.0f, 0.025f, inside));
							float veins = (1.0f - smooth_step(0.1f, 0.5f, fabsf(sinf((atan2f(dy, dx) - angle) * 70.0f)))) * smooth_step(0.1f, 0.4f, along);
							float ring_shade = 1.0f - 0.06f * (float)(RINGS - 1 - ring);
							// (pink deepest at the tip, white towards the foot)
							float blush = smooth_step(0.15f, 0.95f, along) * (part == 0 ? 1.0f : 0.8f);

							for (int k = 0; k < 3; k++)
							{
								float c = mixf(white[k], pink[k], blush);

								c *= 1.0f - veins * (part == 0 ? 0.06f : 0.14f);
								c *= edge_shade * ring_shade;
								color[k] = mixf(color[k], c, petal_coverage);
							}
							coverage = coverage + petal_coverage * (1.0f - coverage);
						}
					}
				}
				if (part == 1)
				{
					// Small green sepals at the foot, and the stalk's
					for (int n = 0; n < 4; n++)
					{
						float along;
						float inside = lily_petal(dx, dy, turns[0] + 0.4f + 0.5f * PI_F * (float)n, 0.01f, 0.12f, 0.05f, &along);
						float sepal_coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);

						for (int k = 0; k < 3; k++)
						{
							color[k] = mixf(color[k], sepal[k] * (0.85f + 0.3f * along), sepal_coverage);
						}
						coverage = coverage + sepal_coverage * (1.0f - coverage);
					}
				}
				else
				{
					// The seed head: flat, yellow-green, its holes in rings;
					// golden stamens round it
					float stamens = clampf((0.13f - r) * s + 0.5f, 0.0f, 1.0f)
						* (0.6f + 0.4f * smooth_step(0.3f, 0.7f, value_noise(noise_x + atan2f(dy, dx) * 50.0f, noise_y + r * 20.0f)));
					float head = clampf((0.075f - r) * s + 0.5f, 0.0f, 1.0f);
					float hole = 0.0f;

					// (a hole in the middle, then rings of them)
					for (int ring = 0; ring < 3; ring++)
					{
						int holes = ring == 0 ? 1 : ring * 6;
						float hole_r = (float)ring * 0.024f;

						for (int h = 0; h < holes; h++)
						{
							float a = 2.0f * PI_F * (float)h / (float)holes + (float)ring * 0.3f;
							float hx = dx - cosf(a) * hole_r;
							float hy = dy - sinf(a) * hole_r;

							hole = fmaxf(hole, clampf((0.008f - sqrtf(hx * hx + hy * hy)) * s + 0.5f, 0.0f, 1.0f));
						}
					}
					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], stamen[k] * (0.85f + 0.2f * r / 0.13f) * coverage, stamens);
						color[k] = mixf(color[k], pod[k] * (1.0f - 0.55f * hole) * fmaxf(coverage, stamens), head);
					}
					coverage = coverage + stamens * (1.0f - coverage);
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = color[k] / fmaxf(coverage, 1e-4f);

					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- Reed -------------------------------------------------------------------------------

// A common reed (Phragmites australis): part 0 its leaf, 1 its plume. Its
// leaf: long, widest a quarter up, tapering slowly to a fine point, its
// foot a little narrower where it clasps the stalk; gray-green with a
// bluish bloom, fine parallel veins, a pale midrib, its tip dry. Its plume
// (crossed cards on the stalk's top, the stalk on into it): a feathery
// panicle nodding to one side, branching from its very foot, its stiff
// axis up the middle, fine branches up and out along it
// carrying spikelets, purple-brown, wrapped in a haze of silvery silky
// hairs, thinner to its tip
static void draw_reed(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 0)
	{
		const float green[3] = { 0.34f, 0.47f, 0.28f };
		const float bloom_color[3] = { 0.50f, 0.60f, 0.52f };
		const float dry[3] = { 0.62f, 0.55f, 0.36f };
		float foot_y = canvas->tall - 0.01f;

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / (canvas->tall - 0.02f);
				float width;
				float across;
				float coverage;
				float color[3];

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				// (narrow at its foot, widest a quarter up, then a long slow
				// taper to a fine point)
				width = t < 0.25f ? 0.36f + 0.1f * smooth_step(0.0f, 0.25f, t) : 0.46f * powf(fmaxf(1.0f - (t - 0.25f) / 0.75f, 0.0f), 0.85f);
				across = (px - 0.5f) / fmaxf(width, 1e-5f);
				coverage = clampf((width - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					float veins = 1.0f - smooth_step(0.15f, 0.45f, fabsf(sinf(across * 7.0f * PI_F)));
					float midrib = 1.0f - smooth_step(0.04f, 0.1f, fabsf(across));
					float mottle = fractal_noise(noise_x + px * 4.0f, noise_y + py * 1.2f, 3);
					float bloom = 0.25f + 0.2f * fractal_noise(noise_x + 20.0f + px * 3.0f, noise_y + py * 0.6f, 2);
					float dried = smooth_step(0.86f, 0.98f, t + 0.06f * (mottle - 0.5f));

					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.85f + 0.3f * mottle);

						c = mixf(c, bloom_color[k], bloom);
						c *= 1.0f - 0.06f * veins;
						c = mixf(c, 0.72f, midrib * 0.35f);
						c = mixf(c, dry[k] * (0.9f + 0.2f * mottle), dried);
						color[k] = c;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		// The plume: its axis from the foot up, leaning over to one side
		// towards its tip; branches off it; their spikelets and hairs
		// stamped along them
		const float spikelet[3] = { 0.58f, 0.44f, 0.42f };
		const float hair[3] = { 0.90f, 0.86f, 0.78f };
		const float axis_color[3] = { 0.50f, 0.46f, 0.30f };
		const int branches = 60;
		float *coverage_map = calloc((size_t)canvas->width * (size_t)canvas->height, sizeof(float));
		float *hair_map = calloc((size_t)canvas->width * (size_t)canvas->height, sizeof(float));
		float tall = canvas->tall;
		float lean = random_range(random, 0.12f, 0.18f);

		if (coverage_map == NULL || hair_map == NULL)
		{
			free(coverage_map);
			free(hair_map);
			return;
		}
		for (int b = 0; b < branches; b++)
		{
			// (from a fifth up to the tip, longest low, short at the top)
			float t0 = 0.03f + 0.95f * (float)b / (float)(branches - 1) + random_range(random, -0.01f, 0.01f);
			float ax = 0.5f + lean * t0 * t0;
			float ay = tall * (1.0f - t0);
			float side = (b & 1) ? 1.0f : -1.0f;
			float length = (0.45f * (1.0f - t0) + 0.1f) * random_range(random, 0.8f, 1.15f);
			// (up and out, more up higher, drooping a little to the plume's
			// lean)
			float angle = (0.45f + 0.45f * (1.0f - t0)) * random_range(random, 0.8f, 1.2f);
			int steps = (int)(length * s * 1.2f) + 2;

			for (int step = 0; step < steps; step++)
			{
				float u = (float)step / (float)(steps - 1);
				float bend = angle * (1.0f - 0.5f * u);
				float bx = ax + side * sinf(bend) * length * u + lean * 0.3f * u * length;
				float by = ay - cosf(bend) * length * u;
				// (spikelets thicker along its outer two thirds, the hairs a
				// halo round them)
				float thick = (0.006f + 0.012f * smooth_step(0.2f, 0.5f, u) * (1.0f - 0.6f * u)) * s;
				float halo = thick * 3.5f;
				int cx = (int)(bx * s);
				int cy = (int)(by * s);
				int reach = (int)halo + 2;

				for (int y = cy - reach; y <= cy + reach; y++)
				{
					for (int x = cx - reach; x <= cx + reach; x++)
					{
						float dx;
						float dy;
						float distance;
						size_t index;

						if (x < 0 || y < 0 || x >= canvas->width || y >= canvas->height)
						{
							continue;
						}
						dx = (float)x + 0.5f - bx * s;
						dy = (float)y + 0.5f - by * s;
						distance = sqrtf(dx * dx + dy * dy);
						index = (size_t)y * (size_t)canvas->width + (size_t)x;
						coverage_map[index] = fmaxf(coverage_map[index], clampf(thick - distance + 0.5f, 0.0f, 1.0f)
							* (0.6f + 0.4f * value_noise(noise_x + (float)x * 0.3f, noise_y + (float)y * 0.3f)));
						hair_map[index] = fmaxf(hair_map[index], clampf(1.0f - distance / halo, 0.0f, 1.0f) * 0.75f
							* smooth_step(0.3f, 0.8f, value_noise(noise_x + (float)x * 0.9f, noise_y + (float)y * 0.9f)));
					}
				}
			}
		}
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				size_t index = (size_t)y * (size_t)canvas->width + (size_t)x;
				float py = ((float)y + 0.5f) / s;
				float t = 1.0f - py / tall;
				float ax = 0.5f + lean * t * t;
				float axis = clampf((0.008f * (1.0f - 0.6f * t) - fabsf(((float)x + 0.5f) / s - ax)) * s + 0.5f, 0.0f, 1.0f);
				float solid = fmaxf(coverage_map[index], axis);
				float coverage = fmaxf(solid, hair_map[index]);
				float color[3];

				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = mixf(hair[k], spikelet[k] * (0.85f + 0.3f * value_noise(noise_x + (float)x * 0.1f, noise_y + (float)y * 0.1f)),
						solid > 0.0f ? coverage_map[index] / coverage : 0.0f);

					c = mixf(c, axis_color[k], axis);
					color[k] = c;
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		free(coverage_map);
		free(hair_map);
	}
}

// --- Horsetail --------------------------------------------------------------------------

// A field horsetail's (Equisetum arvense) branch, one of a whorl's: a thin
// green rod up the middle of a tall picture, jointed (a dark little
// sheath with tiny teeth at each joint, the joints closer to its tip),
// ridged along (a pale line down its middle, darker edges), its tip a
// fine point
static void draw_horsetail_branch(canvas_t *canvas, random_t *random)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	const float green[3] = { 0.36f, 0.52f, 0.20f };
	const float joint_color[3] = { 0.20f, 0.24f, 0.12f };
	float foot_y = canvas->tall - 0.01f;
	const int joints = 9;

	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float t = (foot_y - py) / (canvas->tall - 0.02f);
			// (the joints: closer up it, t warped so they are)
			float warped = powf(fmaxf(t, 0.0f), 0.8f) * (float)joints;
			float in_segment = warped - floorf(warped);
			float joint = 1.0f - smooth_step(0.0f, 0.06f, fminf(in_segment, 1.0f - in_segment));
			// (a little wider at each joint: its sheath's teeth)
			float width = 0.2f * (1.0f - smooth_step(0.8f, 1.0f, t) * 0.9f) * (1.0f + 0.35f * smooth_step(0.9f, 1.0f, in_segment));
			float across = (px - 0.5f) / fmaxf(width, 1e-5f);
			float coverage = clampf((width - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f);
			float color[3];

			if (t < 0.0f || t > 1.0f || coverage <= 0.0f)
			{
				continue;
			}
			{
				float ridge = 1.0f - smooth_step(0.0f, 0.35f, fabsf(across));
				float mottle = fractal_noise(noise_x + px * 6.0f, noise_y + py * 2.0f, 3);

				for (int k = 0; k < 3; k++)
				{
					float c = green[k] * (0.7f + 0.45f * ridge + 0.15f * (mottle - 0.5f));

					color[k] = mixf(c, joint_color[k], joint * 0.85f);
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// --- Yellow flag ------------------------------------------------------------------------

// A yellow flag (Iris pseudacorus): part 0 its flower from above, 1 from
// below, 2 its leaf. Its flower: three broad falls out round it, bright
// yellow, fine brown veins out from the middle over their inner halves, a
// deeper orange patch where they start; between them three short narrow
// standards, paler; over each fall's foot a style arm, pale yellow, its
// tip forked. From below: the falls' greener backs, green veins, the green
// spathe at the middle. Its leaf: a sword, flat, as wide most of its
// length, a long point, a raised pale midrib, fine veins, its foot paler
static void draw_yellow_flag(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2)
	{
		const float green[3] = { 0.30f, 0.48f, 0.22f };
		const float pale[3] = { 0.70f, 0.74f, 0.52f };
		float foot_y = canvas->tall - 0.01f;

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / (canvas->tall - 0.02f);
				float width;
				float across;
				float coverage;
				float color[3];

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				// (a sword: a little narrower at its foot, as wide from a
				// fifth to two thirds up, then a long straight point)
				width = 0.3f * (0.8f + 0.2f * smooth_step(0.0f, 0.2f, t)) * (t < 0.66f ? 1.0f : powf(1.0f - (t - 0.66f) / 0.34f, 0.9f));
				across = (px - 0.5f) / fmaxf(width, 1e-5f);
				coverage = clampf((width - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					float veins = 1.0f - smooth_step(0.15f, 0.45f, fabsf(sinf(across * 8.0f * PI_F)));
					float midrib = 1.0f - smooth_step(0.05f, 0.14f, fabsf(across));
					float mottle = fractal_noise(noise_x + px * 4.0f, noise_y + py * 1.0f, 3);
					float foot = 1.0f - smooth_step(0.0f, 0.12f, t);

					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.85f + 0.3f * mottle) * (1.0f - 0.07f * veins);

						c = mixf(c, 0.78f * green[k] + 0.18f, midrib * 0.45f);
						c = mixf(c, pale[k], foot * 0.8f);
						color[k] = c;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		const float yellow[3] = { 0.99f, 0.84f, 0.10f };
		const float orange[3] = { 0.96f, 0.62f, 0.08f };
		const float vein_color[3] = { 0.45f, 0.26f, 0.10f };
		const float back[3] = { 0.78f, 0.78f, 0.22f };
		const float green[3] = { 0.34f, 0.46f, 0.18f };
		float turn = random_range(random, 0.0f, 2.0f * PI_F);

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float coverage = 0.0f;
				float color[3] = { 0.0f, 0.0f, 0.0f };

				// The standards first (under), then the falls, then the
				// style arms over the falls' feet
				for (int layer = 0; layer < (part == 0 ? 3 : 2); layer++)
				{
					for (int n = 0; n < 3; n++)
					{
						float angle = turn + 2.0f * PI_F * (float)n / 3.0f + (layer == 0 ? PI_F / 3.0f : 0.0f);
						float length = layer == 0 ? 0.26f : (layer == 1 ? 0.47f : 0.24f);
						float width = layer == 0 ? 0.055f : (layer == 1 ? 0.19f : 0.055f);
						float along;
						float inside;
						float petal_coverage;

						if (part == 1 && layer == 0)
						{
							continue;
						}
						inside = lily_petal(dx, dy, angle, 0.02f, length * (0.95f + 0.08f * value_noise(noise_x + (float)(layer * 7 + n), noise_y)), width, &along);
						// (a style arm's tip forked: a notch in it)
						if (layer == 2 && along > 0.8f)
						{
							float v = -dx * sinf(angle) + dy * cosf(angle);

							inside = fminf(inside, fabsf(v) - 0.008f * smooth_step(0.8f, 1.0f, along) * 2.0f);
						}
						petal_coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);
						if (petal_coverage <= 0.0f)
						{
							continue;
						}
						{
							float side = atan2f(dy, dx) - angle;
							float veins = (1.0f - smooth_step(0.05f, 0.45f, fabsf(sinf(side * 40.0f)))) * (1.0f - smooth_step(0.25f, 0.6f, along));
							float edge_shade = 1.0f - 0.18f * (1.0f - smooth_step(0.0f, 0.02f, inside));

							for (int k = 0; k < 3; k++)
							{
								float c;

								if (part == 1)
								{
									c = back[k] * (0.9f + 0.15f * along);
									c = mixf(c, green[k], veins * 0.35f + 0.3f * (1.0f - smooth_step(0.0f, 0.3f, along)));
								}
								else if (layer == 1)
								{
									c = mixf(orange[k], yellow[k], smooth_step(0.08f, 0.35f, along));
									c = mixf(c, vein_color[k], veins * 0.75f);
								}
								else
								{
									// (standards and style arms paler)
									c = mixf(yellow[k], 1.0f, 0.25f) * (0.9f + 0.1f * along);
								}
								color[k] = mixf(color[k], c * edge_shade, petal_coverage);
							}
							coverage = coverage + petal_coverage * (1.0f - coverage);
						}
					}
				}
				if (part == 1)
				{
					// The spathe: green, round the middle
					float r = sqrtf(dx * dx + dy * dy);
					float spathe = clampf((0.06f - r) * s + 0.5f, 0.0f, 1.0f);

					for (int k = 0; k < 3; k++)
					{
						color[k] = color[k] * (1.0f - spathe) + green[k] * spathe;
					}
					coverage = coverage * (1.0f - spathe) + spathe;
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = color[k] / fmaxf(coverage, 1e-4f);

					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- Sedge ------------------------------------------------------------------------------

// A pond sedge (Carex acutiformis): part 0 its leaf, 1 its spikes. Its
// leaf: long and narrow, keeled (a darker line down its fold), a long
// fine point, gray-green, fine veins, its tip dry. Its spikes (crossed
// cards on the stalk's top): the stalk's last stretch up the middle, two
// or three male spikes at its top, slim and dark brown, under them three
// fat female ones, green going brown, each on a short stalk leaning out a
// little, a thin bract under the lowest
static void draw_sedge(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 0)
	{
		const float green[3] = { 0.36f, 0.48f, 0.30f };
		const float keel[3] = { 0.22f, 0.32f, 0.18f };
		const float dry[3] = { 0.60f, 0.52f, 0.34f };
		float foot_y = canvas->tall - 0.01f;

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / (canvas->tall - 0.02f);
				float width = 0.24f * (0.85f + 0.15f * smooth_step(0.0f, 0.1f, t)) * powf(fmaxf(1.0f - smooth_step(0.45f, 1.0f, t), 0.0f), 0.6f);
				float across = (px - 0.5f) / fmaxf(width, 1e-5f);
				float coverage = clampf((width - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f);
				float color[3];

				if (t < 0.0f || t > 1.0f || coverage <= 0.0f)
				{
					continue;
				}
				{
					float veins = 1.0f - smooth_step(0.15f, 0.45f, fabsf(sinf(across * 6.0f * PI_F)));
					float fold = 1.0f - smooth_step(0.03f, 0.1f, fabsf(across));
					float mottle = fractal_noise(noise_x + px * 4.0f, noise_y + py * 1.0f, 3);
					float dried = smooth_step(0.84f, 0.98f, t + 0.06f * (mottle - 0.5f));

					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.85f + 0.3f * mottle) * (1.0f - 0.06f * veins);

						// (one side of the keel lit, the other a shade darker)
						c *= across < 0.0f ? 1.0f : 0.9f;
						c = mixf(c, keel[k], fold * 0.6f);
						c = mixf(c, dry[k] * (0.9f + 0.2f * mottle), dried);
						color[k] = c;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		const float stem[3] = { 0.38f, 0.48f, 0.24f };
		const float male[3] = { 0.30f, 0.20f, 0.12f };
		const float female[3] = { 0.42f, 0.44f, 0.22f };
		const float brown[3] = { 0.40f, 0.28f, 0.16f };
		float tall = canvas->tall;
		// The spikes: x, foot (t up the picture), length, half width, male
		float spikes[6][5];
		int count = 0;
		int males = 2 + (random_float(random) < 0.5f ? 1 : 0);

		for (int m = 0; m < males; m++)
		{
			spikes[count][0] = 0.5f + (m == 0 ? 0.0f : (m == 1 ? -0.07f : 0.07f));
			spikes[count][1] = m == 0 ? 0.74f : 0.66f + random_range(random, -0.02f, 0.02f);
			spikes[count][2] = m == 0 ? 0.25f : 0.17f;
			spikes[count][3] = 0.035f;
			spikes[count][4] = 1.0f;
			count++;
		}
		for (int f = 0; f < 3; f++)
		{
			float foot = 0.47f - 0.2f * (float)f;

			spikes[count][0] = 0.5f + (f & 1 ? 0.1f : -0.1f) * (0.6f + 0.4f * (float)f / 2.0f);
			spikes[count][1] = foot;
			spikes[count][2] = 0.17f * random_range(random, 0.9f, 1.1f);
			spikes[count][3] = 0.075f;
			spikes[count][4] = 0.0f;
			count++;
		}
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = 1.0f - py / tall;
				float coverage = 0.0f;
				float color[3] = { 0.0f, 0.0f, 0.0f };
				// The stalk up the middle to the top spike
				float stalk = t < 0.75f ? clampf((0.03f - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f) : 0.0f;

				for (int k = 0; k < 3; k++)
				{
					color[k] = stem[k] * stalk;
				}
				coverage = stalk;
				for (int n = 0; n < count; n++)
				{
					float sx = spikes[n][0];
					float foot = spikes[n][1];
					float length = spikes[n][2];
					float half = spikes[n][3];
					bool is_male = spikes[n][4] > 0.5f;
					float u = (t - foot) / length;
					float side = (px - sx) / half;
					float shape;
					float spike_coverage;
					float stalk_coverage = 0.0f;

					// (its short stalk from the middle stalk out to its foot)
					if (fabsf(sx - 0.5f) > 0.01f && t > foot - 0.06f && t < foot)
					{
						float share = (t - (foot - 0.06f)) / 0.06f;
						float line_x = 0.5f + (sx - 0.5f) * share;

						stalk_coverage = clampf((0.012f - fabsf(px - line_x)) * s + 0.5f, 0.0f, 1.0f);
					}
					if (u > 0.0f && u < 1.0f)
					{
						// (a cylinder, its ends round; bumpy with its
						// fruits)
						shape = powf(fmaxf(sinf(PI_F * u), 0.0f), 0.35f) * (0.9f + 0.12f * value_noise(noise_x + px * 160.0f, noise_y + py * 160.0f));
						spike_coverage = clampf((shape - fabsf(side)) * half * s + 0.5f, 0.0f, 1.0f);
					}
					else
					{
						spike_coverage = 0.0f;
					}
					if (spike_coverage > 0.0f)
					{
						float grain = value_noise(noise_x + px * 90.0f, noise_y + py * 140.0f);
						float round = 1.0f - 0.35f * side * side;

						for (int k = 0; k < 3; k++)
						{
							float c = is_male ? male[k] * (0.8f + 0.4f * grain) : mixf(female[k], brown[k], 0.3f * u + 0.3f * grain);

							color[k] = color[k] * (1.0f - spike_coverage) + c * round * spike_coverage;
						}
						coverage = coverage * (1.0f - spike_coverage) + spike_coverage;
					}
					if (stalk_coverage > 0.0f)
					{
						for (int k = 0; k < 3; k++)
						{
							color[k] = color[k] * (1.0f - stalk_coverage) + stem[k] * stalk_coverage;
						}
						coverage = coverage * (1.0f - stalk_coverage) + stalk_coverage;
					}
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = color[k] / fmaxf(coverage, 1e-4f);

					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- Poppy and cornflower ---------------------------------------------------------------

// A corn poppy (Papaver rhoeas): part 0 its flower from above, 1 from
// below, 2 its leaf. Its flower: four round silky petals, the outer two
// the bigger, the inner two over them, scarlet, crinkled (fine pale lines
// out from the middle), a black blotch at each one's foot; in the middle
// the gray-green seed head, its flat top rayed dark, ringed by a crowd of
// black stamens. From below: the petals' backs, a little darker, the stalk
// at the middle. Its leaf (the rudbeckia's blades put together): cut deep
// into narrow toothed lobes either side of its midrib
static void draw_poppy(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2)
	{
		float foot_y = canvas->tall - 0.03f;
		float length = canvas->tall - 0.1f;
		int pairs = 4 + (int)(random_float(random) * 2.0f);

		for (int p = 0; p < pairs; p++)
		{
			float t = 0.15f + 0.6f * (float)p / (float)(pairs - 1);
			float lobe = length * (0.2f - 0.1f * t) * random_range(random, 0.9f, 1.1f);

			for (int side = -1; side <= 1; side += 2)
			{
				draw_rudbeckia_blade(canvas, 0.5f, foot_y - length * t, (float)side * random_range(random, 0.75f, 0.95f), lobe,
					random_range(random, 0.05f, 0.07f), 0.45f, 3, (float)side * 0.04f, noise_x + (float)(p * 2 + side), noise_y);
			}
		}
		draw_rudbeckia_blade(canvas, 0.5f, foot_y, 0.0f, length, 0.07f, 0.6f, 4, random_range(random, -0.03f, 0.03f), noise_x, noise_y);
		return;
	}
	{
		const float scarlet[3] = { 0.86f, 0.10f, 0.06f };
		const float deep[3] = { 0.62f, 0.05f, 0.05f };
		const float blotch[3] = { 0.06f, 0.04f, 0.05f };
		const float capsule[3] = { 0.52f, 0.58f, 0.46f };
		const float green[3] = { 0.30f, 0.42f, 0.18f };
		float turn = random_range(random, 0.0f, 2.0f * PI_F);
		float sizes[4];

		for (int n = 0; n < 4; n++)
		{
			sizes[n] = (n < 2 ? 0.25f : 0.22f) * random_range(random, 0.95f, 1.05f);
		}
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float coverage = 0.0f;
				float color[3] = { 0.0f, 0.0f, 0.0f };

				// The petals: round, their middles out from the flower's,
				// the outer pair first, the inner over them (from below, the
				// other way round)
				for (int order = 0; order < 4; order++)
				{
					int n = part == 0 ? order : 3 - order;
					float angle = turn + (n < 2 ? 0.0f : 0.5f * PI_F) + (n & 1 ? PI_F : 0.0f);
					float cx = cosf(angle) * sizes[n] * 0.95f;
					float cy = sinf(angle) * sizes[n] * 0.95f;
					float px = dx - cx;
					float py = dy - cy;
					float edge = sizes[n] * (1.0f + 0.05f * (value_noise(noise_x + atan2f(py, px) * 4.0f + (float)n * 9.0f, noise_y) - 0.5f));
					float petal = clampf((edge - sqrtf(px * px + py * py)) * s + 0.5f, 0.0f, 1.0f);

					if (petal <= 0.0f)
					{
						continue;
					}
					{
						float crinkle = (1.0f - smooth_step(0.1f, 0.5f, fabsf(sinf(atan2f(dy, dx) * 55.0f + fractal_noise(noise_x + dx * 8.0f, noise_y + dy * 8.0f, 3) * 6.0f))))
							* smooth_step(0.08f, 0.3f, r);
						float rim_shade = 1.0f - 0.25f * (1.0f - smooth_step(0.0f, 0.03f, (edge - sqrtf(px * px + py * py))));
						float spot = part == 0 ? 1.0f - smooth_step(0.13f, 0.17f, r + 0.02f * value_noise(noise_x + atan2f(dy, dx) * 6.0f, noise_y + 3.0f)) : 0.0f;

						for (int k = 0; k < 3; k++)
						{
							float c = mixf(deep[k], scarlet[k], smooth_step(0.05f, 0.3f, r)) * (part == 0 ? 1.0f : 0.85f);

							c = mixf(c, 1.0f, crinkle * 0.08f);
							c *= rim_shade;
							c = mixf(c, blotch[k], spot);
							color[k] = color[k] * (1.0f - petal) + c * petal;
						}
						coverage = coverage * (1.0f - petal) + petal;
					}
				}
				if (part == 0)
				{
					// The stamens, a dark crowd; the seed head over them
					float stamens = clampf((0.12f - r) * s + 0.5f, 0.0f, 1.0f) * smooth_step(0.35f, 0.65f, value_noise(noise_x + atan2f(dy, dx) * 60.0f, noise_y + r * 80.0f));
					float head = clampf((0.065f - r) * s + 0.5f, 0.0f, 1.0f);
					float rays = 1.0f - smooth_step(0.05f, 0.25f, fabsf(sinf((atan2f(dy, dx) - turn) * 4.0f)));

					for (int k = 0; k < 3; k++)
					{
						color[k] = color[k] * (1.0f - stamens) + blotch[k] * 1.4f * stamens;
						color[k] = color[k] * (1.0f - head) + mixf(capsule[k], blotch[k] * 2.0f, rays * smooth_step(0.01f, 0.05f, r) * 0.8f) * head;
					}
					coverage = coverage * (1.0f - stamens) + stamens;
					coverage = coverage * (1.0f - head) + head;
				}
				else
				{
					float stalk = clampf((0.03f - r) * s + 0.5f, 0.0f, 1.0f);

					for (int k = 0; k < 3; k++)
					{
						color[k] = color[k] * (1.0f - stalk) + green[k] * stalk;
					}
					coverage = coverage * (1.0f - stalk) + stalk;
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = color[k] / fmaxf(coverage, 1e-4f);

					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// A cornflower (Centaurea cyanus): part 0 its head from above, 1 from
// below, 2 its leaf. Its head: a ring of big outer florets, each a funnel
// opening into a fan of pointed lobes, bright blue, darker down its
// throat; in the middle a tuft of small purple florets, their pale
// stamens. From below: the urn of overlapping green bracts, each edged
// with a dark fringe, the blue florets' tips round it. Its leaf: long,
// narrow, gray-green
static void draw_cornflower(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 2)
	{
		draw_rudbeckia_blade(canvas, 0.5f, canvas->tall - 0.03f, 0.0f, canvas->tall - 0.08f, 0.11f, 0.4f, -1, random_range(random, -0.04f, 0.04f),
			noise_x, noise_y);
		return;
	}
	{
		const float blue[3] = { 0.22f, 0.42f, 0.92f };
		const float throat[3] = { 0.14f, 0.18f, 0.62f };
		const float purple[3] = { 0.36f, 0.16f, 0.48f };
		const float bract[3] = { 0.40f, 0.50f, 0.30f };
		const float fringe[3] = { 0.18f, 0.16f, 0.12f };
		int florets = 7 + (int)(random_float(random) * 3.0f);
		float turn = random_range(random, 0.0f, 2.0f * PI_F);

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float angle = atan2f(dy, dx) - turn;
				float sector = angle * (float)florets / (2.0f * PI_F);
				float in_sector = sector - roundf(sector);
				int n = ((int)roundf(sector) % florets + florets) % florets;
				float length = 0.47f * (0.88f + 0.12f * value_noise(noise_x + (float)n * 3.0f, noise_y));
				// (each floret: a narrow funnel from 0.12 out, opening into a
				// fan of five pointed lobes out past the middle)
				float open = smooth_step(0.18f, 0.32f, r);
				float half = (0.12f + 0.32f * open) * (1.0f - 0.08f * open);
				float lobes = fabsf(sinf((in_sector / half) * 2.5f * PI_F));
				float tip = length * (0.84f + 0.16f * lobes);
				float floret = clampf((half - fabsf(in_sector)) * r * 2.0f * PI_F / (float)florets * s + 0.5f, 0.0f, 1.0f)
					* clampf((tip - r) * s + 0.5f, 0.0f, 1.0f) * smooth_step(0.08f, 0.12f, r);
				float coverage = floret;
				float color[3];

				for (int k = 0; k < 3; k++)
				{
					float c = mixf(throat[k], blue[k], smooth_step(0.14f, 0.3f, r));

					// (fine veins along each lobe, its rim a shade paler)
					c *= 0.92f + 0.08f * lobes;
					color[k] = c * floret;
				}
				if (part == 0)
				{
					float tuft = clampf((0.13f - r) * s + 0.5f, 0.0f, 1.0f);
					float dots = smooth_step(0.6f, 0.85f, value_noise(noise_x + dx * 120.0f, noise_y + dy * 120.0f));

					for (int k = 0; k < 3; k++)
					{
						float c = mixf(purple[k] * (0.8f + 0.3f * value_noise(noise_x + dx * 60.0f, noise_y + dy * 60.0f)), 0.85f, dots * 0.6f);

						color[k] = color[k] * (1.0f - tuft) + c * tuft;
					}
					coverage = coverage * (1.0f - tuft) + tuft;
				}
				else
				{
					// The bracts' urn: scales in rows, each a dark fringed
					// rim
					float urn = clampf((0.17f - r) * s + 0.5f, 0.0f, 1.0f);
					float row = r / 0.17f * 4.0f;
					float scale_edge = fabsf(sinf(angle * 7.0f + floorf(row) * 1.3f)) * 0.4f + (row - floorf(row));
					float rim = smooth_step(0.75f, 0.95f, scale_edge);

					for (int k = 0; k < 3; k++)
					{
						float c = mixf(bract[k] * (0.85f + 0.2f * (1.0f - r / 0.17f)), fringe[k], rim);

						color[k] = color[k] * (1.0f - urn) + c * urn;
					}
					coverage = coverage * (1.0f - urn) + urn;
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = color[k] / fmaxf(coverage, 1e-4f);

					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
	}
}

// --- Nettle and plantain ----------------------------------------------------------------

// A stinging nettle's leaf (Urtica dioica): heart-shaped at its foot, a
// long point, its rim coarsely sawn all round, dark green, deep veins
// (sunk: paler lines in darker grooves), fine bristles. A greater
// plantain's (Plantago major): part 1 its leaf, broad and oval on a short
// channelled stalk, its rim whole, five to seven veins out from its foot
// curving along it to its tip, a fresh mid-green; part 2 its spike, a long
// slim rod of tiny flowers on the stalk's top (crossed cards),
// green-brown, the open ones' pale stamens a fuzz round it
static void draw_nettle_plantain(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	float foot_y = canvas->tall - 0.02f;
	// (plantain: its stalk the lowest fifth)
	float blade_from = part == 1 ? 0.2f : 0.0f;
	int teeth = 13 + (int)(random_float(random) * 4.0f);

	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float t = (foot_y - py) / (canvas->tall - 0.04f);
			float side = px - 0.5f;
			float width;
			float coverage;
			float color[3];

			if (t < 0.0f || t > 1.0f)
			{
				continue;
			}
			if (part == 2)
			{
				// The spike: thin, the flowers a fuzz round its upper four
				// fifths, thinner to the tip
				float fuzz = 0.16f * smooth_step(0.15f, 0.25f, t) * (1.0f - 0.6f * smooth_step(0.6f, 1.0f, t))
					* (0.75f + 0.4f * value_noise(noise_x + py * 60.0f, noise_y + (side > 0.0f ? 5.0f : 0.0f)));
				float rod = 0.05f;
				float flower = clampf((fuzz - fabsf(side)) * s + 0.5f, 0.0f, 1.0f) * (0.6f + 0.4f * smooth_step(0.3f, 0.7f, value_noise(noise_x + px * 140.0f, noise_y + py * 140.0f)));
				float stem = clampf((rod - fabsf(side)) * s + 0.5f, 0.0f, 1.0f);
				const float green[3] = { 0.40f, 0.44f, 0.22f };
				const float brown[3] = { 0.42f, 0.32f, 0.20f };
				const float stamen[3] = { 0.86f, 0.82f, 0.68f };

				coverage = fmaxf(flower, stem);
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = mixf(green[k], brown[k], smooth_step(0.2f, 0.6f, 1.0f - t));
					float open = smooth_step(0.65f, 0.85f, value_noise(noise_x + px * 200.0f, noise_y + py * 90.0f)) * smooth_step(0.2f, 0.5f, t) * (1.0f - smooth_step(0.7f, 0.9f, t));

					color[k] = mixf(c, stamen[k], open * flower * 0.7f);
				}
			}
			else
			{
				float u = (t - blade_from) / (1.0f - blade_from);
				float across;

				if (part == 0)
				{
					// (heart-shaped: wide quickly from its foot, widest a
					// third up, a long point; sawn)
					float phase = u * (float)teeth;
					float tooth = phase - floorf(phase);

					// (its foot two round lobes either side of the stalk's
					// notch: wide from the start)
					width = 0.46f * fmaxf(powf(sinf(PI_F * fminf(powf(u, 0.75f), 1.0f)), 0.8f), 0.75f * sqrtf(fmaxf(1.0f - powf((u - 0.12f) / 0.12f, 2.0f), 0.0f)) * smooth_step(0.0f, 0.02f, u));
					width *= 1.0f - 0.13f * (1.0f - tooth) * smooth_step(0.03f, 0.1f, u) * (1.0f - smooth_step(0.92f, 1.0f, u));
				}
				else if (u < 0.0f)
				{
					// (the plantain's stalk: narrow, a little wider up)
					width = 0.06f + 0.04f * (t / blade_from);
				}
				else
				{
					width = 0.44f * powf(sinf(PI_F * fminf(powf(u, 0.85f), 1.0f)), 0.6f);
					width = fmaxf(width, 0.1f * (1.0f - smooth_step(0.0f, 0.1f, u)));
				}
				across = side / fmaxf(width, 1e-5f);
				coverage = clampf((width - fabsf(side)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					const float nettle[3] = { 0.26f, 0.40f, 0.20f };
					const float plantain[3] = { 0.30f, 0.46f, 0.18f };
					float mottle = fractal_noise(noise_x + px * 7.0f, noise_y + py * 7.0f, 3);
					float midrib = 1.0f - smooth_step(0.03f, 0.08f, fabsf(across));
					float veins;
					float bristles = smooth_step(0.7f, 0.9f, value_noise(noise_x + px * 300.0f, noise_y + py * 300.0f));

					if (part == 0)
					{
						// (side veins rising out to the rim, a net between)
						float rise = (u - powf(fabsf(across), 1.2f) * 0.25f) * 7.0f;

						veins = (1.0f - smooth_step(0.0f, 0.08f, fabsf(rise - roundf(rise)))) * smooth_step(0.08f, 0.15f, fabsf(across));
						veins += (1.0f - smooth_step(0.0f, 0.12f, fabsf(fractal_noise(noise_x + px * 25.0f, noise_y + py * 25.0f, 2) - 0.5f) * 4.0f)) * 0.3f;
					}
					else
					{
						// (veins along it, from its foot to its tip, as far
						// out as across says, bowed with the blade)
						veins = 1.0f - smooth_step(0.05f, 0.25f, fabsf(sinf(across * 3.0f * PI_F)));
						veins *= u > 0.0f ? 1.0f : 0.0f;
					}
					for (int k = 0; k < 3; k++)
					{
						float c = (part == 0 ? nettle[k] : plantain[k]) * (0.82f + 0.35f * mottle);

						if (part == 0)
						{
							// (sunk: darker grooves, a pale line in them)
							c *= 1.0f - 0.25f * fminf(veins, 1.0f);
							c = mixf(c, 0.55f, bristles * 0.12f);
						}
						else
						{
							c = mixf(c, 0.72f * plantain[k] + 0.2f, veins * 0.45f);
						}
						c = mixf(c, 0.7f * (part == 0 ? nettle[k] : plantain[k]) + 0.2f, midrib * 0.5f);
						color[k] = c;
					}
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// One flower of a ramsons' head: a star of six white petals, narrow and
// pointed, round a greenish middle, its stamens standing in it; seen aslant
// (squeezed along lean by flat: those at the head's rim face out)
static void draw_ramsons_star(canvas_t *canvas, random_t *random, float x, float y, float size, float lean, float flat, float bright)
{
	const paint_t petal = { .dark = { 0.66f * bright, 0.72f * bright, 0.66f * bright }, .light = { 0.97f * bright, 0.985f * bright, 0.95f * bright },
		.tip = { 0.97f * bright, 0.985f * bright, 0.95f * bright }, .tip_from = 1.0f, .foot = { 0.70f * bright, 0.80f * bright, 0.52f * bright }, .foot_to = 0.3f };
	const paint_t vein = { .dark = { 0.74f * bright, 0.81f * bright, 0.68f * bright }, .light = { 0.84f * bright, 0.89f * bright, 0.79f * bright },
		.tip = { 0.84f * bright, 0.89f * bright, 0.79f * bright }, .tip_from = 1.0f };
	const paint_t middle = { .dark = { 0.42f, 0.54f, 0.20f }, .light = { 0.68f, 0.78f, 0.38f }, .tip = { 0.68f, 0.78f, 0.38f }, .tip_from = 1.0f };
	const paint_t anther = { .dark = { 0.62f, 0.60f, 0.36f }, .light = { 0.90f, 0.86f, 0.60f }, .tip = { 0.90f, 0.86f, 0.60f }, .tip_from = 1.0f };
	float turn = random_range(random, 0.0f, 6.28f);
	float cosine = cosf(lean);
	float sine = sinf(lean);

	for (int n = 0; n < 6; n++)
	{
		// (three behind, three before them)
		float angle = turn + 2.0f * PI_F * (float)(n < 3 ? 2 * n : 2 * n - 5) / 6.0f + random_range(random, -0.12f, 0.12f);
		float length = size * random_range(random, 0.88f, 1.08f);
		float half = size * 0.135f;
		float last_x = x;
		float last_y = y;
		float last_radius = half * 0.45f;

		for (int i = 1; i <= 7; i++)
		{
			float u = (float)i / 7.0f;
			float out_x = cosf(angle) * length * u;
			float out_y = sinf(angle) * length * u;
			float along = (out_x * cosine + out_y * sine) * flat;
			float across = out_y * cosine - out_x * sine;
			float to_x = x + along * cosine - across * sine;
			float to_y = y + along * sine + across * cosine;
			float radius = half * powf(sinf(PI_F * fminf(0.15f + 0.85f * u, 0.985f)), 0.8f);

			draw_segment(canvas, last_x, last_y, last_radius, to_x, to_y, radius, u - 1.0f / 7.0f, u, &petal);
			if (i > 1 && i < 6)
			{
				draw_segment(canvas, last_x, last_y, size * 0.014f, to_x, to_y, size * 0.012f, u - 1.0f / 7.0f, u, &vein);
			}
			last_x = to_x;
			last_y = to_y;
			last_radius = radius;
		}
	}
	draw_segment(canvas, x, y, size * 0.13f, x + 0.001f, y, size * 0.13f, 0.0f, 1.0f, &middle);
	for (int n = 0; n < 6; n++)
	{
		float angle = turn + 0.5f + 2.0f * PI_F * (float)n / 6.0f + random_range(random, -0.2f, 0.2f);
		float out_x = cosf(angle) * size * 0.36f;
		float out_y = sinf(angle) * size * 0.36f;
		float along = (out_x * cosine + out_y * sine) * flat;
		float across = out_y * cosine - out_x * sine;
		float to_x = x + along * cosine - across * sine;
		float to_y = y + along * sine + across * cosine;

		draw_segment(canvas, x, y, size * 0.016f, to_x, to_y, size * 0.016f, 0.0f, 1.0f, &petal);
		draw_segment(canvas, to_x, to_y, size * 0.045f, to_x + 0.001f, to_y, size * 0.045f, 0.0f, 1.0f, &anther);
	}
}

// Ramsons (wild garlic), after photographs: part 0 a leaf: a broad blade
// drawn out to its point, narrowing into its stalk, its rim whole; fresh
// green, glossy, a pale rib up its middle fading to the tip, and fine veins
// along it either side, in faint pleats. Part 1 its head from above: a
// dozen white stars out of one point, in a dome, those at the rim
// facing out, a few buds yet; part 2 from below: their stalks out from the
// middle, the rim's petals past their ends
static void draw_ramsons(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 0)
	{
		float foot_y = canvas->tall - 0.01f;

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / (canvas->tall - 0.03f);
				float side = px - 0.5f - 0.02f * sinf(t * 5.0f + noise_x) * t;
				float width;
				float coverage;
				float across;
				const float green[3] = { 0.195f, 0.385f, 0.115f };
				const float fresh[3] = { 0.31f, 0.52f, 0.165f };
				const float rib[3] = { 0.50f, 0.67f, 0.33f };

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				// (widest two fifths up, a drawn out point)
				width = 0.47f * powf(sinf(PI_F * powf(t, 0.8f)), 0.95f) * (1.0f - 0.35f * smooth_step(0.7f, 1.0f, t));
				width *= 1.0f + 0.035f * (value_noise(noise_x + t * 6.0f, noise_y + (side > 0.0f ? 9.0f : 0.0f)) - 0.5f);
				width = fmaxf(width, 0.035f * (1.0f - smooth_step(0.0f, 0.12f, t)));
				coverage = clampf((width - fabsf(side)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				across = side / fmaxf(width, 1e-5f);
				{
					// (the veins: as far out as they are of the blade's
					// width all along it, some eleven a side)
					float vein = 1.0f - smooth_step(0.0f, 0.3f, fabsf(sinf(fabsf(across) * 11.0f * PI_F)));
					float pleat = 0.5f + 0.5f * cosf(fabsf(across) * 3.3f * 2.0f * PI_F);
					float cross_vein = 1.0f - smooth_step(0.0f, 0.1f, fabsf(value_noise(noise_x + across * 24.0f, noise_y + t * 150.0f) - 0.5f));
					float mottle = fractal_noise(noise_x + px * 5.0f, noise_y + py * 5.0f, 4);
					float fine = value_noise(noise_x + px * 90.0f, noise_y + py * 40.0f);
					float midrib = (1.0f - smooth_step(0.01f, 0.045f, fabsf(side) / (0.35f + 0.65f * (1.0f - t)))) * (1.0f - 0.75f * smooth_step(0.45f, 1.0f, t));
					// (either side of it a half in its own light, folded)
					float half_light = across > 0.0f ? 1.05f : 0.96f;
					float edge = smooth_step(0.9f, 1.0f, fabsf(across));

					for (int k = 0; k < 3; k++)
					{
						float c = mixf(green[k], fresh[k], clampf(0.15f + 0.9f * (mottle - 0.3f) + 0.16f * pleat, 0.0f, 1.0f));

						c *= half_light * (0.96f + 0.08f * fine);
						c *= 1.0f - 0.10f * vein + 0.05f * cross_vein * (1.0f - vein);
						c = mixf(c, rib[k], midrib * 0.65f);
						// (paler where it runs into its stalk; its rim a
						// little)
						c = mixf(c, rib[k] * 0.85f, 0.6f * (1.0f - smooth_step(0.0f, 0.12f, t)));
						c = mixf(c, fresh[k] * 1.1f, edge * 0.35f);
						pixel[k] = c * coverage;
					}
					pixel[3] = coverage;
				}
			}
		}
		return;
	}
	{
		const paint_t stalk = { .dark = { 0.26f, 0.38f, 0.12f }, .light = { 0.62f, 0.74f, 0.38f }, .tip = { 0.80f, 0.86f, 0.64f }, .tip_from = 0.6f };
		const paint_t bud = { .dark = { 0.58f, 0.64f, 0.42f }, .light = { 0.93f, 0.95f, 0.82f }, .tip = { 0.93f, 0.95f, 0.82f }, .tip_from = 1.0f };
		const int stars = 14;
		const float golden = 2.39996f;
		float turn = random_range(random, 0.0f, 6.28f);

		// From below, with broad gaps (fine ones close in the smaller
		// pictures, and the head goes solid): a stalk to each flower of the
		// rim, three petals of it spread out past its end
		for (int n = 0; n < 11 && part == 2; n++)
		{
			const paint_t petal = { .dark = { 0.60f, 0.66f, 0.56f }, .light = { 0.90f, 0.92f, 0.86f }, .tip = { 0.90f, 0.92f, 0.86f }, .tip_from = 1.0f,
				.foot = { 0.62f, 0.74f, 0.42f }, .foot_to = 0.35f };
			float angle = turn + 2.0f * PI_F * ((float)n + random_range(random, -0.18f, 0.18f)) / 11.0f;
			float out = random_range(random, 0.25f, 0.30f);
			float x = 0.5f + cosf(angle) * out;
			float y = 0.5f + sinf(angle) * out;

			draw_segment(canvas, 0.5f, 0.5f, 0.012f, x, y, 0.012f, 0.0f, 1.0f, &stalk);
			for (int k = -1; k <= 1; k++)
			{
				float way = angle + 0.62f * (float)k + random_range(random, -0.08f, 0.08f);
				float length = random_range(random, 0.17f, 0.20f);
				float middle_x = x + cosf(way) * length * 0.5f;
				float middle_y = y + sinf(way) * length * 0.5f;

				draw_segment(canvas, x, y, 0.010f, middle_x, middle_y, 0.021f, 0.0f, 0.5f, &petal);
				draw_segment(canvas, middle_x, middle_y, 0.021f, x + cosf(way) * length, y + sinf(way) * length, 0.003f, 0.5f, 1.0f, &petal);
			}
		}
		// (from the rim in: the middle ones lie over them)
		for (int n = stars - 1; n >= 0 && part == 1; n--)
		{
			float share = sqrtf(((float)n + 0.4f) / (float)stars);
			float angle = turn + golden * (float)n + random_range(random, -0.15f, 0.15f);
			// (round a dome: nearer together at its rim)
			float out = 0.32f * sinf(share * 0.5f * PI_F) * random_range(random, 0.94f, 1.04f);
			float x = 0.5f + cosf(angle) * out;
			float y = 0.5f + sinf(angle) * out;
			float flat = 1.0f - 0.45f * share * share;
			float bright = 0.84f + 0.16f * (1.0f - share * 0.5f);
			// (its shade on those under it)
			const paint_t shade = { .shadow = 0.30f, .tip_from = 1.0f };

			draw_segment(canvas, 0.5f, 0.5f, 0.012f, x, y, 0.007f, 0.0f, 1.0f, &stalk);
			if (n % 8 == 6)
			{
				draw_segment(canvas, x, y, 0.032f, x + cosf(angle) * 0.05f, y + sinf(angle) * 0.05f, 0.014f, 0.0f, 1.0f, &bud);
				continue;
			}
			draw_segment(canvas, x, y, 0.085f, x + 0.001f, y, 0.085f, 0.0f, 1.0f, &shade);
			draw_ramsons_star(canvas, random, x, y, random_range(random, 0.17f, 0.20f), angle, flat, bright);
		}
		if (part == 2)
		{
			// (the papery sheath it came out of, in two flaps)
			const paint_t sheath = { .dark = { 0.62f, 0.58f, 0.42f }, .light = { 0.88f, 0.85f, 0.70f }, .tip = { 0.80f, 0.74f, 0.56f }, .tip_from = 0.4f };

			for (int n = 0; n < 2; n++)
			{
				float angle = turn + PI_F * (float)n;

				draw_segment(canvas, 0.5f, 0.5f, 0.05f, 0.5f + cosf(angle) * 0.13f, 0.5f + sinf(angle) * 0.13f, 0.012f, 0.0f, 1.0f, &sheath);
			}
			draw_segment(canvas, 0.5f, 0.5f, 0.035f, 0.501f, 0.5f, 0.035f, 0.0f, 0.3f, &stalk);
		}
	}
}

// --- Wild flowers of the woods' shade, the meadows, the banks ------------------------

// A petal or a narrow leaf: from its foot along angle to its tip, its width
// swelling to widest and in to the tip; its color from foot over middle to
// tip, fine veins along it, a crease down its middle
typedef struct
{
	float x;                       // its foot
	float y;
	float angle;                   // towards its tip (radians; y down)
	float length;
	float half_width;
	float widest;                  // so far along it (0..1)
	float tip;                     // 0.5: round .. 1: a point .. 1.5: drawn out
	float foot_width;              // of the half width
	float notch;                   // its tip cut in this much of its length (0: whole)
	float curl;                    // bent aside, of its length
	int teeth;                     // along each edge (0: whole)
	float tooth;                   // how deep, of its width
	float foot[3];
	float middle[3];
	float end[3];
	int veins;                     // along it, each half
	float vein;                    // how much darker (below 0: lighter)
	bool feathered;                // the veins out to its edges, not along it
	float crease;                  // its middle line lighter (below 0: darker)
	float brightness;              // all of it (1: as it is)
	float round;                   // how much darker its edges and its side away from the light
	float seed;
} wild_petal_t;

static void draw_wild_petal(canvas_t *canvas, const wild_petal_t *petal)
{
	float s = canvas->scale;
	float along_x = cosf(petal->angle);
	float along_y = sinf(petal->angle);
	float reach = petal->half_width + fabsf(petal->curl) * petal->length + 0.01f;
	float tip_x = petal->x + along_x * petal->length;
	float tip_y = petal->y + along_y * petal->length;
	int first_x = (int)clampf((fminf(petal->x, tip_x) - reach) * s, 0.0f, (float)canvas->width);
	int last_x = (int)clampf((fmaxf(petal->x, tip_x) + reach) * s + 1.0f, 0.0f, (float)canvas->width);
	int first_y = (int)clampf((fminf(petal->y, tip_y) - reach) * s, 0.0f, (float)canvas->height);
	int last_y = (int)clampf((fmaxf(petal->y, tip_y) + reach) * s + 1.0f, 0.0f, (float)canvas->height);

	for (int y = first_y; y < last_y; y++)
	{
		for (int x = first_x; x < last_x; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s - petal->x;
			float py = ((float)y + 0.5f) / s - petal->y;
			float t = (px * along_x + py * along_y) / petal->length;
			float side = py * along_x - px * along_y;
			float width;
			float across;
			float coverage;
			float end = 1.0f;
			float shade;

			if (t < 0.0f || t > 1.0f)
			{
				continue;
			}
			side -= petal->curl * petal->length * t * t;
			if (petal->notch > 0.0f)
			{
				end = 1.0f - petal->notch * clampf(1.0f - fabsf(side) / (petal->half_width * 0.6f), 0.0f, 1.0f);
			}
			if (t < petal->widest)
			{
				width = mixf(petal->foot_width, 1.0f, sinf(0.5f * PI_F * t / petal->widest));
			}
			else
			{
				width = powf(fmaxf(cosf(0.5f * PI_F * (t - petal->widest) / (1.0f - petal->widest)), 0.0f), petal->tip);
			}
			if (petal->teeth > 0)
			{
				float saw = t * (float)petal->teeth + (side > 0.0f ? 0.3f : 0.0f);

				width *= 1.0f - petal->tooth * (saw - floorf(saw));
			}
			width *= petal->half_width * (1.0f + 0.05f * (value_noise(petal->seed + t * 5.0f, side > 0.0f ? 7.0f : 91.0f) - 0.5f));
			coverage = clampf((width - fabsf(side)) * s + 0.5f, 0.0f, 1.0f) * clampf((end - t) * petal->length * s + 0.5f, 0.0f, 1.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			across = side / fmaxf(width, 1e-5f);
			shade = petal->brightness;
			// (rounded a little across: its side to the upper left lit, its
			// edges darker)
			shade *= 1.0f - petal->round * (0.5f * across * across + 0.5f * across * (along_x - along_y > 0.0f ? 1.0f : -1.0f) * 0.7f);
			if (petal->veins > 0)
			{
				float line = petal->feathered ? sinf((t * 1.6f - fabsf(across) * 0.28f) * PI_F * (float)petal->veins)
					: sinf(fabsf(across) * PI_F * (float)petal->veins);

				shade *= 1.0f - petal->vein * (1.0f - smooth_step(0.0f, 0.45f, fabsf(line))) * (petal->feathered ? 1.0f : smooth_step(0.0f, 0.2f, t));
			}
			shade *= 1.0f + petal->crease * (1.0f - smooth_step(0.0f, 0.13f, fabsf(across)));
			shade *= 0.94f + 0.12f * fractal_noise(petal->seed + px * 14.0f, petal->seed * 1.7f + py * 14.0f, 3);
			for (int k = 0; k < 3; k++)
			{
				float c = t < 0.4f ? mixf(petal->foot[k], petal->middle[k], smooth_step(0.0f, 0.4f, t)) : mixf(petal->middle[k], petal->end[k], smooth_step(0.4f, 1.0f, t));

				pixel[k] = clampf(c * shade, 0.0f, 1.0f) * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

static wild_petal_t wild_petal(float x, float y, float angle, float length, float half_width, const float foot[3], const float middle[3], const float end[3])
{
	wild_petal_t petal;

	memset(&petal, 0, sizeof(petal));
	petal.x = x;
	petal.y = y;
	petal.angle = angle;
	petal.length = length;
	petal.half_width = half_width;
	petal.widest = 0.6f;
	petal.tip = 0.5f;
	petal.foot_width = 0.3f;
	memcpy(petal.foot, foot, sizeof(petal.foot));
	memcpy(petal.middle, middle, sizeof(petal.middle));
	memcpy(petal.end, end, sizeof(petal.end));
	petal.brightness = 1.0f;
	petal.round = 0.12f;
	petal.seed = x * 311.0f + y * 173.0f + angle * 57.0f;
	return petal;
}

// A soft shadow round a place, on what is drawn so far
static void draw_wild_shade(canvas_t *canvas, float x, float y, float radius, float strength)
{
	float s = canvas->scale;
	int first_x = (int)clampf((x - radius) * s, 0.0f, (float)canvas->width);
	int last_x = (int)clampf((x + radius) * s + 1.0f, 0.0f, (float)canvas->width);
	int first_y = (int)clampf((y - radius) * s, 0.0f, (float)canvas->height);
	int last_y = (int)clampf((y + radius) * s + 1.0f, 0.0f, (float)canvas->height);

	for (int row = first_y; row < last_y; row++)
	{
		for (int column = first_x; column < last_x; column++)
		{
			float *pixel = &canvas->pixels[((size_t)row * (size_t)canvas->width + (size_t)column) * 4];
			float away_x = ((float)column + 0.5f) / s - x;
			float away_y = ((float)row + 0.5f) / s - y;
			float soft = 1.0f - smooth_step(0.35f, 1.0f, sqrtf(away_x * away_x + away_y * away_y) / radius);

			for (int k = 0; k < 3; k++)
			{
				pixel[k] *= 1.0f - strength * soft;
			}
		}
	}
}

static void draw_wild_dot(canvas_t *canvas, float x, float y, float radius, const float dark[3], const float light[3])
{
	paint_t paint = { .tip_from = 1.0f };

	memcpy(paint.dark, dark, sizeof(paint.dark));
	memcpy(paint.light, light, sizeof(paint.light));
	memcpy(paint.tip, light, sizeof(paint.tip));
	draw_segment(canvas, x, y, radius, x + 0.0005f, y, radius, 0.0f, 1.0f, &paint);
}

static void draw_wild_line(canvas_t *canvas, float ax, float ay, float cx, float cy, float bx, float by, float ra, float rb, const float dark[3], const float light[3])
{
	paint_t paint = { .tip_from = 1.0f };

	memcpy(paint.dark, dark, sizeof(paint.dark));
	memcpy(paint.light, light, sizeof(paint.light));
	memcpy(paint.tip, light, sizeof(paint.tip));
	draw_curve(canvas, ax, ay, cx, cy, bx, by, ra, rb, &paint);
}

// A round leaf held by its stalk in the notch at its back (a marsh
// marigold's kidney, a violet's heart): point 0 round .. 1 a heart's tip;
// back: how far its lobes go back, of its length; its rim scalloped; veins
// fanning out of the stalk's end; its stalk down to the picture's foot
static void draw_wild_round_leaf(canvas_t *canvas, random_t *random, float point, float side_width, float back, int scallops, float scallop,
	const float green[3], const float fresh[3], const float vein_color[3])
{
	float s = canvas->scale;
	float radius = 0.60f;
	float joint_x = 0.5f;
	float joint_y = 0.04f + radius;
	float noise = random_range(random, 0.0f, 500.0f);
	const float stalk_dark[3] = { green[0] * 1.1f, green[1] * 0.9f, green[2] };

	draw_wild_line(canvas, 0.5f, canvas->tall - 0.005f, 0.5f, canvas->tall - 0.1f, joint_x, joint_y, 0.022f, 0.018f, stalk_dark, vein_color);
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s - joint_x;
			float py = ((float)y + 0.5f) / s - joint_y;
			float out = sqrtf(px * px + py * py);
			float angle = atan2f(px, -py);
			float turn = fabsf(angle);
			float forward = 0.5f + 0.5f * cosf(angle);
			float edge = radius * mixf(back, 1.0f, powf(forward, 0.75f));
			float sideways = sinf(turn);
			float vein = 0.0f;
			float coverage;
			float share;
			float mottle;

			edge *= 1.0f + (side_width - 1.0f) * sideways * sideways;
			edge *= 1.0f - 0.10f * point * smooth_step(0.05f, 0.6f, turn) * (1.0f - smooth_step(0.6f, 1.6f, turn));
			// (the notch at its back)
			edge *= 1.0f - smooth_step(PI_F - 0.45f, PI_F - 0.12f, turn);
			edge *= 1.0f - scallop * (1.0f - powf(fabsf(sinf(angle * (float)scallops * 0.5f)), 0.6f));
			coverage = clampf((edge - out) * s + 0.5f, 0.0f, 1.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			share = out / fmaxf(edge, 1e-4f);
			// (the veins: from the stalk, bending forward a little)
			for (int v = -4; v <= 4; v++)
			{
				float way = (float)v * 0.56f * (1.0f - 0.16f * share);
				float off = fabsf(sinf(angle - way)) * out;

				if (cosf(angle - way) > 0.0f)
				{
					vein = fmaxf(vein, (1.0f - smooth_step(0.002f, 0.013f - 0.007f * share, off)) * (1.0f - 0.6f * share));
				}
			}
			mottle = fractal_noise(noise + px * 7.0f, noise + py * 7.0f, 4);
			{
				// (between the veins it swells a little)
				float swell = 0.5f + 0.5f * cosf(angle / 0.56f * 2.0f * PI_F);

				for (int k = 0; k < 3; k++)
				{
					float c = mixf(green[k], fresh[k], clampf(0.2f + 0.9f * (mottle - 0.3f), 0.0f, 1.0f));

					c *= (0.93f + 0.10f * (1.0f - swell) * share) * (px < 0.0f ? 1.05f : 0.97f);
					c = mixf(c, vein_color[k], 0.65f * vein);
					c = mixf(c, fresh[k] * 1.12f, 0.45f * smooth_step(0.94f, 1.0f, share));
					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A leaf cut to its stalk's end into pieces, each cut again into teeth (a
// buttercup's of five, a wood anemone's of three)
static void draw_wild_cut_leaf(canvas_t *canvas, random_t *random, int pieces, float spread, float narrow, const float green[3], const float fresh[3],
	const float vein_color[3])
{
	float joint_x = 0.5f;
	float joint_y = canvas->tall * 0.66f;
	const float dark[3] = { green[0] * 0.9f, green[1] * 0.85f, green[2] * 0.9f };

	draw_wild_line(canvas, 0.5f, canvas->tall - 0.005f, 0.5f, canvas->tall - 0.1f, joint_x, joint_y, 0.018f, 0.014f, dark, vein_color);
	// (the outer pieces first, the middle one over them)
	for (int order = pieces - 1; order >= 0; order--)
	{
		int place = (order + 1) / 2 * (order & 1 ? 1 : -1);
		float angle = -0.5f * PI_F + (float)place * spread + random_range(random, -0.05f, 0.05f);
		float length = (canvas->tall * 0.60f) * (1.0f - 0.10f * (float)abs(place)) * random_range(random, 0.94f, 1.02f);

		if (place != 0)
		{
			// (as far as the picture goes sideways)
			length = fminf(length, 0.47f / fmaxf(fabsf(cosf(angle)), 0.2f));
		}
		// Its side lobes, then the middle one
		for (int lobe = 0; lobe < 7; lobe++)
		{
			float from = lobe < 6 ? 0.30f + 0.17f * (float)(lobe / 2) : 0.0f;
			float aside = lobe < 6 ? (lobe & 1 ? 1.0f : -1.0f) * (0.62f - 0.06f * (float)(lobe / 2)) : 0.0f;
			float lobe_length = lobe < 6 ? length * (0.46f - 0.07f * (float)(lobe / 2)) : length;
			wild_petal_t blade = wild_petal(joint_x + cosf(angle) * length * from, joint_y + sinf(angle) * length * from, angle + aside,
				lobe_length, length * narrow * (lobe < 6 ? 0.62f : 1.0f), dark, green, fresh);

			blade.widest = lobe < 6 ? 0.42f : 0.5f;
			blade.tip = 0.95f;
			blade.foot_width = lobe < 6 ? 0.75f : 0.22f;
			blade.crease = 0.30f;
			blade.round = 0.16f;
			blade.brightness = random_range(random, 0.94f, 1.06f) * (place < 0 ? 1.04f : 0.97f);
			draw_wild_petal(canvas, &blade);
		}
		draw_wild_line(canvas, joint_x, joint_y, joint_x + cosf(angle) * length * 0.4f, joint_y + sinf(angle) * length * 0.4f, joint_x + cosf(angle) * length * 0.8f,
			joint_y + sinf(angle) * length * 0.8f, 0.006f, 0.002f, fresh, vein_color);
	}
}

// Stamens round a flower's middle: count of them, out to radius, their
// anthers over it
static void draw_wild_stamens(canvas_t *canvas, random_t *random, float x, float y, int count, float inner, float outer, float anther, const float thread[3],
	const float dark[3], const float light[3])
{
	for (int n = 0; n < count; n++)
	{
		float angle = 2.39996f * (float)n + random_range(random, -0.2f, 0.2f);
		float out = mixf(outer, inner, (float)n / (float)count) * random_range(random, 0.88f, 1.08f);
		float to_x = x + cosf(angle) * out;
		float to_y = y + sinf(angle) * out;

		draw_wild_line(canvas, x, y, 0.5f * (x + to_x), 0.5f * (y + to_y), to_x, to_y, anther * 0.3f, anther * 0.25f, thread, thread);
		draw_wild_dot(canvas, to_x, to_y, anther, dark, light);
	}
}

static const float WILD_WHITE[3] = { 0.93f, 0.94f, 0.92f };
static const float WILD_SHADED[3] = { 0.80f, 0.83f, 0.80f };
static const float WILD_STALK[3] = { 0.36f, 0.50f, 0.18f };
static const float WILD_STALK_LIGHT[3] = { 0.58f, 0.70f, 0.32f };

// A wood anemone: its flower (part 0 from above: six or seven white
// petals, a yellow ring of stamens round a green middle; 1 from below,
// flushed pink along its veins); 2 a leaf, of three cut pieces
static void draw_wood_anemone(canvas_t *canvas, random_t *random, int part)
{
	if (part == 2)
	{
		const float green[3] = { 0.20f, 0.36f, 0.12f };
		const float fresh[3] = { 0.33f, 0.50f, 0.19f };
		const float vein[3] = { 0.46f, 0.60f, 0.30f };

		draw_wild_cut_leaf(canvas, random, 3, 1.0f, 0.17f, green, fresh, vein);
		return;
	}
	const float pink[3] = { 0.86f, 0.76f, 0.80f };
	int count = 7;
	float turn = random_range(random, 0.0f, 6.28f);

	for (int n = 0; n < count; n++)
	{
		int place = (n * 2) % count;
		float angle = turn + 2.0f * PI_F * (float)place / (float)count + random_range(random, -0.06f, 0.06f);
		wild_petal_t petal = wild_petal(0.5f + cosf(angle) * 0.02f, 0.5f + sinf(angle) * 0.02f, angle, 0.455f * random_range(random, 0.93f, 1.02f), 0.145f,
			part == 0 ? WILD_SHADED : pink, WILD_WHITE, WILD_WHITE);

		petal.widest = 0.58f;
		petal.tip = 0.62f;
		petal.foot_width = 0.35f;
		petal.veins = 4;
		petal.vein = part == 0 ? 0.035f : 0.09f;
		petal.round = 0.16f;
		draw_wild_shade(canvas, 0.5f + cosf(angle) * 0.25f, 0.5f + sinf(angle) * 0.25f, 0.19f, 0.10f);
		draw_wild_petal(canvas, &petal);
	}
	if (part == 0)
	{
		const float dark[3] = { 0.72f, 0.55f, 0.06f };
		const float light[3] = { 0.98f, 0.84f, 0.22f };
		const float green_dark[3] = { 0.36f, 0.46f, 0.12f };
		const float green_light[3] = { 0.66f, 0.76f, 0.28f };

		draw_wild_shade(canvas, 0.5f, 0.5f, 0.17f, 0.22f);
		draw_wild_stamens(canvas, random, 0.5f, 0.5f, 46, 0.06f, 0.155f, 0.0165f, WILD_WHITE, dark, light);
		for (int n = 0; n < 18; n++)
		{
			float out = 0.052f * sqrtf((float)n / 18.0f);

			draw_wild_dot(canvas, 0.5f + cosf(2.4f * (float)n) * out, 0.5f + sinf(2.4f * (float)n) * out, 0.016f, green_dark, green_light);
		}
	}
	else
	{
		draw_wild_dot(canvas, 0.5f, 0.5f, 0.045f, WILD_STALK, WILD_STALK_LIGHT);
	}
}

// A snowdrop: part 0 the whole flower from the side, its stalk up behind
// it, over, and it hanging: the green ovary, three long white outer petals
// apart, between them the short inner ones, a green mark on each; 1 a
// leaf: a narrow strap, blue green, a paler line down it
static void draw_snowdrop(canvas_t *canvas, random_t *random, int part)
{
	if (part == 1)
	{
		const float foot[3] = { 0.52f, 0.62f, 0.44f };
		const float green[3] = { 0.24f, 0.39f, 0.24f };
		const float end[3] = { 0.30f, 0.46f, 0.27f };
		wild_petal_t blade = wild_petal(0.5f, canvas->tall - 0.02f, -0.5f * PI_F, canvas->tall - 0.05f, 0.42f, foot, green, end);

		blade.widest = 0.45f;
		blade.tip = 0.35f;
		blade.foot_width = 0.72f;
		blade.veins = 5;
		blade.vein = 0.06f;
		blade.crease = 0.28f;
		draw_wild_petal(canvas, &blade);
		return;
	}
	float tall = canvas->tall;
	float top = 0.07f;
	float hang = 0.24f;
	const float spathe[3] = { 0.62f, 0.70f, 0.46f };
	const float ovary_dark[3] = { 0.26f, 0.42f, 0.12f };
	const float ovary_light[3] = { 0.55f, 0.70f, 0.30f };
	const float mark[3] = { 0.33f, 0.56f, 0.14f };

	// (the stalk behind, a little aside at its top, and over)
	draw_wild_line(canvas, 0.5f, tall - 0.005f, 0.5f, tall * 0.6f, 0.44f, 0.20f, 0.024f, 0.022f, WILD_STALK, WILD_STALK_LIGHT);
	draw_wild_line(canvas, 0.44f, 0.20f, 0.40f, 0.06f, 0.36f, 0.015f, 0.026f, 0.008f, WILD_STALK, spathe);
	draw_wild_line(canvas, 0.44f, 0.19f, 0.46f, top - 0.03f, 0.50f, hang, 0.011f, 0.010f, WILD_STALK, WILD_STALK_LIGHT);
	{
		// The outer petal behind, the inner cup, then the two outer ones
		// aside and in front
		wild_petal_t back = wild_petal(0.5f, hang + 0.12f, 0.5f * PI_F, 0.52f, 0.15f, WILD_SHADED, WILD_SHADED, WILD_SHADED);

		back.brightness = 0.86f;
		draw_wild_petal(canvas, &back);
		for (int n = -1; n <= 1; n++)
		{
			wild_petal_t inner = wild_petal(0.5f + 0.045f * (float)n, hang + 0.12f, 0.5f * PI_F - 0.13f * (float)n, 0.33f, 0.095f, WILD_WHITE, WILD_WHITE, WILD_WHITE);

			inner.widest = 0.72f;
			inner.notch = 0.12f;
			inner.foot_width = 0.6f;
			inner.brightness = 0.94f;
			draw_wild_petal(canvas, &inner);
			for (int side = -1; side <= 1; side += 2)
			{
				wild_petal_t green = wild_petal(0.5f + 0.085f * (float)n, hang + 0.40f, -0.5f * PI_F + 0.55f * (float)side, 0.10f, 0.022f, mark, mark, mark);

				draw_wild_petal(canvas, &green);
			}
		}
		for (int side = -1; side <= 1; side += 2)
		{
			wild_petal_t outer = wild_petal(0.5f + 0.03f * (float)side, hang + 0.11f, 0.5f * PI_F - 0.50f * (float)side, 0.60f, 0.150f, WILD_SHADED, WILD_WHITE, WILD_WHITE);

			outer.widest = 0.62f;
			outer.tip = 0.6f;
			outer.foot_width = 0.22f;
			outer.curl = 0.10f * (float)side;
			outer.veins = 4;
			outer.vein = 0.05f;
			outer.round = 0.18f;
			draw_wild_petal(canvas, &outer);
		}
	}
	{
		wild_petal_t ovary = wild_petal(0.5f, hang - 0.01f, 0.5f * PI_F, 0.17f, 0.062f, ovary_dark, ovary_light, ovary_dark);

		ovary.foot_width = 0.5f;
		ovary.widest = 0.5f;
		ovary.round = 0.4f;
		draw_wild_petal(canvas, &ovary);
	}
	(void)random;
}

// A sweet violet: part 0 its flower from the front, its top towards the
// picture's right (add_flower_disc has that up on a head that faces the
// light): two petals up, two aside, the broad one down with its dark lines;
// 1 from behind, with the green sepals; 2 its heart shaped leaf
static void draw_violet(canvas_t *canvas, random_t *random, int part)
{
	if (part == 2)
	{
		const float green[3] = { 0.17f, 0.36f, 0.10f };
		const float fresh[3] = { 0.29f, 0.50f, 0.15f };
		const float vein[3] = { 0.42f, 0.60f, 0.25f };

		draw_wild_round_leaf(canvas, random, 1.0f, 0.86f, 0.52f, 30, 0.045f, green, fresh, vein);
		return;
	}
	const float deep[3] = { 0.24f, 0.10f, 0.42f };
	const float violet[3] = { 0.39f, 0.19f, 0.62f };
	const float pale[3] = { 0.52f, 0.31f, 0.74f };
	const float throat[3] = { 0.86f, 0.84f, 0.84f };
	// (angles from its top, how long, how wide; drawn in this order)
	const float places[5][3] = { { 0.34f, 0.42f, 0.13f }, { -0.34f, 0.42f, 0.13f }, { 1.72f, 0.40f, 0.12f }, { -1.72f, 0.40f, 0.12f }, { PI_F, 0.45f, 0.19f } };

	for (int n = 0; n < 5; n++)
	{
		float angle = places[n][0] + random_range(random, -0.05f, 0.05f);
		wild_petal_t petal = wild_petal(0.5f, 0.5f, angle, places[n][1], places[n][2], part == 0 && n >= 2 ? throat : deep, violet, pale);

		petal.widest = 0.68f;
		petal.foot_width = 0.3f;
		petal.notch = n == 4 ? 0.07f : 0.0f;
		petal.veins = 4;
		petal.vein = n == 4 && part == 0 ? 0.30f : 0.12f;
		petal.round = 0.22f;
		petal.brightness = part == 1 ? 0.9f : 1.0f;
		draw_wild_shade(canvas, 0.5f + cosf(angle) * 0.2f, 0.5f + sinf(angle) * 0.2f, 0.16f, 0.22f);
		draw_wild_petal(canvas, &petal);
	}
	if (part == 0)
	{
		const float orange_dark[3] = { 0.72f, 0.42f, 0.05f };
		const float orange[3] = { 0.95f, 0.66f, 0.14f };

		draw_wild_dot(canvas, 0.5f, 0.5f, 0.030f, orange_dark, orange);
	}
	else
	{
		for (int n = 0; n < 5; n++)
		{
			wild_petal_t sepal = wild_petal(0.5f, 0.5f, 2.0f * PI_F * (float)n / 5.0f, 0.17f, 0.04f, WILD_STALK, WILD_STALK, WILD_STALK_LIGHT);

			draw_wild_petal(canvas, &sepal);
		}
		draw_wild_dot(canvas, 0.44f, 0.5f, 0.05f, deep, pale);
	}
}

// A purple crocus: part 0 its goblet from inside (three petals over three,
// the orange stigma in its throat), 1 from outside (pale at its foot, where
// the tube goes down), 2 a leaf: a dark narrow strap, a white line down it
static void draw_crocus(canvas_t *canvas, random_t *random, int part)
{
	if (part == 2)
	{
		const float foot[3] = { 0.66f, 0.72f, 0.56f };
		const float green[3] = { 0.17f, 0.32f, 0.11f };
		const float end[3] = { 0.24f, 0.41f, 0.14f };
		const float line_dark[3] = { 0.66f, 0.74f, 0.62f };
		const float line[3] = { 0.80f, 0.86f, 0.76f };
		wild_petal_t blade = wild_petal(0.5f, canvas->tall - 0.02f, -0.5f * PI_F, canvas->tall - 0.05f, 0.40f, foot, green, end);

		blade.widest = 0.4f;
		blade.tip = 0.6f;
		blade.foot_width = 0.7f;
		draw_wild_petal(canvas, &blade);
		draw_wild_line(canvas, 0.5f, canvas->tall - 0.02f, 0.5f, canvas->tall * 0.5f, 0.5f, 0.4f, 0.085f, 0.03f, line_dark, line);
		return;
	}
	const float pale[3] = { 0.84f, 0.76f, 0.90f };
	const float lilac[3] = { 0.58f, 0.36f, 0.76f };
	const float purple[3] = { 0.44f, 0.20f, 0.64f };
	float turn = random_range(random, 0.0f, 6.28f);

	for (int n = 0; n < 6; n++)
	{
		// (three behind, three before them)
		float angle = turn + 2.0f * PI_F * (float)(n < 3 ? 2 * n : 2 * n - 5) / 6.0f;
		wild_petal_t petal = wild_petal(0.5f, 0.5f, angle, 0.49f, 0.180f, part == 0 ? lilac : pale, lilac, purple);

		petal.widest = 0.55f;
		petal.tip = 0.62f;
		petal.foot_width = 0.5f;
		petal.veins = 5;
		petal.vein = 0.14f;
		petal.round = 0.2f;
		petal.brightness = (part == 0 ? 0.92f : 1.0f) * (n < 3 ? 0.92f : 1.0f);
		draw_wild_petal(canvas, &petal);
	}
	if (part == 0)
	{
		const float orange_dark[3] = { 0.76f, 0.34f, 0.04f };
		const float orange[3] = { 0.98f, 0.62f, 0.10f };

		for (int n = 0; n < 3; n++)
		{
			float angle = turn + 0.5f + 2.0f * PI_F * (float)n / 3.0f;

			draw_wild_line(canvas, 0.5f, 0.5f, 0.5f + cosf(angle) * 0.06f, 0.5f + sinf(angle) * 0.06f, 0.5f + cosf(angle + 0.2f) * 0.15f, 0.5f + sinf(angle + 0.2f) * 0.15f,
				0.012f, 0.024f, orange_dark, orange);
		}
	}
}

// A lily of the valley: part 0 its spray of white bells from the side,
// nodding either side of the stalk, smaller up it, buds at its tip; 1 its
// leaf: broad, pointed, its veins along it
static void draw_lily_of_the_valley(canvas_t *canvas, random_t *random, int part)
{
	if (part == 1)
	{
		const float foot[3] = { 0.42f, 0.56f, 0.24f };
		const float green[3] = { 0.17f, 0.37f, 0.11f };
		const float fresh[3] = { 0.25f, 0.46f, 0.15f };
		wild_petal_t blade = wild_petal(0.5f, canvas->tall - 0.02f, -0.5f * PI_F, canvas->tall - 0.05f, 0.46f, foot, green, fresh);

		blade.widest = 0.46f;
		blade.tip = 0.85f;
		blade.foot_width = 0.13f;
		blade.veins = 9;
		blade.vein = 0.11f;
		blade.crease = 0.12f;
		blade.round = 0.18f;
		draw_wild_petal(canvas, &blade);
		return;
	}
	float tall = canvas->tall;
	const int bells = 11;

	draw_wild_line(canvas, 0.5f, tall - 0.005f, 0.48f, tall * 0.5f, 0.52f, 0.05f, 0.022f, 0.008f, WILD_STALK, WILD_STALK_LIGHT);
	// (from the tip down: the lower ones, larger, over them)
	for (int n = bells - 1; n >= 0; n--)
	{
		float share = (float)n / (float)(bells - 1);
		float side = n & 1 ? 1.0f : -1.0f;
		float from_y = mixf(tall * 0.80f, 0.10f, share);
		float size = mixf(0.170f, 0.055f, powf(share, 1.3f)) * random_range(random, 0.93f, 1.05f);
		float x = 0.5f + side * mixf(0.215f, 0.05f, share) * random_range(random, 0.85f, 1.1f);
		float y = from_y + size * 0.15f;
		float dome[3] = { mixf(0.93f, 0.80f, share * share), mixf(0.94f, 0.88f, share * share), mixf(0.90f, 0.62f, share * share) };

		draw_wild_line(canvas, 0.5f, from_y + 0.03f, 0.5f + (x - 0.5f) * 0.7f, from_y - 0.05f, x, y, 0.009f, 0.007f, WILD_STALK, WILD_STALK_LIGHT);
		if (n >= bells - 2)
		{
			draw_wild_dot(canvas, x, y + size * 0.4f, size * 0.45f, WILD_STALK_LIGHT, dome);
			continue;
		}
		draw_wild_shade(canvas, x, y + size * 0.55f, size * 0.72f, 0.25f);
		// (its rim's points, turned out, then the globe)
		for (int k = -1; k <= 1; k++)
		{
			wild_petal_t point = wild_petal(x + 0.30f * size * (float)k, y + size * 0.86f, 0.5f * PI_F - 0.75f * (float)k, size * 0.36f, size * 0.17f, WILD_SHADED, WILD_WHITE, WILD_WHITE);

			point.widest = 0.35f;
			point.tip = 1.0f;
			point.foot_width = 0.95f;
			draw_wild_petal(canvas, &point);
		}
		{
			wild_petal_t globe = wild_petal(x, y - size * 0.05f, 0.5f * PI_F, size * 1.12f, size * 0.56f, dome, dome, WILD_SHADED);

			globe.widest = 0.55f;
			globe.tip = 0.28f;
			globe.foot_width = 0.35f;
			globe.round = 0.34f;
			draw_wild_petal(canvas, &globe);
		}
	}
}

// A yellow flower of five petals: a meadow buttercup's (part 0 above, 1
// below with its hairy sepals, 2 its leaf cut in five) or a marsh
// marigold's (3 above, 4 below, 5 its kidney leaf): glossy, a ring of
// stamens round a green middle
static void draw_buttercups(canvas_t *canvas, random_t *random, int part)
{
	bool marsh = part >= 3;
	bool under = part == 1 || part == 4;

	if (part == 2)
	{
		const float green[3] = { 0.19f, 0.36f, 0.11f };
		const float fresh[3] = { 0.32f, 0.50f, 0.18f };
		const float vein[3] = { 0.48f, 0.62f, 0.30f };

		draw_wild_cut_leaf(canvas, random, 5, 0.82f, 0.115f, green, fresh, vein);
		return;
	}
	if (part == 5)
	{
		const float green[3] = { 0.15f, 0.36f, 0.09f };
		const float fresh[3] = { 0.26f, 0.50f, 0.13f };
		const float vein[3] = { 0.42f, 0.62f, 0.24f };

		draw_wild_round_leaf(canvas, random, 0.0f, 0.90f, 0.66f, 44, 0.035f, green, fresh, vein);
		return;
	}
	const float foot[3] = { 0.80f, 0.60f, 0.03f };
	const float yellow[3] = { 0.97f, 0.82f, 0.06f };
	const float end[3] = { 0.98f, 0.87f, 0.13f };
	const float back[3] = { 0.84f, 0.74f, 0.16f };
	const float marsh_yellow[3] = { 0.96f, 0.74f, 0.03f };
	const float marsh_end[3] = { 0.98f, 0.79f, 0.06f };
	float turn = random_range(random, 0.0f, 6.28f);

	for (int n = 0; n < 5; n++)
	{
		int place = (n * 2) % 5;
		float angle = turn + 2.0f * PI_F * (float)place / 5.0f + random_range(random, -0.05f, 0.05f);
		wild_petal_t petal = wild_petal(0.5f, 0.5f, angle, 0.47f * random_range(random, 0.95f, 1.02f), marsh ? 0.195f : 0.235f, under ? back : foot,
			under ? back : (marsh ? marsh_yellow : yellow), marsh ? marsh_end : end);

		petal.widest = marsh ? 0.56f : 0.66f;
		petal.tip = marsh ? 0.55f : 0.42f;
		petal.foot_width = 0.25f;
		petal.notch = marsh ? 0.0f : 0.04f;
		petal.veins = 5;
		petal.vein = 0.045f;
		petal.round = 0.14f;
		draw_wild_shade(canvas, 0.5f + cosf(angle) * 0.24f, 0.5f + sinf(angle) * 0.24f, 0.24f, 0.14f);
		draw_wild_petal(canvas, &petal);
	}
	if (under)
	{
		const float sepal_foot[3] = { 0.46f, 0.56f, 0.16f };
		const float sepal_end[3] = { 0.72f, 0.72f, 0.26f };

		for (int n = 0; n < (marsh ? 0 : 5); n++)
		{
			wild_petal_t sepal = wild_petal(0.5f, 0.5f, turn + 2.0f * PI_F * ((float)n + 0.5f) / 5.0f, 0.26f, 0.065f, sepal_foot, sepal_foot, sepal_end);

			sepal.tip = 0.8f;
			sepal.widest = 0.45f;
			draw_wild_petal(canvas, &sepal);
		}
		draw_wild_dot(canvas, 0.5f, 0.5f, 0.045f, WILD_STALK, WILD_STALK_LIGHT);
		return;
	}
	{
		const float dark[3] = { 0.70f, 0.50f, 0.02f };
		const float light[3] = { 0.98f, 0.80f, 0.14f };
		const float green_dark[3] = { 0.42f, 0.50f, 0.08f };
		const float green_light[3] = { 0.70f, 0.76f, 0.20f };

		draw_wild_shade(canvas, 0.5f, 0.5f, 0.19f, 0.30f);
		draw_wild_stamens(canvas, random, 0.5f, 0.5f, 60, 0.06f, marsh ? 0.19f : 0.16f, 0.0165f, yellow, dark, light);
		for (int n = 0; n < 16; n++)
		{
			float out = 0.055f * sqrtf((float)n / 16.0f);

			draw_wild_dot(canvas, 0.5f + cosf(2.4f * (float)n) * out, 0.5f + sinf(2.4f * (float)n) * out, 0.018f, green_dark, green_light);
		}
	}
}

// A foxglove: part 0 its bell from inside (pale down its floor, dark spots
// ringed in white), 1 from outside, 2 its leaf: long, its rim toothed, its
// veins a net
static void draw_foxglove(canvas_t *canvas, random_t *random, int part)
{
	if (part == 2)
	{
		const float foot[3] = { 0.44f, 0.54f, 0.32f };
		const float green[3] = { 0.24f, 0.40f, 0.18f };
		const float fresh[3] = { 0.32f, 0.47f, 0.23f };
		wild_petal_t blade = wild_petal(0.5f, canvas->tall - 0.02f, -0.5f * PI_F, canvas->tall - 0.05f, 0.45f, foot, green, fresh);

		blade.widest = 0.52f;
		blade.tip = 0.8f;
		blade.foot_width = 0.14f;
		blade.teeth = 26;
		blade.tooth = 0.05f;
		blade.veins = 9;
		blade.vein = -0.22f;
		blade.feathered = true;
		blade.crease = 0.55f;
		blade.round = 0.18f;
		draw_wild_petal(canvas, &blade);
		return;
	}
	float s = canvas->scale;
	const float rim[3] = { 0.80f, 0.36f, 0.64f };
	const float wall[3] = { 0.68f, 0.24f, 0.52f };
	const float floor_pale[3] = { 0.93f, 0.80f, 0.88f };
	const float throat[3] = { 0.42f, 0.14f, 0.32f };
	const float crown[3] = { 0.52f, 0.50f, 0.30f };
	float noise = random_range(random, 0.0f, 300.0f);

	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float px = ((float)x + 0.5f) / s - 0.5f;
			float py = ((float)y + 0.5f) / s - 0.5f;
			float out = sqrtf(px * px + py * py) * 2.0f;
			float angle = atan2f(py, px);
			// (five shallow lobes, the lowest the longest)
			float edge = 0.90f + 0.055f * cosf(5.0f * angle) + 0.03f * cosf(angle);
			float coverage = clampf((edge - out) * 0.5f * s + 0.5f, 0.0f, 1.0f);
			float share = out / edge;
			float low = smooth_step(-0.2f, 0.9f, cosf(angle));

			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				float c;

				if (part == 0)
				{
					c = mixf(throat[k], wall[k], smooth_step(0.05f, 0.65f, share));
					c = mixf(c, floor_pale[k], 0.80f * low * smooth_step(0.2f, 0.6f, share) * (1.0f - 0.6f * smooth_step(0.86f, 1.0f, share)));
					c = mixf(c, rim[k], smooth_step(0.84f, 0.98f, share) * 0.8f);
				}
				else
				{
					c = mixf(crown[k], wall[k], smooth_step(0.14f, 0.24f, share));
					c = mixf(c, rim[k], smooth_step(0.3f, 1.0f, share));
					c *= 0.97f + 0.05f * cosf(angle * 10.0f);
				}
				c *= 0.95f + 0.10f * fractal_noise(noise + px * 12.0f, noise + py * 12.0f, 3);
				pixel[k] = c * coverage;
			}
			pixel[3] = coverage;
		}
	}
	if (part == 0)
	{
		const float ring[3] = { 0.96f, 0.90f, 0.93f };
		const float spot[3] = { 0.34f, 0.05f, 0.20f };

		for (int n = 0; n < 34; n++)
		{
			float angle = random_range(random, -1.05f, 1.05f);
			float out = random_range(random, 0.14f, 0.40f);
			float size = random_range(random, 0.009f, 0.017f);
			float x = 0.5f + cosf(angle) * out;
			float y = 0.5f + sinf(angle) * out;

			draw_wild_dot(canvas, x, y, size * 1.8f, ring, ring);
			draw_wild_dot(canvas, x, y, size, spot, spot);
		}
	}
	else
	{
		for (int n = 0; n < 5; n++)
		{
			wild_petal_t sepal = wild_petal(0.5f, 0.5f, 2.0f * PI_F * (float)n / 5.0f, 0.15f, 0.05f, WILD_STALK, WILD_STALK, WILD_STALK_LIGHT);

			sepal.tip = 0.8f;
			draw_wild_petal(canvas, &sepal);
		}
	}
}

// A fireweed (rosebay willowherb): part 0 its flower from the front (four
// broad petals, four dark sepals between them, white stamens and a long
// style), 1 from behind, 2 its leaf: long, narrow, a pale line down it; 3
// its spike's tip: red buds hanging out from it, smaller up it
static void draw_fireweed(canvas_t *canvas, random_t *random, int part)
{
	const float sepal_color[3] = { 0.50f, 0.13f, 0.34f };
	const float pink[3] = { 0.80f, 0.33f, 0.70f };
	const float pale[3] = { 0.87f, 0.46f, 0.79f };
	const float deep[3] = { 0.66f, 0.20f, 0.54f };

	if (part == 2)
	{
		const float foot[3] = { 0.40f, 0.50f, 0.22f };
		const float green[3] = { 0.21f, 0.37f, 0.13f };
		const float fresh[3] = { 0.29f, 0.45f, 0.17f };
		wild_petal_t blade = wild_petal(0.5f, canvas->tall - 0.02f, -0.5f * PI_F, canvas->tall - 0.05f, 0.44f, foot, green, fresh);

		blade.widest = 0.34f;
		blade.tip = 0.95f;
		blade.foot_width = 0.3f;
		blade.veins = 12;
		blade.vein = 0.07f;
		blade.feathered = true;
		blade.crease = 0.75f;
		draw_wild_petal(canvas, &blade);
		return;
	}
	if (part == 3)
	{
		const float stem_dark[3] = { 0.42f, 0.16f, 0.22f };
		const float stem[3] = { 0.62f, 0.30f, 0.36f };
		const float bud_dark[3] = { 0.44f, 0.10f, 0.28f };
		const float bud[3] = { 0.70f, 0.28f, 0.50f };
		float tall = canvas->tall;
		const int buds = 22;

		draw_wild_line(canvas, 0.5f, tall - 0.005f, 0.5f, tall * 0.5f, 0.5f, 0.06f, 0.030f, 0.010f, stem_dark, stem);
		for (int n = buds - 1; n >= 0; n--)
		{
			float share = (float)n / (float)(buds - 1);
			float side = n & 1 ? 1.0f : -1.0f;
			float y = mixf(tall * 0.80f, 0.05f, share);
			float reach = mixf(0.40f, 0.035f, powf(share, 0.85f)) * (n % 4 < 2 ? 1.0f : 0.55f);
			float length = mixf(0.24f, 0.07f, share);
			// (the lower ones hang, the topmost stand up)
			float way = mixf(0.55f, -1.1f, share);
			float x = 0.5f + side * reach * 0.55f;
			wild_petal_t shape;

			draw_wild_line(canvas, 0.5f, y, 0.5f + side * reach * 0.3f, y - 0.02f, x, y + 0.02f * (1.0f - share), 0.013f, 0.011f, stem_dark, stem);
			shape = wild_petal(x, y + 0.02f * (1.0f - share), side > 0.0f ? way : PI_F - way, length, length * 0.21f, bud_dark, bud, bud_dark);
			shape.widest = 0.5f;
			shape.tip = 0.8f;
			shape.foot_width = 0.4f;
			shape.round = 0.35f;
			draw_wild_petal(canvas, &shape);
		}
		return;
	}
	float turn = 0.78f;

	for (int n = 0; n < 4; n++)
	{
		wild_petal_t sepal = wild_petal(0.5f, 0.5f, turn + 0.25f * PI_F + 0.5f * PI_F * (float)n, 0.44f, 0.05f, sepal_color, sepal_color, sepal_color);

		sepal.tip = 0.9f;
		draw_wild_petal(canvas, &sepal);
	}
	for (int n = 0; n < 4; n++)
	{
		// (the upper two and the lower two a little nearer each other)
		float angle = turn + 0.5f * PI_F * (float)n + (n & 1 ? 0.08f : -0.08f);
		wild_petal_t petal = wild_petal(0.5f, 0.5f, angle, 0.46f, 0.205f, deep, pink, pale);

		petal.widest = 0.64f;
		petal.foot_width = 0.16f;
		petal.notch = 0.05f;
		petal.veins = 5;
		petal.vein = 0.11f;
		petal.round = 0.16f;
		draw_wild_petal(canvas, &petal);
	}
	if (part == 1)
	{
		for (int n = 0; n < 4; n++)
		{
			wild_petal_t sepal = wild_petal(0.5f, 0.5f, turn + 0.25f * PI_F + 0.5f * PI_F * (float)n, 0.44f, 0.05f, sepal_color, sepal_color, sepal_color);

			sepal.tip = 0.9f;
			draw_wild_petal(canvas, &sepal);
		}
		return;
	}
	{
		const float thread[3] = { 0.94f, 0.86f, 0.93f };
		const float anther_dark[3] = { 0.44f, 0.14f, 0.24f };
		const float anther[3] = { 0.66f, 0.30f, 0.38f };

		for (int n = 0; n < 8; n++)
		{
			float angle = -0.35f + 0.24f * ((float)n - 3.5f) + random_range(random, -0.05f, 0.05f);
			float out = random_range(random, 0.20f, 0.29f);
			float x = 0.5f + cosf(angle) * out;
			float y = 0.5f + sinf(angle) * out;

			draw_wild_line(canvas, 0.5f, 0.5f, 0.5f + cosf(angle - 0.15f) * out * 0.6f, 0.5f + sinf(angle - 0.15f) * out * 0.6f, x, y, 0.010f, 0.007f, thread, thread);
			draw_wild_dot(canvas, x, y, 0.021f, anther_dark, anther);
		}
		draw_wild_dot(canvas, 0.5f, 0.5f, 0.036f, thread, WILD_WHITE);
	}
}

// A wild carrot: part 0 its umbel from above (some thirty little umbels of
// tiny white flowers, a dark one in the middle), 1 from below (its rays,
// the feathery bracts under them), 2 its leaf, cut and cut again
static void draw_wild_carrot(canvas_t *canvas, random_t *random, int part)
{
	if (part == 2)
	{
		const float green[3] = { 0.20f, 0.37f, 0.12f };
		const float fresh[3] = { 0.33f, 0.50f, 0.20f };
		const float dark[3] = { 0.18f, 0.32f, 0.11f };
		float tall = canvas->tall;
		const int pairs = 5;

		draw_wild_line(canvas, 0.5f, tall - 0.005f, 0.5f, tall * 0.5f, 0.5f, 0.10f, 0.016f, 0.007f, WILD_STALK, WILD_STALK_LIGHT);
		for (int n = 0; n < pairs * 2 + 1; n++)
		{
			float share = (float)(n / 2) / (float)pairs;
			bool end = n == pairs * 2;
			float side = n & 1 ? 1.0f : -1.0f;
			float from_y = end ? 0.24f : mixf(tall * 0.74f, 0.30f, share);
			float angle = end ? -0.5f * PI_F : -0.5f * PI_F + side * mixf(1.22f, 0.80f, share);
			float length = end ? 0.22f : 0.50f * (1.0f - 0.55f * share);

			draw_wild_line(canvas, 0.5f, from_y, 0.5f + cosf(angle) * length * 0.5f, from_y + sinf(angle) * length * 0.5f, 0.5f + cosf(angle) * length * 0.9f,
				from_y + sinf(angle) * length * 0.9f, 0.009f, 0.005f, dark, green);
			for (int k = 0; k < 7; k++)
			{
				float at = k == 6 ? 0.68f : 0.30f + 0.20f * (float)(k / 2);
				float lobe_angle = k == 6 ? angle : angle + (k & 1 ? 0.80f : -0.80f);
				float lobe_length = length * (k == 6 ? 0.36f : 0.36f * (1.0f - 0.40f * at));
				wild_petal_t lobe = wild_petal(0.5f + cosf(angle) * length * at, from_y + sinf(angle) * length * at, lobe_angle, lobe_length, lobe_length * 0.21f,
					dark, green, fresh);

				lobe.widest = 0.5f;
				lobe.tip = 0.9f;
				lobe.teeth = 2;
				lobe.tooth = 0.35f;
				lobe.crease = 0.2f;
				lobe.brightness = random_range(random, 0.92f, 1.08f);
				draw_wild_petal(canvas, &lobe);
			}
		}
		return;
	}
	const int umbels = 38;
	float turn = random_range(random, 0.0f, 6.28f);

	if (part == 1)
	{
		const float bract_dark[3] = { 0.26f, 0.40f, 0.14f };
		const float bract[3] = { 0.44f, 0.58f, 0.24f };

		for (int n = 0; n < 22; n++)
		{
			float angle = turn + 2.0f * PI_F * (float)n / 22.0f;
			float out = n & 1 ? 0.40f : 0.34f;

			draw_wild_line(canvas, 0.5f, 0.5f, 0.5f + cosf(angle + 0.05f) * out * 0.5f, 0.5f + sinf(angle + 0.05f) * out * 0.5f, 0.5f + cosf(angle) * out,
				0.5f + sinf(angle) * out, 0.010f, 0.008f, WILD_STALK, WILD_STALK_LIGHT);
			for (int k = 0; k < 6; k++)
			{
				float away = 2.4f * (float)k;

				draw_wild_dot(canvas, 0.5f + cosf(angle) * (out + 0.03f) + cosf(away) * 0.028f, 0.5f + sinf(angle) * (out + 0.03f) + sinf(away) * 0.028f, 0.019f, WILD_SHADED, WILD_WHITE);
			}
		}
		for (int n = 0; n < 9; n++)
		{
			float angle = turn + 0.2f + 2.0f * PI_F * (float)n / 9.0f;

			for (int k = -1; k <= 1; k++)
			{
				wild_petal_t shape = wild_petal(0.5f + cosf(angle) * (k == 0 ? 0.0f : 0.11f), 0.5f + sinf(angle) * (k == 0 ? 0.0f : 0.11f), angle + 0.5f * (float)k,
					k == 0 ? 0.25f : 0.10f, 0.010f, bract_dark, bract, bract);

				shape.tip = 0.8f;
				draw_wild_petal(canvas, &shape);
			}
		}
		draw_wild_dot(canvas, 0.5f, 0.5f, 0.035f, WILD_STALK, WILD_STALK_LIGHT);
		return;
	}
	for (int n = 0; n < umbels; n++)
	{
		float share = sqrtf(((float)n + 0.5f) / (float)umbels);
		float angle = turn + 2.39996f * (float)n;
		float x = 0.5f + cosf(angle) * 0.40f * share;
		float y = 0.5f + sinf(angle) * 0.40f * share;
		float size = mixf(0.056f, 0.076f, share);
		const float under_color[3] = { 0.62f, 0.68f, 0.50f };

		// (its green showing between its flowers)
		draw_wild_dot(canvas, x, y, size * 0.70f, under_color, under_color);
		for (int k = 0; k < 17; k++)
		{
			float out = size * sqrtf(((float)k + 0.3f) / 17.0f);
			float away = 2.39996f * (float)k + (float)n;
			float light = random_range(random, 0.88f, 1.0f);
			const float dark[3] = { 0.80f * light, 0.82f * light, 0.76f * light };
			const float white[3] = { 0.95f * light, 0.95f * light, 0.92f * light };

			draw_wild_dot(canvas, x + cosf(away) * out, y + sinf(away) * out, size * random_range(random, 0.17f, 0.23f), dark, white);
		}
	}
	{
		const float dark[3] = { 0.20f, 0.03f, 0.08f };
		const float red[3] = { 0.40f, 0.08f, 0.16f };

		for (int n = 0; n < 5; n++)
		{
			draw_wild_dot(canvas, 0.5f + 0.012f * cosf(1.26f * (float)n), 0.5f + 0.012f * sinf(1.26f * (float)n), 0.012f, dark, red);
		}
	}
}

// The wild flowers' pictures by their kinds' names, how tall each is (of
// its width), what draws it and which part of it
typedef struct
{
	const char *kind;
	float tall;
	void (*draw)(canvas_t *canvas, random_t *random, int part);
	int part;
} wild_picture_t;

static const wild_picture_t wild_pictures[] =
{
	{ "wood_anemone_flower", 1.0f, draw_wood_anemone, 0 },
	{ "wood_anemone_flower_under", 1.0f, draw_wood_anemone, 1 },
	{ "wood_anemone_leaf", 1.1f, draw_wood_anemone, 2 },
	{ "snowdrop_flower", 1.6f, draw_snowdrop, 0 },
	{ "snowdrop_leaf", 10.0f, draw_snowdrop, 1 },
	{ "violet_flower", 1.0f, draw_violet, 0 },
	{ "violet_flower_under", 1.0f, draw_violet, 1 },
	{ "violet_leaf", 1.2f, draw_violet, 2 },
	{ "crocus_flower", 1.0f, draw_crocus, 0 },
	{ "crocus_flower_under", 1.0f, draw_crocus, 1 },
	{ "crocus_leaf", 14.0f, draw_crocus, 2 },
	{ "lily_of_the_valley_bells", 2.2f, draw_lily_of_the_valley, 0 },
	{ "lily_of_the_valley_leaf", 2.4f, draw_lily_of_the_valley, 1 },
	{ "buttercup_flower", 1.0f, draw_buttercups, 0 },
	{ "buttercup_flower_under", 1.0f, draw_buttercups, 1 },
	{ "buttercup_leaf", 1.1f, draw_buttercups, 2 },
	{ "marsh_marigold_flower", 1.0f, draw_buttercups, 3 },
	{ "marsh_marigold_flower_under", 1.0f, draw_buttercups, 4 },
	{ "marsh_marigold_leaf", 1.2f, draw_buttercups, 5 },
	{ "foxglove_flower", 1.0f, draw_foxglove, 0 },
	{ "foxglove_flower_under", 1.0f, draw_foxglove, 1 },
	{ "foxglove_leaf", 2.4f, draw_foxglove, 2 },
	{ "fireweed_flower", 1.0f, draw_fireweed, 0 },
	{ "fireweed_flower_under", 1.0f, draw_fireweed, 1 },
	{ "fireweed_leaf", 6.0f, draw_fireweed, 2 },
	{ "fireweed_buds", 2.0f, draw_fireweed, 3 },
	{ "wild_carrot_head", 1.0f, draw_wild_carrot, 0 },
	{ "wild_carrot_head_under", 1.0f, draw_wild_carrot, 1 },
	{ "wild_carrot_leaf", 1.8f, draw_wild_carrot, 2 },
};

static const wild_picture_t *find_wild_picture(const char *kind)
{
	for (size_t i = 0; i < sizeof(wild_pictures) / sizeof(wild_pictures[0]); i++)
	{
		if (strcmp(wild_pictures[i].kind, kind) == 0)
		{
			return &wild_pictures[i];
		}
	}
	return NULL;
}

// A stinging nettle's flower spray (a fruit card out of a leaf's foot,
// standing out sideways): a thin axis out from the picture's foot,
// branching either side (the branches shorter to its tip, leaning out
// towards it), axis and branches thick with fluffy clumps of tiny
// whitish-green flowers
static void draw_nettle_flowers(canvas_t *canvas, random_t *random)
{
	float s = canvas->scale;
	float tall = canvas->tall;
	int branches = 7 + (int)(random_float(random) * 4.0f);
	const float pale[3] = { 0.80f, 0.86f, 0.66f };
	const float green[3] = { 0.50f, 0.60f, 0.34f };
	const float stem[3] = { 0.40f, 0.50f, 0.26f };
	float length = tall * 0.95f;

	for (int b = -1; b < branches; b++)
	{
		// (b -1: the axis; the others off it, either side in turn)
		float t0 = b < 0 ? 0.0f : 0.12f + 0.8f * (float)b / (float)branches;
		float side = (b & 1) ? 1.0f : -1.0f;
		float reach = b < 0 ? length : (0.42f * (1.0f - 0.6f * t0)) * random_range(random, 0.8f, 1.15f);
		float angle = b < 0 ? 0.0f : side * random_range(random, 0.55f, 0.85f);
		float ax = 0.5f;
		float ay = tall - 0.02f - length * t0;
		int steps = (int)(reach * s * 0.8f) + 2;

		for (int step = 0; step < steps; step++)
		{
			float u = (float)step / (float)(steps - 1);
			// (each branch curving a little towards the axis's tip)
			float bend = angle * (1.0f - 0.35f * u);
			float bx = ax + sinf(bend) * reach * u;
			float by = ay - cosf(bend) * reach * u;
			// (flowers from a little way out on each; the axis's foot bare)
			bool flowers = b < 0 ? u > 0.12f : u > 0.1f;
			float clump = flowers ? (0.035f + 0.02f * value_noise((float)b * 7.0f, u * 9.0f)) * (1.0f - 0.4f * u) : 0.012f;
			int cx = (int)(bx * s);
			int cy = (int)(by * s);
			int reach_pixels = (int)(clump * s) + 2;

			for (int y = cy - reach_pixels; y <= cy + reach_pixels; y++)
			{
				for (int x = cx - reach_pixels; x <= cx + reach_pixels; x++)
				{
					float *pixel;
					float dx;
					float dy;
					float distance;
					float coverage;
					float fluff;

					if (x < 0 || y < 0 || x >= canvas->width || y >= canvas->height)
					{
						continue;
					}
					pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
					dx = ((float)x + 0.5f) / s - bx;
					dy = ((float)y + 0.5f) / s - by;
					distance = sqrtf(dx * dx + dy * dy);
					fluff = flowers ? smooth_step(0.35f, 0.7f, value_noise((float)x * 0.45f, (float)y * 0.45f)) : 1.0f;
					coverage = clampf((clump - distance) * s + 0.5f, 0.0f, 1.0f) * fluff;
					if (coverage <= pixel[3] * 0.98f && coverage < 0.99f)
					{
						continue;
					}
					for (int k = 0; k < 3; k++)
					{
						float c = flowers ? mixf(green[k], pale[k], 0.4f + 0.6f * value_noise((float)x * 0.9f, (float)y * 0.9f)) : stem[k];

						pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
					}
					pixel[3] = coverage + pixel[3] * (1.0f - coverage);
				}
			}
		}
	}
}

// --- Bellflower, celandine, clover ------------------------------------------------------

// A round-ish thing of overlapping lobes about the picture's middle: out to
// radius at each lobe's middle, in to radius * waist between them, sharper
// to a point with pointed; its edge's distance inside (negative outside)
static float lobed_inside(float dx, float dy, float turn, int lobes, float radius, float waist, float pointed)
{
	float r = sqrtf(dx * dx + dy * dy);
	float sector = (atan2f(dy, dx) - turn) * (float)lobes / (2.0f * PI_F);
	float in_lobe = fabsf(sector - roundf(sector)) * 2.0f;
	float edge = radius * (waist + (1.0f - waist) * powf(fmaxf(cosf(in_lobe * 0.5f * PI_F), 0.0f), pointed));

	return edge - r;
}

// Part 0: a harebell-like bellflower's (Campanula patula) bell from inside:
// five pointed lobes, violet-blue, fine darker veins out from its throat,
// its throat paler, the white style in the middle; 1: from outside, its
// violet darker, five narrow green calyx teeth at the middle. 2, 3, 4: a
// greater celandine's (Chelidonium majus) flower from above (four round
// yellow petals, a crowd of yellow stamens), from below (paler), its leaf
// (cut into rounded, lobed leaflets, blue-green, paler veins). 5: a
// clover's leaf (three round leaflets from the foot's stalk, a pale
// chevron on each); 6, 7: a white and a red clover's head (a ball of tiny
// tubular florets, the white's lowest ones brownish, the red's pink-purple)
static void draw_meadow_small(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	float turn = random_range(random, 0.0f, 2.0f * PI_F);

	if (part == 4)
	{
		// The celandine's leaf: leaflets either side of a midrib, the end
		// one biggest, each round and lobed: drawn as lobed blobs
		float foot_y = canvas->tall - 0.03f;
		float length = canvas->tall - 0.1f;
		int pairs = 3;
		float centers[7][3];
		int count = 0;
		const float green[3] = { 0.36f, 0.50f, 0.36f };

		for (int p = 0; p < pairs; p++)
		{
			float t = 0.25f + 0.22f * (float)p;
			float size = 0.12f + 0.025f * (float)p;

			for (int side = -1; side <= 1; side += 2)
			{
				centers[count][0] = 0.5f + (float)side * (size + 0.04f);
				centers[count][1] = foot_y - length * t;
				centers[count][2] = size;
				count++;
			}
		}
		centers[count][0] = 0.5f;
		centers[count][1] = foot_y - length * 0.86f;
		centers[count][2] = 0.2f;
		count++;
		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / length;
				float coverage = (t > 0.0f && t < 0.86f) ? clampf((0.018f - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f) : 0.0f;
				float vein = coverage;

				for (int n = 0; n < count; n++)
				{
					float inside = lobed_inside(px - centers[n][0], py - centers[n][1], turn + (float)n, 5, centers[n][2], 0.78f, 0.5f);

					coverage = fmaxf(coverage, clampf(inside * s + 0.5f, 0.0f, 1.0f));
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float mottle = fractal_noise(noise_x + px * 8.0f, noise_y + py * 8.0f, 3);
					float c = green[k] * (0.85f + 0.3f * mottle);

					c = mixf(c, 0.7f * green[k] + 0.25f, vein * 0.6f);
					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	if (part == 5)
	{
		// The clover's leaf: three round leaflets fanning from a point
		// near the picture's top, its long stalk under it down to the foot
		const float green[3] = { 0.24f, 0.44f, 0.18f };
		const float chevron[3] = { 0.62f, 0.72f, 0.56f };
		float hub_x = 0.5f;
		float hub_y = 0.6f;

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float coverage = py > hub_y ? clampf((0.025f - fabsf(px - hub_x)) * s + 0.5f, 0.0f, 1.0f) : 0.0f;
				float mark = 0.0f;
				float vein = 0.0f;

				for (int n = 0; n < 3; n++)
				{
					float angle = (float)(n - 1) * 1.15f;
					float ax = sinf(angle);
					float ay = -cosf(angle);
					float lx = px - (hub_x + ax * 0.26f);
					float ly = py - (hub_y + ay * 0.26f);
					float along = lx * ax + ly * ay;
					float across = -lx * ay + ly * ax;
					// (an oval, its notch at the outer end)
					float r = sqrtf(along * along / (0.25f * 0.25f) + across * across / (0.2f * 0.2f));
					float leaflet = clampf((1.0f - r) * 0.2f * s + 0.5f, 0.0f, 1.0f);

					if (leaflet > 0.0f)
					{
						float chevron_line = fabsf(along - (0.02f - 1.2f * fabsf(across)));

						mark = fmaxf(mark, (1.0f - smooth_step(0.015f, 0.04f, chevron_line)) * leaflet);
						vein = fmaxf(vein, (1.0f - smooth_step(0.004f, 0.012f, fabsf(across))) * leaflet);
					}
					coverage = fmaxf(coverage, leaflet);
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float mottle = fractal_noise(noise_x + px * 8.0f, noise_y + py * 8.0f, 3);
					float c = green[k] * (0.85f + 0.3f * mottle);

					c = mixf(c, chevron[k], mark * 0.35f);
					c = mixf(c, 0.8f * green[k] + 0.1f, vein * 0.4f);
					pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float dx = ((float)x + 0.5f) / s - 0.5f;
			float dy = ((float)y + 0.5f) / s - 0.5f;
			float r = sqrtf(dx * dx + dy * dy);
			float angle = atan2f(dy, dx);
			float coverage;
			float color[3];

			if (part <= 1)
			{
				const float violet[3] = { 0.50f, 0.42f, 0.86f };
				const float throat[3] = { 0.78f, 0.76f, 0.95f };
				const float green[3] = { 0.30f, 0.44f, 0.18f };
				float inside = lobed_inside(dx, dy, turn, 5, 0.47f, 0.6f, 2.0f);
				float veins = (1.0f - smooth_step(0.1f, 0.5f, fabsf(sinf((angle - turn) * 15.0f)))) * smooth_step(0.1f, 0.3f, r);

				coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = part == 0 ? mixf(throat[k], violet[k], smooth_step(0.05f, 0.3f, r)) : violet[k] * 0.8f;

					c *= 1.0f - 0.12f * veins;
					c *= 1.0f - 0.2f * (1.0f - smooth_step(0.0f, 0.02f, inside));
					color[k] = c;
				}
				if (part == 0)
				{
					// The style: white, three-forked
					float style = clampf((0.025f - r) * s + 0.5f, 0.0f, 1.0f);

					for (int arm = 0; arm < 3; arm++)
					{
						float a = turn + 2.0f * PI_F * (float)arm / 3.0f;
						float along = dx * cosf(a) + dy * sinf(a);
						float across = -dx * sinf(a) + dy * cosf(a);

						if (along > 0.0f && along < 0.06f)
						{
							style = fmaxf(style, clampf((0.008f - fabsf(across)) * s + 0.5f, 0.0f, 1.0f));
						}
					}
					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], 0.95f, style);
					}
				}
				else
				{
					// The calyx: five narrow green teeth
					float teeth = lobed_inside(dx, dy, turn + PI_F / 5.0f, 5, 0.2f, 0.25f, 3.0f);
					float calyx = clampf(teeth * s + 0.5f, 0.0f, 1.0f);

					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], green[k], calyx);
					}
				}
			}
			else if (part <= 3)
			{
				const float yellow[3] = { 0.98f, 0.82f, 0.10f };
				const float stamen[3] = { 0.96f, 0.74f, 0.08f };
				float inside = lobed_inside(dx, dy, turn, 4, 0.47f, 0.55f, 0.35f);
				float veins = (1.0f - smooth_step(0.1f, 0.5f, fabsf(sinf((angle - turn) * 24.0f)))) * smooth_step(0.1f, 0.35f, r);

				coverage = clampf(inside * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = yellow[k] * (part == 2 ? 1.0f : 0.85f) * (1.0f - 0.06f * veins);

					color[k] = c * (1.0f - 0.15f * (1.0f - smooth_step(0.0f, 0.02f, inside)));
				}
				if (part == 2)
				{
					float crowd = clampf((0.16f - r) * s + 0.5f, 0.0f, 1.0f) * smooth_step(0.3f, 0.6f, value_noise(noise_x + angle * 40.0f, noise_y + r * 60.0f));
					float pistil = clampf((0.04f - r) * s + 0.5f, 0.0f, 1.0f);

					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], stamen[k] * 0.85f, crowd);
						color[k] = mixf(color[k], k == 1 ? 0.6f : (k == 0 ? 0.5f : 0.2f), pistil);
					}
				}
			}
			else
			{
				// A clover's head, for a ball head (its middle the ball's top,
				// its edge the ball's foot): tiny tubular florets in rings
				// out from the middle, each pointing out, darker between
				// them; the white's lowest ones (out at the edge) browning,
				// hanging; the red's deeper pink towards the top
				bool red = part == 7;
				const float floret[3] = { red ? 0.88f : 0.97f, red ? 0.50f : 0.96f, red ? 0.74f : 0.92f };
				const float deep[3] = { red ? 0.60f : 0.74f, red ? 0.20f : 0.72f, red ? 0.46f : 0.62f };
				const float old[3] = { 0.62f, 0.50f, 0.38f };
				float rings = r / 0.5f * 8.0f;
				float ring = floorf(rings);
				float in_ring = rings - ring;
				float count = 6.0f + ring * 6.0f;
				float sector = (angle + ring * 0.37f) * count / (2.0f * PI_F);
				float in_sector = (sector - roundf(sector)) * 2.0f;
				// (a floret: an oval along its ring's way out)
				float shape = 1.0f - (in_sector * in_sector + powf(in_ring * 2.0f - 1.0f, 2.0f) * 0.7f);
				// (each its own shade, its tip a little off its place: not
				// a golf ball)
				float own = value_noise(noise_x + ring * 13.0f + roundf(sector) * 1.7f, noise_y);
				float lit = smooth_step(0.0f, 0.5f, shape + 0.25f * (value_noise(noise_x + dx * 70.0f, noise_y + dy * 70.0f) - 0.5f)) * (0.7f + 0.5f * own);

				coverage = clampf((0.5f - r) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					float c = mixf(deep[k] * 0.7f, floret[k], lit);

					if (red)
					{
						c = mixf(c, deep[k], (1.0f - smooth_step(0.0f, 0.25f, r)) * 0.5f);
					}
					else
					{
						c = mixf(c, old[k] * (0.6f + 0.4f * lit), smooth_step(0.34f, 0.44f, r));
					}
					color[k] = c;
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// --- Burdock and thistle ----------------------------------------------------------------

// A burdock's (Arctium lappa) or a spear thistle's (Cirsium vulgare) head
// (a cup head: the disc its florets, the cup its ball of bracts): part 0
// from above, a dense brush of purple florets, their tips paler; 1 from
// below, the bracts in rings round the ball, narrow, green, each ending in
// a hook (burdock) or a yellow spine (thistle). Part 2: a burdock's leaf,
// big, heart-shaped, its rim wavy, dark green, a pale net of veins. Part 3:
// a thistle's leaf, cut into pointed lobes, each tipped with a pale spine,
// a white midrib
static void draw_burr(canvas_t *canvas, random_t *random, int part, bool thistle)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 3)
	{
		float foot_y = canvas->tall - 0.03f;
		float length = canvas->tall - 0.1f;
		int pairs = 5;

		for (int p = 0; p < pairs; p++)
		{
			float t = 0.12f + 0.7f * (float)p / (float)(pairs - 1);
			float lobe = length * (0.24f - 0.12f * t);

			for (int side = -1; side <= 1; side += 2)
			{
				float angle = (float)side * random_range(random, 0.85f, 1.05f);

				draw_rudbeckia_blade(canvas, 0.5f, foot_y - length * t, angle, lobe, 0.075f, 0.35f, 2, (float)side * 0.05f, noise_x + (float)(p * 2 + side), noise_y);
				// (its spine: pale, out past its tip)
				{
					float tip_x = 0.5f + sinf(angle) * lobe;
					float tip_y = foot_y - length * t - cosf(angle) * lobe;
					int steps = (int)(0.08f * s) + 2;

					for (int k = 0; k < steps; k++)
					{
						float u = (float)k / (float)steps;
						int x = (int)((tip_x + sinf(angle) * 0.08f * u) * s);
						int y = (int)((tip_y - cosf(angle) * 0.08f * u) * s);

						if (x >= 0 && y >= 0 && x < canvas->width && y < canvas->height)
						{
							float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

							pixel[0] = 0.86f;
							pixel[1] = 0.84f;
							pixel[2] = 0.62f;
							pixel[3] = 1.0f;
						}
					}
				}
			}
		}
		draw_rudbeckia_blade(canvas, 0.5f, foot_y, 0.0f, length, 0.08f, 0.5f, 3, random_range(random, -0.03f, 0.03f), noise_x, noise_y);
		return;
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float coverage;
			float color[3];

			if (part == 2)
			{
				// The burdock's leaf: heart-shaped, its foot at the
				// picture's, a long-ish point, its rim waving
				const float green[3] = { 0.20f, 0.36f, 0.14f };
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float foot_y = canvas->tall - 0.02f;
				float t = (foot_y - py) / (canvas->tall - 0.04f);
				float side = px - 0.5f;
				float width;
				float across;

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				width = 0.48f * fmaxf(powf(sinf(PI_F * fminf(powf(t, 0.7f), 1.0f)), 0.7f), 0.85f * sqrtf(fmaxf(1.0f - powf((t - 0.14f) / 0.14f, 2.0f), 0.0f)) * smooth_step(0.0f, 0.03f, t));
				width *= 1.0f + 0.04f * sinf(t * 22.0f + (side > 0.0f ? 1.3f : 0.0f));
				across = side / fmaxf(width, 1e-5f);
				coverage = clampf((width - fabsf(side)) * s + 0.5f, 0.0f, 1.0f);
				if (coverage <= 0.0f)
				{
					continue;
				}
				{
					float mottle = fractal_noise(noise_x + px * 6.0f, noise_y + py * 6.0f, 3);
					float midrib = 1.0f - smooth_step(0.02f, 0.06f, fabsf(across));
					float rise = (t - powf(fabsf(across), 1.1f) * 0.3f) * 6.0f;
					float side_veins = (1.0f - smooth_step(0.0f, 0.06f, fabsf(rise - roundf(rise)))) * smooth_step(0.05f, 0.12f, fabsf(across));
					float net = (1.0f - smooth_step(0.0f, 0.1f, fabsf(fractal_noise(noise_x + px * 18.0f, noise_y + py * 18.0f, 2) - 0.5f) * 4.0f)) * 0.35f;

					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.82f + 0.35f * mottle);

						c = mixf(c, 0.6f * green[k] + 0.3f, fminf(midrib * 0.8f + side_veins * 0.4f + net * 0.3f, 1.0f));
						color[k] = c;
					}
				}
			}
			else
			{
				const float purple[3] = { thistle ? 0.70f : 0.62f, thistle ? 0.24f : 0.20f, thistle ? 0.62f : 0.50f };
				const float pale[3] = { 0.90f, 0.66f, 0.88f };
				const float green[3] = { 0.36f, 0.48f, 0.22f };
				const float spine[3] = { 0.86f, 0.80f, 0.42f };
				float dx = ((float)x + 0.5f) / s - 0.5f;
				float dy = ((float)y + 0.5f) / s - 0.5f;
				float r = sqrtf(dx * dx + dy * dy);
				float angle = atan2f(dy, dx);

				if (part == 0)
				{
					// The brush: fine florets out from the middle, ragged
					float strands = value_noise(noise_x + angle * 70.0f, noise_y + r * 8.0f);
					float edge = 0.46f * (0.88f + 0.12f * value_noise(noise_x + angle * 12.0f, noise_y + 5.0f));

					coverage = clampf((edge - r) * s + 0.5f, 0.0f, 1.0f) * (r > edge * 0.8f ? smooth_step(0.3f, 0.6f, strands) : 1.0f);
					if (coverage <= 0.0f)
					{
						continue;
					}
					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(purple[k] * (0.75f + 0.35f * strands), pale[k], smooth_step(0.6f, 1.0f, r / edge) * 0.4f);
					}
				}
				else
				{
					// The bracts: rings of narrow scales round the ball's
					// foot (the middle) out, each a point (a hook or a
					// spine) at its end
					float rings = r / 0.47f * 5.0f;
					float ring = floorf(rings);
					float in_ring = rings - ring;
					float count = 9.0f + ring * 3.0f;
					float sector = (angle + ring * 0.7f) * count / (2.0f * PI_F);
					float in_sector = fabsf(sector - roundf(sector)) * 2.0f;
					float scale_shape = in_sector - (1.0f - in_ring) * 0.9f;
					float tip = smooth_step(0.75f, 0.95f, in_ring) * (1.0f - smooth_step(0.0f, 0.25f, in_sector));

					coverage = clampf((0.47f - r) * s + 0.5f, 0.0f, 1.0f);
					if (r > 0.38f)
					{
						// (the outermost: the points alone, sticking out)
						coverage *= tip;
					}
					if (coverage <= 0.0f)
					{
						continue;
					}
					for (int k = 0; k < 3; k++)
					{
						float c = green[k] * (0.75f + 0.35f * (1.0f - in_ring)) * (scale_shape > 0.0f ? 0.8f : 1.0f);

						c = mixf(c, thistle ? spine[k] : green[k] * 0.7f + 0.15f, tip);
						color[k] = c;
					}
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// --- Cacti ------------------------------------------------------------------------------

// A cactus's spine cluster (a card flat on a rib's crest): a felted
// gray-white areole in the middle, thin straight spines out all round it,
// pale tan, darker at their feet; hooked: a barrel cactus's, its middle
// spine long, flat and reddish, hooked at its tip
static void draw_cactus_spines(canvas_t *canvas, random_t *random, bool hooked)
{
	float s = canvas->scale;
	int spines = 10 + (int)(random_float(random) * 6.0f);
	const float tan_color[3] = { 0.86f, 0.78f, 0.60f };
	const float red_color[3] = { 0.62f, 0.30f, 0.20f };
	const float felt[3] = { 0.80f, 0.78f, 0.72f };
	float ways[17];
	float lengths[17];

	for (int n = 0; n < spines; n++)
	{
		ways[n] = 2.0f * PI_F * ((float)n + random_range(random, -0.3f, 0.3f)) / (float)spines;
		lengths[n] = random_range(random, 0.3f, 0.47f);
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float dx = ((float)x + 0.5f) / s - 0.5f;
			float dy = ((float)y + 0.5f) / s - 0.5f;
			float r = sqrtf(dx * dx + dy * dy);
			float angle = atan2f(dy, dx);
			float coverage = 0.0f;
			float color[3] = { 0.0f, 0.0f, 0.0f };
			float spine = 0.0f;
			float along_spine = 0.0f;
			bool red = false;

			for (int n = 0; n < spines; n++)
			{
				float off = fabsf(sinf(angle - ways[n])) * r;
				float width = 0.009f * (1.0f - 0.7f * r / lengths[n]);

				if (cosf(angle - ways[n]) > 0.0f && r < lengths[n])
				{
					float here = clampf((width - off) * s + 0.5f, 0.0f, 1.0f);

					if (here > spine)
					{
						spine = here;
						along_spine = r / lengths[n];
					}
				}
			}
			if (hooked)
			{
				// The hooked middle spine: up the picture, flat, curling
				// over at its tip
				float hook_y = -dy;
				float bend = hook_y > 0.32f ? (hook_y - 0.32f) * 2.5f : 0.0f;
				float hook_x = dx + bend * bend * 0.6f;
				float width = 0.022f * (1.0f - 0.6f * fminf(hook_y / 0.46f, 1.0f));

				if (hook_y > 0.0f && hook_y < 0.46f)
				{
					float here = clampf((width - fabsf(hook_x)) * s + 0.5f, 0.0f, 1.0f);

					if (here > spine)
					{
						spine = here;
						along_spine = hook_y / 0.46f;
						red = true;
					}
				}
			}
			if (spine > 0.0f)
			{
				for (int k = 0; k < 3; k++)
				{
					float c = red ? red_color[k] * (0.8f + 0.3f * along_spine) : mixf(tan_color[k] * 0.7f, tan_color[k], along_spine);

					color[k] = c * spine;
				}
				coverage = spine;
			}
			{
				float pad = clampf((0.07f - r) * s + 0.5f, 0.0f, 1.0f) * (0.7f + 0.3f * value_noise((float)x * 0.7f, (float)y * 0.7f));

				for (int k = 0; k < 3; k++)
				{
					color[k] = color[k] * (1.0f - pad) + felt[k] * pad;
				}
				coverage = coverage * (1.0f - pad) + pad;
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A cholla's spine tuft (crossed cards standing out of a knob): from the
// picture's foot a fan of long straight spines up and out, pale straw
// gold, each in its papery sheath (paler, wider at its foot), a few
// shorter ones low; glowing where the light comes through
static void draw_cholla_spines(canvas_t *canvas, random_t *random)
{
	float s = canvas->scale;
	int spines = 9 + (int)(random_float(random) * 5.0f);
	const float gold[3] = { 0.92f, 0.86f, 0.58f };
	const float sheath[3] = { 0.96f, 0.94f, 0.82f };

	for (int n = 0; n < spines; n++)
	{
		float angle = random_range(random, -1.0f, 1.0f);
		float length = random_range(random, 0.5f, 0.95f) * (1.0f - 0.35f * fabsf(angle));
		float foot_x = 0.5f + random_range(random, -0.04f, 0.04f);
		float foot_y = 0.97f;
		int steps = (int)(length * s * 1.5f) + 2;

		for (int step = 0; step < steps; step++)
		{
			float u = (float)step / (float)(steps - 1);
			float px = foot_x + sinf(angle) * length * u;
			float py = foot_y - cosf(angle) * length * u;
			float half = (0.012f * (1.0f - u) + 0.003f) * s;
			int reach = (int)half + 2;

			for (int y = (int)(py * s) - reach; y <= (int)(py * s) + reach; y++)
			{
				for (int x = (int)(px * s) - reach; x <= (int)(px * s) + reach; x++)
				{
					float *pixel;
					float dx;
					float dy;
					float coverage;

					if (x < 0 || y < 0 || x >= canvas->width || y >= canvas->height)
					{
						continue;
					}
					pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
					dx = (float)x + 0.5f - px * s;
					dy = (float)y + 0.5f - py * s;
					coverage = clampf(half - sqrtf(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f) * (0.85f - 0.25f * u);
					if (coverage <= pixel[3] * 0.98f)
					{
						continue;
					}
					for (int k = 0; k < 3; k++)
					{
						pixel[k] = mixf(sheath[k], gold[k], u) * coverage + pixel[k] * (1.0f - coverage);
					}
					pixel[3] = coverage + pixel[3] * (1.0f - coverage);
				}
			}
		}
	}
}

// --- Creosote bush ---------------------------------------------------------------------

// A creosote bush's twig: a thin grey zigzag stem, dark bands at its
// swollen nodes, short side shoots out of some; at each node a pair of
// small resinous olive leaves, each two leaflets joined at the foot and
// parted like a V; a few small yellow five petalled flowers near the tips
// and a fuzzy white seed ball or two
static void creosote_leaf_pair(canvas_t *canvas, random_t *random, float x, float y, float heading, float size, float young,
	const oval_leaf_paint_t *paint)
{
	for (int side = -1; side <= 1; side += 2)
	{
		float out = heading + (float)side * random_range(random, 0.75f, 1.15f);
		float part = random_range(random, 0.22f, 0.34f);
		float length = size * random_range(random, 0.8f, 1.1f);
		float seen = random_range(random, 0.55f, 1.0f);
		float brightness = random_range(random, 0.85f, 1.1f);

		queue_oval_leaf(canvas, x, y, out - part, length, length * 0.3f, random_range(random, -0.2f, 0.2f), seen, young, brightness, 0.0f, paint,
			0.0f);
		queue_oval_leaf(canvas, x, y, out + part, length * random_range(random, 0.9f, 1.05f), length * 0.3f, random_range(random, -0.2f, 0.2f), seen,
			young, brightness, 0.0f, paint, 0.0f);
	}
}

// A zigzag shoot from (x, y) heading at angle (0 up), nodes pieces each
// piece_length long, radius ra at its foot down to rb; a leaf pair at
// each node. The tip's place and heading are handed back
static void creosote_shoot(canvas_t *canvas, canvas_t *wood, random_t *random, float x, float y, float angle, int nodes, float piece_length,
	float ra, float rb, float leaf_size, const paint_t *stem, const paint_t *band, const oval_leaf_paint_t *paint, float *tip_x, float *tip_y,
	float *tip_angle)
{
	float zig = random_float(random) < 0.5f ? -1.0f : 1.0f;

	for (int i = 0; i < nodes; i++)
	{
		float t0 = (float)i / (float)nodes;
		float t1 = (float)(i + 1) / (float)nodes;
		float r0 = mixf(ra, rb, t0);
		float r1 = mixf(ra, rb, t1);
		float heading = angle + zig * random_range(random, 0.1f, 0.22f);
		float length = piece_length * random_range(random, 0.85f, 1.15f) * (1.0f - 0.3f * t0);
		float nx = x + sinf(heading) * length;
		float ny = y - cosf(heading) * length;
		float cx = (x + nx) * 0.5f + cosf(heading) * zig * length * 0.05f;
		float cy = (y + ny) * 0.5f + sinf(heading) * zig * length * 0.05f;

		draw_curve(wood, x, y, cx, cy, nx, ny, r0, r1, stem);
		// (the node: swollen, a dark band round it)
		draw_segment(wood, nx + sinf(heading) * r1 * 0.6f, ny - cosf(heading) * r1 * 0.6f, r1 * 1.2f, nx - sinf(heading) * r1 * 0.6f,
			ny + cosf(heading) * r1 * 0.6f, r1 * 1.2f, 0.4f, 0.6f, band);
		creosote_leaf_pair(canvas, random, nx, ny, heading - zig * 0.15f, leaf_size * (1.0f - 0.25f * t1), t1 * t1 * 0.8f, paint);
		x = nx;
		y = ny;
		angle = heading - zig * random_range(random, 0.05f, 0.15f);
		zig = -zig;
	}
	*tip_x = x;
	*tip_y = y;
	*tip_angle = angle;
}

// A small yellow flower at (x, y), facing the viewer a little turned:
// five petals, twisted a little (pinwheel), round a green middle
static void draw_creosote_flower(canvas_t *canvas, random_t *random, float x, float y, float size)
{
	oval_leaf_paint_t petal = {
		.blade = { 0.95f, 0.78f, 0.12f }, .midrib = { 0.98f, 0.86f, 0.30f }, .rim = { 0.85f, 0.62f, 0.06f },
		.young = { 0.98f, 0.84f, 0.22f }, .under = { 0.92f, 0.80f, 0.30f }, .mottle = 0.1f, .pointed = 0.0f, .veins = 0.1f,
		.widest = 0.7f, .slender = 1.0f, .smooth = 1.0f, .matte = 1.0f, .stalk = 0.001f,
	};
	paint_t middle = { .dark = { 0.42f, 0.46f, 0.14f }, .light = { 0.66f, 0.66f, 0.24f }, .tip = { 0.66f, 0.66f, 0.24f }, .tip_from = 1.0f };
	float turn = random_range(random, 0.0f, 2.0f * PI_F);
	float squash = random_range(random, 0.7f, 1.0f);

	for (int i = 0; i < 5; i++)
	{
		float angle = turn + (float)i * 2.0f * PI_F / 5.0f;

		draw_oval_leaf(canvas, x, y, angle + 0.25f, size * (0.8f + 0.2f * squash * fabsf(cosf(angle))), size * 0.42f, 0.1f, squash, 0.0f,
			random_range(random, 0.92f, 1.05f), 0.0f, &petal);
	}
	draw_segment(canvas, x, y - size * 0.12f, size * 0.22f, x, y + size * 0.12f, size * 0.22f, 0.0f, 1.0f, &middle);
}

// A fuzzy seed ball at (x, y): a pale core, white silky hairs all round
static void draw_creosote_seed(canvas_t *canvas, random_t *random, float x, float y, float radius)
{
	paint_t core = { .dark = { 0.55f, 0.50f, 0.40f }, .light = { 0.82f, 0.78f, 0.68f }, .tip = { 0.82f, 0.78f, 0.68f }, .tip_from = 1.0f };
	paint_t hair = { .dark = { 0.80f, 0.79f, 0.74f }, .light = { 0.98f, 0.97f, 0.93f }, .tip = { 0.98f, 0.97f, 0.93f }, .tip_from = 1.0f };

	draw_segment(canvas, x, y - radius * 0.3f, radius * 0.65f, x, y + radius * 0.3f, radius * 0.65f, 0.0f, 1.0f, &core);
	for (int i = 0; i < 70; i++)
	{
		float angle = random_range(random, 0.0f, 2.0f * PI_F);
		float from = radius * random_range(random, 0.2f, 0.6f);
		float to = radius * random_range(random, 0.9f, 1.3f);

		draw_segment(canvas, x + sinf(angle) * from, y - cosf(angle) * from, radius * 0.05f, x + sinf(angle) * to, y - cosf(angle) * to,
			radius * 0.02f, 0.0f, 1.0f, &hair);
	}
}

static void draw_creosote(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.31f, 0.35f, 0.12f }, .midrib = { 0.42f, 0.44f, 0.18f }, .rim = { 0.22f, 0.25f, 0.08f },
		.young = { 0.36f, 0.42f, 0.12f }, .under = { 0.38f, 0.42f, 0.22f }, .mottle = 0.25f, .pointed = 0.5f, .veins = 0.05f,
		.widest = 0.6f, .slender = 1.0f, .smooth = 1.0f, .matte = 0.0f, .stalk = 0.02f,
	};
	paint_t stem = { .dark = { 0.26f, 0.24f, 0.21f }, .light = { 0.56f, 0.53f, 0.47f }, .tip = { 0.34f, 0.36f, 0.20f }, .tip_from = 0.75f,
		.rough = 0.5f, .bumps = 0.2f };
	paint_t band = { .dark = { 0.18f, 0.16f, 0.14f }, .light = { 0.36f, 0.33f, 0.29f }, .tip = { 0.24f, 0.22f, 0.19f }, .tip_from = 1.0f };
	canvas_t wood = *canvas;
	float tips[8][3];
	int tip_count = 0;
	float x;
	float y;
	float angle;

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	// The stem, up the middle, zigzag; side shoots out of some of its nodes
	{
		float sx = 0.5f;
		float sy = canvas->tall - 0.03f;
		float heading = random_range(random, -0.08f, 0.08f);
		int nodes = 6;
		float piece = (canvas->tall - 0.25f) / (float)nodes;
		float side = random_float(random) < 0.5f ? -1.0f : 1.0f;

		for (int i = 0; i < nodes; i++)
		{
			float t = (float)i / (float)nodes;

			creosote_shoot(canvas, &wood, random, sx, sy, heading, 1, piece, mixf(0.013f, 0.005f, t), mixf(0.013f, 0.005f, t + 1.0f / nodes),
				0.1f, &stem, &band, &leaf, &x, &y, &angle);
			sx = x;
			sy = y;
			// (kept near upright: the shoots fan both ways off it)
			heading = angle * 0.4f;
			if (i >= 1 && tip_count < 7)
			{
				float out = heading + side * random_range(random, 0.35f, 0.55f);
				int shoot_nodes = 3 + (int)(random_float(random) * 2.0f) + (i < 3 ? 1 : 0);

				creosote_shoot(canvas, &wood, random, sx, sy, out, shoot_nodes, piece * 0.5f, mixf(0.009f, 0.005f, t), 0.0035f, 0.09f, &stem, &band,
					&leaf, &x, &y, &angle);
				tips[tip_count][0] = x;
				tips[tip_count][1] = y;
				tips[tip_count][2] = angle;
				tip_count++;
				side = -side;
			}
		}
		tips[tip_count][0] = sx;
		tips[tip_count][1] = sy;
		tips[tip_count][2] = heading;
		tip_count++;
	}
	// (the tips crowded with young leaves)
	for (int i = 0; i < tip_count; i++)
	{
		for (int k = 0; k < 2; k++)
		{
			creosote_leaf_pair(canvas, random, tips[i][0] + sinf(tips[i][2]) * 0.012f * (float)(k + 1),
				tips[i][1] - cosf(tips[i][2]) * 0.012f * (float)(k + 1), tips[i][2] + random_range(random, -0.6f, 0.6f), 0.075f, 0.8f, &leaf);
		}
	}
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
	// Flowers and a seed ball or two, at the tips, past the last leaves
	for (int i = 0; i < tip_count; i++)
	{
		float fx = tips[i][0] + sinf(tips[i][2]) * 0.035f;
		float fy = tips[i][1] - cosf(tips[i][2]) * 0.035f;

		if (random_float(random) < 0.3f)
		{
			draw_creosote_seed(canvas, random, fx, fy, random_range(random, 0.03f, 0.04f));
		}
		else if (random_float(random) < 0.75f)
		{
			draw_creosote_flower(canvas, random, fx, fy, random_range(random, 0.032f, 0.04f));
		}
	}
}

// A creosote bush's leafy shoot tip, for single leaf cards on real wood: a
// short grey stem up from the picture's foot, three nodes, a pair of V
// leaves at each, crowded towards the tip; bloom: a yellow flower or a
// fuzzy seed ball at the tip too
static void draw_creosote_leaf(canvas_t *canvas, random_t *random, bool bloom)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.31f, 0.35f, 0.12f }, .midrib = { 0.42f, 0.44f, 0.18f }, .rim = { 0.22f, 0.25f, 0.08f },
		.young = { 0.36f, 0.42f, 0.12f }, .under = { 0.38f, 0.42f, 0.22f }, .mottle = 0.25f, .pointed = 0.5f, .veins = 0.05f,
		.widest = 0.6f, .slender = 1.0f, .smooth = 1.0f, .matte = 0.0f, .stalk = 0.02f,
	};
	paint_t stem = { .dark = { 0.26f, 0.24f, 0.21f }, .light = { 0.56f, 0.53f, 0.47f }, .tip = { 0.34f, 0.36f, 0.20f }, .tip_from = 0.6f,
		.rough = 0.3f };
	paint_t band = { .dark = { 0.18f, 0.16f, 0.14f }, .light = { 0.36f, 0.33f, 0.29f }, .tip = { 0.24f, 0.22f, 0.19f }, .tip_from = 1.0f };
	canvas_t wood = *canvas;
	float x;
	float y;
	float angle;

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	creosote_shoot(canvas, &wood, random, 0.5f, canvas->tall - 0.02f, random_range(random, -0.1f, 0.1f), 3, (canvas->tall - 0.45f) / 3.0f,
		0.022f, 0.012f, 0.3f, &stem, &band, &leaf, &x, &y, &angle);
	creosote_leaf_pair(canvas, random, x, y, angle, 0.24f, 0.9f, &leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
	if (bloom)
	{
		float fx = x + sinf(angle) * 0.08f;
		float fy = y - cosf(angle) * 0.08f;

		if (random_float(random) < 0.35f)
		{
			draw_creosote_seed(canvas, random, fx, fy, 0.08f);
		}
		else
		{
			draw_creosote_flower(canvas, random, fx, fy, 0.12f);
		}
	}
}

// --- Sagebrush -------------------------------------------------------------------------

// A sagebrush's leafy shoot tip (Artemisia tridentata), for single leaf
// cards on a bush grown down to its fine shoots: a short shreddy gray stem
// up from the picture's foot, crowded with small wedge shaped leaves, each
// three toothed at its broad tip, silver gray under fine hairs, a little
// green showing through; bloom: a slender spike of tiny yellowish flower
// heads up its top too
static void draw_sagebrush_leaf(canvas_t *canvas, random_t *random, bool bloom)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.66f, 0.68f, 0.61f }, .midrib = { 0.74f, 0.75f, 0.69f }, .rim = { 0.56f, 0.58f, 0.51f },
		.young = { 0.70f, 0.72f, 0.63f }, .under = { 0.78f, 0.79f, 0.74f }, .mottle = 0.2f, .pointed = 0.0f, .veins = 0.0f,
		.widest = 0.85f, .slender = 1.0f, .smooth = 1.0f, .matte = 1.0f, .stalk = 0.0f,
	};
	paint_t stem = { .dark = { 0.30f, 0.29f, 0.26f }, .light = { 0.58f, 0.56f, 0.50f }, .tip = { 0.48f, 0.50f, 0.42f }, .tip_from = 0.6f, .rough = 0.6f };
	float foot_y = canvas->tall - 0.02f;
	float top_y = 0.08f;
	int leaves = 40;

	draw_curve(canvas, 0.5f, foot_y, 0.5f + random_range(random, -0.05f, 0.05f), (foot_y + top_y) * 0.5f, 0.5f, top_y + 0.05f, 0.03f, 0.012f, &stem);
	for (int i = 0; i < leaves; i++)
	{
		float t = 0.12f + 0.88f * ((float)i + random_range(random, 0.0f, 0.8f)) / (float)leaves;
		float y = foot_y - t * (foot_y - top_y - 0.05f);
		float side = (i & 1) ? 1.0f : -1.0f;
		float angle = side * random_range(random, 0.5f, 1.4f) * (1.0f - 0.4f * t) + random_range(random, -0.2f, 0.2f);
		float length = random_range(random, 0.16f, 0.24f) * (1.0f - 0.35f * t);

		// (wedge shaped: narrow at its foot, broad and blunt at its tip,
		// pale with hairs)
		queue_oval_leaf(canvas, 0.5f, y, angle, length, length * 0.17f, random_range(random, -0.15f, 0.15f), random_range(random, 0.55f, 1.0f),
			t * 0.4f, random_range(random, 0.9f, 1.12f), 0.0f, &leaf, 0.0f);
	}
	flush_oval_leaves(canvas, NULL);
	if (bloom)
	{
		paint_t heads = { .dark = { 0.56f, 0.52f, 0.30f }, .light = { 0.86f, 0.80f, 0.46f }, .tip = { 0.86f, 0.80f, 0.46f }, .tip_from = 1.0f };

		for (int i = 0; i < 30; i++)
		{
			float y = top_y + 0.02f + 0.35f * (float)i / 30.0f;
			float x = 0.5f + random_range(random, -0.05f, 0.05f) * (1.0f + 2.0f * (float)i / 30.0f);

			draw_segment(canvas, x, y - 0.006f, 0.008f, x, y + 0.006f, 0.008f, 0.0f, 1.0f, &heads);
		}
	}
}

// --- Bunchgrass ------------------------------------------------------------------------

// A desert bunchgrass's (Indian ricegrass, needlegrass): part 0 its leaf, a
// long very narrow blade, rolled (paler down its middle, darker at its
// edges), gray green at its foot and straw tan most of the way up, a
// darker dry curl at its tip; part 1 its head, an open airy panicle: a
// thin straw stalk up the middle, fine wavy branches out of it in whorls,
// each with a few small spikelets, pale straw, some with a purplish blush,
// a long fine awn off each
static void draw_bunchgrass(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 0)
	{
		const float green[3] = { 0.44f, 0.50f, 0.34f };
		const float straw[3] = { 0.72f, 0.64f, 0.44f };
		const float dry[3] = { 0.52f, 0.43f, 0.28f };
		float foot_y = canvas->tall - 0.01f;
		// (how far up it stays green: each blade its own)
		float green_to = random_range(random, 0.05f, 0.25f);

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / (canvas->tall - 0.02f);
				float width = 0.34f * powf(fmaxf(1.0f - smooth_step(0.3f, 1.0f, t), 0.0f), 0.7f);
				float across = (px - 0.5f) / fmaxf(width, 1e-5f);
				float coverage = clampf((width - fabsf(px - 0.5f)) * s + 0.5f, 0.0f, 1.0f);
				float color[3];

				if (t < 0.0f || t > 1.0f || coverage <= 0.0f)
				{
					continue;
				}
				{
					float mottle = fractal_noise(noise_x + px * 4.0f, noise_y + py * 0.8f, 3);
					float streak = value_noise(noise_x + px * 60.0f, noise_y + py * 2.0f);
					float straw_share = smooth_step(green_to - 0.1f, green_to + 0.15f, t + 0.1f * (mottle - 0.5f));
					float tip = smooth_step(0.85f, 1.0f, t);
					// (rolled: its middle bulged, lit; its edges turned in, darker)
					float roll = 1.0f - 0.3f * across * across;

					for (int k = 0; k < 3; k++)
					{
						float c = mixf(green[k], straw[k], straw_share) * (0.88f + 0.24f * mottle) * (0.93f + 0.14f * streak);

						c = mixf(c, dry[k], tip * 0.8f);
						color[k] = c * roll;
					}
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	{
		paint_t stalk = { .dark = { 0.48f, 0.42f, 0.28f }, .light = { 0.78f, 0.70f, 0.50f }, .tip = { 0.74f, 0.66f, 0.46f }, .tip_from = 1.0f };
		paint_t branch = { .dark = { 0.46f, 0.40f, 0.27f }, .light = { 0.74f, 0.66f, 0.46f }, .tip = { 0.70f, 0.62f, 0.44f }, .tip_from = 1.0f };
		paint_t awn = { .dark = { 0.62f, 0.56f, 0.40f }, .light = { 0.86f, 0.80f, 0.62f }, .tip = { 0.86f, 0.80f, 0.62f }, .tip_from = 1.0f };
		float tall = canvas->tall;
		float foot_y = tall - 0.01f;
		float top_y = 0.04f;
		int whorls = 5;

		// The stalk, a little bent
		{
			float bend = random_range(random, -0.05f, 0.05f);

			draw_curve(canvas, 0.5f, foot_y, 0.5f + bend, (foot_y + top_y) * 0.5f, 0.5f, top_y, 0.011f, 0.005f, &stalk);
		}
		// The whorls of branches, from a third of the way up, shorter up it
		for (int w = 0; w < whorls; w++)
		{
			float share = (float)w / (float)(whorls - 1);
			float wy = mixf(foot_y - 0.1f, top_y + 0.06f, share);
			int count = w == whorls - 1 ? 1 : 2 + (int)(random_float(random) * 2.0f);

			for (int b = 0; b < count; b++)
			{
				float side = (b & 1) ? 1.0f : -1.0f;
				float angle = side * random_range(random, 0.35f, 0.75f) * (1.0f - 0.4f * share);
				float length = random_range(random, 0.38f, 0.5f) * (1.0f - 0.55f * share);
				float wave = random_range(random, -0.06f, 0.06f);
				float ex = 0.5f + sinf(angle) * length;
				float ey = wy - cosf(angle) * length;
				float cx = 0.5f + sinf(angle) * length * 0.5f + cosf(angle) * wave;
				float cy = wy - cosf(angle) * length * 0.5f + sinf(angle) * wave;
				int spikelets = 2 + (int)(random_float(random) * 3.0f);

				// (out to its side, if it would leave the picture: kept in)
				if (ex < 0.06f || ex > 0.94f)
				{
					float pull = (ex < 0.5f ? 0.06f : 0.94f) - ex;

					ex += pull;
					cx += pull * 0.5f;
				}
				draw_curve(canvas, 0.5f, wy, cx, cy, ex, ey, 0.004f, 0.0025f, &branch);
				// Its spikelets: along its outer half, each on a short pedicel,
				// an awn off its tip
				for (int k = 0; k < spikelets; k++)
				{
					float t = k == spikelets - 1 ? 1.0f : random_range(random, 0.45f, 0.9f);
					float one = 1.0f - t;
					float px = one * one * 0.5f + 2.0f * one * t * cx + t * t * ex;
					float py = one * one * wy + 2.0f * one * t * cy + t * t * ey;
					float heading = angle + random_range(random, -0.5f, 0.5f);
					float length_here = random_range(random, 0.05f, 0.07f);
					float sx = px + sinf(heading) * 0.015f;
					float sy = py - cosf(heading) * 0.015f;
					float blush = random_float(random) < 0.35f ? random_range(random, 0.3f, 0.7f) : 0.0f;
					paint_t glume = { .dark = { 0.52f + 0.1f * blush, 0.46f - 0.12f * blush, 0.32f }, .light = { 0.86f, 0.80f - 0.12f * blush, 0.60f },
						.tip = { 0.80f, 0.74f - 0.1f * blush, 0.56f }, .tip_from = 0.6f };
					float ax = sx + sinf(heading) * length_here;
					float ay = sy - cosf(heading) * length_here;
					float awn_length = random_range(random, 0.08f, 0.14f);
					float awn_turn = heading + random_range(random, -0.3f, 0.3f);

					draw_segment(canvas, px, py, 0.002f, sx, sy, 0.002f, 0.0f, 1.0f, &branch);
					draw_segment(canvas, sx, sy, 0.007f, (sx + ax) * 0.5f, (sy + ay) * 0.5f, 0.013f, 0.0f, 0.5f, &glume);
					draw_segment(canvas, (sx + ax) * 0.5f, (sy + ay) * 0.5f, 0.013f, ax, ay, 0.003f, 0.5f, 1.0f, &glume);
					draw_segment(canvas, ax, ay, 0.0015f, ax + sinf(awn_turn) * awn_length, ay - cosf(awn_turn) * awn_length, 0.0008f, 0.0f, 1.0f, &awn);
				}
			}
		}
	}
}

// --- Agave -----------------------------------------------------------------------------

// An agave's leaf (Agave americana): thick, wide at its foot, widest a
// third of the way up, drawn out to a point; blue gray under a pale waxy
// bloom, faint lines along it, a paler ghost of a neighbour's edge pressed
// into it (where it lay against it in the bud); its edge wavy, a hooked
// brown tooth on each bump, the teeth bigger mid way; a long stiff dark
// spine at its tip
static float agave_leaf_half_width(float t)
{
	float width = 0.36f * (0.78f + 0.22f * smooth_step(0.0f, 0.32f, t)) * powf(fmaxf(1.0f - smooth_step(0.3f, 0.93f, t), 0.0f), 0.75f);

	return t > 0.93f ? 0.0f : width;
}

static void draw_agave(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 0)
	{
		const float blue[3] = { 0.42f, 0.54f, 0.52f };
		const float bloom[3] = { 0.62f, 0.70f, 0.68f };
		const float foot[3] = { 0.62f, 0.64f, 0.46f };
		const float tooth[3] = { 0.30f, 0.18f, 0.10f };
		const float spine[3] = { 0.20f, 0.13f, 0.09f };
		float foot_y = canvas->tall - 0.01f;
		float length = canvas->tall - 0.02f;
		int teeth = 22;
		float print_shift = random_range(random, 0.0f, 1.0f);

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / length;
				float off = px - 0.5f;
				float coverage = 0.0f;
				float color[3] = { 0.0f, 0.0f, 0.0f };

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				// The blade: its edge wavy, a bump at each tooth
				{
					float half = agave_leaf_half_width(t);
					float tooth_phase = t * (float)teeth;
					float bump = half > 0.0f && t > 0.06f ? 0.03f * powf(fmaxf(sinf(PI_F * tooth_phase), 0.0f), 2.0f) * smooth_step(0.06f, 0.2f, t) : 0.0f;
					float edge = half + bump;
					float blade = clampf((edge - fabsf(off)) * s + 0.5f, 0.0f, 1.0f);

					if (blade > 0.0f)
					{
						float across = off / fmaxf(edge, 1e-4f);
						float mottle = fractal_noise(noise_x + px * 5.0f, noise_y + py * 1.5f, 3);
						float lines = value_noise(noise_x + px * 70.0f, noise_y + py * 3.0f);
						// (the ghost of a neighbour's edge: a pale wavy band inside
						// each edge, its teeth's marks along it)
						float print_edge = half * 0.72f + 0.02f * sinf(PI_F * (tooth_phase + print_shift) * 1.0f);
						float print = (1.0f - smooth_step(0.0f, 0.025f, fabsf(fabsf(off) - print_edge))) * smooth_step(0.15f, 0.3f, t)
							* (1.0f - smooth_step(0.7f, 0.85f, t));
						// (thick: lit down one side of its keel, darker to its rims)
						float shade = (across < 0.0f ? 1.0f : 0.88f) * (1.0f - 0.22f * across * across);
						float waxy = 0.45f + 0.35f * mottle;

						for (int k = 0; k < 3; k++)
						{
							float c = mixf(blue[k], bloom[k], waxy) * (0.95f + 0.08f * lines);

							c = mixf(c, bloom[k] * 1.08f, print * 0.45f);
							// (its foot paler, yellower, where it is buried in the rosette)
							c = mixf(c, foot[k], (1.0f - smooth_step(0.0f, 0.12f, t)) * 0.7f);
							color[k] = c * shade;
						}
						coverage = blade;
					}
				}
				// The teeth: a hooked brown thorn on each bump, out and up
				if (t > 0.08f && t < 0.9f)
				{
					float nearest = floorf(t * (float)teeth) + 0.5f;
					float tooth_t = nearest / (float)teeth;
					float base_half = agave_leaf_half_width(tooth_t) + 0.03f;
					float size = 0.045f * (0.5f + 0.7f * sinf(PI_F * tooth_t)) * (0.85f + 0.3f * hash_unit((int)nearest, 7));
					float dt = (t - tooth_t) * length;
					float outward = fabsf(off) - base_half;

					if (outward > -0.01f && outward < size)
					{
						// (a thin triangle, its point hooked up the leaf)
						float along = outward / size;
						float center = along * along * size * 0.6f;
						float half_width = 0.012f * (1.0f - along) + 0.001f;
						float thorn = clampf((half_width - fabsf(dt - center)) * s + 0.5f, 0.0f, 1.0f);

						if (thorn > 0.0f)
						{
							for (int k = 0; k < 3; k++)
							{
								color[k] = mixf(color[k], tooth[k] * (0.8f + 0.4f * along), thorn);
							}
							coverage = fmaxf(coverage, thorn);
						}
					}
				}
				// The tip's spine, dark and glossy
				if (t > 0.88f)
				{
					float share = (t - 0.88f) / 0.12f;
					float half_width = 0.028f * (1.0f - share) + 0.002f;
					float thorn = clampf((half_width - fabsf(off)) * s + 0.5f, 0.0f, 1.0f);

					if (thorn > 0.0f)
					{
						float gloss = 1.0f - smooth_step(0.0f, 0.6f, fabsf(off / half_width + 0.3f));

						for (int k = 0; k < 3; k++)
						{
							color[k] = mixf(color[k], spine[k] * (1.0f + 0.8f * gloss), thorn);
						}
						coverage = fmaxf(coverage, thorn);
					}
				}
				if (coverage <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
				}
				pixel[3] = coverage + pixel[3] * (1.0f - coverage);
			}
		}
		return;
	}
	// Part 1: a cluster of its flowers, at a branch's tip: upright yellow
	// tubes, their long stamens out of them, in a dome
	{
		paint_t tube = { .dark = { 0.62f, 0.52f, 0.12f }, .light = { 0.96f, 0.86f, 0.30f }, .tip = { 0.92f, 0.80f, 0.26f }, .tip_from = 0.7f };
		paint_t ovary = { .dark = { 0.36f, 0.42f, 0.16f }, .light = { 0.58f, 0.66f, 0.28f }, .tip = { 0.58f, 0.66f, 0.28f }, .tip_from = 1.0f };
		paint_t stamen = { .dark = { 0.78f, 0.70f, 0.24f }, .light = { 0.98f, 0.92f, 0.46f }, .tip = { 0.98f, 0.92f, 0.46f }, .tip_from = 1.0f };
		paint_t anther = { .dark = { 0.70f, 0.48f, 0.10f }, .light = { 0.95f, 0.72f, 0.20f }, .tip = { 0.95f, 0.72f, 0.20f }, .tip_from = 1.0f };
		paint_t stem = { .dark = { 0.38f, 0.40f, 0.20f }, .light = { 0.62f, 0.62f, 0.34f }, .tip = { 0.62f, 0.62f, 0.34f }, .tip_from = 1.0f };
		float tall = canvas->tall;
		float fx = 0.5f;
		float fy = tall - 0.02f;
		int flowers = 26;

		for (int i = 0; i < flowers; i++)
		{
			// (the outer ones lean out more, lower; drawn back to front)
			float share = ((float)i + random_range(random, 0.0f, 1.0f)) / (float)flowers;
			float side = (i & 1) ? 1.0f : -1.0f;
			float angle = side * share * random_range(random, 0.8f, 1.1f);
			float stalk = random_range(random, 0.08f, 0.13f);
			float bx = fx + sinf(angle) * stalk;
			float by = fy - cosf(angle) * stalk - 0.05f;
			float length = random_range(random, 0.15f, 0.2f) * (1.0f - 0.25f * share);
			float heading = angle * 0.7f + random_range(random, -0.15f, 0.15f);
			float tx = bx + sinf(heading) * length;
			float ty = by - cosf(heading) * length;

			draw_segment(canvas, fx, fy - 0.04f, 0.012f, bx, by, 0.008f, 0.0f, 1.0f, &stem);
			draw_segment(canvas, bx, by, 0.022f, bx + sinf(heading) * length * 0.3f, by - cosf(heading) * length * 0.3f, 0.026f, 0.0f, 1.0f, &ovary);
			draw_segment(canvas, bx + sinf(heading) * length * 0.3f, by - cosf(heading) * length * 0.3f, 0.026f, tx, ty, 0.03f, 0.0f, 1.0f, &tube);
			for (int k = 0; k < 4; k++)
			{
				float spread = heading + random_range(random, -0.25f, 0.25f);
				float reach = length * random_range(random, 0.6f, 0.9f);
				float sx = tx + sinf(spread) * reach;
				float sy = ty - cosf(spread) * reach;

				draw_segment(canvas, tx, ty, 0.005f, sx, sy, 0.004f, 0.0f, 1.0f, &stamen);
				draw_segment(canvas, sx, sy - 0.012f, 0.012f, sx, sy + 0.012f, 0.012f, 0.0f, 1.0f, &anther);
			}
		}
	}
}

// --- Yucca -----------------------------------------------------------------------------

// A yucca's (Yucca filamentosa, soaptree): part 0 its leaf, a stiff narrow
// sword, olive to blue green, a little wider a third of the way up, keeled
// (lit down one side), fine lines along it, its rim a thin pale line from
// which curly white threads peel off, a sharp brown spine at its tip, its
// foot pale; part 1 a cluster of its flowers for the stalk's branches:
// creamy white bells, each nodding on a short stalk, a faint purple flush
// at the top of some
static float yucca_leaf_half_width(float t)
{
	return 0.3f * (0.7f + 0.3f * smooth_step(0.0f, 0.3f, t)) * powf(fmaxf(1.0f - smooth_step(0.35f, 0.95f, t), 0.0f), 0.6f);
}

static void draw_yucca(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);

	if (part == 0)
	{
		const float green[3] = { 0.36f, 0.46f, 0.32f };
		const float blue[3] = { 0.42f, 0.52f, 0.46f };
		const float foot[3] = { 0.72f, 0.70f, 0.52f };
		const float rim[3] = { 0.78f, 0.74f, 0.58f };
		const float spine[3] = { 0.34f, 0.22f, 0.12f };
		const float thread[3] = { 0.90f, 0.88f, 0.80f };
		float foot_y = canvas->tall - 0.01f;
		float length = canvas->tall - 0.02f;
		float hue = random_float(random);

		for (int y = 0; y < canvas->height; y++)
		{
			for (int x = 0; x < canvas->width; x++)
			{
				float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float t = (foot_y - py) / length;
				float off = px - 0.5f;
				float half = yucca_leaf_half_width(t);
				float blade = clampf((half - fabsf(off)) * s + 0.5f, 0.0f, 1.0f);
				float color[3];

				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				if (blade > 0.0f)
				{
					float across = off / fmaxf(half, 1e-4f);
					float mottle = fractal_noise(noise_x + px * 6.0f, noise_y + py * 0.7f, 3);
					float lines = value_noise(noise_x + px * 90.0f, noise_y + py * 2.0f);
					float shade = (across < 0.0f ? 1.0f : 0.85f) * (1.0f - 0.15f * across * across);
					float rim_share = smooth_step(0.8f, 0.95f, fabsf(across));

					for (int k = 0; k < 3; k++)
					{
						float c = mixf(green[k], blue[k], hue) * (0.9f + 0.2f * mottle) * (0.93f + 0.14f * lines);

						c = mixf(c, rim[k], rim_share * 0.8f);
						c = mixf(c, foot[k], (1.0f - smooth_step(0.0f, 0.1f, t)) * 0.8f);
						color[k] = c * shade;
					}
				}
				else
				{
					color[0] = color[1] = color[2] = 0.0f;
				}
				// The tip's spine
				if (t > 0.93f)
				{
					float share = (t - 0.93f) / 0.07f;
					float spine_half = 0.04f * (1.0f - share) + 0.003f;
					float thorn = clampf((spine_half - fabsf(off)) * s + 0.5f, 0.0f, 1.0f);

					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], spine[k], thorn);
					}
					blade = fmaxf(blade, thorn);
				}
				if (blade <= 0.0f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					pixel[k] = color[k] * blade + pixel[k] * (1.0f - blade);
				}
				pixel[3] = blade + pixel[3] * (1.0f - blade);
			}
		}
		// The threads: peeling off its rims, curling out and up
		{
			paint_t white = { .dark = { 0.70f, 0.68f, 0.60f }, .light = { thread[0], thread[1], thread[2] }, .tip = { 0.94f, 0.92f, 0.86f },
				.tip_from = 1.0f };
			int threads = 7 + (int)(random_float(random) * 5.0f);

			for (int i = 0; i < threads; i++)
			{
				float t = random_range(random, 0.15f, 0.8f);
				float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
				float bx = 0.5f + side * yucca_leaf_half_width(t) * 0.97f;
				float by = foot_y - t * length;
				float reach = random_range(random, 0.25f, 0.6f);
				float curl = random_range(random, 0.6f, 1.4f);
				float x0 = bx;
				float y0 = by;

				// (a few short pieces, turning as they go: a curl)
				for (int k = 1; k <= 8; k++)
				{
					float share = (float)k / 8.0f;
					float angle = side * (0.3f + curl * share * 2.2f);
					float x1 = x0 + sinf(angle) * reach / 8.0f;
					float y1 = y0 - cosf(angle) * reach / 8.0f;

					if (x1 < 0.02f || x1 > 0.98f)
					{
						break;
					}
					draw_segment(canvas, x0, y0, 0.012f, x1, y1, 0.009f, 0.0f, 1.0f, &white);
					x0 = x1;
					y0 = y1;
				}
			}
		}
		return;
	}
	// Part 1: a cluster of nodding bells at a branch's tip
	{
		paint_t pedicel = { .dark = { 0.36f, 0.40f, 0.22f }, .light = { 0.60f, 0.62f, 0.38f }, .tip = { 0.60f, 0.62f, 0.38f }, .tip_from = 1.0f };
		float tall = canvas->tall;
		float fx = 0.5f;
		float fy = tall - 0.02f;
		int bells = 9;

		// (the cluster's own little stalk, up the middle)
		draw_curve(canvas, fx, fy, fx, fy - 0.3f, fx, fy - 0.55f, 0.012f, 0.008f, &pedicel);
		for (int i = 0; i < bells; i++)
		{
			float share = ((float)i + 0.5f) / (float)bells;
			float side = (i & 1) ? 1.0f : -1.0f;
			float ay = fy - 0.15f - 0.42f * share * random_range(random, 0.9f, 1.1f);
			float reach = random_range(random, 0.14f, 0.24f) * (1.0f - 0.4f * share);
			float hx = fx + side * reach;
			float hy = ay - random_range(random, 0.03f, 0.08f);
			float bell = random_range(random, 0.11f, 0.14f) * (1.0f - 0.2f * share);
			float lean = side * random_range(random, 0.1f, 0.35f);
			float flush = random_float(random) < 0.4f ? random_range(random, 0.2f, 0.6f) : 0.0f;
			paint_t petals = { .dark = { 0.70f, 0.68f - 0.1f * flush, 0.56f }, .light = { 0.98f, 0.96f, 0.86f }, .tip = { 0.94f, 0.92f, 0.82f },
				.tip_from = 0.85f };
			paint_t blush = { .dark = { 0.56f, 0.44f, 0.46f }, .light = { 0.80f, 0.66f, 0.66f }, .tip = { 0.80f, 0.66f, 0.66f }, .tip_from = 1.0f };
			// (the bell hangs: its top at the pedicel's end, its mouth down)
			float bx = hx + sinf(lean) * bell;
			float by = hy + cosf(lean) * bell;

			draw_curve(canvas, fx, ay, (fx + hx) * 0.5f, hy - 0.03f, hx, hy, 0.005f, 0.004f, &pedicel);
			// (a solid bell: narrow at its top, swelling to its mouth; its three
			// outer tepals' tips just parted at the rim)
			for (int k = -1; k <= 1; k++)
			{
				float spread = (float)k * bell * 0.28f;
				float mx = bx + spread * cosf(lean);
				float my = by - spread * sinf(lean);

				draw_segment(canvas, hx + sinf(lean) * bell * 0.75f + spread * 0.9f * cosf(lean), hy + cosf(lean) * bell * 0.75f - spread * 0.9f * sinf(lean),
					bell * 0.16f, mx, my, bell * 0.03f, 0.8f, 1.0f, &petals);
			}
			draw_segment(canvas, hx, hy, bell * 0.2f, hx + sinf(lean) * bell * 0.78f, hy + cosf(lean) * bell * 0.78f, bell * 0.44f, 0.0f, 0.8f,
				&petals);
			if (flush > 0.0f)
			{
				draw_segment(canvas, hx, hy, bell * 0.1f, hx + sinf(lean) * bell * 0.2f, hy + cosf(lean) * bell * 0.2f, bell * 0.17f, 0.0f, 1.0f, &blush);
			}
		}
	}
}

// --- Ocotillo --------------------------------------------------------------------------

// An ocotillo's (Fouquieria splendens): part 0 a stretch of its leafy
// whip, part 1 a cluster of its flowers (scarlet tubes, their lobes curled
// back at their mouths, yellow stamens peeping out, buds at the top)
static void draw_ocotillo(canvas_t *canvas, random_t *random, int part)
{
	if (part == 0)
	{
		// A stretch of a leafy whip, for cards laid along the whip: the
		// whip up its middle, gray green, a stout gray spine every few
		// centimetres, a tuft of small bright green leaves under each,
		// crowding it all the way up
		oval_leaf_paint_t leaf = {
			.blade = { 0.38f, 0.52f, 0.20f }, .midrib = { 0.48f, 0.60f, 0.28f }, .rim = { 0.28f, 0.40f, 0.14f },
			.young = { 0.42f, 0.58f, 0.18f }, .under = { 0.44f, 0.56f, 0.28f }, .mottle = 0.25f, .pointed = 0.0f, .veins = 0.1f,
			.widest = 0.72f, .slender = 1.0f, .smooth = 1.0f, .matte = 0.3f, .stalk = 0.03f,
		};
		paint_t whip = { .dark = { 0.26f, 0.32f, 0.18f }, .light = { 0.50f, 0.58f, 0.36f }, .tip = { 0.50f, 0.58f, 0.36f }, .tip_from = 1.0f,
			.rough = 0.4f };
		paint_t spine = { .dark = { 0.40f, 0.38f, 0.34f }, .light = { 0.74f, 0.71f, 0.64f }, .tip = { 0.34f, 0.30f, 0.26f }, .tip_from = 0.7f };
		float foot_y = canvas->tall - 0.02f;
		float top_y = 0.03f;
		int nodes = 20;

		draw_segment(canvas, 0.5f, foot_y, 0.06f, 0.5f, top_y, 0.055f, 0.0f, 1.0f, &whip);
		for (int n = 0; n < nodes; n++)
		{
			float y = foot_y - ((float)n + random_range(random, 0.2f, 0.8f)) / (float)nodes * (foot_y - top_y - 0.05f);
			float side = (n & 1) ? 1.0f : -1.0f;
			float sx = 0.5f + side * 0.04f;
			int leaves = 6 + (int)(random_float(random) * 4.0f);

			for (int i = 0; i < leaves; i++)
			{
				float angle = side * random_range(random, 0.3f, 1.5f) + random_range(random, -0.3f, 0.3f);
				float length = random_range(random, 0.2f, 0.3f);

				queue_oval_leaf(canvas, sx, y + 0.02f, angle, length, length * 0.34f, random_range(random, -0.2f, 0.2f), random_range(random, 0.5f, 1.0f),
					random_range(random, 0.0f, 0.4f), random_range(random, 0.85f, 1.1f), 0.0f, &leaf, 0.0f);
			}
			// (the ones on the far side of the whip, a few, peeping past it)
			for (int i = 0; i < 3; i++)
			{
				float angle = -side * random_range(random, 0.4f, 1.2f);
				float length = random_range(random, 0.18f, 0.25f);

				queue_oval_leaf(canvas, 0.5f - side * 0.03f, y + 0.03f, angle, length, length * 0.34f, 0.0f, random_range(random, 0.4f, 0.8f), 0.2f,
					random_range(random, 0.75f, 0.9f), 0.0f, &leaf, 0.0f);
			}
		}
		flush_oval_leaves(canvas, NULL);
		for (int n = 0; n < nodes; n++)
		{
			float y = foot_y - ((float)n + 0.5f) / (float)nodes * (foot_y - top_y - 0.05f);
			float side = (n & 1) ? 1.0f : -1.0f;

			draw_segment(canvas, 0.5f + side * 0.03f, y, 0.028f, 0.5f + side * random_range(random, 0.14f, 0.22f), y - random_range(random, 0.08f, 0.14f), 0.004f,
				0.0f, 1.0f, &spine);
		}
		return;
	}
	{
		// A small loose cluster of its flowers at a twig's tip: a short
		// red axis, scarlet tubes out of it, buds at the top
		paint_t axis = { .dark = { 0.40f, 0.14f, 0.10f }, .light = { 0.70f, 0.30f, 0.20f }, .tip = { 0.70f, 0.30f, 0.20f }, .tip_from = 1.0f };
		paint_t stamen = { .dark = { 0.80f, 0.66f, 0.20f }, .light = { 0.98f, 0.88f, 0.40f }, .tip = { 0.98f, 0.88f, 0.40f }, .tip_from = 1.0f };
		float tall = canvas->tall;
		float foot_y = tall - 0.02f;
		float top_y = 0.06f;
		int flowers = 12;

		draw_curve(canvas, 0.5f, foot_y, 0.5f + random_range(random, -0.05f, 0.05f), (foot_y + top_y) * 0.5f, 0.5f, top_y, 0.025f, 0.012f, &axis);
		for (int i = 0; i < flowers; i++)
		{
			float share = ((float)i + random_range(random, 0.0f, 0.6f)) / (float)flowers;
			float y = top_y + 0.04f + share * (foot_y - top_y - 0.1f);
			float side = (i & 1) ? 1.0f : -1.0f;
			float open = smooth_step(0.05f, 0.35f, share);
			float angle = side * random_range(random, 0.5f, 1.1f);
			float pedicel = 0.05f + 0.04f * open;
			float bx = 0.5f + sinf(angle) * pedicel;
			float by = y - cosf(angle) * pedicel;
			float length = mixf(0.1f, random_range(random, 0.28f, 0.36f), open);
			float heading = angle * random_range(random, 0.8f, 1.1f);
			float tx = bx + sinf(heading) * length;
			float ty = by - cosf(heading) * length;
			float shade = random_range(random, 0.85f, 1.1f);
			paint_t tube = { .dark = { 0.55f * shade, 0.10f, 0.06f }, .light = { 0.97f * shade, 0.30f, 0.14f }, .tip = { 0.99f, 0.46f, 0.20f },
				.tip_from = 0.75f };

			if (tx < 0.05f || tx > 0.95f)
			{
				continue;
			}
			draw_segment(canvas, 0.5f, y, 0.01f, bx, by, 0.008f, 0.0f, 1.0f, &axis);
			draw_segment(canvas, bx, by, 0.028f, tx, ty, 0.04f + 0.01f * open, 0.0f, 1.0f, &tube);
			if (open > 0.5f)
			{
				for (int k = -1; k <= 1; k += 2)
				{
					float lobe = heading + (float)k * 1.4f;

					draw_segment(canvas, tx, ty, 0.02f, tx + sinf(lobe) * 0.05f, ty - cosf(lobe) * 0.05f, 0.01f, 0.0f, 1.0f, &tube);
				}
				draw_segment(canvas, tx, ty, 0.005f, tx + sinf(heading) * 0.08f, ty - cosf(heading) * 0.08f, 0.004f, 0.0f, 1.0f, &stamen);
			}
		}
	}
}

// --- Date palm -------------------------------------------------------------------------

// A date palm's frond (Phoenix dactylifera), its foot at the picture's
// foot: a stout pale rachis up the middle, thick at its foot and drawn out
// to its tip; its lowest part a bare stalk with long sharp yellowish spines
// out of its sides (the lowest pinnae turned spines); then the pinnae, a
// hundred or so a side: stiff, narrow, pointed, gray to blue green under a
// waxy bloom, out of the rachis forwards (towards the tip) at varying
// angles, in little groups, the longest a third of the way up, shorter to
// the tip. Dead: straw to brown, the pinnae limp and fewer, hanging back
// along the rachis, some broken
static void draw_date_palm_frond(canvas_t *canvas, random_t *random, bool dead, bool yellowed)
{
	float tall = canvas->tall;
	float foot_y = tall - 0.01f;
	float top_y = 0.01f;
	float length = foot_y - top_y;
	paint_t rachis = dead ? (paint_t){ .dark = { 0.40f, 0.32f, 0.20f }, .light = { 0.70f, 0.60f, 0.42f }, .tip = { 0.56f, 0.46f, 0.30f },
		.tip_from = 0.8f, .rough = 0.3f }
		: (paint_t){ .dark = { 0.46f, 0.48f, 0.30f }, .light = { 0.80f, 0.80f, 0.58f }, .tip = { 0.52f, 0.60f, 0.42f }, .tip_from = 0.6f, .rough = 0.2f };
	paint_t spine = dead ? (paint_t){ .dark = { 0.42f, 0.34f, 0.22f }, .light = { 0.66f, 0.56f, 0.40f }, .tip = { 0.30f, 0.24f, 0.16f }, .tip_from = 0.7f }
		: (paint_t){ .dark = { 0.56f, 0.54f, 0.34f }, .light = { 0.86f, 0.82f, 0.56f }, .tip = { 0.40f, 0.34f, 0.24f }, .tip_from = 0.7f };
	float spines_to = 0.18f;
	int pinnae = 120;

	if (yellowed && !dead)
	{
		rachis = (paint_t){ .dark = { 0.54f, 0.48f, 0.22f }, .light = { 0.90f, 0.82f, 0.46f }, .tip = { 0.70f, 0.64f, 0.30f }, .tip_from = 0.6f, .rough = 0.2f };
	}

	// The rachis: a gentle curve up the middle
	draw_curve(canvas, 0.5f, foot_y, 0.5f + random_range(random, -0.02f, 0.02f), (foot_y + top_y) * 0.5f, 0.5f, top_y, 0.028f, 0.004f, &rachis);
	// The spines, along the stalk's sides, out and forward
	for (int i = 0; i < 18; i++)
	{
		float t = 0.03f + (spines_to - 0.03f) * ((float)i + random_range(random, 0.0f, 0.7f)) / 18.0f;
		float y = foot_y - t * length;
		float side = (i & 1) ? 1.0f : -1.0f;
		float angle = side * random_range(random, 0.35f, 0.7f);
		float spine_length = mixf(0.08f, 0.22f, t / spines_to) * random_range(random, 0.8f, 1.15f);

		draw_segment(canvas, 0.5f + side * 0.018f, y, 0.012f, 0.5f + side * 0.018f + sinf(angle) * spine_length, y - cosf(angle) * spine_length, 0.002f,
			0.0f, 1.0f, &spine);
	}
	// The pinnae, both sides, in little groups (two or three close, then a
	// gap), each group's at its own angle
	for (int side_index = 0; side_index < 2; side_index++)
	{
		float side = side_index == 0 ? -1.0f : 1.0f;
		float group_angle = 0.0f;

		for (int i = 0; i < pinnae; i++)
		{
			float t = spines_to + (0.99f - spines_to) * ((float)i + random_range(random, 0.0f, 0.5f)) / (float)pinnae;
			float y = foot_y - t * length;
			float up = (t - spines_to) / (1.0f - spines_to);
			// (longest a third up, to short at the tip)
			float reach = 0.46f * powf(sinf(PI_F * fminf(0.1f + 0.9f * up, 1.0f)), 0.6f) * random_range(random, 0.8f, 1.1f) + 0.02f;
			float x0 = 0.5f + side * mixf(0.022f, 0.004f, up);
			float angle;
			float x1;
			float y1;
			float shade = random_range(random, 0.85f, 1.1f);
			paint_t pinna;

			if (i % 3 == 0)
			{
				group_angle = random_range(random, 0.45f, 0.95f);
			}
			if (dead)
			{
				// (limp: hanging back down along the rachis, some broken short)
				angle = side * random_range(random, 2.4f, 2.9f);
				reach *= random_float(random) < 0.25f ? random_range(random, 0.2f, 0.5f) : random_range(random, 0.7f, 0.95f);
				if (random_float(random) < 0.2f)
				{
					continue;
				}
			}
			else
			{
				angle = side * (group_angle + random_range(random, -0.08f, 0.08f));
			}
			x1 = x0 + sinf(angle) * reach;
			y1 = y - cosf(angle) * reach;
			if (x1 < 0.01f || x1 > 0.99f)
			{
				// (kept in the picture: shortened to its edge)
				float keep = ((side < 0.0f ? 0.01f : 0.99f) - x0) / (x1 - x0);

				x1 = x0 + (x1 - x0) * keep;
				y1 = y + (y1 - y) * keep;
			}
			if (dead)
			{
				float age = random_float(random);

				pinna = (paint_t){ .dark = { 0.34f * shade, 0.27f * shade, 0.16f }, .light = { mixf(0.72f, 0.56f, age) * shade, mixf(0.62f, 0.42f, age) * shade, 0.30f },
					.tip = { 0.42f, 0.32f, 0.20f }, .tip_from = 0.7f };
			}
			else if (yellowed)
			{
				// (yellow green, golden to their tips, some more than others:
				// a palm in poor soil, or in the sun's full glare)
				float gold = powf(random_float(random), 1.4f);

				pinna = (paint_t){ .dark = { mixf(0.25f, 0.34f, gold) * shade, mixf(0.29f, 0.29f, gold) * shade, 0.10f * shade },
					.light = { mixf(0.50f, 0.68f, gold) * shade, mixf(0.57f, 0.61f, gold) * shade, mixf(0.22f, 0.18f, gold) * shade },
					.tip = { 0.82f, 0.65f, 0.20f }, .tip_from = mixf(0.75f, 0.45f, gold) };
			}
			else
			{
				float blue = random_float(random);

				// (gray olive green: a little bluer on some, never teal)
				pinna = (paint_t){ .dark = { 0.20f * shade, 0.25f * shade, mixf(0.13f, 0.17f, blue) * shade },
					.light = { 0.42f * shade, 0.48f * shade, mixf(0.30f, 0.37f, blue) * shade },
					.tip = { 0.42f, 0.44f, 0.30f }, .tip_from = 0.85f };
			}
			// (narrow, widest near its foot, pointed: a folded leaflet seen
			// from above, its fold a light line along it)
			draw_segment(canvas, x0, y, 0.006f, (x0 * 2.0f + x1) / 3.0f, (y * 2.0f + y1) / 3.0f, 0.011f, 0.0f, 0.4f, &pinna);
			draw_segment(canvas, (x0 * 2.0f + x1) / 3.0f, (y * 2.0f + y1) / 3.0f, 0.011f, x1, y1, 0.0015f, 0.4f, 1.0f, &pinna);
		}
	}
}

// A bunch of dates hanging under the crown, its stalk at the picture's
// top (the card hung by its foot: the picture's foot at the stalk's base):
// a stout orange stalk arching out and down, then a broom of thin yellow
// orange strands hanging from its end, dates all along each: oval, amber
// to red brown, glossy, crowded
static void draw_date_cluster(canvas_t *canvas, random_t *random)
{
	paint_t stalk = { .dark = { 0.58f, 0.34f, 0.10f }, .light = { 0.95f, 0.68f, 0.26f }, .tip = { 0.90f, 0.60f, 0.22f }, .tip_from = 1.0f };
	paint_t strand = { .dark = { 0.62f, 0.42f, 0.14f }, .light = { 0.96f, 0.76f, 0.34f }, .tip = { 0.96f, 0.76f, 0.34f }, .tip_from = 1.0f };
	float tall = canvas->tall;
	// (the picture's foot is where it hangs from: the strands hang towards
	// its top)
	float hang_x = 0.5f;
	float hang_y = tall - 0.03f;
	float bend_x = 0.5f + random_range(random, -0.05f, 0.05f);
	float bend_y = tall * 0.62f;
	int strands = 34;

	draw_curve(canvas, hang_x, hang_y, hang_x + 0.03f, (hang_y + bend_y) * 0.5f, bend_x, bend_y, 0.035f, 0.025f, &stalk);
	for (int i = 0; i < strands; i++)
	{
		float spread = ((float)i / (float)(strands - 1) - 0.5f) * 0.8f + random_range(random, -0.05f, 0.05f);
		float ex = bend_x + spread * random_range(random, 0.7f, 1.0f);
		float ey = random_range(random, 0.04f, 0.16f);
		float cx = bend_x + spread * 0.5f;
		float cy = bend_y - 0.08f;
		int dates = 6 + (int)(random_float(random) * 5.0f);

		draw_curve(canvas, bend_x, bend_y, cx, cy, ex, ey, 0.006f, 0.004f, &strand);
		for (int k = 0; k < dates; k++)
		{
			float t = 0.3f + 0.7f * ((float)k + random_range(random, 0.0f, 0.8f)) / (float)dates;
			float one = 1.0f - t;
			float px = one * one * bend_x + 2.0f * one * t * cx + t * t * ex + random_range(random, -0.015f, 0.015f);
			float py = one * one * bend_y + 2.0f * one * t * cy + t * t * ey;
			float ripe = random_float(random);
			float shade = random_range(random, 0.85f, 1.1f);
			paint_t date = { .dark = { mixf(0.62f, 0.34f, ripe) * shade, mixf(0.36f, 0.14f, ripe) * shade, mixf(0.08f, 0.06f, ripe) },
				.light = { mixf(0.98f, 0.70f, ripe) * shade, mixf(0.66f, 0.30f, ripe) * shade, mixf(0.20f, 0.12f, ripe) },
				.tip = { mixf(0.90f, 0.56f, ripe), mixf(0.56f, 0.22f, ripe), 0.12f }, .tip_from = 0.8f };

			// (hanging: its long way along the strand, a little each way)
			draw_segment(canvas, px, py + 0.012f, 0.021f, px, py - 0.012f, 0.019f, 0.0f, 1.0f, &date);
		}
	}
}

// A cactus's flower (a cup head: from above, part 0; from below, 1): rings
// of glossy petals, variant 0 a prickly pear's (broad, lemon yellow, a
// green stigma in a crowd of yellow stamens), 1 a saguaro's (waxy white,
// a cream-yellow crowd of stamens), 2 a barrel cactus's (yellow-orange,
// red at their feet), 3 a hedgehog cactus's (magenta, a green stigma);
// from below the outer petals' backs, greener, a scaly green ovary
static void draw_cactus_flower(canvas_t *canvas, random_t *random, int part, int variant)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	static const float tips[4][3] = { { 0.98f, 0.86f, 0.20f }, { 0.98f, 0.97f, 0.92f }, { 0.98f, 0.72f, 0.16f }, { 0.88f, 0.20f, 0.56f } };
	static const float feet[4][3] = { { 0.94f, 0.70f, 0.10f }, { 0.92f, 0.90f, 0.78f }, { 0.80f, 0.22f, 0.10f }, { 0.62f, 0.10f, 0.34f } };
	static const float stamen[4][3] = { { 0.98f, 0.88f, 0.40f }, { 0.96f, 0.88f, 0.50f }, { 0.98f, 0.82f, 0.30f }, { 0.96f, 0.86f, 0.40f } };
	const float green[3] = { 0.34f, 0.46f, 0.20f };
	const int counts[3] = { 12, 10, 8 };
	const float lengths[3] = { 0.46f, 0.40f, 0.33f };
	const float widths[3] = { variant == 3 ? 0.07f : 0.12f, variant == 3 ? 0.06f : 0.10f, variant == 3 ? 0.05f : 0.09f };
	float turns[3];

	for (int ring = 0; ring < 3; ring++)
	{
		turns[ring] = random_range(random, 0.0f, 2.0f * PI_F);
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float dx = ((float)x + 0.5f) / s - 0.5f;
			float dy = ((float)y + 0.5f) / s - 0.5f;
			float r = sqrtf(dx * dx + dy * dy);
			float coverage = 0.0f;
			float color[3] = { 0.0f, 0.0f, 0.0f };

			for (int ring = 0; ring < (part == 0 ? 3 : 1); ring++)
			{
				for (int n = 0; n < counts[ring]; n++)
				{
					float angle = turns[ring] + 2.0f * PI_F * ((float)n + 0.5f * (float)(ring & 1)) / (float)counts[ring];
					float along;
					float inside = lily_petal(dx, dy, angle, 0.02f, lengths[ring] * (0.92f + 0.12f * value_noise(noise_x + (float)(ring * 20 + n), noise_y)), widths[ring], &along);
					float petal = clampf(inside * s + 0.5f, 0.0f, 1.0f);

					if (petal <= 0.0f)
					{
						continue;
					}
					for (int k = 0; k < 3; k++)
					{
						float c = mixf(feet[variant][k], tips[variant][k], smooth_step(0.05f, 0.5f, along));

						if (part == 1)
						{
							c = mixf(c, green[k], 0.35f * (1.0f - along));
						}
						c *= (1.0f - 0.2f * (1.0f - smooth_step(0.0f, 0.02f, inside))) * (0.94f + 0.06f * (float)ring);
						color[k] = color[k] * (1.0f - petal) + c * petal;
					}
					coverage = coverage * (1.0f - petal) + petal;
				}
			}
			if (part == 0)
			{
				float crowd = clampf((0.14f - r) * s + 0.5f, 0.0f, 1.0f) * smooth_step(0.3f, 0.6f, value_noise(noise_x + atan2f(dy, dx) * 40.0f, noise_y + r * 70.0f));
				float stigma = (variant == 0 || variant == 3) ? clampf((0.04f - r) * s + 0.5f, 0.0f, 1.0f) : 0.0f;

				for (int k = 0; k < 3; k++)
				{
					color[k] = color[k] * (1.0f - crowd) + stamen[variant][k] * crowd;
					color[k] = color[k] * (1.0f - stigma) + green[k] * 1.4f * stigma;
				}
				coverage = coverage * (1.0f - crowd) + crowd;
			}
			else
			{
				float ovary = clampf((0.16f - r) * s + 0.5f, 0.0f, 1.0f);
				float scales = smooth_step(0.6f, 0.9f, fabsf(sinf(atan2f(dy, dx) * 6.0f + r * 40.0f)));

				for (int k = 0; k < 3; k++)
				{
					color[k] = color[k] * (1.0f - ovary) + green[k] * (0.85f + 0.25f * scales) * ovary;
				}
				coverage = coverage * (1.0f - ovary) + ovary;
			}
			if (coverage <= 0.0f)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				float c = color[k] / fmaxf(coverage, 1e-4f);

				pixel[k] = c * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A prickly pear's fruit's skin (round the fruit, its top at the
// picture's): red-purple, ripening greener down to its foot, areole dots
// of brown glochids in staggered rows, its top a sunk scar
static void draw_cactus_fruit(canvas_t *canvas, random_t *random)
{
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	const float ripe[3] = { 0.60f, 0.10f, 0.22f };
	const float young[3] = { 0.50f, 0.40f, 0.18f };
	const float dot_color[3] = { 0.62f, 0.50f, 0.28f };

	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float u = ((float)x + 0.5f) / (float)canvas->width;
			float v = ((float)y + 0.5f) / (float)canvas->height;
			float row = floorf(v * 7.0f);
			float cell_u = u * 6.0f + ((int)row & 1 ? 0.5f : 0.0f);
			float du = (cell_u - floorf(cell_u) - 0.5f) / 6.0f;
			float dv = (v * 7.0f - row - 0.5f) / 7.0f;
			float dot = 1.0f - smooth_step(0.012f, 0.02f, sqrtf(du * du + dv * dv));
			float mottle = fractal_noise(noise_x + u * 6.0f, noise_y + v * 6.0f, 3);

			for (int k = 0; k < 3; k++)
			{
				float c = mixf(ripe[k], young[k], smooth_step(0.6f, 1.0f, v) * 0.7f) * (0.85f + 0.3f * mottle);

				c = mixf(c, dot_color[k], dot * (v > 0.08f ? 1.0f : 0.0f));
				c *= 1.0f - 0.4f * (1.0f - smooth_step(0.0f, 0.08f, v));
				pixel[k] = c;
			}
			pixel[3] = 1.0f;
		}
	}
}

// --- Ferns ------------------------------------------------------------------------------

// A leaf's color and how it is marked
typedef struct
{
	float base[3];                 // its blade
	float vein[3];                 // along its middle
	float edge[3];                 // towards its rim
	float vein_width;              // of the half width
	float mottle;                  // the fine unevenness (0: none)
	float costa[3];                // a pinna's midrib
} blade_paint_t;

// A flat blade from (bx, by) heading at angle (radians, 0 up the picture,
// positive to the right) length long, at most half_width wide each side,
// bent by curl over it: its outline round at the foot, pointed at the tip
// (sharpness), its rim cut into teeth (teeth of them each side, tooth deep,
// of the half width, the teeth leaning towards the tip). Drawn over what is
// there; the tip's side of a tooth sloped, its foot's side steep
static void draw_blade(canvas_t *canvas, float bx, float by, float angle, float length, float half_width, float curl, int teeth, float tooth,
	float foot_width, const blade_paint_t *paint)
{
	float s = canvas->scale;
	float reach = (length + half_width) * s + 2.0f;
	int left = (int)floorf(bx * s - reach);
	int right = (int)ceilf(bx * s + reach);
	int top = (int)floorf(by * s - reach);
	int bottom = (int)ceilf(by * s + reach);
	float along_x = sinf(angle);
	float along_y = -cosf(angle);

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - bx;
			float py = ((float)y + 0.5f) / s - by;
			float u = px * along_x + py * along_y;
			float v = px * along_y * -1.0f * -1.0f;
			float t;
			float bend;
			float width;
			float across;
			float coverage;
			float color[3];
			float *pixel;

			// (across: to the right of the heading; the curl shifts the
			// midline sideways as a parabola along it)
			v = px * -along_y + py * along_x;
			if (u < 0.0f || u > length)
			{
				continue;
			}
			t = u / length;
			bend = curl * length * t * t * 0.5f;
			v -= bend;
			// The outline: a foot this wide, swelling, then narrowing to
			// the tip
			width = half_width * (foot_width + (1.0f - foot_width) * sinf(PI_F * fminf(t * 1.6f, 1.0f) * 0.5f)) * powf(fmaxf(1.0f - t, 0.0f), 0.55f);
			if (teeth > 0 && tooth > 0.0f)
			{
				float phase = t * (float)teeth;
				float within = phase - floorf(phase);

				// (a saw's tooth: rising slowly towards the tip, dropping back)
				width *= 1.0f - tooth * (1.0f - within) * (1.0f - within);
			}
			coverage = clampf((width - fabsf(v)) * s + 0.5f, 0.0f, 1.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			across = fabsf(v) / fmaxf(width, 1e-5f);
			for (int k = 0; k < 3; k++)
			{
				color[k] = mixf(paint->base[k], paint->edge[k], clampf((across - 0.6f) / 0.4f, 0.0f, 1.0f));
				if (across < paint->vein_width)
				{
					color[k] = mixf(color[k], paint->vein[k], 1.0f - across / paint->vein_width);
				}
			}
			if (paint->mottle > 0.0f)
			{
				float grain = value_noise((float)x / 3.0f, (float)y / 3.0f) * 0.6f + value_noise((float)x / 9.0f, (float)y / 9.0f) * 0.4f;
				// (the side veins: fine lines slanting out towards the tip)
				float side = fabsf(sinf((u * 1.0f - fabsf(v) * 0.9f) / fmaxf(half_width, 1e-4f) * 9.0f));

				for (int k = 0; k < 3; k++)
				{
					color[k] *= 1.0f + paint->mottle * ((grain - 0.5f) * 0.9f + (side > 0.92f ? 0.25f : 0.0f));
				}
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A tomato's leaflet from (bx, by) heading at angle (radians, 0 up the
// picture) length long, at most half_width each side: ovate, pointed at
// the tip, narrowing to its foot; each side cut by its own few notches
// (deep, narrow, at uneven places: the lobes between them), the rim
// finely toothed; a pale midrib, side veins slanting out towards the tip,
// the surface puckered between them; bent by curl. Drawn over what is there
static void draw_tomato_leaflet(canvas_t *canvas, random_t *random, float bx, float by, float angle, float length, float half_width, float curl,
	int notches, const blade_paint_t *paint)
{
	float s = canvas->scale;
	float reach = (length + half_width) * s + 2.0f;
	int left = (int)floorf(bx * s - reach);
	int right = (int)ceilf(bx * s + reach);
	int top = (int)floorf(by * s - reach);
	int bottom = (int)ceilf(by * s + reach);
	float along_x = sinf(angle);
	float along_y = -cosf(angle);
	// (each side's notches: where along it, how deep, how wide)
	float notch_at[2][4];
	float notch_depth[2][4];
	float noise_x = random_range(random, 0.0f, 300.0f);

	notches = notches > 4 ? 4 : notches;
	for (int side = 0; side < 2; side++)
	{
		for (int n = 0; n < notches; n++)
		{
			notch_at[side][n] = (0.18f + 0.52f * ((float)n + random_range(random, 0.2f, 0.8f)) / (float)notches);
			notch_depth[side][n] = random_range(random, 0.35f, 0.7f) * (1.0f - 0.4f * notch_at[side][n]);
		}
	}
	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - bx;
			float py = ((float)y + 0.5f) / s - by;
			float u = px * along_x + py * along_y;
			float v = px * -along_y + py * along_x;
			float t;
			float width;
			float across;
			float coverage;
			float color[3];
			float *pixel;
			int side;

			if (u < 0.0f || u > length)
			{
				continue;
			}
			t = u / length;
			v -= curl * length * t * t * 0.5f;
			side = v < 0.0f ? 0 : 1;
			// The outline: ovate, widest under its middle, then a long
			// taper to a sharp point (a straight-ish one: rounder, its end
			// read as cut off)
			width = half_width * powf(sinf(PI_F * 0.5f * fminf(t / 0.38f, 1.0f)), 0.7f) * powf(fmaxf(1.0f - fmaxf(t - 0.38f, 0.0f) / 0.62f, 0.0f), 1.25f);
			// (its notches: narrow cuts into it, each its own depth)
			for (int n = 0; n < notches; n++)
			{
				float off = (t - notch_at[side][n]) / 0.045f;

				width *= 1.0f - notch_depth[side][n] * expf(-off * off) * smooth_step(0.0f, 0.15f, t);
			}
			// (the rim's fine teeth)
			width *= 1.0f - 0.06f * (0.5f + 0.5f * sinf(t * 70.0f + (float)side * 1.7f));
			coverage = clampf((width - fabsf(v)) * s + 0.5f, 0.0f, 1.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			across = fabsf(v) / fmaxf(half_width, 1e-5f);
			{
				// (the side veins slanting out to the tip, puckered between)
				float vein_place = (u - fabsf(v) * 1.1f) / fmaxf(length, 1e-4f) * 9.0f;
				float vein_line = 1.0f - smooth_step(0.0f, 0.12f, fabsf(vein_place - floorf(vein_place + 0.5f)));
				float pucker = value_noise(noise_x + (float)x / (s * 0.006f), (float)y / (s * 0.006f)) * 0.6f
					+ value_noise(noise_x * 0.5f + (float)x / (s * 0.02f), (float)y / (s * 0.02f)) * 0.4f;
				float midrib = 1.0f - smooth_step(paint->vein_width * 0.5f, paint->vein_width, across);

				for (int k = 0; k < 3; k++)
				{
					color[k] = mixf(paint->base[k], paint->edge[k], smooth_step(0.5f, 1.0f, fabsf(v) / fmaxf(width, 1e-5f)));
					color[k] *= 1.0f + paint->mottle * (pucker - 0.5f) * 0.6f;
					color[k] = mixf(color[k], paint->vein[k], vein_line * 0.4f * (1.0f - smooth_step(0.6f, 1.0f, fabsf(v) / fmaxf(width, 1e-5f))));
					color[k] = mixf(color[k], paint->vein[k], midrib);
				}
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A tomato's leaf: compound, upright, its stalk (the rachis: pale green,
// a little hairy) up the middle from the picture's foot; a big leaflet at
// its tip, pairs of leaflets up it slanting out and up, the lower ones on
// short stalks, each pointed, cut into a few deep lobes and toothed, its
// surface puckered (the mottle) with its side veins; tiny leaflets between
// the pairs. Its own colors, no light baked in
static void draw_tomato_leaf(canvas_t *canvas, random_t *random)
{
	const blade_paint_t leaflet = { .base = { 0.25f, 0.43f, 0.13f }, .vein = { 0.44f, 0.6f, 0.26f }, .edge = { 0.31f, 0.49f, 0.17f },
		.vein_width = 0.035f, .mottle = 0.45f, .costa = { 0.44f, 0.6f, 0.26f } };
	const blade_paint_t young = { .base = { 0.3f, 0.5f, 0.16f }, .vein = { 0.46f, 0.62f, 0.28f }, .edge = { 0.35f, 0.54f, 0.2f },
		.vein_width = 0.08f, .mottle = 0.4f, .costa = { 0.46f, 0.62f, 0.28f } };
	paint_t rachis = { .dark = { 0.24f, 0.36f, 0.13f }, .light = { 0.5f, 0.64f, 0.3f }, .tip = { 0.48f, 0.62f, 0.28f }, .tip_from = 1.0f };
	float foot_x = 0.5f;
	float foot_y = canvas->tall;
	float top_y = canvas->tall * 0.36f;
	float lean = random_range(random, -0.04f, 0.04f);
	// The rachis: a curve bowing to one side (a straight one looked ruled),
	// the leaflets on it where it is, turned as it turns
	float bow = random_range(random, 0.05f, 0.09f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float control_x = foot_x + bow;
	float control_y = (foot_y + top_y) * 0.5f;
	float end_x = foot_x + lean;
	float end_y = top_y + 0.02f;
	float rachis_length = foot_y - top_y;
	int pairs = 4;

	// The leaflets first (the rachis over their feet)
	for (int p = 0; p < pairs; p++)
	{
		// (from low on the rachis up: the lowest smaller, the top pair the
		// biggest under the tip's)
		float share = 0.14f + 0.235f * (float)p;
		float size = 0.8f + 0.1f * (float)p;

		for (int side = -1; side <= 1; side += 2)
		{
			// (the two of a pair not alike: one a little higher up the
			// rachis, each its own size and slant)
			float side_share = share + (float)side * random_range(random, 0.02f, 0.06f) / rachis_length * (p % 2 == 0 ? -1.0f : 1.0f);
			float side_x;
			float side_y;
			float heading;
			float angle;
			float length = random_range(random, 0.2f, 0.3f) * size;
			float stalk = p == 0 ? 0.035f : 0.015f;
			float start_x;
			float start_y;
			// (lobes: a few deep ones; a little curled towards the tip)
			int lobes = 3 + (int)(random_float(random) * 2.0f);

			quadratic_at(foot_x, foot_y, control_x, control_y, end_x, end_y, side_share, &side_x, &side_y, &heading);
			angle = heading + (float)side * random_range(random, 0.85f, 1.35f) - 0.12f * (float)p * (float)side;
			start_x = side_x + sinf(angle) * stalk;
			start_y = side_y - cosf(angle) * stalk;
			draw_curve(canvas, side_x, side_y, (side_x + start_x) * 0.5f, (side_y + start_y) * 0.5f, start_x, start_y, 0.006f, 0.005f, &rachis);
			draw_tomato_leaflet(canvas, random, start_x, start_y, angle, length, length * random_range(random, 0.36f, 0.42f),
				(float)-side * random_range(random, 0.1f, 0.35f), lobes, &leaflet);
		}
		// (a pair of tiny ones a little above, between this pair and the next)
		if (p < pairs - 1)
		{
			float tiny_x;
			float tiny_y;
			float heading;

			quadratic_at(foot_x, foot_y, control_x, control_y, end_x, end_y, share + 0.11f, &tiny_x, &tiny_y, &heading);
			for (int side = -1; side <= 1; side += 2)
			{
				float angle = heading + (float)side * random_range(random, 0.8f, 1.2f);

				draw_tomato_leaflet(canvas, random, tiny_x, tiny_y, angle, random_range(random, 0.06f, 0.09f), 0.03f, 0.0f, 1, &young);
			}
		}
	}
	// The tip's leaflet: the biggest, on along the rachis's way at its end
	{
		float x;
		float y;
		float heading;

		quadratic_at(foot_x, foot_y, control_x, control_y, end_x, end_y, 1.0f, &x, &y, &heading);
		draw_tomato_leaflet(canvas, random, end_x, end_y - 0.01f, heading * 0.6f + random_range(random, -0.08f, 0.08f), random_range(random, 0.32f, 0.36f),
			0.14f, random_range(random, -0.15f, 0.15f), 3, &leaflet);
	}
	// The rachis: from the foot up to the tip's leaflet, thinning
	draw_curve(canvas, foot_x, foot_y, control_x, control_y, end_x, end_y, 0.01f, 0.006f, &rachis);
}

// The two nearest of a jittered grid's points to (x, y) (cells cell_size
// wide): how far the nearest is, and how far the second
static void cell_distances(float x, float y, float cell_size, int seed, float *nearest, float *second)
{
	int ix = (int)floorf(x / cell_size);
	int iy = (int)floorf(y / cell_size);

	*nearest = 1e9f;
	*second = 1e9f;
	for (int j = -1; j <= 1; j++)
	{
		for (int i = -1; i <= 1; i++)
		{
			int cx = ix + i;
			int cy = iy + j;
			float point_x = ((float)cx + 0.1f + 0.8f * hash_unit(cx * 2 + seed, cy)) * cell_size;
			float point_y = ((float)cy + 0.1f + 0.8f * hash_unit(cx, cy * 2 + seed + 7)) * cell_size;
			float distance = sqrtf((x - point_x) * (x - point_x) + (y - point_y) * (y - point_y));

			if (distance < *nearest)
			{
				*second = *nearest;
				*nearest = distance;
			}
			else if (distance < *second)
			{
				*second = distance;
			}
		}
	}
}

// How a jittered grid's nearest point lies from (x, y) (as cell_distances,
// the same grid): 0..1 by the way to it, round from one side; to light each
// cell's face as if tilted its own way
static float cell_distances_side(float x, float y, float cell_size, int seed)
{
	int ix = (int)floorf(x / cell_size);
	int iy = (int)floorf(y / cell_size);
	float nearest = 1e9f;
	float side = 0.5f;

	for (int j = -1; j <= 1; j++)
	{
		for (int i = -1; i <= 1; i++)
		{
			int cx = ix + i;
			int cy = iy + j;
			float point_x = ((float)cx + 0.1f + 0.8f * hash_unit(cx * 2 + seed, cy)) * cell_size;
			float point_y = ((float)cy + 0.1f + 0.8f * hash_unit(cx, cy * 2 + seed + 7)) * cell_size;
			float distance = sqrtf((x - point_x) * (x - point_x) + (y - point_y) * (y - point_y));

			if (distance < nearest)
			{
				nearest = distance;
				side = hash_unit(cx * 3 + seed + 11, cy * 5 - seed);
			}
		}
	}
	return side;
}

// A stroke into a mask of the canvas's size: a capsule from (ax, ay) radius
// ra to (bx, by) radius rb (picture units), its strength kept where it is
// the strongest there yet
static void stamp_stroke(float *mask, const canvas_t *canvas, float ax, float ay, float ra, float bx, float by, float rb, float strength)
{
	float s = canvas->scale;
	float reach = fmaxf(ra, rb) + 2.0f / s;
	int left = (int)floorf((fminf(ax, bx) - reach) * s);
	int right = (int)ceilf((fmaxf(ax, bx) + reach) * s);
	int top = (int)floorf((fminf(ay, by) - reach) * s);
	int bottom = (int)ceilf((fmaxf(ay, by) + reach) * s);
	float dx = bx - ax;
	float dy = by - ay;
	float length_squared = fmaxf(dx * dx + dy * dy, 1e-12f);

	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right >= canvas->width ? canvas->width - 1 : right;
	bottom = bottom >= canvas->height ? canvas->height - 1 : bottom;
	for (int y = top; y <= bottom; y++)
	{
		for (int x = left; x <= right; x++)
		{
			float px = ((float)x + 0.5f) / s - ax;
			float py = ((float)y + 0.5f) / s - ay;
			float along = clampf((px * dx + py * dy) / length_squared, 0.0f, 1.0f);
			float ox = px - dx * along;
			float oy = py - dy * along;
			float radius = fmaxf(mixf(ra, rb, along), 0.7f / s);
			float value = (1.0f - smooth_step(radius * 0.5f, radius * 1.3f, sqrtf(ox * ox + oy * oy))) * strength;
			float *cell = &mask[(size_t)y * (size_t)canvas->width + (size_t)x];

			*cell = fmaxf(*cell, value);
		}
	}
}

// How far out from its midrib a cabbage leaf's blade reaches at t of the
// way up it, on side 0 (left) or 1: nearly round, its rim wavy
static float cabbage_blade_width(float t, float side, float half_width, float noise_x)
{
	float width;
	float wave = value_noise(noise_x + t * 9.0f, side * 37.0f) - 0.5f;
	float ripple = value_noise(noise_x + t * 34.0f, side * 37.0f + 11.0f) - 0.5f;

	if (t < 0.0f || t > 1.0f)
	{
		return 0.0f;
	}
	// (out of the stalk quickly, widest a little over the middle, round
	// over the top and round down to the stalk, a little fuller than a circle)
	if (t < 0.52f)
	{
		float under = (0.52f - t) / 0.52f;

		width = half_width * powf(fmaxf(1.0f - under * under, 0.0f), 0.42f);
	}
	else
	{
		float over = (t - 0.52f) / 0.48f;

		width = half_width * sqrtf(fmaxf(1.0f - over * over, 0.0f));
	}
	return width * (1.0f + 0.07f * wave + 0.025f * ripple);
}

// Where a cabbage leaf's blade is, for its veins' strokes to stay in it
typedef struct
{
	float blade_foot_y;            // the blade's foot, down the picture
	float length;                  // the blade's length
	float lean;                    // its midrib's lean towards its tip
	float half_width;              // its widest, either side
	float noise_x;                 // its rim's waves
	float noise_y;                 // (and the side veins' wander, with noise_x)
	float spacing;                 // its side veins: how far apart up the midrib
	float steep_low;               // how steeply the lowest leave it
	float steep_high;              // how steeply the highest
	float bow;                     // how much they bow towards the tip
} cabbage_shape_t;

static bool inside_cabbage_blade(const cabbage_shape_t *shape, float x, float y, float keep_in)
{
	float t = (shape->blade_foot_y - y) / shape->length;
	float middle = 0.5f + shape->lean * t * t;
	float a = fabsf(x - middle);

	return a < cabbage_blade_width(t, x < middle ? 0.0f : 1.0f, shape->half_width, shape->noise_x) * keep_in;
}

// A cabbage leaf's vein into the mask, branching like a tree: on its way
// for way (turning a little each step towards aim), thinning as it goes,
// then forking in two (a Y: both going on a little off its way to either
// side, the one a little thicker), each forking again (depth: how many
// times more); the last ones going on to the rim. Running into another
// vein (once far enough from where the side vein left the midrib: from)
// it joins it and ends there. Its headings as on the leaf's right side
// (0: out to the rim, minus: up), mirrored by sign
static void stamp_vein_tree(float *mask, const canvas_t *canvas, random_t *random, const cabbage_shape_t *shape, float x, float y,
	float heading, float radius, float aim, float sign, float way, float from, int depth)
{
	float gone = 0.0f;
	float step = 0.005f;
	// (snaking: a slow wave in its heading, each its own)
	float wave_phase = random_range(random, 0.0f, PI_F * 2.0f);
	float wave_rate = random_range(random, 28.0f, 48.0f);
	float wave_size = random_range(random, 0.2f, 0.35f);

	while (gone < way)
	{
		float next_x;
		float next_y;
		float next_radius = fmaxf(radius * (depth >= 2 ? 0.993f : 0.986f), 0.0011f);

		heading += (aim - heading) * 0.03f + random_range(random, -0.03f, 0.03f)
			+ wave_size * wave_rate * step * cosf(wave_phase + (from + gone) * wave_rate);
		// (never back over towards the midrib, nor down much)
		heading = clampf(heading, -PI_F * 0.5f + 0.04f, 0.5f);
		next_x = x + sign * cosf(heading) * step;
		next_y = y + sinf(heading) * step;
		if (!inside_cabbage_blade(shape, next_x, next_y, 0.97f))
		{
			return;
		}
		if (from + gone > 0.08f)
		{
			float ahead = radius * 1.4f + 0.004f;
			int look_x = (int)((next_x + sign * cosf(heading) * ahead) * canvas->scale);
			int look_y = (int)((next_y + sinf(heading) * ahead) * canvas->scale);

			if (look_x >= 0 && look_y >= 0 && look_x < canvas->width && look_y < canvas->height
				&& mask[(size_t)look_y * (size_t)canvas->width + (size_t)look_x] > 0.5f)
			{
				stamp_stroke(mask, canvas, x, y, radius, next_x + sign * cosf(heading) * ahead, next_y + sinf(heading) * ahead, next_radius, 1.0f);
				return;
			}
		}
		stamp_stroke(mask, canvas, x, y, radius, next_x, next_y, next_radius, 1.0f);
		x = next_x;
		y = next_y;
		radius = next_radius;
		gone += step;
	}
	if (depth <= 0)
	{
		return;
	}
	{
		float flip = random_float(random) < 0.5f ? -1.0f : 1.0f;
		float next_way = random_range(random, 0.05f, 0.1f);

		stamp_vein_tree(mask, canvas, random, shape, x, y, heading + flip * random_range(random, 0.12f, 0.28f), radius * 0.84f, aim + flip * 0.12f, sign,
			depth == 1 ? 1.0f : next_way, from + gone, depth - 1);
		stamp_vein_tree(mask, canvas, random, shape, x, y, heading - flip * random_range(random, 0.18f, 0.35f), radius * 0.74f, aim - flip * 0.18f, sign,
			depth == 1 ? 1.0f : next_way * random_range(random, 0.8f, 1.2f), from + gone, depth - 1);
	}
}

// A cabbage's leaf, laid flat, upright: its stalk (the petiole: thick,
// pale, a little winged where it meets the blade) from the picture's foot,
// the blade above it nearly round, widest a little over its middle, its rim
// a little wavy. A broad whitish midrib up it, narrowing to the tip; side
// veins leaving it at about half a right angle, bowing towards the tip as
// they near the rim, forking out there, the lowest fanning out of the
// blade's foot; between them a net of fine veins, the surface blistered
// between those (each little cell a little paler at its middle); the green
// blue and waxy, a little uneven.
// heart: one of the head's leaves instead: pale yellow green, its veins
// whiter and broader, smoother (less blistered, less waxy).
// Its own colors, no light baked in
static void draw_cabbage_leaf(canvas_t *canvas, random_t *random, bool heart)
{
	const float outer_deep[3] = { 0.19f, 0.40f, 0.27f };
	const float outer_light[3] = { 0.31f, 0.56f, 0.37f };
	const float outer_bloom[3] = { 0.42f, 0.58f, 0.52f };
	const float outer_vein[3] = { 0.66f, 0.80f, 0.60f };
	const float heart_deep[3] = { 0.50f, 0.66f, 0.32f };
	const float heart_light[3] = { 0.66f, 0.79f, 0.44f };
	const float heart_bloom[3] = { 0.70f, 0.80f, 0.56f };
	const float heart_vein[3] = { 0.86f, 0.91f, 0.72f };
	const float *deep = heart ? heart_deep : outer_deep;
	const float *light = heart ? heart_light : outer_light;
	const float *bloom = heart ? heart_bloom : outer_bloom;
	const float *vein_color = heart ? heart_vein : outer_vein;
	// (the green it darkens to out at its rim)
	const float outer_rim[3] = { 0.13f, 0.30f, 0.20f };
	const float heart_rim[3] = { 0.36f, 0.56f, 0.20f };
	const float *rim_green = heart ? heart_rim : outer_rim;
	float s = canvas->scale;
	float petiole_length = heart ? 0.08f : 0.2f;
	float blade_foot_y = canvas->tall - petiole_length;
	float length = blade_foot_y - 0.025f;
	float half_width = 0.47f;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	float lean = random_range(random, -0.03f, 0.03f);
	// (the side veins: how far apart up the midrib, how steeply they leave
	// it, how much they bow towards the tip)
	float spacing = length / random_range(random, 6.5f, 7.5f);
	float steep_low = random_range(random, 0.25f, 0.4f);
	float steep_high = random_range(random, 1.0f, 1.25f);
	float bow = random_range(random, 1.0f, 1.4f);
	int cell_seed = (int)(random_float(random) * 1000.0f);
	float blister = heart ? 0.7f : 1.0f;
	float *mask = calloc((size_t)canvas->width * (size_t)canvas->height, sizeof(float));

	cabbage_shape_t shape = { .blade_foot_y = blade_foot_y, .length = length, .lean = lean, .half_width = half_width, .noise_x = noise_x,
		.noise_y = noise_y, .spacing = spacing, .steep_low = steep_low, .steep_high = steep_high, .bow = bow };

	if (mask == NULL)
	{
		return;
	}
	// The side veins, drawn into the mask first: out of the midrib up it,
	// the low ones close together; each leaving it nearly along it, then
	// bowing out to its own way (the lowest out sideways, a little down; the
	// higher ones steeper, the top ones nearly up the leaf: fanning out as
	// from the blade's foot), thick and thinning, branching like a tree to
	// the rim
	for (int side = 0; side < 2; side++)
	{
		float sign = side == 0 ? -1.0f : 1.0f;
		int count = 9 + (int)(random_float(random) * 3.0f);

		for (int number = 0; number < count; number++)
		{
			float share = ((float)number + 0.25f + 0.5f * (float)side + random_range(random, -0.15f, 0.15f)) / (float)count;
			float u = length * 0.86f * powf(clampf(share, 0.0f, 1.0f), 1.2f);
			float t = u / length;
			float midrib_here = half_width * (heart ? 0.2f : 0.15f) * fmaxf(1.0f - t / 0.92f, 0.0f) + 0.003f;
			float x = 0.5f + lean * t * t + sign * midrib_here * 0.8f;
			float y = blade_foot_y - u;
			// (its way: from a little down for the lowest to nearly up for
			// the top ones)
			float aim = 0.2f - (PI_F * 0.5f - 0.15f + 0.2f) * powf(t / 0.86f, 0.75f) + random_range(random, -0.08f, 0.08f);
			float heading = mixf(aim, -PI_F * 0.5f + 0.05f, 0.85f);
			float radius = (heart ? 0.014f : 0.011f) * (1.0f - 0.45f * t) * random_range(random, 0.85f, 1.15f);
			float width_here = cabbage_blade_width(fmaxf(t, 0.05f), (float)side, half_width, noise_x);
			int depth = width_here > 0.3f ? 3 : 2;

			stamp_vein_tree(mask, canvas, random, &shape, x, y, heading, radius, aim, sign, width_here * random_range(random, 0.45f, 0.65f), 0.0f, depth);
		}
	}
	for (int y = 0; y < canvas->height; y++)
	{
		float u = blade_foot_y - ((float)y + 0.5f) / s;
		float t = u / length;
		float middle = 0.5f + lean * t * t;
		float midrib;

		if (t > 1.0f || u < -petiole_length)
		{
			continue;
		}
		midrib = half_width * (heart ? 0.2f : 0.15f) * fmaxf(1.0f - t / 0.92f, 0.0f) + 0.003f;
		if (t < 0.0f)
		{
			midrib = (half_width * (heart ? 0.2f : 0.15f) + 0.003f) * (1.0f - 0.25f * -u / petiole_length);
		}
		for (int x = 0; x < canvas->width; x++)
		{
			float v = ((float)x + 0.5f) / s - middle;
			float a = fabsf(v);
			float side = v < 0.0f ? 0.0f : 1.0f;
			float rim = cabbage_blade_width(t, side, half_width, noise_x);
			float coverage;
			float color[3];
			float *pixel;

			// (the blade's foot running down the stalk a little way as a
			// ruffled wing)
			if (u < 0.0f && u > -petiole_length * 0.6f)
			{
				float wing = (1.0f - (-u) / (petiole_length * 0.6f));

				rim = fmaxf(rim, midrib + 0.035f * wing * (0.4f + value_noise(noise_x + u * 45.0f, side * 13.0f) * 1.2f));
			}
			rim = fmaxf(rim, midrib);
			coverage = clampf((rim - a) * s + 0.5f, 0.0f, 1.0f);
			if (coverage <= 0.0f)
			{
				continue;
			}
			{
				float px = ((float)x + 0.5f) / s;
				float py = ((float)y + 0.5f) / s;
				float share = a / fmaxf(rim, 1e-4f);
				float blotch = fractal_noise(noise_x + px * 6.0f, noise_y + py * 6.0f, 3);
				float waxy = fractal_noise(noise_y + px * 3.0f, noise_x + py * 3.0f, 3);
				// (a little wander in the veins, so they are not ruled)
				float wander = (value_noise(noise_x + px * 14.0f, noise_y + py * 14.0f) - 0.5f) * 0.025f;
				float veins;
				float fine;
				float bulge;
				float on_midrib;
				float inside_out;
				float nearest;
				float second;

				veins = mask[(size_t)y * (size_t)canvas->width + (size_t)x] * (1.0f - smooth_step(0.95f, 1.0f, share));
				// The net of fine veins and the blisters between them
				cell_distances(px + wander * 1.6f, py + (value_noise(noise_y + px * 30.0f, noise_x + py * 30.0f) - 0.5f) * 0.012f, heart ? 0.028f : 0.022f, cell_seed, &nearest, &second);
				fine = 1.0f - smooth_step(0.0018f, 0.005f, second - nearest);
				bulge = smooth_step(0.0f, heart ? 0.017f : 0.014f, second - nearest);
				// (the blade growing out of the middle of its thickness: no edge to
				// it, its white fading into the blade's green)
				{
					float up = fmaxf(t - 0.25f, 0.0f) / 0.75f;

					// (not a smooth fade: in steps, each its own ragged edge, in
					// patches, the pale reaching out further in some, the dark
					// in others)
					float out = sqrtf(share * share + up * up);
					const float step_at[4] = { 0.3f, 0.48f, 0.66f, 0.84f };

					inside_out = 0.0f;
					for (int level = 0; level < 4; level++)
					{
						float ragged = fractal_noise(noise_y + px * 11.0f + (float)level * 23.0f, noise_x - py * 11.0f + (float)level * 41.0f, 4) - 0.5f;

						inside_out += 0.25f * smooth_step(step_at[level] - 0.025f, step_at[level] + 0.025f, out + ragged * 0.4f);
					}
				}
				on_midrib = t > 0.0f ? 1.0f - smooth_step(midrib * 0.55f, midrib * 1.15f, a) : 1.0f - smooth_step(midrib * 0.8f, midrib * 1.05f, a);
				for (int k = 0; k < 3; k++)
				{
					color[k] = mixf(deep[k], light[k], 0.3f + 0.5f * blotch);
					// (waxy bloom in patches; paler out at the rim)
					color[k] = mixf(color[k], bloom[k], smooth_step(0.45f, 0.75f, waxy) * (heart ? 0.25f : 0.4f));
					// (paler inside, round the midrib low down, darker out to
					// the rim)
					color[k] = mixf(mixf(color[k], light[k] * 1.25f, 0.7f), mixf(color[k], rim_green[k], 0.8f), inside_out);
					// (the blisters: paler on their tops, darker in the creases)
					color[k] *= 1.0f + blister * (0.14f * bulge - 0.06f);
					color[k] = mixf(color[k], vein_color[k], fine * (heart ? 0.3f : 0.3f) * (1.0f - on_midrib));
					color[k] = mixf(color[k], vein_color[k], veins * 0.85f);
				}
				// (the midrib and the stalk: whitest in the middle, greener
				// to their sides, streaked along)
				{
					float to_side = a / fmaxf(midrib, 1e-4f);
					// (stripes along it: its fibres, closing in with it as it
					// narrows, paler and greener, each its own width)
					float fibre = v / fmaxf(midrib, 1e-4f) * 7.0f + (value_noise(noise_x + py * 3.0f, noise_y) - 0.5f) * 0.8f;
					float fibre_line = 0.5f + 0.5f * cosf(fibre * PI_F * 2.0f);
					float fibre_pick = hash_unit((int)floorf(fibre + 0.5f) + cell_seed, 77);
					float streak = 1.0f - fibre_line * (0.35f + 0.5f * fibre_pick) + (value_noise(noise_x + px * 160.0f, noise_y + py * 4.0f) - 0.5f) * 0.3f;

					for (int k = 0; k < 3; k++)
					{
						float stalk_color = mixf(vein_color[k] * 1.05f, vein_color[k], smooth_step(0.3f, 1.0f, to_side));

						stalk_color = mixf(stalk_color * 0.99f, mixf(stalk_color, light[k], 0.3f), 1.0f - streak);
						color[k] = mixf(color[k], fminf(stalk_color, 1.0f), on_midrib);
					}
				}
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
	free(mask);
}

#define COTTON_OUTLINE_MAX 512

// A stump's end seen from above (rotten: gone soft): its middle the
// picture's, the stump's rim at 0.86 of its half, the bark out from there.
// Its pith off the middle a little (a tree grows more on one side), the
// rings round it of uneven widths year by year (narrower outwards, now and
// then a dry year's very narrow), each one's early wood pale going over to
// its late wood darker and ending sharp; rays across them; the heart darker
// than the sap wood; checks in from the rim where it dried, wedges widening
// out, a little star of them at the pith, hairline ones round the rim; a
// chainsaw's arcs over it, a step where its two cuts met (a strip of torn
// fibres); weathered grey in patches, dirtier towards the bark; round it a
// pale cambium line, the inner bark, the outer bark in plates. Rotten: the
// rings faded, a brown rot crumbling into cubes eating out from the pith,
// round it a band gone soft (paler, redder, its rings still faint, fine
// checks), a black zone line round that, bleached patches, insect holes
#define STUMP_END_MAX_RINGS 64
#define STUMP_END_MAX_CHECKS 32

static void draw_stump_end(canvas_t *canvas, random_t *random, bool rotten)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	const float rim = 0.86f;
	float pith_turn = random_range(random, -PI_F, PI_F);
	float pith_off = random_range(random, 0.05f, 0.14f) * rim;
	float pith_x = cosf(pith_turn) * pith_off;
	float pith_y = sinf(pith_turn) * pith_off;
	int ring_count = 34 + (int)(random_float(random) * 22.0f);
	float bounds[STUMP_END_MAX_RINGS + 1];
	float lateness[STUMP_END_MAX_RINGS];
	int check_count = 0;
	float check_angle[STUMP_END_MAX_CHECKS];
	float check_from[STUMP_END_MAX_CHECKS];
	float check_to[STUMP_END_MAX_CHECKS];
	float check_width[STUMP_END_MAX_CHECKS];
	float heart_reach = random_range(random, 0.5f, 0.68f);
	float rot_reach = random_range(random, 0.4f, 0.62f);
	// (the saw: its two cuts' arcs round points well off the stump, the
	// step between them across it)
	float saw_turn = random_range(random, -PI_F, PI_F);
	float saw_x[2] = { cosf(saw_turn) * 2.4f, cosf(saw_turn + random_range(random, 2.4f, 3.9f)) * 2.6f };
	float saw_y[2] = { sinf(saw_turn) * 2.4f, sinf(saw_turn + random_range(random, 2.4f, 3.9f)) * 2.6f };
	float step_turn = random_range(random, -PI_F, PI_F);
	float step_at = random_range(random, -0.35f, 0.35f);
	const float early[3] = { 0.72f, 0.58f, 0.41f };
	const float heart[3] = { 0.55f, 0.37f, 0.23f };
	const float grey[3] = { 0.56f, 0.53f, 0.48f };
	const float dark[3] = { 0.07f, 0.045f, 0.03f };
	const float cambium[3] = { 0.55f, 0.45f, 0.34f };
	const float inner_bark[3] = { 0.34f, 0.25f, 0.18f };
	const float bark[3] = { 0.26f, 0.20f, 0.15f };
	const float rot[3] = { 0.36f, 0.22f, 0.12f };
	const float rot_band[3] = { 0.50f, 0.36f, 0.25f };
	const float bleached[3] = { 0.76f, 0.71f, 0.60f };
	float total = 0.0f;

	// The rings' widths, the pith out
	for (int i = 0; i < ring_count; i++)
	{
		float width = (1.7f - 1.1f * (float)i / (float)ring_count) * random_range(random, 0.6f, 1.45f);

		width *= random_float(random) < 0.08f ? 0.35f : 1.0f;
		bounds[i] = total;
		total += width;
		lateness[i] = random_range(random, 0.75f, 1.25f);
	}
	bounds[ring_count] = total;
	for (int i = 0; i <= ring_count; i++)
	{
		bounds[i] /= total;
	}
	// The checks: in from the rim; a star at the pith; hairlines round the rim
	for (int n = 0, count = rotten ? 7 + (int)(random_float(random) * 4.0f) : 3 + (int)(random_float(random) * 3.0f); n < count; n++)
	{
		check_angle[check_count] = random_range(random, -PI_F, PI_F);
		check_from[check_count] = random_range(random, rotten ? 0.15f : 0.3f, 0.75f);
		check_to[check_count] = 1.05f;
		check_width[check_count++] = random_range(random, 0.004f, rotten ? 0.016f : 0.010f);
	}
	for (int n = 0, count = 3 + (int)(random_float(random) * 3.0f); n < count; n++)
	{
		check_angle[check_count] = random_range(random, -PI_F, PI_F);
		check_from[check_count] = -0.2f;
		check_to[check_count] = random_range(random, 0.1f, 0.28f);
		check_width[check_count++] = random_range(random, 0.002f, 0.004f);
	}
	for (int n = 0, count = 10 + (int)(random_float(random) * 8.0f); n < count && check_count < STUMP_END_MAX_CHECKS; n++)
	{
		check_angle[check_count] = random_range(random, -PI_F, PI_F);
		check_from[check_count] = random_range(random, 0.8f, 0.92f);
		check_to[check_count] = 1.05f;
		check_width[check_count++] = random_range(random, 0.0012f, 0.0025f);
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			// (in half widths from the middle)
			float hx = (((float)x + 0.5f) / s - 0.5f) * 2.0f;
			float hy = (((float)y + 0.5f) / s - 0.5f) * 2.0f;
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float qx = hx - pith_x;
			float qy = hy - pith_y;
			float from_pith = sqrtf(qx * qx + qy * qy);
			float angle = atan2f(qy, qx);
			float way_x = cosf(angle);
			float way_y = sinf(angle);
			// (how far the rim is from the pith this way: t 1 there)
			float along = pith_x * way_x + pith_y * way_y;
			float reach = -along + sqrtf(along * along - pith_off * pith_off + rim * rim);
			float t = from_pith / reach;
			float wobble = (value_noise(noise_x + way_x * 1.6f, noise_y + way_y * 1.6f) - 0.5f) * 0.09f
				+ (fractal_noise(noise_y + way_x * 7.0f, noise_x + way_y * 7.0f, 2) - 0.5f) * 0.025f;
			float ring_t = fmaxf(t + t * wobble, 0.0f);
			int ring = 0;
			float fraction;
			float late;
			float grain = value_noise(noise_x + px * 260.0f, noise_y + py * 260.0f);
			float pores = fractal_noise(noise_y + px * 90.0f, noise_x + py * 90.0f, 2);
			float ray = smooth_step(0.8f, 0.92f, value_noise(noise_x + way_x * 150.0f, noise_y + way_y * 150.0f))
				* smooth_step(0.4f, 0.6f, value_noise(noise_y + ring_t * 16.0f, noise_x + way_x * 30.0f + way_y * 17.0f));
			float sap_share = smooth_step(heart_reach - 0.04f, heart_reach + 0.04f,
				ring_t + (value_noise(noise_x - way_x * 3.0f, noise_y - way_y * 3.0f) - 0.5f) * 0.12f);
			float weather = fractal_noise(noise_x + px * 5.0f, noise_y + py * 5.0f, 4);
			float bark_start = 1.0f + (fractal_noise(noise_y + way_x * 9.0f, noise_x + way_y * 9.0f, 3) - 0.5f) * 0.035f;
			float outer_start = bark_start + 0.035f + (fractal_noise(noise_x + way_x * 22.0f, noise_y + way_y * 22.0f, 3) - 0.5f) * 0.04f;
			float crack = 0.0f;
			float crack_shadow = 0.0f;
			float color[3];

			while (ring + 1 < ring_count && bounds[ring + 1] <= ring_t)
			{
				ring++;
			}
			fraction = clampf((ring_t - bounds[ring]) / fmaxf(bounds[ring + 1] - bounds[ring], 1e-5f), 0.0f, 1.0f);
			// (early wood over to late gradually, late to the next year's early sharp)
			late = smooth_step(0.45f, 0.9f, fraction) * (1.0f - smooth_step(0.97f, 1.0f, fraction)) * lateness[ring];
			for (int n = 0; n < check_count; n++)
			{
				float off = angle - check_angle[n];
				float share;
				float half;
				float side;

				if (t < check_from[n] || t > check_to[n])
				{
					continue;
				}
				// (it wavers, stepping along the rays)
				off = atan2f(sinf(off), cosf(off));
				side = off * from_pith + (value_noise((float)n * 11.0f + t * 14.0f, noise_y) - 0.5f) * 0.03f
					+ (value_noise((float)n * 5.0f + t * 60.0f, noise_x) - 0.5f) * 0.006f;
				share = check_from[n] < 0.0f ? 1.0f - t / check_to[n] : smooth_step(check_from[n], 1.0f, t);
				half = check_width[n] * (0.15f + share) + 0.0008f;
				crack = fmaxf(crack, 1.0f - smooth_step(half * 0.45f, half, fabsf(side)));
				crack_shadow = fmaxf(crack_shadow, 1.0f - smooth_step(half, half * 2.6f + 0.004f, fabsf(side)));
			}
			for (int k = 0; k < 3; k++)
			{
				float wood = mixf(heart[k], early[k], sap_share);

				wood *= 1.0f - (rotten ? 0.16f : 0.3f) * late;
				wood *= 0.93f + 0.1f * grain;
				wood *= 0.95f + 0.08f * pores;
				wood *= 1.0f + 0.07f * ray;
				color[k] = wood;
			}
			// The saw's arcs, each cut its own, the step between them
			{
				float step = hx * cosf(step_turn) + hy * sinf(step_turn) - step_at
					+ (value_noise(noise_x + (hy * cosf(step_turn) - hx * sinf(step_turn)) * 8.0f, noise_y) - 0.5f) * 0.03f;
				int cut = step > 0.0f ? 1 : 0;
				float away = sqrtf((hx - saw_x[cut]) * (hx - saw_x[cut]) + (hy - saw_y[cut]) * (hy - saw_y[cut]));
				float arc = 0.5f + 0.5f * sinf(away * 2.0f * PI_F / 0.022f + (value_noise(noise_y + hx * 5.0f, noise_x + hy * 5.0f) - 0.5f) * 5.0f);
				float strength = (rotten ? 0.35f : 1.0f) * (0.4f + 0.6f * value_noise(noise_x + away * 30.0f, noise_y + (float)cut * 9.0f));
				float fibres = value_noise(noise_x + (hy * cosf(step_turn) - hx * sinf(step_turn)) * 220.0f, noise_y + step * 30.0f);
				float torn = (1.0f - smooth_step(0.002f, 0.004f + 0.012f * fibres, fabsf(step))) * (rotten ? 0.4f : 1.0f);

				for (int k = 0; k < 3; k++)
				{
					color[k] *= 1.0f - 0.09f * arc * strength;
					color[k] *= cut == 1 ? 0.95f : 1.0f;
					color[k] *= 1.0f - torn * (0.1f + 0.35f * fibres);
				}
			}
			// Weathered: grey in patches, more of it out to the rim; dirtier
			// towards the bark
			for (int k = 0; k < 3; k++)
			{
				float greyed = (rotten ? 0.32f : 0.22f) + 0.3f * smooth_step(0.4f, 0.75f, weather) + 0.15f * t;

				color[k] = mixf(color[k], grey[k] * (0.85f + 0.25f * grain), clampf(greyed, 0.0f, 0.85f));
				color[k] *= 1.0f - 0.18f * smooth_step(0.82f, 1.0f, t) * (0.5f + weather);
			}
			if (rotten)
			{
				// The rot: its heart crumbled into cubes, round it a band
				// gone soft, a little redder and paler, its rings still
				// faintly there, a black zone line where it meets the sound
				// wood
				float edge = rot_reach + (fractal_noise(noise_x + way_x * 3.0f, noise_y + way_y * 3.0f, 4) - 0.5f) * 0.4f;
				float outer_edge = edge + 0.16f + (fractal_noise(noise_y + way_x * 4.0f, noise_x + way_y * 4.0f, 4) - 0.5f) * 0.22f;
				float cubed = 1.0f - smooth_step(edge - 0.04f, edge + 0.03f, t);
				float softened = 1.0f - smooth_step(outer_edge - 0.05f, outer_edge + 0.02f, t);
				float nearest;
				float second;
				float zones = fractal_noise(noise_y + px * 3.5f, noise_x + py * 3.5f, 4) * 4.0f;
				float zone_line = (1.0f - smooth_step(0.0f, 0.03f, fminf(zones - floorf(zones), 1.0f - (zones - floorf(zones)))))
					* smooth_step(0.08f, 0.0f, fabsf(t - outer_edge - 0.05f) - 0.05f)
					+ (1.0f - smooth_step(0.0f, 0.006f, fabsf(t - outer_edge))) * 0.7f;
				float bleach = smooth_step(0.62f, 0.74f, fractal_noise(noise_x - px * 7.0f, noise_y + py * 7.0f, 4)) * (1.0f - softened);
				float hole = smooth_step(0.935f, 0.955f, value_noise(noise_y + px * 70.0f, noise_x + py * 70.0f)) * (0.3f + 0.7f * softened);
				// (cubes, their cracks of uneven width; within each one the
				// fibres still out along the rays, crumbs on them, its face
				// tilted a little: lit towards one side)
				float cube_size = 0.034f;
				float crack_width = 0.002f + 0.008f * value_noise(noise_y + px * 25.0f, noise_x + py * 25.0f);
				float crumbs = fractal_noise(noise_x + px * 140.0f, noise_y + py * 140.0f, 3);
				float fibres = value_noise(noise_x + way_x * 260.0f, noise_y + way_y * 260.0f + t * 4.0f);
				float pits = smooth_step(0.8f, 0.9f, value_noise(noise_y + px * 45.0f, noise_x + py * 45.0f));
				float near_x = px + (value_noise(noise_x + px * 30.0f, noise_y + py * 30.0f) - 0.5f) * 0.008f;
				float near_y = py + (value_noise(noise_y + px * 30.0f, noise_x + py * 30.0f) - 0.5f) * 0.008f;
				float tilt;
				float gap;
				// (the band: fine cross checks, the cubes to come)
				float fine_nearest;
				float fine_second;

				// (the band: softest next to the cubes, fading out patchily,
				// darker streaks out along the rays)
				float band_mottle = fractal_noise(noise_y - px * 9.0f, noise_x - py * 9.0f, 4);
				float band_streak = smooth_step(0.55f, 0.8f, value_noise(noise_x + way_x * 60.0f, noise_y + way_y * 60.0f));
				float band_amount = clampf(0.45f + 0.55f * smooth_step(outer_edge, edge, t) + (band_mottle - 0.5f) * 0.6f, 0.0f, 0.95f);

				cell_distances(near_x, near_y, cube_size, 41, &nearest, &second);
				cell_distances(near_x, near_y, cube_size * 0.55f, 77, &fine_nearest, &fine_second);
				// (some cracks only begun: cubes of uneven size)
				gap = (second - nearest) / (0.25f + 0.75f * smooth_step(0.3f, 0.6f, value_noise(noise_x + px * 38.0f, noise_y - py * 38.0f)));
				tilt = value_noise(noise_x + px * 28.0f, noise_y + py * 28.0f) - 0.5f
					+ (cell_distances_side(near_x, near_y, cube_size, 41) - 0.5f) * 0.6f;
				for (int k = 0; k < 3; k++)
				{
					float soft = rot[k] * (0.85f + 0.5f * tilt) * (0.7f + 0.6f * crumbs) * (0.9f + 0.2f * fibres)
						* (0.8f + 0.2f * smooth_step(0.0f, edge, t));
					float band = rot_band[k] * (1.0f - 0.18f * late) * (0.85f + 0.3f * fibres) * (0.9f + 0.2f * crumbs)
						* (0.85f + 0.3f * band_mottle) * (1.0f - 0.2f * band_streak);
					// (the deepest of it, round the pith: crumbled away, dark)
					float hollow = 1.0f - smooth_step(0.0f, 0.22f + 0.1f * crumbs, t);

					soft *= 1.0f + 0.2f * (1.0f - smooth_step(crack_width, crack_width * 3.0f, gap));
					soft *= 1.0f - 0.8f * (1.0f - smooth_step(crack_width * 0.4f, crack_width, gap));
					soft *= 1.0f - 0.5f * pits;
					band *= 1.0f - 0.35f * (1.0f - smooth_step(0.0f, 0.0025f, fine_second - fine_nearest))
						* smooth_step(outer_edge, edge, t);
					soft = mixf(soft, dark[k] * (1.5f + 2.0f * crumbs), hollow * 0.7f);
					color[k] = mixf(color[k], band, softened * band_amount);
					color[k] = mixf(color[k], soft, cubed);
					color[k] = mixf(color[k], dark[k], clampf(zone_line, 0.0f, 1.0f) * 0.8f);
					color[k] = mixf(color[k], bleached[k] * (0.9f + 0.15f * grain), bleach * 0.35f);
					color[k] = mixf(color[k], dark[k], hole * 0.9f);
				}
			}
			for (int k = 0; k < 3; k++)
			{
				color[k] *= 1.0f - 0.25f * crack_shadow;
				color[k] = mixf(color[k], dark[k], crack);
			}
			// The bark round it: a pale cambium line, the inner bark, the
			// outer bark in plates with dark furrows
			{
				// (its furrows running out across it, its plates flaking)
				float plates = fractal_noise(noise_x + way_x * 34.0f, noise_y + way_y * 34.0f, 3);
				float furrow = (1.0f - smooth_step(0.34f, 0.46f, plates)) * smooth_step(outer_start, outer_start + 0.03f, t);
				float flakes = value_noise(noise_y + px * 120.0f, noise_x + py * 120.0f);
				float cambium_line = smooth_step(bark_start - 0.003f, bark_start, t) * (1.0f - smooth_step(bark_start + 0.004f, bark_start + 0.008f, t));
				float inner = smooth_step(bark_start + 0.004f, bark_start + 0.008f, t);
				float outer = smooth_step(outer_start - 0.006f, outer_start + 0.004f, t);

				for (int k = 0; k < 3; k++)
				{
					float bark_color = bark[k] * (0.7f + 0.5f * plates) * (0.75f + 0.5f * flakes);

					bark_color *= 1.0f - 0.7f * furrow;
					color[k] = mixf(color[k], cambium[k] * (0.9f + 0.15f * grain), cambium_line * 0.7f);
					color[k] = mixf(color[k], inner_bark[k] * (0.85f + 0.3f * flakes), inner * (1.0f - outer));
					color[k] = mixf(color[k], bark_color, outer);
					// (a dark line where the wood meets the bark)
					color[k] *= 1.0f - 0.35f * (1.0f - smooth_step(0.0f, 0.006f, fabsf(t - bark_start)));
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = clampf(color[k], 0.0f, 1.0f);
			}
			pixel[3] = 1.0f;
		}
	}
}

// A stump's pictures, each filling its whole square (no alpha). Part 0, a
// sawn end: seen from above, its middle the picture's, its bark from 0.86
// to 0.94 of its half (the stump's rim there), rings round its middle
// (uneven, a little wavy, each one's late wood a darker line), the heart
// darker than the sap wood round it, cracks out from the middle, weathered
// grey, faint saw marks across. Part 1, a rotten end: the same gone soft, a
// dark crumbling rot eating out from its middle, more and wider cracks, moss
// and pale fungus in patches. Part 2, rotten wood seen from the side (a
// broken stump's splinters, its hollow): fibres up the picture, reddish
// brown, dark crevices between them, greyer where weathered
static void draw_stump_wood(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	int crack_count = part == 1 ? 7 + (int)(random_float(random) * 5.0f) : 3 + (int)(random_float(random) * 4.0f);
	float crack_angle[12];
	float crack_reach[12];
	float crack_width[12];
	float ring_count = random_range(random, 26.0f, 40.0f);
	float rot_reach = random_range(random, 0.35f, 0.6f);
	float saw_turn = random_range(random, 0.0f, PI_F);
	const float heart[3] = { 0.50f, 0.36f, 0.24f };
	const float sap[3] = { 0.66f, 0.54f, 0.38f };
	const float grey[3] = { 0.52f, 0.49f, 0.44f };
	const float bark[3] = { 0.24f, 0.18f, 0.13f };
	const float rot[3] = { 0.20f, 0.12f, 0.07f };
	const float moss[3] = { 0.30f, 0.42f, 0.14f };
	const float fungus[3] = { 0.80f, 0.76f, 0.62f };
	const float fibre[3] = { 0.40f, 0.25f, 0.15f };

	if (part < 2)
	{
		draw_stump_end(canvas, random, part == 1);
		return;
	}
	for (int n = 0; n < crack_count; n++)
	{
		crack_angle[n] = random_range(random, -PI_F, PI_F);
		crack_reach[n] = random_range(random, 0.35f, 0.95f);
		crack_width[n] = random_range(random, 0.006f, part == 1 ? 0.02f : 0.012f);
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float color[3];
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (part == 2)
			{
				float strand = fractal_noise(noise_x + px * 40.0f, noise_y + py * 2.5f, 4);
				float crevice = smooth_step(0.62f, 0.72f, 1.0f - fractal_noise(noise_y + px * 18.0f, noise_x + py * 1.5f, 3));
				float weather = smooth_step(0.55f, 0.75f, fractal_noise(noise_x - px * 4.0f, noise_y - py * 4.0f, 3));
				float green = smooth_step(0.66f, 0.78f, fractal_noise(noise_y + px * 6.0f, noise_x - py * 6.0f, 3));

				for (int k = 0; k < 3; k++)
				{
					color[k] = fibre[k] * (0.7f + 0.6f * strand);
					color[k] = mixf(color[k], grey[k] * 0.9f, weather * 0.6f);
					color[k] = mixf(color[k], moss[k], green * 0.5f);
					color[k] *= 1.0f - 0.65f * crevice;
				}
			}
			else
			{
				float dx = px - 0.5f;
				float dy = py - 0.5f;
				float angle = atan2f(dy, dx);
				float r = sqrtf(dx * dx + dy * dy) * 2.0f;
				// (the rings: uneven, wider towards the middle, wavy round)
				float wobble = (value_noise(noise_x + cosf(angle) * 2.0f, noise_y + sinf(angle) * 2.0f) - 0.5f) * 0.06f
					+ (value_noise(noise_x + angle * 3.0f, noise_y + r * 4.0f) - 0.5f) * 0.02f;
				float ring_place = powf(fmaxf(r + wobble, 0.0f) / 0.86f, 0.85f) * ring_count;
				float ring_fraction = ring_place - floorf(ring_place);
				float late = smooth_step(0.7f, 0.95f, ring_fraction) * (1.0f - smooth_step(0.95f, 1.0f, ring_fraction));
				float bark_edge = 0.86f + (value_noise(noise_y + angle * 9.0f, noise_x) - 0.5f) * 0.03f;
				float crack = 0.0f;
				float grain = value_noise(noise_x + px * 120.0f, noise_y + py * 120.0f);
				float saw = 0.5f + 0.5f * sinf((px * cosf(saw_turn) + py * sinf(saw_turn)) * 160.0f + (value_noise(px * 6.0f, py * 6.0f) - 0.5f) * 4.0f);

				for (int n = 0; n < crack_count; n++)
				{
					float off = angle - crack_angle[n];
					float along_r;
					float half;

					off = atan2f(sinf(off), cosf(off));
					along_r = r / 0.86f;
					if (along_r < 0.08f || along_r > crack_reach[n] + (part == 1 ? 0.3f : 0.0f))
					{
						continue;
					}
					// (a wedge: widest out towards the bark, wavering)
					half = crack_width[n] * (0.3f + along_r) / fmaxf(r, 0.02f);
					off += (value_noise(noise_x + r * 10.0f, (float)n * 13.0f) - 0.5f) * 0.12f / fmaxf(r, 0.1f) * 0.3f;
					crack = fmaxf(crack, 1.0f - smooth_step(half * 0.4f, half, fabsf(off)));
				}
				for (int k = 0; k < 3; k++)
				{
					float wood = mixf(heart[k], sap[k], smooth_step(0.45f, 0.7f, r / 0.86f));

					wood *= 0.92f + 0.1f * grain;
					wood *= 1.0f - 0.22f * late;
					wood *= 0.96f + 0.06f * saw * (part == 0 ? 1.0f : 0.3f);
					// (weathered: greyer, more so out towards the rim)
					color[k] = mixf(wood, grey[k] * (0.9f + 0.2f * grain), part == 1 ? 0.5f : 0.35f);
				}
				if (part == 1)
				{
					float edge = rot_reach + (fractal_noise(noise_x + cosf(angle) * 3.0f, noise_y + sinf(angle) * 3.0f, 4) - 0.5f) * 0.35f;
					float rotten = 1.0f - smooth_step(edge - 0.06f, edge + 0.04f, r);
					float crumbs = fractal_noise(noise_y + px * 30.0f, noise_x + py * 30.0f, 4);
					float green = smooth_step(0.6f, 0.72f, fractal_noise(noise_x + px * 5.0f, noise_y + py * 5.0f, 4));
					float pale = smooth_step(0.88f, 0.92f, value_noise(noise_y + px * 60.0f, noise_x + py * 60.0f)) * smooth_step(0.5f, 0.7f, fractal_noise(noise_x - px * 3.0f, noise_y + py * 3.0f, 3));

					for (int k = 0; k < 3; k++)
					{
						float soft = rot[k] * (0.6f + 0.9f * crumbs);

						color[k] = mixf(color[k], soft, rotten);
						// (the edge of the rot: a darker line, as the wood
						// fights it off)
						color[k] *= 1.0f - 0.35f * (1.0f - smooth_step(0.0f, 0.04f, fabsf(r - edge)));
						color[k] = mixf(color[k], moss[k] * (0.8f + 0.4f * crumbs), green * 0.75f);
						color[k] = mixf(color[k], fungus[k], pale * (1.0f - green) * 0.7f);
					}
				}
				for (int k = 0; k < 3; k++)
				{
					color[k] = mixf(color[k], rot[k] * 0.6f, crack * 0.9f);
					// (the bark round it: dark, ragged inside, a darker line
					// where the wood meets it)
					color[k] = mixf(color[k], bark[k] * (0.8f + 0.4f * grain), smooth_step(bark_edge - 0.005f, bark_edge + 0.01f, r));
					color[k] *= 1.0f - 0.3f * (1.0f - smooth_step(0.0f, 0.012f, fabsf(r - bark_edge)));
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = clampf(color[k], 0.0f, 1.0f);
			}
			pixel[3] = 1.0f;
		}
	}
}

// The pictures of a cotton boll, each filling its whole square (no alpha):
// part 0, lint: the open boll's white fluff, soft grey hollows between its
// tufts, fine fibres every way, a few wisps paler still; part 1, bur: the
// dry valves it opens out of, brown and papery, darker ribs along them (up
// the picture, as the valves are laid), paler at their edges (its sides)
// and darkest at their tips (its top); part 2, green: the closed boll's
// skin, wrapped round it (its top the boll's tip), green with tiny dark
// glands, a few darker seams down it, browning a little at its tip
static void draw_cotton_boll(canvas_t *canvas, random_t *random, int part)
{
	float s = canvas->scale;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	int seams = 3 + (int)(random_float(random) * 2.0f);

	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			float u = px;
			float v = py / canvas->tall;
			float color[3];
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];

			if (part == 0)
			{
				float tufts = fractal_noise(noise_x + px * 5.0f, noise_y + py * 5.0f, 4);
				float fibres = 0.0f;
				float wisp = smooth_step(0.75f, 0.9f, value_noise(noise_y + px * 18.0f, noise_x + py * 4.0f));

				// (fibres: thin streaks in a few directions, each layer its own)
				for (int layer = 0; layer < 3; layer++)
				{
					float turn = (float)layer * 1.1f + 0.3f;
					float along = px * cosf(turn) + py * sinf(turn);
					float across = -px * sinf(turn) + py * cosf(turn);

					fibres += (value_noise(noise_x + across * 120.0f + (float)layer * 31.0f, noise_y + along * 8.0f) - 0.5f) / 3.0f;
				}
				for (int k = 0; k < 3; k++)
				{
					float white = (k == 2 ? 0.95f : (k == 1 ? 0.94f : 0.93f));
					// (the hollows a cool grey, a touch warm in the deepest)
					float hollow = 1.0f - 0.14f * smooth_step(0.35f, 0.8f, 1.0f - tufts);

					color[k] = white * hollow * (1.0f + 0.12f * fibres);
					color[k] = mixf(color[k], 0.99f, wisp * 0.4f);
				}
			}
			else if (part == 1)
			{
				float rib = 0.5f + 0.5f * cosf((u + (value_noise(noise_x + v * 4.0f, noise_y) - 0.5f) * 0.08f) * PI_F * 2.0f * 6.0f);
				float paper = fractal_noise(noise_x + px * 12.0f, noise_y + py * 3.0f, 4);
				float edge = smooth_step(0.3f, 0.5f, fabsf(u - 0.5f));
				float tip = 1.0f - smooth_step(0.0f, 0.3f, v);
				const float brown[3] = { 0.40f, 0.28f, 0.17f };
				const float tan[3] = { 0.62f, 0.50f, 0.34f };
				const float dark[3] = { 0.22f, 0.15f, 0.09f };

				for (int k = 0; k < 3; k++)
				{
					color[k] = brown[k] * (0.85f + 0.3f * paper);
					color[k] *= 1.0f - 0.18f * smooth_step(0.6f, 1.0f, rib);
					color[k] = mixf(color[k], tan[k], edge * 0.6f);
					color[k] = mixf(color[k], dark[k], tip * 0.6f);
				}
			}
			else
			{
				float around = u;
				float seam_line = 0.0f;
				float gland = smooth_step(0.86f, 0.9f, value_noise(noise_x + px * 150.0f, noise_y + py * 150.0f));
				float mottle = fractal_noise(noise_x + px * 6.0f, noise_y + py * 6.0f, 3);
				float tip = 1.0f - smooth_step(0.0f, 0.18f, v);
				const float green[3] = { 0.36f, 0.52f, 0.22f };
				const float green_light[3] = { 0.50f, 0.64f, 0.30f };
				const float brown[3] = { 0.42f, 0.32f, 0.16f };

				for (int n = 0; n < seams; n++)
				{
					float at = ((float)n + 0.5f) / (float)seams;
					float off = fabsf(around - at) * (float)seams;

					seam_line = fmaxf(seam_line, 1.0f - smooth_step(0.02f, 0.07f, off));
				}
				for (int k = 0; k < 3; k++)
				{
					color[k] = mixf(green[k], green_light[k], 0.3f + 0.5f * mottle);
					// (paler round its belly, a seam a groove: darker)
					color[k] *= 1.0f - 0.22f * seam_line;
					color[k] *= 1.0f - 0.35f * gland;
					color[k] = mixf(color[k], brown[k], tip * 0.6f);
				}
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = fminf(color[k], 1.0f);
			}
			pixel[3] = 1.0f;
		}
	}
}

// A vein of a cotton leaf into the mask: from (x, y) heading its way
// (radians, the picture's: 0 right, minus up), as long as length, bending
// by bend a step, thinning from radius to a third; side veins off it every
// so often to either side (depth: how many times more they may branch so),
// out at about half a right angle, bowing on towards the margin
static void stamp_cotton_vein(float *mask, const canvas_t *canvas, random_t *random, float x, float y, float heading, float length,
	float radius, float bend, int depth)
{
	float step = 0.006f;
	float gone = 0.0f;
	float next_side = random_range(random, 0.05f, 0.08f);
	int flip = random_float(random) < 0.5f ? -1 : 1;

	while (gone < length)
	{
		float share = gone / length;
		float next_x = x + cosf(heading) * step;
		float next_y = y + sinf(heading) * step;
		float here = radius * (1.0f - 0.66f * share);

		stamp_stroke(mask, canvas, x, y, here, next_x, next_y, radius * (1.0f - 0.66f * fminf((gone + step) / length, 1.0f)), 1.0f);
		if (depth > 0 && gone > next_side && share < 0.92f)
		{
			float out = heading + (float)flip * random_range(random, 0.65f, 0.95f);
			float reach = depth == 2 ? (length - gone) * random_range(random, 0.4f, 0.6f) + 0.04f : length * random_range(random, 0.35f, 0.6f);

			stamp_cotton_vein(mask, canvas, random, x, y, out, reach, fmaxf(here * (depth == 2 ? 0.5f : 0.6f), 0.0012f),
				-(float)flip * (depth == 2 ? 0.014f : 0.02f), depth - 1);
			flip = depth == 2 ? -flip : (random_float(random) < 0.5f ? -1 : 1);
			next_side = gone + (depth == 2 ? random_range(random, 0.03f, 0.05f) : random_range(random, 0.025f, 0.045f));
		}
		heading += bend + random_range(random, -0.02f, 0.02f);
		x = next_x;
		y = next_y;
		gone += step;
	}
}

// A cotton leaf, laid flat, upright: a short reddish stalk from the
// picture's foot to where the veins part (a red spot there), the blade
// round it cut into three pointed lobes with straight edges (sometimes two
// more small ones low down at its sides), the base heart shaped round the
// stalk. Five main veins out of the spot (to the three tips and the two
// low corners), pale, with side veins off them; a faint net between; the
// green a little uneven, paler along the veins.
// old: an old leaf instead, going yellow and red in patches from its rim,
// browned in a few dry patches
static void draw_cotton_leaf(canvas_t *canvas, random_t *random, bool old)
{
	float s = canvas->scale;
	float hub_x = 0.5f;
	float hub_y = canvas->tall - 0.3f;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	int cell_seed = (int)(random_float(random) * 1000.0f);
	bool five = random_float(random) < 0.4f;
	float tip_length = random_range(random, 0.5f, 0.55f);
	float side_length = tip_length * random_range(random, 0.82f, 0.92f);
	float side_angle = random_range(random, 1.0f, 1.12f);
	float sinus = random_range(random, 0.42f, 0.55f);
	float corner[16][3];
	int corner_count = 0;
	float outline[COTTON_OUTLINE_MAX][2];
	int outline_count = 0;
	float *mask = calloc((size_t)canvas->width * (size_t)canvas->height, sizeof(float));
	const float green[3] = { 0.27f, 0.46f, 0.18f };
	const float green_light[3] = { 0.40f, 0.58f, 0.26f };
	const float vein_color[3] = { 0.62f, 0.74f, 0.45f };
	const float yellow[3] = { 0.72f, 0.64f, 0.18f };
	const float red[3] = { 0.62f, 0.26f, 0.12f };
	const float brown[3] = { 0.36f, 0.24f, 0.12f };

	if (mask == NULL)
	{
		return;
	}
	// The outline's corners (angle from straight up, clockwise; how far out
	// from the spot; how much the edge after it bulges), the right side,
	// then mirrored: the middle tip, the sinus, the side tip, (a small lobe,)
	// the low corner, round to the stalk
	{
		float right[8][3];
		int right_count = 0;

		right[right_count][0] = 0.0f; right[right_count][1] = tip_length; right[right_count++][2] = 0.01f;
		right[right_count][0] = side_angle * 0.5f; right[right_count][1] = tip_length * sinus; right[right_count++][2] = 0.01f;
		right[right_count][0] = side_angle; right[right_count][1] = side_length; right[right_count++][2] = 0.0f;
		// (in under the side tip: it pointed; then a small pointed lobe or
		// none, then the low lobe round to the notch over the stalk)
		right[right_count][0] = side_angle + 0.5f; right[right_count][1] = side_length * 0.58f; right[right_count++][2] = 0.01f;
		if (five)
		{
			right[right_count][0] = side_angle + 0.8f; right[right_count][1] = side_length * 0.62f; right[right_count++][2] = 0.03f;
		}
		right[right_count][0] = 2.3f; right[right_count][1] = side_length * 0.5f; right[right_count++][2] = 0.06f;
		right[right_count][0] = 2.9f; right[right_count][1] = 0.05f; right[right_count++][2] = 0.0f;
		// (each a little off, so the sides are not mirror images)
		for (int i = 0; i < right_count; i++)
		{
			corner[corner_count][0] = right[i][0] + (i > 0 ? random_range(random, -0.04f, 0.04f) : 0.0f);
			corner[corner_count][1] = right[i][1] * random_range(random, 0.95f, 1.05f);
			corner[corner_count++][2] = right[i][2];
		}
		for (int i = right_count - 1; i >= 1; i--)
		{
			corner[corner_count][0] = -right[i][0] + random_range(random, -0.04f, 0.04f);
			corner[corner_count][1] = right[i][1] * random_range(random, 0.95f, 1.05f);
			corner[corner_count++][2] = right[i - 1][2];
		}
	}
	// The outline: each edge from corner to corner, bulging out a little
	for (int i = 0; i < corner_count; i++)
	{
		int next = (i + 1) % corner_count;
		float ax = hub_x + sinf(corner[i][0]) * corner[i][1];
		float ay = hub_y - cosf(corner[i][0]) * corner[i][1];
		float bx = hub_x + sinf(corner[next][0]) * corner[next][1];
		float by = hub_y - cosf(corner[next][0]) * corner[next][1];
		float edge_x = bx - ax;
		float edge_y = by - ay;
		float edge_length = sqrtf(edge_x * edge_x + edge_y * edge_y);
		// (the outward normal: the outline goes clockwise round the spot)
		float normal_x = edge_length > 0.0f ? -edge_y / edge_length : 0.0f;
		float normal_y = edge_length > 0.0f ? edge_x / edge_length : 0.0f;
		int pieces = 36;

		if (i == corner_count - 1 && fabsf(corner[i][0]) > 2.7f && fabsf(corner[next][0]) < 0.1f)
		{
			pieces = 1;
		}
		for (int k = 0; k < pieces && outline_count < COTTON_OUTLINE_MAX; k++)
		{
			float t = (float)k / (float)pieces;
			float bulge = corner[i][2] * 4.0f * t * (1.0f - t);

			outline[outline_count][0] = ax + edge_x * t - normal_x * bulge;
			outline[outline_count++][1] = ay + edge_y * t - normal_y * bulge;
		}
	}
	// The margin ragged: wobbling in and out a little all along, nicked here
	// and there (bitten, torn), each point moved straight out from (or in
	// to) the spot
	{
		int nick_count = 2 + (int)(random_float(random) * 4.0f);
		float nick_at[6];
		float nick_width[6];
		float nick_depth[6];

		for (int n = 0; n < nick_count; n++)
		{
			nick_at[n] = random_range(random, 0.0f, (float)outline_count);
			nick_width[n] = random_range(random, 3.0f, 9.0f);
			nick_depth[n] = random_range(random, 0.006f, 0.022f);
		}
		for (int i = 0; i < outline_count; i++)
		{
			float out_x = outline[i][0] - hub_x;
			float out_y = outline[i][1] - hub_y;
			float out_length = sqrtf(out_x * out_x + out_y * out_y);
			float move = (value_noise(noise_x + (float)i * 0.45f, noise_y) - 0.5f) * 0.009f
				+ (value_noise(noise_y + (float)i * 1.7f, noise_x) - 0.5f) * 0.004f;

			for (int n = 0; n < nick_count; n++)
			{
				float off = fabsf((float)i - nick_at[n]) / nick_width[n];

				if (off < 1.0f)
				{
					move -= nick_depth[n] * (1.0f - off * off) * (0.7f + 0.6f * value_noise((float)i * 2.3f, (float)n * 7.0f));
				}
			}
			// (not at the stalk's notch: too little blade there)
			if (out_length > 0.08f)
			{
				outline[i][0] += out_x / out_length * move;
				outline[i][1] += out_y / out_length * move;
			}
		}
	}
	// The veins: five main ones to the tips and the low corners, side veins
	// off them; short ones into the small lobes
	{
		float radius = 0.0075f;

		for (int i = 0; i < corner_count; i++)
		{
			float angle = corner[i][0];
			float reach = corner[i][1];
			bool tip = fabsf(angle) < 0.05f || fabsf(fabsf(angle) - side_angle) < 0.1f;
			bool low = fabsf(fabsf(angle) - (five ? side_angle + 0.8f : 2.3f)) < 0.1f;

			if (!tip && !low)
			{
				continue;
			}
			stamp_cotton_vein(mask, canvas, random, hub_x, hub_y, angle - PI_F * 0.5f, reach * 0.95f, tip ? radius : radius * 0.7f,
				random_range(random, -0.002f, 0.002f), 2);
		}
	}
	for (int y = 0; y < canvas->height; y++)
	{
		for (int x = 0; x < canvas->width; x++)
		{
			float px = ((float)x + 0.5f) / s;
			float py = ((float)y + 0.5f) / s;
			bool inside = false;
			float nearest_edge = 1e9f;
			float coverage;
			float color[3];
			float *pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			float stalk_coverage;

			for (int i = 0, j = outline_count - 1; i < outline_count; j = i++)
			{
				float ax = outline[j][0];
				float ay = outline[j][1];
				float bx = outline[i][0];
				float by = outline[i][1];
				float dx = bx - ax;
				float dy = by - ay;
				float along = clampf(((px - ax) * dx + (py - ay) * dy) / fmaxf(dx * dx + dy * dy, 1e-12f), 0.0f, 1.0f);
				float ox = px - ax - dx * along;
				float oy = py - ay - dy * along;

				nearest_edge = fminf(nearest_edge, ox * ox + oy * oy);
				if ((ay > py) != (by > py) && px < ax + (py - ay) * dx / dy)
				{
					inside = !inside;
				}
			}
			nearest_edge = sqrtf(nearest_edge);
			coverage = clampf((inside ? nearest_edge : -nearest_edge) * s + 0.5f, 0.0f, 1.0f);
			// The stalk: from the foot up to the spot, a little thicker where
			// it meets the blade (its joint)
			float stalk_along = (py - hub_y) / (canvas->tall - hub_y);
			float stalk_half = 0.011f + 0.004f * stalk_along + 0.007f * (1.0f - smooth_step(0.0f, 0.12f, stalk_along));

			stalk_coverage = py > hub_y - 0.01f ? clampf((stalk_half - fabsf(px - hub_x)) * s + 0.5f, 0.0f, 1.0f) : 0.0f;
			if (coverage <= 0.0f && stalk_coverage <= 0.0f)
			{
				continue;
			}
			{
				float blotch = fractal_noise(noise_x + px * 6.0f, noise_y + py * 6.0f, 3);
				float veins = mask[(size_t)y * (size_t)canvas->width + (size_t)x];
				float nearest;
				float second;
				float fine;
				float from_hub = sqrtf((px - hub_x) * (px - hub_x) + (py - hub_y) * (py - hub_y));
				float spot = 1.0f - smooth_step(0.012f, 0.022f, from_hub);

				// (the net of fine veins: little cells, puckered, paler on
				// their tops, darker in the creases; a finer net in them)
				float warp = (value_noise(noise_y + px * 25.0f, noise_x + py * 25.0f) - 0.5f) * 0.01f;
				float little_nearest;
				float little_second;
				float finer;
				float speck = smooth_step(0.88f, 0.93f, value_noise(noise_x * 3.0f + px * 90.0f, noise_y * 3.0f + py * 90.0f));
				float near_hub = 1.0f - smooth_step(0.05f, 0.35f, from_hub);
				float rim = 1.0f - smooth_step(0.002f, 0.006f, nearest_edge);

				cell_distances(px + warp, py - warp, 0.024f, cell_seed, &nearest, &second);
				fine = 1.0f - smooth_step(0.0012f, 0.0035f, second - nearest);
				cell_distances(px - warp, py + warp, 0.009f, cell_seed + 13, &little_nearest, &little_second);
				finer = 1.0f - smooth_step(0.0006f, 0.0018f, little_second - little_nearest);
				for (int k = 0; k < 3; k++)
				{
					color[k] = mixf(green[k], green_light[k], 0.2f + 0.55f * blotch);
					color[k] = mixf(color[k], green_light[k] * 1.08f, near_hub * 0.35f);
					color[k] *= 0.93f + 0.12f * smooth_step(0.0f, 0.01f, second - nearest);
					color[k] = mixf(color[k], vein_color[k] * 0.92f, finer * 0.1f);
					color[k] = mixf(color[k], vein_color[k] * 0.95f, fine * 0.28f);
					// (the veins sunk a little: a darker edge along them)
					color[k] *= 1.0f - 0.12f * smooth_step(0.05f, 0.35f, veins) * (1.0f - smooth_step(0.35f, 0.7f, veins));
					color[k] = mixf(color[k], vein_color[k], smooth_step(0.3f, 0.9f, veins) * 0.85f);
					// (a few small yellowish specks; the rim a hair paler)
					color[k] = mixf(color[k], yellow[k] * 0.9f, speck * 0.35f);
					color[k] = mixf(color[k], green_light[k] * 1.1f, rim * 0.5f);
				}
				// (a green one: yellowish patches here and there, soft, some
				// in from the rim, a few smaller ones between the veins)
				if (!old)
				{
					float big = fractal_noise(noise_y - px * 3.5f, noise_x + py * 3.5f, 4);
					float small = fractal_noise(noise_x - px * 11.0f, noise_y - py * 11.0f, 3);
					float rim_patch = (1.0f - smooth_step(0.0f, 0.12f, nearest_edge)) * smooth_step(0.5f, 0.65f, big);
					float yellowing = fmaxf(smooth_step(0.52f, 0.66f, big), fmaxf(rim_patch, smooth_step(0.64f, 0.72f, small) * 0.8f));
					const float pale[3] = { 0.66f, 0.64f, 0.22f };

					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], pale[k] * (0.9f + 0.2f * blotch), yellowing * (0.8f - 0.3f * smooth_step(0.3f, 0.9f, veins)));
					}
				}
				// (an old leaf: yellow, then red in patches in from the rim,
				// browned at the very edge)
				if (old)
				{
					float patch = fractal_noise(noise_y + px * 4.0f, noise_x + py * 4.0f, 4);
					float in_from_rim = nearest_edge / 0.25f + (patch - 0.5f) * 0.9f;
					float turned = 1.0f - smooth_step(0.2f, 0.9f, in_from_rim);
					float reddened = (1.0f - smooth_step(0.05f, 0.45f, in_from_rim)) * smooth_step(0.45f, 0.6f, patch);
					// (dry patches: brown, ragged edged, in from the rim)
					float dry = (1.0f - smooth_step(0.0f, 0.15f, in_from_rim)) * smooth_step(0.6f, 0.72f, fractal_noise(noise_x + px * 9.0f, noise_y - py * 9.0f, 4)) * smooth_step(0.15f, 0.25f, from_hub);

					for (int k = 0; k < 3; k++)
					{
						color[k] = mixf(color[k], yellow[k] * (0.9f + 0.2f * blotch), turned * 0.85f);
						color[k] = mixf(color[k], red[k], reddened * 0.8f);
						color[k] = mixf(color[k], brown[k] * (1.35f + 0.3f * blotch), dry * 0.6f);
					}
				}
				// (the red spot where the veins part, and the stalk)
				// (the stalk: green at the joint, reddening down it, streaked
				// along, darker to its sides, a paler line down its middle, a
				// dark ring under the joint, a few pale hairs at its sides)
				float across = fabsf(px - hub_x) / fmaxf(stalk_half, 1e-4f);
				float streak = value_noise(noise_x + px * 260.0f, noise_y + py * 5.0f);
				float redden = smooth_step(0.08f, 0.7f, stalk_along + (blotch - 0.5f) * 0.3f);
				float ring = smooth_step(0.1f, 0.13f, stalk_along) * (1.0f - smooth_step(0.13f, 0.17f, stalk_along));
				float hair = smooth_step(0.85f, 1.0f, across) * smooth_step(0.7f, 0.85f, value_noise(noise_y + py * 140.0f, noise_x + px * 20.0f));
				const float stalk_green[3] = { 0.40f, 0.52f, 0.22f };
				const float stalk_red[3] = { 0.48f, 0.22f, 0.16f };

				for (int k = 0; k < 3; k++)
				{
					float stalk_color = mixf(stalk_green[k], stalk_red[k], redden);

					stalk_color *= 0.9f + 0.18f * streak;
					stalk_color *= 1.0f - 0.3f * across * across;
					stalk_color = mixf(stalk_color, stalk_color * 1.3f, (1.0f - smooth_step(0.0f, 0.3f, across)) * 0.5f);
					stalk_color *= 1.0f - 0.25f * ring;
					stalk_color = mixf(stalk_color, 0.75f, hair * 0.5f);
					color[k] = mixf(color[k], red[k] * 0.85f, spot * 0.8f);
					if (coverage < 1.0f && stalk_coverage > 0.0f)
					{
						color[k] = mixf(fminf(stalk_color, 1.0f), color[k], coverage);
					}
				}
				coverage = fmaxf(coverage, stalk_coverage);
			}
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
	free(mask);
}

// A maize leaf's blade, laid flat, upright: from its foot at the bottom
// (where it leaves its sheath round the stalk, narrow) widening over the
// first third, keeping most of it past its middle, then narrowing to a
// point at its tip at the top. A
// broad pale midrib up its middle, narrowing towards the tip; fine
// parallel veins either side of it, following the blade's outline (they
// meet at the tip), every few a stronger one; its rim a little yellower,
// rippled (the wavy margin, flat here: the mesh bends it); the green a
// little uneven, a few faint pale specks. Its own colors, no light baked in
static void draw_corn_leaf(canvas_t *canvas, random_t *random)
{
	const float green[3] = { 0.24f, 0.42f, 0.15f };
	const float deep[3] = { 0.18f, 0.35f, 0.11f };
	const float rim_color[3] = { 0.42f, 0.52f, 0.22f };
	const float midrib_color[3] = { 0.80f, 0.86f, 0.55f };
	const float vein_color[3] = { 0.36f, 0.54f, 0.24f };
	float s = canvas->scale;
	float foot_y = canvas->tall - 0.01f;
	float length = canvas->tall - 0.03f;
	float half_width = 0.46f;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	float lean = random_range(random, -0.02f, 0.02f);
	int veins = 11 + (int)(random_float(random) * 3.0f);
	int vein_seed = (int)(random_float(random) * 1000.0f);

	for (int y = 0; y < canvas->height; y++)
	{
		float t = (foot_y - ((float)y + 0.5f) / s) / length;
		// The outline: narrow at the foot, widest a third up and keeping
		// it, then a point (convex, as the leaf is)
		float width;
		float midrib;
		float middle;

		if (t < 0.0f || t > 1.0f)
		{
			continue;
		}
		width = half_width * (0.3f + 0.7f * sinf(PI_F * 0.5f * fminf(t / 0.3f, 1.0f))) * powf(fmaxf(1.0f - fmaxf(t - 0.4f, 0.0f) / 0.6f, 0.0f), 0.45f);
		midrib = half_width * (0.075f * powf(1.0f - t, 0.8f) + 0.008f);
		middle = 0.5f + lean * t * t;
		for (int x = 0; x < canvas->width; x++)
		{
			float v = ((float)x + 0.5f) / s - middle;
			float across = fabsf(v) / fmaxf(width, 1e-5f);
			float coverage = clampf((width - fabsf(v)) * s + 0.5f, 0.0f, 1.0f);
			float color[3];
			float *pixel;
			float blotch;
			float grain;
			float ripple;
			float vein_line;
			float strong_line;
			float on_midrib;
			float speck;

			if (coverage <= 0.0f)
			{
				continue;
			}
			// (the noise in the picture's own pixels: the same however big)
			blotch = value_noise(noise_x + (float)x / (s * 0.08f), noise_y + (float)y / (s * 0.3f));
			grain = value_noise(noise_x + (float)x / (s * 0.006f), noise_y + (float)y / (s * 0.03f));
			// The veins: fine ones at even shares of the half width, so they
			// run along the outline; and stronger ones slanting out of the
			// midrib towards the rim as they go up (a share of the half width
			// further out each little way up), bowed: steep by the midrib,
			// flatter out by the rim
			{
				float share = (fabsf(v) - midrib) / fmaxf(width - midrib, 1e-5f);
				float place = share * (float)veins * 4.0f;
				float near_line = fabsf(place - floorf(place + 0.5f));
				float slant = (sqrtf(fmaxf(share, 0.0f)) * 0.55f - t * 1.6f) * (float)veins * 0.7f;
				float strong = fabsf(slant - floorf(slant + 0.5f));
				// (a line about a pixel and a half wide, whatever the share)
				float pixels_a_share = (width - midrib) * s / ((float)veins * 4.0f);
				// (the slanting ones' spacing in pixels, across them)
				float pixels_a_slant = (width - midrib) * s / ((float)veins * 0.7f * 0.55f * 0.5f / sqrtf(fmaxf(share, 0.05f)));

				vein_line = 1.0f - smooth_step(0.4f / fmaxf(pixels_a_share, 1.0f), 1.2f / fmaxf(pixels_a_share, 1.0f), near_line);
				// (some of them, picked by their number and side, thicker and
				// paler: the main ones)
				int slant_number = (int)floorf(slant + 0.5f);
				float main_vein = hash_unit(slant_number * 7 + vein_seed, v < 0.0f ? 11 : 23) < 0.3f ? 1.0f : 0.0f;
				float thickness = 1.0f + 1.6f * main_vein;

				strong_line = 1.0f - smooth_step(0.7f * thickness / fmaxf(pixels_a_slant, 1.0f), 1.8f * thickness / fmaxf(pixels_a_slant, 1.0f), strong);
				strong_line *= 0.8f + 0.45f * main_vein;
				// (fading out by the rim, where they join it)
				strong_line *= 1.0f - smooth_step(0.8f, 1.0f, share);
				vein_line *= fabsf(v) > midrib ? 1.0f : 0.0f;
				strong_line *= fabsf(v) > midrib ? 1.0f : 0.0f;
			}
			// The rippled margin: bands across it near the rim, lighter and
			// darker
			ripple = sinf(t * 140.0f + blotch * 3.0f) * smooth_step(0.6f, 1.0f, across);
			on_midrib = 1.0f - smooth_step(midrib * 0.75f, midrib * 1.05f, fabsf(v));
			speck = smooth_step(0.9f, 0.94f, value_noise(noise_x * 1.7f + (float)x / (s * 0.012f), noise_y * 1.3f + (float)y / (s * 0.012f)))
				* (1.0f - on_midrib);
			for (int k = 0; k < 3; k++)
			{
				color[k] = mixf(deep[k], green[k], 0.4f + 0.6f * blotch);
				// (paler towards the rim and the foot, a little)
				color[k] = mixf(color[k], rim_color[k], smooth_step(0.75f, 1.0f, across) * 0.6f + smooth_step(0.12f, 0.0f, t) * 0.3f);
				color[k] = mixf(color[k], vein_color[k], vein_line * 0.28f);
				color[k] = mixf(color[k], midrib_color[k] * 0.85f, clampf(strong_line * 0.45f, 0.0f, 0.62f));
				color[k] *= 1.0f + (grain - 0.5f) * 0.12f + ripple * 0.07f;
				// (the midrib whitest along its middle, greener to its sides)
				color[k] = mixf(color[k], mixf(midrib_color[k], vein_color[k] * 1.4f, smooth_step(0.2f, 1.0f, fabsf(v) / midrib) * 0.6f)
					* (0.94f + 0.06f * grain), on_midrib);
				color[k] = mixf(color[k], rim_color[k] * 1.2f, speck * 0.25f);
			}
			// (the midrib's edges a little shadowed: it stands out of the blade)
			{
				float edge = smooth_step(midrib * 0.6f, midrib, fabsf(v)) * (1.0f - smooth_step(midrib, midrib * 1.5f, fabsf(v)));

				for (int k = 0; k < 3; k++)
				{
					color[k] *= 1.0f - 0.18f * edge;
				}
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A maize cob in its husks, seen side on, upright (its foot at the bottom),
// for the plant grower's spindle fruit: its outline is the spindle's (plant_grow.c's
// fruit_profile: fattest a little nearer the foot, pointed at the top), 0.45
// of the picture's width each side at its fattest, as the grower wraps it.
// The husk's green leaves up both sides, closed over the foot, open over
// the rest: the kernels between them in straight rows up the cob, each a
// rounded golden block, narrower towards the cob's sides (it is round),
// smaller and drier at its tip; a pale green shank at the foot
// closed: the husk shut all along it (a green ear on the plant, no kernels
// showing), its silk out of its tip: fine strands, pale green going rusty
// red brown
static void draw_corn_cob(canvas_t *canvas, random_t *random, bool closed)
{
	const float kernel_color[3] = { 0.96f, 0.66f, 0.1f };
	const float kernel_top[3] = { 1.0f, 0.82f, 0.28f };
	const float kernel_gap[3] = { 0.78f, 0.5f, 0.08f };
	const float kernel_dry[3] = { 0.7f, 0.52f, 0.25f };
	const float husk_color[3] = { 0.36f, 0.56f, 0.2f };
	const float husk_inner[3] = { 0.6f, 0.74f, 0.36f };
	const float husk_pale[3] = { 0.82f, 0.88f, 0.6f };
	const float shank_color[3] = { 0.66f, 0.78f, 0.42f };
	const float shank_dry[3] = { 0.62f, 0.5f, 0.3f };
	float s_scale = canvas->scale;
	float foot_y = canvas->tall - 0.005f;
	float length = canvas->tall - 0.01f;
	float noise_x = random_range(random, 0.0f, 500.0f);
	float noise_y = random_range(random, 0.0f, 500.0f);
	int rows = 42 + (int)(random_float(random) * 6.0f);
	float columns_round = 16.0f;
	float twist = random_range(random, -0.03f, 0.03f);

	for (int y = 0; y < canvas->height; y++)
	{
		float s = (foot_y - ((float)y + 0.5f) / s_scale) / length;
		float profile;
		float half;
		float open;

		if (s < 0.0f || s > 1.0f)
		{
			continue;
		}
		// (plant_grow.c's FRUIT_SPINDLE profile)
		profile = powf(fmaxf(sinf(PI_F * powf(s, 0.8f)), 0.0f), 0.75f);
		half = 0.45f * profile;
		// How far the husk lies open, of the half width: shut over the foot,
		// widest over the middle, a little closed again near the tip
		open = closed ? 0.0f : 0.66f * smooth_step(0.1f, 0.32f, s) * (1.0f - 0.25f * smooth_step(0.8f, 1.0f, s));
		for (int x = 0; x < canvas->width; x++)
		{
			float v = ((float)x + 0.5f) / s_scale - 0.5f;
			float coverage = clampf((half - fabsf(v)) * s_scale + 0.5f, 0.0f, 1.0f);
			float across = fabsf(v) / fmaxf(half, 1e-5f);
			float grain = value_noise(noise_x + (float)x / (s_scale * 0.01f), noise_y + (float)y / (s_scale * 0.06f));
			float color[3];
			float *pixel;

			if (coverage <= 0.0f)
			{
				continue;
			}
			if (s < 0.07f)
			{
				// The shank: pale green, ribbed
				float rib = 0.5f + 0.5f * sinf(across * 9.0f);

				float dried = 0.5f * smooth_step(0.6f, 0.8f, value_noise(noise_x + (float)x / (s_scale * 0.05f), noise_y + (float)y / (s_scale * 0.05f)));

				for (int k = 0; k < 3; k++)
				{
					color[k] = mixf(shank_color[k], shank_dry[k], dried * 0.8f) * (0.85f + 0.15f * rib) * (0.9f + 0.2f * grain);
				}
			}
			else if (across < open)
			{
				// The kernels: their columns evenly round the cob (so packed
				// towards its sides as seen), their rows evenly up it
				float round_angle = asinf(clampf(v / fmaxf(half * 0.9f, 1e-5f), -1.0f, 1.0f));
				float column = (round_angle / PI_F + 0.5f + twist * s) * columns_round * 0.5f;
				float row = s * (float)rows;
				float in_column = column - floorf(column) - 0.5f;
				float in_row = row - floorf(row) - 0.5f;
				// (a rounded block: a superellipse, its edge soft over a pixel
				// or so of its own size)
				float column_pixels = half * 0.9f * s_scale * cosf(round_angle) * PI_F / (columns_round * 0.5f) / PI_F;
				float block = powf(powf(fabsf(in_column) * 2.0f, 2.6f) + powf(fabsf(in_row) * 2.0f, 2.6f), 1.0f / 2.6f);
				float inside = 1.0f - smooth_step(0.86f - 0.5f / fmaxf(column_pixels, 1.0f), 0.98f, block);
				float dome = 1.0f - block * block;
				// (a soft shine up and to the left on each: it is glossy)
				float shine = 1.0f - smooth_step(0.0f, 0.3f, sqrtf((in_column + 0.14f) * (in_column + 0.14f) + (in_row - 0.16f) * (in_row - 0.16f)));
				float own = hash_unit((int)floorf(column) + 100, (int)floorf(row));
				float dry = smooth_step(0.9f, 0.985f, s);

				for (int k = 0; k < 3; k++)
				{
					float kernel = mixf(kernel_color[k], kernel_top[k], clampf(dome, 0.0f, 1.0f) * 0.55f) * (0.92f + 0.14f * own);

					kernel = mixf(kernel, 1.0f, shine * 0.3f * (1.0f - dry));
					kernel = mixf(kernel, kernel_dry[k], dry * 0.8f);
					color[k] = mixf(kernel_gap[k], kernel, inside);
					// (darker towards the cob's sides, as the husk shades them)
					color[k] *= 1.0f - 0.35f * smooth_step(0.5f, 1.0f, across / fmaxf(open, 1e-3f));
				}
			}
			else
			{
				// The husk: its leaves' green, pale streaks along them, their
				// inner edges (where they part) pale and catching the light;
				// an inner leaf's edge showing a little further out
				// Two leaves each side: the inner one (paler, its inside showing)
				// from where the husk parts out to the outer one's edge,
				// which slants across, nearer the cob over its foot; the outer
				// one green, darker, streaked
				float outer_from = open + (1.0f - open) * (0.35f + 0.25f * smooth_step(0.2f, 0.9f, s)) + 0.04f * sinf(s * 9.0f + (v < 0.0f ? 1.0f : 3.0f));
				float outer = smooth_step(outer_from - 0.015f, outer_from + 0.015f, across);
				float edge = 1.0f - smooth_step(0.0f, 0.05f, across - open);
				float outer_edge = 1.0f - smooth_step(0.0f, 0.04f, across - outer_from);
				float streak = value_noise(noise_x * 1.3f + (float)x / (s_scale * 0.005f), noise_y + s * 2.0f);
				float veins = 0.5f + 0.5f * sinf((across * (1.0f + 0.4f * s)) * 60.0f + streak * 2.0f);
				// (shut over the foot: the two sides' leaves wrapped over each
				// other, one's edge slanting across the other)
				float seam = s < 0.32f ? 1.0f - smooth_step(0.0f, 0.012f, fabsf(v - (s - 0.2f) * 0.55f)) : 0.0f;
				float seam_shade = v > (s - 0.2f) * 0.55f ? 0.12f * (1.0f - smooth_step(0.22f, 0.32f, s)) : 0.0f;

				for (int k = 0; k < 3; k++)
				{
					float inner_color = mixf(husk_inner[k], husk_pale[k], edge * 0.8f) * (0.9f + 0.2f * streak);
					float outer_color = mixf(husk_color[k], husk_inner[k], outer_edge * 0.6f + smooth_step(0.7f, 1.0f, across) * 0.35f) * (0.82f + 0.3f * streak);

					color[k] = mixf(inner_color, outer_color, outer) * (0.94f + 0.1f * grain) * (0.93f + 0.1f * veins);
					color[k] = mixf(color[k], husk_pale[k], seam * 0.6f);
					color[k] *= 1.0f - seam_shade;
				}
			}
			// The silk out of a shut husk's tip: fine strands along it,
			// pale green at the husk going rusty red brown out to their ends
			if (closed && s > 0.8f)
			{
				float strand = value_noise(noise_x * 0.7f + (float)x / (s_scale * 0.004f), noise_y * 0.3f + s * 4.0f);
				float silk = smooth_step(0.8f, 0.9f, s) * (0.55f + 0.45f * strand);
				const float silk_foot[3] = { 0.72f, 0.74f, 0.42f };
				const float silk_end[3] = { 0.55f, 0.27f, 0.12f };

				for (int k = 0; k < 3; k++)
				{
					float silk_color = mixf(silk_foot[k], silk_end[k], smooth_step(0.84f, 0.97f, s)) * (0.7f + 0.5f * strand);

					color[k] = mixf(color[k], silk_color, clampf(silk, 0.0f, 1.0f));
				}
			}
			pixel = &canvas->pixels[((size_t)y * (size_t)canvas->width + (size_t)x) * 4];
			for (int k = 0; k < 3; k++)
			{
				pixel[k] = color[k] * coverage + pixel[k] * (1.0f - coverage);
			}
			pixel[3] = coverage + pixel[3] * (1.0f - coverage);
		}
	}
}

// A maize tassel, for a flower head of crossed cards on the stalk's top:
// a spike up the middle from the picture's foot (no stem: it sits right on
// the stalk), thin branches out of its lower part, rising and arching over
// out to the sides; spikelets all along the spike and the branches, small
// pale straw husks hanging off them in pairs, a few purplish anthers
static void draw_corn_tassel(canvas_t *canvas, random_t *random)
{
	paint_t stem = { .dark = { 0.32f, 0.42f, 0.16f }, .light = { 0.62f, 0.7f, 0.36f }, .tip = { 0.7f, 0.66f, 0.4f }, .tip_from = 0.5f };
	paint_t spikelet = { .dark = { 0.48f, 0.42f, 0.22f }, .light = { 0.86f, 0.8f, 0.52f }, .tip = { 0.9f, 0.84f, 0.58f }, .tip_from = 0.6f };
	paint_t anther = { .dark = { 0.38f, 0.26f, 0.24f }, .light = { 0.66f, 0.5f, 0.42f }, .tip = { 0.66f, 0.5f, 0.42f }, .tip_from = 1.0f };
	float foot_x = 0.5f;
	float foot_y = canvas->tall;
	// (the branches from its very foot: no stem under them, it sits right
	// on the stalk's top)
	float branch_from = canvas->tall * 0.97f;
	// (the spike half the picture's height: longer, it looked odd)
	float spike_top = canvas->tall * 0.5f;
	int branches = 6 + (int)(random_float(random) * 4.0f);
	// (each piece of the tassel: its start, control, end, radii)
	float pieces[16][7];
	int piece_count = 0;

	// The spike: up the middle, a little crooked
	pieces[piece_count][0] = foot_x;
	pieces[piece_count][1] = foot_y;
	pieces[piece_count][2] = foot_x + random_range(random, -0.04f, 0.04f);
	pieces[piece_count][3] = canvas->tall * 0.75f;
	pieces[piece_count][4] = foot_x + random_range(random, -0.06f, 0.06f);
	pieces[piece_count][5] = spike_top;
	pieces[piece_count][6] = 0.012f;
	piece_count++;
	// The branches: out of the stem below the spike, alternately each way,
	// the lower longer, rising and arching over
	for (int b = 0; b < branches && piece_count < 16; b++)
	{
		float share = (float)b / (float)(branches - 1 > 0 ? branches - 1 : 1);
		float side = (b % 2 == 0) ? 1.0f : -1.0f;
		float start_y = branch_from - share * canvas->tall * 0.3f;
		float reach = random_range(random, 0.32f, 0.46f) * (1.0f - 0.35f * share);
		float rise = canvas->tall * random_range(random, 0.18f, 0.3f);

		pieces[piece_count][0] = foot_x;
		pieces[piece_count][1] = start_y;
		pieces[piece_count][2] = foot_x + side * reach * 0.45f;
		pieces[piece_count][3] = start_y - rise;
		pieces[piece_count][4] = foot_x + side * reach;
		pieces[piece_count][5] = start_y - rise * random_range(random, 0.3f, 0.75f);
		pieces[piece_count][6] = 0.006f;
		piece_count++;
	}
	// The stems first, then the spikelets over them
	for (int p = 0; p < piece_count; p++)
	{
		draw_curve(canvas, pieces[p][0], pieces[p][1], pieces[p][2], pieces[p][3], pieces[p][4], pieces[p][5], pieces[p][6], pieces[p][6] * 0.45f,
			&stem);
	}
	for (int p = 0; p < piece_count; p++)
	{
		// (the spike's spikelets from where the branches leave it; a
		// branch's from a little out of its foot)
		float from = p == 0 ? 1.0f - branch_from / canvas->tall + 0.05f : 0.12f;
		int count = p == 0 ? 70 : 34;

		for (int i = 0; i < count; i++)
		{
			float t = from + (1.0f - from) * ((float)i + random_float(random) * 0.5f) / (float)count;
			float u = 1.0f - t;
			float x = u * u * pieces[p][0] + 2.0f * u * t * pieces[p][2] + t * t * pieces[p][4];
			float y = u * u * pieces[p][1] + 2.0f * u * t * pieces[p][3] + t * t * pieces[p][5];
			float dx = 2.0f * u * (pieces[p][2] - pieces[p][0]) + 2.0f * t * (pieces[p][4] - pieces[p][2]);
			float dy = 2.0f * u * (pieces[p][3] - pieces[p][1]) + 2.0f * t * (pieces[p][5] - pieces[p][3]);
			float heading = atan2f(dx, -dy);
			// (hanging off it either side, pointing on along it and down)
			float side = (i % 2 == 0) ? 1.0f : -1.0f;
			float angle = heading + side * random_range(random, 0.35f, 0.7f) + (p == 0 ? 0.0f : 0.25f * (heading > 0.0f ? 1.0f : -1.0f));
			float length = random_range(random, 0.035f, 0.05f);
			float end_x = x + sinf(angle) * length;
			float end_y = y - cosf(angle) * length;
			const paint_t *paint = random_float(random) < 0.12f ? &anther : &spikelet;

			draw_curve(canvas, x, y, (x + end_x) * 0.5f, (y + end_y) * 0.5f, end_x, end_y, 0.0075f, 0.004f, paint);
		}
	}
}

// A cubic curve's point and heading (radians, 0 up the picture)
static void cubic_at(const float points[4][2], float t, float *x, float *y, float *heading)
{
	float u = 1.0f - t;
	float dx = 3.0f * u * u * (points[1][0] - points[0][0]) + 6.0f * u * t * (points[2][0] - points[1][0]) + 3.0f * t * t * (points[3][0] - points[2][0]);
	float dy = 3.0f * u * u * (points[1][1] - points[0][1]) + 6.0f * u * t * (points[2][1] - points[1][1]) + 3.0f * t * t * (points[3][1] - points[2][1]);

	*x = u * u * u * points[0][0] + 3.0f * u * u * t * points[1][0] + 3.0f * u * t * t * points[2][0] + t * t * t * points[3][0];
	*y = u * u * u * points[0][1] + 3.0f * u * u * t * points[1][1] + 3.0f * u * t * t * points[2][1] + t * t * t * points[3][1];
	*heading = atan2f(dx, -dy);
}

typedef struct
{
	float rachis[4][2];            // the frond's stalk, foot to tip (a cubic curve)
	float pinnae_from;             // along it, the lowest pinnae
	int pairs;                     // pinnae each side
	float pinna_length;            // the longest's
	float longest_at;              // along the pinnae, where they are longest (0: the lowest)
	float pinna_angle;             // out from the stalk, radians, at the foot ...
	float pinna_angle_tip;         // ... and at the tip
	float pinna_curl;              // a pinna curving towards the frond's tip
	float segment_length;          // a pinnule's length, of its pinna's length at its foot
	float segment_spacing;         // pinnules along a pinna, of their length
	float segment_angle;           // out from the pinna, radians
	float joined;                  // 0: the pinnules apart (twice divided); 1: lobes of one blade (once divided)
	int teeth;                     // on each side of a pinnule
	float tooth;
	float stalk_radius;
	blade_paint_t leaf;
	paint_t stalk;
} fern_style_t;

// A blade's paint a little brighter or darker (each pinnule its own)
static blade_paint_t shaded_paint(const blade_paint_t *paint, float brightness)
{
	blade_paint_t shaded = *paint;

	for (int k = 0; k < 3; k++)
	{
		shaded.base[k] *= brightness;
		shaded.vein[k] *= brightness;
		shaded.edge[k] *= brightness;
	}
	return shaded;
}

static void draw_pinna(canvas_t *canvas, random_t *random, const fern_style_t *style, float bx, float by, float angle, float length, float side)
{
	// (the smaller pinnae up the frond: their pinnules as big as they can
	// be, run together into lobes, as on the pictures: no sparse spikes)
	float smallness = clampf(1.0f - length / fmaxf(style->pinna_length, 1e-3f), 0.0f, 1.0f);
	float joined = mixf(style->joined, 1.0f, smallness * smallness);
	float segment = style->segment_length * length * mixf(1.0f, 1.5f, smallness);
	float step = segment * style->segment_spacing * mixf(1.0f, 0.85f, smallness);
	paint_t costa = { .tip_from = 1.0f };
	float t = step * 0.6f / length;

	// Its wing: the blade the pinnules sit on (narrow when they are apart,
	// broad when they are lobes of it)
	draw_blade(canvas, bx, by, angle, length, segment * mixf(0.18f, 0.55f, joined), side * style->pinna_curl, 0, 0.0f, 0.6f, &style->leaf);
	// Its pinnules both ways along it, shorter towards its tip
	while (t < 0.86f)
	{
		float curl_shift = side * style->pinna_curl * length * t * t * 0.5f;
		float px = bx + sinf(angle) * length * t + cosf(angle) * curl_shift;
		float py = by - cosf(angle) * length * t + sinf(angle) * curl_shift;
		float heading = angle + side * style->pinna_curl * t;
		float size = segment * (1.0f - 0.8f * t) * random_range(random, 0.92f, 1.06f);

		for (int k = -1; k <= 1; k += 2)
		{
			float out = heading + (float)k * style->segment_angle * random_range(random, 0.92f, 1.08f);
			float half = size * mixf(0.34f, 0.42f, joined);
			blade_paint_t own = shaded_paint(&style->leaf, random_range(random, 0.92f, 1.08f));

			draw_blade(canvas, px, py, out, size, half, (float)k * -0.25f, style->teeth, style->tooth, mixf(0.4f, 0.9f, joined), &own);
		}
		t += step * (1.0f - 0.55f * t) / length;
	}
	// The tip: one toothed blade where the pinnules run together
	draw_blade(canvas, bx + sinf(angle) * length * 0.72f + cosf(angle) * side * style->pinna_curl * length * 0.26f,
		by - cosf(angle) * length * 0.72f + sinf(angle) * side * style->pinna_curl * length * 0.26f,
		angle + side * style->pinna_curl * 0.72f, length * 0.36f, segment * 0.27f, side * style->pinna_curl * 0.6f, 6, style->tooth * 0.8f, 0.9f,
		&style->leaf);
	// Its midrib over them, a darker green than the stalk
	for (int k = 0; k < 3; k++)
	{
		costa.dark[k] = style->leaf.costa[k] * 0.7f;
		costa.light[k] = style->leaf.costa[k] * 1.15f;
	}
	draw_curve(canvas, bx, by, bx + sinf(angle) * length * 0.5f, by - cosf(angle) * length * 0.5f,
		bx + sinf(angle) * length * 0.95f + cosf(angle) * side * style->pinna_curl * length * 0.45f,
		by - cosf(angle) * length * 0.95f + sinf(angle) * side * style->pinna_curl * length * 0.45f,
		style->stalk_radius * 0.6f, style->stalk_radius * 0.12f, &costa);
}

static void draw_fern(canvas_t *canvas, random_t *random, const fern_style_t *style)
{
	float x;
	float y;
	float heading;
	const int pieces = 40;
	float last_x = style->rachis[0][0];
	float last_y = style->rachis[0][1];

	// The pinnae, the lowest first (those higher up over them, as on the
	// pictures), both sides a little apart along the stalk
	for (int i = 0; i < style->pairs; i++)
	{
		for (int k = -1; k <= 1; k += 2)
		{
			float place = ((float)i + (k > 0 ? 0.5f : 0.0f)) / (float)style->pairs;
			// (closer together towards the tip)
			float t = style->pinnae_from + (1.0f - style->pinnae_from) * powf(place, 0.78f) * 0.95f;
			float longest = style->longest_at;
			float size = place < longest ? mixf(0.82f, 1.0f, place / fmaxf(longest, 1e-3f))
				: mixf(1.0f, 0.12f, powf((place - longest) / (1.0f - longest), 1.05f));
			float out = mixf(style->pinna_angle, style->pinna_angle_tip, place);

			cubic_at(style->rachis, t, &x, &y, &heading);
			draw_pinna(canvas, random, style, x, y, heading + (float)k * out * random_range(random, 0.95f, 1.05f),
				style->pinna_length * size * random_range(random, 0.94f, 1.04f), -(float)k);
		}
	}
	// The stalk over them, thinning to the tip
	for (int p = 1; p <= pieces; p++)
	{
		float t = (float)p / (float)pieces;
		float t0 = (float)(p - 1) / (float)pieces;

		cubic_at(style->rachis, t, &x, &y, &heading);
		draw_segment(canvas, last_x, last_y, style->stalk_radius * mixf(1.0f, 0.15f, t0), x, y, style->stalk_radius * mixf(1.0f, 0.15f, t), t0, t,
			&style->stalk);
		last_x = x;
		last_y = y;
	}
	// The frond's own tip: a lobed blade over the stalk's last stretch
	// (the pinnae there run together into it)
	{
		float tip_x;
		float tip_y;
		float tip_heading;

		float end_x;
		float end_y;
		float end_heading;

		cubic_at(style->rachis, 0.88f, &tip_x, &tip_y, &tip_heading);
		cubic_at(style->rachis, 1.0f, &end_x, &end_y, &end_heading);
		draw_blade(canvas, tip_x, tip_y, tip_heading, 1.08f * sqrtf((end_x - tip_x) * (end_x - tip_x) + (end_y - tip_y) * (end_y - tip_y)),
			style->pinna_length * style->segment_length * 0.38f, 0.0f, 6, 0.65f, 0.7f, &style->leaf);
	}
}

// Twice divided, broad (the first reference: pinnae of separate toothed
// pinnules, the frond lanceolate, its tip leaning right)
static void draw_fern_broad(canvas_t *canvas, random_t *random)
{
	fern_style_t style = {
		.rachis = { { 0.58f, 1.98f }, { 0.42f, 1.35f }, { 0.52f, 0.5f }, { 0.86f, 0.04f } },
		.pinnae_from = 0.14f, .pairs = 12, .pinna_length = 0.5f, .longest_at = 0.12f,
		.pinna_angle = 1.15f, .pinna_angle_tip = 0.8f, .pinna_curl = 0.18f,
		.segment_length = 0.24f, .segment_spacing = 0.5f, .segment_angle = 1.0f, .joined = 0.15f,
		.teeth = 7, .tooth = 0.22f, .stalk_radius = 0.0085f,
		.leaf = { .base = { 0.31f, 0.46f, 0.12f }, .vein = { 0.19f, 0.32f, 0.07f }, .edge = { 0.22f, 0.36f, 0.09f }, .vein_width = 0.09f,
			.mottle = 0.22f, .costa = { 0.24f, 0.38f, 0.09f } },
		.stalk = { .dark = { 0.30f, 0.40f, 0.12f }, .light = { 0.55f, 0.65f, 0.24f }, .tip = { 0.40f, 0.52f, 0.16f }, .tip_from = 0.8f },
	};

	draw_fern(canvas, random, &style);
}

// Once divided and lobed (the second: pinnae cut into toothed lobes, the
// frond narrowing to a long tip curving left; darker, olive)
static void draw_fern_narrow(canvas_t *canvas, random_t *random)
{
	fern_style_t style = {
		.rachis = { { 0.47f, 1.98f }, { 0.46f, 1.4f }, { 0.66f, 0.7f }, { 0.27f, 0.03f } },
		.pinnae_from = 0.15f, .pairs = 12, .pinna_length = 0.46f, .longest_at = 0.08f,
		.pinna_angle = 1.38f, .pinna_angle_tip = 0.9f, .pinna_curl = 0.45f,
		.segment_length = 0.23f, .segment_spacing = 0.45f, .segment_angle = 0.95f, .joined = 0.55f,
		.teeth = 4, .tooth = 0.22f, .stalk_radius = 0.0085f,
		.leaf = { .base = { 0.33f, 0.42f, 0.11f }, .vein = { 0.22f, 0.29f, 0.07f }, .edge = { 0.26f, 0.33f, 0.08f }, .vein_width = 0.08f,
			.mottle = 0.2f, .costa = { 0.30f, 0.34f, 0.10f } },
		.stalk = { .dark = { 0.32f, 0.36f, 0.10f }, .light = { 0.55f, 0.58f, 0.22f }, .tip = { 0.40f, 0.44f, 0.14f }, .tip_from = 0.8f },
	};

	draw_fern(canvas, random, &style);
}

// --- Out --------------------------------------------------------------------------------

static void write_to_file(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, (FILE *)context);
}

// Averaged down, the color spread under the clear background, written
// aspect > 0: the picture cut to the twig (a few pixels round it) and
// widened (clear at its sides) or heightened (clear over it) to aspect
// times as tall as wide, the twig's foot at its bottom, in its middle
// across: the atlas's cells keep a picture's shape, so one the cell's
// shape fills it
static bool finish(const canvas_t *canvas, int width, int height, const char *path, float aspect)
{
	uint8_t *out = malloc((size_t)width * (size_t)height * 4);
	float *small = malloc(sizeof(float) * (size_t)width * (size_t)height * 4);
	float *spread = malloc(sizeof(float) * (size_t)width * (size_t)height * 4);
	FILE *file;
	bool ok;

	if (out == NULL || small == NULL || spread == NULL)
	{
		free(out);
		free(small);
		free(spread);
		return false;
	}
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			float sum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

			for (int j = 0; j < SUPERSAMPLE; j++)
			{
				for (int i = 0; i < SUPERSAMPLE; i++)
				{
					const float *pixel = &canvas->pixels[((size_t)(y * SUPERSAMPLE + j) * (size_t)canvas->width + (size_t)(x * SUPERSAMPLE + i)) * 4];

					// (the drawing keeps color over coverage, not premultiplied: weight it)
					for (int k = 0; k < 3; k++)
					{
						sum[k] += pixel[k] * pixel[3];
					}
					sum[3] += pixel[3];
				}
			}
			for (int k = 0; k < 4; k++)
			{
				small[((size_t)y * (size_t)width + (size_t)x) * 4 + (size_t)k] = sum[k] / (float)(SUPERSAMPLE * SUPERSAMPLE);
			}
		}
	}
	// The color where it is clear: from the nearest drawn, outwards a
	// pixel a pass (premultiplied: averaged and divided by the weight)
	memcpy(spread, small, sizeof(float) * (size_t)width * (size_t)height * 4);
	for (int pass = 0; pass < 24; pass++)
	{
		bool changed = false;

		for (int y = 0; y < height; y++)
		{
			for (int x = 0; x < width; x++)
			{
				float *pixel = &spread[((size_t)y * (size_t)width + (size_t)x) * 4];
				float sum[3] = { 0.0f, 0.0f, 0.0f };
				float weight = 0.0f;

				if (pixel[3] > 0.0f)
				{
					continue;
				}
				for (int j = -1; j <= 1; j++)
				{
					for (int i = -1; i <= 1; i++)
					{
						int nx = x + i;
						int ny = y + j;
						const float *neighbor;

						if (nx < 0 || ny < 0 || nx >= width || ny >= height)
						{
							continue;
						}
						neighbor = &small[((size_t)ny * (size_t)width + (size_t)nx) * 4];
						if (neighbor[3] > 0.0f)
						{
							for (int k = 0; k < 3; k++)
							{
								sum[k] += neighbor[k] / neighbor[3];
							}
							weight += 1.0f;
						}
					}
				}
				if (weight > 0.0f)
				{
					// (a tiny weight marks it done; its alpha written clear below)
					for (int k = 0; k < 3; k++)
					{
						pixel[k] = sum[k] / weight * 1e-6f;
					}
					pixel[3] = 1e-6f;
					changed = true;
				}
			}
		}
		memcpy(small, spread, sizeof(float) * (size_t)width * (size_t)height * 4);
		if (!changed)
		{
			break;
		}
	}
	for (size_t i = 0; i < (size_t)width * (size_t)height; i++)
	{
		float alpha = small[i * 4 + 3];

		for (int k = 0; k < 3; k++)
		{
			float color = alpha > 0.0f ? small[i * 4 + (size_t)k] / alpha : 0.0f;

			out[i * 4 + (size_t)k] = (uint8_t)lroundf(clampf(color, 0.0f, 1.0f) * 255.0f);
		}
		out[i * 4 + 3] = (uint8_t)lroundf(clampf(alpha < 1e-5f ? 0.0f : alpha, 0.0f, 1.0f) * 255.0f);
	}
	// The clear rows over the twig cut off (a few kept): the picture as
	// tall as the twig, its foot where it was
	{
		int first = 0;

		while (first < height - 1)
		{
			bool empty = true;

			for (int x = 0; x < width && empty; x++)
			{
				empty = out[((size_t)first * (size_t)width + (size_t)x) * 4 + 3] == 0;
			}
			if (!empty)
			{
				break;
			}
			first++;
		}
		first = first > 4 ? first - 4 : 0;
		memmove(out, out + (size_t)first * (size_t)width * 4, (size_t)(height - first) * (size_t)width * 4);
		height -= first;
	}
	if (aspect > 0.0f)
	{
		int left = width;
		int right = -1;
		int bottom = -1;
		int new_width;
		int new_height;
		int offset_x;
		int offset_y;
		uint8_t *shaped;

		for (int y = 0; y < height; y++)
		{
			for (int x = 0; x < width; x++)
			{
				if (out[((size_t)y * (size_t)width + (size_t)x) * 4 + 3] != 0)
				{
					left = x < left ? x : left;
					right = x > right ? x : right;
					bottom = y > bottom ? y : bottom;
				}
			}
		}
		if (right >= left)
		{
			// (the twig with its foot's column in the middle: as far out
			// on both sides as its farther side)
			int middle = width / 2;
			int half = (middle - left > right - middle ? middle - left : right - middle) + 4;
			int content_height = bottom + 5 < height ? bottom + 5 : height;

			new_width = 2 * half;
			// (some clear over it, as a photographed twig has: the card is
			// as long as the picture, so a twig to its top edge comes out
			// longer than one with room over it)
			new_height = (int)lroundf((float)content_height * 1.12f);
			if ((float)new_height < aspect * (float)new_width)
			{
				new_height = (int)lroundf(aspect * (float)new_width);
			}
			else
			{
				new_width = (int)lroundf((float)new_height / aspect);
				half = new_width / 2;
			}
			shaped = calloc((size_t)new_width * (size_t)new_height * 4, 1);
			if (shaped != NULL)
			{
				offset_x = half - middle;
				offset_y = new_height - content_height;
				for (int y = 0; y < content_height; y++)
				{
					for (int x = 0; x < width; x++)
					{
						int to_x = x + offset_x;

						if (to_x < 0 || to_x >= new_width)
						{
							continue;
						}
						memcpy(&shaped[((size_t)(y + offset_y) * (size_t)new_width + (size_t)to_x) * 4], &out[((size_t)y * (size_t)width + (size_t)x) * 4], 4);
					}
				}
				free(out);
				out = shaped;
				width = new_width;
				height = new_height;
			}
		}
	}
	file = fopen(path, "wb");
	ok = file != NULL && stbi_write_png_to_func(write_to_file, file, width, height, 4, out, width * 4) != 0;
	if (file != NULL)
	{
		fclose(file);
	}
	free(out);
	free(small);
	free(spread);
	return ok;
}

// --- Shrubs: hazel, hawthorn, dog rose ---------------------------------------------------

#define SHRUB_STEPS 24                      // from one of a rim's points to the next
#define SHRUB_POINTS_MOST 16
#define SHRUB_CORNERS (2 * (SHRUB_POINTS_MOST - 1) * SHRUB_STEPS + 2)

// A leaf's outline kept: its corners, its veins, its field
typedef struct
{
	float corners[SHRUB_CORNERS][2];
	float veins[16][3];
	float field[LEAF_FIELD_SIZE * LEAF_FIELD_SIZE];
	leaf_outline_t leaf;
} shrub_leaf_t;

// A leaf's outline from one side's rim (along, out), the same on the other,
// a little lopsided; teeth from one of its points to the next, so deep,
// every other one larger; its side veins (from, to, out) the same both sides
static const leaf_outline_t *make_shrub_leaf(shrub_leaf_t *kept, const float (*rim)[2], int points, int teeth, float tooth_deep, const float (*veins)[3],
	int vein_count, float half_width, float stalk_into)
{
	int total = (points - 1) * SHRUB_STEPS;
	int count = 0;

	if (kept->leaf.corners != NULL)
	{
		return &kept->leaf;
	}
	for (int side = 0; side < 2; side++)
	{
		for (int n = 0; n <= total; n++)
		{
			int at = side == 0 ? n : total - n;
			int i = at / SHRUB_STEPS < points - 1 ? at / SHRUB_STEPS : points - 2;
			float t = (float)(at - i * SHRUB_STEPS) / (float)SHRUB_STEPS;
			const float *a = rim[i > 0 ? i - 1 : 0];
			const float *b = rim[i];
			const float *c = rim[i + 1];
			const float *d = rim[i + 2 < points ? i + 2 : points - 1];
			float way_x = c[0] - b[0];
			float way_y = c[1] - b[1];
			float long_way = fmaxf(hypotf(way_x, way_y), 1e-6f);
			float through = t * (float)teeth;
			int which = (int)through;
			float tooth = t >= 1.0f ? 0.0f : tooth_deep * (through - (float)which) * (which % 2 == 0 ? 1.0f : 0.55f);
			float point[2];

			for (int k = 0; k < 2; k++)
			{
				point[k] = 0.5f * (2.0f * b[k] + (c[k] - a[k]) * t + (2.0f * a[k] - 5.0f * b[k] + 4.0f * c[k] - d[k]) * t * t
					+ (3.0f * b[k] - a[k] - 3.0f * c[k] + d[k]) * t * t * t);
			}
			// (none at the foot nor on the point)
			tooth *= smooth_step(0.05f, 0.2f, point[0]) * (1.0f - smooth_step(0.9f, 1.0f, point[0]));
			point[0] += -way_y / long_way * tooth * 0.4f + tooth * 0.5f;
			point[1] += way_x / long_way * tooth;
			kept->corners[count][0] = clampf(point[0], 0.0f, 1.0f);
			kept->corners[count][1] = fmaxf(point[1], 0.0f) * (side == 0 ? 1.0f : -0.94f);
			count++;
		}
	}
	for (int v = 0; v < vein_count * 2; v++)
	{
		kept->veins[v][0] = veins[v / 2][0] - (v % 2 == 1 ? 0.02f : 0.0f);
		kept->veins[v][1] = veins[v / 2][1];
		kept->veins[v][2] = veins[v / 2][2] * (v % 2 == 1 ? -0.94f : 1.0f);
	}
	fill_leaf_field((const float (*)[2])kept->corners, count, kept->field);
	kept->leaf = (leaf_outline_t){ (const float (*)[2])kept->corners, count, vein_count > 0 ? (const float (*)[3])kept->veins : NULL, vein_count * 2, half_width, stalk_into,
		0.035f, NULL, 0, kept->field };
	return &kept->leaf;
}

// A hazel's leaf: nearly round, widest past its middle, a heart's shallow
// notch at its stalk, a short point all at once; coarsely, doubly toothed
static const leaf_outline_t *hazel_leaf(void)
{
	static const float rim[][2] = { { 0.055f, 0.0f }, { 0.01f, 0.09f }, { 0.03f, 0.20f }, { 0.15f, 0.315f }, { 0.33f, 0.385f }, { 0.51f, 0.41f }, { 0.67f, 0.375f },
		{ 0.79f, 0.28f }, { 0.87f, 0.15f }, { 0.925f, 0.05f }, { 1.0f, 0.0f } };
	static shrub_leaf_t kept;

	return make_shrub_leaf(&kept, rim, 11, 4, 0.032f, NULL, 0, 0.42f, 0.055f);
}

// A hawthorn's leaf: a wedge at its stalk, then two deep pointed lobes each
// side and a smaller one, a few teeth on their ends
static const leaf_outline_t *hawthorn_leaf(void)
{
	static const float rim[][2] = { { 0.0f, 0.0f }, { 0.12f, 0.035f }, { 0.25f, 0.13f }, { 0.36f, 0.28f }, { 0.47f, 0.385f }, { 0.535f, 0.31f }, { 0.525f, 0.15f },
		{ 0.61f, 0.215f }, { 0.735f, 0.315f }, { 0.77f, 0.21f }, { 0.755f, 0.115f }, { 0.86f, 0.17f }, { 0.91f, 0.11f }, { 0.93f, 0.05f }, { 1.0f, 0.0f } };
	static const float veins[][3] = { { 0.16f, 0.46f, 0.34f }, { 0.42f, 0.72f, 0.275f }, { 0.64f, 0.86f, 0.14f } };
	static shrub_leaf_t kept;

	return make_shrub_leaf(&kept, rim, 15, 2, 0.022f, veins, 3, 0.385f, 0.0f);
}

// A hazel's twig: a hairy brown shoot and others off it by turns each side;
// large round soft leaves, by turns too, held flat, over one another
static void draw_hazel_twig(canvas_t *canvas, random_t *random)
{
	oval_leaf_paint_t leaf = {
		.blade = { 0.285f, 0.425f, 0.145f }, .midrib = { 0.54f, 0.66f, 0.34f }, .rim = { 0.27f, 0.39f, 0.13f },
		.young = { 0.43f, 0.55f, 0.19f }, .under = { 0.42f, 0.53f, 0.30f }, .mottle = 0.22f, .pointed = 1.0f, .veins = 0.6f,
		.widest = 0.5f, .slender = 1.0f, .smooth = 0.5f, .matte = 0.85f, .stalk = 0.11f, .net = 0.3f, .outline = hazel_leaf(), .pleats = 8.0f,
	};
	paint_t stem = { .dark = { 0.29f, 0.20f, 0.12f }, .light = { 0.56f, 0.43f, 0.28f }, .tip = { 0.52f, 0.44f, 0.25f }, .tip_from = 0.5f,
		.rough = 0.35f, .bumps = 0.3f };
	canvas_t wood = *canvas;
	const int side_count = 5;
	float foot_y = canvas->tall - 0.02f;
	float leaf_size = random_range(random, 0.40f, 0.43f);
	float main_length = foot_y - leaf_size * 0.75f;
	float main_bend = random_range(random, 0.1f, 0.25f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	oak_shoot_t main_shoot = grow_oak_shoot(random, 0.5f, foot_y, -main_bend * 0.5f, main_length, main_bend);

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < side_count; i++)
	{
		float along = mixf(0.08f, 0.72f, (float)i / (float)(side_count - 1)) + random_range(random, -0.02f, 0.02f);
		float side = i % 2 == 0 ? first_side : -first_side;
		float length = mixf(0.55f, 0.26f, along) * random_range(random, 0.92f, 1.08f);
		oak_shoot_t shoot;
		float x;
		float y;

		oak_shoot_point(&main_shoot, along, &x, &y);
		shoot = grow_oak_shoot(random, x, y, main_bend * (along - 0.5f) + side * random_range(random, 0.7f, 0.9f), length, -side * random_range(random, 0.3f, 0.5f));
		draw_linden_shoot(canvas, &wood, random, &shoot, 0.0085f, 0.004f, i < 2 ? 4 : 3, 0.3f, leaf_size * 0.9f, 0.37f, 0.8f, &stem, &leaf);
	}
	draw_linden_shoot(canvas, &wood, random, &main_shoot, 0.014f, 0.005f, 7, 0.2f, leaf_size, 0.37f, 0.8f, &stem, &leaf);
	flush_oval_leaves(canvas, &wood);
	free(wood.pixels);
}

// The flowers, those facing away first
static void draw_shrub_flowers(canvas_t *canvas, random_t *random, const cherry_flower_t *flowers, int count, float stalk_radius)
{
	paint_t stalk = { .dark = { 0.24f, 0.33f, 0.11f }, .light = { 0.44f, 0.55f, 0.22f }, .tip_from = 1.0f, .rough = 0.1f };

	for (int i = 0; i < count; i++)
	{
		draw_curve(canvas, flowers[i].foot_x, flowers[i].foot_y, 0.5f * (flowers[i].foot_x + flowers[i].x), 0.5f * (flowers[i].foot_y + flowers[i].y) - 0.01f, flowers[i].x, flowers[i].y,
			stalk_radius, stalk_radius * 0.85f, &stalk);
	}
	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 0; i < count; i++)
		{
			if ((flowers[i].tilt > 1.2f) == (pass == 0))
			{
				draw_cherry_flower(canvas, random, &flowers[i]);
			}
		}
	}
}

// A hawthorn's twig: a grey thorny shoot and short ones off it by turns
// each side, small lobed shining leaves crowded on them; flowers: at the
// side shoots' ends flat bunches of white flowers, their stamens' ends pink
static void draw_hawthorn_twig(canvas_t *canvas, random_t *random, bool with_flowers)
{
	static const flower_look_t white = { .pale = { 0.965f, 0.96f, 0.93f }, .deep = { 0.93f, 0.90f, 0.88f }, .foot = { 0.80f, 0.84f, 0.66f }, .thread = { 0.93f, 0.93f, 0.84f },
		.anther = { 0.80f, 0.36f, 0.42f }, .heart = { 0.62f, 0.68f, 0.34f }, .wide = 1.18f, .heart_size = 1.5f, .stamens = 15 };
	enum { SIDES = 8, BUNCH = 16, MOST_FLOWERS = SIDES * BUNCH + BUNCH };
	oval_leaf_paint_t leaf = {
		.blade = { 0.215f, 0.37f, 0.105f }, .midrib = { 0.47f, 0.58f, 0.28f }, .rim = { 0.17f, 0.30f, 0.085f },
		.young = { 0.37f, 0.51f, 0.15f }, .under = { 0.37f, 0.48f, 0.26f }, .mottle = 0.2f, .pointed = 1.0f, .veins = 0.55f,
		.widest = 0.55f, .slender = 1.0f, .smooth = 0.7f, .matte = 0.3f, .stalk = 0.16f, .net = 0.12f, .outline = hawthorn_leaf(),
	};
	paint_t stem = { .dark = { 0.25f, 0.21f, 0.17f }, .light = { 0.53f, 0.47f, 0.39f }, .tip = { 0.45f, 0.30f, 0.20f }, .tip_from = 0.55f,
		.rough = 0.4f, .bumps = 0.4f };
	canvas_t wood = *canvas;
	cherry_flower_t flowers[MOST_FLOWERS];
	int flower_count = 0;
	float foot_y = canvas->tall - 0.02f;
	float leaf_size = random_range(random, 0.265f, 0.285f);
	float main_length = foot_y - leaf_size * 0.9f;
	float main_bend = random_range(random, 0.1f, 0.22f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	oak_shoot_t main_shoot = grow_oak_shoot(random, 0.5f, foot_y, -main_bend * 0.5f, main_length, main_bend);

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < SIDES; i++)
	{
		float along = mixf(0.06f, 0.82f, (float)i / (float)(SIDES - 1)) + random_range(random, -0.02f, 0.02f);
		float side = i % 2 == 0 ? first_side : -first_side;
		float length = mixf(0.50f, 0.20f, along) * random_range(random, 0.85f, 1.1f);
		oak_shoot_t shoot;
		float x;
		float y;

		oak_shoot_point(&main_shoot, along, &x, &y);
		// (a thorn beside it)
		{
			float way = main_bend * (along - 0.5f) - side * random_range(random, 0.9f, 1.3f);

			draw_segment(&wood, x, y, 0.007f, x + sinf(way) * 0.075f, y - cosf(way) * 0.075f, 0.0012f, 0.0f, 1.0f, &stem);
		}
		shoot = grow_oak_shoot(random, x, y, main_bend * (along - 0.5f) + side * random_range(random, 0.72f, 0.95f), length, -side * random_range(random, 0.3f, 0.55f));
		draw_linden_shoot(canvas, &wood, random, &shoot, 0.0085f, 0.004f, i < 3 ? 7 : 5, 0.18f, leaf_size * 0.95f, 0.33f, 0.55f, &stem, &leaf);
		if (with_flowers && (i != 1))
		{
			float middle_x;
			float middle_y;
			float foot_x;
			float foot_y_there;
			int first = flower_count;

			oak_shoot_point(&shoot, 0.95f, &middle_x, &middle_y);
			oak_shoot_point(&shoot, 0.72f, &foot_x, &foot_y_there);
			middle_x = clampf(middle_x, 0.19f, 0.81f);
			middle_y = fmaxf(middle_y, 0.19f);
			for (int attempt = 0; attempt < 400 && flower_count - first < BUNCH; attempt++)
			{
				float turn = random_range(random, 0.0f, 2.0f * PI_F);
				float off = sqrtf(random_float(random)) * 0.125f;
				cherry_flower_t flower = { .x = middle_x + sinf(turn) * off, .y = middle_y - cosf(turn) * off * 0.8f, .size = random_range(random, 0.047f, 0.056f),
					.to = turn, .tilt = random_range(random, 0.05f, 0.3f) + off * 5.0f, .cup = random_range(random, 0.15f, 0.45f), .spin = random_range(random, 0.0f, 6.28f),
					.deep = random_range(random, 0.0f, 0.35f), .foot_x = foot_x, .foot_y = foot_y_there, .seed = random_float(random), .look = &white };
				bool clear = true;

				for (int n = first; n < flower_count && clear; n++)
				{
					clear = hypotf(flower.x - flowers[n].x, flower.y - flowers[n].y) > 0.058f;
				}
				if (clear)
				{
					flowers[flower_count++] = flower;
				}
			}
		}
	}
	draw_linden_shoot(canvas, &wood, random, &main_shoot, 0.016f, 0.005f, 13, 0.1f, leaf_size, 0.33f, 0.5f, &stem, &leaf);
	flush_oval_leaves(canvas, &wood);
	draw_shrub_flowers(canvas, random, flowers, flower_count, 0.0032f);
	free(wood.pixels);
}

// A rose's leaf: a stalk, leaflets in pairs along it and one at its end,
// each an egg, sharply toothed
static void draw_rose_leaf(canvas_t *canvas, canvas_t *wood, random_t *random, float x, float y, float angle, float length, const paint_t *stalk, const oval_leaf_paint_t *leaf)
{
	const int pairs = random_float(random) < 0.5f ? 3 : 2;
	float bend = random_range(random, -0.3f, 0.3f);
	float px = x;
	float py = y;
	float shade = random_range(random, 0.9f, 1.08f);
	float young = random_float(random) < 0.2f ? random_range(random, 0.5f, 0.9f) : random_range(random, 0.0f, 0.3f);
	const int pieces = 12;

	for (int i = 1; i <= pieces; i++)
	{
		float along = (float)i / (float)pieces;
		float way = angle + bend * along;
		float nx = px + sinf(way) * length * 0.66f / (float)pieces;
		float ny = py - cosf(way) * length * 0.66f / (float)pieces;

		draw_segment(wood, px, py, 0.0042f, nx, ny, 0.0042f, 0.5f, 0.5f, stalk);
		px = nx;
		py = ny;
		for (int pair = 0; pair < pairs; pair++)
		{
			if (i == (int)lroundf(mixf(0.36f, 0.84f, pairs > 1 ? (float)pair / (float)(pairs - 1) : 0.5f) * (float)pieces))
			{
				for (int side = -1; side <= 1; side += 2)
				{
					float size = length * 0.37f * random_range(random, 0.92f, 1.08f) * (pair == 0 ? 0.85f : 1.0f);

					queue_oval_leaf(canvas, px, py, way + (float)side * random_range(random, 0.95f, 1.2f), size, size * 0.30f, (float)side * random_range(random, -0.2f, 0.05f),
						random_range(random, 0.85f, 1.0f), young, shade * random_range(random, 0.95f, 1.05f), 0.0f, leaf, 0.0f);
				}
			}
		}
	}
	queue_oval_leaf(canvas, px, py, angle + bend, length * 0.42f, length * 0.42f * 0.31f, random_range(random, -0.15f, 0.15f), 1.0f, young, shade, 0.0f, leaf, 0.0f);
}

// A dog rose's twig: a long arching green shoot, red on its sunny side,
// hooked prickles on it; its leaves of five or seven leaflets by turns each
// side; flowers: wide pale pink ones, heart shaped petals, white in the
// middle round many yellow stamens, on short stalks along it
static void draw_dog_rose_twig(canvas_t *canvas, random_t *random, bool with_flowers)
{
	static const flower_look_t pink = { .pale = { 0.975f, 0.80f, 0.855f }, .deep = { 0.93f, 0.56f, 0.68f }, .foot = { 0.975f, 0.95f, 0.90f }, .thread = { 0.92f, 0.82f, 0.36f },
		.anther = { 0.93f, 0.70f, 0.16f }, .heart = { 0.72f, 0.74f, 0.30f }, .wide = 1.34f, .heart_size = 1.5f, .stamens = 44 };
	enum { LEAVES = 14, MOST_FLOWERS = 6 };
	oval_leaf_paint_t leaf = {
		.blade = { 0.235f, 0.385f, 0.135f }, .midrib = { 0.48f, 0.60f, 0.30f }, .rim = { 0.20f, 0.33f, 0.11f },
		.young = { 0.41f, 0.52f, 0.18f }, .under = { 0.40f, 0.51f, 0.31f }, .mottle = 0.18f, .pointed = 1.0f, .veins = 0.5f,
		.widest = 0.48f, .slender = 1.0f, .smooth = 0.7f, .matte = 0.5f, .stalk = 0.03f, .net = 0.08f, .teeth = 22.0f, .teeth_depth = 0.11f,
	};
	paint_t stem = { .dark = { 0.27f, 0.25f, 0.10f }, .light = { 0.52f, 0.54f, 0.24f }, .tip = { 0.50f, 0.34f, 0.20f }, .tip_from = 0.5f, .foot = { 0.40f, 0.26f, 0.16f }, .foot_to = 0.4f,
		.rough = 0.2f, .bumps = 0.15f };
	paint_t prickle = { .dark = { 0.42f, 0.20f, 0.13f }, .light = { 0.72f, 0.48f, 0.34f }, .tip_from = 1.0f };
	canvas_t wood = *canvas;
	cherry_flower_t flowers[MOST_FLOWERS];
	int flower_count = 0;
	float foot_y = canvas->tall - 0.02f;
	float leaf_size = random_range(random, 0.50f, 0.54f);
	float main_length = foot_y - 0.30f;
	float main_bend = random_range(random, 0.25f, 0.45f) * (random_float(random) < 0.5f ? -1.0f : 1.0f);
	float first_side = random_float(random) < 0.5f ? -1.0f : 1.0f;
	oak_shoot_t shoot = grow_oak_shoot(random, 0.5f, foot_y, -main_bend * 0.5f, main_length, main_bend);

	wood.pixels = calloc((size_t)canvas->width * (size_t)canvas->height * 4, sizeof(float));
	if (wood.pixels == NULL)
	{
		return;
	}
	for (int i = 0; i < OAK_PIECES; i++)
	{
		draw_curve(&wood, shoot.x[i], shoot.y[i], 0.5f * (shoot.x[i] + shoot.x[i + 1]), 0.5f * (shoot.y[i] + shoot.y[i + 1]), shoot.x[i + 1], shoot.y[i + 1],
			mixf(0.013f, 0.0055f, (float)i / (float)OAK_PIECES), mixf(0.013f, 0.0055f, (float)(i + 1) / (float)OAK_PIECES), &stem);
	}
	for (int i = 0; i < 11; i++)
	{
		float along = mixf(0.03f, 0.85f, random_float(random));
		float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
		float way = shoot.angle + shoot.bend * along + side * 1.9f;
		float x;
		float y;

		oak_shoot_point(&shoot, along, &x, &y);
		draw_segment(&wood, x, y, 0.012f, x + sinf(way) * 0.030f, y - cosf(way) * 0.030f, 0.0015f, 0.0f, 1.0f, &prickle);
	}
	for (int i = 0; i <= LEAVES; i++)
	{
		float along = mixf(0.03f, 1.0f, (float)i / (float)LEAVES);
		float side = i % 2 == 0 ? first_side : -first_side;
		float way = shoot.angle + shoot.bend * along;
		float angle = way + (i == LEAVES ? 0.1f * side : side * random_range(random, 0.75f, 1.05f) * mixf(1.0f, 0.7f, along));
		float size = leaf_size * random_range(random, 0.9f, 1.08f) * mixf(1.0f, 0.75f, along * along);
		float x;
		float y;

		oak_shoot_point(&shoot, along, &x, &y);
		for (int turn = 0; turn < 12 && (x + sinf(angle) * size < 0.06f || x + sinf(angle) * size > 0.94f || y - cosf(angle) * size < 0.03f); turn++)
		{
			angle = mixf(angle, 0.0f, 0.07f);
			size *= 0.96f;
		}
		draw_rose_leaf(canvas, &wood, random, x, y, angle, size, &stem, &leaf);
	}
	flush_oval_leaves(canvas, &wood);
	for (int attempt = 0; with_flowers && attempt < 400 && flower_count < MOST_FLOWERS; attempt++)
	{
		float along = random_range(random, 0.14f, 1.0f);
		float side = random_float(random) < 0.5f ? -1.0f : 1.0f;
		float leave = shoot.angle + shoot.bend * along + side * random_range(random, 0.5f, 1.2f);
		float stalk = random_range(random, 0.12f, 0.24f);
		cherry_flower_t flower = { .size = random_range(random, 0.128f, 0.15f), .to = leave, .tilt = random_range(random, 0.1f, 0.75f), .cup = random_range(random, 0.10f, 0.35f),
			.spin = random_range(random, 0.0f, 6.28f), .deep = random_range(random, 0.0f, 0.45f), .seed = random_float(random), .look = &pink };
		bool clear;

		oak_shoot_point(&shoot, along, &flower.foot_x, &flower.foot_y);
		flower.x = flower.foot_x + sinf(leave) * stalk;
		flower.y = flower.foot_y - cosf(leave) * stalk;
		clear = flower.x > flower.size + 0.02f && flower.x < 0.98f - flower.size && flower.y > flower.size + 0.02f;
		for (int n = 0; n < flower_count && clear; n++)
		{
			clear = hypotf(flower.x - flowers[n].x, flower.y - flowers[n].y) > 0.27f;
		}
		if (clear)
		{
			flowers[flower_count++] = flower;
		}
	}
	draw_shrub_flowers(canvas, random, flowers, flower_count, 0.0065f);
	free(wood.pixels);
}

int main(int argument_count, char **arguments)
{
	int width = 640;
	uint32_t seed = 1;
	const char *kind = NULL;
	const char *path = NULL;
	canvas_t canvas;
	random_t random;

	for (int i = 1; i < argument_count; i++)
	{
		if (strcmp(arguments[i], "--width") == 0 && i + 1 < argument_count)
		{
			width = atoi(arguments[++i]);
		}
		else if (strcmp(arguments[i], "--seed") == 0 && i + 1 < argument_count)
		{
			seed = (uint32_t)strtoul(arguments[++i], NULL, 10);
		}
		else if (kind == NULL)
		{
			kind = arguments[i];
		}
		else if (path == NULL)
		{
			path = arguments[i];
		}
	}
	if (kind == NULL || path == NULL || width < 16 || width > 4096)
	{
		fprintf(stderr, "Usage: potop_twig [--width W] [--seed N] pine|pine_brush|pine_rosette|pine_needles|spruce|norway_spruce|spruce_bough|juniper|juniper_spread|juniper_awl|bald_cypress|thuja|cranberry|cranberry_leaves|blueberry_leaves|berry_skin|blueberry_skin|fern|fern_lobed|corn_leaf|corn_cob|corn_ear|corn_tassel|tomato_leaf|tomato_skin|tomato_skin_orange|tomato_skin_green|cabbage_leaf|cabbage_heart|cotton_leaf|cotton_leaf_old|cotton_lint|cotton_bur|cotton_boll_green|stump_end|stump_end_rotten|wood_rotten|rudbeckia_head|rudbeckia_under|rudbeckia_leaf|yarrow_head|yarrow_under|yarrow_leaf|valerian_head|valerian_under|valerian_leaf|henbane_flower|henbane_under|henbane_leaf|belladonna_flower|belladonna_under|belladonna_leaf|belladonna_berry|mullein_flower|mullein_under|mullein_leaf|cattail_leaf|cattail_spike|cattail_male|water_lily_flower|water_lily_under|water_lily_pad|lotus_flower|lotus_under|lotus_leaf|reed_leaf|reed_plume|horsetail_branch|yellow_flag_flower|yellow_flag_under|yellow_flag_leaf|sedge_leaf|sedge_spikes|echinacea_head|echinacea_under|poppy_flower|poppy_under|poppy_leaf|cornflower_head|cornflower_under|cornflower_leaf|nettle_leaf|nettle_flowers|plantain_leaf|plantain_spike|ramsons_leaf|ramsons_head|ramsons_head_under|wood_anemone_flower|wood_anemone_flower_under|wood_anemone_leaf|snowdrop_flower|snowdrop_leaf|violet_flower|violet_flower_under|violet_leaf|crocus_flower|crocus_flower_under|crocus_leaf|lily_of_the_valley_bells|lily_of_the_valley_leaf|buttercup_flower|buttercup_flower_under|buttercup_leaf|marsh_marigold_flower|marsh_marigold_flower_under|marsh_marigold_leaf|foxglove_flower|foxglove_flower_under|foxglove_leaf|fireweed_flower|fireweed_flower_under|fireweed_leaf|fireweed_buds|wild_carrot_head|wild_carrot_head_under|wild_carrot_leaf|daisy_head|daisy_under|chicory_head|chicory_under|campanula_flower|campanula_under|celandine_flower|celandine_under|celandine_leaf|clover_leaf|clover_white|clover_red|burdock_head|burdock_under|burdock_leaf|thistle_head|thistle_under|thistle_leaf|cactus_spines|barrel_spines|cholla_spines|beech|oak|chestnut|linden|poplar|hornbeam|hazel|hawthorn|hawthorn_flowers|dog_rose|dog_rose_flowers|maple|birch|cherry_leaves|cherry_flowers|dandelion_flower|dandelion_under|dandelion_leaf|tall_grass_1|tall_grass_2|tall_grass_3|tall_grass_4|grass_fescue|grass_reed|fern_frond|fern_slender|mugwort|mugwort_leaf|mugwort_flowers|creosote|creosote_leaf|creosote_bloom|sagebrush_leaf|sagebrush_bloom|bunchgrass_leaf|bunchgrass_head|agave_leaf|agave_flowers|yucca_leaf|yucca_flowers|ocotillo_leaves|ocotillo_flowers|date_palm_frond|date_palm_frond_dead|date_palm_frond_yellow|date_cluster|cactus_fruit|opuntia_cactus_flower|opuntia_cactus_under|saguaro_cactus_flower|saguaro_cactus_under|barrel_cactus_flower|barrel_cactus_under|hedgehog_cactus_flower|hedgehog_cactus_under OUT.png\n");
		return 1;
	}
	// (as tall as the kind's twig is: the pine's branch tip square,
	// the juniper's twig twice as tall as wide)
	canvas.tall = find_wild_picture(kind) != NULL ? find_wild_picture(kind)->tall : strcmp(kind, "tall_grass_3") == 0 ? 1.0f : strcmp(kind, "tall_grass_4") == 0 ? 1672.0f / 941.0f : strncmp(kind, "tall_grass_", 11) == 0 ? 1.5f : strncmp(kind, "grass_", 6) == 0 ? 1.5f : strcmp(kind, "fern_frond") == 0 || strcmp(kind, "fern_slender") == 0 ? 2.0f : strcmp(kind, "dandelion_leaf") == 0 ? 1.5f : strncmp(kind, "sunflower", 9) == 0 || strncmp(kind, "dandelion", 9) == 0 || strncmp(kind, "mugwort", 7) == 0 ? 1.0f : strcmp(kind, "cactus_fruit") == 0 ? 1.4f : strstr(kind, "cactus") != NULL || strcmp(kind, "barrel_spines") == 0 ? 1.0f : strcmp(kind, "burdock_leaf") == 0 ? 1.3f : strcmp(kind, "thistle_leaf") == 0 ? 2.6f : strncmp(kind, "burdock", 7) == 0 || strncmp(kind, "thistle", 7) == 0 ? 1.0f : strcmp(kind, "celandine_leaf") == 0 ? 1.6f : strcmp(kind, "clover_leaf") == 0 ? 1.8f : strncmp(kind, "campanula", 9) == 0 || strncmp(kind, "celandine", 9) == 0 || strncmp(kind, "clover", 6) == 0 ? 1.0f : strcmp(kind, "nettle_flowers") == 0 ? 1.6f : strcmp(kind, "nettle_leaf") == 0 ? 1.7f : strcmp(kind, "plantain_leaf") == 0 ? 2.0f : strcmp(kind, "ramsons_leaf") == 0 ? 2.7f : strncmp(kind, "ramsons", 7) == 0 ? 1.0f : strcmp(kind, "plantain_spike") == 0 ? 6.0f : strcmp(kind, "poppy_leaf") == 0 ? 2.4f : strcmp(kind, "cornflower_leaf") == 0 ? 5.0f : strncmp(kind, "poppy", 5) == 0 || strncmp(kind, "cornflower", 10) == 0 ? 1.0f : strcmp(kind, "sedge_leaf") == 0 ? 10.0f : strcmp(kind, "sedge_spikes") == 0 ? 3.0f : strcmp(kind, "yellow_flag_leaf") == 0 ? 10.0f : strncmp(kind, "yellow_flag", 11) == 0 ? 1.0f : strcmp(kind, "horsetail_branch") == 0 ? 8.0f : strcmp(kind, "reed_leaf") == 0 ? 10.0f : strcmp(kind, "reed_plume") == 0 ? 2.2f : strncmp(kind, "lotus", 5) == 0 || strncmp(kind, "water_lily", 10) == 0 ? 1.0f : strcmp(kind, "cattail_leaf") == 0 ? 10.0f : strcmp(kind, "cattail_spike") == 0 ? 2.0f : strcmp(kind, "cattail_male") == 0 ? 5.0f : strcmp(kind, "mullein_leaf") == 0 ? 2.2f : strncmp(kind, "mullein", 7) == 0 ? 1.0f : strcmp(kind, "belladonna_berry") == 0 ? 0.5f : strcmp(kind, "belladonna_leaf") == 0 ? 2.0f : strncmp(kind, "belladonna", 10) == 0 ? 1.0f
		: strcmp(kind, "date_palm_frond") == 0 || strcmp(kind, "date_palm_frond_dead") == 0 || strcmp(kind, "date_palm_frond_yellow") == 0 ? 3.2f : strcmp(kind, "date_cluster") == 0 ? 1.4f : strcmp(kind, "ocotillo_leaves") == 0 ? 3.0f : strcmp(kind, "ocotillo_flowers") == 0 ? 1.3f : strcmp(kind, "yucca_leaf") == 0 ? 9.0f : strcmp(kind, "yucca_flowers") == 0 ? 0.8f : strcmp(kind, "agave_leaf") == 0 ? 4.2f : strcmp(kind, "agave_flowers") == 0 ? 0.8f : strcmp(kind, "bunchgrass_leaf") == 0 ? 30.0f : strcmp(kind, "bunchgrass_head") == 0 ? 2.2f : strcmp(kind, "sagebrush_leaf") == 0 || strcmp(kind, "sagebrush_bloom") == 0 ? 1.3f : strcmp(kind, "creosote_leaf") == 0 || strcmp(kind, "creosote_bloom") == 0 ? 1.0f : strcmp(kind, "henbane_leaf") == 0 ? 1.8f : strncmp(kind, "henbane", 7) == 0 ? 1.0f : strcmp(kind, "valerian_leaf") == 0 ? 2.0f : strncmp(kind, "valerian", 8) == 0 ? 1.0f : strcmp(kind, "yarrow_leaf") == 0 ? 3.5f : strncmp(kind, "yarrow", 6) == 0 ? 1.0f : strcmp(kind, "rudbeckia_leaf") == 0 ? 2.2f : strncmp(kind, "rudbeckia", 9) == 0 || strncmp(kind, "echinacea", 9) == 0 || strncmp(kind, "daisy", 5) == 0 || strncmp(kind, "chicory", 7) == 0 ? 1.0f : strncmp(kind, "stump_end", 9) == 0 || strcmp(kind, "wood_rotten") == 0 || strncmp(kind, "cotton_leaf", 11) == 0 || strcmp(kind, "cotton_lint") == 0 || strcmp(kind, "cotton_bur") == 0 ? 1.0f : strcmp(kind, "cotton_boll_green") == 0 ? 0.5f : strncmp(kind, "cabbage_", 8) == 0 ? 1.25f : strcmp(kind, "corn_leaf") == 0 ? 6.0f : strcmp(kind, "corn_cob") == 0 || strcmp(kind, "corn_ear") == 0 ? 3.0f : strcmp(kind, "corn_tassel") == 0 ? 1.5f : strcmp(kind, "tomato_leaf") == 0 ? 1.6f : strcmp(kind, "pine") == 0 ? 1.75f : (strcmp(kind, "pine_needles") == 0 ? 4.5f : (strcmp(kind, "berry_skin") == 0 || strcmp(kind, "blueberry_skin") == 0 || strncmp(kind, "tomato_skin", 11) == 0 ? 0.5f : 2.0f));
	canvas.width = width * SUPERSAMPLE;
	canvas.height = (int)lroundf((float)width * canvas.tall) * SUPERSAMPLE;
	canvas.scale = (float)canvas.width;
	canvas.fit = 1.0f;
	canvas.foot_x = 0.5f;
	canvas.foot_y = canvas.tall;
	canvas.pixels = calloc((size_t)canvas.width * (size_t)canvas.height * 4, sizeof(float));
	canvas.depth = NULL;
	if (canvas.pixels == NULL)
	{
		fprintf(stderr, "potop_twig: out of memory\n");
		return 1;
	}
	random.state = (uint64_t)seed * 0x9E3779B97F4A7C15ull + 1u;
	if (strcmp(kind, "pine") == 0)
	{
		draw_pine(&canvas, &random);
	}
	else if (strcmp(kind, "juniper") == 0)
	{
		draw_juniper(&canvas, &random);
	}
	else if (strcmp(kind, "pine_brush") == 0)
	{
		draw_pine_brush(&canvas, &random);
	}
	else if (strcmp(kind, "pine_rosette") == 0)
	{
		draw_pine_rosette(&canvas, &random);
	}
	else if (strcmp(kind, "pine_needles") == 0)
	{
		draw_pine_needles(&canvas, &random);
	}
	else if (strcmp(kind, "norway_spruce") == 0)
	{
		draw_norway_spruce(&canvas, &random);
	}
	else if (strcmp(kind, "spruce_bough") == 0)
	{
		draw_spruce_bough(&canvas, &random);
	}
	else if (strcmp(kind, "spruce") == 0)
	{
		draw_spruce(&canvas, &random);
	}
	else if (strcmp(kind, "cranberry") == 0 || strcmp(kind, "cranberry_leaves") == 0)
	{
		draw_cranberry(&canvas, &random, strcmp(kind, "cranberry") == 0);
	}
	else if (strcmp(kind, "blueberry_leaves") == 0)
	{
		draw_blueberry_leaves(&canvas, &random);
	}
	else if (strcmp(kind, "bald_cypress") == 0)
	{
		draw_bald_cypress(&canvas, &random);
	}
	else if (strcmp(kind, "sunflower_head") == 0)
	{
		draw_sunflower_head(&canvas, &random);
	}
	else if (strcmp(kind, "sunflower_under") == 0)
	{
		draw_sunflower_under(&canvas, &random);
	}
	else if (strcmp(kind, "sunflower_leaf") == 0)
	{
		draw_sunflower_leaf(&canvas, &random);
	}
	else if (strcmp(kind, "cherry_leaves") == 0)
	{
		draw_cherry_leaf_twig(&canvas, &random);
	}
	else if (strcmp(kind, "cherry_flowers") == 0)
	{
		draw_cherry_flower_twig(&canvas, &random);
	}
	else if (strcmp(kind, "dandelion_flower") == 0)
	{
		draw_dandelion_flower(&canvas, &random);
	}
	else if (strcmp(kind, "dandelion_under") == 0)
	{
		draw_dandelion_under(&canvas, &random);
	}
	else if (strcmp(kind, "tall_grass_1") == 0)
	{
		draw_broad_blade(&canvas, &random, &TALL_GRASS_1);
	}
	else if (strcmp(kind, "tall_grass_2") == 0)
	{
		draw_broad_blade(&canvas, &random, &TALL_GRASS_2);
	}
	else if (strcmp(kind, "tall_grass_3") == 0)
	{
		draw_broad_blade(&canvas, &random, &TALL_GRASS_3);
	}
	else if (strcmp(kind, "tall_grass_4") == 0)
	{
		draw_broad_blade(&canvas, &random, &TALL_GRASS_4);
	}
	else if (strcmp(kind, "grass_fescue") == 0)
	{
		draw_tall_grass(&canvas, &random, &GRASS_FESCUE);
	}
	else if (strcmp(kind, "grass_reed") == 0)
	{
		draw_tall_grass(&canvas, &random, &GRASS_REED);
	}
	else if (strcmp(kind, "fern_frond") == 0)
	{
		draw_frond(&canvas, &random, &FROND_BROAD);
	}
	else if (strcmp(kind, "fern_slender") == 0)
	{
		draw_frond(&canvas, &random, &FROND_SLENDER);
	}
	else if (strcmp(kind, "mugwort_leaf") == 0)
	{
		draw_mugwort_single(&canvas, &random);
	}
	else if (strcmp(kind, "mugwort_flowers") == 0)
	{
		draw_mugwort_flowers(&canvas, &random);
	}
	else if (strcmp(kind, "mugwort") == 0)
	{
		draw_mugwort_sprig(&canvas, &random);
	}
	else if (strcmp(kind, "dandelion_leaf") == 0)
	{
		draw_dandelion_leaf(&canvas, &random);
	}
	else if (strcmp(kind, "willow") == 0)
	{
		draw_willow_twig(&canvas, &random);
	}
	else if (strcmp(kind, "thuja_fan") == 0)
	{
		draw_thuja_fans(&canvas, &random);
	}
	else if (strcmp(kind, "thuja") == 0)
	{
		if (!draw_thuja(&canvas, &random))
		{
			fprintf(stderr, "potop_twig: out of memory\n");
			free(canvas.pixels);
			return 1;
		}
	}
	else if (strcmp(kind, "juniper_spread") == 0 || strcmp(kind, "juniper_awl") == 0)
	{
		draw_juniper_spread(&canvas, &random, strcmp(kind, "juniper_awl") == 0);
	}
	else if (strcmp(kind, "berry_skin") == 0)
	{
		draw_berry_skin(&canvas, &random);
	}
	else if (strcmp(kind, "blueberry_skin") == 0)
	{
		draw_blueberry_skin(&canvas, &random);
	}
	else if (strcmp(kind, "fern") == 0)
	{
		draw_fern_broad(&canvas, &random);
	}
	else if (strcmp(kind, "fern_lobed") == 0)
	{
		draw_fern_narrow(&canvas, &random);
	}
	else if (strcmp(kind, "corn_leaf") == 0)
	{
		draw_corn_leaf(&canvas, &random);
	}
	else if (strcmp(kind, "corn_cob") == 0)
	{
		draw_corn_cob(&canvas, &random, false);
	}
	else if (strcmp(kind, "corn_ear") == 0)
	{
		draw_corn_cob(&canvas, &random, true);
	}
	else if (strcmp(kind, "tomato_skin") == 0 || strcmp(kind, "tomato_skin_orange") == 0 || strcmp(kind, "tomato_skin_green") == 0)
	{
		draw_tomato_skin(&canvas, &random, strcmp(kind, "tomato_skin") == 0 ? 1.0f : (strcmp(kind, "tomato_skin_orange") == 0 ? 0.5f : 0.0f));
	}
	else if (strcmp(kind, "stump_end") == 0 || strcmp(kind, "stump_end_rotten") == 0 || strcmp(kind, "wood_rotten") == 0)
	{
		draw_stump_wood(&canvas, &random, strcmp(kind, "stump_end") == 0 ? 0 : (strcmp(kind, "stump_end_rotten") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "cotton_lint") == 0 || strcmp(kind, "cotton_bur") == 0 || strcmp(kind, "cotton_boll_green") == 0)
	{
		draw_cotton_boll(&canvas, &random, strcmp(kind, "cotton_lint") == 0 ? 0 : (strcmp(kind, "cotton_bur") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "cotton_leaf") == 0 || strcmp(kind, "cotton_leaf_old") == 0)
	{
		draw_cotton_leaf(&canvas, &random, strcmp(kind, "cotton_leaf_old") == 0);
	}
	else if (strcmp(kind, "cabbage_leaf") == 0 || strcmp(kind, "cabbage_heart") == 0)
	{
		draw_cabbage_leaf(&canvas, &random, strcmp(kind, "cabbage_heart") == 0);
	}
	else if (strcmp(kind, "tomato_leaf") == 0)
	{
		draw_tomato_leaf(&canvas, &random);
	}
	else if (strcmp(kind, "corn_tassel") == 0)
	{
		draw_corn_tassel(&canvas, &random);
	}
	else if (strcmp(kind, "yarrow_head") == 0 || strcmp(kind, "yarrow_under") == 0 || strcmp(kind, "yarrow_leaf") == 0)
	{
		draw_yarrow(&canvas, &random, strcmp(kind, "yarrow_head") == 0 ? 0 : (strcmp(kind, "yarrow_under") == 0 ? 1 : 2), false);
	}
	else if (strcmp(kind, "henbane_flower") == 0 || strcmp(kind, "henbane_under") == 0 || strcmp(kind, "henbane_leaf") == 0)
	{
		draw_henbane(&canvas, &random, strcmp(kind, "henbane_flower") == 0 ? 0 : (strcmp(kind, "henbane_under") == 0 ? 1 : 2), false);
	}
	else if (strcmp(kind, "belladonna_flower") == 0 || strcmp(kind, "belladonna_under") == 0 || strcmp(kind, "belladonna_leaf") == 0)
	{
		draw_henbane(&canvas, &random, strcmp(kind, "belladonna_flower") == 0 ? 0 : (strcmp(kind, "belladonna_under") == 0 ? 1 : 2), true);
	}
	else if (strcmp(kind, "campanula_flower") == 0 || strcmp(kind, "campanula_under") == 0 || strcmp(kind, "celandine_flower") == 0 || strcmp(kind, "celandine_under") == 0 || strcmp(kind, "celandine_leaf") == 0 || strcmp(kind, "clover_leaf") == 0 || strcmp(kind, "clover_white") == 0 || strcmp(kind, "clover_red") == 0)
	{
		draw_meadow_small(&canvas, &random, strcmp(kind, "campanula_flower") == 0 ? 0 : strcmp(kind, "campanula_under") == 0 ? 1 : strcmp(kind, "celandine_flower") == 0 ? 2 : strcmp(kind, "celandine_under") == 0 ? 3 : strcmp(kind, "celandine_leaf") == 0 ? 4 : strcmp(kind, "clover_leaf") == 0 ? 5 : strcmp(kind, "clover_white") == 0 ? 6 : 7);
	}
	else if (strncmp(kind, "burdock_", 8) == 0 || strncmp(kind, "thistle_", 8) == 0)
	{
		const char *what = kind + 8;

		draw_burr(&canvas, &random, strcmp(what, "head") == 0 ? 0 : (strcmp(what, "under") == 0 ? 1 : (kind[0] == 't' ? 3 : 2)), kind[0] == 't');
	}
	else if (strcmp(kind, "cactus_spines") == 0 || strcmp(kind, "barrel_spines") == 0)
	{
		draw_cactus_spines(&canvas, &random, kind[0] == 'b');
	}
	else if (strcmp(kind, "cholla_spines") == 0)
	{
		draw_cholla_spines(&canvas, &random);
	}
	else if (strcmp(kind, "beech") == 0)
	{
		draw_beech_twig(&canvas, &random);
	}
	else if (strcmp(kind, "oak") == 0)
	{
		draw_oak_twig(&canvas, &random);
	}
	else if (strcmp(kind, "chestnut") == 0)
	{
		draw_chestnut_twig(&canvas, &random);
	}
	else if (strcmp(kind, "birch") == 0)
	{
		draw_birch_twig(&canvas, &random);
	}
	else if (strcmp(kind, "maple") == 0)
	{
		draw_maple_twig(&canvas, &random);
	}
	else if (strcmp(kind, "hazel") == 0)
	{
		draw_hazel_twig(&canvas, &random);
	}
	else if (strcmp(kind, "hawthorn") == 0 || strcmp(kind, "hawthorn_flowers") == 0)
	{
		draw_hawthorn_twig(&canvas, &random, strcmp(kind, "hawthorn_flowers") == 0);
	}
	else if (strcmp(kind, "dog_rose") == 0 || strcmp(kind, "dog_rose_flowers") == 0)
	{
		draw_dog_rose_twig(&canvas, &random, strcmp(kind, "dog_rose_flowers") == 0);
	}
	else if (strcmp(kind, "hornbeam") == 0)
	{
		draw_hornbeam_twig(&canvas, &random);
	}
	else if (strcmp(kind, "linden") == 0 || strcmp(kind, "poplar") == 0)
	{
		if (strcmp(kind, "poplar") == 0)
		{
			draw_poplar_twig(&canvas, &random);
		}
		else
		{
			draw_linden_twig(&canvas, &random);
		}
	}
	else if (strcmp(kind, "creosote") == 0)
	{
		draw_creosote(&canvas, &random);
	}
	else if (strcmp(kind, "date_palm_frond") == 0 || strcmp(kind, "date_palm_frond_dead") == 0 || strcmp(kind, "date_palm_frond_yellow") == 0)
	{
		draw_date_palm_frond(&canvas, &random, strcmp(kind, "date_palm_frond_dead") == 0, strcmp(kind, "date_palm_frond_yellow") == 0);
	}
	else if (strcmp(kind, "date_cluster") == 0)
	{
		draw_date_cluster(&canvas, &random);
	}
	else if (strcmp(kind, "ocotillo_leaves") == 0 || strcmp(kind, "ocotillo_flowers") == 0)
	{
		draw_ocotillo(&canvas, &random, strcmp(kind, "ocotillo_leaves") == 0 ? 0 : 1);
	}
	else if (strcmp(kind, "yucca_leaf") == 0 || strcmp(kind, "yucca_flowers") == 0)
	{
		draw_yucca(&canvas, &random, strcmp(kind, "yucca_leaf") == 0 ? 0 : 1);
	}
	else if (strcmp(kind, "agave_leaf") == 0 || strcmp(kind, "agave_flowers") == 0)
	{
		draw_agave(&canvas, &random, strcmp(kind, "agave_leaf") == 0 ? 0 : 1);
	}
	else if (strcmp(kind, "bunchgrass_leaf") == 0 || strcmp(kind, "bunchgrass_head") == 0)
	{
		draw_bunchgrass(&canvas, &random, strcmp(kind, "bunchgrass_leaf") == 0 ? 0 : 1);
	}
	else if (strcmp(kind, "sagebrush_leaf") == 0 || strcmp(kind, "sagebrush_bloom") == 0)
	{
		draw_sagebrush_leaf(&canvas, &random, strcmp(kind, "sagebrush_bloom") == 0);
	}
	else if (strcmp(kind, "creosote_leaf") == 0 || strcmp(kind, "creosote_bloom") == 0)
	{
		draw_creosote_leaf(&canvas, &random, kind[9] == 'b');
	}
	else if (strcmp(kind, "cactus_fruit") == 0)
	{
		draw_cactus_fruit(&canvas, &random);
	}
	else if (strstr(kind, "_cactus_flower") != NULL || strstr(kind, "_cactus_under") != NULL)
	{
		int variant = strncmp(kind, "opuntia", 7) == 0 ? 0 : strncmp(kind, "saguaro", 7) == 0 ? 1 : strncmp(kind, "barrel", 6) == 0 ? 2 : 3;

		draw_cactus_flower(&canvas, &random, strstr(kind, "_under") != NULL ? 1 : 0, variant);
	}
	else if (strcmp(kind, "ramsons_leaf") == 0 || strcmp(kind, "ramsons_head") == 0 || strcmp(kind, "ramsons_head_under") == 0)
	{
		draw_ramsons(&canvas, &random, strcmp(kind, "ramsons_leaf") == 0 ? 0 : (strcmp(kind, "ramsons_head") == 0 ? 1 : 2));
	}
	else if (find_wild_picture(kind) != NULL)
	{
		find_wild_picture(kind)->draw(&canvas, &random, find_wild_picture(kind)->part);
	}
	else if (strcmp(kind, "nettle_flowers") == 0)
	{
		draw_nettle_flowers(&canvas, &random);
	}
	else if (strcmp(kind, "nettle_leaf") == 0 || strcmp(kind, "plantain_leaf") == 0 || strcmp(kind, "plantain_spike") == 0)
	{
		draw_nettle_plantain(&canvas, &random, strcmp(kind, "nettle_leaf") == 0 ? 0 : (strcmp(kind, "plantain_leaf") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "poppy_flower") == 0 || strcmp(kind, "poppy_under") == 0 || strcmp(kind, "poppy_leaf") == 0)
	{
		draw_poppy(&canvas, &random, strcmp(kind, "poppy_flower") == 0 ? 0 : (strcmp(kind, "poppy_under") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "cornflower_head") == 0 || strcmp(kind, "cornflower_under") == 0 || strcmp(kind, "cornflower_leaf") == 0)
	{
		draw_cornflower(&canvas, &random, strcmp(kind, "cornflower_head") == 0 ? 0 : (strcmp(kind, "cornflower_under") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "sedge_leaf") == 0 || strcmp(kind, "sedge_spikes") == 0)
	{
		draw_sedge(&canvas, &random, strcmp(kind, "sedge_leaf") == 0 ? 0 : 1);
	}
	else if (strcmp(kind, "yellow_flag_flower") == 0 || strcmp(kind, "yellow_flag_under") == 0 || strcmp(kind, "yellow_flag_leaf") == 0)
	{
		draw_yellow_flag(&canvas, &random, strcmp(kind, "yellow_flag_flower") == 0 ? 0 : (strcmp(kind, "yellow_flag_under") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "horsetail_branch") == 0)
	{
		draw_horsetail_branch(&canvas, &random);
	}
	else if (strcmp(kind, "reed_leaf") == 0 || strcmp(kind, "reed_plume") == 0)
	{
		draw_reed(&canvas, &random, strcmp(kind, "reed_leaf") == 0 ? 0 : 1);
	}
	else if (strcmp(kind, "lotus_flower") == 0 || strcmp(kind, "lotus_under") == 0 || strcmp(kind, "lotus_leaf") == 0)
	{
		draw_lotus(&canvas, &random, strcmp(kind, "lotus_flower") == 0 ? 0 : (strcmp(kind, "lotus_under") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "water_lily_flower") == 0 || strcmp(kind, "water_lily_under") == 0 || strcmp(kind, "water_lily_pad") == 0)
	{
		draw_water_lily(&canvas, &random, strcmp(kind, "water_lily_flower") == 0 ? 0 : (strcmp(kind, "water_lily_under") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "cattail_leaf") == 0 || strcmp(kind, "cattail_spike") == 0 || strcmp(kind, "cattail_male") == 0)
	{
		draw_cattail(&canvas, &random, strcmp(kind, "cattail_leaf") == 0 ? 0 : (strcmp(kind, "cattail_spike") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "mullein_flower") == 0 || strcmp(kind, "mullein_under") == 0 || strcmp(kind, "mullein_leaf") == 0)
	{
		draw_mullein(&canvas, &random, strcmp(kind, "mullein_flower") == 0 ? 0 : (strcmp(kind, "mullein_under") == 0 ? 1 : 2));
	}
	else if (strcmp(kind, "belladonna_berry") == 0)
	{
		draw_tomato_skin(&canvas, &random, -1.0f);
	}
	else if (strcmp(kind, "valerian_head") == 0 || strcmp(kind, "valerian_under") == 0 || strcmp(kind, "valerian_leaf") == 0)
	{
		draw_yarrow(&canvas, &random, strcmp(kind, "valerian_head") == 0 ? 0 : (strcmp(kind, "valerian_under") == 0 ? 1 : 2), true);
	}
	else if (strcmp(kind, "rudbeckia_head") == 0 || strcmp(kind, "rudbeckia_under") == 0 || strcmp(kind, "rudbeckia_leaf") == 0)
	{
		draw_rudbeckia(&canvas, &random, strcmp(kind, "rudbeckia_head") == 0 ? 0 : (strcmp(kind, "rudbeckia_under") == 0 ? 1 : 2), 0);
	}
	else if (strcmp(kind, "echinacea_head") == 0 || strcmp(kind, "echinacea_under") == 0)
	{
		draw_rudbeckia(&canvas, &random, strcmp(kind, "echinacea_head") == 0 ? 0 : 1, 1);
	}
	else if (strcmp(kind, "daisy_head") == 0 || strcmp(kind, "daisy_under") == 0)
	{
		draw_rudbeckia(&canvas, &random, strcmp(kind, "daisy_head") == 0 ? 0 : 1, 2);
	}
	else if (strcmp(kind, "chicory_head") == 0 || strcmp(kind, "chicory_under") == 0)
	{
		draw_rudbeckia(&canvas, &random, strcmp(kind, "chicory_head") == 0 ? 0 : 1, 3);
	}
	else
	{
		fprintf(stderr, "potop_twig: no kind '%s' (pine, pine_brush, pine_rosette, pine_needles, spruce, norway_spruce, spruce_bough, juniper, juniper_spread, juniper_awl, bald_cypress, thuja, cranberry, cranberry_leaves, blueberry_leaves, berry_skin, blueberry_skin, fern, fern_lobed, corn_leaf, corn_cob, corn_ear, corn_tassel, tomato_leaf, tomato_skin, tomato_skin_orange, tomato_skin_green, cabbage_leaf, cabbage_heart, cotton_leaf, cotton_leaf_old, cotton_lint, cotton_bur, cotton_boll_green, stump_end, stump_end_rotten, wood_rotten, rudbeckia_head, rudbeckia_under, rudbeckia_leaf, yarrow_head, yarrow_under, yarrow_leaf, valerian_head, valerian_under, valerian_leaf, henbane_flower, henbane_under, henbane_leaf, belladonna_flower, belladonna_under, belladonna_leaf, belladonna_berry, mullein_flower, mullein_under, mullein_leaf, cattail_leaf, cattail_spike, cattail_male, water_lily_flower, water_lily_under, water_lily_pad, lotus_flower, lotus_under, lotus_leaf, reed_leaf, reed_plume, horsetail_branch, yellow_flag_flower, yellow_flag_under, yellow_flag_leaf, sedge_leaf, sedge_spikes, echinacea_head, echinacea_under, poppy_flower, poppy_under, poppy_leaf, cornflower_head, cornflower_under, cornflower_leaf, nettle_leaf, nettle_flowers, plantain_leaf, plantain_spike, ramsons_leaf, ramsons_head, ramsons_head_under, wood_anemone_flower, wood_anemone_flower_under, wood_anemone_leaf, snowdrop_flower, snowdrop_leaf, violet_flower, violet_flower_under, violet_leaf, crocus_flower, crocus_flower_under, crocus_leaf, lily_of_the_valley_bells, lily_of_the_valley_leaf, buttercup_flower, buttercup_flower_under, buttercup_leaf, marsh_marigold_flower, marsh_marigold_flower_under, marsh_marigold_leaf, foxglove_flower, foxglove_flower_under, foxglove_leaf, fireweed_flower, fireweed_flower_under, fireweed_leaf, fireweed_buds, wild_carrot_head, wild_carrot_head_under, wild_carrot_leaf, daisy_head, daisy_under, chicory_head, chicory_under, campanula_flower, campanula_under, celandine_flower, celandine_under, celandine_leaf, clover_leaf, clover_white, clover_red, burdock_head, burdock_under, burdock_leaf, thistle_head, thistle_under, thistle_leaf, cactus_spines, barrel_spines, cholla_spines, beech, oak, chestnut, linden, poplar, hornbeam, maple, birch, cherry_leaves, cherry_flowers, dandelion_flower, dandelion_under, dandelion_leaf, tall_grass_1, tall_grass_2, tall_grass_3, tall_grass_4, grass_fescue, grass_reed, fern_frond, fern_slender, mugwort, mugwort_leaf, mugwort_flowers, creosote, creosote_leaf, creosote_bloom, sagebrush_leaf, sagebrush_bloom, bunchgrass_leaf, bunchgrass_head, agave_leaf, agave_flowers, yucca_leaf, yucca_flowers, ocotillo_leaves, ocotillo_flowers, date_palm_frond, date_palm_frond_dead, date_palm_frond_yellow, date_cluster, cactus_fruit, opuntia_cactus_flower, opuntia_cactus_under, saguaro_cactus_flower, saguaro_cactus_under, barrel_cactus_flower, barrel_cactus_under, hedgehog_cactus_flower, hedgehog_cactus_under)\n", kind);
		free(canvas.pixels);
		return 1;
	}
	if (!finish(&canvas, width, canvas.height / SUPERSAMPLE, path, strcmp(kind, "spruce") == 0 || strcmp(kind, "norway_spruce") == 0 || strcmp(kind, "spruce_bough") == 0 || strcmp(kind, "cranberry") == 0 || strcmp(kind, "cranberry_leaves") == 0 || strcmp(kind, "blueberry_leaves") == 0 || strcmp(kind, "juniper_spread") == 0 || strcmp(kind, "juniper_awl") == 0 || strcmp(kind, "bald_cypress") == 0 || strcmp(kind, "thuja") == 0 || strcmp(kind, "thuja_fan") == 0 || strcmp(kind, "willow") == 0 || strncmp(kind, "cherry_", 7) == 0 ? 2.0f : 0.0f))
	{
		fprintf(stderr, "potop_twig: could not write %s\n", path);
		free(canvas.pixels);
		return 1;
	}
	free(canvas.pixels);
	printf("potop_twig: %s (%s, seed %u, %d wide)\n", path, kind, seed, width);
	return 0;
}
