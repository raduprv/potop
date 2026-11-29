#version 450
// A skinned mesh: its picture (cut out where it is clear), lit as the
// solids are (solid.frag), from both sides (the foliage's cards)

layout(location = 0) in vec3 in_world_position;
layout(location = 1) in vec3 in_world_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec4 in_light_position;

layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2DShadow shadow_map;
layout(set = 2, binding = 1) uniform sampler2D picture;

layout(set = 3, binding = 0) uniform light_block
{
	vec4 sun_direction;
	vec4 sun_color;
	vec4 sky_color;
	vec4 ground_color;
	vec4 fog_color;
	vec4 eye;
	vec4 shadow_texel;
	vec4 flash_position;
	vec4 flash_color;
};

float sun_visible()
{
	vec3 position = in_light_position.xyz / in_light_position.w;
	vec2 coordinates = vec2(0.5 + 0.5 * position.x, 0.5 - 0.5 * position.y);
	float lit = 0.0;

	if (any(lessThan(coordinates, vec2(0.0))) || any(greaterThan(coordinates, vec2(1.0))) || position.z > 1.0)
	{
		return 1.0;
	}
	for (int y = -1; y <= 1; y++)
	{
		for (int x = -1; x <= 1; x++)
		{
			lit += texture(shadow_map, vec3(coordinates + vec2(x, y) * shadow_texel.x * 1.2, position.z));
		}
	}
	return lit / 9.0;
}

void main()
{
	vec4 texel = texture(picture, in_uv);
	vec3 normal = normalize(in_world_normal) * (gl_FrontFacing ? 1.0 : -1.0);
	vec3 albedo;
	float facing_sun;
	float shadow;
	vec3 ambient;
	vec3 color;

	if (texel.a < 0.5)
	{
		discard;
	}
	albedo = pow(texel.rgb, vec3(2.2));
	facing_sun = max(dot(normal, sun_direction.xyz), 0.0);
	shadow = facing_sun > 0.0 ? sun_visible() : 0.0;
	ambient = mix(ground_color.rgb, sky_color.rgb, 0.5 + 0.5 * normal.y);
	color = albedo * (ambient * 0.85 + sun_color.rgb * facing_sun * shadow);
	if (flash_position.w > 0.0)
	{
		vec3 to_flash = flash_position.xyz - in_world_position;
		float distance_squared = dot(to_flash, to_flash);

		color += albedo * flash_color.rgb * max(dot(normal, to_flash * inversesqrt(max(distance_squared, 0.0001))), 0.0)
			/ (1.0 + distance_squared);
	}
	color = color / (1.0 + color * 0.25);
	out_color = vec4(pow(clamp(color, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
