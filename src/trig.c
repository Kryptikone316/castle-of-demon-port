/* Directions as ZG-Engine counts them: 0 up, clockwise, 16, 64 or 256 to the
 * circle. Whole-number tables (x10000) give the movement, and the way to a point
 * is found against the dividing lines, so no atan2 is called while playing. */
#include "trig.h"
#include "trig_tables.h"

int zg_dir_x(int dirs, int a)
{
	return dirs == 256 ? zg_move256_x[a & 255] : dirs == 64 ? zg_move64_x[a & 63] : zg_move16_x[a & 15];
}

int zg_dir_y(int dirs, int a)
{
	return dirs == 256 ? zg_move256_y[a & 255] : dirs == 64 ? zg_move64_y[a & 63] : zg_move16_y[a & 15];
}

double zg_cos_degrees(int degrees) { return zg_cos360_table[degrees % 360]; }

/* the same answer as the original's atan2, rounded to the nearest direction */
int zg_direction(int dx, int dy, int dirs)
{
	if (!dx && !dy) return 0;
	const float (*edge)[2] = dirs == 256 ? zg_edge256 : dirs == 64 ? zg_edge64 : zg_edge16;
	const float right = (float)dx, up = (float)-dy;
	for (int k = 0; k < dirs; k++) {
		const float *from = edge[(k + dirs - 1) % dirs], *to = edge[k];
		if (right * from[1] - up * from[0] > 0.0f && right * to[1] - up * to[0] < 0.0f) return k;
	}
	return 0;
}
