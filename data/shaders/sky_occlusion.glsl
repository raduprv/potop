// The sky's occlusion for things on the ground (sky_occlusion.h): how much
// of the sky a point sees, from the ground's value under it and the four
// layers in the air above it (2, 6, 15, 35 m up: sky_occlusion_layer_heights),
// between them by its height above the ground; above the last, the last.
//
// The ground's value comes with the colour of the light (sky_occlusion_texture:
// rgb, the sky's light that comes there; scene.glsl's sky_light_amount how
// much of the sky that is, sky_light_hue its colour: green under leaves).
//
// Wants the scene block, and before it: sky_occlusion_texture (BC1, sRGB:
// two texels a cell each way),
// sky_layers_texture (RGBA8: the four layers in one texel, r the lowest:
// scene sky_occlusion.z texels per side), and for object_sky_seen
// ground_height_texture (R32F; without it, SKY_OCCLUSION_NO_GROUND defined:
// sky_seen_above alone, the height above the ground given).

const float SKY_LAYER_HEIGHTS[4] = float[4](2.0, 6.0, 15.0, 35.0);

// The four layers at spot, in one read
vec4 sky_layer_values(vec2 spot)
{
	return texture(sky_layers_texture, clamp(spot / (ground_map.x * ground_map.y), vec2(0.0), vec2(1.0)));
}

#ifdef SKY_WINDOW
// The fine window round the eye (sky_window.h; the scene's sky_window) at
// spot: the light on the ground there (red, green, blue) and how much
// comes sky_window_more.z over the ground, worked out by rays a quarter of
// a meter apart; share: how much it counts there (none outside it, all
// inside, melting into the coarse map towards its edge)
vec4 sky_window_at(vec2 spot, out float share)
{
	share = 0.0;
	if (sky_window.z <= 0.0)
	{
		return vec4(0.0);
	}
	vec2 off = abs(spot - sky_window.xy);
	float edge = max(off.x, off.y) / sky_window.z;

	if (edge >= 1.0)
	{
		return vec4(0.0);
	}
	share = 1.0 - smoothstep(sky_window_more.y, 1.0, edge);
	// (kept as square roots)
	vec4 kept = textureLod(table_textures[int(sky_window.w)], spot * sky_window_more.x, 0.0);

	return kept * kept;
}
#endif

// The sky's light on the ground at spot (x, z: meters): the ground's
// texture's texel (scene.glsl's sky_light_amount, sky_light_hue), or the
// fine window's where it is. over, over_share: how much comes a little
// over the ground (the window's fourth value) and how much that counts (0
// where there is no window: not known)
vec3 sky_ground_light_over(vec2 spot, out float over, out float over_share)
{
	vec2 coarse_at = (spot / ground_map.y + 0.5) / ground_map.x;

	over = 0.0;
	over_share = 0.0;
#ifdef SKY_WINDOW
	vec4 fine = sky_window_at(spot, over_share);

	over = fine.a;
	if (over_share >= 1.0)
	{
		return fine.rgb;
	}
	// (the coarse map is not read where the window is whole; read after
	// that choice, its level is asked for by name: a pixel's own guess is
	// not to be had inside one)
#ifdef FRAGMENT_SHADER
	vec3 coarse = textureLod(sky_occlusion_texture, coarse_at, textureQueryLod(sky_occlusion_texture, coarse_at).y).rgb;
#else
	vec3 coarse = textureLod(sky_occlusion_texture, coarse_at, 0.0).rgb;
#endif

	return mix(coarse, fine.rgb, over_share);
#else
	return texture(sky_occlusion_texture, coarse_at).rgb;
#endif
}

vec3 sky_ground_light(vec2 spot)
{
	float over;
	float over_share;

	return sky_ground_light_over(spot, over, over_share);
}

// The colour of the sky's light at spot (x, z: meters), its strongest of
// red, green, blue 1: white in the open, green under leaves (the light
// that comes through them takes their colour: sky_occlusion.h). What the
// sky lights is by sky_seen times this. White without the occlusion
vec3 sky_tint_at(vec2 spot)
{
	if (sky_occlusion.y > 0.5)
	{
		return sky_light_hue(sky_ground_light(spot));
	}
	return vec3(1.0);
}

