#include "common.glsl"
#include "scene.glsl"

// Volumetric clouds into the dome (included by clouds_dome.comp and, with
// DOME_BLEND, clouds_dome_blend.comp; see clouds.h and clouds_volume.glsl):
// this frame's share of its texels, each marched along its direction
// through the layer, and blended with what the texel held. Out: the light
// the clouds send to the eye (linear, already weighted by their opacity)
// and the opacity. Nothing on the map reaches the clouds (the layer starts
// well above the highest mountain), so they do not depend on what is in
// front of them: the composite hides them behind the land.
//
// Where the clouds are comes from the field (cloud_weather.h): how much
// cloud there is over each patch of the sky and how high. Their shape: a 3D
// noise of broad billows (Perlin-Worley and Worley octaves) where it stands
// above a level the field lowers, eaten at the edges by a finer one;
// rounded at the bottom, thinning to the top. The march takes long steps
// through the clear air with the shape alone, and short ones with the
// detail once it is in a cloud. The light: Beer-Lambert absorption towards
// the eye and the sun (a few steps, without the detail), the powder
// effect, forward scattering around the sun and the sky's light from above.

layout(local_size_x = 64) in;

layout(set = TEXTURE_SET, binding = 0) uniform sampler3D shape_texture;
layout(set = TEXTURE_SET, binding = 1) uniform sampler3D detail_texture;
// The field (cloud_weather.h, field_texture; filtered and repeating)
layout(set = TEXTURE_SET, binding = 2) uniform sampler2D field_map;
// Where the flocks are (the sky window's paint, over the cloud map: 0 none,
// 1 all the Amount setting gives)
layout(set = TEXTURE_SET, binding = 3) uniform sampler2D flock_map;

#if defined(CLOUD_SHADOW_MAP)
// The clouds' shadows: how much of the sun each patch of the cloud map
// takes away, looking straight up through the layer (r)
layout(set = READWRITE_SET, binding = 0, rgba16f) uniform writeonly image2D shadow_image;
#elif defined(DOME_BLEND)
layout(set = READWRITE_SET, binding = 0, rgba16f) uniform image2D dome_image;
#else
// (DOME_ASIDE, clouds_dome_aside.comp: not the dome but the work aside's
// own picture, the dome's size: a still pass's marches at their texels,
// the coarse dome's at their cells; clouds.h)
layout(set = READWRITE_SET, binding = 0, rgba16f) uniform writeonly image2D dome_image;
#endif
#ifdef DOME_APPLY
// What the work aside marched (clouds_dome_apply.comp: put into the dome)
layout(set = TEXTURE_SET, binding = 4) uniform sampler2D staged_map;
#endif

#include "clouds_volume.glsl"

float remap(float value, float old_low, float old_high, float new_low, float new_high)
{
	return new_low + (value - old_low) / max(old_high - old_low, 1e-4) * (new_high - new_low);
}

// The light towards the sun: as is up to PHASE_KNEE, then bending
// smoothly towards PHASE_LIMIT (the forward lobe alone would burn the
// clouds white; a hard cap would leave a ring around the sun)
#define PHASE_KNEE 1.5
#define PHASE_LIMIT 2.5
// The march's steps grow with the distance to this many times at most
#define STEP_GROWTH_MOST 6.0
// What a cloud's shape is asked for (field_density):
//   SHAPE_PROBE  the march feeling for a cloud through clear air: the broad
//                noise alone (one read), never less cloud than SHAPE_SEEN
//                has, so no cloud is stepped past;
//   SHAPE_LIGHT  the light's way to the sun and the shadow map: the broad
//                noise alone, as much cloud as SHAPE_SEEN has on average,
//                with a softer surface (the shading has no steps);
//   SHAPE_SEEN   what is drawn: the smaller lumps and the fine noise too,
//                as far as they show (seen_lumps, seen_fine)
#define SHAPE_PROBE 0
#define SHAPE_LIGHT 1
#define SHAPE_SEEN 2
// How much of the smaller lumps and of the fine noise is drawn where the
// march is (1 near .. 0 too far to show; set by march_heaps)
float seen_lumps = 1.0;
float seen_fine = 1.0;

// Where the light's steps start (0..1; set by march)
float light_jitter = 0.5;


float soft_limit(float value)
{
	if (value <= PHASE_KNEE)
	{
		return value;
	}
	return PHASE_KNEE + (PHASE_LIMIT - PHASE_KNEE) * (1.0 - exp(-(value - PHASE_KNEE) / (PHASE_LIMIT - PHASE_KNEE)));
}

