// Playing with fingers: see wb_play.h

#include "wb_play.h"

#include "wb_world.h"

// The buildings to choose from (wb_module.c's), the smaller ones first
static const char *const BUILDINGS[] = { "cottage", "woodshed", "watchtower", "logcabin", "lookout", "barn", "stilthouse", "postmill", "palisade",
	"bridge", "desert_house", "greenhouse", "mill", "farmhouse", "townhouse", "terrace_house", "long_cabin", "inn", "plastered_inn", "church",
	"longhouse", "plastered_longhouse", "keep", "skyscraper" };

static const uint64_t HOLD_NANOSECONDS = 250000000ull;
// A finger that went less than this much of the window's height is a tap
static const float TAP_SLOP = 0.025f;
static const float TURN_RADIANS_A_HEIGHT = 3.2f;       // dragged over the window's whole height
static const float LOWEST_ANGLE = 0.03f;
static const float HIGHEST_ANGLE = 1.45f;
static const float FARTHEST_METERS = 90.0f;
static const float WANDER_METERS = 20.0f;              // how far from the building the camera's point may be moved
static const float HALF_VIEW_TANGENT = 0.57735f;       // of the camera's 60 degrees
static const SDL_FingerID MOUSE_FINGER = ~(SDL_FingerID)0;

void wb_play_create(wb_play_t *play)
{
	SDL_zerop(play);
	play->screen = WB_PLAY_CHOOSING;
	play->radius = 5.0f;
	play->distance = 13.0f;
	play->yaw = -0.65f;
	play->height_angle = 0.35f;
}

int wb_play_building_count(void)
{
	return (int)SDL_arraysize(BUILDINGS);
}

const char *wb_play_building_name(int index)
{
	return BUILDINGS[SDL_clamp(index, 0, wb_play_building_count() - 1)];
}

void wb_play_choose(wb_play_t *play, int step)
{
	int count = wb_play_building_count();

	play->choice = ((play->choice + step) % count + count) % count;
}

// ---------------------------------------------------------------------------
// The camera

static void keep_in_bounds(wb_play_t *play)
{
	play->height_angle = SDL_clamp(play->height_angle, LOWEST_ANGLE, HIGHEST_ANGLE);
	play->distance = SDL_clamp(play->distance, SDL_min(play->radius, 4.0f), FARTHEST_METERS);
	for (int k = 0; k < 3; k += 2)
	{
		play->pivot[k] = SDL_clamp(play->pivot[k], play->home[k] - WANDER_METERS, play->home[k] + WANDER_METERS);
	}
}

void wb_play_frame(wb_play_t *play, const float center[3], float radius)
{
	SDL_memcpy(play->home, center, sizeof(play->home));
	SDL_memcpy(play->pivot, center, sizeof(play->pivot));
	play->radius = SDL_max(radius, 2.0f);
	play->distance = play->radius * 2.2f;
	play->height_angle = 0.35f;
	keep_in_bounds(play);
}

void wb_play_camera(const wb_play_t *play, float eye[3], float target[3])
{
	float level = SDL_cosf(play->height_angle) * play->distance;

	SDL_memcpy(target, play->pivot, sizeof(play->pivot));
	eye[0] = play->pivot[0] + SDL_sinf(play->yaw) * level;
	eye[1] = play->pivot[1] + SDL_sinf(play->height_angle) * play->distance;
	eye[2] = play->pivot[2] + SDL_cosf(play->yaw) * level;
}

static bool any_finger_down(const wb_play_t *play)
{
	for (int i = 0; i < WB_PLAY_FINGERS_MAX; i++)
	{
		if (play->fingers[i].down)
		{
			return true;
		}
	}
	return false;
}

void wb_play_update(wb_play_t *play, float seconds)
{
	if (play->screen == WB_PLAY_CHOOSING && !any_finger_down(play))
	{
		play->yaw += 0.3f * seconds;
	}
}

// ---------------------------------------------------------------------------
// The buttons

static void put_button(wb_ui_button_t *buttons, int *count, float x, float y, float size, wb_icon_t icon, int id)
{
	if (*count < WB_UI_BUTTONS_MAX)
	{
		buttons[*count] = (wb_ui_button_t){ x, y, size, icon, id };
		(*count)++;
	}
}

