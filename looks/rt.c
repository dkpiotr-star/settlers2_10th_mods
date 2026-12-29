// rt bake mesh.bin tex.raw out.raw size rays maxdist     : ambient light for every texel of the second texture layer
// rt view mesh.bin tex.raw ao.raw out.raw w h yaw pitch cx cy cz halfheight samples : picture (RGBA) seen from the side, parallel projection
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { float p[3], n[3], uv[2], l[2]; } V; typedef struct { float lo[3], hi[3]; int a, n; } B;
static V* v; static int (*t)[3]; static int nv, nt, *ord, TS, LS; static float (*cen)[3]; static B* bv; static int nb; static unsigned char *tex, *ao;
static unsigned rs = 12345; static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) / 16777216.0f; }
static int ax; static int cmp(const void* a, const void* b) { float x = cen[*(int*)a][ax] - cen[*(int*)b][ax]; return x < 0 ? -1 : x > 0; }
static int build(int a, int n) { int me = nb++; B b; for (int k = 0; k < 3; k++) { b.lo[k] = 1e9f; b.hi[k] = -1e9f; } for (int i = a; i < a + n; i++) for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) { float x = v[t[ord[i]][j]].p[k]; if (x < b.lo[k]) b.lo[k] = x; if (x > b.hi[k]) b.hi[k] = x; }
  if (n <= 4) { b.a = a; b.n = n; bv[me] = b; return me; } ax = 0; for (int k = 1; k < 3; k++) if (b.hi[k] - b.lo[k] > b.hi[ax] - b.lo[ax]) ax = k; qsort(ord + a, n, 4, cmp); b.n = 0; build(a, n / 2); b.a = build(a + n / 2, n - n / 2); bv[me] = b; return me; }
static const unsigned char* texel(float u, float w) { int x = (int)(u * TS), y = (int)(w * TS); x = x < 0 ? 0 : x >= TS ? TS - 1 : x; y = y < 0 ? 0 : y >= TS ? TS - 1 : y; return tex + 4 * (y * TS + x); }
static int hit(const float* o, const float* d, float max, float* T, float* U, float* W, int any) {
  int st[64], sp = 0, best = -1; float inv[3]; for (int k = 0; k < 3; k++) inv[k] = 1 / (fabsf(d[k]) < 1e-9f ? 1e-9f : d[k]); st[sp++] = 0;
  while (sp) { int me = st[--sp]; B* b = bv + me; float t0 = 0, t1 = max; for (int k = 0; k < 3; k++) { float x = (b->lo[k] - o[k]) * inv[k], y = (b->hi[k] - o[k]) * inv[k]; if (x > y) { float z = x; x = y; y = z; } if (x > t0) t0 = x; if (y < t1) t1 = y; } if (t0 > t1 + 1e-6f) continue;
    if (!b->n) { st[sp++] = b->a; st[sp++] = me + 1; continue; }
    for (int i = b->a; i < b->a + b->n; i++) { int* q = t[ord[i]]; float *a = v[q[0]].p, e1[3], e2[3], s[3], p[3], r[3]; for (int k = 0; k < 3; k++) { e1[k] = v[q[1]].p[k] - a[k]; e2[k] = v[q[2]].p[k] - a[k]; s[k] = o[k] - a[k]; }
      p[0] = d[1] * e2[2] - d[2] * e2[1]; p[1] = d[2] * e2[0] - d[0] * e2[2]; p[2] = d[0] * e2[1] - d[1] * e2[0]; float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2]; if (det < 1e-12f && (!any || det > -1e-12f)) continue; det = 1 / det;
      float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * det; if (u < 0 || u > 1) continue; r[0] = s[1] * e1[2] - s[2] * e1[1]; r[1] = s[2] * e1[0] - s[0] * e1[2]; r[2] = s[0] * e1[1] - s[1] * e1[0];
      float w = (d[0] * r[0] + d[1] * r[1] + d[2] * r[2]) * det; if (w < 0 || u + w > 1) continue; float z = (e2[0] * r[0] + e2[1] * r[1] + e2[2] * r[2]) * det; if (z < 1e-4f || z >= max) continue;
      float c = 1 - u - w; if (texel(c * v[q[0]].uv[0] + u * v[q[1]].uv[0] + w * v[q[2]].uv[0], c * v[q[0]].uv[1] + u * v[q[1]].uv[1] + w * v[q[2]].uv[1])[3] < 128) continue;
      best = ord[i]; max = z; *T = z; *U = u; *W = w; if (any) return best; } }
  return best; }