// The clouds: the field says how much of a heap there is over
// a patch of the sky and how high its top (it stands on the layer's
// bottom), how much of a sheet (all at one height). The clouds
// themselves are the shape noise where it stands above a level that the
// field lowers: none where there is no cloud, the noise's hollows left in
// the middle of one, and between, its lumps for an outline. Up a cloud:
// round at the bottom, thinning to the top. The fine noise frays the edge.
// Every step costs the same, whatever the sky holds
// The density is full this share of the way from the level to the
// noise's top, upside down: higher, a harder surface. (At 4 with the
// broad noise alone the density rose over 35 m and more: clouds out of
// focus, a texture enlarged)
#define FIELD_EDGE 6.0
#define FIELD_LIGHT_EDGE 2.0
// The broad noise alone gives lumps hundreds of meters across, smooth
// between: the same noise read again FIELD_LUMPS_FINER times finer bites
// into it by up to FIELD_LUMPS_BITE (of the noise's range), and the fine
// noise by FIELD_FINE_BITE more: lumps on the lumps, a surface with
// something to see from a kilometer away
#define FIELD_LUMPS_FINER 4.03
#define FIELD_LUMPS_BITE 0.22
#define FIELD_FINE_BITE 0.06
// (their bites' means: the smaller lumps' hollows lie between 0 and two
// thirds, a third on average; the fine noise's between 0 and 1)
#define FIELD_LUMPS_MEAN (FIELD_LUMPS_BITE * 0.33)
#define FIELD_FINE_MEAN (FIELD_FINE_BITE * 0.5)
// The noise's level a cloud's middle is cut at (the lumps' values lie
// between a third and one, two thirds on average): lower, a cloud's
// middle is all cloud, a smooth lens; higher, the noise's hollows cut
// into it, heaps and gaps
#define FIELD_FULL_LEVEL 0.58
// A sheet's thickness, of the layer's
#define FIELD_SHEET_SHARE 0.16
// The sheets' foot, of the layer's thickness: one deck, the same all over
// the sky, the heaps standing through it. (Each sheet at a height of its own,
// weighed where they overlap, made a sheet climb from one's to the
// next's: a patch of it tilted, a blade seen from the side)
#define FIELD_SHEET_FOOT 0.42
// Over how much of the noise above its level a sheet grows to its full
// thickness (higher: its patches thick nearer their rims)
#define FIELD_SHEET_EDGE 2.0

// The shape noise as heaped lumps (a third to one, two thirds on average):
// the broad noise swollen by the cells'
float field_lumps(vec3 place)
{
	vec4 shape = textureLod(shape_texture, place * shape_scale, 0.0);
	float billows = shape.g * 0.625 + shape.b * 0.25 + shape.a * 0.125;

	return clamp(remap(shape.r, billows - 1.0, 1.0, 0.0, 1.0), 0.0, 1.0);
}

