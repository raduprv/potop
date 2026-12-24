// The animal maker: an animal's body, bones and clips straight into a .pact
// (engine/actor_format.h), with the lines it needs in data/actors.ini.
//
//     tools/potop_animal fox --out fox.pact [--cell METERS]
//
// Beside the .pact it writes fox.ini, what actors.ini takes today, and
// fox.paces, the numbers of the gaits the engine does not have yet (trot,
// run, leap), for tools/actor_stage.c. No textures or models of others in
// it: all of it is made here.

#include <stdio.h>
#include <stdlib.h>

#include "animal_body.h"
#include "animal_move.h"
#include "miniz.h"

static bool write_animal(const animal_t *animal, const animal_moves_t *moves, const char *path)
{
	FILE *file = fopen(path, "wb");
	actor_file_header_t header = { .version = ACTOR_FILE_VERSION, .extra_flags = ACTOR_FILE_HAS_FUR, .texture_flags = ACTOR_TEXTURE_ALPHA_TESTED,
		.fur_index_count = animal->skin_index_count };
	mz_ulong packed_size = mz_compressBound((mz_ulong)(animal->picture_width * animal->picture_height * 4));
	unsigned char *packed = malloc(packed_size);
	bool ok = file != NULL && packed != NULL
		&& mz_compress(packed, &packed_size, animal->picture, (mz_ulong)(animal->picture_width * animal->picture_height * 4)) == MZ_OK;

	if (ok)
	{
		memcpy(header.magic, ACTOR_FILE_MAGIC, 4);
		header.bone_count = ANIMAL_BONES;
		header.vertex_count = animal->vertex_count;
		header.index_count = animal->index_count;
		header.clip_count = (uint32_t)moves->count;
		header.action_count = (uint32_t)moves->count;
		header.texture_width = (uint32_t)animal->picture_width;
		header.texture_height = (uint32_t)animal->picture_height;
		header.texture_compressed_size = (uint32_t)packed_size;
		for (int k = 0; k < 3; k++)
		{
			header.bounds_minimum[k] = 1e9f;
			header.bounds_maximum[k] = -1e9f;
		}
		for (uint32_t v = 0; v < animal->vertex_count; v++)
		{
			for (int k = 0; k < 3; k++)
			{
				header.bounds_minimum[k] = fminf(header.bounds_minimum[k], animal->vertices[v].position[k]);
				header.bounds_maximum[k] = fmaxf(header.bounds_maximum[k], animal->vertices[v].position[k]);
			}
		}
		ok = fwrite(&header, sizeof(header), 1, file) == 1;
		for (int b = 0; b < ANIMAL_BONES && ok; b++)
		{
			const animal_bone_t *from = &animal->bones[b];
			vector_t place = from->parent >= 0 ? vector_subtract(from->place, animal->bones[from->parent].place) : from->place;
			actor_file_bone_t bone = { .parent = from->parent, .translation = { place.x, place.y, place.z }, .rotation = { 0.0f, 0.0f, 0.0f, 1.0f },
				.inverse_bind = { 1.0f, 0.0f, 0.0f, -from->place.x, 0.0f, 1.0f, 0.0f, -from->place.y, 0.0f, 0.0f, 1.0f, -from->place.z } };

			memcpy(bone.name, from->name, sizeof(bone.name));
			ok = fwrite(&bone, sizeof(bone), 1, file) == 1;
		}
		ok = ok && fwrite(animal->vertices, sizeof(actor_file_vertex_t), animal->vertex_count, file) == animal->vertex_count;
		ok = ok && fwrite(animal->indices, sizeof(uint32_t), animal->index_count, file) == animal->index_count;
		for (int c = 0; c < moves->count && ok; c++)
		{
			actor_file_clip_t clip = { .duration_seconds = moves->clips[c].seconds, .frame_count = moves->clips[c].frame_count };

			memcpy(clip.name, moves->clips[c].name, sizeof(clip.name));
			ok = fwrite(&clip, sizeof(clip), 1, file) == 1
				&& fwrite(moves->clips[c].frames, sizeof(animal_pose_t), clip.frame_count, file) == clip.frame_count;
		}
		for (int c = 0; c < moves->count && ok; c++)
		{
			actor_file_action_t action = { .clip = c, .flags = moves->clips[c].loop ? ACTOR_ACTION_LOOP : 0u };

			memcpy(action.name, moves->clips[c].name, sizeof(action.name));
			ok = fwrite(&action, sizeof(action), 1, file) == 1;
		}
		ok = ok && fwrite(packed, 1, packed_size, file) == packed_size
			&& fwrite(animal->fur, sizeof(*animal->fur), animal->vertex_count, file) == animal->vertex_count;
	}
	free(packed);
	if (file != NULL)
	{
		ok = fclose(file) == 0 && ok;
	}
	return ok;
}

// The file beside the .pact with another ending
static FILE *open_beside(const char *path, const char *ending)
{
	char name[512];
	size_t length = strlen(path);

	if (length > 5 && strcmp(path + length - 5, ".pact") == 0)
	{
		length -= 5;
	}
	snprintf(name, sizeof(name), "%.*s%s", (int)length, path, ending);
	return fopen(name, "w");
}

