// Which material the ground shows where: the terrain draws it
// (terrain.frag), the grass grows where it shows grass (scatter_test.c). One
// code for both, or the blades grow on bare clay and miss the grass.
//
// Wants constants.glsl (MATERIAL_*), value_noise() and a block with
// material_patches (terrain_slot_patches) before it.

// The soil grid's lookup position, warped by noise so borders between
// soils wander instead of following the grid (blend_cells: their width)
vec2 soil_warped_position(vec2 grid_position, float blend_cells)
{
	float width = max(blend_cells, 1.0);
	vec2 warp_position = grid_position / (width * 2.5);
	vec2 warp = vec2(value_noise(warp_position), value_noise(warp_position + 19.7)) - 0.5
		+ 0.5 * (vec2(value_noise(warp_position * 2.7 + 5.1), value_noise(warp_position * 2.7 + 33.3)) - 0.5);

	return grid_position + warp * width * 1.2;
}

// --- A few fixed slots ------------------------------------------------------
//
// Slots 0..3: the map's four cells round the spot; 4: the bedrock the water
// laid bare; 5: the silt it left; 6: the snow by its line. Every loop over
// them has a fixed count and is unrolled: no array is indexed by anything
// worked out at run time (that would put them in slow memory).

#define MATERIAL_SLOTS 7
// The material map's "none" (materials.h's MATERIAL_NONE)
#define MATERIAL_NONE 255

// How much turf the trial scatter's ground has there (0..1): patches over
// some meters, their sides ragged. The tufts are placed by the same
// (scatter_test.c's scatter_test_turf)
float scatter_turf_noise(vec2 world_xz)
{
	float broad = value_noise(world_xz * 0.28 + vec2(31.0, 11.0));
	float middling = value_noise(world_xz * 0.95 + vec2(5.0, 71.0));
	float fine = value_noise(world_xz * 3.1 + vec2(0.0, 9.0));

	return broad * 0.55 + middling * 0.30 + fine * 0.15;
}

float scatter_turf(float noise, bool dry)
{
	return dry ? smoothstep(0.36, 0.66, noise) : smoothstep(0.24, 0.48, noise);
}

// How much of dry grass the cracked clay has there (0..1), in patches over
// tens of meters (scatter_test.c's scatter_test_steppe)
float scatter_steppe(vec2 world_xz)
{
	float wide = value_noise(world_xz * 0.021 + vec2(13.0, 47.0));
	float middling = value_noise(world_xz * 0.105 + vec2(71.0, 3.0));
	float fine = value_noise(world_xz * 0.52 + vec2(23.0, 37.0));

	return smoothstep(0.38, 0.52, wide * 0.58 + middling * 0.27 + fine * 0.15);
}

// How much of shade grass the woods' floor has there (0..1), where the sky
// is seen (scatter_test.c's shade_patch)
float scatter_shade(vec2 world_xz)
{
	return smoothstep(0.42, 0.64, 0.7 * value_noise(world_xz * 0.16 + vec2(83.0, 5.0)) + 0.3 * value_noise(world_xz * 0.75 + vec2(41.0, 67.0)));
}

// --- Roads (roads.h) --------------------------------------------------------
//
// Drawn over what the ground shows, by its own cells alone. A cart road:
// two ruts worn by the wheels, the ground's own material (its grass) left
// between them, its sides eaten into; a trodden path; the bed under an old
// asphalt road, whose pieces are objects.

// (roads.h's road_kind_t; road_texture.h)
#define ROAD_DIRT 0
#define ROAD_PATH 1
#define ROAD_ASPHALT 2
#define ROAD_BIT_OPEN_START 4
#define ROAD_BIT_OPEN_END 8
#define ROAD_TEXTURE_WIDE 1024
#define ROAD_SEGMENT_TEXELS 4
// (TERRAIN_CHUNK_SIZE)
#define ROAD_CHUNK_CELLS 64

// From its middle to the middle of a rut, and a rut's own half width
#define ROAD_RUT_METERS 0.75
#define ROAD_RUT_HALF_METERS 0.36
#define ROAD_RUT_DEPTH_METERS 0.07
// A path's hollow
#define ROAD_PATH_HALF_METERS 0.42
#define ROAD_PATH_DEPTH_METERS 0.035

