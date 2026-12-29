// WreckingBall's interface: see wb_ui.h

#include "wb_ui.h"

#include <math.h>
#include <SDL3/SDL.h>

#define ICON_PIXELS 96
#define SUBSAMPLES 4                   // a side: each pixel is the mean of 4 x 4 points
// The atlas' squares, left to right: the button's rounded shape, then the
// icons, then plain white (for flat colored quads)
#define SLOT_BUTTON 0
#define SLOT_FIRST_ICON 1
#define SLOT_WHITE (SLOT_FIRST_ICON + WB_ICON_COUNT)
#define SLOT_COUNT (SLOT_WHITE + 1)

// ---------------------------------------------------------------------------
// Drawing the icons: each is a function giving the color at a point of
// its square (0 to 1 across and down), the shapes laid one over another

typedef struct
{
	float red;
	float green;
	float blue;
	float alpha;
} paint_t;

// paint laid over what is under it
static void lay_over(paint_t *under, float red, float green, float blue, float alpha)
{
	under->red = red * alpha + under->red * (1.0f - alpha);
	under->green = green * alpha + under->green * (1.0f - alpha);
	under->blue = blue * alpha + under->blue * (1.0f - alpha);
	under->alpha = alpha + under->alpha * (1.0f - alpha);
}

static bool in_circle(float x, float y, float center_x, float center_y, float radius)
{
	return (x - center_x) * (x - center_x) + (y - center_y) * (y - center_y) <= radius * radius;
}

static float edge_side(float x, float y, float from_x, float from_y, float to_x, float to_y)
{
	return (to_x - from_x) * (y - from_y) - (to_y - from_y) * (x - from_x);
}

static bool in_triangle(float x, float y, float a_x, float a_y, float b_x, float b_y, float c_x, float c_y)
{
	float first = edge_side(x, y, a_x, a_y, b_x, b_y);
	float second = edge_side(x, y, b_x, b_y, c_x, c_y);
	float third = edge_side(x, y, c_x, c_y, a_x, a_y);

	return (first >= 0.0f && second >= 0.0f && third >= 0.0f) || (first <= 0.0f && second <= 0.0f && third <= 0.0f);
}

static float distance_to_segment(float x, float y, float a_x, float a_y, float b_x, float b_y)
{
	float along_x = b_x - a_x;
	float along_y = b_y - a_y;
	float t = ((x - a_x) * along_x + (y - a_y) * along_y) / (along_x * along_x + along_y * along_y);

	t = SDL_clamp(t, 0.0f, 1.0f);
	return hypotf(x - (a_x + along_x * t), y - (a_y + along_y * t));
}

// A ball's shade at a point of it, lit from the top left: 0 to about 1.3
static float ball_shade(float x, float y, float center_x, float center_y, float radius)
{
	float normal_x = (x - center_x) / radius;
	float normal_y = (y - center_y) / radius;
	float normal_z = sqrtf(SDL_max(1.0f - normal_x * normal_x - normal_y * normal_y, 0.0f));
	// (towards the light: up, left, out of the screen)
	float facing = normal_x * -0.45f + normal_y * -0.55f + normal_z * 0.70f;
	float glint = powf(SDL_max(facing, 0.0f), 24.0f);

	return 0.35f + 0.65f * SDL_max(facing, 0.0f) + 0.6f * glint;
}

static paint_t paint_button(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	float inset = 0.03f;
	float corner = 0.16f;
	float nearest_x = SDL_clamp(x, inset + corner, 1.0f - inset - corner);
	float nearest_y = SDL_clamp(y, inset + corner, 1.0f - inset - corner);

	if (hypotf(x - nearest_x, y - nearest_y) <= corner)
	{
		lay_over(&paint, 1.0f, 1.0f, 1.0f, 1.0f);
	}
	return paint;
}

static paint_t paint_ball(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };

	if (in_circle(x, y, 0.5f, 0.52f, 0.32f))
	{
		float shade = ball_shade(x, y, 0.5f, 0.52f, 0.32f);

		lay_over(&paint, SDL_min(0.55f * shade, 1.0f), SDL_min(0.56f * shade, 1.0f), SDL_min(0.58f * shade, 1.0f), 1.0f);
	}
	return paint;
}

