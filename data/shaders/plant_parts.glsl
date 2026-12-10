// The parts of the plants' shaders that can be left out to see what each
// costs (plant.frag and plant.vert: scene.glsl's shader_part_off, group
// SHADER_GROUP_PLANTS; the console's "gpu_profile plants" and "shader_skip
// plants"). The same order as world_render.c's plant_part_names. A part
// left out leaves the picture wrong: only its time is of use.
const int SHADER_GROUP_PLANTS = 0;

// (the pixels')
const int PLANT_PART_SHADOWS = 0;           // the shadow maps looked up
const int PLANT_PART_CLOUDS = 1;            // the clouds' shadow
const int PLANT_PART_LIGHTS = 2;            // the lamps and fires
const int PLANT_PART_WATER = 3;             // the water about: wet under it, its light, seen through it
const int PLANT_PART_BARK_MAPS = 4;         // the bark's normal map and its occlusion, roughness and metal (its shine goes with them)
const int PLANT_PART_BARK_SHINE = 5;        // the sun's shine on the bark
const int PLANT_PART_MOSS_SNOW = 6;         // the moss and the snow on the bark
const int PLANT_PART_SURROUNDINGS = 7;      // the sky's and the ground's light
const int PLANT_PART_LEAF_THROUGH = 8;      // the sun through the leaves
const int PLANT_PART_LEAF_COLOUR = 9;       // the leaves' own shades, the new growth and the autumn
const int PLANT_PART_HAZE = 10;             // the haze of the distance
const int PLANT_PART_DITHER = 16;           // the fade's dither: what fades and what a level of detail drops drawn whole (more pixels, not fewer)
// (the vertices')
const int PLANT_PART_WIND = 11;             // the wind
const int PLANT_PART_SKY_LIGHT = 12;        // the sky seen and the light the land sends back, both
const int PLANT_PART_SKY_BOUNCE = 13;       // the light the land sends back alone (the sky seen is the rest of sky_light)
const int PLANT_PART_CROWN_SHADE = 14;      // the crown's own shade
const int PLANT_PART_SNOW_SAG = 15;         // the branches sagging under the snow

bool plant_part_off(int part)
{
	return shader_part_off(SHADER_GROUP_PLANTS, part);
}
