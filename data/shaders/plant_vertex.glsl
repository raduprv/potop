// plant.vert's body (and wreck_plant.vert's, with WRECK_SKIN): see below

// (the sky's two textures first: the draws' order buffer after them)
#define DRAW_ORDER_BINDING 2
#include "common.glsl"
#include "scene.glsl"
#include "plant_parts.glsl"
#define SKY_VERTEX_BINDING 0
#include "sky_vertex.glsl"

// A plant's vertex shader (tools/potop_plant's trees, bushes and small
// plants; object_format.h, OBJECT_FILE_PLANT): object.vert's, with what
// each vertex is on the plant (plant_data) handed on to plant.frag.
//
// As object.vert:
//
// Model vertices are already in game axes (Y up, meters); the object is
// turned by its rotation (a quaternion: its yaw, or whatever the physics
// made of it), scaled and moved to its place on the map.
// Drawn instanced: the placement comes per object, from the instance buffer,
// together with how far the object has faded out (near its draw distance).
//
// Plants move in the wind (none of it is real: the physics and the shadows
// keep them still): the whole plant leans with it, more the higher up (with
// the square of the height, so the foot stays), the lean swelling in gusts
// that roll downwind as waves (a plant's place decides when one reaches
// it) and swinging a little on its own, only as far as the wind is over its
// stiffness (a bush stands still in a breeze); the leaves (cut out
// materials) shake fast besides, each card from its foot.
//
// The seasons are not drawn (taken out of the engine, to be made again
// another way): a plant is its own pictures all year, and the snow baked
// into its model, lying on its boughs, is never there (object_model.c
// leaves its triangles out; the vertices carry nothing of it).
//
// WRECK_SKIN (wreck_plant.vert): a breakable tree's own mesh while it
// stands (side_projects/common/wreck_skin.h, engine/wreck_looks.c), drawn
// as the plant it was: the vertices are in the tree's frame as put up
// (turned, scaled, from its foot), each riding the piece that holds it (a
// piece's place: its body's, from the pieces' buffer, as wreck_skin.vert
// has them); the one instance is the tree's foot, turn and size, for the
// wind and the sky, which go as they went on the plant.

// (PACKED_VERTICES, plant_packed.vert: the vertices packed, object_model.h's
// OBJECT_MODEL_PACKED_BYTES; a trial. What unpacks them is the model's, in
// the draw's record: with the texture table alone)
#if defined(PACKED_VERTICES) && defined(MATERIAL_TABLE)
layout(location = 0) in vec3 packed_position;            // -1..1 of its model's box's greatest half side, from the box's middle
layout(location = 1) in vec3 packed_normal;
layout(location = 2) in vec2 packed_uv;                  // 0..1 of its model's uvs' range
vec3 model_position;
vec3 model_normal;
vec2 model_uv;
#else
layout(location = 0) in vec3 model_position;
layout(location = 1) in vec3 model_normal;
layout(location = 2) in vec2 model_uv;
#endif
layout(location = 3) in vec4 instance_placement;         // x, y, z of the origin, size
layout(location = 4) in vec4 instance_rotation;          // quaternion (x, y, z, w)
layout(location = 5) in float instance_fade;             // 1 = fully there, 0 = gone
layout(location = 6) in vec4 model_tangent;              // along the texture's U; w: the bitangent's sign
layout(location = 7) in vec4 plant_data;                 // along its branch or card, height on the plant, its own number, out in the crown or thickness
#ifdef WRECK_SKIN
layout(location = 9) in uint model_piece;                // the piece holding it (0xfffffffe: none, it never moves: in the world's frame)
layout(location = 10) in uint model_partner;             // a cap's other piece (0xffffffff: none)

layout(std430, set = TEXTURE_SET, binding = 2) readonly buffer pieces_block
{
	vec4 pieces[];                 // two a piece: position (w: there), turn
};
#endif