// The colour of the sky's light where sky_seen_above (object_sky_seen,
// sky_light_at) last looked: the ground's texel it read, not read again
vec3 sky_tint_found = vec3(1.0);

// How much a canopy hides the sky over the ground at spot (0 open .. 1 under
// dense crowns): the ground's value against the highest layer's (what the
// land round hides is in both, what is over it only in the ground's)
float canopy_cover(vec2 spot)
{
	if (sky_occlusion.y < 0.5 || sky_occlusion.z < 1.0)
	{
		return 0.0;
	}
	float ground = sky_light_amount(sky_ground_light(spot));
	float top = sky_layer_values(spot).a;

	return 1.0 - clamp(ground / max(top, 0.05), 0.0, 1.0);
}

// The sky seen at spot (x, z: meters) above meters over the ground, raw
// (not by the strength: sky_seen does that). with_tint: the colour of its
// light there too (sky_tint_found). Without it the ground's texture is read
// only under the lowest layer, where its value counts: for a vertex shader
// alone (a read inside a branch has no mip level of its own in a pixel's)
float sky_seen_raw_above(vec2 spot, float above, bool with_tint)
{
	if (sky_occlusion.y < 0.5 || sky_occlusion.z < 1.0)
	{
		sky_tint_found = vec3(1.0);
		return 1.0;
	}
	vec4 values = sky_layer_values(spot);
	float below_value = 0.0;
	float over = 0.0;
	float over_share = 0.0;

	if (with_tint || above <= SKY_LAYER_HEIGHTS[0])
	{
		vec3 ground_light = sky_ground_light_over(spot, over, over_share);

		below_value = sky_light_amount(ground_light);
		if (with_tint)
		{
			sky_tint_found = sky_light_hue(ground_light);
		}
	}
	float below_height = 0.0;
	float seen = below_value;

#ifdef SKY_WINDOW
	// The fine window's value a little over the ground, between the
	// ground's and the first layer's (where the window melts away, what
	// lies between those two there anyway)
	if (over_share > 0.0 && above <= SKY_LAYER_HEIGHTS[0])
	{
		float over_height = sky_window_more.z;
		float over_value = mix(mix(below_value, values[0], over_height / SKY_LAYER_HEIGHTS[0]), over, over_share);

		if (above <= over_height)
		{
			return mix(below_value, over_value, clamp(above / over_height, 0.0, 1.0));
		}
		below_value = over_value;
		below_height = over_height;
		seen = over_value;
	}
#endif

	for (int layer = 0; layer < 4; layer++)
	{
		float value = values[layer];

		if (above <= SKY_LAYER_HEIGHTS[layer])
		{
			seen = mix(below_value, value, clamp((above - below_height) / (SKY_LAYER_HEIGHTS[layer] - below_height), 0.0, 1.0));
			break;
		}
		below_value = value;
		below_height = SKY_LAYER_HEIGHTS[layer];
		seen = value;
	}
	return seen;
}

// The sky seen at spot (x, z: meters) above meters over the ground (and
// the colour of its light there: sky_tint_found)
float sky_seen_above(vec2 spot, float above)
{
	return sky_seen(sky_seen_raw_above(spot, above, true));
}

// How hidden from the sky (0 open .. 1 all) a point whose raw sky seen is
// raw is (scene.glsl's sky_hidden_raw, without the strength done and undone)
float sky_hidden_of_raw(float raw)
{
	return sky_occlusion.x > 0.01 ? 1.0 - clamp(raw, 0.0, 1.0) : 0.0;
}

// How hidden a spot is from the sky (0 open .. 1 all), raw (not by the
// strength): more moss there
float sky_hidden_above(vec2 spot, float above)
{
	// (sky_seen_above is by the strength: undone)
	return sky_hidden_raw(sky_seen_above(spot, above));
}

#ifndef SKY_OCCLUSION_NO_GROUND
float object_sky_seen(vec3 position)
{
	if (sky_occlusion.y < 0.5 || ground_map.z < 0.5 || sky_occlusion.z < 1.0)
	{
		return 1.0;
	}
	ivec2 cell = clamp(ivec2(floor(position.xz / ground_map.y + 0.5)), ivec2(0), ivec2(int(ground_map.x) - 1));

	return sky_seen_above(position.xz, position.y - texelFetch(ground_height_texture, cell, 0).x);
}
#endif