static paint_t paint_bomb_ball(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	float fuse = SDL_min(distance_to_segment(x, y, 0.62f, 0.36f, 0.70f, 0.25f), distance_to_segment(x, y, 0.70f, 0.25f, 0.78f, 0.20f));

	if (fuse < 0.028f)
	{
		lay_over(&paint, 0.80f, 0.78f, 0.72f, 1.0f);
	}
	if (in_circle(x, y, 0.45f, 0.58f, 0.28f))
	{
		float shade = ball_shade(x, y, 0.45f, 0.58f, 0.28f);

		lay_over(&paint, SDL_min(0.72f * shade, 1.0f), SDL_min(0.16f * shade, 1.0f), SDL_min(0.12f * shade, 1.0f), 1.0f);
	}
	// The spark, with a glow round it
	{
		float spark = hypotf(x - 0.80f, y - 0.18f);

		if (spark < 0.12f)
		{
			float glow = 1.0f - spark / 0.12f;

			lay_over(&paint, 1.0f, 0.75f, 0.25f, glow * glow);
		}
		if (spark < 0.045f)
		{
			lay_over(&paint, 1.0f, 0.97f, 0.80f, 1.0f);
		}
	}
	return paint;
}

// How wide a flame is at a height of its square: a tongue, round at the
// bottom and pointed on top, leaning a little
static float flame_half_width(float x_lean, float y, float top, float bottom, float widest)
{
	float along = (bottom - y) / (bottom - top);

	(void)x_lean;
	if (along <= 0.0f || along >= 1.0f)
	{
		return -1.0f;
	}
	// (round below, a long point above)
	return widest * powf(SDL_sinf(SDL_PI_F * powf(along, 0.6f)), 0.9f);
}

static paint_t paint_fire(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	float lean = 0.06f * (0.88f - y);
	float outer = flame_half_width(lean, y, 0.08f, 0.90f, 0.30f);
	float inner = flame_half_width(lean, y, 0.40f, 0.90f, 0.15f);

	if (outer > 0.0f && SDL_fabsf(x - 0.5f - lean) < outer)
	{
		float height = SDL_clamp((0.9f - y) / 0.8f, 0.0f, 1.0f);

		lay_over(&paint, 0.95f, 0.55f - 0.35f * height, 0.12f, 1.0f);
	}
	if (inner > 0.0f && SDL_fabsf(x - 0.5f - lean * 0.5f) < inner)
	{
		lay_over(&paint, 1.0f, 0.92f, 0.45f, 1.0f);
	}
	return paint;
}

static paint_t paint_water(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	// A drop: a round bottom and a point on top, where the sides meet it
	bool inside = in_circle(x, y, 0.5f, 0.62f, 0.24f) || in_triangle(x, y, 0.5f, 0.12f, 0.285f, 0.52f, 0.715f, 0.52f);

	if (inside)
	{
		// (lighter to the top left)
		float light = 1.0f - 0.55f * SDL_clamp((x - 0.3f) * 0.8f + (y - 0.2f) * 0.9f, 0.0f, 1.0f);

		lay_over(&paint, 0.18f * light + 0.05f, 0.50f * light + 0.08f, 0.92f * light + 0.05f, 1.0f);
		if (in_circle(x, y, 0.40f, 0.58f, 0.06f))
		{
			lay_over(&paint, 0.92f, 0.96f, 1.0f, 0.85f);
		}
	}
	return paint;
}

