// wb_atlas.h - the wreck atlas baked: the woods and stones the game's
// breakable buildings (and WreckingBall's) are drawn from, side by side in
// one picture (engine/wreck_mesh.h: WRECK_MESH_ATLAS_COLUMNS columns, each
// WRECK_MESH_ATLAS_COLUMN_PIXELS wide and WRECK_MESH_ATLAS_PIXELS high,
// repeating down), into the game's data/textures/wreck_atlas_color.png,
// _normal.png, _arm.png.
//
// Its columns are data/wreck.ini's [atlas]:
//
//   column_0 = props/textures/carved_oak, 0
//   column_3 = props/textures/granite, 0
//
// each a texture's name (NAME_color.png, NAME_normal.png, NAME_arm.png
// under data/, a meter a repeat) and whether its grain runs across it (1:
// turned a quarter as it is baked, its normals with it, so every column's
// grain runs down). A column not given is a plain grey.

#ifndef WB_ATLAS_H
#define WB_ATLAS_H

#include <stdbool.h>
#include <stddef.h>

#define WB_ATLAS_SOURCE_LENGTH 160

typedef struct
{
	char name[WB_ATLAS_SOURCE_LENGTH]; // empty: none
	bool turned;
} wb_atlas_column_t;

// The columns data/wreck.ini gives (the rest as the game's defaults:
// carved oak, hewn dark wood, the houses' timber, granite)
void wb_atlas_read_columns(const char *game_ini_path, wb_atlas_column_t *columns);

// The atlas baked into the data directory (the one data/wreck.ini is in),
// unless (always false) it is there already, newer than wreck.ini and
// than every picture it is made of. False (and why, in message) if it
// could not be written
bool wb_atlas_bake(const char *data_directory, bool always, char *message, size_t message_size);

// The names it is baked into, under data/
extern const char *const wb_atlas_names[3];

#endif
