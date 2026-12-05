// Wreck: buildings that come apart. A building is pieces held together
// by links, on top of Box3D. (How it came to be as it is, step by step,
// with what was tried and found: side_projects/damage/DESIGN.md. That
// directory is also its test bench: a software renderer, test buildings,
// a viewer; nothing else in the engine uses this yet.)
//
// It depends on Box3D and the C library only: it draws nothing and reads
// no files. What uses it makes the Box3D world, steps it, gives the
// settings key by key, and looks at the pieces, links, groups and hits
// in wreck_model_t to draw them.
//
// The pieces and the links are one graph, made once. A broken link is
// only marked so. A group is an island of that graph, the pieces a walk
// over whole links reaches, and is ONE Box3D body with a shape a piece:
// static while a link holds it to the ground (so an untouched building
// costs nothing), moving once it has come loose. When links break the
// islands are worked out again and the bodies made anew for the groups
// that changed; a small loose group is rubble, left alone from then on.
//
// Every body of a building keeps the building's own frame: a piece's
// place in its body never changes, whichever body that is.
//
// What holds what up is worked out whenever the graph changed (the
// support pass), for a whole building at once: the pieces stay rigid,
// every link is a short stiff spring against the two pieces moving or
// turning apart where it is, gravity pulls on every piece, and where it
// all settles gives what each link bears. Each link is checked against
// what it bears pressed, pulled, sideways and as a cantilever, each
// piece against what crushes it (a crushed piece lets go of everything
// and is gone). An overloaded link does not snap at once: it wears away
// while it is overloaded, and the building stands a moment before it
// goes. A long piece bends: where its links and its weight bend it more
// than its material and section bear it is cut in two, straight across
// (so the graph also gains pieces).
//
// Sudden pushes break links by the work they do on them: what a link
// bears times how far it gives, against the push squared over twice the
// reduced mass of the two pieces it joins. They come three ways:
//   - a hit (what Box3D reports as faster than a speed): the hit piece
//     shares the impulse among its links, each passing some on;
//   - a blast: a wave that pushes every piece by what of it faces the
//     blast and how far it is, solved through all the links at once with
//     the same springs, in slices, links breaking in between; then the
//     gas that is left, if the blast is shut in;
//   - the shock of a fall: when a loose group hits something, each of
//     its pieces is pushed by its mass times the speed it lost, solved
//     through the group's links.
// Loose pieces are slowed by the air and, where there is water, borne up,
// carried and slowed by it.
//
// One thread: the solver's scratch arrays are the file's own (they hold
// nothing from one call to the next; all that lasts is in the model).
//
// What lies on a building (a fallen log, a heap of rubble) counts only
// as the hit it gave, not as weight after.

#ifndef WRECK_H
#define WRECK_H

#include <stdbool.h>
#include <stdint.h>

#include "box3d/box3d.h"


#define WRECK_PIECES_MAX 2048
// A piece burns slice by slice along its length: at most this many
#define WRECK_FIRE_SLICES_MAX 16
#define WRECK_LINKS_MAX 8192
#define WRECK_PROJECTILES_MAX 256
#define WRECK_RESTORED_BODIES_MAX 256
#define WRECK_RECENT_HITS_MAX 32
// A link's other end when it holds a piece to the ground
#define WRECK_GROUND -1
// The group of a piece that is no more (crushed): it has no body and is
// not drawn
#define WRECK_GONE -1

typedef bool wreck_water_function_t(void *user, b3Vec3 point, float *surface_height, b3Vec3 *flow);

typedef enum
{
	WRECK_MATERIAL_WOOD,
	WRECK_MATERIAL_BRICK,
	WRECK_MATERIAL_GLASS,
	WRECK_MATERIAL_COUNT
} wreck_material_t;

