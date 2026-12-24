// Vectors and quaternions for the animal maker (tools/potop_animal.c): the
// game's axes (Y up, +Z ahead, +X the animal's left), quaternions x y z w
// that turn v into q v q* (engine/actor_format.h).

#ifndef ANIMAL_MATH_H
#define ANIMAL_MATH_H

#include <math.h>
#include <stdbool.h>
#include <string.h>

#define ANIMAL_PI 3.14159265f

typedef struct
{
	float x;
	float y;
	float z;
} vector_t;

typedef struct
{
	float x;
	float y;
	float z;
	float w;
} turn_t;

static inline vector_t vector_of(float x, float y, float z)
{
	vector_t v = { x, y, z };

	return v;
}

static inline vector_t vector_add(vector_t a, vector_t b)
{
	return vector_of(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline vector_t vector_subtract(vector_t a, vector_t b)
{
	return vector_of(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline vector_t vector_scale(vector_t a, float s)
{
	return vector_of(a.x * s, a.y * s, a.z * s);
}

static inline float vector_dot(vector_t a, vector_t b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline vector_t vector_cross(vector_t a, vector_t b)
{
	return vector_of(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static inline float vector_size(vector_t a)
{
	return sqrtf(vector_dot(a, a));
}

static inline vector_t vector_unit(vector_t a)
{
	return vector_scale(a, 1.0f / fmaxf(vector_size(a), 1e-9f));
}

static inline vector_t vector_mix(vector_t a, vector_t b, float amount)
{
	return vector_add(a, vector_scale(vector_subtract(b, a), amount));
}

static inline turn_t turn_none(void)
{
	turn_t q = { 0.0f, 0.0f, 0.0f, 1.0f };

	return q;
}

// a after b
static inline turn_t turn_multiply(turn_t a, turn_t b)
{
	turn_t q;

	q.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
	q.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
	q.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
	q.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
	return q;
}

static inline turn_t turn_back(turn_t q)
{
	turn_t r = { -q.x, -q.y, -q.z, q.w };

	return r;
}

static inline vector_t turn_vector(turn_t q, vector_t v)
{
	vector_t axis = vector_of(q.x, q.y, q.z);
	vector_t twice = vector_scale(vector_cross(axis, v), 2.0f);

	return vector_add(vector_add(v, vector_scale(twice, q.w)), vector_cross(axis, twice));
}

static inline turn_t turn_unit(turn_t q)
{
	float size = 1.0f / fmaxf(sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w), 1e-9f);
	turn_t r = { q.x * size, q.y * size, q.z * size, q.w * size };

	return r;
}

// Radians about an axis: x nose down, y to the left, z the left side up
static inline turn_t turn_about(float x, float y, float z, float radians)
{
	float s = sinf(0.5f * radians);
	turn_t q = { x * s, y * s, z * s, cosf(0.5f * radians) };

	return q;
}

// To the left, then nose up, then the left side up
static inline turn_t turn_of(float yaw, float nose_up, float roll)
{
	return turn_multiply(turn_about(0.0f, 1.0f, 0.0f, yaw), turn_multiply(turn_about(1.0f, 0.0f, 0.0f, -nose_up), turn_about(0.0f, 0.0f, 1.0f, roll)));
}

// The shortest turn from one direction to another
static inline turn_t turn_between(vector_t from, vector_t to)
{
	vector_t a = vector_unit(from);
	vector_t b = vector_unit(to);
	vector_t axis = vector_cross(a, b);
	turn_t q = { axis.x, axis.y, axis.z, 1.0f + vector_dot(a, b) };

	return turn_unit(q);
}

static inline turn_t turn_mix(turn_t a, turn_t b, float amount)
{
	float sign = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0f ? -1.0f : 1.0f;
	turn_t q;

	q.x = a.x + (sign * b.x - a.x) * amount;
	q.y = a.y + (sign * b.y - a.y) * amount;
	q.z = a.z + (sign * b.z - a.z) * amount;
	q.w = a.w + (sign * b.w - a.w) * amount;
	return turn_unit(q);
}

static inline float number_clamp(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

static inline float number_ease(float t)
{
	t = number_clamp(t, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

#endif
