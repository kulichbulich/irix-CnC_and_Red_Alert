/* Lists of rectangles that have to be drawn. */
#ifndef HAL_RECTS_H
#define HAL_RECTS_H

#include "hal/video.h"

/*
** Combine rectangles where one that surrounds two of them is cheaper. Every
** rectangle costs its number of pixels plus the overhead, which is the time of
** drawing an empty one as a number of pixels. The result covers all of the input,
** but may overlap. Returns the new number of rectangles.
*/
int hal_merge_rects(HalRect *rects, int count, int overhead);

#endif