// The nearest road to a spot: how far from its middle, positive to its
// right (m); how far from its nearer end (negative past it, far where it
// ends in another road); which way its right is (x, z)
struct road_spot_t
{
	float across;
	float to_end;
	vec2 side;
	int kind;
	int segment_texel;                      // of the segment it is by
	float share;                            // how far along that (0..1)
};

ivec2 road_texel(int number)
{
	return ivec2(number % ROAD_TEXTURE_WIDE, number / ROAD_TEXTURE_WIDE);
}

// How far from its middle a kind's bed reaches (roads.c's)
float road_bed_half(int kind)
{
	return kind == ROAD_PATH ? 0.35 : (kind == ROAD_ASPHALT ? 2.4 : 1.5);
}

// The nearest road, among the segments the four cells round the spot tell
// of (grid_position: in cells, not moved by any noise; window:
// road_texture.h). False: none
bool road_find(sampler2D roads, sampler2D material_map, vec4 window, vec2 grid_position, float map_size, vec2 world_xz, out road_spot_t road)
{
	vec2 low = clamp(floor(grid_position), vec2(0.0), vec2(map_size - 2.0));
	vec4 numbers = textureGather(material_map, (low + 1.0) / map_size, 2) * 255.0 + 0.5;
	int first_texel = int(window.x);
	int chunks_per_side = int(window.y);
	float nearest = 1e9;
	int looked_at = -1;

	road = road_spot_t(0.0, 0.0, vec2(1.0, 0.0), ROAD_DIRT, 0, 0.0);
	for (int i = 0; i < 4; i++)
	{
		int number = int(numbers[i]);

		if (number >= MATERIAL_NONE)
		{
			continue;
		}
		// (the gather's order: (0, 1), (1, 1), (1, 0), (0, 0))
		ivec2 cell = ivec2(low) + ivec2(i == 1 || i == 2 ? 1 : 0, i < 2 ? 1 : 0);
		ivec2 chunk = cell / ROAD_CHUNK_CELLS;
		int chunk_number = chunk.y * chunks_per_side + chunk.x;

		// (mostly all four tell of the same one)
		if (chunk_number * 256 + number == looked_at)
		{
			continue;
		}
		looked_at = chunk_number * 256 + number;

		int texel = first_texel + (int(texelFetch(roads, road_texel(chunk_number), 0).x) + number) * ROAD_SEGMENT_TEXELS;
		vec4 ends = texelFetch(roads, road_texel(texel), 0);
		vec4 more = texelFetch(roads, road_texel(texel + 1), 0);
		int bits = int(more.z + 0.5);
		int kind = bits & 3;
		vec2 way = ends.zw - ends.xy;
		float length_meters = max(length(way), 0.001);
		vec2 from = world_xz - ends.xy;

		way /= length_meters;
		// (past an end that is one, straight on)
		float along = clamp(dot(from, way), (bits & ROAD_BIT_OPEN_START) != 0 ? -1000.0 : 0.0,
			(bits & ROAD_BIT_OPEN_END) != 0 ? 1000.0 : length_meters);
		vec2 away = from - way * along;
		float distance_meters = length(away);
		float from_bed = distance_meters - road_bed_half(kind);

		if (from_bed < nearest)
		{
			nearest = from_bed;
			road.across = dot(away, vec2(-way.y, way.x)) < 0.0 ? -distance_meters : distance_meters;
			road.to_end = min(more.x + along, more.y + length_meters - along);
			road.side = vec2(-way.y, way.x);
			road.kind = kind;
			road.segment_texel = texel;
			road.share = clamp(along / length_meters, 0.0, 1.0);
		}
	}
	return nearest < 1e8;
}

// What the ground round about multiplies the road's own earth's color by
vec3 road_tint_at(sampler2D roads, road_spot_t road)
{
	return mix(texelFetch(roads, road_texel(road.segment_texel + 2), 0).rgb, texelFetch(roads, road_texel(road.segment_texel + 3), 0).rgb,
		road.share);
}

