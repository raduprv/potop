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
	float scale;                       // the file's meters to the world's (1: as it is)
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
	const float local[3] = { x * reading->scale, y * reading->scale, z * reading->scale };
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
	uint32_t color;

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
	for (int k = 7; k < count; k++)
	{
		numbers[k] *= reading->scale;
	}
	// (its look, ", look N": kept in its color, which its cut parts copy)
	{
		const char *look_word = strstr(rest, "look");

		color = wreck_file_look_color(look_word != NULL ? atoi(look_word + 4) : 0);
	}
	if (box)
	{
		wreck_model_add_box(reading->model, position, rotation, (b3Vec3){ numbers[7], numbers[8], numbers[9] }, (wreck_material_t)material, color);
	}
	else if (tapered)
	{
		wreck_model_add_tapered_log(reading->model, position, rotation, numbers[7], numbers[8], numbers[9], (wreck_material_t)material, color);
	}
	else
	{
		wreck_model_add_log(reading->model, position, rotation, numbers[7], numbers[8], (wreck_material_t)material, color);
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

// The next line of a text (copied into line, cut short if longer, its end
// of line dropped); false at the text's end
static bool next_line(const char **cursor, char *line, size_t line_size)
{
	const char *at = *cursor;
	size_t length = 0;

	if (*at == '\0')
	{
		return false;
	}
	while (at[length] != '\0' && at[length] != '\n')
	{
		length++;
	}
	*cursor = at + length + (at[length] == '\n' ? 1 : 0);
	if (length >= line_size)
	{
		length = line_size - 1;
	}
	memcpy(line, at, length);
	line[length] = '\0';
	return true;
}

// The next "key = value" of a text, in its section (comments and blank
// lines skipped; a line without '=' counted in unread); false at its end
static bool next_entry(const char **cursor, char *line, size_t line_size, char *section, size_t section_size, char **key, char **value,
	int *unread)
{
	while (next_line(cursor, line, line_size))
	{
		char *comment = strpbrk(line, ";#");
		char *text;
		char *equals;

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
				snprintf(section, section_size, "%s", trimmed(text + 1));
			}
			continue;
		}
		equals = strchr(text, '=');
		if (equals == NULL)
		{
			(*unread)++;
			continue;
		}
		*equals = '\0';
		*key = trimmed(text);
		*value = trimmed(equals + 1);
		return true;
	}
	return false;
}

// A whole file into memory, zero terminated (free it); NULL if it cannot
// be read
static char *load_text(const char *path)
{
	FILE *file = fopen(path, "rb");
	char *text = NULL;
	long size;

	if (file == NULL)
	{
		return NULL;
	}
	if (fseek(file, 0, SEEK_END) == 0 && (size = ftell(file)) >= 0 && fseek(file, 0, SEEK_SET) == 0)
	{
		text = malloc((size_t)size + 1);
		if (text != NULL)
		{
			size_t got = fread(text, 1, (size_t)size, file);

			text[got] = '\0';
		}
	}
	fclose(file);
	return text;
}

bool wreck_file_read(const char *path, wreck_model_t *model, const float origin[3], const float turn[4], int *unread_lines)
{
	char *text = load_text(path);
	bool read;

	if (unread_lines != NULL)
	{
		*unread_lines = 0;
	}
	if (text == NULL)
	{
		return false;
	}
	read = wreck_file_read_text(text, model, origin, turn, 1.0f, unread_lines);
	free(text);
	return read;
}

