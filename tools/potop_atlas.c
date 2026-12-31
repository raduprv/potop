// potop_atlas: puts the picture atlas together (data/textures/pictures.dds)
// from the pictures its list names (data/textures/pictures.ini, which the
// tools keep: tools/picture_atlas.h). What did not change since is not
// compressed again. A desktop tool: it is not part of the game and never
// ships with it.
//
//   potop_atlas [--data DIR] [--name NAME]
//
//   --data DIR     the game's data directory (data)
//   --name NAME    another atlas than pictures (DIR/textures/NAME.ini)

#include <stdio.h>
#include <string.h>

#include "picture_atlas.h"

int main(int argument_count, char **arguments)
{
	const char *data_directory = "data";
	const char *name = PICTURE_ATLAS_NAME;

	for (int i = 1; i < argument_count; i++)
	{
		if (strcmp(arguments[i], "--data") == 0 && i + 1 < argument_count)
		{
			data_directory = arguments[++i];
		}
		else if (strcmp(arguments[i], "--name") == 0 && i + 1 < argument_count)
		{
			name = arguments[++i];
		}
		else
		{
			fprintf(stderr, "potop_atlas [--data DIR] [--name NAME]\n");
			return 2;
		}
	}
	if (!picture_atlas_compose(name, data_directory))
	{
		fprintf(stderr, "potop_atlas: %s\n", picture_atlas_last_error());
		return 1;
	}
	return 0;
}