// (compiled for the texture table, common.glsl's MATERIAL_TABLE: the wind
// alone pushed, once for all the plants' draws; what is the draw's own,
// plant and cut_out, from its record's words 1 to 8, read in main)
#ifdef MATERIAL_TABLE
layout(std140, set = UNIFORM_SET, binding = 1) uniform wind_block
{
	vec4 wind;
	vec4 gusts;
};
vec4 plant;
vec4 cut_out;
#else
layout(std140, set = UNIFORM_SET, binding = 1) uniform wind_block
{
	vec4 wind;                     // xy: where it blows towards (x, z); z: how hard (0..1); w: time (seconds)
	vec4 gusts;                    // x: 2 pi over the gusts' spacing (per meter); y: how fast they roll (m/s); z: how many pixels a meter is a meter off (the voxels)
	vec4 plant;                    // x: its top's lean in a gale (meters at size 1); y: its leaves' shaking (meters); z: its lowest point; w: its height
	vec4 cut_out;                  // x: 1 for a cut out material (the leaves shake); y: not used; z: its stiffness (0..1); w: 2 for its fruit (each shakes as one)
};
#endif

layout(location = 0) out vec3 world_position;
layout(location = 1) out vec3 world_normal;
layout(location = 2) out vec2 texture_uv;
layout(location = 3) out vec4 shadow_position;
layout(location = 4) out vec4 near_shadow_position;
layout(location = 5) flat out float fade;
#ifdef PLANT_FAR
layout(location = 6) out vec4 far_color;                // its colour, all told (linear); w: how much of it is green tissue
layout(location = 8) flat out float leaf;               // 1 a leaf, 0 wood
#else
layout(location = 6) out vec4 world_tangent;
layout(location = 8) out vec4 plant_info;               // plant_data, as given
#endif
layout(location = 11) out float haze;                   // how much the haze hides it (scene.glsl's haze_amount, per vertex: it changes slowly over a blade, a card, a picture)
// How much of the sun gets to this leaf through its own crown (0..1; 1 for
// bark): see crown_sun_at
layout(location = 12) out float crown_sun;
// How deep in the crown a leaf is (the model tangent's size, tools/potop_plant;
// 1: not at all). Of its own, not left for the fragment shader to take from
// world_tangent.w: that one keeps the bitangent's sign, and between two
// vertices of opposite signs (a piece of foliage twisted round) it passes
// through nothing: a dark band over the leaf with a thin light line in it
layout(location = 13) out float crown_depth;
layout(location = 10) out float sky_light;             // the sky seen: sky_vertex.glsl

// How much foliage the sun's light goes through: a crown's radius of it
// takes e to the minus leaf_light.w of the sun (scene.glsl; the settings'
// crown_shade. At 1.2 the crown's middle gets a third of the sun, its far
// side a tenth; 0: none of this). On top of the shade the plants are grown
// with (tools/plant_grow.c's occlude_crown) the dark leaved ones came out
// too dark at 1.2; with none, the leaves' let-through sun had nothing to
// stop it on a crown's far side
// The sun left at a leaf by the crown it is in. A leaf lit as if it stood
// alone has no crown about it: the side turned from the sun came out as
// bright as the lit one, and a tree was one flat green. The crown is taken
// for a ball: the leaf's place in it is the way out of its middle (its
// normal is the crown's: that way and some up, tools/plant_grow.c's
// crown_normal) times how far out it is (the plant's own count, across;
// the top and the bottom are out too); the sun's light went the length from
// the ball's skin to there, and that much foliage took of it. Lit from
// behind, a crown is dark with a bright rim: the leaves of its outline have
// little of it between them and the sun
float crown_sun_at(vec3 crown_normal, float out_in_crown, vec3 towards_sun)
{
	vec3 normal = normalize(crown_normal);
	// (the normal is the way out and 0.7 up, made one long: the way out
	// of it again)
	float size = 0.7 * normal.y + sqrt(0.49 * normal.y * normal.y + 0.51);
	// (size is what makes it one long)
	vec3 way_out = size * normal - vec3(0.0, 0.7, 0.0);
	vec3 place = way_out * clamp(max(out_in_crown, abs(way_out.y)), 0.0, 1.0);
	float along = dot(place, towards_sun);
	float through_crown = -along + sqrt(max(along * along + 1.0 - dot(place, place), 0.0));

	return exp(-leaf_light.w * through_crown);
}