bool wreck_file_read_text(const char *text, wreck_model_t *model, const float origin[3], const float turn[4], float scale, int *unread_lines)
{
	const char *cursor = text;
	char line[512];
	char section[32] = "";
	char *key;
	char *value;
	reading_t reading;

	if (unread_lines != NULL)
	{
		*unread_lines = 0;
	}
	reading.model = model;
	memcpy(reading.origin, origin, sizeof(reading.origin));
	memcpy(reading.turn, turn, sizeof(reading.turn));
	reading.scale = scale;
	reading.unread_lines = 0;
	while (next_entry(&cursor, line, sizeof(line), section, sizeof(section), &key, &value, &reading.unread_lines))
	{
		if (strcmp(section, "pieces") == 0 && (strcmp(key, "box") == 0 || strcmp(key, "log") == 0))
		{
			read_piece(&reading, key, value);
		}
		else if (strcmp(section, "links") == 0 && strcmp(key, "link") == 0)
		{
			read_link(&reading, value);
		}
		else if (strcmp(section, "leaves") != 0 && strcmp(section, "plaster") != 0 && strcmp(section, "tiles") != 0 && strcmp(section, "shingles") != 0
			&& strcmp(section, "slates") != 0
			&& strcmp(section, "death") != 0 && strcmp(section, "looks") != 0 && strcmp(section, "floor") != 0)
		{
			// (the leaves are wreck_file_read_leaves', the plaster
			// wreck_file_read_plaster's, the tiles and shingles
			// wreck_file_read_tiles', the death wreck_file_read_death's)
			reading.unread_lines++;
		}
	}
	if (unread_lines != NULL)
	{
		*unread_lines = reading.unread_lines;
	}
	return true;
}

int wreck_file_read_leaves(const char *path, const float origin[3], const float turn[4], wreck_file_leaf_t *leaves, int most)
{
	char *text = load_text(path);
	int count;

	if (text == NULL)
	{
		return 0;
	}
	count = wreck_file_read_leaves_text(text, origin, turn, 1.0f, leaves, most);
	free(text);
	return count;
}

int wreck_file_read_leaves_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_leaf_t *leaves, int most)
{
	const char *cursor = text;
	char line[512];
	char section[32] = "";
	char *key;
	char *value;
	reading_t reading;
	int count = 0;

	reading.model = NULL;
	memcpy(reading.origin, origin, sizeof(reading.origin));
	memcpy(reading.turn, turn, sizeof(reading.turn));
	reading.scale = scale;
	reading.unread_lines = 0;
	while (count < most && next_entry(&cursor, line, sizeof(line), section, sizeof(section), &key, &value, &reading.unread_lines))
	{
		char word[32];
		const char *rest;
		float numbers[4];

		if (strcmp(section, "leaves") != 0 || strcmp(key, "leaf") != 0)
		{
			continue;
		}
		rest = first_word(value, word, sizeof(word));
		if (read_numbers(rest, numbers, 4) != 4)
		{
			continue;
		}
		// (the color: the last word, RRGGBB)
		{
			const char *comma = strrchr(rest, ',');
			wreck_file_leaf_t *leaf = &leaves[count++];
			b3Vec3 place = placed_point(&reading, numbers[0], numbers[1], numbers[2]);

			leaf->piece = atoi(word);
			leaf->position[0] = place.x;
			leaf->position[1] = place.y;
			leaf->position[2] = place.z;
			leaf->size = numbers[3] * scale;
			leaf->color = comma != NULL ? (uint32_t)strtoul(comma + 1, NULL, 16) : 0x5a8438u;
		}
	}
	return count;
}

static int read_panels(const char *text, const char *wanted, const float origin[3], const float turn[4], float scale, wreck_file_plaster_t *panels,
	int most)
{
	const char *cursor = text;
	char line[512];
	char section[32] = "";
	char *key;
	char *value;
	reading_t reading;
	int count = 0;

	reading.model = NULL;
	memcpy(reading.origin, origin, sizeof(reading.origin));
	memcpy(reading.turn, turn, sizeof(reading.turn));
	reading.scale = scale;
	reading.unread_lines = 0;
	while (count < most && next_entry(&cursor, line, sizeof(line), section, sizeof(section), &key, &value, &reading.unread_lines))
	{
		float numbers[10];
		wreck_file_plaster_t *panel;
		b3Vec3 place;
		b3Quat rotation;

		// (a roof's: its tiles', its shingles' and its slates' together)
		bool shingles = strcmp(wanted, "tiles") == 0 && strcmp(section, "shingles") == 0;
		bool slates = strcmp(wanted, "tiles") == 0 && strcmp(section, "slates") == 0;

		if ((strcmp(section, wanted) != 0 && !shingles && !slates) || strcmp(key, "panel") != 0 || read_numbers(value, numbers, 10) != 10)
		{
			continue;
		}
		panel = &panels[count++];
		panel->kind = shingles ? WRECK_FILE_SHINGLES : (slates ? WRECK_FILE_SLATES : WRECK_FILE_TILES);
		place = placed_point(&reading, numbers[0], numbers[1], numbers[2]);
		// (its own turn, then the file's)
		rotation = b3NormalizeQuat(b3MulQuat((b3Quat){ { turn[0], turn[1], turn[2] }, turn[3] },
			b3NormalizeQuat((b3Quat){ { numbers[3], numbers[4], numbers[5] }, numbers[6] })));
		panel->position[0] = place.x;
		panel->position[1] = place.y;
		panel->position[2] = place.z;
		panel->rotation[0] = rotation.v.x;
		panel->rotation[1] = rotation.v.y;
		panel->rotation[2] = rotation.v.z;
		panel->rotation[3] = rotation.s;
		panel->half_size[0] = numbers[7] * scale;
		panel->half_size[1] = numbers[8] * scale;
		panel->thickness = numbers[9] * scale;
	}
	return count;
}