float field_density(vec2 on_sheet, float height_meters, int shape)
{
	vec4 field = textureLod(field_map, on_sheet * (1.0 / CLOUD_MAP_METERS), 0.0);

	if (max(field.r, field.b) <= 0.004)
	{
		return 0.0;
	}
	// (render.cloud_field_debug, to tell what makes a shape: 1 no sheets, 2
	// no heaps, 4 no noise (the field's own shapes), 8 no fine noise, 16
	// every heap as tall as the layer)
	int field_debug = int(vertical_factors.w + 0.5);

	if ((field_debug & 1) != 0)
	{
		field.b = 0.0;
	}
	if ((field_debug & 2) != 0)
	{
		field.r = 0.0;
	}
	if ((field_debug & 16) != 0)
	{
		field.g = 1.0;
	}
	float up = height_meters / thickness;
	bool plain = (field_debug & 4) != 0;
	vec3 place = vec3(on_sheet.x, height_meters, on_sheet.y);
	float edge = shape == SHAPE_LIGHT ? FIELD_LIGHT_EDGE : FIELD_EDGE;
	bool fine = shape == SHAPE_SEEN && seen_fine > 0.0 && (field_debug & 8) == 0;
	float cloud = 0.0;

	// The heaps: on the layer's bottom, round there, thinning to the top;
	// the noise where the point is cuts them, its lumps their outline
	if (field.r > 0.004)
	{
		float heap_height = up / max(field.g, 0.05);

		if (heap_height < 1.0)
		{
			float amount = field.r * smoothstep(0.0, 0.12, heap_height) * (1.0 - smoothstep(0.45, 1.0, heap_height));

			if (amount > 0.0)
			{
				float level = mix(1.0, FIELD_FULL_LEVEL, amount);
				// (the noise's value the density is full at)
				float full = level + (1.0 - level) / edge;
				float lumps = plain ? 0.75 : field_lumps(place);

				if (!plain && shape != SHAPE_LIGHT)
				{
					// (the most the point may have: the probe's)
					lumps += FIELD_LUMPS_MEAN + FIELD_FINE_MEAN;
					// The smaller lumps and the fine noise only where they
					// can change the answer: not in clear air, not deep
					// inside
					if (shape == SHAPE_SEEN && lumps > level && lumps - FIELD_LUMPS_BITE * 0.67 - FIELD_FINE_BITE < full)
					{
						float hollow = FIELD_LUMPS_BITE * 0.33;
						float frayed = FIELD_FINE_BITE * 0.5;

						if (seen_lumps > 0.0)
						{
							hollow = FIELD_LUMPS_BITE * mix(0.33, 1.0 - field_lumps(place * FIELD_LUMPS_FINER + vec3(311.0, 97.0, 523.0)), seen_lumps);
						}
						if (fine && lumps - hollow > level && lumps - hollow - FIELD_FINE_BITE < full)
						{
							vec3 detail = textureLod(detail_texture, place * detail_scale + vec3(0.0, sky_time_seconds * 0.002, 0.0), 0.0).rgb;
							float grain = detail.r * 0.625 + detail.g * 0.25 + detail.b * 0.125;

							// (wispy at the bottom, billowing at the top)
							frayed = FIELD_FINE_BITE * mix(0.5, mix(grain, 1.0 - grain, clamp(heap_height * 4.0, 0.0, 1.0)), seen_fine);
						}
						lumps -= hollow + frayed;
					}
					else if (shape == SHAPE_SEEN)
					{
						lumps -= FIELD_LUMPS_MEAN + FIELD_FINE_MEAN;
					}
				}
				cloud = clamp((lumps - level) / (1.0 - level) * edge, 0.0, 1.0);
			}
		}
	}
	// The sheets: thin, anywhere up the layer. The noise is read at the
	// sheet's middle, the same all up it, and says how thick the sheet is
	// there as well as whether it is there: a patch of it thins out to
	// nothing at its rim, a lens. (Cut as the heaps are, by the noise where
	// the point is, a patch ended in an upright wall as tall as the sheet:
	// the noise's lumps are many times wider than a sheet is thick, and
	// hardly change up it. A flat plate with cut sides, a fin seen aslant)
	if (field.b > 0.004)
	{
		float middle = FIELD_SHEET_FOOT + 0.5 * FIELD_SHEET_SHARE;
		float away = abs(up - middle);

		if (away < 0.5 * FIELD_SHEET_SHARE)
		{
			float lumps = plain ? 0.75 : field_lumps(vec3(on_sheet.x, middle * thickness, on_sheet.y));
			float body = clamp(remap(lumps, mix(1.0, FIELD_FULL_LEVEL, field.b), 1.0, 0.0, 1.0) * FIELD_SHEET_EDGE, 0.0, 1.0);
			float reach = 0.5 * FIELD_SHEET_SHARE * body;

			if (away < reach)
			{
				float across = away / reach;
				float sheet = body * (1.0 - across * across);

				// (the fine noise frays a sheet's thin rim)
				if (fine && sheet < 1.0)
				{
					vec3 detail = textureLod(detail_texture, place * detail_scale + vec3(0.0, sky_time_seconds * 0.002, 0.0), 0.0).rgb;
					float grain = detail.r * 0.625 + detail.g * 0.25 + detail.b * 0.125;

					sheet = clamp(remap(sheet, (1.0 - grain) * 0.35 * seen_fine, 1.0, 0.0, 1.0), 0.0, 1.0);
				}
				cloud = max(cloud, sheet);
			}
		}
	}
	return cloud;
}

// Cloud density at a point (0 outside the layer); shape: SHAPE_PROBE,
// SHAPE_LIGHT or SHAPE_SEEN
float cloud_density(vec3 point, int shape)
{
	float height_meters = curved_height(point) - base_height;

	if (height_meters <= 0.0 || height_meters >= thickness)
	{
		return 0.0;
	}
	return field_density(point.xz - cloud_motion.xy, height_meters, shape);
}

float henyey_greenstein(float cosine, float g)
{
	float g2 = g * g;

	float base = 1.0 + g2 - 2.0 * g * cosine;

	return (1.0 - g2) / (4.0 * 3.14159265 * base * sqrt(base));
}