// How much of the ground there is the road's beaten earth (0..1; a cart
// road's: its ruts), softly out over some forty centimeters: how far it
// shows is road_coverage's. verge: the same of the looser earth round it
// (between the ruts and out past them, under what grass there is).
// from_middle: how far from its middle (m; it wavers a little); rut: how
// far down a rut, a path's hollow (0..1); rut_slope: how steep its side is,
// x and z (the ground's rise by the meter). pixel_meters: nothing sharper
// than that
float road_dirt(road_spot_t road, vec2 world_xz, float pixel_meters, out float verge, out float from_middle, out float rut, out vec2 rut_slope)
{
	float across = road.across;
	float to_end = road.to_end;

	verge = 0.0;
	from_middle = abs(across);
	rut = 0.0;
	rut_slope = vec2(0.0);
	// (out of its reach whatever the noises say, or past its end: most of
	// the cells marked round it; the verge ends half a meter before, to
	// spare for how far the noises move it)
	if (from_middle > (road.kind == ROAD_PATH ? 1.4 : (road.kind == ROAD_ASPHALT ? 3.2 : 3.0)) || to_end < -1.0)
	{
		return 0.0;
	}
	float coarse = value_noise(world_xz * 0.45 + 11.3);
	float fine = value_noise(world_xz * 2.3 + 5.9);
	float wander = (coarse - 0.5) * 0.3 + (fine - 0.5) * 0.2;
	float ends = smoothstep(0.0, 3.0, to_end + (fine - 0.5) * 2.0);
	float hollow_at = ROAD_RUT_METERS;
	float hollow_half = ROAD_RUT_HALF_METERS;
	float hollow_depth = ROAD_RUT_DEPTH_METERS;
	float dirt;

	if (road.kind == ROAD_ASPHALT)
	{
		// Its bed: broad and even, something growing in from the sides
		dirt = (1.0 - smoothstep(1.7, 2.35, from_middle + wander)) * ends;
		verge = (1.0 - smoothstep(2.0, 2.8, from_middle + wander)) * ends;
		return clamp(dirt, 0.0, 1.0);
	}
	// (no cart, no foot keeps to a line)
	across += (value_noise(world_xz * 0.17 + 3.1) - 0.5) * (road.kind == ROAD_PATH ? 0.3 : 0.5);
	from_middle = abs(across);
	if (road.kind == ROAD_PATH)
	{
		// (narrower and broader, overgrown here and there)
		dirt = (1.0 - smoothstep(0.14, 0.42, from_middle + wander * 0.7)) * mix(0.45, 1.0, smoothstep(0.22, 0.42, coarse));
		verge = 1.0 - smoothstep(0.3, 0.9, from_middle + wander);
		hollow_at = 0.0;
		hollow_half = ROAD_PATH_HALF_METERS;
		hollow_depth = ROAD_PATH_DEPTH_METERS;
	}
	else
	{
		dirt = 1.0 - smoothstep(0.26, 0.68, abs(from_middle - ROAD_RUT_METERS) + wander);
		// (the strip between the ruts worn through here and there)
		dirt = max(dirt, (1.0 - smoothstep(0.2, 0.42, coarse)) * (1.0 - smoothstep(0.5, 1.2, from_middle)));
		verge = 1.0 - smoothstep(1.4, 2.5, from_middle + wander);
	}
	dirt *= ends;
	verge *= ends;
	// The hollow: (1 - t^2)^2 deep, t from its middle to its side
	{
		float into = clamp((from_middle - hollow_at) / hollow_half, -1.0, 1.0);
		float hollow = 1.0 - into * into;
		// (too fine to see far off: gone before it shimmers)
		float seen = ends * (1.0 - smoothstep(0.1, 0.4, pixel_meters));

		rut = hollow * hollow * ends * (road.kind == ROAD_PATH ? 0.5 : 1.0);
		rut_slope = road.side * (across < 0.0 ? -1.0 : 1.0) * (4.0 * hollow_depth / hollow_half * into * hollow * seen);
	}
	return clamp(dirt, 0.0, 1.0);
}

// How much of its own earth the road has on a ground: all of it where there
// is earth under what grows and falls there; on clay and arid ground most,
// their crust crushed under the wheels (in their own color: road_texture.c's
// tint); none on sand and rock (sand under the sand: road_tracks alone)
float road_own_earth(int material)
{
	if (material == MATERIAL_SAND || material == MATERIAL_ROCK)
	{
		return 0.0;
	}
	return material == MATERIAL_CLAY || material == MATERIAL_ARID ? 0.85 : 1.0;
}