uint32_t wreck_file_look_color(int look)
{
	return 0xffffffffu - (uint32_t)(look > 0 && look < WRECK_FILE_LOOKS ? look : 0);
}

int wreck_file_piece_look(uint32_t color)
{
	uint32_t look = 0xffffffffu - color;

	return look < WRECK_FILE_LOOKS ? (int)look : 0;
}

int wreck_file_read_floor_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_slab_t *slabs, int most)
{
	const char *cursor = text;
	char line[512];
	char section[32] = "";
	char *key;
	char *value;
	reading_t reading;
	int count = 0;

	reading.model = NULL;
	memcpy(reading.origin, origin, sizeof(reading.origin));
	memcpy(reading.turn, turn, sizeof(reading.turn));
	reading.scale = scale;
	reading.unread_lines = 0;
	while (text != NULL && count < most && next_entry(&cursor, line, sizeof(line), section, sizeof(section), &key, &value, &reading.unread_lines))
	{
		float numbers[10];
		wreck_file_slab_t *slab;
		b3Vec3 place;
		b3Quat rotation;

		if (strcmp(section, "floor") != 0 || strcmp(key, "slab") != 0 || read_numbers(value, numbers, 10) != 10)
		{
			continue;
		}
		slab = &slabs[count++];
		place = placed_point(&reading, numbers[0], numbers[1], numbers[2]);
		// (its own turn, then the file's)
		rotation = b3NormalizeQuat(b3MulQuat((b3Quat){ { turn[0], turn[1], turn[2] }, turn[3] },
			b3NormalizeQuat((b3Quat){ { numbers[3], numbers[4], numbers[5] }, numbers[6] })));
		slab->position[0] = place.x;
		slab->position[1] = place.y;
		slab->position[2] = place.z;
		slab->rotation[0] = rotation.v.x;
		slab->rotation[1] = rotation.v.y;
		slab->rotation[2] = rotation.v.z;
		slab->rotation[3] = rotation.s;
		for (int k = 0; k < 3; k++)
		{
			slab->half_size[k] = numbers[7 + k] * scale;
		}
	}
	return count;
}

int wreck_file_read_floor(const char *path, const float origin[3], const float turn[4], wreck_file_slab_t *slabs, int most)
{
	char *text = load_text(path);
	int count = wreck_file_read_floor_text(text, origin, turn, 1.0f, slabs, most);

	free(text);
	return count;
}

static int read_panels_from_file(const char *path, const char *wanted, const float origin[3], const float turn[4], wreck_file_plaster_t *panels,
	int most)
{
	char *text = load_text(path);
	int count;

	if (text == NULL)
	{
		return 0;
	}
	count = read_panels(text, wanted, origin, turn, 1.0f, panels, most);
	free(text);
	return count;
}

int wreck_file_read_plaster(const char *path, const float origin[3], const float turn[4], wreck_file_plaster_t *panels, int most)
{
	return read_panels_from_file(path, "plaster", origin, turn, panels, most);
}

int wreck_file_read_tiles(const char *path, const float origin[3], const float turn[4], wreck_file_plaster_t *panels, int most)
{
	return read_panels_from_file(path, "tiles", origin, turn, panels, most);
}