void wb_play_layout(const wb_play_t *play, wb_ui_t *ui, int width, int height, float inset, const int *weapon_ids, const wb_icon_t *weapon_icons,
	int weapon_count, bool charges_set)
{
	wb_ui_button_t buttons[WB_UI_BUTTONS_MAX];
	int count = 0;
	float size = 0.16f * (float)height;
	float gap = 0.03f * (float)height;
	float margin = 0.03f * (float)height + inset;
	float right = (float)width - margin - size;

	if (play->screen == WB_PLAY_CHOOSING)
	{
		float start_size = size * 1.3f;

		put_button(buttons, &count, margin, 0.5f * ((float)height - size), size, WB_ICON_PREVIOUS, WB_PLAY_BUTTON_PREVIOUS);
		put_button(buttons, &count, right, 0.5f * ((float)height - size), size, WB_ICON_NEXT, WB_PLAY_BUTTON_NEXT);
		put_button(buttons, &count, 0.5f * ((float)width - start_size), (float)height - start_size - gap, start_size, WB_ICON_BALL,
			WB_PLAY_BUTTON_START);
	}
	else
	{
		float tall = (float)weapon_count * (size + gap) - gap;

		for (int i = 0; i < weapon_count; i++)
		{
			put_button(buttons, &count, margin, 0.5f * ((float)height - tall) + (float)i * (size + gap), size, weapon_icons[i], weapon_ids[i]);
		}
		put_button(buttons, &count, right, gap, size, WB_ICON_AGAIN, WB_PLAY_BUTTON_AGAIN);
		put_button(buttons, &count, right, gap + size + gap, size, WB_ICON_MODULES, WB_PLAY_BUTTON_MENU);
		if (charges_set)
		{
			float detonate_size = size * 1.3f;

			put_button(buttons, &count, (float)width - margin - detonate_size, (float)height - gap - detonate_size, detonate_size, WB_ICON_DETONATE,
				WB_PLAY_BUTTON_DETONATE);
		}
	}
	wb_ui_place(ui, buttons, count);
}

// ---------------------------------------------------------------------------
// The fingers

// The fingers on the world (not on a button): the first two of them, and
// how many there are
static int fingers_on_world(wb_play_t *play, wb_play_finger_t *found[2])
{
	int count = 0;

	for (int i = 0; i < WB_PLAY_FINGERS_MAX; i++)
	{
		if (play->fingers[i].down && !play->fingers[i].on_button)
		{
			if (count < 2)
			{
				found[count] = &play->fingers[i];
			}
			count++;
		}
	}
	return count;
}

static wb_play_finger_t *finger_by_id(wb_play_t *play, SDL_FingerID id)
{
	for (int i = 0; i < WB_PLAY_FINGERS_MAX; i++)
	{
		if (play->fingers[i].down && play->fingers[i].id == id)
		{
			return &play->fingers[i];
		}
	}
	return NULL;
}

static wb_play_action_t finger_went_down(wb_play_t *play, const wb_ui_t *ui, float pixels_per_point, SDL_FingerID id, float x, float y)
{
	int button = wb_ui_button_at(ui, x * pixels_per_point, y * pixels_per_point);
	wb_play_finger_t *others[2];

	for (int i = 0; i < WB_PLAY_FINGERS_MAX; i++)
	{
		wb_play_finger_t *finger = &play->fingers[i];

		if (!finger->down)
		{
			if (button < 0 && fingers_on_world(play, others) > 0)
			{
				// (a second one: two fingers' work from here on, no tap)
				play->dragging = true;
				play->holding = false;
			}
			*finger = (wb_play_finger_t){ true, button >= 0, id, x, y, x, y, SDL_GetTicksNS() };
			break;
		}
	}
	if (button >= 0)
	{
		play->action_id = button;
		return WB_PLAY_PRESS;
	}
	return WB_PLAY_NOTHING;
}

static void finger_moved(wb_play_t *play, SDL_FingerID id, float x, float y, float window_height)
{
	wb_play_finger_t *finger = finger_by_id(play, id);
	wb_play_finger_t *found[2] = { NULL, NULL };
	int count;
	float moved_x;
	float moved_y;

	if (finger == NULL)
	{
		return;
	}
	moved_x = x - finger->x;
	moved_y = y - finger->y;
	count = finger->on_button ? 0 : fingers_on_world(play, found);
	if (count == 1 && !play->holding)
	{
		if (!play->dragging && SDL_fabsf(x - finger->start_x) + SDL_fabsf(y - finger->start_y) < TAP_SLOP * window_height)
		{
			// (hardly moved: maybe a tap yet; the camera takes it all
			// at once when it turns out to be a drag)
			return;
		}
		play->dragging = true;
		play->yaw -= moved_x / window_height * TURN_RADIANS_A_HEIGHT;
		play->height_angle += moved_y / window_height * TURN_RADIANS_A_HEIGHT;
	}
	else if (count == 2 && (finger == found[0] || finger == found[1]))
	{
		const wb_play_finger_t *other = finger == found[0] ? found[1] : found[0];
		float apart_before = SDL_sqrtf((finger->x - other->x) * (finger->x - other->x) + (finger->y - other->y) * (finger->y - other->y));
		float apart = SDL_sqrtf((x - other->x) * (x - other->x) + (y - other->y) * (y - other->y));
		// (their middle goes half as far as the one that moved; what is
		// under it, at the camera's point, goes with it)
		float meters_a_point = 2.0f * play->distance * HALF_VIEW_TANGENT / window_height;
		float sideways = -0.5f * moved_x * meters_a_point;
		float ahead = 0.5f * moved_y * meters_a_point;

		if (apart > 1.0f && apart_before > 1.0f)
		{
			play->distance *= apart_before / apart;
		}
		play->pivot[0] += SDL_cosf(play->yaw) * sideways - SDL_sinf(play->yaw) * ahead;
		play->pivot[2] += -SDL_sinf(play->yaw) * sideways - SDL_cosf(play->yaw) * ahead;
	}
	finger->x = x;
	finger->y = y;
	keep_in_bounds(play);
}