// The ground: a hump (raise) or a dip (lower) along the bottom, and an
// arrow over it
static paint_t paint_ground_tool(float x, float y, bool raise)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	float bump = 0.18f * expf(-((x - 0.5f) / 0.2f) * ((x - 0.5f) / 0.2f));
	float surface = raise ? 0.80f - bump : 0.66f + bump;

	if (y >= surface && y <= 0.92f && x >= 0.06f && x <= 0.94f)
	{
		float shade = y < surface + 0.05f ? 1.15f : 1.0f;

		lay_over(&paint, 0.40f * shade, 0.62f * shade, 0.18f * shade, 1.0f);
	}
	if (raise)
	{
		if ((x >= 0.44f && x <= 0.56f && y >= 0.28f && y <= 0.56f) || in_triangle(x, y, 0.5f, 0.08f, 0.68f, 0.30f, 0.32f, 0.30f))
		{
			lay_over(&paint, 0.93f, 0.95f, 0.88f, 1.0f);
		}
	}
	else if ((x >= 0.44f && x <= 0.56f && y >= 0.08f && y <= 0.36f) || in_triangle(x, y, 0.5f, 0.58f, 0.68f, 0.34f, 0.32f, 0.34f))
	{
		lay_over(&paint, 0.93f, 0.95f, 0.88f, 1.0f);
	}
	return paint;
}

// A hammer: a wooden handle slanting up to the right, a steel head across its top
static paint_t paint_build(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	// (the head's own frame: along the handle and across it)
	float along_x = 0.62f;
	float along_y = -0.78f;
	float head_x = 0.66f;
	float head_y = 0.30f;
	float across = (x - head_x) * -along_y + (y - head_y) * along_x;
	float along = (x - head_x) * along_x + (y - head_y) * along_y;

	if (distance_to_segment(x, y, 0.24f, 0.86f, 0.62f, 0.36f) < 0.055f)
	{
		lay_over(&paint, 0.72f, 0.48f, 0.26f, 1.0f);
	}
	if (SDL_fabsf(across) < 0.24f && SDL_fabsf(along) < 0.09f)
	{
		float shade = 0.8f + 0.25f * (along < 0.0f ? 1.0f : 0.0f);

		lay_over(&paint, 0.62f * shade, 0.64f * shade, 0.68f * shade, 1.0f);
	}
	return paint;
}

// A cog: a ring with eight teeth round a hole
static paint_t paint_settings(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	float distance = hypotf(x - 0.5f, y - 0.5f);
	float angle = atan2f(y - 0.5f, x - 0.5f);
	// (the teeth: the edge out further where the cosine of 8 times the
	// angle is high, squared off)
	float tooth = SDL_clamp(SDL_cosf(8.0f * angle) * 3.0f, -1.0f, 1.0f);
	float outer = 0.33f + 0.06f * tooth;

	if (distance <= outer && distance >= 0.12f)
	{
		float shade = 0.85f + 0.15f * (0.5f - y);

		lay_over(&paint, 0.78f * shade, 0.80f * shade, 0.84f * shade, 1.0f);
	}
	return paint;
}

// A cutting charge: a block of explosive, taped round, a little red light
// on it
static paint_t paint_charge(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };

	if (x > 0.22f && x < 0.78f && y > 0.34f && y < 0.72f)
	{
		float shade = 0.85f + 0.3f * (0.53f - y);
		bool tape = SDL_fabsf(x - 0.36f) < 0.035f || SDL_fabsf(x - 0.64f) < 0.035f;

		if (tape)
		{
			lay_over(&paint, 0.22f * shade, 0.22f * shade, 0.24f * shade, 1.0f);
		}
		else
		{
			lay_over(&paint, 0.86f * shade, 0.78f * shade, 0.52f * shade, 1.0f);
		}
	}
	// (the light, glowing)
	{
		float light = hypotf(x - 0.5f, y - 0.27f);

		if (light < 0.11f)
		{
			float glow = 1.0f - light / 0.11f;

			lay_over(&paint, 1.0f, 0.2f, 0.12f, glow * glow);
		}
		if (light < 0.045f)
		{
			lay_over(&paint, 1.0f, 0.55f, 0.45f, 1.0f);
		}
	}
	return paint;
}

