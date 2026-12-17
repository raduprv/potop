// plant_shadow.vert's body (and wreck_plant_shadow.vert's, with WRECK_SKIN): see below

#include "common.glsl"

// Shadow map pass for the plants (plant.vert): object_shadow.vert's, and
// the foliage fallen in the autumn casts no shadow, the branches sag under
// the winter's snow (plant.glsl). WRECK_SKIN (wreck_plant_shadow.vert): a
// breakable tree's own mesh while it stands, as plant_vertex.glsl's.

#include "shadow_pass.glsl"
#include "plant.glsl"

layout(location = 0) in vec3 model_position;
layout(location = 2) in vec2 model_uv;
layout(location = 3) in vec4 instance_placement;         // x, y, z of the origin, size
layout(location = 4) in vec4 instance_rotation;          // quaternion (x, y, z, w)
layout(location = 7) in vec4 plant_data;
layout(location = 8) in vec4 plant_snow;                 // plant.vert's
#ifdef WRECK_SKIN
layout(location = 9) in uint model_piece;                // plant_vertex.glsl's
layout(location = 10) in uint model_partner;

layout(std430, set = TEXTURE_SET, binding = 0) readonly buffer pieces_block
{
	vec4 pieces[];                 // two a piece: position (w: there), turn
};
#endif

layout(std140, set = UNIFORM_SET, binding = 1) uniform plant_shadow_block
{
	vec4 season;                   // plant.glsl (z 0: the bark, which never falls)
	vec4 snow;                     // plant.glsl
	vec4 shape;                    // x: the plant's height (meters, the model's); y: 1 for the foliage
	vec4 month_cells[PLANT_MONTH_CELLS];   // plant.glsl
	vec4 month_offsets[PLANT_MONTH_CELLS];
};

layout(location = 0) out vec2 texture_uv;

vec3 rotate(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);

	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

#ifdef WRECK_SKIN
// plant_vertex.glsl's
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

void main()
{
	pass_draw_number();
	if (shape.y > 0.5)
	{
		int cell = plant_cell_of(plant_snow.w);

		texture_uv = plant_month_uv(model_uv, cell, month_offsets[clamp(cell, 0, PLANT_MONTH_CELLS - 1)], int(snow.z), snow.x, plant_data.z);
	}
	else
	{
		texture_uv = model_uv;
	}
#ifdef WRECK_SKIN
	bool gone = !there();
#else
	bool gone = false;
#endif
	if (gone || plant_card_fallen(season, plant_autumn_of(season, instance_placement.xyz), plant_data))
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
	if (plant_snow_lying(plant_snow.w) && snow.x < PLANT_SNOW_SHOWN)
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
#ifdef WRECK_SKIN
	vec3 own = rotate(vec4(-instance_rotation.xyz, instance_rotation.w), model_position) / max(instance_placement.w, 1e-4);
	vec3 position = plant_sagged(snow, shape.x, own) + plant_snow.xyz * snow.x;
	vec4 piece_place = model_piece == 0xfffffffeu ? vec4(0.0) : pieces[model_piece * 2u];
	vec4 piece_turn = model_piece == 0xfffffffeu ? vec4(0.0, 0.0, 0.0, 1.0) : pieces[model_piece * 2u + 1u];

	gl_Position = light_view_projection * vec4(piece_place.xyz + rotate(piece_turn, rotate(instance_rotation, position) * instance_placement.w), 1.0);
#else
	vec3 position = plant_sagged(snow, shape.x, model_position) + plant_snow.xyz * snow.x;

	gl_Position = light_view_projection * vec4(instance_placement.xyz + rotate(instance_rotation, position) * instance_placement.w, 1.0);
#endif
}
