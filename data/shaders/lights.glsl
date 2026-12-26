// Local lights (see src/lights.h): fires, torches, candles. They cast
// shadows where the shader is compiled with LIGHT_SHADOWS (the card has
// rays: light_seen below) and the header says so; else none. The CPU
// sorts them into clusters (the screen in tiles, each
// tile cut in slices by the distance from the eye); a pixel looks only at
// the lights of its own cluster. Include after scene.glsl, with
// LIGHT_BINDING the fragment shader's first storage buffer slot (its
// sampler count).

layout(std430, set = TEXTURE_SET, binding = LIGHT_BINDING) readonly buffer light_buffer
{
	uvec4 light_layout;                  // tiles across, tiles down, slices, how many lights
	vec4 light_slicing;                  // x: the first slice's end (meters), y: slices per log of the distance, z: how many decals are in view (decals.glsl), w: the darkness (0 day .. 1 night)
	vec4 light_screen;                   // xy: the scene pass's width and height in pixels (0: no clusters), z: how many of the lights are no room's (indoor) light, w: above 0.5, the lights cast shadows (the rays' scene is there: LIGHT_SHADOWS)
	vec4 light_data[];                   // per light: position and radius, color (linear, intensity in), then its side (xyz: the way it faces, w: above 0, one sided: lighting only what is in front of the plane that far behind it, facing that way)
};

layout(std430, set = TEXTURE_SET, binding = LIGHT_BINDING + 1) readonly buffer cluster_buffer
{
	uint cluster_data[];                 // per cluster four words (lights.c), the indices, then the decals (decals.glsl)
};

// The cluster of this pixel, point its place in the world (lights.c: the
// screen in tiles, each cut in slices by the distance from the eye); false
// when there are none (no layout: an editor's empty buffers). The tile
// from gl_FragCoord (the framebuffer's top row first; the tiles count from
// the bottom, as clip space's y), not by projecting point again. A cluster
// has four words: its lights' first index and count, its decals'
// (decals.glsl)
bool cluster_of(vec3 point, out uint cluster)
{
	cluster = 0u;
	if (light_layout.x == 0u || light_screen.x <= 0.0 || light_screen.y <= 0.0)
	{
		return false;
	}
	vec2 screen = clamp(vec2(gl_FragCoord.x / light_screen.x, 1.0 - gl_FragCoord.y / light_screen.y), 0.0, 0.9999);
	uint tile_x = uint(screen.x * float(light_layout.x));
	uint tile_y = uint(screen.y * float(light_layout.y));
	float distance_to_eye = length(point - eye_position);
	uint slice = distance_to_eye <= light_slicing.x ? 0u
		: min(uint(log(distance_to_eye / light_slicing.x) * light_slicing.y), light_layout.z - 1u);

	cluster = (slice * light_layout.y + tile_y) * light_layout.x + tile_x;
	return true;
}

#ifdef LIGHT_SHADOWS
// The rays' scene (the texture table's set: ray_scene.h), and whether a
// light is seen from a point: one ray towards it, stopped short of it by
// LIGHT_SHADOW_CORE_METERS (the lamp, the logs, the candle it sits in are
// not in its way), from a little off the surface. What is cut out (the
// leaves' cards) is not asked: a crown lets the light through, its trunk
// and boughs do not. Fronts alone of what is one sided (the ground: not
// met from beneath). 1 seen, 0 hidden; hard
layout(set = 4, binding = 2) uniform accelerationStructureEXT light_rays;
#define LIGHT_SHADOW_CORE_METERS 0.3
// (how far along the ray what is met does not count: 0, but for what is
// drawn other than the rays' scene has it, the plants: plant_body.glsl)
#ifndef LIGHT_SHADOW_START_METERS
#define LIGHT_SHADOW_START_METERS 0.0
#endif