// The detonator: a box with a plunger's T handle on top
static paint_t paint_detonate(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };

	if (SDL_fabsf(x - 0.5f) < 0.035f && y > 0.24f && y < 0.5f)
	{
		lay_over(&paint, 0.70f, 0.72f, 0.75f, 1.0f);
	}
	if (SDL_fabsf(x - 0.5f) < 0.2f && SDL_fabsf(y - 0.24f) < 0.04f)
	{
		lay_over(&paint, 0.20f, 0.20f, 0.22f, 1.0f);
	}
	if (x > 0.24f && x < 0.76f && y > 0.5f && y < 0.8f)
	{
		float shade = 0.85f + 0.3f * (0.65f - y);

		lay_over(&paint, 0.62f * shade, 0.46f * shade, 0.24f * shade, 1.0f);
	}
	if (SDL_fabsf(x - 0.5f) < 0.18f && SDL_fabsf(y - 0.62f) < 0.025f)
	{
		lay_over(&paint, 0.95f, 0.85f, 0.2f, 1.0f);
	}
	return paint;
}

// The buildings: a little house, a gable roof on a wall with a door
static paint_t paint_modules(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };

	if (x > 0.27f && x < 0.73f && y > 0.48f && y < 0.8f)
	{
		bool door = x > 0.44f && x < 0.56f && y > 0.6f;

		if (door)
		{
			lay_over(&paint, 0.40f, 0.26f, 0.14f, 1.0f);
		}
		else
		{
			lay_over(&paint, 0.86f, 0.80f, 0.68f, 1.0f);
		}
	}
	if (in_triangle(x, y, 0.2f, 0.5f, 0.8f, 0.5f, 0.5f, 0.2f))
	{
		lay_over(&paint, 0.74f, 0.26f, 0.18f, 1.0f);
	}
	return paint;
}

// The one before, the next one: a fat arrow head
static paint_t paint_arrow(float x, float y, bool next)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	float along = next ? x : 1.0f - x;

	if (distance_to_segment(along, y, 0.36f, 0.2f, 0.66f, 0.5f) < 0.075f || distance_to_segment(along, y, 0.66f, 0.5f, 0.36f, 0.8f) < 0.075f)
	{
		lay_over(&paint, 0.95f, 0.93f, 0.88f, 1.0f);
	}
	return paint;
}

// All again: an arrow going round
static paint_t paint_again(float x, float y)
{
	paint_t paint = { 0.0f, 0.0f, 0.0f, 0.0f };
	bool ring = in_circle(x, y, 0.5f, 0.52f, 0.31f) && !in_circle(x, y, 0.5f, 0.52f, 0.19f);
	bool gap = x > 0.5f && y < 0.52f && (x - 0.5f) > (0.52f - y) * 0.35f;

	if ((ring && !gap) || in_triangle(x, y, 0.5f, 0.09f, 0.5f, 0.45f, 0.76f, 0.27f))
	{
		lay_over(&paint, 0.55f, 0.85f, 0.42f, 1.0f);
	}
	return paint;
}

static paint_t paint_slot(int slot, float x, float y)
{
	paint_t white = { 1.0f, 1.0f, 1.0f, 1.0f };

	switch (slot)
	{
	case SLOT_BUTTON:
		return paint_button(x, y);
	case SLOT_FIRST_ICON + WB_ICON_BALL:
		return paint_ball(x, y);
	case SLOT_FIRST_ICON + WB_ICON_BOMB_BALL:
		return paint_bomb_ball(x, y);
	case SLOT_FIRST_ICON + WB_ICON_FIRE:
		return paint_fire(x, y);
	case SLOT_FIRST_ICON + WB_ICON_WATER:
		return paint_water(x, y);
	case SLOT_FIRST_ICON + WB_ICON_RAISE:
		return paint_ground_tool(x, y, true);
	case SLOT_FIRST_ICON + WB_ICON_LOWER:
		return paint_ground_tool(x, y, false);
	case SLOT_FIRST_ICON + WB_ICON_BUILD:
		return paint_build(x, y);
	case SLOT_FIRST_ICON + WB_ICON_SETTINGS:
		return paint_settings(x, y);
	case SLOT_FIRST_ICON + WB_ICON_CHARGE:
		return paint_charge(x, y);
	case SLOT_FIRST_ICON + WB_ICON_DETONATE:
		return paint_detonate(x, y);
	case SLOT_FIRST_ICON + WB_ICON_MODULES:
		return paint_modules(x, y);
	case SLOT_FIRST_ICON + WB_ICON_PREVIOUS:
		return paint_arrow(x, y, false);
	case SLOT_FIRST_ICON + WB_ICON_NEXT:
		return paint_arrow(x, y, true);
	case SLOT_FIRST_ICON + WB_ICON_AGAIN:
		return paint_again(x, y);
	default:
		return white;
	}
}

