// The scene's depth copied small for the ambient occlusion's search
// (ambient_occlusion.h): one picture, its levels side by side. Level 0,
// half the scene's size, at the left; right of it, half as wide, levels 1,
// 2 and 3, each half the one before, one under the other. A texel is one
// pixel's depth as it is, no average, so what is read is a point of the
// scene, and which pixel it was is known: of level 0, the top left one of
// its two by two (where the search itself stands); of the others, another
// one of theirs each frame, the same place in all of them, so the history
// sees them all and nothing thin is missed for good.

const int OCCLUSION_DEPTH_LEVELS = 4;

// Where a level starts in the picture. (Each takes half of the height left:
// half_size.y brought up to a multiple of 8, the copy's own height)
ivec2 occlusion_depth_origin(int level, ivec2 half_size)
{
	int height = (half_size.y + 7) & ~7;

	return level == 0 ? ivec2(0) : ivec2(half_size.x, height - (height >> (level - 1)));
}

// A level's width and height
ivec2 occlusion_depth_size(int level, ivec2 half_size)
{
	return (half_size + (1 << level) - 1) >> level;
}

// Which of a texel's pixels it holds this frame (frame: 0 .. 15; the
// sixteen places far from one another)
ivec2 occlusion_depth_place(int level, int frame)
{
	int x = (frame * 7) & 15;

	return level == 0 ? ivec2(0) : ivec2(x, (x * 5 + 3) & 15) >> (3 - level);
}

// The scene's pixel a level's texel holds
ivec2 occlusion_depth_pixel(ivec2 texel, int level, int frame)
{
	return texel * (2 << level) + occlusion_depth_place(level, frame);
}
