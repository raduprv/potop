// How each soil behaves: water absorption, friction, erosion, collapse.
// Read from data/soils.ini, one section per soil (sand, earth, clay, rock,
// silt; the others are one of these to the water: soil_kinds), on top of compiled-in defaults. materials.ini says what the ground
// looks like; soils.ini says what it does.

#ifndef SOILS_H
#define SOILS_H

#include "terrain.h"

// What a soil is, a line each (soils.c): the engine and the editor go by
// these, so that a new one is a soil_type_t, a line and a material
typedef struct
{
	const char *name;              // in the ini files
	const char *label;             // on the editor's button
	const char *icon;              // ui.ini's key
	const char *tooltip;
	int material;                  // what it shows bare (material_type_t)
	// The soil it is to the water: how it soaks, drags, erodes. The card's
	// simulation knows the first four alone. Itself: its own section of
	// soils.ini; another: that one's
	soil_type_t water_as;
	// Whether "all" soils, and an object type that names none, mean it too:
	// not where only what is told to grows
	bool among_all;
} soil_kind_t;

extern const soil_kind_t soil_kinds[SOIL_TYPE_COUNT];

typedef struct
{
	// Infiltration: how fast dry soil drinks water standing on it, and how
	// much water a column of it can hold before it is saturated
	float infiltration_millimeters_per_second;
	float capacity_millimeters;
	// Multiplies the water's bed friction
	float friction_factor;
	// Erosion: below this flow speed the water does not pick anything up;
	// above it, a cell loses this fraction of its carrying shortfall per
	// second (higher = erodes faster)
	float critical_speed_meters_per_second;
	float erodibility;
	// Steepest slope (meters per meter) the soil holds under water before
	// banks collapse
	float wet_talus_slope;
} soil_properties_t;

typedef struct
{
	soil_properties_t soils[SOIL_PROPERTY_COUNT];

	// How much sediment flowing water can carry: capacity (meters of
	// material per cell) = transport_capacity * depth * (speed - critical)
	float transport_capacity;
	// Fraction of the excess sediment settling per second where the water
	// carries more than it can
	float deposition_rate;
	// Wet soil starts eroding at this fraction of its critical speed
	float wet_critical_speed_factor;
	// Soil moisture drains away (where no water stands on it) at this rate
	float drying_millimeters_per_second;
	// Silt starts showing at this thickness and covers the ground fully at
	// silt_full_millimeters
	float silt_visible_millimeters;
	float silt_full_millimeters;
	// Erosion stops this close to the bedrock
	float minimum_soil_millimeters;
	// Generated soil depth over the bedrock: deep in flat valleys, thin on
	// steep slopes and peaks
	float soil_depth_minimum_meters;
	float soil_depth_maximum_meters;
	// Under water, a cell standing above (or below) both its neighbors on a
	// line, the one cell sawtooth erosion leaves behind, gives this fraction
	// of the difference to them (or takes it) per bank check; 0 disables
	float erosion_smoothing;
} soil_settings_t;

void soils_set_defaults(soil_settings_t *settings);

// Applies data/soils.ini (if present) over the current values.
void soils_load(soil_settings_t *settings);

const char *soils_name(int soil);

// A list of soils' names, comma separated, or all, as a bit each
// (1 << soil_type_t). False: one it does not know
bool soils_parse_mask(const char *value, uint8_t *mask_out);
// What none named means
uint8_t soils_all_mask(void);

#endif