static float sky(const float* p, const float* n, int rays, float maxd) { float a[3] = { fabsf(n[2]) < .9f ? 0 : 1, 0, fabsf(n[2]) < .9f ? 1 : 0 }, x[3], y[3], sum = 0; x[0] = a[1] * n[2] - a[2] * n[1]; x[1] = a[2] * n[0] - a[0] * n[2]; x[2] = a[0] * n[1] - a[1] * n[0]; float l = 1 / sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]); for (int k = 0; k < 3; k++) x[k] *= l; y[0] = n[1] * x[2] - n[2] * x[1]; y[1] = n[2] * x[0] - n[0] * x[2]; y[2] = n[0] * x[1] - n[1] * x[0];
  float o[3], d[3], T, U, W; for (int k = 0; k < 3; k++) o[k] = p[k] + n[k] * .012f;
  for (int i = 0; i < rays; i++) { float r1 = (i + rnd()) / rays, f = 6.2831853f * rnd(), r = sqrtf(r1), z = sqrtf(1 - r1); for (int k = 0; k < 3; k++) d[k] = x[k] * r * cosf(f) + y[k] * r * sinf(f) + n[k] * z; T = maxd; int h = hit(o, d, maxd, &T, &U, &W, 1) >= 0; if (!h && d[2] < 0 && o[2] > 0 && -o[2] / d[2] < maxd) { h = 1; T = -o[2] / d[2]; } sum += h ? .55f * T / maxd : 1; }
  return sum / rays; }
