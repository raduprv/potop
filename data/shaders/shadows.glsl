// Sun shadows, shared by the terrain, object and water fragment shaders
// (pulled in with #include "shadows.glsl").
//
// Two shadow maps: the far one covers the whole map at a fixed, coarse
// resolution; the near one covers a square around the point the camera
// looks at, finely enough for branches. Inside the near square the near
// map is used, fading into the far one towards its edges.

// The strength and texel sizes come with the scene (scene.glsl); the two
// maps are the first two samplers of every shader that includes this
layout(set = TEXTURE_SET, binding = 0) uniform sampler2DShadow shadow_texture;       // far cascade
// The near one's depths are read as they are and compared here
// (near_shadow_soft below): bound with a sampler that does not compare
// (shadow_map_bind_for_shading). But where NEAR_SHADOW_COMPARED is defined
// before this file: the shaders whose maps are bound otherwise, both with
// the comparing sampler (the grass, the fog, the ambient occlusion)
#ifndef NEAR_SHADOW_COMPARED
#define NEAR_SHADOW_RAW
#endif
#ifdef NEAR_SHADOW_RAW
layout(set = TEXTURE_SET, binding = 1) uniform sampler2D near_shadow_texture;        // near cascade
#else
layout(set = TEXTURE_SET, binding = 1) uniform sampler2DShadow near_shadow_texture;  // near cascade
#endif

// Soft edges: what nine hardware filtered taps (each already a 2x2
// comparison) a texel apart would give, from four (Castano's way). Along
// each axis the three taps weigh the four texels under them 1 - f, 1, 1, f
// (f: where the point is between texel centers); two taps weigh them the
// same, each between the two texels of its pair where the filter's own
// blend gives their ratio, weighted 2 - f and 1 + f. position is in the
// map's 0..1 texture space; texel_size its texel (square)
float shadow_lookup(sampler2DShadow map, vec3 position, float texel_size)
{
	vec2 texels = position.xy / texel_size - 0.5;
	vec2 corner = floor(texels);
	vec2 fraction = texels - corner;
	vec2 weight_low = 2.0 - fraction;
	vec2 weight_high = 1.0 + fraction;
	vec2 at_low = (corner - 0.5 + 1.0 / weight_low) * texel_size;
	vec2 at_high = (corner + 1.5 + fraction / weight_high) * texel_size;
	float lit = weight_low.x * weight_low.y * textureLod(map, vec3(at_low.x, at_low.y, position.z), 0.0)
		+ weight_high.x * weight_low.y * textureLod(map, vec3(at_high.x, at_low.y, position.z), 0.0)
		+ weight_low.x * weight_high.y * textureLod(map, vec3(at_low.x, at_high.y, position.z), 0.0)
		+ weight_high.x * weight_high.y * textureLod(map, vec3(at_high.x, at_high.y, position.z), 0.0);

	return lit / 9.0;
}

#ifdef NEAR_SHADOW_RAW
// The near map's shadow with the map's depths read as they are, which
// says how far off what casts it is: a shadow sharp where the thing stands,
// softer the further from it (the sun is a disc, half a degree wide: its
// shadow's edge is a centimeter wide a meter from what casts it; the
// settings' shadow_penumbra times that, scene.glsl's shadow_soft.x).
//
// The texels round the point are gathered four a read, 2 x 2, and each
// weighed by how much of it lies in a square of half_width texels round the
// point. At half_width 1.5 over 4 x 4 texels that is shadow_lookup's
// filter, texel for texel (weights 1 - f, 1, 1, f each way); at 0.5 the
// sampler's own 2 x 2.

// How much of each of the two texels a read holds along one way (the
// first's middle at first_texel, in texels from the first gathered one)
// lies within half_width of point
vec2 near_shadow_weights(float point, float half_width, float first_texel)
{
	vec2 texels = vec2(first_texel, first_texel + 1.0);

	return max(min(vec2(point + half_width), texels + 0.5) - max(vec2(point - half_width), texels - 0.5), vec2(0.0));
}

// One read's four texels lit or not (lit where the point is no deeper than
// the map: the comparing sampler's own test), weighed (the read's four: w
// the first, z the next along x, x the next along y, y the last)
float near_shadow_weighed(vec4 depths, float depth, vec2 weight_x, vec2 weight_y)
{
	vec4 lit_texels = vec4(greaterThanEqual(depths, vec4(depth)));

	return weight_y.x * (weight_x.x * lit_texels.w + weight_x.y * lit_texels.z) + weight_y.y * (weight_x.x * lit_texels.x + weight_x.y * lit_texels.y);
}