float light_seen(vec3 point, vec3 normal, vec3 to_light, float distance_squared)
{
	float away = sqrt(distance_squared);
	float reach = away - LIGHT_SHADOW_CORE_METERS;

	if (light_screen.w < 0.5 || reach <= 0.05 + LIGHT_SHADOW_START_METERS)
	{
		return 1.0;
	}
	rayQueryEXT query;
	// (off the surface more so far from the eye, as the occlusion's rays)
	vec3 origin = point + normal * (0.03 + 0.004 * length(point - eye_position));

	rayQueryInitializeEXT(query, light_rays,
		gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsCullBackFacingTrianglesEXT | gl_RayFlagsCullNoOpaqueEXT, 0xFF, origin,
		LIGHT_SHADOW_START_METERS, to_light / away, reach);
	while (rayQueryProceedEXT(query))
	{
	}
	return rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionTriangleEXT ? 0.0 : 1.0;
}
#endif

// How much of the sky the point lit sees (0..1), for the indoor lights
// (lights.h: a room's light, where the sky's occlusion leaves it none):
// set before local_light is called by the shaders that have it (the
// objects', the buildings', the terrain's). 1, as it is left by the
// others: no indoor light
float local_light_sky_seen = 1.0;

// The light the local lights give a point, facing normal: what to multiply
// the albedo by. An indoor light (its colour's w above 0) gives the sky's
// own light round about, as far as the point sees none of the sky itself,
// evenly over its room (no square law: it stands for the light that comes
// in by the windows and off the walls, not for a flame) and only to what
// faces it (the wall's face inside; not its face outside, as lit as it
// was). wrap: 0 for solid things; above 0, light that comes
// round from behind (leaves let it through)
vec3 local_light(vec3 point, vec3 normal, float wrap)
{
	uint cluster;

#ifdef LOCAL_LIGHT_NO_INDOOR
	// (what takes no room's light, leaves, the water: by day near a house
	// those are all the lights there are, and its cluster need not be found)
	if (light_screen.z < 0.5)
	{
		return vec3(0.0);
	}
#endif
	if (light_layout.w == 0u || !cluster_of(point, cluster))
	{
		return vec3(0.0);
	}
	uint first = cluster_data[4u * cluster];
	uint count = cluster_data[4u * cluster + 1u];
	vec3 total = vec3(0.0);

	for (uint i = 0u; i < count; i++)
	{
		uint index = cluster_data[first + i];
		vec4 position_radius = light_data[3u * index];
		vec3 to_light = position_radius.xyz - point;
		float distance_squared = dot(to_light, to_light);
		float reach = distance_squared / (position_radius.w * position_radius.w);

		// (most of a cluster's lights do not reach the point: the rest of
		// one is read only if it does)
		if (reach >= 1.0)
		{
			continue;
		}
		vec4 color_kind = light_data[3u * index + 1u];
		vec3 color = color_kind.rgb;
		float window = 1.0 - reach * reach;

		if (color_kind.a > 0.5)
		{
#ifdef LOCAL_LIGHT_NO_INDOOR
			continue;
#else
			float towards = dot(normal, to_light * inversesqrt(max(distance_squared, 1e-6)));

			total += sky_color * ambient_intensity * color * (1.0 - clamp(local_light_sky_seen, 0.0, 1.0))
				* window * window * smoothstep(-0.2, 0.3, towards);
			continue;
#endif
		}
		vec4 side = light_data[3u * index + 2u];
		// The square law, softened near the light (it is not a point) and
		// brought smoothly to nothing at its radius
		float falloff = window * window / (distance_squared + 0.25);
		float facing = dot(normal, to_light * inversesqrt(max(distance_squared, 1e-6)));

		facing = max(facing * (1.0 - wrap) + wrap, 0.0);
		// (one sided, a window's: only in front of its wall, coming in
		// over 20 cm; the wall itself just in front, lit grazing)
		float in_front = side.w > 0.0 ? smoothstep(0.0, 0.2, side.w - dot(to_light, side.xyz)) : 1.0;

		float amount = falloff * facing * in_front;

#ifdef LIGHT_SHADOWS
		// (a ray only for light that is worth one)
		if (amount * max(color.r, max(color.g, color.b)) > 0.003)
		{
			amount *= light_seen(point, normal, to_light, distance_squared);
		}
#endif
		total += color * amount;
	}
	return total;
}
