/* Uses the rate lab's own swing()/between() to list how far the camera moves per picture. */
#define main ratelab_main
#include "../src/ratelab.c"
#undef main
int main(void)
{
	home_x = 1000; home_y = 1000;
	for (int ri = 0; ri < NRATES; ri++) {
		int rate = rates[ri];
		for (int smooth = 0; smooth < 2; smooth++) {
			int prev = 0, count[16] = {0}; char first[64] = ""; int n = 0;
			for (long p = 0; p < 40; p++) {          /* before the camera first turns round */
				long t = p * 60 / rate; int frac = (int)(p * 60 % rate);
				World a, b; int x;
				if (smooth) { world_at(t - 1, &a); world_at(t, &b); x = between(a.camx, b.camx, frac, rate); }
				else { world_at(t, &a); x = a.camx; }
				if (p) { int d = abs(x - prev); if (d < 16) count[d]++; if (n++ < 12) sprintf(first + strlen(first), "%d ", d); }
				prev = x;
			}
			printf("%d/s %-8s pixels moved per picture: %-30s| sizes used:", rate, smooth ? "smoothed" : "plain", first);
			for (int d = 0; d < 16; d++) if (count[d]) printf(" %d", d);
			printf("\n");
		}
	}
	return 0;
}