#ifdef SKY_BOUNCE
// The light the land round sends back (one bounce of the sun's): where the
// sky is hidden, what hides it lights the point instead, as far as the sun
// is on it (the far shadow map there), facing the sun the way it faces
// back. Wants sky_bounce_texture (RGBA8: the way to what hides the sky, on
// the whole, and how far: sky_occlusion_bounce_finish.comp), the far shadow
// map (shadows.glsl's shadow_texture). hidden: how much of the sky the
// point does not see (0..1, raw)
const float SKY_BOUNCE_FARTHEST = 400.0;             // sky_occlusion.c's SKY_OCCLUSION_BOUNCE_FARTHEST
const vec3 SKY_BOUNCE_ALBEDO = vec3(0.34, 0.30, 0.24); // what the land round reflects, on the whole (linear)

vec3 bounce_light(vec3 position, vec3 normal, float hidden)
{
	if (sky_bounce.y < 0.5 || sky_bounce.x <= 0.0 || hidden <= 0.0 || sun_direction.y < -0.05)
	{
		return vec3(0.0);
	}
	vec4 texel = texture(sky_bounce_texture, clamp(position.xz / (ground_map.x * ground_map.y), vec2(0.0), vec2(1.0)));

	if (texel.a < 0.5 / 255.0)
	{
		return vec3(0.0);
	}
	vec3 way = normalize(texel.rgb * 2.0 - 1.0);
	float distance = texel.a * texel.a * SKY_BOUNCE_FARTHEST;
	// (a little this side of it: not in its own shadow)
	vec3 there = position + way * max(distance - 1.5, 0.0);
	float sunlit = 1.0;

	if (shadow_strength > 0.0 && shadow_texel_size > 0.0)
	{
		vec4 clip = light_view_projection * vec4(there, 1.0);
		vec3 lookup = clip.xyz / clip.w * 0.5 + 0.5;

		lookup.y = 1.0 - lookup.y;
		if (lookup.x >= 0.0 && lookup.x <= 1.0 && lookup.y >= 0.0 && lookup.y <= 1.0 && lookup.z <= 1.0)
		{
			sunlit = mix(1.0, textureLod(shadow_texture, lookup, 0.0), shadow_strength);
		}
	}
	// (what hides the sky faces back this way, a little up: a slope's; what
	// hides it from overhead, a crown, shows its underside, out of the sun)
	vec3 its_face = normalize(-way + vec3(0.0, 0.3, 0.0));
	float its_sun = max(dot(its_face, sun_direction), 0.0) * smoothstep(-0.05, 0.08, sun_direction.y);
	float taken = 0.5 + 0.5 * max(dot(normal, way), 0.0);

	return sun_color * SKY_BOUNCE_ALBEDO * (its_sun * sunlit * hidden * taken * sky_bounce.x);
}
#endif

#if defined(SKY_BOUNCE) && !defined(SKY_OCCLUSION_NO_GROUND)
// bounce_light for a point of a thing on the ground whose object_sky_seen
// is seen (worked out once: not the layers walked again)
vec3 object_bounce(vec3 position, vec3 normal, float seen)
{
	if (sky_bounce.y < 0.5 || ground_map.z < 0.5)
	{
		return vec3(0.0);
	}
	return bounce_light(position, normal, sky_hidden_raw(seen));
}
#endif

#ifdef SKY_BOUNCE
// Both at once for position, above meters over the ground (one walk through
// the layers): rgb the light sent back onto normal, a the sky seen (by the
// strength: sky_seen)
vec4 sky_light_at(vec3 position, float above, vec3 normal)
{
	if (sky_occlusion.y < 0.5)
	{
		return vec4(0.0, 0.0, 0.0, 1.0);
	}
	float raw = sky_seen_raw_above(position.xz, above, true);

	return vec4(bounce_light(position, normal, sky_hidden_of_raw(raw)), sky_seen(raw));
}
#endif