// How well the wheels mark it where it has none of the road's earth
float road_marked(int material)
{
	return material == MATERIAL_ROCK ? 0.1 : (material == MATERIAL_CLAY || material == MATERIAL_ARID ? 0.6 : 1.0);
}

// The wheels' tracks in a loose ground's own material (the same line as
// road_dirt's): a hollow, wider and softer than in earth, and what was
// pushed out of it lying along its sides; fainter in places, where the wind
// filled them. deep, rim: how much of each there is (0..1); slope: the
// ground's rise by the meter along x and z
void road_tracks(road_spot_t road, vec2 world_xz, float pixel_meters, out float deep, out float rim, out vec2 slope)
{
	// (a path's: one, shallower, feet fill it as they tread it)
	bool path = road.kind == ROAD_PATH;
	const float half_meters = path ? 0.30 : 0.42;
	const float depth_meters = path ? 0.035 : 0.065;
	const float rim_meters = path ? 0.010 : 0.022;
	const float rim_at = 1.30;
	const float rim_half = 0.55;
	float across = road.across + (value_noise(world_xz * 0.17 + 3.1) - 0.5) * (path ? 0.3 : 0.5);
	float ends = smoothstep(0.0, 3.0, road.to_end);
	float from_middle = abs(across);
	float from_rut = from_middle - (path ? 0.0 : ROAD_RUT_METERS);

	deep = 0.0;
	rim = 0.0;
	slope = vec2(0.0);
	if (ends <= 0.0 || abs(from_rut) > half_meters * (rim_at + rim_half) + 0.1)
	{
		return;
	}
	// (its sides crumble in)
	float into = (from_rut + (value_noise(world_xz * 5.3 + 1.7) - 0.5) * 0.16) / half_meters;
	float hollow = max(1.0 - into * into, 0.0);
	float over = (abs(into) - rim_at) / rim_half;
	float ridge = max(1.0 - over * over, 0.0);
	float kept = ends * mix(0.35, 1.0, smoothstep(0.25, 0.55, value_noise(world_xz * 0.31 + 23.0)));
	float seen = kept * (1.0 - smoothstep(0.1, 0.4, pixel_meters));

	deep = hollow * hollow * kept;
	rim = ridge * ridge * kept * (0.6 + 0.8 * value_noise(world_xz * 2.7 + 41.0));
	slope = road.side * (across < 0.0 ? -1.0 : 1.0) * seen
		* (4.0 * depth_meters * into * hollow / half_meters
		- 4.0 * rim_meters * over * ridge * (into < 0.0 ? -1.0 : 1.0) / (rim_half * half_meters));
}

// The crumbs loose earth is scattered in (0..1 about a half; the half
// itself where they are too small to see). Three reads: made once a pixel,
// for every road_coverage there
float road_crumbs(vec2 world_xz, float pixel_meters)
{
	float seen = 1.0 - smoothstep(0.015, 0.08, pixel_meters);

	if (seen <= 0.0)
	{
		return 0.5;
	}
	return mix(0.5, 0.4 * value_noise(world_xz * 7.0) + 0.35 * value_noise(world_xz * 21.0 + 3.7)
		+ 0.25 * value_noise(world_xz * 63.0 + 9.1), seen);
}

// How far an amount (0..1) of loose earth hides what is under it: crumbs
// and handfuls scattered, thicker the more there is, not a veil; a plain
// blend where the crumbs are too small to see
float road_coverage(float amount, float crumbs, float pixel_meters)
{
	float width = mix(0.5, 0.2, 1.0 - smoothstep(0.015, 0.08, pixel_meters));

	if (amount <= 0.001 || amount >= 0.999)
	{
		return amount <= 0.001 ? 0.0 : 1.0;
	}
	return smoothstep(crumbs - width, crumbs + width, amount * (1.0 + 2.0 * width) - width);
}

// A cell's cover byte: whether a road runs there; what the cell shows (its
// cover, its base where it has none: the road itself is laid over)
bool terrain_map_road(int cover)
{
	return cover >= MATERIAL_ROAD_OVER && cover <= MATERIAL_ROAD;
}