typedef enum
{
	WRECK_LINK_NAILS,                 // wood to wood
	WRECK_LINK_MORTAR,                // brick to brick
	WRECK_LINK_FOUNDATION,            // anything to the ground
	WRECK_LINK_GLAZING,               // a pane to what frames it
	WRECK_LINK_NOTCH,                 // wood lying in wood with no nails: held by what presses on it
	// Wood grown together: it bears what the wood bears on the smaller
	// of the two pieces' sections, by the material's own numbers, not by
	// a link's (link_limits in wreck.c). Fiber: on in the same line, as
	// along a trunk or a branch. Knot: where a branch leaves a trunk,
	// weaker by knot_share.
	WRECK_LINK_FIBER,
	WRECK_LINK_KNOT,
	WRECK_LINK_TYPE_COUNT
} wreck_link_type_t;

typedef enum
{
	WRECK_PIECE_BOX,
	WRECK_PIECE_LOG                   // a prism of 12 sides along its own x
} wreck_piece_shape_t;

typedef struct
{
	// What it bears standing still, in newtons (a kilogram weighs about
	// ten) and, as a cantilever, newton meters (a weight times how far to
	// the side it is held)
	// (Pressed together: not a number of the link's. It is what the
	// weaker of the two materials bears, its crush, on the area the
	// pieces touch over; link_limits fills it in)
	float compression;
	float pull;                        // pulled apart
	float slide;                       // held from the side
	float cantilever;
	// How far it gives before it lets go, meters: with what it bears,
	// the work a sudden push must do on it to break it (link_harm)
	float give;
	// What being pressed adds, for each newton it is pressed with (from
	// the last support pass): newtons it bears from the side (and that,
	// at joint_arm, turning)
	// (Pressed, it also bears more turning: the newtons it is pressed
	// with times how far it is from the joint's middle to the edge of
	// where the pieces touch, the way it would tip. A block on a wide
	// face does not turn over until its load is past the edge.)
	float grip;
	// For a bond over a whole face (mortar): the area the pieces touch
	// over, square meters, that the numbers above are for. Over another
	// area the link bears pulled and from the side by as much more or
	// less, as a cantilever by that to the power 1.5 (the area and how
	// far across it is), and is as much stiffer or softer a spring than
	// the others, so that of what a piece rests on the wide faces bear
	// it and a corner that barely touches bears next to nothing.
	// 0: the numbers are the link's whatever the pieces touch over
	// (nails), and it is a spring of stiffness 1.
	float area;
} wreck_link_settings_t;

