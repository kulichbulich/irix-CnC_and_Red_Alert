#include "rects.h"

#define NEIGHBORS 16	/* the list is usually in the order of the lines */
#define MANY 48			/* comparing all pairs of more than this takes too long */

static int Min(int a, int b)
{
	return a < b ? a : b;
}

static int Max(int a, int b)
{
	return a > b ? a : b;
}

static HalRect Surrounding(const HalRect *a, const HalRect *b)
{
	HalRect result;

	result.x = Min(a->x, b->x);
	result.y = Min(a->y, b->y);
	result.w = Max(a->x + a->w, b->x + b->w) - result.x;
	result.h = Max(a->y + a->h, b->y + b->h) - result.y;
	return result;
}

/* Put b into a if that is cheaper than both. */
static int Merge(HalRect *a, const HalRect *b, int overhead)
{
	HalRect both = Surrounding(a, b);

	if (both.w * both.h > a->w * a->h + b->w * b->h + overhead) {
		return 0;
	}
	*a = both;
	return 1;
}

int hal_merge_rects(HalRect *rects, int count, int overhead)
{
	int kept = 0;
	int i, k, again;

	for (i = 0; i < count; i++) {
		for (k = kept - 1; k >= 0 && k >= kept - NEIGHBORS; k--) {
			if (Merge(&rects[k], &rects[i], overhead)) {
				break;
			}
		}
		if (k < 0 || k < kept - NEIGHBORS) {
			rects[kept++] = rects[i];
		}
	}

	if (kept > MANY) {
		for (i = 1; i < kept; i++) {
			rects[0] = Surrounding(&rects[0], &rects[i]);
		}
		return 1;
	}

	/* A larger one may now take in others. */
	do {
		again = 0;
		for (i = 0; i < kept; i++) {
			for (k = i + 1; k < kept; ) {
				if (Merge(&rects[i], &rects[k], overhead)) {
					rects[k] = rects[--kept];
					again = 1;
				} else {
					k++;
				}
			}
		}
	} while (again);

	return kept;
}