static void* rd(const char* f, int* n) { FILE* h = fopen(f, "rb"); fseek(h, 0, 2); int s = ftell(h); rewind(h); void* p = malloc(s); fread(p, 1, s, h); fclose(h); if (n) *n = s; return p; }
int main(int c, char** g) { (void)c; int n; char* m = rd(g[2], 0); nv = ((int*)m)[0]; nt = ((int*)m)[1]; v = (V*)(m + 8); t = (void*)(m + 8 + nv * sizeof(V)); tex = rd(g[3], &n); TS = (int)(sqrt(n / 4) + .5); ord = malloc(4 * nt); cen = malloc(12 * nt); bv = malloc(sizeof(B) * 2 * nt + 100);
  for (int i = 0; i < nt; i++) { ord[i] = i; for (int k = 0; k < 3; k++) cen[i][k] = v[t[i][0]].p[k] + v[t[i][1]].p[k] + v[t[i][2]].p[k]; } build(0, nt);
  if (g[1][0] == 'b') { int S = atoi(g[5]), R = atoi(g[6]); float D = atof(g[7]); float* o = malloc(4 * S * S); for (int i = 0; i < S * S; i++) o[i] = -1;
    for (int i = 0; i < nt; i++) { V *a = v + t[i][0], *b = v + t[i][1], *e = v + t[i][2]; float X[3] = { a->l[0] * S, b->l[0] * S, e->l[0] * S }, Y[3] = { a->l[1] * S, b->l[1] * S, e->l[1] * S }; float det = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); if (fabsf(det) < 1e-9f) continue;
      int x0 = floorf(fminf(X[0], fminf(X[1], X[2])) - .6f), x1 = ceilf(fmaxf(X[0], fmaxf(X[1], X[2])) + .6f), y0 = floorf(fminf(Y[0], fminf(Y[1], Y[2])) - .6f), y1 = ceilf(fmaxf(Y[0], fmaxf(Y[1], Y[2])) + .6f);
      for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { if (x < 0 || y < 0 || x >= S || y >= S) continue; float px = x + .5f - X[0], py = y + .5f - Y[0], u = (px * (Y[2] - Y[0]) - py * (X[2] - X[0])) / det, w = (py * (X[1] - X[0]) - px * (Y[1] - Y[0])) / det; int in = u >= -1e-3f && w >= -1e-3f && u + w <= 1.001f; float* q = o + y * S + x; if (!in && *q > -1) continue;
        if (!in) { u = u < 0 ? 0 : u; w = w < 0 ? 0 : w; float s = u + w; if (s > 1) { u /= s; w /= s; } float ex = u * (X[1] - X[0]) + w * (X[2] - X[0]) - px, ey = u * (Y[1] - Y[0]) + w * (Y[2] - Y[0]) - py; if (ex * ex + ey * ey > 1.2f) continue; }
        float z = 1 - u - w, p[3], N[3], l = 0; for (int k = 0; k < 3; k++) { p[k] = z * a->p[k] + u * b->p[k] + w * e->p[k]; N[k] = z * a->n[k] + u * b->n[k] + w * e->n[k]; l += N[k] * N[k]; } l = 1 / sqrtf(l + 1e-12f); for (int k = 0; k < 3; k++) N[k] *= l; *q = sky(p, N, R, D); } }
    FILE* h = fopen(g[4], "wb"); fwrite(o, 4, S * S, h); fclose(h); return 0; }
  ao = rd(g[4], &n); LS = (int)(sqrt(n) + .5); int w = atoi(g[6]), H = atoi(g[7]); float yaw = atof(g[8]) * .0174533f, pit = atof(g[9]) * .0174533f, C[3] = { atof(g[10]), atof(g[11]), atof(g[12]) }, hh = atof(g[13]); int AA = atoi(g[14]);
  float f[3] = { -cosf(yaw) * cosf(pit), -sinf(yaw) * cosf(pit), -sinf(pit) }, r[3] = { -sinf(yaw), cosf(yaw), 0 }, u[3] = { -cosf(yaw) * sinf(pit), -sinf(yaw) * sinf(pit), cosf(pit) }; float sun[3] = { f[0] * -.45f + r[0] * -.75f, f[1] * -.45f + r[1] * -.75f, .95f }; float sl = 1 / sqrtf(sun[0] * sun[0] + sun[1] * sun[1] + sun[2] * sun[2]); for (int k = 0; k < 3; k++) sun[k] *= sl;
  unsigned char* o = malloc(4 * w * H); for (int y = 0; y < H; y++) for (int x = 0; x < w; x++) { float s[4] = { 0 }; for (int q = 0; q < AA * AA; q++) { float a = (x + (q % AA + .5f) / AA - w * .5f) / (H * .5f) * hh, b = -(y + (q / AA + .5f) / AA - H * .5f) / (H * .5f) * hh, p[3], T = 100, U, W; for (int k = 0; k < 3; k++) p[k] = C[k] + r[k] * a + u[k] * b - f[k] * 50; int i = hit(p, f, 200, &T, &U, &W, 0); if (i < 0) continue;
      V *A = v + t[i][0], *Bb = v + t[i][1], *E = v + t[i][2]; float z = 1 - U - W, N[3], P[3], O[3], l = 0; for (int k = 0; k < 3; k++) { N[k] = z * A->n[k] + U * Bb->n[k] + W * E->n[k]; l += N[k] * N[k]; } l = 1 / sqrtf(l + 1e-12f); for (int k = 0; k < 3; k++) { N[k] *= l; P[k] = p[k] + f[k] * T; O[k] = P[k] + N[k] * .015f; } float nl = N[0] * sun[0] + N[1] * sun[1] + N[2] * sun[2], a1, a2; if (nl < 0) nl = 0; else if (hit(O, sun, 60, &a1, &a2, &l, 1) >= 0) nl = 0;
      const unsigned char* tx = texel(z * A->uv[0] + U * Bb->uv[0] + W * E->uv[0], z * A->uv[1] + U * Bb->uv[1] + W * E->uv[1]); int lx = (z * A->l[0] + U * Bb->l[0] + W * E->l[0]) * LS, ly = (z * A->l[1] + U * Bb->l[1] + W * E->l[1]) * LS; lx = lx < 0 ? 0 : lx >= LS ? LS - 1 : lx; ly = ly < 0 ? 0 : ly >= LS ? LS - 1 : ly; float am = ao[ly * LS + lx] / 255.f;
      s[0] += tx[0] * (am * .62f + nl * .85f); s[1] += tx[1] * (am * .64f + nl * .80f); s[2] += tx[2] * (am * .70f + nl * .70f); s[3] += 255; }
    unsigned char* z = o + 4 * (y * w + x); float k = s[3] / 255; for (int j = 0; j < 3; j++) { float e = k ? s[j] / k : 0; z[j] = e > 255 ? 255 : e; } z[3] = s[3] / (AA * AA); }
  FILE* h = fopen(g[5], "wb"); fwrite(o, 4, w * H, h); fclose(h); return 0; }