// The settings (wreck_settings_set gives them key by key)
typedef struct
{
	float densities[WRECK_MATERIAL_COUNT];                  // kilograms a cubic meter
	float crush[WRECK_MATERIAL_COUNT];                      // newtons a square meter it bears pressed, on the area two pieces touch over before it is crushed
	// A piece against hits, as a link is: what it shrugs off and what it
	// takes over that, in all, before it is no more (newton seconds)
	float piece_threshold[WRECK_MATERIAL_COUNT];
	float piece_hit_points[WRECK_MATERIAL_COUNT];
	// The volume of a piece (cubic meters) those two are for. A larger
	// piece shrugs off and takes as much more as it is larger: a thick
	// trunk is not done for by what does for a twig. A smaller one takes
	// the same as one of this volume, not less (or boards would be gone
	// at a touch instead of flying off).
	float piece_hit_volume[WRECK_MATERIAL_COUNT];
	// A long piece against bending: times its thickness squared times
	// its width (meters) this is the bending moment it bears standing
	// still (bend, giving newton meters) and from a hit (snap, giving
	// newton second meters)
	float bend[WRECK_MATERIAL_COUNT];
	float snap[WRECK_MATERIAL_COUNT];
	// How far the material stretches before it breaks, as a share of its
	// length (wood about 0.01): with bend, the energy a long piece
	// stores bent to breaking, which a piece loose by itself is held
	// against when it is hit (bend_loose_piece in wreck.c)
	float stretch[WRECK_MATERIAL_COUNT];
	// Fire (spread_fire in wreck.c). How fast the material burns away:
	// meters of its thickness a second (0: it does not burn)
	float burn_speed[WRECK_MATERIAL_COUNT];
	float fire_slice_length;           // a long piece burns in slices about this long, meters
	float fire_speed;                  // the fire's own time against the world's: 0.5, all of it at half speed
	float fire_blowout;                // a blast that reaches a slice with this much (newton seconds a square meter) blows it out
	// How far a burning slice heats others: to the sides, upwards and
	// downwards, meters (flames go up)
	float fire_reach_side;
	float fire_reach_up;
	float fire_reach_down;
	float fire_catch_seconds;          // how long a slice right at a burning one takes to catch fire
	float fire_cool_seconds;           // how long a slice that almost caught takes to cool off again
	wreck_link_settings_t links[WRECK_LINK_TYPE_COUNT];
	// Nails between thick pieces hold more ([nails] reference_thickness,
	// most): what a nailed link bears pulled, from the side and as a
	// cantilever is its numbers times the thinner piece's thickness over
	// nails_reference_thickness, no less than once and no more than
	// nails_most times (a piece's thickness: the least of its three sizes,
	// a log's its diameter; the thinner piece: the one with the lesser).
	// A frame's joints are then not a board's nails. Its give grows by the
	// square root of that. nails_most 1: all nailed links alike
	float nails_reference_thickness;
	float nails_most;
	// Of what the wood itself would bear there, what a fiber link and a
	// knot bear (1: all of it). In the ini: [fiber] share, [knot] share.
	float fiber_share;
	float knot_share;
	float hop_falloff;                 // what a link passes on to the piece at its other end, of what it got
	float hit_speed;                   // meters a second: slower contacts are not hits
	int rubble_pieces;                 // a loose group of fewer pieces than this is rubble
	float breakthrough_speed_kept;     // of its speed before the hit, what a thing keeps when its hit broke links
	// A blast's wave: what a kilogram of explosive gives a square meter
	// that faces it at 1 m (newton seconds; by the kilograms to the
	// power 2/3), the power of the distance it falls off by, and how
	// dense the explosive is (kilograms a cubic meter: how big the bomb
	// is, nearer than which the wave grows no more)
	float blast_impulse_per_kilogram;
	float blast_falloff_power;
	float blast_least_push;            // newton seconds a square meter: where a blast would give less than this it gives nothing (it fades from twice this); 0: no end to it
	float blast_charge_density;
	float link_elastic;                // of what a link can take of a sudden push, the part that springs back and costs it nothing
	float blast_inertia;               // for each kilogram of a piece, how many links' worth of a blast's push its own mass takes up
	float air_density;                 // kilograms a cubic meter
	float water_density;               // the same: it bears up what is in it, and drags on it as many times harder than the air as it is denser
	float air_drag;                    // newtons the air pushes back with for each square meter that faces the way a piece goes, at 1 m/s (and by the speed squared)
	int blast_slices;                  // a blast's push comes on what stands in this many parts, links breaking between them
	// Who bears what is worked out in no more than this many rounds of
	// the solver in one step; what is left is taken up at the next step
	// Two pieces that touch over a long way (a log lying on the one under
	// it, a sill on the floor, a board nailed along a beam) are joined all
	// along it, not at one point: the one link they were given is spread,
	// as the model is finished, into one every link_span meters of the
	// joint (as many as its length over this, rounded), each with its
	// share of the joint's area. A wall then stands on all of the course
	// under it, and a long piece on the ground is not a beam on one
	// support. What a link bears by its area sums to the same; nails and
	// notches, which bear by the link, bear more the longer the joint. 0:
	// each joint one link, as it was given
	float link_span;
	int support_rounds_a_step;
	// How near to balanced the loads are worked out: what is left
	// unbalanced, against all the load. Smaller is truer and takes more
	// rounds, mostly for pieces that hang almost free and are about to
	// fall anyway
	float support_tolerance;
	// A support pass does not begin sooner than this many seconds after
	// the one before it began: what broke meanwhile is taken together
	float support_seconds;
	// The support passes are solved on a thread of their own, and the
	// thread the model is stepped on pays for none of their rounds. What
	// breaks when is then not the same from one run to the next
	bool support_threaded;
	// How soft the ground this lands on is, 0 to 1: the share of a
	// landing's energy that goes into the ground giving under it, and
	// not into what lands. 0 is rock. Only for hits on what stands still
	// and is no building's piece; balls and other pieces hit as hard as
	// ever
	float landing_softness;
	// The same for a hit against a loose piece of this same model: what
	// falls on its own fallen wood, which gives and is crushed (a tree
	// on its branches)
	float self_softness;
	// A blast's push is over too soon for grown wood to take it along all
	// its length: only this much of the wood on each side of a fiber or
	// knot link (meters) takes part
	float blast_wood_reach;
	// The gas left by a blast that is shut in: how hard it presses, as a
	// part of the blast's strength, when it has no way out at all; the
	// power of the shut-in part of the rays that it falls off by as ways
	// out open; and how much more a piece wholly beside a way out gets
	float blast_gas;
	float blast_gas_venting;
	float blast_gas_rush;
	float blast_shielding;             // of its push, what a piece loses when another is between its middle and the blast (0: nothing shields)
	float long_ratio;                  // a piece this many times longer than it is thick or wide is long: it can bend
	float cut_min_length;              // meters: no piece is cut into one shorter than this
	float cut_clearance;               // meters: a cut is at least this far past the edge of a piece linked to the one cut
	float collapse_seconds;            // how long a link loaded to just its limit lasts (twice the load: half as long)
	// How stiff a link is against the pieces turning apart, as a length
	// (meters): it resists turning as two springs this far apart would.
	// Longer: links are more like clamps and carry more as cantilevers.
	float joint_arm;
	float shape_gap;                   // meters a collision shape is smaller than its piece, all round
	float ball_radius;                 // the ball the viewer throws: meters
	float ball_density;                // kilograms a cubic meter
	// The blasts the viewer sets off: kilograms of explosive
	float blast_kilograms;
	float blast_big_kilograms;
} wreck_settings_t;

