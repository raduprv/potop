// wreck_file.c - .wreck files read into a wreck model

#include "wreck_file.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const wreck_file_material_names[WRECK_MATERIAL_COUNT] = { "wood", "brick", "glass" };
const char *const wreck_file_link_names[WRECK_LINK_TYPE_COUNT] = { "nails", "mortar", "foundation", "glazing", "notch", "fiber", "knot" };

// The same word, case aside (plain C11 has no strcasecmp)
static bool same_word(const char *a, const char *b)
{
	while (*a != '\0' && tolower((unsigned char)*a) == tolower((unsigned char)*b))
	{
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

typedef struct
{
	wreck_model_t *model;
	float origin[3];
	float turn[4];
	int unread_lines;
} reading_t;

static void cross_3(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

// A point of the file's frame in the world
static b3Vec3 placed_point(const reading_t *reading, float x, float y, float z)
{
	const float local[3] = { x, y, z };
	float twice_cross[3];
	float second[3];
	float turned[3];

	cross_3(reading->turn, local, twice_cross);
	for (int k = 0; k < 3; k++)
	{
		twice_cross[k] *= 2.0f;
	}
	cross_3(reading->turn, twice_cross, second);
	for (int k = 0; k < 3; k++)
	{
		turned[k] = local[k] + reading->turn[3] * twice_cross[k] + second[k];
	}
	return (b3Vec3){ reading->origin[0] + turned[0], reading->origin[1] + turned[1], reading->origin[2] + turned[2] };
}

// "a, b, c" into the numbers; how many were read
static int read_numbers(const char *text, float *numbers, int most)
{
	int count = 0;
	const char *at = text;

	while (count < most && *at != '\0')
	{
		char *end;
		float value = strtof(at, &end);

		if (end == at)
		{
			break;
		}
		numbers[count++] = value;
		at = end;
		while (*at == ' ' || *at == '\t' || *at == ',')
		{
			at++;
		}
	}
	return count;
}

// The first word of a value, up to its comma or space, and where the rest begins
static const char *first_word(const char *value, char *word, size_t word_size)
{
	size_t length = 0;

	while (*value == ' ' || *value == '\t')
	{
		value++;
	}
	while (value[length] != '\0' && value[length] != ',' && value[length] != ' ' && length + 1 < word_size)
	{
		word[length] = value[length];
		length++;
	}
	word[length] = '\0';
	value += length;
	while (*value == ' ' || *value == '\t' || *value == ',')
	{
		value++;
	}
	return value;
}

static void read_piece(reading_t *reading, const char *key, const char *value)
{
	char word[32];
	const char *rest = first_word(value, word, sizeof(word));
	int material = -1;
	bool box = strcmp(key, "box") == 0;
	int wanted = box ? 10 : 9;
	float numbers[10];
	int count;
	bool tapered;
	b3Vec3 position;
	b3Quat rotation;

	for (int m = 0; m < WRECK_MATERIAL_COUNT; m++)
	{
		if (same_word(word, wreck_file_material_names[m]))
		{
			material = m;
		}
	}
	// (a log: one radius, or where it starts and ends, tapering)
	count = read_numbers(rest, numbers, 10);
	tapered = !box && count == 10;
	if (material < 0 || (count != wanted && !tapered))
	{
		reading->unread_lines++;
		return;
	}
	position = placed_point(reading, numbers[0], numbers[1], numbers[2]);
	// (its own turn, then the file's)
	rotation = b3MulQuat((b3Quat){ { reading->turn[0], reading->turn[1], reading->turn[2] }, reading->turn[3] },
		b3NormalizeQuat((b3Quat){ { numbers[3], numbers[4], numbers[5] }, numbers[6] }));
	rotation = b3NormalizeQuat(rotation);
	if (box)
	{
		wreck_model_add_box(reading->model, position, rotation, (b3Vec3){ numbers[7], numbers[8], numbers[9] }, (wreck_material_t)material, 0xffffffffu);
	}
	else if (tapered)
	{
		wreck_model_add_tapered_log(reading->model, position, rotation, numbers[7], numbers[8], numbers[9], (wreck_material_t)material, 0xffffffffu);
	}
	else
	{
		wreck_model_add_log(reading->model, position, rotation, numbers[7], numbers[8], (wreck_material_t)material, 0xffffffffu);
	}
}

static void read_link(reading_t *reading, const char *value)
{
	char word[32];
	char type_name[32];
	const char *rest = first_word(value, word, sizeof(word));
	int piece_a = atoi(word);
	int piece_b;
	int type = -1;
	float numbers[3];

	rest = first_word(rest, word, sizeof(word));
	piece_b = atoi(word);
	rest = first_word(rest, type_name, sizeof(type_name));
	for (int t = 0; t < WRECK_LINK_TYPE_COUNT; t++)
	{
		if (same_word(type_name, wreck_file_link_names[t]))
		{
			type = t;
		}
	}
	if (type < 0 || read_numbers(rest, numbers, 3) != 3 || piece_a < 0 || piece_a >= reading->model->piece_count || piece_b < WRECK_GROUND
		|| piece_b >= reading->model->piece_count)
	{
		reading->unread_lines++;
		return;
	}
	wreck_model_add_link(reading->model, piece_a, piece_b, placed_point(reading, numbers[0], numbers[1], numbers[2]), (wreck_link_type_t)type);
}

// A line's ends trimmed of spaces (and its end of line)
static char *trimmed(char *text)
{
	char *end;

	while (isspace((unsigned char)*text))
	{
		text++;
	}
	end = text + strlen(text);
	while (end > text && isspace((unsigned char)end[-1]))
	{
		*--end = '\0';
	}
	return text;
}

bool wreck_file_read(const char *path, wreck_model_t *model, const float origin[3], const float turn[4], int *unread_lines)
{
	FILE *file = fopen(path, "r");
	char line[512];
	char section[32] = "";
	reading_t reading;

	if (unread_lines != NULL)
	{
		*unread_lines = 0;
	}
	if (file == NULL)
	{
		return false;
	}
	reading.model = model;
	memcpy(reading.origin, origin, sizeof(reading.origin));
	memcpy(reading.turn, turn, sizeof(reading.turn));
	reading.unread_lines = 0;
	while (fgets(line, sizeof(line), file) != NULL)
	{
		char *comment = strpbrk(line, ";#");
		char *text;
		char *equals;
		char *key;
		char *value;

		if (comment != NULL)
		{
			*comment = '\0';
		}
		text = trimmed(line);
		if (*text == '\0')
		{
			continue;
		}
		if (*text == '[')
		{
			char *close = strchr(text, ']');

			if (close != NULL)
			{
				*close = '\0';
				snprintf(section, sizeof(section), "%s", trimmed(text + 1));
			}
			continue;
		}
		equals = strchr(text, '=');
		if (equals == NULL)
		{
			reading.unread_lines++;
			continue;
		}
		*equals = '\0';
		key = trimmed(text);
		value = trimmed(equals + 1);
		if (strcmp(section, "pieces") == 0 && (strcmp(key, "box") == 0 || strcmp(key, "log") == 0))
		{
			read_piece(&reading, key, value);
		}
		else if (strcmp(section, "links") == 0 && strcmp(key, "link") == 0)
		{
			read_link(&reading, value);
		}
		else
		{
			reading.unread_lines++;
		}
	}
	fclose(file);
	if (unread_lines != NULL)
	{
		*unread_lines = reading.unread_lines;
	}
	return true;
}