#if defined(PLANT_FAR) && defined(MATERIAL_TABLE)
// The colour of the far foliage and wood: the vertex's own (its tangent's
// three, tools/plant_grow.c), and what plant_body.glsl does to the near
// ones' a pixel: the leaves' own shades and the new growth, the wood's moss
// on its north side (as much as its patches come to over all of it)
vec4 far_color_at(vec3 picture_color, vec3 normal)
{
	// (the material's: x: the moss, y: the lighter tips, z: 1 leaves)
	vec4 parameters = draw_record_vec4(9u);
	vec3 albedo = color_to_light(picture_color);

	if (parameters.z > 0.5)
	{
		float tissue = leaf_tissue(albedo);

		if (!plant_part_off(PLANT_PART_LEAF_COLOUR))
		{
			float tip = smoothstep(0.5, 0.97, plant_data.x) * parameters.y;
			vec3 young = vec3(0.16, 0.34, 0.035) / 0.28 * dot(albedo, vec3(0.3, 0.59, 0.11)) * 1.25;

			// (not the voxels': theirs is all in the colour)
			albedo *= cut_out.y > 0.5 ? 1.0 : 0.88 + 0.24 * plant_data.z;
			albedo = mix(albedo, young, clamp(tip * 0.6, 0.0, 0.5));
		}
		return vec4(albedo, tissue);
	}
	if (parameters.x > 0.0 && !plant_part_off(PLANT_PART_MOSS_SNOW))
	{
		const float PATCHES = 0.65;           // the moss's patches, over all of it
		float amount = parameters.x * smoothstep(-0.25, 0.5, dot(normal.xz, aurora.xy)) * (0.35 + 0.65 * clamp(plant_data.w, 0.0, 1.0))
			* (0.45 + 0.55 * (1.0 - plant_data.y)) * PATCHES * (1.0 + 1.2 * (1.0 - sky_light));

		albedo = mix(albedo, vec3(0.035, 0.055, 0.018), clamp(amount * 1.1, 0.0, 0.7));
	}
	return vec4(albedo, 0.0);
}
#endif

// The sky seen at a vertex (without the colour of its light, which the
// plants do not take: the ground's texture read only near the ground)
float plant_sky_light(vec3 position, float above)
{
	// (left out: all the sky seen)
	if (plant_part_off(PLANT_PART_SKY_LIGHT) || sky_occlusion.y < 0.5)
	{
		return 1.0;
	}
	return sky_seen(sky_seen_raw_above(position.xz, above, false));
}

vec3 rotate(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);

	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

#ifdef WRECK_SKIN
// Its piece is there; and a cap only once its piece and the one on its
// other side have parted (wreck_skin.vert's)
bool there()
{
	if (model_piece == 0xfffffffeu)
	{
		return true;
	}
	if (pieces[model_piece * 2u].w < 0.5)
	{
		return false;
	}
	if (model_partner != 0xffffffffu && pieces[model_partner * 2u].w > 0.5 && pieces[model_partner * 2u] == pieces[model_piece * 2u]
		&& pieces[model_partner * 2u + 1u] == pieces[model_piece * 2u + 1u])
	{
		return false;
	}
	return true;
}
#endif