typedef struct
{
	wreck_piece_shape_t shape;
	wreck_material_t material;
	b3Vec3 half_extents;               // a box's
	float radius;                      // a log's: of one that tapers, half way along it
	// A log's at its two ends (the end at -x of its own, and at +x): the
	// same, or one that tapers evenly from one to the other
	float radius_start;
	float radius_end;
	float half_length;                 // a log's
	b3Transform local;                 // its place in the building's frame (from the model's origin), which is its place in any body
	int group;
	uint32_t color;
	float mass;                        // kilograms
	bool crushed;                      // crushed by what lay on it or broken by hits: its links broke and it is gone
	bool shape_stale;                  // it was cut: the shape it has in its body is of what it was before
	int cut_stamp;                     // the model's count of cuts when it was last cut (0: never)
	float pressed;                     // how hard it is pressed, newtons a square meter: all that presses on it over all the area it is pressed on, from the last support pass (against its material's crush)
	float hit_points_left;             // what is left of it against hits: 1 whole, 0 no more
	int long_axis;                     // which of its own axes (0 x, 1 y, 2 z) it is long along; -1: it is not long
	// The whole piece it is, or was cut from (a part cut short may be long
	// no more, long_axis -1: these stay): the axis that one was long along
	// (-1: it was not), and half its length along it
	int whole_axis;
	float whole_half_length;
	float bent;                        // how many times what it bears it is bent, from the last support pass
	float gas_push_left;               // of the same blast's gas, what is still to push the piece, as a part of the blast's strength
	float blast_push_left;             // of the blast being worked out, the part of its push that came on after the piece came loose
	float wet;                         // how much of it was under water (0 none, 1 all) when its body was last awake
	// Fire, slice by slice along its length (one slice if it is not
	// long). heat: 0 cold, 1 it has caught; burnt: 0 whole, 1 burnt away.
	// A slice burns while its heat is 1 and it is not burnt away.
	int fire_slice_count;
	float heat[WRECK_FIRE_SLICES_MAX];
	float burnt[WRECK_FIRE_SLICES_MAX];
} wreck_piece_t;

