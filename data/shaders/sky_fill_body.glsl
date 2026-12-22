// The sky's light by the card's own rays, what sky_fill.comp (a square of
// the sky's occlusion's own texels, a trial) and sky_window.comp (the fine
// window round the eye) share: the block, what they read, and point_light,
// the light that comes to a point.
//
// From the point a ray to each of the sky's directions, and each brings
// what it meets first, no more:
//
//   nothing, and the land not in its way either: the sky's light, white
//   a leaf: the leaf's colour, of the light a leaf lets through
//   anything else (a wall, a trunk, a rock, the land): its colour, of the
//   light such a thing sends back
//
// and the point's is their mean, each by how its ray faces the point's
// surface, never less than the least a place is let have (a place no ray
// leaves is not black: what stood on it may go). The objects are the
// scene's structure's (ray_scene.h: every triangle of it stops a ray here,
// a leaf's card whole), the colours their parts' looks (objects.c,
// ray_part_look); the land is marched over its heights, as sky_rays.comp
// does, not met in the structure (its patch there is too coarse).
//
// A point under a thing's skin (a rock's foot) starts from where it comes
// out above: found by a ray straight up, which meets the thing from behind.
//
// Wants, defined before it: FILL_SAMPLERS, how many textures the shader
// reads (the first of them the terrain's heights); its buffers come after.

layout(set = TEXTURE_SET, binding = 0) uniform sampler2D height_texture;   // R32F, meters: the terrain's points

// The sky's directions (towards it, unit)
layout(std430, set = READONLY_SET, binding = FILL_SAMPLERS) readonly buffer direction_buffer { vec4 directions[]; };
// The models' parts (objects.c's ray_part_record_t: two addresses, not
// read here, the picture's slot and the part's look), PARTS_A_MODEL a
// model, by the number its instance carries
struct ray_part_t
{
	uvec2 indices;
	uvec2 vertices;
	uint slot;
	uint look;
	float unpack_uv[4];            // (not read here; four floats, each by itself: the record is 40 bytes)
};
layout(std430, set = READONLY_SET, binding = FILL_SAMPLERS + 1) readonly buffer part_buffer { ray_part_t ray_parts[]; };

// (the scene's structure: where gpu_table_rays puts it for a compute shader)
layout(set = 3, binding = 2) uniform accelerationStructureEXT scene_rays;

layout(std140, set = UNIFORM_SET, binding = 0) uniform fill_block
{
	int first_point;               // sky_fill.comp: this dispatch's first texel (counted along the rectangle's rows)
	int point_count;               // and how many (the rest of the last group does nothing); sky_window.comp: how many tiles
	int direction_count;
	int map_size;                  // the terrain's points a side
	int rect_x;                    // sky_fill.comp: the rectangle of the ground's texels worked out
	int rect_y;
	int rect_width;
	int ground_size;               // the ground's texels a side; sky_window.comp: the window's
	float cell_size;               // the terrain's (meters)
	float highest;                 // its highest point (meters): a ray above it is out
	float terrain_step_cells;      // the march's first step, in cells
	float terrain_step_growth;     // and how much longer each is than the way gone
	float ray_meters;              // how far a ray goes through the objects
	float leaf_light;              // of the light on a leaf, what comes through
	float reflected;               // of the sky's light on a thing, what it sends back
	float least_light;             // the least a point is let have
	vec4 plain_colour;             // the land's, and a thing's whose picture could not be read
	vec4 window;                   // sky_window.comp: x a texel's side (m), y how high over the ground its other value is (m), z 1: only laid down from the coarse map (no rays), w the coarse layers' first height (m)
};

#define PARTS_A_MODEL 16u
#define LOOK_LEAF 0x01000000u
#define LOOK_CLOSED 0x02000000u
#define LOOK_PLANT 0x04000000u
#define LOOK_UNKNOWN 0x08000000u
// (ray_scene.h: the objects, not the ground's patch)
#define MASK_OBJECTS 0x02u
// How far off the surface a ray starts (m), how far up a way out of a
// thing is looked for, how often, and how near its skin must be for a
// thing open underneath to count as one the texel is under
#define LIFT_METERS 0.05
#define RISE_METERS 30.0
#define RISES 4
#define SKIN_METERS 1.5

// The terrain's height at a point (terrain.c's terrain_sample_height_meters:
// between its four points)
float terrain_height(float world_x, float world_z)
{
	float most = float(map_size - 1);
	float at_x = clamp(world_x / cell_size, 0.0, most);
	float at_z = clamp(world_z / cell_size, 0.0, most);
	ivec2 cell = ivec2(int(at_x), int(at_z));
	ivec2 next = min(cell + 1, ivec2(map_size - 1));
	float fraction_x = at_x - float(cell.x);
	float fraction_z = at_z - float(cell.y);
	float height_00 = texelFetch(height_texture, cell, 0).r;
	float height_10 = texelFetch(height_texture, ivec2(next.x, cell.y), 0).r;
	float height_01 = texelFetch(height_texture, ivec2(cell.x, next.y), 0).r;
	float height_11 = texelFetch(height_texture, next, 0).r;

	return mix(mix(height_00, height_10, fraction_x), mix(height_01, height_11, fraction_x), fraction_z);
}