// The same square everywhere: shadow_lookup's from 4 reads (pairs 2,
// half_width 1.5), or the sampler's 2 x 2 from one (pairs 1, half_width 0.5)
float near_shadow_fixed(vec3 position, float texel_size, int pairs, float half_width)
{
	vec2 texels = position.xy / texel_size - 0.5;
	vec2 corner = floor(texels);
	vec2 point = vec2(float(pairs - 1)) + texels - corner;
	float lit = 0.0;

	for (int row = 0; row < pairs; row++)
	{
		vec2 weight_y = near_shadow_weights(point.y, half_width, float(2 * row));

		for (int column = 0; column < pairs; column++)
		{
			// (the corner the read's four texels share)
			vec2 shared_corner = corner - vec2(float(pairs - 1)) + 2.0 * vec2(float(column), float(row)) + 1.0;

			lit += near_shadow_weighed(textureGather(near_shadow_texture, shared_corner * texel_size), position.z,
				near_shadow_weights(point.x, half_width, float(2 * column)), weight_y);
		}
	}
	return lit / (4.0 * half_width * half_width);
}

// How wide the square (its half, in texels) for what stands in the way
// blocker_depth deep in the map on the whole
float near_shadow_half_width(float depth, float blocker_depth, float texel_size, float penumbra)
{
	// (the map's depth and its texel in meters: from its matrix, which
	// takes meters to -1..1, the map 0..1 of that)
	float depth_meters = 2.0 / length(vec3(near_light_view_projection[0][2], near_light_view_projection[1][2], near_light_view_projection[2][2]));
	float texel_meters = texel_size * 2.0 / length(vec3(near_light_view_projection[0][0], near_light_view_projection[1][0], near_light_view_projection[2][0]));
	float away_meters = max(depth - blocker_depth, 0.0) * depth_meters;
	// (the sun's disc: 0.0093 its width over its distance)
	float edge_texels = away_meters * 0.0093 * penumbra / max(texel_meters, 1e-6);

	return clamp(0.75 + 0.5 * edge_texels, 0.75, 3.5);
}

// What of a read's four texels stands in the way: their depths' sum, and
// how many
vec2 near_shadow_blockers(vec4 depths, float depth)
{
	vec4 blocks = vec4(lessThan(depths, vec4(depth)));

	return vec2(dot(blocks, depths), blocks.x + blocks.y + blocks.z + blocks.w);
}

// One read of the 8 x 8 (column, row: which of its 4 x 4 reads): its texels
// lit or not kept as bits, a texel a bit, a row of eight texels a byte
// (lit.x the first four rows, lit.y the last), and what stands in the way
// added to blockers. (Bits, not the depths: how wide the square is, is only
// known once they are all read, and sixteen vec4 kept for that, in an array
// gone through by a number, may not fit a pixel's registers)
void near_shadow_read(vec2 first_corner, float texel_size, float depth, int column, int row, inout uvec2 lit, inout vec2 blockers)
{
	vec4 depths = textureGather(near_shadow_texture, (first_corner + 2.0 * vec2(float(column), float(row))) * texel_size);
	uvec4 here = uvec4(greaterThanEqual(depths, vec4(depth)));
	uint bits = (here.w | (here.z << 1) | (here.x << 8) | (here.y << 9)) << uint(2 * column + 16 * (row & 1));

	lit |= row < 2 ? uvec2(bits, 0u) : uvec2(0u, bits);
	blockers += near_shadow_blockers(depths, depth);
}

// How much of each of four texels in a row, the first's middle at
// first_texel, lies within half_width of point (near_shadow_weights, twice)
vec4 near_shadow_weights_four(float point, float half_width, float first_texel)
{
	return vec4(near_shadow_weights(point, half_width, first_texel), near_shadow_weights(point, half_width, first_texel + 2.0));
}

// Four texels of a row weighed: bits, the row's from its first of the four on
float near_shadow_row(uint bits, vec4 weight_x)
{
	return dot(weight_x, vec4((uvec4(bits) >> uvec4(0u, 1u, 2u, 3u)) & 1u));
}