typedef struct
{
	int piece_a;
	int piece_b;                       // WRECK_GROUND: holds piece_a to the ground
	wreck_link_type_t type;
	b3Vec3 local_point;                // where it is, in the building's frame (from the model's origin)
	b3Vec3 local_normal;               // across the joint, from piece_b towards piece_a (up for the ground)
	// Where the two pieces touch, as a rectangle across the joint,
	// worked out when the link is added from how far the pieces overlap:
	// its half widths (meters) along contact_direction and along the
	// direction square to it and to the normal (normal x direction), and
	// its area (square meters)
	b3Vec3 contact_direction;
	float contact_half_widths[2];
	float contact_area;
	// One of the links a long joint was spread into (link_span): along
	// which of the two directions above (0, 1; -1: it is no such link),
	// and half of how much of the joint is this link's, about its point
	int slice_axis;
	float slice_half_width;
	float hit_points_left;             // what is left of it: 1 whole, 0 broken (sudden pushes and overloads use it up)
	bool broken;
	int broken_frame;
	// From the last support pass: how many times its limit it bears (over
	// 1: giving way), and how hard it is pressed, in newtons
	float overload;
	float static_compression;
	// The rest of what it bears, for looking at: pulled apart and
	// sideways (newtons), turning (newton meters)
	float static_pull;
	float static_sideways;
	float static_moment;
	// Which of its two pieces it holds up (pushes or pulls upwards), from
	// the last support pass; -1 when neither stood then
	int held_piece;
	// A link of grown wood (fiber, knot): the wood it holds together on
	// the side of piece_a and of piece_b, everything joined there by
	// whole links of grown wood. Its mass (kilograms), and its length as
	// it counts for stretching by what this link bears (meters: each
	// piece's length, less where the piece is thicker than the joint)
	float grown_masses[2];
	float grown_lengths[2];
} wreck_link_t;

typedef struct
{
	bool used;
	b3BodyId body;
	bool anchored;                     // a whole link holds it to the ground: its body is static
	bool rubble;
	bool rebuilt;                      // made in the step being worked on
	bool reshaped;                     // a piece of it was cut: its body must be made anew even if it is still one island
	int piece_count;
	b3Vec3 linear_velocity_before_step;
	b3Vec3 angular_velocity_before_step;
} wreck_group_t;

// A thing thrown at the building (not a piece of it)
typedef struct
{
	b3BodyId body;
	float radius;
	b3Vec3 linear_velocity_before_step;
	b3Vec3 angular_velocity_before_step;
} wreck_projectile_t;

typedef struct
{
	int frame_index;
	b3Vec3 point;
	float impulse;                     // newton seconds
	bool broke_links;
} wreck_hit_t;

