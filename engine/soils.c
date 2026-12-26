// Soil properties. See soils.h.

#include "soils.h"
#include "ini_parser.h"
#include "materials.h"

#include <SDL3/SDL.h>

const soil_kind_t soil_kinds[SOIL_TYPE_COUNT] =
{
	[SOIL_SAND] = { "sand", "Sand", "soil_sand", "Sand (5): washes away easily", MATERIAL_SAND, SOIL_SAND, true },
	[SOIL_EARTH] = { "earth", "Earth", "soil_earth", "Earth (6)", MATERIAL_DIRT, SOIL_EARTH, true },
	[SOIL_CLAY] = { "clay", "Clay", "soil_clay", "Clay (7): holds water back", MATERIAL_CLAY, SOIL_CLAY, true },
	[SOIL_ROCK] = { "rock", "Rock", "soil_rock", "Rock (8): does not erode", MATERIAL_ROCK, SOIL_ROCK, true },
	[SOIL_ARID] = { "arid", "Arid", "soil_arid", "Arid (9): a dry land's red earth, for cacti; to the water it is earth", MATERIAL_ARID, SOIL_EARTH, false },
};

// (a bit a soil: soils_parse_mask; the card's four soils)
SDL_COMPILE_TIME_ASSERT(soils_fit_a_mask, SOIL_TYPE_COUNT <= 8);

const char *soils_name(int soil)
{
	return soil >= 0 && soil < SOIL_TYPE_COUNT ? soil_kinds[soil].name : (soil == SOIL_SILT ? "silt" : "?");
}

uint8_t soils_all_mask(void)
{
	uint8_t mask = 0;

	for (int soil = 0; soil < SOIL_TYPE_COUNT; soil++)
	{
		mask |= (uint8_t)(soil_kinds[soil].among_all ? 1u << soil : 0u);
	}
	return mask;
}

bool soils_parse_mask(const char *value, uint8_t *mask_out)
{
	char buffer[128];
	char *items[8];
	int count;
	uint8_t mask = 0;

	SDL_strlcpy(buffer, value, sizeof(buffer));
	count = ini_split_list(buffer, items, 8);
	for (int i = 0; i < count; i++)
	{
		bool known = SDL_strcasecmp(items[i], "all") == 0;

		mask |= known ? soils_all_mask() : 0;
		for (int soil = 0; soil < SOIL_TYPE_COUNT; soil++)
		{
			if (SDL_strcasecmp(items[i], soil_kinds[soil].name) == 0)
			{
				mask |= (uint8_t)(1u << soil);
				known = true;
			}
		}
		if (!known)
		{
			return false;
		}
	}
	*mask_out = mask;
	return true;
}

// Those that are another one to the water have its properties
static void share_properties(soil_settings_t *settings)
{
	for (int soil = 0; soil < SOIL_TYPE_COUNT; soil++)
	{
		settings->soils[soil] = settings->soils[soil_kinds[soil].water_as];
	}
}

static void set_soil(soil_properties_t *soil, float infiltration, float capacity, float friction, float critical_speed,
	float erodibility, float wet_talus)
{
	soil->infiltration_millimeters_per_second = infiltration;
	soil->capacity_millimeters = capacity;
	soil->friction_factor = friction;
	soil->critical_speed_meters_per_second = critical_speed;
	soil->erodibility = erodibility;
	soil->wet_talus_slope = wet_talus;
}

