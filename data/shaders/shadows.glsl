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
// says how far
// off what casts it is: a shadow sharp where the thing stands, softer the
// further from it (the sun is a disc, half a degree wide: its shadow's
// edge is a centimeter wide a meter from what casts it; the settings'
// shadow_penumbra times that, scene.glsl's shadow_quick.w).
//
// The texels round the point are gathered four a read, 2 x 2 (pairs: how
// many reads each way; the texels 2 * pairs each way), and each weighed by
// how much of it lies in a square of half_width texels round the point. At
// half_width 1.5 over 4 x 4 texels that is shadow_lookup's filter, texel
// for texel (weights 1 - f, 1, 1, f each way); at 0.5 the sampler's own
// 2 x 2.
//
// penumbra 0: shadow_lookup's, from 4 reads (as it was); above: 16 reads,
// 8 x 8 texels, the square from 0.75 to 3.5 texels by how far off what
// casts the shadow is (the mean depth of the texels in the way); single:
// one read, the 2 x 2
float near_shadow_soft(vec3 position, float texel_size, float penumbra, bool single)
{
	int pairs = single ? 1 : (penumbra > 0.0 ? 4 : 2);
	vec2 texels = position.xy / texel_size - 0.5;
	vec2 corner = floor(texels);
	// (where the point is among the gathered texels, the first one's middle 0)
	vec2 point = vec2(float(pairs - 1)) + texels - corner;
	vec4 gathered[16];
	float half_width = single ? 0.5 : 1.5;

	for (int row = 0; row < pairs; row++)
	{
		for (int column = 0; column < pairs; column++)
		{
			// (the corner four texels share: w the first, z the next along
			// x, x the next along y, y the last)
			vec2 shared_corner = corner - vec2(float(pairs - 1)) + 2.0 * vec2(float(column), float(row)) + 1.0;

			gathered[row * pairs + column] = textureGather(near_shadow_texture, shared_corner * texel_size);
		}
	}
	if (penumbra > 0.0 && !single)
	{
		// What stands in the way, and how deep in the map on the whole
		float blocker_depth = 0.0;
		float blocker_count = 0.0;

		for (int i = 0; i < pairs * pairs; i++)
		{
			vec4 blocks = vec4(lessThan(gathered[i], vec4(position.z)));

			blocker_depth += dot(blocks, gathered[i]);
			blocker_count += blocks.x + blocks.y + blocks.z + blocks.w;
		}
		if (blocker_count < 0.5)
		{
			return 1.0;
		}
		// (the map's depth and its texel in meters: from its matrix, which
		// takes meters to -1..1, the map 0..1 of that)
		float depth_meters = 2.0 / length(vec3(near_light_view_projection[0][2], near_light_view_projection[1][2], near_light_view_projection[2][2]));
		float texel_meters = texel_size * 2.0 / length(vec3(near_light_view_projection[0][0], near_light_view_projection[1][0], near_light_view_projection[2][0]));
		float away_meters = max(position.z - blocker_depth / blocker_count, 0.0) * depth_meters;
		// (the sun's disc: 0.0093 its width over its distance)
		float edge_texels = away_meters * 0.0093 * penumbra / max(texel_meters, 1e-6);

		half_width = clamp(0.75 + 0.5 * edge_texels, 0.75, float(pairs) - 0.5);
	}
	float lit = 0.0;

	for (int row = 0; row < pairs; row++)
	{
		// (the two rows of texels this row of reads holds: how much of each
		// lies in the square)
		vec2 across_y = vec2(float(2 * row), float(2 * row + 1));
		vec2 weight_y = max(min(vec2(point.y + half_width), across_y + 0.5) - max(vec2(point.y - half_width), across_y - 0.5), vec2(0.0));

		for (int column = 0; column < pairs; column++)
		{
			vec2 across_x = vec2(float(2 * column), float(2 * column + 1));
			vec2 weight_x = max(min(vec2(point.x + half_width), across_x + 0.5) - max(vec2(point.x - half_width), across_x - 0.5), vec2(0.0));
			// (lit where the point is no deeper than the map: the comparing
			// sampler's own test)
			vec4 lit_texels = vec4(greaterThanEqual(gathered[row * pairs + column], vec4(position.z)));

			lit += weight_y.x * (weight_x.x * lit_texels.w + weight_x.y * lit_texels.z)
				+ weight_y.y * (weight_x.x * lit_texels.x + weight_x.y * lit_texels.y);
		}
	}
	return lit / (4.0 * half_width * half_width);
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
		near_lit = near_shadow_soft(near_position, near_shadow_texel_size, shadow_quick.w, single);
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
