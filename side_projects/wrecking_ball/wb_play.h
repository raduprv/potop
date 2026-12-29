// The simple way to play WreckingBall (--play; on phones always): one of
// the made buildings chosen with two arrows, then knocked down. No keys,
// no windows, made for fingers; the mouse's left button is one finger.
//
//   one finger dragged: round the building; tapped: the weapon there;
//   held still: poured there (water); two fingers: closer and further,
//   and along the ground
//
// This keeps the fingers, the camera (always round a point, so it cannot
// get lost) and the buttons' places; the world is wb_main.c's.

#ifndef WB_PLAY_H
#define WB_PLAY_H

#include <stdbool.h>
#include <SDL3/SDL.h>

#include "wb_ui.h"

#define WB_PLAY_FINGERS_MAX 10

typedef enum
{
	WB_PLAY_CHOOSING,                  // a building shown, the arrows to the next ones
	WB_PLAY_SMASHING
} wb_play_screen_t;

// The buttons' ids, besides the weapons' (given to wb_play_layout)
typedef enum
{
	WB_PLAY_BUTTON_PREVIOUS = 200,
	WB_PLAY_BUTTON_NEXT,
	WB_PLAY_BUTTON_START,
	WB_PLAY_BUTTON_AGAIN,              // the building whole again
	WB_PLAY_BUTTON_MENU,               // back to choosing
	WB_PLAY_BUTTON_DETONATE            // the cutting charges set off (only there while some are stuck)
} wb_play_button_t;

typedef enum
{
	WB_PLAY_NOTHING,
	WB_PLAY_TAP,                       // at action_x, action_y
	WB_PLAY_PRESS,                     // the button action_id
	WB_PLAY_BACK                       // the phone's back button, or escape
} wb_play_action_t;

typedef struct
{
	bool down;
	bool on_button;                    // went down on a button: not the world's
	SDL_FingerID id;
	float x;                           // window points
	float y;
	float start_x;
	float start_y;
	uint64_t start_ticks;              // nanoseconds
} wb_play_finger_t;

typedef struct
{
	wb_play_screen_t screen;
	int choice;                        // of the buildings (wb_play_building_name)
	// The camera: round a point, so far from it, turned so
	float home[3];                     // the building's middle
	float pivot[3];
	float radius;                      // half the building's size
	float distance;
	float yaw;                         // radians
	float height_angle;                // radians over the horizon
	// The fingers
	wb_play_finger_t fingers[WB_PLAY_FINGERS_MAX];
	bool dragging;                     // what the fingers on the world do is no tap any more
	bool holding;                      // one finger held still long enough (wb_play_held)
	// What the last event came to
	float action_x;
	float action_y;
	int action_id;
} wb_play_t;

void wb_play_create(wb_play_t *play);
int wb_play_building_count(void);
const char *wb_play_building_name(int index);
// The choice moved on (1) or back (-1), round and round
void wb_play_choose(wb_play_t *play, int step);

// The camera to where a building this big, its middle there, shows whole
void wb_play_frame(wb_play_t *play, const float center[3], float radius);
void wb_play_camera(const wb_play_t *play, float eye[3], float target[3]);
// Turned slowly round what is to be chosen, while no finger is down
void wb_play_update(wb_play_t *play, float seconds);

// The buttons laid out for a picture's size; inset: how much of its left
// and right the screen's notch and corners take (pixels); charges_set:
// there are charges to set off
void wb_play_layout(const wb_play_t *play, wb_ui_t *ui, int width, int height, float inset, const int *weapon_ids, const wb_icon_t *weapon_icons,
	int weapon_count, bool charges_set);
// An event taken (true: it is not for anything else), and what it came to
bool wb_play_event(wb_play_t *play, const wb_ui_t *ui, SDL_Window *window, float pixels_per_point, const SDL_Event *event, wb_play_action_t *action);
// Whether one finger is held still on the world (then it may wander
// without turning the camera, until let go), and where: asked each frame
// by a weapon that works while held
bool wb_play_held(wb_play_t *play, float *x, float *y);

#endif