typedef struct
{
	b3WorldId world;
	wreck_settings_t settings;
	bool finished;

	wreck_piece_t pieces[WRECK_PIECES_MAX];
	int piece_count;
	wreck_link_t links[WRECK_LINKS_MAX];
	int link_count;
	wreck_group_t groups[WRECK_PIECES_MAX];
	wreck_projectile_t projectiles[WRECK_PROJECTILES_MAX];
	int projectile_count;

	// Every piece's links: piece_links[piece_link_start[p]] up to
	// piece_links[piece_link_start[p + 1]] (made by wreck_model_finish)
	int piece_link_start[WRECK_PIECES_MAX + 1];
	int piece_links[WRECK_LINKS_MAX * 2];

	bool group_dirty[WRECK_PIECES_MAX];
	bool any_group_dirty;

	// The support pass is due (the graph changed); the links it found
	// overloaded; and where it found every piece to settle (how far it
	// moved, how far it turned: six numbers a piece), which the next
	// pass starts from
	bool support_dirty;
	int overloaded_links[WRECK_LINKS_MAX];
	int overloaded_count;
	double support_solution[WRECK_PIECES_MAX * 6];
	int support_iterations;            // the last pass took this many

	// The cuts waiting to be made at the end of the step's work (a piece
	// is not cut while the graph is being walked), and all that were made
	int pending_cut_pieces[WRECK_PIECES_MAX];
	float pending_cut_positions[WRECK_PIECES_MAX];
	int pending_cut_count;
	int cut_count;
	// Counts up each time a piece is cut, crushed or gone: one who keeps
	// something for each piece (an object drawn for it) need not look at
	// them all again while this is the same and nothing moves
	int piece_changes;

	// Between the hits of a step (wreck_model_take_hit) and the work after
	// it (wreck_model_after_step): the bodies whose hit broke links, which
	// are to go on at the speed they had; and the loose groups that hit
	// something, with the pieces of theirs that did the hitting
	b3BodyId restored_bodies[WRECK_RESTORED_BODIES_MAX];
	int restored_count;
	bool shock_groups[WRECK_PIECES_MAX];
	bool shock_pieces[WRECK_PIECES_MAX];
	bool any_shock;
	// Long pieces loose by themselves that were hit in this step: for
	// each, the energy the hits had to give (joules; 0 not hit)
	float bend_energies[WRECK_PIECES_MAX];
	// The share of the step's hits' energy that was left for a piece
	// loose by itself after the share of the soft things it hit: each hit's share times its push, summed, and the
	// pushes summed, so that the mean goes by how hard each hit was
	float bend_kept_sums[WRECK_PIECES_MAX];
	float bend_push_sums[WRECK_PIECES_MAX];
	bool any_bend;
	// Fire: is anything hot, how many slices burn, and the time waiting
	// for the next round of it
	bool any_fire;
	// Its loose groups' bodies made static where they lie
	// (wreck_model_freeze), all or the first freeze_next of them
	bool frozen;
	int freeze_next;
	// Where the building's frame is in the world (wreck_model_set_origin)
	b3Vec3 origin;
	bool any_grown;                    // has it links of grown wood (fiber, knot)
	int support_rounds_unsettled;      // rounds spent so far on a support pass that has not settled yet
	float support_wait_seconds;        // since the last support pass began
	struct wreck_support_job *support_job; // the support pass being solved on the solver's thread, if one is
	// While a blast is worked out: how much of the wood on each side of
	// a grown link takes part (meters); 0 otherwise: all of it
	float grown_reach;
	int burning_count;
	float fire_seconds;

	// The water, if there is any (wreck_model_set_water)
	wreck_water_function_t *water_function;
	void *water_user;
	// What the water did to each standing piece when who bears what was
	// last worked out: force (newtons) and turning (newton meters), in
	// the building's frame
	float water_loads[WRECK_PIECES_MAX][6];

	wreck_hit_t recent_hits[WRECK_RECENT_HITS_MAX];
	int hit_count;                     // all there were; the last WRECK_RECENT_HITS_MAX are kept
	float largest_hit_impulse;
	int broken_link_count;
} wreck_model_t;

void wreck_settings_default(wreck_settings_t *settings);
// One key of the settings' ini (damage.ini in side_projects/damage is
// one, with every number explained): user is the wreck_settings_t.
// False for a section, a key or a value it does not know. The shape is
// that of an ini parser's callback (the engine's ini_parser.h, say), so
// it can be handed to one as it is; the model reads no files itself.
bool wreck_settings_set(void *user, const char *section, const char *key, const char *value);

// Many models can be in one world, the engine's own bodies beside them;
// they are worked on one after another, on one thread.
//
// Whose a body or a shape is. The model puts itself in the user data of
// its bodies and a piece's number plus one in that of its shapes, and
// writes on no body that is not its own. A shape with user data is taken
// to be a piece's, so NOTHING ELSE IN THE WORLD MAY PUT USER DATA ON ITS
// SHAPES (on its bodies it may). The model a shape or a body belongs to,
// NULL if it is none of a model's:
wreck_model_t *wreck_shape_model(b3ShapeId shape);
wreck_model_t *wreck_body_model(b3BodyId body);
// The piece of THIS model a shape is (a ray cast's hit, say), -1 for any
// other shape
int wreck_model_shape_piece(const wreck_model_t *model, b3ShapeId shape);

// An empty model in a world. The world's hit event threshold should be
// the settings' hit_speed. The model must stay where it is in memory
// from here to wreck_model_destroy: its bodies point at it.
void wreck_model_create(wreck_model_t *model, b3WorldId world, const wreck_settings_t *settings);
// Takes all of the model's bodies out of the world (not the projectiles:
// they are not its own) and leaves it empty
void wreck_model_destroy(wreck_model_t *model);