// The cloud between a point and the sun (optical depth: extinction times
// meters). The steps grow away from the point and start at a jittered
// place (light_jitter, the march's own), so the few of them do not leave
// bands of shade; over the frames the jitter averages out. (Each step
// jittered over its own length, the far ones over hundreds of meters, was
// tried: more than the dome's blend averages out, a grain that stayed)
float depth_towards_sun(vec3 point)
{
	float total = 0.0;
	// The first steps short (a cloud's lumps shade each other), each twice
	// the last
	float step_length = clamp(thickness * 0.012, 8.0, 40.0);
	vec3 position = point + sun_direction * step_length * (light_jitter - 0.5);

	for (int i = 0; i < 6; i++)
	{
		position += sun_direction * step_length;
		total += cloud_density(position, SHAPE_LIGHT) * step_length;
		step_length *= 2.0;
	}
	return total * density;
}

// How much of a cloud first_hit meters away is left out (0..1): whole to
// half as far as the clouds are seen (vertical_factors.z, meters;
// render.cloud_view_kilometers), gone at that distance. Not by the land's
// haze: that hid the clouds long before the layer comes down to the
// horizon, or not at all, as it was set for the land; and what comes down
// to the horizon is every cloud of tens of kilometers in a narrow band, a
// flock of specks. A cloud left out is not painted another color: it fades
// out and the sky behind it shows through. The shadow map leaves out the
// same (its main)
float cloud_fade(float first_hit)
{
	return smoothstep(0.5 * vertical_factors.z, vertical_factors.z, first_hit);
}

float heaps_haze = 0.0;
float flocks_haze = 0.0;

// A well mixed hash of a texel (PCG)
uint hash_texel(ivec2 texel)
{
	uint value = uint(texel.x) * 747796405u + uint(texel.y) * 2891336453u + 1u;

	value = ((value >> ((value >> 28u) + 4u)) ^ value) * 277803737u;
	return (value >> 22u) ^ value;
}

// The big clouds along a direction: light (premultiplied) and opacity.
// jitter (0..1): where in its first step the march starts
vec4 march_heaps(vec3 direction, float jitter)
{
	float enter;
	float leave;
	vec4 result = vec4(0.0);

	if (cloud_parameters.x <= 0.0 || !layer_interval(eye_position, direction, maximum_distance, enter, leave))
	{
		return result;
	}

	{
		// Short steps inside clouds, three times longer through clear air;
		// both grow with the distance (far clouds are small on screen), to
		// STEP_GROWTH_MOST times: clouds are seen as far as they are told
		// to be, not as far as the haze lets them, and steps grown without
		// end (half a kilometer through clear air 20 km away) stepped over
		// the small ones and the thin ends of the others, here in one frame
		// and not in the next: ragged, blurred outlines
		float fine_length = 700.0 / steps;
		float distance = enter + fine_length * 3.0 * min(1.0 + enter / 1500.0, STEP_GROWTH_MOST) * jitter;

		light_jitter = fract(jitter * 7.31 + 0.37);
		float transmittance = 1.0;
		vec3 light = vec3(0.0);
		float cosine = dot(direction, sun_direction);
		// Light bounces many times inside a cloud, which is why thick
		// clouds are bright and not black inside: approximated by three
		// octaves, each with half the light, seeing half the cloud (it gets
		// through more easily) and scattering more evenly (Wrenninge's)
		float phases[3];

		for (int octave = 0; octave < 3; octave++)
		{
			float spread = pow(0.5, float(octave));

			// Forward scattering (silver linings) with a little back scattering
			phases[octave] = soft_limit(mix(henyey_greenstein(cosine, -0.2 * spread), henyey_greenstein(cosine, 0.5 * spread), 0.6)
				* 4.0 * 3.14159265);
		}
		float first_hit = -1.0;
		// The sky's light, less blue than the sky looks (what reaches a
		// cloud's shaded side is mostly the light of other clouds and the
		// land; a pure sky blue makes them look like blue plastic)
		vec3 sky_light = mix(sky_color, sky_zenith_color, 0.5);
		vec3 ambient = mix(vec3(dot(sky_light, vec3(0.3, 0.59, 0.11))), sky_light, 0.4) * (0.6 + ambient_intensity * 0.6) * planet.y;
		// A thick layer hides the sky from its bottom (storm clouds' dark bases)
		float base_shade = 1.0 - look.y;
		bool inside = false;
		int clear_streak = 0;

		for (int i = 0; i < 768 && distance < leave; i++)
		{
			float grow = min(1.0 + distance / 1500.0, STEP_GROWTH_MOST);
			float step_length = (inside ? fine_length : fine_length * 3.0) * grow;
			vec3 point = eye_position + direction * distance;

			if (!inside)
			{
				// Probing the clear air with the shape alone
				if (cloud_density(point, SHAPE_PROBE) > 0.0)
				{
					inside = true;
					clear_streak = 0;
					// Back to where the cloud may begin: the whole step that
					// found it
					distance = max(distance - fine_length * 3.0 * grow, enter);
					continue;
				}
				distance += step_length;
				continue;
			}
			{
				// (the smaller lumps to 14 km, the fine noise to 7: a few
				// pixels a cloud from there; both fade, neither pops)
				seen_lumps = 1.0 - smoothstep(6000.0, 14000.0, distance);
				seen_fine = 1.0 - smoothstep(3500.0, 7000.0, distance);
				float sample_density = cloud_density(point, SHAPE_SEEN);

				if (sample_density <= 0.0)
				{
					clear_streak++;
					if (clear_streak > 4)
					{
						inside = false;
					}
					distance += step_length;
					continue;
				}
				clear_streak = 0;
				if (first_hit < 0.0)
				{
					first_hit = distance;
				}
				float extinction = sample_density * density;
				float optical_depth = depth_towards_sun(point);
				float step_transmittance = exp(-extinction * step_length);
				float powder = 1.0 - power_4(step_transmittance);
				float height = clamp((curved_height(point) - base_height) / thickness, 0.0, 1.0);
				// (divided by the three octaves' sum, so a cloud's thin edge
				// is as bright as with a single scattering)
				// (the quarter depth's: squared the half's, that the whole's)
				float through_quarter = exp(-optical_depth * 0.25);
				float through_half = through_quarter * through_quarter;
				float sun_light = (phases[0] * through_half * through_half + 0.5 * phases[1] * through_half + 0.25 * phases[2] * through_quarter)
					* (1.0 / 1.75);
				vec3 scattered = sun_color * sun_light * mix(0.5, 1.0, powder)
					+ ambient * mix(0.1 + 0.25 * base_shade, 1.0, smoothstep(0.0, mix(0.3, 0.8, look.y), height));
				// Energy conserving: what this step scatters, seen through
				// what is in front of it
				light += transmittance * scattered * (1.0 - step_transmittance);
				transmittance *= step_transmittance;
				distance += step_length;
			}
			if (transmittance < 0.01)
			{
				break;
			}
		}
		if (first_hit < 0.0)
		{
			return result;
		}
		// Far clouds fade out (see cloud_fade)
		result = vec4(light, 1.0 - transmittance);
		heaps_haze = cloud_fade(first_hit);
	}
	return result;
}