int wreck_file_read_plaster_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_plaster_t *panels, int most)
{
	return read_panels(text, "plaster", origin, turn, scale, panels, most);
}

int wreck_file_read_tiles_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_plaster_t *panels, int most)
{
	return read_panels(text, "tiles", origin, turn, scale, panels, most);
}

const char *const wreck_file_remains_names[WRECK_FILE_REMAINS_COUNT] = { "gone", "seen", "solid" };

void wreck_file_read_looks_text(const char *text, wreck_file_look_key_t look_key, void *user)
{
	const char *cursor = text;
	char line[512];
	char section[32] = "";
	char *key;
	char *value;
	int unread = 0;

	while (text != NULL && next_entry(&cursor, line, sizeof(line), section, sizeof(section), &key, &value, &unread))
	{
		if (strcmp(section, "looks") == 0)
		{
			look_key(user, key, value);
		}
	}
}

void wreck_file_read_looks(const char *path, wreck_file_look_key_t look_key, void *user)
{
	char *text = load_text(path);

	wreck_file_read_looks_text(text, look_key, user);
	free(text);
}

void wreck_file_read_death_text(const char *text, wreck_file_death_t *death)
{
	const char *cursor = text;
	char line[512];
	char section[32] = "";
	char *key;
	char *value;
	int unread = 0;

	memset(death, 0, sizeof(*death));
	while (text != NULL && next_entry(&cursor, line, sizeof(line), section, sizeof(section), &key, &value, &unread))
	{
		char word[32];
		float number;

		if (strcmp(section, "death") != 0)
		{
			continue;
		}
		if (strcmp(key, "remains") == 0)
		{
			first_word(value, word, sizeof(word));
			for (int r = 0; r < WRECK_FILE_REMAINS_COUNT; r++)
			{
				if (same_word(word, wreck_file_remains_names[r]))
				{
					death->has_remains = true;
					death->remains = r;
				}
			}
		}
		else if (strcmp(key, "below") == 0 && read_numbers(value, &number, 1) == 1)
		{
			death->has_below = true;
			death->below = number;
		}
	}
}

int wreck_file_read_details_text(const char *text, wreck_file_detail_t *details, int most)
{
	const char *cursor = text;
	char line[512];
	char section[32] = "";
	char *key;
	char *value;
	int unread = 0;
	int piece = 0;
	int count = 0;

	while (count < most && next_entry(&cursor, line, sizeof(line), section, sizeof(section), &key, &value, &unread))
	{
		char word[32];
		const char *rest;
		const char *detail;
		bool box;
		bool known = false;
		float numbers[10];
		int numbers_read;

		if (strcmp(section, "pieces") != 0 || (strcmp(key, "box") != 0 && strcmp(key, "log") != 0))
		{
			continue;
		}
		// (numbered as wreck_file_read numbers them: the lines it reads)
		box = strcmp(key, "box") == 0;
		rest = first_word(value, word, sizeof(word));
		for (int m = 0; m < WRECK_MATERIAL_COUNT; m++)
		{
			known = known || same_word(word, wreck_file_material_names[m]);
		}
		numbers_read = read_numbers(rest, numbers, 10);
		if (!known || (box ? numbers_read != 10 : numbers_read != 9 && numbers_read != 10))
		{
			continue;
		}
		detail = strstr(rest, "detail");
		details[count].lamp = strstr(rest, "lamp") != NULL;
		memcpy(details[count].position, numbers, sizeof(details[count].position));
		if (detail == NULL || read_numbers(detail + 6, details[count].cell, 4) != 4)
		{
			memset(details[count].cell, 0, sizeof(details[count].cell));
			detail = NULL;
		}
		if (detail != NULL || details[count].lamp)
		{
			details[count++].piece = piece;
		}
		piece++;
	}
	return count;
}

int wreck_file_read_details(const char *path, wreck_file_detail_t *details, int most)
{
	char *text = load_text(path);
	int count;

	if (text == NULL)
	{
		return 0;
	}
	count = wreck_file_read_details_text(text, details, most);
	free(text);
	return count;
}
