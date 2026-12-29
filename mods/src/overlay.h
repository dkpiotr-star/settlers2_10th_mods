// Drawing for mods: text and shapes are painted with GDI into a bitmap, copied to a texture and shown as quads.
// Licence: GPL-3.0-or-later
#pragma once
#include "s2mod.h"

typedef struct { float x, y, z, w; DWORD color; float u, v; } OvVertex;
typedef struct {
    HDC dc; HBITMAP bmp; DWORD* px; int w, h;           // bitmap
    IDirect3DTexture9* tex[2]; int cur; IDirect3DDevice9* dev;   // two textures: never lock the one being drawn
} OvSurface;
typedef struct { IDirect3DStateBlock9* sb; IDirect3DSurface9 *rt, *ds; D3DVIEWPORT9 vp; } OvState;

static inline int ovInit(OvSurface* s, int w, int h) {
    BITMAPINFO bi; memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    s->dc = CreateCompatibleDC(NULL);
    s->bmp = CreateDIBSection(s->dc, &bi, DIB_RGB_COLORS, (void**)&s->px, NULL, 0);
    if (!s->bmp) return 0;
    SelectObject(s->dc, s->bmp); SetBkMode(s->dc, TRANSPARENT);
    s->w = w; s->h = h;
    return 1;
}
// copies the top h lines; the texture is "managed", so it survives a device reset
static inline int ovUpload(OvSurface* s, IDirect3DDevice9* dev, int h) {
    if (s->dev != dev) { s->tex[0] = s->tex[1] = NULL; s->dev = dev; }
    int n = s->cur ^ 1; D3DLOCKED_RECT r; RECT area = { 0, 0, s->w, h < s->h ? h : s->h };
    if (!s->tex[n] && FAILED(IDirect3DDevice9_CreateTexture(dev, s->w, s->h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &s->tex[n], NULL))) { s->tex[n] = NULL; return 0; }
    GdiFlush();
    if (FAILED(IDirect3DTexture9_LockRect(s->tex[n], 0, &r, &area, 0))) return 0;
    for (int y = 0; y < area.bottom; y++) memcpy((u8*)r.pBits + y * r.Pitch, s->px + y * s->w, s->w * 4);
    IDirect3DTexture9_UnlockRect(s->tex[n], 0);
    s->cur = n;
    return 1;
}
static inline int ovBegin(IDirect3DDevice9* d, OvState* st) {
    IDirect3DSurface9* bb = NULL;
    memset(st, 0, sizeof(*st));
    if (FAILED(IDirect3DDevice9_CreateStateBlock(d, D3DSBT_ALL, &st->sb))) return 0;
    IDirect3DDevice9_GetViewport(d, &st->vp);
    IDirect3DDevice9_GetRenderTarget(d, 0, &st->rt);
    IDirect3DDevice9_GetDepthStencilSurface(d, &st->ds);
    if (SUCCEEDED(IDirect3DDevice9_GetBackBuffer(d, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
        IDirect3DDevice9_SetDepthStencilSurface(d, NULL);
        IDirect3DDevice9_SetRenderTarget(d, 0, bb);
        IDirect3DSurface9_Release(bb);
    }
    IDirect3DDevice9_SetVertexShader(d, NULL); IDirect3DDevice9_SetPixelShader(d, NULL);
    IDirect3DDevice9_SetFVF(d, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    static const DWORD rs[][2] = {
        { D3DRS_FILLMODE, D3DFILL_SOLID }, { D3DRS_SHADEMODE, D3DSHADE_GOURAUD }, { D3DRS_ZENABLE, 0 }, { D3DRS_ZWRITEENABLE, 0 },
        { D3DRS_ALPHATESTENABLE, 0 }, { D3DRS_CULLMODE, D3DCULL_NONE }, { D3DRS_ALPHABLENDENABLE, 1 }, { D3DRS_BLENDOP, D3DBLENDOP_ADD },
        { D3DRS_SRCBLEND, D3DBLEND_SRCALPHA }, { D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA }, { D3DRS_SEPARATEALPHABLENDENABLE, 0 },
        { D3DRS_SCISSORTESTENABLE, 0 }, { D3DRS_FOGENABLE, 0 }, { D3DRS_LIGHTING, 0 }, { D3DRS_STENCILENABLE, 0 }, { D3DRS_CLIPPLANEENABLE, 0 },
        { D3DRS_COLORWRITEENABLE, 15 }, { D3DRS_SRGBWRITEENABLE, 0 }, { D3DRS_SPECULARENABLE, 0 }, { D3DRS_WRAP0, 0 } };
    for (int i = 0; i < (int)(sizeof(rs) / 8); i++) IDirect3DDevice9_SetRenderState(d, rs[i][0], rs[i][1]);
    static const DWORD ts[][2] = {
        { D3DTSS_COLOROP, D3DTOP_MODULATE }, { D3DTSS_COLORARG1, D3DTA_TEXTURE }, { D3DTSS_COLORARG2, D3DTA_DIFFUSE },
        { D3DTSS_ALPHAOP, D3DTOP_MODULATE }, { D3DTSS_ALPHAARG1, D3DTA_TEXTURE }, { D3DTSS_ALPHAARG2, D3DTA_DIFFUSE },
        { D3DTSS_RESULTARG, D3DTA_CURRENT }, { D3DTSS_TEXCOORDINDEX, 0 }, { D3DTSS_TEXTURETRANSFORMFLAGS, 0 } };
    for (int i = 0; i < (int)(sizeof(ts) / 8); i++) IDirect3DDevice9_SetTextureStageState(d, 0, ts[i][0], ts[i][1]);
    IDirect3DDevice9_SetTextureStageState(d, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(d, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MIPFILTER, D3DTEXF_NONE); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_SRGBTEXTURE, 0);
    IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    return 1;
}
static inline void ovEnd(IDirect3DDevice9* d, OvState* st) {
    if (st->rt) { IDirect3DDevice9_SetRenderTarget(d, 0, st->rt); IDirect3DSurface9_Release(st->rt); }
    if (st->ds) { IDirect3DDevice9_SetDepthStencilSurface(d, st->ds); IDirect3DSurface9_Release(st->ds); }
    IDirect3DDevice9_SetViewport(d, &st->vp);
    if (st->sb) { IDirect3DStateBlock9_Apply(st->sb); IDirect3DStateBlock9_Release(st->sb); }
}
static inline void ovQuad(IDirect3DDevice9* d, OvSurface* s, float x, float y, float w, float h, int sx, int sy, int sw, int sh, DWORD color) {
    if (!s->tex[s->cur]) return;
    float u0 = (float)sx / s->w, v0 = (float)sy / s->h, u1 = (float)(sx + sw) / s->w, v1 = (float)(sy + sh) / s->h;
    x -= 0.5f; y -= 0.5f;
    OvVertex q[4] = { { x, y, 0, 1, color, u0, v0 }, { x + w, y, 0, 1, color, u1, v0 }, { x, y + h, 0, 1, color, u0, v1 }, { x + w, y + h, 0, 1, color, u1, v1 } };
    IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9*)s->tex[s->cur]);
    IDirect3DDevice9_DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 2, q, sizeof(OvVertex));
}
static inline HFONT ovFont(int px, int bold) {
    return CreateFontW(-px, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
}
static inline HFONT ovFontNamed(int px, int bold, const WCHAR* face) {
    return CreateFontW(-px, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face);
}
static inline void ovFill(HDC dc, int x, int y, int w, int h, COLORREF c) {
    RECT r = { x, y, x + w, y + h }; HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b);
}
static inline void ovFrame(HDC dc, int x, int y, int w, int h, COLORREF c) {
    RECT r = { x, y, x + w, y + h }; HBRUSH b = CreateSolidBrush(c); FrameRect(dc, &r, b); DeleteObject(b);
}
static inline void ovText(HDC dc, HFONT f, int x, int y, int w, int h, COLORREF c, UINT fmt, const WCHAR* t) {
    RECT r = { x, y, x + w, y + h }; SelectObject(dc, f); SetTextColor(dc, c); DrawTextW(dc, t, -1, &r, fmt | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
}