void soils_set_defaults(soil_settings_t *settings)
{
	SDL_zerop(settings);
	// These are game values, picked to look right at game speed: real
	// infiltration is one to two orders of magnitude slower
	set_soil(&settings->soils[SOIL_SAND], 2.0f, 60.0f, 1.0f, 0.25f, 0.8f, 0.6f);
	set_soil(&settings->soils[SOIL_EARTH], 0.5f, 80.0f, 1.3f, 0.45f, 0.4f, 0.8f);
	set_soil(&settings->soils[SOIL_CLAY], 0.05f, 100.0f, 1.1f, 0.8f, 0.2f, 1.0f);
	set_soil(&settings->soils[SOIL_ROCK], 0.0f, 0.0f, 0.8f, 100.0f, 0.0f, 100.0f);
	set_soil(&settings->soils[SOIL_SILT], 0.2f, 80.0f, 0.9f, 0.2f, 1.0f, 0.4f);

	settings->transport_capacity = 0.05f;
	settings->deposition_rate = 0.6f;
	settings->wet_critical_speed_factor = 0.6f;
	settings->drying_millimeters_per_second = 0.1f;
	settings->silt_visible_millimeters = 3.0f;
	settings->silt_full_millimeters = 40.0f;
	settings->minimum_soil_millimeters = 1.0f;
	settings->soil_depth_minimum_meters = 0.3f;
	settings->soil_depth_maximum_meters = 4.0f;
	settings->erosion_smoothing = 0.5f;
	share_properties(settings);
}

static bool soil_key_callback(void *user_data, const char *section, const char *key, const char *value)
{
	soil_settings_t *settings = user_data;
	soil_properties_t *soil = NULL;

	if (SDL_strcmp(section, "general") == 0)
	{
		if (SDL_strcmp(key, "transport_capacity") == 0) return ini_value_to_float(value, &settings->transport_capacity);
		if (SDL_strcmp(key, "deposition_rate") == 0) return ini_value_to_float(value, &settings->deposition_rate);
		if (SDL_strcmp(key, "wet_critical_speed_factor") == 0) return ini_value_to_float(value, &settings->wet_critical_speed_factor);
		if (SDL_strcmp(key, "drying_millimeters_per_second") == 0) return ini_value_to_float(value, &settings->drying_millimeters_per_second);
		if (SDL_strcmp(key, "silt_visible_millimeters") == 0) return ini_value_to_float(value, &settings->silt_visible_millimeters);
		if (SDL_strcmp(key, "silt_full_millimeters") == 0) return ini_value_to_float(value, &settings->silt_full_millimeters);
		if (SDL_strcmp(key, "minimum_soil_millimeters") == 0) return ini_value_to_float(value, &settings->minimum_soil_millimeters);
		if (SDL_strcmp(key, "soil_depth_minimum_meters") == 0) return ini_value_to_float(value, &settings->soil_depth_minimum_meters);
		if (SDL_strcmp(key, "soil_depth_maximum_meters") == 0) return ini_value_to_float(value, &settings->soil_depth_maximum_meters);
		if (SDL_strcmp(key, "erosion_smoothing") == 0) return ini_value_to_float(value, &settings->erosion_smoothing);
		return false;
	}

	for (int i = 0; i < SOIL_PROPERTY_COUNT; i++)
	{
		if (SDL_strcmp(section, soils_name(i)) == 0)
		{
			soil = &settings->soils[i];
		}
	}
	if (soil == NULL)
	{
		return false;
	}
	if (SDL_strcmp(key, "infiltration_millimeters_per_second") == 0) return ini_value_to_float(value, &soil->infiltration_millimeters_per_second);
	if (SDL_strcmp(key, "capacity_millimeters") == 0) return ini_value_to_float(value, &soil->capacity_millimeters);
	if (SDL_strcmp(key, "friction_factor") == 0) return ini_value_to_float(value, &soil->friction_factor);
	if (SDL_strcmp(key, "critical_speed_meters_per_second") == 0) return ini_value_to_float(value, &soil->critical_speed_meters_per_second);
	if (SDL_strcmp(key, "erodibility") == 0) return ini_value_to_float(value, &soil->erodibility);
	if (SDL_strcmp(key, "wet_talus_slope") == 0) return ini_value_to_float(value, &soil->wet_talus_slope);
	return false;
}

void soils_load(soil_settings_t *settings)
{
	ini_parse_data_file("soils.ini", soil_key_callback, settings);
	share_properties(settings);
}