// ---------------------------------------------------------------------------
// The flocks (clouds.h): small white clouds in a thin layer high up. Each is
// a cell of the shape noise's Worley octaves (its blue channel: 8 cells a
// tile, and two finer octaves that crinkle them), its tile sized to the
// flocks' size. The cells are a little longer along the wind, pushed off
// their grid by the broad noise, and bunched in rows across the wind; they
// boil slowly (the noise's third axis goes by with the sky's clock). How
// many: a threshold on the cells (the Amount, grown or dissolved, times the
// paint). Thin and not very dense: white, lit by the sun through what is
// above them in the layer.

#define FLOCK_CELLS_PER_TILE 8.0
// Extinction per meter at full density
#define FLOCK_EXTINCTION 0.06
// Tiles of the noise's third axis a second: how fast they boil
#define FLOCK_BOIL 0.0008
// Over how much of the cells' range they go from their thin edges to their
// dense middles (wide: puffs, bright at the edges and gray in the middle
// seen from below)
#define FLOCK_EDGE 0.3
// How far into a cloud (of the edge's width) the fine noise frays it
#define FLOCK_FRAY 0.6
// How much of the sun their shadows take away, of what their own thickness
// would (thin clouds scatter most of it forwards)
#define FLOCK_SHADOW 0.5

// The noise's texture level for the point being marched (see march_flocks)
float flock_level = 0.0;

