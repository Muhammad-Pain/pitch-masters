// Rasterises a seamless 2 m patch of turf seen from above, blade by blade. usage: grass N blades out.raw
// out: N*N*6 bytes (albedo rgb, normal xyz)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static uint32_t s = 12345; static float R(void) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) / 16777216.f; }
int main(int c, char **v) {
	int N = atoi(v[1]), B = atoi(v[2]); float px = N / 2.0f; // pixels per metre
	float *z = calloc(N * N, 4), *a = calloc(N * N * 3, 4), *n = calloc(N * N * 3, 4);
	for (int i = 0; i < N * N; i++) { float k = .6f + .5f * R(); a[i*3] = .10f * k; a[i*3+1] = .105f * k; a[i*3+2] = .045f * k; n[i*3+2] = 1; }
	for (int b = 0; b < B; b++) {
		float x = R() * N, y = R() * N, an = R() * 6.2832f, L = (.022f + .034f * R()) * px, w = (.0016f + .0014f * R()) * px, cv = (R() - .5f) * 1.6f, H = .010f + .022f * R();
		float hu = R(), br = .72f + .5f * R(), dry = R() < .045f ? 1 : 0; int st = (int)(L * 1.6f) + 2;
		for (int k = 0; k <= st; k++) {
			float t = (float)k / st, aa = an + cv * t, W = w * (1 - .82f * t * t) + .35f; float dx = cosf(aa), dy = sinf(aa);
			if (k) { x += dx * L / st; y += dy * L / st; }
			float h = H * sinf(t * 2.2f) + .0006f * hu; int wi = (int)ceilf(W);
			for (int j = -wi * 2; j <= wi * 2; j++) {
				float o = j * .5f; if (fabsf(o) > W) continue; float q = o / W;
				int X = ((int)floorf(x - dy * o) % N + N) % N, Y = ((int)floorf(y + dx * o) % N + N) % N, I = Y * N + X; float hh = h - .0012f * q * q; if (hh <= z[I]) continue; z[I] = hh;
				float sl = cosf(t * 2.2f) * .55f, rib = 1 - .16f * expf(-q * q * 30), sh = (.42f + .62f * sqrtf(t)) * br * rib;
				float r = (.23f + .10f * hu), g = (.42f + .06f * hu), bl = .12f; if (dry) { r = .46f; g = .42f; bl = .22f; }
				a[I*3] = r * sh; a[I*3+1] = g * sh; a[I*3+2] = bl * sh;
				float nx = -dx * sl - dy * q * .75f, ny = -dy * sl + dx * q * .75f, l = 1 / sqrtf(nx * nx + ny * ny + 1); n[I*3] = nx * l; n[I*3+1] = ny * l; n[I*3+2] = l;
			}
		}
	}
	FILE *f = fopen(v[3], "wb");
	for (int i = 0; i < N * N; i++) { float ao = .22f + .78f * fminf(1, z[i] / .022f);
		for (int k = 0; k < 3; k++) { float q = powf(fminf(1, a[i*3+k] * ao * 1.25f), .4545f); fputc((int)(q * 255), f); }
		for (int k = 0; k < 3; k++) fputc((int)((n[i*3+k] * .5f + .5f) * 255), f); }
	fclose(f);
}
