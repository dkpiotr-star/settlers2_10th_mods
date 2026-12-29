// gr2make template.gr2 mesh.bin out.gr2 name U|L doorx doory doorz eex eey eez groundscale : a building for the game, written with the game's own granny2.dll (its path is in S2_GRANNY)
// mesh.bin: int points, int triangles, points of 60 bytes, triangles of 3 ints
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct T { unsigned type; const char* name; struct T* ref; int width; int extra[3]; unsigned ign; } T;
static const void* seen[40000]; static int ns; static char *DIF, *LIG, *MAX;
static int sizeOfT(T* t);
static int one(T* m) { switch (m->type) { case 1: return sizeOfT(m->ref); case 2: case 8: case 22: return 4; case 3: case 4: case 5: return 8; case 7: return 12; case 9: return 68; case 10: case 19: case 20: return 4; case 11: case 12: case 13: case 14: return 1; case 15: case 16: case 17: case 18: case 21: return 2; } return 0; }
static int sizeOfT(T* t) { int s = 0; for (; t && t->type; t++) s += one(t) * (t->width ? t->width : 1); return s; }
static void walk(T* t, char* p);
static void ref(T* t, char* p) { for (int i = 0; i < ns; i++) if (seen[i] == p) return; seen[ns++] = p; walk(t, p); }
static void walk(T* t, char* p) { for (; t && t->type; t++) for (int k = 0; k < (t->width ? t->width : 1); k++, p += one(t)) { int* q = (int*)p; switch (t->type) {
    case 1: walk(t->ref, p); break; case 2: if (q[0]) ref(t->ref, (char*)q[0]); break; case 3: if (q[0] < 500) for (int i = 0; i < q[0]; i++) walk(t->ref, (char*)q[1] + i * sizeOfT(t->ref)); break; case 4: for (int i = 0; i < q[0]; i++) ref(t->ref, ((char**)q[1])[i]); break; case 5: if (q[0] && q[1]) ref((T*)q[0], (char*)q[1]); break;
    case 8: if (q[0] && strstr((char*)q[0], "Watchtower01")) q[0] = (int)(strstr((char*)q[0], "_L.dds") ? LIG : strstr((char*)q[0], ".dds") ? DIF : MAX); break; } } }
int main(int c, char** v) { if (c < 13) return 2; HMODULE g = LoadLibraryA(getenv("S2_GRANNY") ? getenv("S2_GRANNY") : "granny2.dll");
    void* (__stdcall *rd)(const char*) = (void*)GetProcAddress(g, "_GrannyReadEntireFile@4"); int* (__stdcall *gi)(void*) = (void*)GetProcAddress(g, "_GrannyGetFileInfo@4"); T* ty = *(T**)GetProcAddress(g, "GrannyFileInfoType");
    void* (__stdcall *bg)(T*, void*, int, int) = (void*)GetProcAddress(g, "_GrannyBeginFileDataTreeWriting@16"); char (__stdcall *wr)(void*, unsigned, const char*, int) = (void*)GetProcAddress(g, "_GrannyWriteDataTreeToFile@16"); void (__stdcall *en)(void*) = (void*)GetProcAddress(g, "_GrannyEndFileDataTreeWriting@4");
    int* f = gi(rd(v[1])); FILE* h = fopen(v[2], "rb"); fseek(h, 0, 2); int n = ftell(h); rewind(h); int* m = malloc(n); fread(m, 1, n, h); fclose(h); int up = v[5][0] == 'U'; float d[7]; for (int i = 0; i < 7; i++) d[i] = atof(v[6 + i]);
    DIF = malloc(200); LIG = malloc(200); MAX = malloc(200); sprintf(DIF, "Z:\\S2C\\Development\\Data\\buildings\\%s.dds", v[4]); sprintf(LIG, "Z:\\S2C\\Development\\Data\\buildings\\%s_L.dds", v[4]); sprintf(MAX, "Z:\\gfx\\buildings\\%s.max", v[4]); walk(ty, (char*)f);
    int** vd = (int**)f[10]; int** tp = (int**)f[12]; int** ms = (int**)f[14]; vd[0][1] = m[0]; vd[0][2] = (int)(m + 2); tp[0][2] = 3 * m[1]; tp[0][3] = (int)((char*)(m + 2) + 60 * m[0]); ((int*)tp[0][1])[2] = m[1];
    char *root = up ? "ROOT" : "root", *door = up ? "DOOR" : "door", *ee = up ? "EE_DOOR" : "ee_door"; int** sk = (int**)f[8]; sk[0][0] = (int)root; char* b = (char*)sk[0][2]; int** md = (int**)f[16]; md[0][0] = (int)root;
    for (int i = 0; i < 3; i++) { char* e = b + 156 * i; *(char**)e = i == 0 ? root : i == 1 ? door : ee; if (i) for (int k = 0; k < 3; k++) { ((float*)(e + 12))[k] = d[3 * i - 3 + k]; ((float*)(e + 76))[12 + k] = -(d[k] + (i == 2 ? d[3 + k] : 0)); } }
    float* p = (float*)(m + 2); int* bb = (int*)ms[0][8]; for (int i = 0; i < 3; i++) { float* lo = (float*)(bb + 9 * i + 1); bb[9 * i] = (int)(i == 0 ? root : i == 1 ? door : ee); for (int k = 0; k < 3; k++) { lo[k] = 1e9; lo[k + 3] = -1e9; } }
    for (int i = 0; i < m[0]; i++) { float* q = p + 15 * i; int w = ((unsigned char*)q)[16]; float* lo = (float*)(bb + 9 * w + 1); for (int k = 0; k < 3; k++) { float x = q[k] - (w == 1 ? d[k] : 0); if (x < lo[k]) lo[k] = x; if (x > lo[k + 3]) lo[k + 3] = x; } } for (int k = 0; k < 6; k++) ((float*)(bb + 19))[k] = 0;
    float* gr = (float*)vd[1][2]; for (int i = 0; i < vd[1][1]; i++) { gr[13 * i] *= d[6]; gr[13 * i + 1] *= d[6]; } float* go = (float*)((int*)ms[1][8] + 1); for (int k = 0; k < 6; k++) go[k] *= d[6];
    void* w = bg(ty, f, 0, 0); int ok = wr(w, 0x80000013, v[3], 1); en(w); printf("%s: %s, %d points, %d triangles\n", v[3], ok ? "written" : "FAILED", m[0], m[1]); return !ok; }