// Their density (0..1) at a point of the cloud map and a height in their
// layer (meters)
float flock_density(vec2 on_sheet, float height_in_layer)
{
	// A light touch of the brush is already most of them (the brush fades
	// to nothing at its edge: taken as it is, a stroke left a few strays
	// in the middle of a patch of clear sky)
	float painted = min(textureLod(flock_map, on_sheet * (1.0 / CLOUD_MAP_METERS), 0.0).r * 2.5, 1.0);
	float amount = flock.w * painted;

	if (amount <= 0.002)
	{
		return 0.0;
	}
	float tile = flock.z * FLOCK_CELLS_PER_TILE;
	vec2 wind = flock_wind.xy;
	// In the wind's frame (x along it, y across), in tiles
	vec2 frame = vec2(dot(on_sheet, wind), dot(on_sheet, vec2(-wind.y, wind.x))) / tile;
	// Off the grid: pushed around by the broad noise, up to half a cell
	vec2 warp = vec2(textureLod(shape_texture, vec3(frame.x * 0.29, 0.21, frame.y * 0.29), flock_level).r,
		textureLod(shape_texture, vec3(frame.x * 0.29 + 0.5, 0.63, frame.y * 0.29 + 0.5), flock_level).r) - 0.5;
	vec2 cell = frame + warp * (1.0 / FLOCK_CELLS_PER_TILE);
	float up = height_in_layer / flock.y;
	float cells = textureLod(shape_texture, vec3(cell.x * 0.75, height_in_layer / tile + sky_time_seconds * FLOCK_BOIL, cell.y),
		flock_level).b;
	// Rows across the wind, two or three cells apart (wavy)
	float rows = sin(frame.y * (FLOCK_CELLS_PER_TILE / 2.4) * 6.2831853 + warp.x * 5.0);
	// Many of them: a low threshold, most of each cell is cloud
	float threshold = 1.0 - amount * 0.85 - rows * 0.05 * amount;
	// Flat bottoms, rounded tops: higher near the layer's ends
	float ends = up < 0.3 ? power_3((0.3 - up) / 0.3) : power_2((up - 0.3) / 0.7);

	threshold += ends * 0.35;
	float inside = (cells - threshold) / FLOCK_EDGE;

	if (inside <= -FLOCK_FRAY)
	{
		return 0.0;
	}
	// Each one's own texture, sized to it (a few lumps across, many fine
	// tatters), fading out where it is too fine to draw (it would sparkle):
	// the detail noise frays the edge into tatters and wisps, the broad
	// lumps make the middle thick in knots and thin, almost open, between
	// them. They boil with the cells
	vec3 local = vec3(on_sheet.x, height_in_layer + sky_time_seconds * FLOCK_BOIL * tile, on_sheet.y);
	float detail_level = flock_level + 2.7;
	float lump_level = flock_level + 2.4;
	float fine = 1.0 - smoothstep(2.0, 4.0, detail_level);
	float broad = 1.0 - smoothstep(2.0, 4.0, lump_level);
	vec3 tatters = textureLod(detail_texture, local / (flock.z * 0.6), detail_level).rgb;
	vec4 knots = textureLod(shape_texture, local / (flock.z * 1.5) + vec3(0.37, 0.11, 0.73), lump_level);
	float fray = (1.0 - (tatters.r * 0.5 + tatters.g * 0.3 + tatters.b * 0.2)) * FLOCK_FRAY * fine;
	float thickness = mix(1.0, mix(0.04, 1.6, smoothstep(0.25, 0.8, knots.g * 0.7 + knots.b * 0.3)), broad);

	return clamp(inside + FLOCK_FRAY * 0.5 * fine - fray * 1.5, 0.0, 1.0) * thickness;
}

#ifndef CLOUD_SHADOW_MAP
// The flocks along a direction, as march_heaps
vec4 march_flocks(vec3 direction, float jitter)
{
	float enter;
	float leave;

	if (!flock_interval(eye_position, direction, maximum_distance, enter, leave))
	{
		return vec4(0.0);
	}
	float span = leave - enter;
	int count = int(clamp(span / (flock.y * 0.25), 4.0, 24.0));
	float step_length = span / float(count);
	float transmittance = 1.0;
	vec3 light = vec3(0.0);
	float first_hit = -1.0;
	float sun_up = max(sun_direction.y, 0.08);
	float cosine = dot(direction, sun_direction);
	// Mostly forwards (bright towards the sun), never dark away from it
	float phase = soft_limit(mix(henyey_greenstein(cosine, -0.15), henyey_greenstein(cosine, 0.6), 0.55) * 4.0 * 3.14159265) + 0.35;
	vec3 sky_light = mix(sky_color, sky_zenith_color, 0.5);
	vec3 ambient = mix(vec3(dot(sky_light, vec3(0.3, 0.59, 0.11))), sky_light, 0.5) * (0.7 + ambient_intensity * 0.6) * planet.y;
	float texels_per_meter = float(textureSize(shape_texture, 0).x) / (flock.z * FLOCK_CELLS_PER_TILE);

	for (int i = 0; i < count; i++)
	{
		float distance = enter + (float(i) + jitter) * step_length;
		vec3 point = eye_position + direction * distance;
		float height = curved_height(point) - flock.x;

		if (height <= 0.0 || height >= flock.y)
		{
			continue;
		}
		// Far away (and along grazing rays) a cell is a few texels of the
		// dome: blurred to what it averages to, or it sparkles
		flock_level = log2(max(distance * 2.5 / dome.x / max(abs(direction.y), 0.15) * texels_per_meter, 1.0));
		float cloud = flock_density(point.xz - cloud_motion.xy, height);

		if (cloud <= 0.0)
		{
			continue;
		}
		if (first_hit < 0.0)
		{
			first_hit = distance;
		}
		float extinction = cloud * FLOCK_EXTINCTION * flock_wind.z;
		// Towards the sun: the rest of the layer above, about as dense
		float to_sun = extinction * 0.6 * (flock.y - height) / sun_up;
		// (the Shade setting: how much of that shadow they show)
		vec3 scattered = sun_color * phase * mix(1.0, exp(-to_sun), flock_wind.w) + ambient;
		float step_transmittance = exp(-extinction * step_length);

		light += transmittance * scattered * (1.0 - step_transmittance);
		transmittance *= step_transmittance;
		if (transmittance < 0.01)
		{
			break;
		}
	}
	if (first_hit < 0.0)
	{
		return vec4(0.0);
	}
	// Fading out afar, as the big clouds
	flocks_haze = cloud_fade(first_hit);
	return vec4(light, 1.0 - transmittance);
}