// Whether the land itself is in the ray's way: marched over its heights,
// each step longer (sky_rays.comp's)
bool terrain_blocks(vec3 origin, vec3 direction)
{
	float extent = float(map_size) * cell_size;
	float first_step = terrain_step_cells * cell_size;
	float distance = first_step;

	for (int steps = 0; steps < 4096; steps++)
	{
		vec3 point = origin + direction * distance;

		if (point.y > highest || point.x < 0.0 || point.z < 0.0 || point.x > extent || point.z > extent)
		{
			return false;
		}
		if (point.y < terrain_height(point.x, point.z))
		{
			return true;
		}
		distance += max(first_step, distance * terrain_step_growth);
	}
	return false;
}

// What a ray from origin meets first among the objects, within far: false
// if nothing. Its part's look, how far, the instance, and whether it was
// met from behind
bool first_met(vec3 origin, vec3 direction, float far, out uint look, out float distance, out int instance, out bool from_behind)
{
	rayQueryEXT query;

	look = 0u;
	distance = far;
	instance = -1;
	from_behind = false;
	// (every triangle stops it: no shader asked of a leaf's card)
	rayQueryInitializeEXT(query, scene_rays, gl_RayFlagsOpaqueEXT, MASK_OBJECTS, origin, 0.0, direction, far);
	while (rayQueryProceedEXT(query))
	{
	}
	if (rayQueryGetIntersectionTypeEXT(query, true) != gl_RayQueryCommittedIntersectionTriangleEXT)
	{
		return false;
	}
	look = ray_parts[uint(rayQueryGetIntersectionInstanceCustomIndexEXT(query, true)) * PARTS_A_MODEL
		+ uint(rayQueryGetIntersectionGeometryIndexEXT(query, true))].look;
	distance = rayQueryGetIntersectionTEXT(query, true);
	instance = rayQueryGetIntersectionInstanceIdEXT(query, true);
	from_behind = !rayQueryGetIntersectionFrontFaceEXT(query, true);
	return true;
}

// A look's colour (the land's where its picture could not be read)
vec3 look_colour(uint look)
{
	if ((look & LOOK_UNKNOWN) != 0u)
	{
		return plain_colour.rgb;
	}
	return vec3(float(look & 0xFFu), float((look >> 8) & 0xFFu), float((look >> 16) & 0xFFu)) / 255.0;
}

// The light that comes to a point: origin just off its surface, which
// faces normal. Red, green, blue, and how it was come by (1: as it lies;
// 2: from where it comes out of a thing; 0: it could not be brought out,
// the least light)
vec4 point_light(vec3 origin, vec3 normal)
{
	const vec3 up = vec3(0.0, 1.0, 0.0);
	float how = 1.0;

	// Under a thing's skin: up to where it comes out. It is under one where
	// the way up meets a closed thing from behind and so does the way
	// down, the same thing (shut all round), or the skin above is near (a
	// rock with no underside); a plant's trunk is left as it is, and so is
	// the ground under a roof, whose underside is far and has nothing of
	// it below
	for (int rise = 0; rise < RISES; rise++)
	{
		uint look;
		float distance;
		int instance;
		bool from_behind;

		if (!first_met(origin, up, RISE_METERS, look, distance, instance, from_behind) || !from_behind
			|| (look & LOOK_CLOSED) == 0u || (look & LOOK_PLANT) != 0u)
		{
			break;
		}
		uint look_below;
		float distance_below;
		int instance_below;
		bool behind_below;
		bool shut = first_met(origin, -up, RISE_METERS, look_below, distance_below, instance_below, behind_below)
			&& behind_below && instance_below == instance;

		if (!shut && distance > SKIN_METERS)
		{
			break;
		}
		origin += up * (distance + LIFT_METERS);
		normal = up;
		how = 2.0;
		if (rise == RISES - 1)
		{
			how = 0.0;
		}
	}
	vec3 seen = vec3(0.0);
	float all = 0.0;

	for (int d = 0; d < direction_count && how > 0.0; d++)
	{
		vec3 direction = directions[d].xyz;
		float facing = dot(normal, direction);
		uint look;
		float distance;
		int instance;
		bool from_behind;

		if (facing <= 0.0)
		{
			continue;
		}
		all += facing;
		if (first_met(origin, direction, ray_meters, look, distance, instance, from_behind))
		{
			seen += facing * look_colour(look) * ((look & LOOK_LEAF) != 0u ? leaf_light : reflected);
		}
		else if (terrain_blocks(origin, direction))
		{
			seen += facing * plain_colour.rgb * reflected;
		}
		else
		{
			seen += vec3(facing);
		}
	}
	vec3 light = all > 1e-4 ? seen / all : vec3(0.0);
	float most = max(light.r, max(light.g, light.b));

	// (the least: of the colour it has, white if it has none)
	if (most < least_light)
	{
		light = most > 1e-4 ? light * (least_light / most) : vec3(least_light);
	}
	return vec4(light, how);
}