// A row's eight
float near_shadow_row_whole(uint bits, vec4 weight_x_first, vec4 weight_x_last)
{
	return near_shadow_row(bits, weight_x_first) + near_shadow_row(bits >> 4, weight_x_last);
}

// penumbra 0: shadow_lookup's, as it was; single: the 2 x 2. Else the
// square from 0.75 to 3.5 texels by how far off what casts the shadow is
// (the mean depth of the texels in the way), of 8 x 8 texels, 16 reads, at
// the most; fewer where they are not needed:
// - the 4 x 4 in the middle first (4 reads). Some of them in the way and
//   the square no wider than they hold (the shadow of what stands near): done.
// - none in the way, or all, and guess set (the settings'
//   shadow_penumbra_quick): the four corners of the 8 x 8 looked at (4
//   more), and if they say the same, lit or dark at once. A guess: a small
//   shadow that lies only in the sides of the 8 x 8 between its corners is
//   missed until it reaches them or the middle, and the light steps there
//   (by a fifth of it at the worst; none at a straight edge)
// - else all 16
float near_shadow_soft(vec3 position, float texel_size, float penumbra, bool single, bool guess)
{
	if (single || penumbra <= 0.0)
	{
		return near_shadow_fixed(position, texel_size, single ? 1 : 2, single ? 0.5 : 1.5);
	}
	vec2 texels = position.xy / texel_size - 0.5;
	vec2 corner = floor(texels);
	// (where the point is among the 8 x 8, the first one's middle 0; and
	// the corner the first read's four share)
	vec2 point = vec2(3.0) + texels - corner;
	vec2 first_corner = corner - 2.0;
	uvec2 lit_texels = uvec2(0u);
	vec2 middle = vec2(0.0);
	vec2 sides = vec2(0.0);
	float half_width;

	near_shadow_read(first_corner, texel_size, position.z, 1, 1, lit_texels, middle);
	near_shadow_read(first_corner, texel_size, position.z, 2, 1, lit_texels, middle);
	near_shadow_read(first_corner, texel_size, position.z, 1, 2, lit_texels, middle);
	near_shadow_read(first_corner, texel_size, position.z, 2, 2, lit_texels, middle);
	bool mixed = middle.y > 0.5 && middle.y < 15.5;

	half_width = mixed ? near_shadow_half_width(position.z, middle.x / middle.y, texel_size, penumbra) : 0.0;
	if (!mixed || half_width > 1.5)
	{
		near_shadow_read(first_corner, texel_size, position.z, 0, 0, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 3, 0, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 0, 3, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 3, 3, lit_texels, sides);
		if (guess && !mixed && middle.y < 0.5 && sides.y < 0.5)
		{
			return 1.0;
		}
		if (guess && !mixed && middle.y > 15.5 && sides.y > 15.5)
		{
			return 0.0;
		}
		// (the two reads of each side between its corners)
		near_shadow_read(first_corner, texel_size, position.z, 1, 0, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 2, 0, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 1, 3, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 2, 3, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 0, 1, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 0, 2, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 3, 1, lit_texels, sides);
		near_shadow_read(first_corner, texel_size, position.z, 3, 2, lit_texels, sides);
		if (middle.y < 0.5 && sides.y < 0.5)
		{
			return 1.0;
		}
		if (middle.y < 0.5)
		{
			// (nothing in the way in the middle: by what is, round it)
			half_width = near_shadow_half_width(position.z, sides.x / max(sides.y, 1.0), texel_size, penumbra);
		}
		else if (!mixed)
		{
			half_width = near_shadow_half_width(position.z, middle.x / middle.y, texel_size, penumbra);
		}
		// All eight rows of eight
		{
			vec4 x_first = near_shadow_weights_four(point.x, half_width, 0.0);
			vec4 x_last = near_shadow_weights_four(point.x, half_width, 4.0);
			vec4 rows_first = vec4(near_shadow_row_whole(lit_texels.x, x_first, x_last), near_shadow_row_whole(lit_texels.x >> 8, x_first, x_last),
				near_shadow_row_whole(lit_texels.x >> 16, x_first, x_last), near_shadow_row_whole(lit_texels.x >> 24, x_first, x_last));
			vec4 rows_last = vec4(near_shadow_row_whole(lit_texels.y, x_first, x_last), near_shadow_row_whole(lit_texels.y >> 8, x_first, x_last),
				near_shadow_row_whole(lit_texels.y >> 16, x_first, x_last), near_shadow_row_whole(lit_texels.y >> 24, x_first, x_last));

			return (dot(near_shadow_weights_four(point.y, half_width, 0.0), rows_first)
				+ dot(near_shadow_weights_four(point.y, half_width, 4.0), rows_last)) / (4.0 * half_width * half_width);
		}
	}
	// The 4 x 4 in the middle alone (its rows and columns 2 to 5 of the eight)
	vec4 weight_x = near_shadow_weights_four(point.x, half_width, 2.0);
	vec4 rows = vec4(near_shadow_row(lit_texels.x >> 18, weight_x), near_shadow_row(lit_texels.x >> 26, weight_x),
		near_shadow_row(lit_texels.y >> 2, weight_x), near_shadow_row(lit_texels.y >> 10, weight_x));

	return dot(near_shadow_weights_four(point.y, half_width, 2.0), rows) / (4.0 * half_width * half_width);
}
#endif

