#version 450
// Plaster on a wall (see plaster.vert): its color, its normal map
// (OpenGL's, green up) on the face that looks out, its ARM's occlusion
// darkening the ambient and its roughness a little shine, lit as the
// solids are (solid.frag)

layout(location = 0) in vec3 in_world_position;
layout(location = 1) in vec3 in_world_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec4 in_light_position;
layout(location = 4) in vec3 in_across;
layout(location = 5) in vec3 in_up;
layout(location = 6) in vec3 in_face;

layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2DShadow shadow_map;
layout(set = 2, binding = 1) uniform sampler2D color_picture;
layout(set = 2, binding = 2) uniform sampler2D normal_picture;
layout(set = 2, binding = 3) uniform sampler2D arm_picture;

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
	vec3 geometric = normalize(in_world_normal);
	vec3 albedo = pow(texture(color_picture, in_uv).rgb, vec3(2.2));
	vec3 arm = texture(arm_picture, in_uv).rgb;
	vec3 normal = geometric;
	float facing_sun;
	float shadow;
	vec3 ambient;
	vec3 color;

	// (the map on the face looking out; the back and the edges as they are)
	if (dot(geometric, in_face) > 0.5)
	{
		vec3 bent = texture(normal_picture, in_uv).xyz * 2.0 - 1.0;

		normal = normalize(normalize(in_across) * bent.x + normalize(in_up) * bent.y + geometric * bent.z);
	}
	facing_sun = max(dot(normal, sun_direction.xyz), 0.0);
	shadow = dot(geometric, sun_direction.xyz) > 0.0 ? sun_visible() : 0.0;
	ambient = mix(ground_color.rgb, sky_color.rgb, 0.5 + 0.5 * normal.y);
	color = albedo * (ambient * 0.85 * arm.r + sun_color.rgb * facing_sun * shadow);
	// A little shine, the less the rougher
	{
		vec3 to_eye = normalize(eye.xyz - in_world_position);
		vec3 halfway = normalize(to_eye + sun_direction.xyz);
		float smooth_part = 1.0 - arm.g;

		color += sun_color.rgb * shadow * 0.04 * smooth_part * pow(max(dot(normal, halfway), 0.0), mix(8.0, 96.0, smooth_part)) * facing_sun;
	}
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