bool wb_ui_create(wb_ui_t *ui)
{
	SDL_zerop(ui);
	ui->atlas_width = ICON_PIXELS * SLOT_COUNT;
	ui->atlas_height = ICON_PIXELS;
	ui->atlas = SDL_calloc((size_t)ui->atlas_width * (size_t)ui->atlas_height, 4);
	if (ui->atlas == NULL)
	{
		return false;
	}
	for (int slot = 0; slot < SLOT_COUNT; slot++)
	{
		for (int pixel_y = 0; pixel_y < ICON_PIXELS; pixel_y++)
		{
			for (int pixel_x = 0; pixel_x < ICON_PIXELS; pixel_x++)
			{
				float red = 0.0f;
				float green = 0.0f;
				float blue = 0.0f;
				float alpha = 0.0f;
				uint8_t *out = &ui->atlas[((size_t)pixel_y * (size_t)ui->atlas_width + (size_t)(slot * ICON_PIXELS + pixel_x)) * 4];

				// The mean of the points in the pixel, weighted by how much
				// each covers (so the edges come out smooth)
				for (int sub_y = 0; sub_y < SUBSAMPLES; sub_y++)
				{
					for (int sub_x = 0; sub_x < SUBSAMPLES; sub_x++)
					{
						float x = ((float)pixel_x + ((float)sub_x + 0.5f) / SUBSAMPLES) / ICON_PIXELS;
						float y = ((float)pixel_y + ((float)sub_y + 0.5f) / SUBSAMPLES) / ICON_PIXELS;
						paint_t paint = paint_slot(slot, x, y);

						red += paint.red;
						green += paint.green;
						blue += paint.blue;
						alpha += paint.alpha;
					}
				}
				// (the colors were weighted by their alpha already: back to plain)
				if (alpha > 0.0f)
				{
					red /= alpha;
					green /= alpha;
					blue /= alpha;
				}
				alpha /= SUBSAMPLES * SUBSAMPLES;
				out[0] = (uint8_t)SDL_clamp(red * 255.0f + 0.5f, 0.0f, 255.0f);
				out[1] = (uint8_t)SDL_clamp(green * 255.0f + 0.5f, 0.0f, 255.0f);
				out[2] = (uint8_t)SDL_clamp(blue * 255.0f + 0.5f, 0.0f, 255.0f);
				out[3] = (uint8_t)SDL_clamp(alpha * 255.0f + 0.5f, 0.0f, 255.0f);
			}
		}
	}
	return true;
}

void wb_ui_destroy(wb_ui_t *ui)
{
	SDL_free(ui->atlas);
	SDL_zerop(ui);
}

// ---------------------------------------------------------------------------
// Laying out and drawing

void wb_ui_layout(wb_ui_t *ui, int width, int height, const int *ids, const wb_icon_t *icons, int count)
{
	// (sized for the picture: 52 pixels at 720 high)
	float scale = SDL_clamp((float)height / 720.0f, 0.75f, 2.5f);
	float size = 52.0f * scale;
	float gap = 8.0f * scale;
	float margin = 10.0f * scale;

	(void)width;
	ui->button_count = SDL_min(count, WB_UI_BUTTONS_MAX);
	for (int i = 0; i < ui->button_count; i++)
	{
		wb_ui_button_t *button = &ui->buttons[i];

		button->x = margin + (float)i * (size + gap);
		button->y = margin;
		button->size = size;
		button->icon = icons[i];
		button->id = ids[i];
	}
	ui->strip[0] = margin - gap * 0.5f;
	ui->strip[1] = margin - gap * 0.5f;
	ui->strip[2] = (float)ui->button_count * (size + gap);
	ui->strip[3] = size + gap;
}