static bool write_numbers(const char *kind, const animal_moves_t *moves, const char *path)
{
	const animal_paces_t *p = &moves->paces;
	FILE *ini = open_beside(path, ".ini");
	FILE *paces = open_beside(path, ".paces");

	if (ini != NULL)
	{
		fprintf(ini, "[%s]\nmodel = %s\nidle_action = idle\nwalk_action = walk\n", kind, kind);
		fprintf(ini, "walk_meters_per_second = %.3f\nwalk_cycle_meters = %.3f\nwalk_turn_degrees = %.1f\n", (double)p->walk_meters_per_second,
			(double)p->walk_cycle_meters, (double)p->walk_turn_degrees);
		fprintf(ini, "run_meters_per_second = %.2f\n", (double)(3.0f * p->walk_meters_per_second));
		fprintf(ini, "turn_degrees_per_second = %.0f\npivot_degrees_per_second = %.0f\nspot_turn_degrees = 0\n", (double)p->turn_degrees_per_second,
			(double)p->turn_degrees_per_second);
		fprintf(ini, "ground_align = 1\nstep_meters = 0.3\nmaximum_slope_degrees = 45\nsight_meters = 40\n");
		fprintf(ini, "jump_up_meters = 0.9\njump_down_meters = 1.5\n");
		fprintf(ini, "jump_takeoff_pitch_degrees = %.1f\njump_landing_pitch_degrees = %.1f\n", (double)p->jump_pitch[0], (double)p->jump_pitch[1]);
		fprintf(ini, "jump_center_meters = %.3f\njump_center_ahead_meters = %.3f\n", (double)p->jump_center[0], (double)p->jump_center[1]);
		fprintf(ini, "jump_start_center_meters = %.3f\njump_land_center_meters = %.3f\n", (double)p->jump_ends[0], (double)p->jump_ends[1]);
		fclose(ini);
	}
	if (paces != NULL)
	{
		fprintf(paces, "trot_cycle_meters = %.4f\ntrot_meters_per_second = %.4f\n", (double)p->trot_cycle_meters, (double)p->trot_meters_per_second);
		fprintf(paces, "run_cycle_meters = %.4f\nrun_meters_per_second = %.4f\n", (double)p->run_cycle_meters, (double)p->run_meters_per_second);
		fprintf(paces, "leap_takeoff_pitch_degrees = %.4f\nleap_landing_pitch_degrees = %.4f\n", (double)p->leap_pitch[0], (double)p->leap_pitch[1]);
		fprintf(paces, "leap_center_meters = %.4f\nleap_center_ahead_meters = %.4f\n", (double)p->leap_center[0], (double)p->leap_center[1]);
		fprintf(paces, "leap_start_center_meters = %.4f\nleap_land_center_meters = %.4f\n", (double)p->leap_ends[0], (double)p->leap_ends[1]);
		fprintf(paces, "leap_run_phase = %.4f\n", (double)p->leap_run_phase);
		fclose(paces);
	}
	return ini != NULL && paces != NULL;
}

int main(int argc, char **argv)
{
	const char *kind = NULL;
	const char *path = NULL;
	float cell = 0.0062f;
	animal_t animal;
	animal_moves_t moves;
	bool ok;

	for (int k = 1; k < argc; k++)
	{
		if (strcmp(argv[k], "--out") == 0 && k + 1 < argc)
		{
			path = argv[++k];
		}
		else if (strcmp(argv[k], "--cell") == 0 && k + 1 < argc)
		{
			cell = number_clamp((float)atof(argv[++k]), 0.003f, 0.02f);
		}
		else if (kind == NULL && argv[k][0] != '-')
		{
			kind = argv[k];
		}
		else
		{
			fprintf(stderr, "What is '%s'?\n", argv[k]);
			return 1;
		}
	}
	if (kind == NULL || path == NULL || strcmp(kind, "fox") != 0)
	{
		fprintf(stderr, "Usage: potop_animal fox --out fox.pact [--cell METERS]\n");
		return 1;
	}
	if (!animal_fox(&animal, cell))
	{
		fprintf(stderr, "Out of memory making its body\n");
		return 1;
	}
	if (!animal_fox_moves(&animal, &moves))
	{
		fprintf(stderr, "Out of memory making its clips\n");
		animal_destroy(&animal);
		return 1;
	}
	printf("%s: %d bones, %u vertices, %u triangles (%u of them tufts), %d clips\n", kind, ANIMAL_BONES, animal.vertex_count, animal.index_count / 3,
		(animal.index_count - animal.skin_index_count) / 3, moves.count);
	for (int c = 0; c < moves.count; c++)
	{
		printf("  %-12s %.3f s, %u frames%s", moves.clips[c].name, (double)moves.clips[c].seconds, moves.clips[c].frame_count, moves.clips[c].loop ? ", round and round" : "");
		if (moves.clips[c].overreach_meters > 0.0005f)
		{
			printf(", a foot %.1f cm out of its leg's reach", (double)(moves.clips[c].overreach_meters * 100.0f));
		}
		printf("\n");
	}
	ok = write_animal(&animal, &moves, path) && write_numbers(kind, &moves, path);
	if (!ok)
	{
		fprintf(stderr, "Cannot write %s\n", path);
	}
	animal_moves_destroy(&moves);
	animal_destroy(&animal);
	return ok ? 0 : 1;
}