// Water. The model has none of its own: it asks whoever uses it, through
// this function, what the water is like at a point of the world: how
// high its surface is there and how it flows (meters a second), false
// where there is none. With it set, what is loose floats or sinks by
// its material's density and is carried and slowed by the water
// (push_by_fluids in wreck.c); what stands is lifted by it and pushed
// by its flow, as loads that its links have to bear with the weights
// (water_on_standing): a building in deep or fast water comes apart or
// off the ground. The pieces do not stand in the water's way.
// The standing pieces are looked at in wreck_model_after_step:
// wreck_model_is_busy does not know that water is coming, so a building
// the water may reach has to be stepped even when it is not busy.
// NULL: no water. (wreck_model_create sets none.)
void wreck_model_set_water(wreck_model_t *model, wreck_water_function_t *water_function, void *user);
// Fire. Sets alight what can burn within radius of position (meters, in
// the world): how many slices caught. From there it spreads by itself in
// wreck_model_after_step: upwards mostly, to whatever is near, linked or
// not; what burns grows weak where it burns and gives way; water puts it
// out. A slice's state is in its piece (heat, burnt);
// wreck_model_fire_slice_place says where a slice is in the world.
int wreck_model_ignite(wreck_model_t *model, b3Vec3 position, float radius);
b3Vec3 wreck_model_fire_slice_place(const wreck_model_t *model, int piece_index, int slice);

// The same air and water on a ball (any round body that is not a
// piece: the model does not do it by itself, since a ball may be known
// to many models and must be pushed once). To be called once a step for
// each ball, after the world's step; water_function may be NULL (air
// alone).
void wreck_push_ball_by_fluids(const wreck_settings_t *settings, wreck_water_function_t *water_function, void *water_user, b3BodyId body, float radius, float step_seconds);

// Building: pieces where they stand, then links between them, then
// wreck_model_finish, which finds the islands and makes their bodies.
// The adders return the piece's or link's number, -1 when full.
//
// A link's direction across its joint is worked out from where it is:
// up when it is under piece_a's middle and over piece_b's (piece_a lies
// on piece_b), down the other way round, else level and away from the
// link towards piece_a's middle. So for a joint at the side, piece_a is
// the piece that meets it squarely (the log that stops against the
// other's side, not the one running past).
// Where the building's frame is in the world: a place at or near the
// building. Its bodies are made there and its pieces and links kept from
// there (piece->local, link->local_point), so that far from the world's
// origin a body is not turned about a point kilometers away, which
// single precision cannot do: rubble out there never came to rest.
// Before the building is built; best before anything is added. All that
// is given to the model and asked of it stays in the world's
// coordinates, as without it. Never called, the origin is the world's.
void wreck_model_set_origin(wreck_model_t *model, b3Vec3 origin);
int wreck_model_add_box(wreck_model_t *model, b3Vec3 position, b3Quat rotation, b3Vec3 half_extents, wreck_material_t material, uint32_t color);
int wreck_model_add_log(wreck_model_t *model, b3Vec3 position, b3Quat rotation, float radius, float half_length, wreck_material_t material, uint32_t color);
// A log that tapers evenly (the trunk of a cone): radius_start at the end
// at -x of its own, radius_end at +x. It collides, weighs, is cut, bends
// and is joined by grown wood by its radius where that happens; water,
// air and fire take it by its radius half way along.
int wreck_model_add_tapered_log(wreck_model_t *model, b3Vec3 position, b3Quat rotation, float radius_start, float radius_end, float half_length, wreck_material_t material, uint32_t color);
int wreck_model_add_link(wreck_model_t *model, int piece_a, int piece_b, b3Vec3 point, wreck_link_type_t type);
void wreck_model_finish(wreck_model_t *model);

// A body of the world's thrown at the building (a ball): the model minds
// its speed, so that it goes on through what it breaks instead of
// bouncing off it, and a blast pushes it. Nothing is written on the
// body; it is known by its id. Take it out before the body is destroyed.
void wreck_model_add_projectile(wreck_model_t *model, b3BodyId body, float radius);
void wreck_model_remove_projectile(wreck_model_t *model, b3BodyId body);
// A piece taken out of the model for good (it fell off the world, say):
// gone as a crushed one is (its group WRECK_GONE), its links broken. If
// it was by itself its body is destroyed at once; if it was held with
// others, at the next wreck_model_after_step, when what it was part of
// is made into bodies anew without it (the model is busy until then).
// To be called between steps, not from inside one.
void wreck_model_drop_piece(wreck_model_t *model, int piece_index);