void wb_ui_place(wb_ui_t *ui, const wb_ui_button_t *buttons, int count)
{
	ui->button_count = SDL_clamp(count, 0, WB_UI_BUTTONS_MAX);
	SDL_memcpy(ui->buttons, buttons, sizeof(*buttons) * (size_t)ui->button_count);
	SDL_zeroa(ui->strip);
}

int wb_ui_button_at(const wb_ui_t *ui, float x, float y)
{
	for (int i = 0; i < ui->button_count; i++)
	{
		const wb_ui_button_t *button = &ui->buttons[i];

		if (x >= button->x && x < button->x + button->size && y >= button->y && y < button->y + button->size)
		{
			return button->id;
		}
	}
	return -1;
}

bool wb_ui_covers(const wb_ui_t *ui, float x, float y)
{
	return ui->button_count > 0 && x >= ui->strip[0] && x < ui->strip[0] + ui->strip[2] && y >= ui->strip[1] && y < ui->strip[1] + ui->strip[3];
}

// A quad of one of the atlas' squares, tinted
static int put_quad(wb_ui_vertex_t *vertices, int count, int most, float x, float y, float size_x, float size_y, int slot, float red, float green,
	float blue, float alpha)
{
	const float corners[6][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
	// (half a texel in at the square's edges: no bleeding from the next one)
	float half_texel = 0.5f / ICON_PIXELS;

	if (count + 6 > most)
	{
		return count;
	}
	for (int c = 0; c < 6; c++)
	{
		wb_ui_vertex_t *vertex = &vertices[count + c];
		float across = half_texel + corners[c][0] * (1.0f - 2.0f * half_texel);
		float down = half_texel + corners[c][1] * (1.0f - 2.0f * half_texel);

		vertex->x = x + corners[c][0] * size_x;
		vertex->y = y + corners[c][1] * size_y;
		vertex->u = ((float)slot + across) / (float)SLOT_COUNT;
		vertex->v = down;
		vertex->color[0] = red;
		vertex->color[1] = green;
		vertex->color[2] = blue;
		vertex->color[3] = alpha;
	}
	return count + 6;
}

int wb_ui_build(const wb_ui_t *ui, int selected_id, int also_selected_id, float pointer_x, float pointer_y, wb_ui_vertex_t *vertices, int most)
{
	int count = 0;
	int hovered = wb_ui_button_at(ui, pointer_x, pointer_y);

	if (ui->button_count == 0)
	{
		return 0;
	}
	if (ui->strip[2] > 0.0f)
	{
		count = put_quad(vertices, count, most, ui->strip[0], ui->strip[1], ui->strip[2], ui->strip[3], SLOT_WHITE, 0.05f, 0.05f, 0.06f, 0.35f);
	}
	for (int i = 0; i < ui->button_count; i++)
	{
		const wb_ui_button_t *button = &ui->buttons[i];
		float shade = button->id == hovered ? 0.30f : 0.17f;
		float inset = button->size * 0.1f;

		if (button->id == selected_id || (also_selected_id >= 0 && button->id == also_selected_id))
		{
			float frame = button->size * 0.06f;

			count = put_quad(vertices, count, most, button->x - frame, button->y - frame, button->size + 2.0f * frame, button->size + 2.0f * frame,
				SLOT_BUTTON, 0.94f, 0.62f, 0.15f, 1.0f);
		}
		count = put_quad(vertices, count, most, button->x, button->y, button->size, button->size, SLOT_BUTTON, shade, shade, shade * 1.05f, 0.92f);
		count = put_quad(vertices, count, most, button->x + inset, button->y + inset, button->size - 2.0f * inset, button->size - 2.0f * inset,
			SLOT_FIRST_ICON + (int)button->icon, 1.0f, 1.0f, 1.0f, 1.0f);
	}
	return count;
}