// Everything along a direction: the big clouds in front of the flocks.
// Each fades by the haze in front of it to the sky behind them all (hazy
// itself), and the flocks are seen through what the big clouds let through
// alone: a big cloud the haze hides hides them as well (the haze in front
// of it is in front of them too)
vec4 march(vec3 direction, float jitter)
{
	heaps_haze = 0.0;
	flocks_haze = 0.0;
	vec4 heaps = march_heaps(direction, jitter);

	if (flock.w <= 0.0 || heaps.a > 0.99)
	{
		return heaps * (1.0 - heaps_haze);
	}
	vec4 flocks = march_flocks(direction, fract(jitter * 3.17 + 0.5));

	return heaps * (1.0 - heaps_haze) + (1.0 - heaps.a) * flocks * (1.0 - max(flocks_haze, heaps_haze));
}
#endif

// Frame n of a still dome marches, in each 4x4 block, the texel of Bayer
// rank n (shifted by the block's own hash, so the blocks do not all take
// the same texel at once and leave a lattice where the clouds move)
const uint bayer_order[16] = uint[16](0u, 10u, 2u, 8u, 5u, 15u, 7u, 13u, 1u, 11u, 3u, 9u, 4u, 14u, 6u, 12u);

// A texel's start along its rays: each march of it a golden ratio step
// further than the last, so a few of them already spread evenly
float texel_jitter(ivec2 texel, float sequence)
{
	return fract(float(hash_texel(texel) >> 8u) * (1.0 / 16777216.0) + sequence * 0.6180339887);
}

#ifdef CLOUD_SHADOW_MAP
// The shadow map: for each texel, the sun's ray that goes through that
// point of the layer's base (where the land's shaders look it up: they
// trace towards the sun up to the base, cloud_light), in steps up through
// the layer along it. Not the column straight above: with the sun aslant
// the ray leaves that column (by kilometers, the sun low), and the shadow
// lay beside the cloud that is seen to hide the sun; and its way through
// the cloud is longer than the cloud is thick. The ray over the planet the
// clouds are drawn on (cloud_ray_distance, from land at height 0), as the
// land's shaders trace it: over flat ground a setting sun's ray ran tens
// of kilometers through the layer, past the cloud map's end and round it,
// and the land lay in shadows no cloud in the sky was seen to cast
#define SHADOW_STEPS 24
void main()
{
	int size = imageSize(shadow_image).x;
	// (this dispatch's rows of it: planet.z the first, planet.w how many.
	// The map is made a few rows a frame, clouds.c)
	int first_row = int(planet.z);
	int row_count = int(planet.w);
	ivec2 texel = ivec2(int(gl_GlobalInvocationID.x) % size, first_row + int(gl_GlobalInvocationID.x) / size);

	if (texel.y >= min(first_row + row_count, size))
	{
		return;
	}
	vec2 on_sheet = (vec2(texel) + 0.5) / float(size) * CLOUD_MAP_METERS;
	float step_meters = thickness / float(SHADOW_STEPS);
	float depth = 0.0;
	float sine = sun_direction.y;
	// (how far along the ray its point at the layer's base is)
	float base_distance = cloud_ray_distance(0.0, base_height, sine);
	float reached = base_distance;

	for (int k = 0; k < SHADOW_STEPS; k++)
	{
		float height = (float(k) + 0.5) * step_meters;
		float middle = cloud_ray_distance(0.0, base_height + height, sine);
		float end = cloud_ray_distance(0.0, base_height + height + 0.5 * step_meters, sine);

		// (the ray's length through the step, not the step's height)
		depth += field_density(on_sheet + sun_direction.xz * (middle - base_distance), height, SHAPE_LIGHT) * (end - reached);
		reached = end;
	}
	depth *= density;
	// The flocks' too (thin: a light dappling)
	if (flock.w > 0.0)
	{
		float flock_step = flock.y / 6.0;

		flock_level = 1.0;
		for (int k = 0; k < 6; k++)
		{
			float height = (float(k) + 0.5) * flock_step;
			// (the same ray, further up: the flocks' layer starts at flock.x)
			float middle = cloud_ray_distance(0.0, flock.x + height, sine);
			float through = cloud_ray_distance(0.0, flock.x + height + 0.5 * flock_step, sine)
				- cloud_ray_distance(0.0, flock.x + height - 0.5 * flock_step, sine);

			depth += flock_density(on_sheet + sun_direction.xz * (middle - base_distance), height) * FLOCK_EXTINCTION * FLOCK_SHADOW * through;
		}
	}
	// A cloud too far along that ray to be seen from the land casts no
	// shadow on it (cloud_fade: the cloud is not drawn, the sun's disc
	// shines where it is, and the land lay dark for no cloud to be seen)
	imageStore(shadow_image, texel, vec4((1.0 - exp(-depth)) * (1.0 - cloud_fade(base_distance))));
}
#else
void store(ivec2 texel, vec4 result)
{
#ifdef DOME_BLEND
	result = mix(imageLoad(dome_image, texel), result, refresh.x);
#endif
	imageStore(dome_image, texel, result);
}