// How far the wind has moved a vertex (at position on the plant, sagged)
// at its clock (wind.w)
vec3 wind_offset(float clock, vec3 position)
{
	if (wind.z <= 0.0 || (plant.x <= 0.0 && plant.y <= 0.0))
	{
		return vec3(0.0);
	}
	float size = instance_placement.w;
	float height = clamp((position.y - plant.z) / max(plant.w, 0.01), 0.0, 1.0);
	float own_phase = fract(sin(dot(instance_placement.xz, vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
	float travel = dot(instance_placement.xz, wind.xy) * gusts.x - clock * gusts.x * gusts.y;
	float gust = clamp(0.5 + 0.35 * sin(travel) + 0.15 * sin(travel * 2.7 + 1.3), 0.0, 1.0);
	// How hard it blows here now (the gusts rolling over it), and how
	// much of that bends the plant: nothing up to its stiffness, then
	// with the square of what is over it (the wind's push grows with its
	// speed squared; a stiff bush stands still but in a storm's gusts)
	float stiffness = clamp(cut_out.z, 0.0, 0.95);
	float blowing = wind.z * (0.3 + 0.7 * gust);
	float over = clamp((blowing - stiffness) / (1.0 - stiffness), 0.0, 1.0);
	float lean = over * over + 0.1 * over * sin(clock * (1.5 + 0.5 * own_phase / 6.2831853) + own_phase);
	vec2 push = wind.xy * plant.x * size * height * height * lean;
	// Leaning, the top comes down a little (it bends, it does not stretch)
	float drop = dot(push, push) / max(2.0 * height * plant.w * size, 0.05);
	vec3 offset = vec3(push.x, -drop, push.y);

	// The leaves shake whatever the stiffness, each card as one (its own
	// number its phase), from its foot (still: on its branch) to its
	// tip (the most)
	if (cut_out.x > 0.5 && plant.y > 0.0)
	{
		float card_phase = plant_data.z * 6.2831853 * 7.0 + own_phase;
		vec3 shake = vec3(sin(clock * 11.0 + card_phase), 0.6 * sin(clock * 13.0 + card_phase * 1.3),
			cos(clock * 9.0 + card_phase * 0.7));

		offset += shake * plant.y * size * plant_data.x * wind.z * (0.3 + 0.7 * gust);
	}
	// Its fruit with the leaves round it: each as one (all its vertices and
	// its stalk's one number, the grower's), its stalk from still at the
	// branch to as much as the fruit (along it)
	else if (cut_out.w > 1.5 && plant.y > 0.0)
	{
		float fruit_phase = plant_data.z * 6.2831853 * 7.0 + own_phase;
		vec3 shake = vec3(sin(clock * 11.0 + fruit_phase), 0.4 * sin(clock * 13.0 + fruit_phase * 1.3),
			cos(clock * 9.0 + fruit_phase * 0.7));

		offset += shake * plant.y * size * 0.6 * plant_data.x * wind.z * (0.3 + 0.7 * gust);
	}
	return offset;
}

void main()
{
	pass_draw_number();
#if defined(PACKED_VERTICES) && defined(MATERIAL_TABLE)
	{
		vec4 unpack_place = draw_record_vec4(32u);
		vec4 unpack_uv = draw_record_vec4(36u);

		model_position = packed_position * unpack_place.w + unpack_place.xyz;
		model_normal = normalize(packed_normal);
		model_uv = packed_uv * unpack_uv.zw + unpack_uv.xy;
	}
#endif
#ifdef MATERIAL_TABLE
	plant = draw_record_vec4(1u);
	cut_out = draw_record_vec4(5u);
#endif
#ifndef PLANT_FAR
	plant_info = plant_data;
#endif
#ifdef WRECK_SKIN
	bool gone = !there();
#else
	bool gone = false;
#endif
#ifdef PLANT_FAR
	// A voxel smaller than a pixel is drawn as one, and as many of them left
	// out as make up for it: the crown stays as thick, of fewer and fewer
	// the farther it is. Asked first of all (by the plant's own distance, all
	// of its voxels and their corners alike): the most of them are left out
	// far away, and nothing of what follows is worked out for those
	float voxel_side = plant_data.x * instance_placement.w;

	if (cut_out.y > 0.5)
	{
		float pixel = length(instance_placement.xyz - eye_position) / max(gusts.z, 1.0);

		gone = voxel_side < pixel && plant_data.z * pixel * pixel > voxel_side * voxel_side;
		voxel_side = max(voxel_side, pixel);
	}
#endif
	// (its piece gone: out of view, all its corners, nothing of it drawn)
	if (gone)
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		world_position = vec3(0.0);
		world_normal = vec3(0.0, 1.0, 0.0);
		sky_light = 1.0;
#ifndef PLANT_FAR
		world_tangent = vec4(1.0, 0.0, 0.0, 1.0);
#endif
		crown_depth = 1.0;
		texture_uv = vec2(0.0);
		shadow_position = vec4(0.0);
		near_shadow_position = vec4(0.0);
		fade = 1.0;
		return;
	}
#ifdef WRECK_SKIN
	// (back into the plant's own frame, for the wind; then where its piece
	// is)
	vec3 position = rotate(vec4(-instance_rotation.xyz, instance_rotation.w), model_position) / max(instance_placement.w, 1e-4);
	vec3 turned = rotate(instance_rotation, position) * instance_placement.w;
	vec4 piece_place = model_piece == 0xfffffffeu ? vec4(0.0) : pieces[model_piece * 2u];
	vec4 piece_turn = model_piece == 0xfffffffeu ? vec4(0.0, 0.0, 0.0, 1.0) : pieces[model_piece * 2u + 1u];
	vec3 turned_normal = rotate(piece_turn, model_normal);

	world_position = piece_place.xyz + rotate(piece_turn, turned);
	// (no wind on what came loose: pieces' w 2)
	world_position += model_piece == 0xfffffffeu || piece_place.w > 1.5 || plant_part_off(PLANT_PART_WIND) ? vec3(0.0) : wind_offset(wind.w, position);
	world_normal = turned_normal;
	sky_light = plant_sky_light(world_position, world_position.y - instance_placement.y);
	world_tangent = vec4(rotate(piece_turn, model_tangent.xyz), model_tangent.w);
	crown_depth = abs(model_tangent.w);
#else
	vec3 position = model_position;
	vec3 turned = rotate(instance_rotation, position);
	vec3 turned_normal = rotate(instance_rotation, model_normal);

	world_position = instance_placement.xyz + turned * instance_placement.w;
	world_position += plant_part_off(PLANT_PART_WIND) ? vec3(0.0) : wind_offset(wind.w, position);
	world_normal = turned_normal;
	// (over the ground: over the plant's foot)
	sky_light = plant_sky_light(world_position, world_position.y - instance_placement.y);
#ifdef PLANT_FAR
#ifdef MATERIAL_TABLE
	far_color = far_color_at(model_tangent.xyz * 0.5 + 0.5, turned_normal);
#else
	far_color = vec4(color_to_light(model_tangent.xyz * 0.5 + 0.5), 0.0);
#endif
	leaf = cut_out.x > 0.5 ? 1.0 : 0.0;
	// (wood's is 1; a leaf's, 0: none told)
	crown_depth = leaf > 0.5 && abs(model_tangent.w) > 1e-3 ? abs(model_tangent.w) : 1.0;
#else
	world_tangent = vec4(rotate(instance_rotation, model_tangent.xyz), model_tangent.w);
	crown_depth = abs(model_tangent.w);
#endif
#endif
#ifdef PLANT_FAR
	// A voxel: its corner of the square facing the eye
	if (cut_out.y > 0.5)
	{
		vec3 from_eye = world_position - eye_position;
		vec3 right = normalize(vec3(-from_eye.z, 1e-6, from_eye.x));
		vec3 up = normalize(cross(right, from_eye));

		world_position += (right * (model_uv.x - 0.5) + up * (model_uv.y - 0.5)) * voxel_side;
	}
#endif
	texture_uv = model_uv;
	fade = instance_fade;
	// A small offset along the normal keeps lit faces from shadowing
	// themselves, as on the terrain. (The leaves take the far map alone,
	// plant.frag: their crown's own shadow from it, broad and soft, the
	// same at every distance: no jump where the near map gives way)
	// (...and from past the plant's own crown, towards the sun: in the far
	// map a plant is its picture on a square through its middle, which
	// would cut its crown in a lit half and a dark one. What is further
	// than that still shades it: a hill, a house, a tree behind)
	vec3 looked_up = world_position + turned_normal * 0.05
		+ (cut_out.x > 0.5 ? sun_direction * (0.6 * plant.w * instance_placement.w) : vec3(0.0));

	crown_sun = leaf_light.w > 0.0 && cut_out.x > 0.5 && !plant_part_off(PLANT_PART_CROWN_SHADE) ? crown_sun_at(turned_normal, plant_data.w, sun_direction) : 1.0;

	shadow_position = light_view_projection * vec4(looked_up, 1.0);
	near_shadow_position = near_light_view_projection * vec4(world_position + turned_normal * 0.05, 1.0);
	haze = plant_part_off(PLANT_PART_HAZE) ? 0.0 : clamp(haze_amount(world_position), 0.0, 1.0);
	gl_Position = world_to_clip(world_position);
}
