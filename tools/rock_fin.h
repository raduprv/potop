// A fin: one body of layered stone standing on edge, seen from in front by
// its outline, with holes worn through it (the rock arches). Not stacked of
// blocks as a tor is: what makes it rock is what broke off it. Its beds
// stick out or are worn back; its upright joints cut it; round a hole the
// stone comes off in curved sheets, sharp edged, and cracks run along
// where the next ones will.
//
// A plan's lines for it, after "fin NAME" (rock_grow.h: the rest of a plan):
//
//   at X Y Z                   where its own 0,0,0 is
//   turn YAW                   degrees
//   outline X,Y,HALF ...       round it as seen from in front (either way round), a curve through the points; HALF: half
//                              how thick it is there
//   hole X,Y ...               the same for a hole through it (up to four)
//   beds THICKNESS RELIEF      how thick its beds are, about, and how far they stick out or are worn back (1.2 0.25)
//   dip DEGREES                the beds'
//   bow M                      its middle bent out this much, seen from above
//   sway M                     its middle wandering to and fro
//   sheets M                   how thick what came off round its holes was, about (0.6)
//   spalls M                   the same off its faces (0.4)
//   joints X X ..              upright cracks across it
//   round M                    how worn its crest is (1.2)
//   rough M                    how far its broken faces are from flat (0.35)
//   seed N

#ifndef ROCK_FIN_H
#define ROCK_FIN_H

#include <stdbool.h>
#include <stdint.h>

#define FIN_MAX_POINTS 40
#define FIN_MAX_HOLES 4
#define FIN_MAX_JOINTS 10
#define FIN_MAX_BEDS 128

typedef struct
{
	char name[32];
	float at[3];
	float turn;
	int outline_count;
	float outline[FIN_MAX_POINTS][3];
	int hole_count;
	int hole_counts[FIN_MAX_HOLES];
	float holes[FIN_MAX_HOLES][FIN_MAX_POINTS][2];
	float bed_thickness;
	float bed_relief;
	float dip;
	float bow;
	float sway;
	float sheets;
	float spalls;
	int joint_count;
	float joints[FIN_MAX_JOINTS];
	float round;
	float rough;
	uint32_t seed;
} rock_fin_t;

// One made: its curves as a picture of distances, its beds told apart
typedef struct
{
	rock_fin_t plan;
	float cosine;
	float sine;
	float low[2];                          // the picture's corner (its own x, y), its cells, how many
	float cell;
	int counts[2];
	float *cells;                          // for each: out of the outline (under 0: in it), out of the holes, half its thickness
	float bed_tops[FIN_MAX_BEDS];          // from its lowest up
	float bed_outs[FIN_MAX_BEDS];          // how far out (-1..1)
	float bed_tones[FIN_MAX_BEDS];         // light or dark (-1..1)
	float bed_slants[FIN_MAX_BEDS];        // its inner layers' (0: flat; dunes' lee sides were not)
	int bed_count;
	float middle_x;
	float half_x;
} fin_t;

void rock_fin_defaults(rock_fin_t *plan);
// (false: out of memory)
bool fin_create(fin_t *fin, const rock_fin_t *plan);
void fin_destroy(fin_t *fin);
// How far a point is out of it, about (under 0: in it). finest: cracks
// narrower than about twice this are left out (0: none)
float fin_distance(const fin_t *fin, float x, float y, float z, float finest);
// Its bed's tone there (-1..1), how newly broken it is, how much in a crack (0..1)
void fin_look(const fin_t *fin, float x, float y, float z, float *tone, float *fresh, float *crack);
void fin_bounds(const fin_t *fin, float low[3], float high[3]);

#endif