static wb_play_action_t finger_went_up(wb_play_t *play, SDL_FingerID id, float x, float y, bool canceled)
{
	wb_play_finger_t *finger = finger_by_id(play, id);
	wb_play_finger_t *found[2];
	wb_play_action_t action = WB_PLAY_NOTHING;

	if (finger == NULL)
	{
		return WB_PLAY_NOTHING;
	}
	finger->down = false;
	if (!finger->on_button && !play->dragging && !play->holding && !canceled)
	{
		play->action_x = x;
		play->action_y = y;
		action = WB_PLAY_TAP;
	}
	if (fingers_on_world(play, found) == 0)
	{
		play->dragging = false;
		play->holding = false;
	}
	return action;
}

bool wb_play_event(wb_play_t *play, const wb_ui_t *ui, SDL_Window *window, float pixels_per_point, const SDL_Event *event, wb_play_action_t *action)
{
	int width;
	int height;

	SDL_GetWindowSize(window, &width, &height);
	height = SDL_max(height, 1);
	*action = WB_PLAY_NOTHING;
	switch (event->type)
	{
	case SDL_EVENT_FINGER_DOWN:
		*action = finger_went_down(play, ui, pixels_per_point, event->tfinger.fingerID, event->tfinger.x * (float)width,
			event->tfinger.y * (float)height);
		return true;
	case SDL_EVENT_FINGER_MOTION:
		finger_moved(play, event->tfinger.fingerID, event->tfinger.x * (float)width, event->tfinger.y * (float)height, (float)height);
		return true;
	case SDL_EVENT_FINGER_UP:
	case SDL_EVENT_FINGER_CANCELED:
		*action = finger_went_up(play, event->tfinger.fingerID, event->tfinger.x * (float)width, event->tfinger.y * (float)height,
			event->type == SDL_EVENT_FINGER_CANCELED);
		return true;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		// (not the mouse SDL makes up from fingers)
		if (event->button.which != SDL_TOUCH_MOUSEID && event->button.button == SDL_BUTTON_LEFT)
		{
			*action = finger_went_down(play, ui, pixels_per_point, MOUSE_FINGER, event->button.x, event->button.y);
		}
		return true;
	case SDL_EVENT_MOUSE_MOTION:
		if (event->motion.which != SDL_TOUCH_MOUSEID)
		{
			finger_moved(play, MOUSE_FINGER, event->motion.x, event->motion.y, (float)height);
		}
		return true;
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (event->button.which != SDL_TOUCH_MOUSEID && event->button.button == SDL_BUTTON_LEFT)
		{
			*action = finger_went_up(play, MOUSE_FINGER, event->button.x, event->button.y, false);
		}
		return true;
	case SDL_EVENT_MOUSE_WHEEL:
		play->distance *= SDL_powf(0.88f, event->wheel.y);
		keep_in_bounds(play);
		return true;
	case SDL_EVENT_WINDOW_FOCUS_LOST:
	case SDL_EVENT_WILL_ENTER_BACKGROUND:
		// (their going up may never be told)
		SDL_zeroa(play->fingers);
		play->dragging = false;
		play->holding = false;
		return false;
	case SDL_EVENT_KEY_DOWN:
		if (!event->key.repeat && (event->key.key == SDLK_AC_BACK || event->key.key == SDLK_ESCAPE))
		{
			*action = WB_PLAY_BACK;
			return true;
		}
		// (fullscreen and screenshots are left; no other key does anything)
		return event->key.key != SDLK_F11 && event->key.key != SDLK_F12;
	default:
		return false;
	}
}

bool wb_play_held(wb_play_t *play, float *x, float *y)
{
	wb_play_finger_t *found[2];

	if (fingers_on_world(play, found) != 1 || play->dragging || SDL_GetTicksNS() - found[0]->start_ticks < HOLD_NANOSECONDS)
	{
		return false;
	}
	play->holding = true;
	*x = found[0]->x;
	*y = found[0]->y;
	return true;
}