int terrain_map_shown(int cover, int base)
{
	if (cover >= MATERIAL_ROAD)
	{
		return min(base, MATERIAL_COUNT - 1);
	}
	return cover >= MATERIAL_ROAD_OVER ? cover - MATERIAL_ROAD_OVER : cover;
}

// The map's materials round a spot (grid_position: in cells): the four
// cells about it, by how near (a cell's cover over its base); the same
// material in two of them counts once. The spot is moved about a cell and
// a half by noise first, so borders between cells wander instead of
// following the grid. road: a road in one of them (laid over what
// they show, terrain.frag)
void terrain_map_slots(sampler2D material_map, vec2 grid_position, float map_size, out int ids[MATERIAL_SLOTS],
	out float weights[MATERIAL_SLOTS], out bool road)
{
	vec2 warped = soil_warped_position(grid_position, 1.5);
	vec2 low = floor(warped);
	vec2 along = warped - low;
	// (cell centers at whole grid positions, texel centers half a texel in:
	// the corner the four cells share)
	vec2 uv = (low + 1.0) / map_size;
	vec4 bases = textureGather(material_map, uv, 0) * 255.0 + 0.5;
	vec4 covers = textureGather(material_map, uv, 1) * 255.0 + 0.5;
	// (gather order: (0, 1), (1, 1), (1, 0), (0, 0))
	vec4 nearness = vec4((1.0 - along.x) * along.y, along.x * along.y, along.x * (1.0 - along.y), (1.0 - along.x) * (1.0 - along.y));

	road = false;
	[[unroll]] for (int i = 0; i < 4; i++)
	{
		int cover = int(covers[i]);

		road = road || terrain_map_road(cover);
		ids[i] = terrain_map_shown(cover, int(bases[i]));
		weights[i] = nearness[i];
	}
	[[unroll]] for (int i = 1; i < 4; i++)
	{
		bool merged = false;

		[[unroll]] for (int j = 0; j < i; j++)
		{
			if (!merged && ids[j] == ids[i])
			{
				weights[j] += weights[i];
				weights[i] = 0.0;
				merged = true;
			}
		}
	}
	ids[4] = MATERIAL_ROCK;
	ids[5] = MATERIAL_SILT;
	ids[6] = MATERIAL_SNOW;
	weights[4] = 0.0;
	weights[5] = 0.0;
	weights[6] = 0.0;
}

// A layer over what is there, amount of it (0..1): the rest scaled down to
// make room; into a cell's slot of the same material if there is one (it
// would only compete with itself), else into its own slot
void terrain_slot_layer(inout int ids[MATERIAL_SLOTS], inout float weights[MATERIAL_SLOTS], int slot, float amount)
{
	bool merged = false;

	[[unroll]] for (int k = 0; k < MATERIAL_SLOTS; k++)
	{
		weights[k] *= 1.0 - amount;
	}
	[[unroll]] for (int k = 0; k < 4; k++)
	{
		if (!merged && ids[k] == ids[slot] && weights[k] > 0.0)
		{
			weights[k] += amount;
			merged = true;
		}
	}
	weights[slot] = merged ? 0.0 : amount;
}

// Per material jitter at a few meters scale: borders between materials get
// ragged and patchy instead of following smooth contour lines
void terrain_slots_jitter(int ids[MATERIAL_SLOTS], inout float weights[MATERIAL_SLOTS], vec2 world_xz)
{
	[[unroll]] for (int k = 0; k < MATERIAL_SLOTS; k++)
	{
		if (weights[k] > 0.001)
		{
			weights[k] *= 0.75 + 0.5 * value_noise(world_xz * 0.35 + float(ids[k]) * 7.3);
		}
	}
}

