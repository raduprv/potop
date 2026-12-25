// What makes one kind of animal another, for the animal maker: its bones as
// it stands, its flesh, its coat, its clips, and the numbers its head goes
// by. The fox's are in animal_body.c, animal_coat.c and animal_move.c, the
// hare's in animal_hare.c, the wolf's in animal_wolf.c, the fallow deer's in
// animal_deer.c, the bear's in animal_bear.c, the cow's in animal_cow.c
// (their clips in animal_move.c).

#ifndef ANIMAL_KIND_H
#define ANIMAL_KIND_H

#include "animal_body.h"
#include "animal_move.h"

#define ANIMAL_CONES_MOST 128
#define STRIP_COLUMNS 8                    // the tufts' pictures, across the top

// The tufts' colors, a strip each
enum
{
	STRIP_RED,                             // the coat's middling color
	STRIP_RUST,                            // darker
	STRIP_DARK,
	STRIP_WHITE,
	STRIP_CREAM,
	STRIP_ORANGE,                          // lighter
	STRIP_TIP,                             // the tail's end
	STRIP_WHISKERS
};

// A rounded cone of flesh on a bone, from one point to the other
typedef struct
{
	int bone;
	vector_t from;
	vector_t to;
	float from_radius;
	float to_radius;
	float narrow;                          // across against its height (1: round); an ear's: its side, how thick (1: the fox's)
	bool ear;                              // not a cone: an ear, from its root to its tip, cupped
	bool chained;                          // one of a row that goes on from one to the next (a tail): no knot where they meet
	bool hangs;                            // not one skin with the rest: a shape of its own, set into it, that goes with its own bone alone (an udder; no leg passing by pulls it)
	float fur_length;
	vector_t combed;                       // the way its fur lies, as long as it leans
} cone_t;

typedef struct
{
	cone_t cones[ANIMAL_CONES_MOST];
	int count;
	float nose_z;                          // no fur past this
	float eye_bare;                        // nor so near its eyes' middles
	float melt;                            // how far one cone melts into the next
	bool heavy;                            // a bone moves only the skin it is joined to, not what hangs or lies by it (an udder by a shin)
	float fur_least;                       // shorter fur is none
	float blend;                           // how far a joint's bend spreads over the skin
	float eye_ease;                        // from there on it grows to its length in so far
} flesh_t;

// A kind's tufts at a point: how many a square meter, how long and wide,
// how far they stand off, their picture
typedef struct
{
	float thick;
	float size[2];                         // across, along
	float rise;
	int strip;
} tuft_t;

typedef struct animal_kind_s
{
	const char *name;
	const char *settings;                  // actors.ini's lines that are not worked out from its clips
	void (*bones)(animal_t *animal);
	void (*flesh)(const animal_t *animal, flesh_t *flesh);
	vector_t (*color)(const animal_t *animal, vector_t p, vector_t n, int bone); // sRGB, 0 to 255
	bool (*tuft)(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft); // false: none
	bool (*moves)(const animal_t *animal, animal_moves_t *moves);
	// What of it has more texels than the rest, so many times (antlers, bare
	// and near the eye; NULL: nothing)
	bool (*finer)(const animal_t *animal, vector_t p);
	float finer_times;
	// Its hind legs are never folded shorter than so much of their bones'
	// length (long hind feet, tipped up, put the hock at the hip and the knee
	// through the back); 0: as they come
	float fold_least;
	// How far its parts melt into one another, against the fox's (0: as
	// much): more for a heavy, smooth one (its joints' bends spread wider
	// over the skin too)
	float softer;
	float cell_meters;                     // how fine its triangles are, if not told
	// How many times bigger than its numbers it is made at the end (0: as
	// they are): big animals are drawn as big as the fox, which the maker's
	// own small numbers were made for
	float size;
	// Its eyes: their size, where they are looked for from (against the
	// head's bone, the left one's), the way they look, how far their inner
	// corner is down (radians), their colors: iris in and out, the lids
	float eye_meters;
	float eye_shown;                       // how far they stand out of its head (0: the fox's)
	vector_t eye_from;
	vector_t eye_out;
	float eye_tilt;
	float eye_open;                        // how far apart its lids are (0: the fox's; more than 1: farther)
	float pupil[2];                        // half its width and height, of the eye's
	float iris[2][3];
	float lids[3];
	// Its mouth, against the head's bone: where its corners are, ahead (0:
	// it is not cut open, only painted), how high the cut is there and how
	// it climbs; how big its teeth are, the long ones
	float mouth_z;
	float mouth_y;
	float mouth_slope;
	float teeth_meters;
	// Its nose: bare past so far ahead and up
	float nose_z;
	float nose_y;
	vector_t whiskers;                     // the first on its left
	float whiskers_meters;
	float strips[STRIP_COLUMNS][2][3];     // the tufts' colors, dark to light
} animal_kind_t;

extern const animal_kind_t animal_fox;
extern const animal_kind_t animal_hare;
extern const animal_kind_t animal_wolf;
extern const animal_kind_t animal_deer;
extern const animal_kind_t animal_stag;
extern const animal_kind_t animal_bear;
extern const animal_kind_t animal_cow;
extern const animal_kind_t animal_cow_brown;

// For the kinds: animal_body.c's
void bone_set(animal_t *animal, int bone, const char *name, int parent, float x, float y, float z);
// (front, hind: each leg bone's place on the left, standing)
void leg_bones_set(animal_t *animal, const float front[LEG_BONES][3], const float hind[LEG_BONES][3]);
cone_t *cone_add(flesh_t *flesh, int bone, vector_t from, float from_radius, vector_t to, float to_radius, float narrow);
void furred(cone_t *cone, float length, float x, float y, float z, float lean);
vector_t moved(vector_t place, float x, float y, float z);
// animal_coat.c's: noise 0 to 1, a color drawn toward another, a soft step,
// whether a bone is a leg's
float noise_at(vector_t p, float scale);
void toward(vector_t *color, float r, float g, float b, float amount);
float above(float value, float edge, float soft);
bool is_leg(int bone, bool *front_out);
float random_share(uint32_t *state);

vector_t fox_color(const animal_t *animal, vector_t p, vector_t n, int bone);
bool fox_tuft(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft);
bool fox_moves(const animal_t *animal, animal_moves_t *moves);
bool hare_moves(const animal_t *animal, animal_moves_t *moves);
bool wolf_moves(const animal_t *animal, animal_moves_t *moves);
bool deer_moves(const animal_t *animal, animal_moves_t *moves);
bool bear_moves(const animal_t *animal, animal_moves_t *moves);
bool cow_moves(const animal_t *animal, animal_moves_t *moves);

#endif