// Round a step of the world, for each model:
//   wreck_model_before_step     before it, always (it only notes speeds)
//   (the world is stepped)
//   wreck_model_take_hit        for every hit event of the step in which
//                               one of the two shapes is a piece of this
//                               model (wreck_shape_model says whose a
//                               shape is; a hit between pieces of two
//                               models goes to both)
//   wreck_model_after_step      the links the hits broke, the shock of
//                               falls, the groups made anew, the support
//                               pass if the graph changed, overloaded
//                               links giving way a little more, the air.
//                               Can be left out while wreck_model_is_busy
//                               says there is nothing to do.
// The model reads no events from the world itself.
void wreck_model_before_step(wreck_model_t *model);
void wreck_model_take_hit(wreck_model_t *model, const b3ContactHitEvent *event, int frame_index);
void wreck_model_after_step(wreck_model_t *model, int frame_index, float step_seconds);
// True when wreck_model_after_step has work: hits were taken, links are
// overloaded, cuts or the support pass are waiting, groups are to be made
// anew, or something loose is awake
bool wreck_model_is_busy(const wreck_model_t *model);

// A model at rest frozen: its loose groups' bodies made static where they
// lie, so that nothing that touches them wakes them (a walker, a pebble)
// and they cost the physics nothing. At most most_bodies a call (making a
// body static is not free: a heap of hundreds is frozen over a few
// steps); true once all are. The model is not to be stepped with work to
// do while frozen: thaw it first.
bool wreck_model_freeze(wreck_model_t *model, int most_bodies);
// And thawed: those bodies dynamic again, and awake
void wreck_model_thaw(wreck_model_t *model);
// Its bodies given away before it is destroyed: each made static where
// it is (the standing ones are already) and told apart from a model's no
// more (no user data: to other models it is as the ground), then left
// out of wreck_model_destroy. Into bodies, at most most of them (the rest
// stay the model's and go with it); how many. They are the caller's to
// destroy. The model is good only for destroying after
int wreck_model_release_bodies(wreck_model_t *model, b3BodyId *bodies, int most);
// How much of what is left of it still stands: the mass of its pieces
// held to the ground through whole links (in anchored groups), in
// kilograms. Against its mass as it was put up, how whole it is
float wreck_model_standing_mass(const wreck_model_t *model);

// A blast: its wave on every piece, through the links, then the gas if
// it is shut in, then a push on what is loose (the comment at the top).
// The strength is what the wave gives at 1 m, newton seconds on a square
// meter facing it; wreck_blast_strength makes it from kilograms of
// explosive by the settings. Rays are cast in the world for what is in
// the way: other bodies that can move are looked through, what cannot
// move (the ground, a tree) hides what is behind it and neither shuts
// the gas in nor lets it out, a piece of another model is a wall.
// For a blast near several models, call it for each.
float wreck_blast_strength(const wreck_settings_t *settings, float kilograms);
void wreck_model_blast(wreck_model_t *model, b3Vec3 position, float strength, int frame_index);
void wreck_model_blast_kilograms(wreck_model_t *model, b3Vec3 position, float kilograms, int frame_index);
// How far from a blast of so many kilograms it still pushes in full, in
// meters: where it begins to fade towards its end (twice blast_least_push;
// with no such end set, as far as one likes)
float wreck_model_blast_full_meters(const wreck_model_t *model, float kilograms);

// Where a piece is now, in the world (its body's place and its own place
// in that body)
b3Transform wreck_model_piece_transform(const wreck_model_t *model, int piece_index);

// A line about the model's state
void wreck_model_describe(const wreck_model_t *model, char *text, int text_size);
uint32_t wreck_model_checksum(const wreck_model_t *model);

#endif