// Where materials meet, each breaks into patches of the others: a
// material's claim on the spot is its share of the weight, raised or
// lowered by its own noise (patches of its patch size, their edges ragged
// at an eighth of it), and only the claims within a narrow band of the
// strongest show: mostly one material, two along a patch's edge, as wide as
// its patch_edge (at least a pixel and a half: pixel_meters; far off it
// widens into a plain blend). The three strongest claims are chosen (only
// those are read): by their claims, not their weights, or a faint material
// winning its patches was cut off along a straight line where a fourth crept
// past it. contributions: each one's part (summing to 1). material_patches,
// the including shader's block's: per material its repeats per meter,
// strength, edge (meters). (Read from there, not given: an array given to a
// function is copied whole.)
void terrain_slot_patches(int ids[MATERIAL_SLOTS], float weights[MATERIAL_SLOTS], vec2 world_xz, float pixel_meters,
	out int chosen[3], out float contributions[3])
{
	float total = 0.0;
	float scores[3];
	float chosen_weights[3];
	float band = 1e-3;
	float strongest_patches = 0.0;
	float contribution_total = 0.0;

	[[unroll]] for (int k = 0; k < 3; k++)
	{
		chosen[k] = -1;
		scores[k] = -1e9;
		chosen_weights[k] = 0.0;
		contributions[k] = 0.0;
	}
	[[unroll]] for (int k = 0; k < MATERIAL_SLOTS; k++)
	{
		total += weights[k];
	}
	total = max(total, 1e-4);
	[[unroll]] for (int k = 0; k < MATERIAL_SLOTS; k++)
	{
		int i = ids[k];
		float weight = weights[k];

		if (weight > 0.001)
		{
			float share = weight / total;
			vec4 own = material_patches[i];
			vec2 at = world_xz * own.x + float(i) * 17.31;
			float score = share + own.y * (0.7 * value_noise(at) + 0.3 * value_noise(at * 8.0 + 41.7) - 0.5);
			float present = smoothstep(0.0, 0.15, share);
			float edge = max(own.z, pixel_meters * 1.5);

			band = max(band, present * own.y * own.x * 3.0 * edge);
			strongest_patches = max(strongest_patches, present * own.y);
			if (score > scores[0])
			{
				chosen[2] = chosen[1]; scores[2] = scores[1]; chosen_weights[2] = chosen_weights[1];
				chosen[1] = chosen[0]; scores[1] = scores[0]; chosen_weights[1] = chosen_weights[0];
				chosen[0] = i; scores[0] = score; chosen_weights[0] = weight;
			}
			else if (score > scores[1])
			{
				chosen[2] = chosen[1]; scores[2] = scores[1]; chosen_weights[2] = chosen_weights[1];
				chosen[1] = i; scores[1] = score; chosen_weights[1] = weight;
			}
			else if (score > scores[2])
			{
				chosen[2] = i; scores[2] = score; chosen_weights[2] = weight;
			}
		}
	}
	band = mix(1.0, band, clamp(strongest_patches * 20.0, 0.0, 1.0));
	[[unroll]] for (int k = 0; k < 3; k++)
	{
		if (chosen[k] >= 0)
		{
			float claim = clamp((scores[k] - (scores[0] - band)) / band, 0.0, 1.0);

			contributions[k] = mix(chosen_weights[k] / total, claim, clamp(strongest_patches * 20.0, 0.0, 1.0));
			contribution_total += contributions[k];
		}
	}
	[[unroll]] for (int k = 0; k < 3; k++)
	{
		contributions[k] /= max(contribution_total, 1e-4);
	}
}

// The snow line's height (m) where the ground faces the sun so, out of any
// gully (down one it lies up to 0.06 of max_height lower:
// terrain_snow_line_amount): to tell whether a spot is anywhere near it
float terrain_snow_line(float sun_facing, vec3 snow_parameters)
{
	return (snow_parameters.x + snow_parameters.y * sun_facing) * snow_parameters.z;
}

// Snow by its line: the line drops on shady slopes and rises on sunny ones,
// and snow does not stick to near vertical faces; down a gully it lies
// lower, and on steeper ground (it drifts in and is shaded there).
// snow_parameters: its line as a share of max_height, its shift with the
// sun, max_height
float terrain_snow_line_amount(vec3 position, float slope, float sun_facing, float broad_noise, float relief_height, vec3 snow_parameters)
{
	float gully = clamp((0.5 - relief_height) * 2.5, 0.0, 1.0);
	float snow_line = (snow_parameters.x + snow_parameters.y * sun_facing) * snow_parameters.z - gully * snow_parameters.z * 0.06;
	float snow = smoothstep(snow_line - 2.0, snow_line + 2.0, position.y + (broad_noise - 0.5) * 10.0);

	return snow * (1.0 - smoothstep(0.4 + 0.25 * gully, 0.6 + 0.25 * gully, slope));
}