// The cell a number stands for, cells to a row, rows of them in all: a
// group's 64 together, 8 by 8, not 64 in a row, so its rays go through the
// same clouds and read the same parts of their textures. (Where the rows or
// the columns are not whole eights: one after the other along the rows)
uvec2 block_cell(uint number, uint cells, uint rows)
{
	if (((cells | rows) & 7u) != 0u)
	{
		return uvec2(number % cells, number / cells);
	}
	uint block = number >> 6;
	uint blocks = cells >> 3;

	return 8u * uvec2(block % blocks, block / blocks) + uvec2(number & 7u, (number >> 3) & 7u);
}

void main()
{
	uint spacing = uint(dome.y);
	uint cells = uint(dome.x) / spacing;
	uint number = gl_GlobalInvocationID.x;
	uint first = 0u;
	uint end = cells * cells;

	if (refresh.w > 0.5)
	{
		// A still dome's sixteenth in four goes, a frame's work a quarter
		// of what it was: a band of the blocks' rows a go, from the block
		// refresh.z up to refresh.w. (Neighbours together: one block of
		// each 2x2 a go, all over the sky, was half as dear again a texel
		// on Radu's card, the rays of a go twice as far apart)
		first = uint(refresh.z);
		end = uint(refresh.w);
	}
	if (number >= end - first)
	{
		return;
	}
	// (a band is whole rows: first, a row's first cell)
	ivec2 cell = ivec2(block_cell(number, cells, (end - first) / cells) + uvec2(0u, first / cells));

	if (dome.w > 0.5)
	{
		// Coarse, while the eye moves: one march for each 2x2 block, into
		// all four texels
		ivec2 corner = cell * 2;
#if defined(DOME_APPLY)
		vec4 result = texelFetch(staged_map, cell, 0);
#else
		vec4 result = march(dome_direction((vec2(corner) + 1.0) / dome.x), texel_jitter(cell, refresh.y));
#endif
#ifdef DOME_ASIDE
		// (aside: the march alone, kept by its cell; put into the dome by
		// a frame once it is done)
		imageStore(dome_image, cell, result);
		return;
#endif

		store(corner, result);
		store(corner + ivec2(1, 0), result);
		store(corner + ivec2(0, 1), result);
		store(corner + ivec2(1, 1), result);
		return;
	}
	{
		ivec2 texel = cell * int(spacing);

		if (spacing == 4u)
		{
			uint position = bayer_order[(uint(dome.z) + hash_texel(cell)) & 15u];

			texel += ivec2(position & 3u, position >> 2u);
		}
#if defined(DOME_APPLY)
		store(texel, texelFetch(staged_map, texel, 0));
#elif defined(DOME_ASIDE)
		// (aside: kept at its own texel of the work's picture, the dome's
		// size: passes of any of the sixteen texels in one piece of work)
		imageStore(dome_image, texel, march(dome_direction((vec2(texel) + 0.5) / dome.x), texel_jitter(texel, refresh.y)));
#else
		store(texel, march(dome_direction((vec2(texel) + 0.5) / dome.x), texel_jitter(texel, refresh.y)));
#endif
	}
}
#endif