// Fraction of sunlight reaching this point: 1 = fully lit. The arguments
// are the point in each map's clip space. single: one comparison a map
// (the sampler's own 2 x 2), not shadow_lookup's four (a blade of grass:
// its sun is the blade's, an average anyway)
float sun_visibility_taps(vec4 far_clip, vec4 near_clip, bool single)
{
	if (shadow_strength <= 0.0)
	{
		return 1.0;
	}
	vec3 far_position = far_clip.xyz / far_clip.w * 0.5 + 0.5;
	vec3 near_position = near_clip.xyz / near_clip.w * 0.5 + 0.5;
	// A texture's first row is its top: the maps' v runs downwards
	far_position.y = 1.0 - far_position.y;
	near_position.y = 1.0 - near_position.y;
	float near_weight = 0.0;
	float far_lit = 1.0;
	float near_lit = 1.0;

	if (near_shadow_texel_size > 0.0 && near_position.z <= 1.0)
	{
		float edge = max(abs(near_position.x - 0.5), abs(near_position.y - 0.5)) * 2.0;

		near_weight = 1.0 - smoothstep(0.8, 0.95, edge);
	}
	// shadow_texel_size 0: the far map is off (the World window, debugging)
	if (shadow_texel_size > 0.0 && near_weight < 1.0 && far_position.x >= 0.0 && far_position.x <= 1.0 && far_position.y >= 0.0 && far_position.y <= 1.0
		&& far_position.z <= 1.0)
	{
		far_lit = single ? textureLod(shadow_texture, far_position, 0.0) : shadow_lookup(shadow_texture, far_position, shadow_texel_size);
	}
	if (near_weight > 0.0)
	{
#ifdef NEAR_SHADOW_RAW
		near_lit = near_shadow_soft(near_position, near_shadow_texel_size, shadow_soft.x, single, shadow_soft.y > 0.5);
#else
		near_lit = single ? textureLod(near_shadow_texture, near_position, 0.0)
			: shadow_lookup(near_shadow_texture, near_position, near_shadow_texel_size);
#endif
	}
	return mix(1.0, mix(far_lit, near_lit, near_weight), shadow_strength);
}

float sun_visibility(vec4 far_clip, vec4 near_clip)
{
	return sun_visibility_taps(far_clip, near_clip, false);
}

// The far map's alone (a plant's leaves: plant.frag; no jump where the near
// map gives way, the crown's own fine shadow not on it)
// (single: one comparison, the sampler's own 2 x 2, not shadow_lookup's
// four)
float sun_visibility_far_taps(vec4 far_clip, bool single)
{
	if (shadow_strength <= 0.0 || shadow_texel_size <= 0.0)
	{
		return 1.0;
	}
	vec3 far_position = far_clip.xyz / far_clip.w * 0.5 + 0.5;

	far_position.y = 1.0 - far_position.y;
	if (far_position.x < 0.0 || far_position.x > 1.0 || far_position.y < 0.0 || far_position.y > 1.0 || far_position.z > 1.0)
	{
		return 1.0;
	}
	return mix(1.0, single ? textureLod(shadow_texture, far_position, 0.0) : shadow_lookup(shadow_texture, far_position, shadow_texel_size),
		shadow_strength);
}

float sun_visibility_far(vec4 far_clip)
{
	return sun_visibility_far_taps(far_clip, false);
}
