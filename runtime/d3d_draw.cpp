// Direct3D 11 on OpenGL ES 3.2, the half that runs on the GL thread.
// Pictures are stored with the top row first, as in Direct3D: everything is drawn upside down and turned over when shown.
#include "d3d_int.h"
#include "second.h"
#include <cmath>
#include "framegen.h"
#include "upscale.h"
#define BCDEC_IMPLEMENTATION
#include "../third_party/bcdec/bcdec.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <mutex>
#include <chrono>
#define X(P, n) PFNGL##P##PROC gl##n;
GLFN(X)
#undef X
PFNGLBUFFERSTORAGEEXTPROC glBufferStorageEXT;
PFNGLTEXTUREVIEWOESPROC glTextureViewOES;
GState G;
Tex* g_back;
int g_ubAlign = 256;
static bool g_bc, g_bc7, g_clamp;
static std::map<std::array<u32, 3>, GLuint> g_progs;
static std::map<std::vector<u64>, GLuint> g_fbs;
static GLuint g_prog, g_fb, g_tmpFb[2], g_unitTex[64], g_unitSmp[64], g_vao0, g_nearest;
static GLenum g_unitTgt[64];
static u32 g_errs, g_draws; static int g_tbAlign = 16;

void gl_check(const char* w) { for (GLenum e; (e = glGetError());) if (g_errs++ < 60) rlog("GL error %x in %s", e, w); }

Fmt fmtOf(u32 f) {
  auto F = [](GLenum i, GLenum fm, GLenum ty, int b) { Fmt r; r.in = i; r.fmt = fm; r.ty = ty; r.bpp = (u8)b; r.integer = fm == GL_RGBA_INTEGER || fm == GL_RG_INTEGER || fm == GL_RED_INTEGER; return r; };
  auto D = [&](GLenum i, GLenum fm, GLenum ty, int b, bool s) { Fmt r = F(i, fm, ty, b); r.depth = true; r.sten = s; return r; };
  auto B = [](GLenum i, int b) { Fmt r; r.in = i; r.bpp = (u8)b; r.block = 4; return r; };
  auto S = [&](GLenum i) { Fmt r = F(i, GL_RGBA, GL_UNSIGNED_BYTE, 4); r.swapRB = true; return r; };
  switch (f) {
    case 1: case 2: return F(GL_RGBA32F, GL_RGBA, GL_FLOAT, 16);
    case 3: return F(GL_RGBA32UI, GL_RGBA_INTEGER, GL_UNSIGNED_INT, 16);
    case 4: return F(GL_RGBA32I, GL_RGBA_INTEGER, GL_INT, 16);
    case 6: return F(GL_RGB32F, GL_RGB, GL_FLOAT, 12);
    case 9: case 10: return F(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, 8);
    case 11: return F(GL_RGBA16_EXT, GL_RGBA, GL_UNSIGNED_SHORT, 8);
    case 12: return F(GL_RGBA16UI, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, 8);
    case 13: return F(GL_RGBA16_SNORM_EXT, GL_RGBA, GL_SHORT, 8);
    case 14: return F(GL_RGBA16I, GL_RGBA_INTEGER, GL_SHORT, 8);
    case 15: case 16: return F(GL_RG32F, GL_RG, GL_FLOAT, 8);
    case 17: return F(GL_RG32UI, GL_RG_INTEGER, GL_UNSIGNED_INT, 8);
    case 18: return F(GL_RG32I, GL_RG_INTEGER, GL_INT, 8);
    case 19: case 20: case 21: case 22: return D(GL_DEPTH32F_STENCIL8, GL_DEPTH_STENCIL, GL_FLOAT_32_UNSIGNED_INT_24_8_REV, 8, true);
    case 23: case 24: return F(GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, 4);
    case 25: return F(GL_RGB10_A2UI, GL_RGBA_INTEGER, GL_UNSIGNED_INT_2_10_10_10_REV, 4);
    case 26: return F(GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV, 4);
    case 27: case 28: return F(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 4);
    case 29: return F(GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, 4);
    case 30: return F(GL_RGBA8UI, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, 4);
    case 31: return F(GL_RGBA8_SNORM, GL_RGBA, GL_BYTE, 4);
    case 32: return F(GL_RGBA8I, GL_RGBA_INTEGER, GL_BYTE, 4);
    case 33: case 34: return F(GL_RG16F, GL_RG, GL_HALF_FLOAT, 4);
    case 35: return F(GL_RG16_EXT, GL_RG, GL_UNSIGNED_SHORT, 4);
    case 36: return F(GL_RG16UI, GL_RG_INTEGER, GL_UNSIGNED_SHORT, 4);
    case 37: return F(GL_RG16_SNORM_EXT, GL_RG, GL_SHORT, 4);
    case 38: return F(GL_RG16I, GL_RG_INTEGER, GL_SHORT, 4);
    case 39: case 41: return F(GL_R32F, GL_RED, GL_FLOAT, 4);
    case 40: return D(GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, 4, false);
    case 42: return F(GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, 4);
    case 43: return F(GL_R32I, GL_RED_INTEGER, GL_INT, 4);
    case 44: case 45: case 46: case 47: return D(GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, 4, true);
    case 48: case 49: return F(GL_RG8, GL_RG, GL_UNSIGNED_BYTE, 2);
    case 50: return F(GL_RG8UI, GL_RG_INTEGER, GL_UNSIGNED_BYTE, 2);
    case 51: return F(GL_RG8_SNORM, GL_RG, GL_BYTE, 2);
    case 53: case 54: return F(GL_R16F, GL_RED, GL_HALF_FLOAT, 2);
    case 55: return D(GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, 2, false);
    case 56: return F(GL_R16_EXT, GL_RED, GL_UNSIGNED_SHORT, 2);
    case 57: return F(GL_R16UI, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 2);
    case 58: return F(GL_R16_SNORM_EXT, GL_RED, GL_SHORT, 2);
    case 59: return F(GL_R16I, GL_RED_INTEGER, GL_SHORT, 2);
    case 60: case 61: return F(GL_R8, GL_RED, GL_UNSIGNED_BYTE, 1);
    case 62: return F(GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, 1);
    case 63: return F(GL_R8_SNORM, GL_RED, GL_BYTE, 1);
    case 65: { Fmt r = F(GL_R8, GL_RED, GL_UNSIGNED_BYTE, 1); r.alpha = true; return r; }
    case 67: return F(GL_RGB9_E5, GL_RGB, GL_UNSIGNED_INT_5_9_9_9_REV, 4);
    case 70: case 71: return B(GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 8);
    case 72: return B(GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT, 8);
    case 73: case 74: return B(GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 16);
    case 75: return B(GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT, 16);
    case 76: case 77: return B(GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 16);
    case 78: return B(GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT, 16);
    case 79: case 80: return B(0x8DBB, 8);
    case 82: case 83: return B(0x8DBD, 16);
    case 85: return F(GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, 2);
    case 87: case 88: case 90: case 92: return S(GL_RGBA8);
    case 91: case 93: return S(GL_SRGB8_ALPHA8);
    case 95: return B(0x8E8F, 16);
    case 96: return B(0x8E8E, 16);
    case 97: case 98: return B(0x8E8C, 16);
    case 99: return B(0x8E8D, 16);
  }
  return {};
}
static bool s3(GLenum i) { return i == GL_COMPRESSED_RGBA_S3TC_DXT1_EXT || i == GL_COMPRESSED_RGBA_S3TC_DXT3_EXT || i == GL_COMPRESSED_RGBA_S3TC_DXT5_EXT; }
static bool s3s(GLenum i) { return i == GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT || i == GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT || i == GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT; }
static bool hdr(GLenum i) { return i == 0x8E8E || i == 0x8E8F; }
static bool soft(const Fmt& f) { return f.block && !(s3(f.in) || s3s(f.in) ? g_bc : g_bc7); }
static GLenum store(const Fmt& f) { return !soft(f) ? f.in : s3s(f.in) || f.in == 0x8E8D ? GL_SRGB8_ALPHA8 : hdr(f.in) ? GL_RGBA16F : GL_RGBA8; }

void makeBuf(Buf* b) {
  if (b->own) return;
  glGenBuffers(1, &b->own); glBindBuffer(GL_COPY_WRITE_BUFFER, b->own);
  glBufferData(GL_COPY_WRITE_BUFFER, b->size, nullptr, b->usage == 1 ? GL_STATIC_DRAW : GL_DYNAMIC_DRAW);
}
static void work(GLenum tg, GLuint t) { glActiveTexture(GL_TEXTURE0 + 40); glBindTexture(tg, t); }
static void alphaOnly(GLenum tg) { glTexParameteri(tg, GL_TEXTURE_SWIZZLE_A, GL_RED); glTexParameteri(tg, GL_TEXTURE_SWIZZLE_R, GL_ZERO); }
void makeTex(Tex* t) {
  if (t->id || t->usage == 3) return;
  GLenum in = store(t->f); if (!in) { rlog("no texture format for %u", t->fmt); in = GL_RGBA8; }
  t->ms = t->samples > 1;
  static const int most = [] { GLint a = 4, b = 4, c = 4; glGetIntegerv(GL_MAX_SAMPLES, &a); glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES, &b); glGetIntegerv(GL_MAX_DEPTH_TEXTURE_SAMPLES, &c); int m = std::min(a, std::min(b, c)); if (getenv("GL_PHONE")) m = std::min(m, 4); rlog("GL: up to %d samples (%d %d %d)", m, a, b, c); return m; }();
  static int seen; if (t->ms && !(seen >> t->samples & 1)) { seen |= 1 << (t->samples & 31); rlog("texture with %u samples, format %u", t->samples, t->fmt); }
  t->target = t->dim == 3 ? GL_TEXTURE_3D : t->cube ? GL_TEXTURE_CUBE_MAP : t->ms ? GL_TEXTURE_2D_MULTISAMPLE : t->layers > 1 ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;
  glGenTextures(1, &t->id); work(t->target, t->id);
  if (t->ms) glTexStorage2DMultisample(t->target, std::min<int>(t->samples, most), in, t->w, t->h, GL_TRUE);
  else if (t->dim == 3) glTexStorage3D(t->target, t->mips, in, t->w, t->h, t->d);
  else if (t->target == GL_TEXTURE_2D_ARRAY) glTexStorage3D(t->target, t->mips, in, t->w, t->h, t->layers);
  else glTexStorage2D(t->target, t->mips, in, t->w, t->h);
  if (t->f.alpha) alphaOnly(t->target);
  gl_check("texture");
}
// software decompression for GPUs without the PC formats: 4x4 blocks to RGBA8, or RGBA16F for the HDR format
static void unpackBlocks(GLenum in, u32 bs, std::vector<u8>& o, const u8* d, u32 rp, u32 w, u32 h) {
  u32 bw = (w + 3) / 4, bh = (h + 3) / 4, ps = hdr(in) ? 8 : 4, q = bw * 4 * ps;
  std::vector<u8> x((size_t)q * bh * 4); std::atomic<u32> row{0};
  auto part = [&] {
    for (u32 y; (y = row++) < bh;) for (u32 c = 0; c < bw; c++) {
      const u8* s = d + (size_t)y * rp + c * bs; u8* p = &x[(size_t)y * 4 * q + c * 4 * ps];
      if (hdr(in)) { u16 t[48]; bcdec_bc6h_half(s, t, 12, in == 0x8E8E); for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { u16 v[4] = {t[j * 12 + i * 3], t[j * 12 + i * 3 + 1], t[j * 12 + i * 3 + 2], 0x3c00}; memcpy(p + j * q + i * 8, v, 8); } }
      else if (in == GL_COMPRESSED_RGBA_S3TC_DXT1_EXT || in == GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT) bcdec_bc1(s, p, q);
      else if (in == GL_COMPRESSED_RGBA_S3TC_DXT3_EXT || in == GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT) bcdec_bc2(s, p, q);
      else if (s3(in) || s3s(in)) bcdec_bc3(s, p, q);
      else if (in == 0x8DBB || in == 0x8DBD) { u8 t[32]{}; int n = in == 0x8DBD ? 2 : 1; if (n == 2) bcdec_bc5(s, t, 8); else bcdec_bc4(s, t, 4); for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { u8 v[4] = {t[(j * 4 + i) * n], (u8)(n == 2 ? t[(j * 4 + i) * 2 + 1] : 0), 0, 255}; memcpy(p + j * q + i * 4, v, 4); } }
      else bcdec_bc7(s, p, q);
    }
  };
  std::vector<std::thread> th; if (bw * bh > 8192) for (int i = 0; i < 3; i++) th.emplace_back(part);
  part(); for (auto& k : th) k.join();
  o.resize((size_t)w * h * ps); for (u32 y = 0; y < h; y++) memcpy(&o[(size_t)y * w * ps], &x[(size_t)y * q], (size_t)w * ps);
}
void upload(Tex* t, u32 m, u32 layer, u32 x, u32 y, u32 z, u32 w, u32 h, u32 d, const u8* p, u32 rp, u32 sp) {
  if (t->lite) { static int k; if (k++ < 3) rlog("a picture kept in 16 bits is written by the processor"); return; }
  makeTex(t); if (!t->id || !p) return; g_pn.texB += sp * d;
  work(t->target, t->id); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  bool d3 = t->target == GL_TEXTURE_3D || t->target == GL_TEXTURE_2D_ARRAY; GLenum tg = t->cube ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + layer : t->target;
  for (u32 k = 0; k < d; k++) {
    const u8* s = p + (size_t)k * sp; u32 zo = t->dim == 3 ? z + k : layer; std::vector<u8> tmp;
    auto plain = [&](GLenum fm, GLenum ty, const void* q) { if (d3) glTexSubImage3D(tg, m, x, y, zo, w, h, 1, fm, ty, q); else glTexSubImage2D(tg, m, x, y, w, h, fm, ty, q); };
    if (t->f.block) {
      u32 bw = (w + 3) / 4 * t->f.bpp, bh = (h + 3) / 4;
      if (soft(t->f)) { unpackBlocks(t->f.in, t->f.bpp, tmp, s, rp, w, h); plain(GL_RGBA, hdr(t->f.in) ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE, tmp.data()); continue; }
      if (rp != bw) { tmp.resize((size_t)bw * bh); for (u32 r = 0; r < bh; r++) memcpy(&tmp[(size_t)r * bw], s + (size_t)r * rp, bw); s = tmp.data(); }
      if (d3) glCompressedTexSubImage3D(tg, m, x, y, zo, w, h, 1, t->f.in, bw * bh, s); else glCompressedTexSubImage2D(tg, m, x, y, w, h, t->f.in, bw * bh, s);
      continue;
    }
    u32 b = t->f.bpp, rl = b ? rp / b : w;
    if (t->f.swapRB || rl * b != rp) {
      tmp.resize((size_t)w * h * b);
      for (u32 r = 0; r < h; r++) { u8* q = &tmp[(size_t)r * w * b]; memcpy(q, s + (size_t)r * rp, (size_t)w * b); if (t->f.swapRB) for (u32 i = 0; i < w; i++) std::swap(q[i * 4], q[i * 4 + 2]); }
      s = tmp.data(); rl = w;
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rl); plain(t->f.fmt, t->f.ty, s); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  }
  gl_check("upload");
}

// Formats that leave the kind of colour open get the one they are first used with: some phone GPUs lose what is drawn through a GL view
static bool open(u32 f) { return f == 27 || f == 90 || f == 92; }
// A plain colour texture drawn to through an sRGB view is stored as sRGB too: Adreno draws through such a GL view without the sRGB step, which leaves the picture dark and too strong in colour
static void decide(Tex* t, const Fmt& f, bool known, bool rtSrgb = false) { if (!t->id && known && (open(t->fmt) || rtSrgb) && (f.in == GL_RGBA8 || f.in == GL_SRGB8_ALPHA8) && f.swapRB == t->f.swapRB) t->f = f; }

// The texture seen through a view: the texture itself, or a GL view of it when the format or range differs
static GLuint viewId(View* v, GLenum& tg) {
  Tex* t = v->t; if (!t) return 0;
  decide(t, v->f, !open(v->fmt), v->kind == K_RTV && ((t->fmt == 28 && v->fmt == 29) || (t->fmt == 87 && v->fmt == 91))); makeTex(t); tg = t->target; bool sten = v->kind == K_SRV && (v->fmt == 47 || v->fmt == 22) && t->f.sten;  // the stencil half of a depth picture
  if (!v->made) {
    v->made = true; bool srv = v->kind == K_SRV; GLenum in = store(v->f), own = store(t->f);
    bool fm = in && in != own && !t->f.depth; GLenum vt = t->target; u32 m0 = 0, mn = t->mips, l0 = 0, ln = t->cube ? 6 : t->layers; bool need = fm;
    if (srv && !t->ms) {
      vt = v->vd == 5 ? GL_TEXTURE_2D_ARRAY : v->vd == 9 ? GL_TEXTURE_CUBE_MAP : v->vd == 8 ? GL_TEXTURE_3D : GL_TEXTURE_2D;
      m0 = v->mip; mn = std::min(v->nm, t->mips - v->mip); l0 = v->first; ln = vt == GL_TEXTURE_CUBE_MAP ? 6 : vt == GL_TEXTURE_2D || vt == GL_TEXTURE_3D ? 1 : std::min(v->n, t->layers - v->first);
      need = fm || vt != t->target || m0 || mn < t->mips || l0 || (vt == GL_TEXTURE_2D_ARRAY && ln < t->layers) || sten;
    }
    if (need && t->ms) { static int c; if (c++ < 5) rlog("multisampled texture %u needs a view as %u", t->fmt, v->fmt); }
    if (need && glTextureViewOES) {
      glGenTextures(1, &v->view); glTextureViewOES(v->view, vt, t->id, fm ? in : own, m0, mn, l0, ln); v->viewTarget = vt;
      if (glGetError()) { static int k; if (k++ < 20) rlog("texture view failed: format %u as %u, kind %u", t->fmt, v->fmt, v->vd); glDeleteTextures(1, &v->view); v->view = 0; }
      else if (v->f.alpha) { work(vt, v->view); alphaOnly(vt); }
      else if (sten) { work(vt, v->view); glTexParameteri(vt, GL_DEPTH_STENCIL_TEXTURE_MODE, GL_STENCIL_INDEX); glTexParameteri(vt, GL_TEXTURE_SWIZZLE_G, GL_RED); glTexParameteri(vt, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(vt, GL_TEXTURE_MAG_FILTER, GL_NEAREST); gl_check("stencil view"); }
    }
  }
  if (v->view) { tg = v->viewTarget; return v->view; }
  return t->id;
}
static void attach(GLenum at, View* v) {
  GLenum tg = 0; GLuint id = viewId(v, tg);
  if (tg == GL_TEXTURE_2D || tg == GL_TEXTURE_2D_MULTISAMPLE) glFramebufferTexture2D(GL_FRAMEBUFFER, at, tg, id, v->mip);
  else if (tg == GL_TEXTURE_CUBE_MAP) glFramebufferTexture2D(GL_FRAMEBUFFER, at, GL_TEXTURE_CUBE_MAP_POSITIVE_X + v->first, id, v->mip);
  else glFramebufferTextureLayer(GL_FRAMEBUFFER, at, id, v->mip, v->first);
}
static void bindFb(GLuint f) { if (g_fb != f) { glBindFramebuffer(GL_FRAMEBUFFER, f); g_fb = f; } }
// ---- The game draws its 3D picture in the size chosen in the settings, copies it to the back buffer in one draw, and draws the menus and texts over it there. These go
// to a layer of their own in the size of the screen instead: they stay sharp, and the 3D picture can be made larger or used for frames in between without them.
static struct { GLuint t = 0, d = 0, f = 0; int w = 0, h = 0, x = 0, y = 0, ww = 0, wh = 0; bool on = false, used = false, scene = false, now = false; float k = 1, ky = 1; View* ds = nullptr; } L;
static void screenRect() { int w = 0, h = 0; glh_size(w, h); L.ww = w; L.wh = h; if (w <= 0 || h <= 0) return; int bw = g_back->w, bh = g_back->h, dw = w, dh = (int)((i64)w * bh / bw); if (dh > h || h - dh < 3) dh = h, dw = std::min(w, (int)((i64)h * bw / bh + 2)); if (w - dw < 3) dw = w; L.x = (w - dw) / 2; L.y = (h - dh) / 2;
  if (L.t && L.w == dw && L.h == dh) return; if (L.t) glDeleteTextures(1, &L.t), glDeleteTextures(1, &L.d); if (!L.f) glGenFramebuffers(1, &L.f); GLuint t[2]; glGenTextures(2, t); L.t = t[0]; L.d = t[1]; L.w = dw; L.h = dh; work(GL_TEXTURE_2D, L.t); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, dw, dh); work(GL_TEXTURE_2D, L.d); glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH24_STENCIL8, dw, dh);
  bindFb(L.f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, L.t, 0); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, L.d, 0); const GLenum one = GL_COLOR_ATTACHMENT0; glDrawBuffers(1, &one); rlog("layer for menus and texts: %dx%d over %dx%d", dw, dh, bw, bh); gl_check("layer"); }
static void layerStart() { if (!L.ww) screenRect(); if (!L.t) return; L.on = L.used = true; L.k = (float)L.w / g_back->w; L.ky = (float)L.h / g_back->h; bindFb(L.f); glDisable(GL_SCISSOR_TEST); glDepthMask(1); glStencilMask(255); glColorMaski(0, 1, 1, 1, 1); const float z[4] = {0, 0, 0, 0}; glClearBufferfv(GL_COLOR, 0, z); glClearBufferfi(GL_DEPTH_STENCIL, 0, 1, 0); G.dirty |= D_FB | D_BLEND | D_RAST | D_DEPTH; }
// Frame generation needs the camera of each frame: it is read from what the game gives its shaders
static bool isBackTex(Tex* t) { return t && t == g_back; }
static struct { bool on = false; FgCam cam{}; Tex* depth = nullptr; u64 n = 0; } J;
bool mat_invert(const double* m, double* o) {
  double a[4][8]; for (int i = 0; i < 4; i++) for (int j = 0; j < 8; j++) a[i][j] = j < 4 ? m[i * 4 + j] : j - 4 == i;
  for (int i = 0; i < 4; i++) { int p = i; for (int r = i + 1; r < 4; r++) if (std::fabs(a[r][i]) > std::fabs(a[p][i])) p = r; if (std::fabs(a[p][i]) < 1e-12) return false; if (p != i) std::swap_ranges(a[i], a[i] + 8, a[p]); double d = a[i][i]; for (double& v : a[i]) v /= d; for (int r = 0; r < 4; r++) if (r != i) { double k = a[r][i]; for (int c = 0; c < 8; c++) a[r][c] -= k * a[i][c]; } }
  for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) o[i * 4 + j] = a[i][j + 4]; return true;
}
// ---- Test aid (PERF=1): what one frame in 120 is made of, pass by pass, with the graphics chip's time
extern u32 g_no[16]; PerfN g_pn; static bool g_perf; static u32 g_cut;
namespace perf {
struct Pass { std::string n; u32 draws = 0, prog = 0, cb = 0, tex = 0; u64 tri = 0, inst = 0; GLuint q = 0; double cpu = 0; std::map<std::string, std::pair<u32, u64>> sh; }; static std::vector<Pass> P; static bool rec, open_; static int fr; static std::chrono::steady_clock::time_point t0;
static void (GL_APIENTRYP q64)(GLuint, GLenum, GLuint64*);
static void end() { if (!open_) return; glEndQuery(0x88BF); P.back().cpu = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); open_ = false; }
static void begin(const std::string& n) { if (!rec) return; end(); P.emplace_back(); P.back().n = n; glGenQueries(1, &P.back().q); glBeginQuery(0x88BF, P.back().q); open_ = true; t0 = std::chrono::steady_clock::now(); }
static std::string name() { std::string s; char t[80]; int n = 0; for (auto* r : G.rt) if (r && r->t) { snprintf(t, 80, " C%dx%d f%u s%u", (int)Tex::lv(r->t->w, r->mip), (int)Tex::lv(r->t->h, r->mip), r->fmt, r->t->samples); s += t; n++; } if (G.ds && G.ds->t) { snprintf(t, 80, " D%dx%d s%u l%u", G.ds->t->w, G.ds->t->h, G.ds->t->samples, G.ds->first); s += t; } return s; }
static void draw(u32 n, u32 inst) { if (!rec) return; if (P.empty()) begin("?"); auto& p = P.back(); p.draws++; u64 t = (u64)(G.topo == 5 ? n - 2 : n / 3) * inst; p.tri += t; p.inst += inst; auto& q = p.sh[(G.vs ? G.vs->s.tag.substr(0, 6) : "-") + "/" + (G.ps ? G.ps->s.tag.substr(0, 6) : "-")]; q.first++; q.second += t; }
static void frame() {
  if (!g_perf) return; if (rec) { end(); rec = false; double all = 0, cpu = 0; u32 dr = 0; u64 tr = 0; rlog("PERF frame: %zu passes", P.size()); { std::string w; for (u32& n : g_no) { w += " " + std::to_string(n); n = 0; } rlog("PERF left out %u, not:%s", g_cut, w.c_str()); }
    for (auto& p : P) { GLuint64 v = 0; if (q64) q64(p.q, GL_QUERY_RESULT, &v); double ms = v / 1e6; all += ms; cpu += p.cpu; dr += p.draws; tr += p.tri; if (p.draws) { rlog("PERF %7.3f gpu %7.3f cpu %5u draws %8llu tri %6llu inst %s", ms, p.cpu, p.draws, (unsigned long long)p.tri, (unsigned long long)p.inst, p.n.c_str()); if (getenv("PERF")[0] == '2') for (auto& s : p.sh) rlog("PERF        %s %u %llu", s.first.c_str(), s.second.first, (unsigned long long)s.second.second); } glDeleteQueries(1, &p.q); }
    rlog("PERF total %.2f gpu %.2f cpu %u draws %llu tri; alloc %u (%u KB) upload %u KB sub %u (%u KB) wait game %.2f gl idle %.2f", all, cpu, dr, (unsigned long long)tr, g_pn.allocs.load(), g_pn.allocB.load() / 1024, g_pn.texB.load() / 1024, g_pn.subs.load(), g_pn.subB.load() / 1024, g_pn.waitUs.load() / 1000.0, g_pn.idleUs.load() / 1000.0); P.clear(); }
  g_cut = 0; if (++fr % 120 == 0) { rec = true; memset(g_no, 0, sizeof g_no); } g_pn.allocs = 0; g_pn.allocB = 0; g_pn.texB = 0; g_pn.subs = 0; g_pn.subB = 0; g_pn.waitUs = 0; g_pn.idleUs = 0;
}
}
static void cameraDraw() {
  if (!J.on) return; Shd* s = G.gs && G.gs->s.mat.slot >= 0 ? G.gs : G.vs; if (!s || s->s.mat.slot < 0) { if (!G.gs || G.gs->s.mat.slot < 0) return; }
  Tex* r = G.rt[0] ? G.rt[0]->t : nullptr; Tex* z = G.ds ? G.ds->t : nullptr; bool scene = (r || z) && !L.now && !isBackTex(r) && (r ? r : z)->w == g_back->w && (r ? r : z)->h == g_back->h;
  if (!scene || J.cam.ok || !z || !G.dss || !G.dss->d.en || !G.dss->d.wr) return;
  auto& m = s->s.mat; Buf* b = G.cb[s->s.stage][m.slot & 15]; if (!b || !b->gcur.pg || (m.vp < 0 && m.w < 0)) return; const float* c = (const float*)b->gcur.ptr(); double v[16];
  if (m.vp >= 0) { if (m.vp + 64u > b->size) return; for (int i = 0; i < 16; i++) v[i] = c[m.vp / 4 + i]; }
  else { if (std::max(m.w, m.wvp) + 64u > b->size) return; double w[16], iw[16], p[16]; for (int i = 0; i < 16; i++) w[i] = c[m.w / 4 + i], p[i] = c[m.wvp / 4 + i]; if (!mat_invert(w, iw)) return; static const bool col = false; for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { v[i * 4 + j] = 0; for (int k = 0; k < 4; k++) v[i * 4 + j] += col ? p[i * 4 + k] * iw[k * 4 + j] : iw[i * 4 + k] * p[k * 4 + j]; } }
  if (getenv("CAMLOG") && J.n % 120 == 0) { rlog("camera from %s, offset %d %d %d", s->s.tag.c_str(), m.vp, m.w, m.wvp); for (int i = 0; i < 4; i++) rlog("  %12.5f %12.5f %12.5f %12.5f", v[i * 4], v[i * 4 + 1], v[i * 4 + 2], v[i * 4 + 3]); }
  for (int i = 0; i < 16; i++) J.cam.vp[i] = (float)v[i % 4 * 4 + i / 4];  // turned: the game multiplies the other way round
  J.cam.ok = true; J.depth = z;
}
static bool isBack(View* v) { return v && v->t && v->t == g_back; }
// The one draw that brings the 3D picture: a plain quad with a picture of the same size in a finer format
static bool isScene(u32 n) { if (n != 4 || (G.bl && G.bl->rt[0].en) || !G.ps || G.ps->s.tex.empty()) return false; View* v = G.srv[0][G.ps->s.tex[0].t & 31]; Tex* t = v ? v->t : nullptr; return t && t->w == g_back->w && t->h == g_back->h && t->f.ty != GL_UNSIGNED_BYTE && !t->f.depth; }
static void layerPick(u32 n) {
  static const bool off = getenv("NOLAYER") != nullptr; bool b = !off && isBack(G.rt[0]), now = false;
  if (b) { if (isScene(n)) { L.on = L.used = false; L.scene = true; } else { if (!L.on) layerStart(); now = L.on; L.ds = G.ds; } }
  if (now != L.now) { L.now = now; G.dirty |= D_FB | D_BLEND | D_VP | D_RAST; }
}
static void useFb(View* const* rt, int n, View* ds) {
  while (n && !rt[n - 1]) n--;
  std::vector<u64> k; for (int i = 0; i < n; i++) k.push_back((u64)rt[i]); k.push_back(~0ull); k.push_back((u64)ds);
  auto it = g_fbs.find(k); if (it != g_fbs.end()) { bindFb(it->second); return; }
  GLuint f; glGenFramebuffers(1, &f); bindFb(f); GLenum db[8] = {GL_NONE};
  for (int i = 0; i < n; i++) { db[i] = rt[i] ? GL_COLOR_ATTACHMENT0 + i : GL_NONE; if (rt[i]) attach(GL_COLOR_ATTACHMENT0 + i, rt[i]); }
  glDrawBuffers(std::max(1, n), db); if (!n && !ds) { glFramebufferParameteri(GL_FRAMEBUFFER, GL_FRAMEBUFFER_DEFAULT_WIDTH, 4096); glFramebufferParameteri(GL_FRAMEBUFFER, GL_FRAMEBUFFER_DEFAULT_HEIGHT, 4096); }
  if (ds && ds->t) attach(ds->t->f.sten ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, ds);
  GLenum s = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if (s != GL_FRAMEBUFFER_COMPLETE) rlog("framebuffer %x: colors %d format %u depth %u", s, n, n && rt[0] ? rt[0]->fmt : 0, ds ? ds->fmt : 0);
  gl_check("framebuffer"); g_fbs[k] = f;
}
static void dropFbs(View* v) {
  for (auto it = g_fbs.begin(); it != g_fbs.end();) {
    if (std::find(it->first.begin(), it->first.end(), (u64)v) == it->first.end()) { ++it; continue; }
    if (g_fb == it->second) { glBindFramebuffer(GL_FRAMEBUFFER, 0); g_fb = 0; G.dirty |= D_FB; }
    glDeleteFramebuffers(1, &it->second); it = g_fbs.erase(it);
  }
}
// Clears wait for the drawing they belong to: a phone GPU then starts with empty tiles instead of writing the empty picture out and reading it back in
struct Clr { View* v; bool ds; u32 fl, s; float c[4]; }; static std::vector<Clr> g_clr; static GLuint g_vao = ~0u, g_ib0 = 0; static u32 g_bufGen = 0; static struct { GLuint id; u32 o, n; } g_ub[64];
static void drawTo() { if (L.now) bindFb(L.f); else useFb(G.rt, 8, G.ds); }
static void clearNow(const Clr& k, int at) {
  if (!k.ds) { glColorMaski(at, 1, 1, 1, 1); glClearBufferfv(GL_COLOR, at, k.c); return; }
  glDepthMask(1); glStencilMask(255); GLint si = (GLint)k.s; float d = k.c[0]; bool st = k.v->t->f.sten && k.fl & 2; if (k.fl & 1 && st) glClearBufferfi(GL_DEPTH_STENCIL, 0, d, si); else if (k.fl & 1) glClearBufferfv(GL_DEPTH, 0, &d); else if (st) glClearBufferiv(GL_STENCIL, 0, &si);
}
static void settle(bool forDraw) {
  if (g_clr.empty()) return; std::vector<Clr> k; k.swap(g_clr); glDisable(GL_SCISSOR_TEST); G.dirty |= D_FB | D_BLEND | D_RAST | D_DEPTH;
  auto at = [&](const Clr& c) { if (!forDraw || L.now) return -1; if (c.ds) return c.v == G.ds ? 0 : -1; for (int i = 0; i < 8; i++) if (G.rt[i] == c.v) return i; return -1; };
  for (auto& c : k) if (at(c) < 0) { if (c.ds) useFb(nullptr, 0, c.v); else useFb(&c.v, 1, nullptr); clearNow(c, 0); }
  for (auto& c : k) if (int i = at(c); i >= 0) { drawTo(); clearNow(c, i); }
  gl_check("clear");
}
static void later(Clr c) { for (auto it = g_clr.begin(); it != g_clr.end(); ++it) if (it->v == c.v) { if (c.ds) { if (!(c.fl & 1)) c.c[0] = it->c[0]; if (!(c.fl & 2)) c.s = it->s; c.fl |= it->fl; } g_clr.erase(it); break; } g_clr.push_back(c); G.dirty |= D_FB; }
static GLuint compile(GLenum t, const std::string& s) {
  GLuint id = glCreateShader(t); const char* p = s.c_str(); glShaderSource(id, 1, &p, nullptr); glCompileShader(id);
  GLint ok = 0; glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
  if (!ok) { char b[2000]; GLsizei n = 0; glGetShaderInfoLog(id, 2000, &n, b); rlog("shader failed: %.*s", n, b); static int k; if (k++ < 3) rlog("%s", p); }
  return id;
}
// ---- finished programs, kept in a file from one start to the next. The file belongs to one graphics driver; each program in it is found by its source text, so it
// also stays good through an update that leaves the shaders as they are.
std::string host_shader_file(); std::atomic<int> g_shDone{0}, g_shAll{0};
using Key = std::array<u64, 2>; struct Rec { Key k; u64 sum; u32 fmt, len; }; struct Place { long at; u32 fmt, len; u64 sum; };
static std::map<Key, Place> g_kept; static FILE* g_keep; static PFNGLGETPROGRAMBINARYPROC getBin; static PFNGLPROGRAMBINARYPROC setBin; static PFNGLPROGRAMPARAMETERIPROC progPar;
static Key keyOf(std::initializer_list<const std::string*> l) { Key k{14695981039346656037ull, 0x9ae16a3b2f90404full}; for (auto* s : l) { for (u8 c : *s) { k[0] = (k[0] ^ c) * 1099511628211ull; k[1] = (k[1] + c) * 0xc6a4a7935bd1e995ull; k[1] ^= k[1] >> 29; } k[0] = (k[0] ^ 256) * 1099511628211ull; k[1] += 257; } return k; }
static u64 sumOf(const std::vector<u8>& d) { u64 h = d.size(); size_t i = 0; for (; i + 8 <= d.size(); i += 8) { u64 x; memcpy(&x, &d[i], 8); h = (h ^ x) * 0x100000001b3ull; h ^= h >> 31; } for (; i < d.size(); i++) h = (h ^ d[i]) * 0x100000001b3ull; return h; }
static void keepOpen() {
  static bool once; if (once) return; once = true; std::string p = host_shader_file(); GLint n = 0; glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &n); if (p.empty() || n < 1) return;
  getBin = (PFNGLGETPROGRAMBINARYPROC)glh_proc("glGetProgramBinary"); setBin = (PFNGLPROGRAMBINARYPROC)glh_proc("glProgramBinary"); progPar = (PFNGLPROGRAMPARAMETERIPROC)glh_proc("glProgramParameteri"); if (!getBin || !setBin || !progPar) return;
  std::string a = (const char*)glGetString(GL_RENDERER), b = (const char*)glGetString(GL_VERSION); Key me = keyOf({&a, &b}), was{}; long end = 16;
  if ((g_keep = fopen(p.c_str(), "r+b"))) {
    fseek(g_keep, 0, SEEK_END); long size = ftell(g_keep); fseek(g_keep, 0, SEEK_SET); Rec r;
    if (fread(&was, 16, 1, g_keep) == 1 && was == me) while (fread(&r, sizeof r, 1, g_keep) == 1 && r.len < (64u << 20) && end + (long)(sizeof r + r.len) <= size) { g_kept[r.k] = {end + (long)sizeof r, r.fmt, r.len, r.sum}; end += (long)(sizeof r + r.len); if (fseek(g_keep, end, SEEK_SET)) break; }
    else { fclose(g_keep); g_keep = nullptr; }
  }
  if (!g_keep && (g_keep = fopen(p.c_str(), "w+b"))) { fwrite(&me, 16, 1, g_keep); fflush(g_keep); }
  rlog("kept shader programs: %u, %ld kB", (u32)g_kept.size(), end >> 10); if (g_keep) fseek(g_keep, end, SEEK_SET);
}
static long g_keepEnd() { long e = 16; for (auto& k : g_kept) e = std::max(e, k.second.at + (long)k.second.len); return e; }
static GLuint newProg() { keepOpen(); GLuint g = glCreateProgram(); if (progPar) progPar(g, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE); return g; }
static GLuint fromKept(const Key& k) {
  keepOpen(); auto it = g_kept.find(k); if (it == g_kept.end() || !g_keep || !it->second.len) return 0; std::vector<u8> d(it->second.len); GLint ok = 0; GLuint g = 0;
  if (!fseek(g_keep, it->second.at, SEEK_SET) && fread(d.data(), 1, d.size(), g_keep) == d.size() && sumOf(d) == it->second.sum) { g = glCreateProgram(); setBin(g, it->second.fmt, d.data(), (GLsizei)d.size()); glGetProgramiv(g, GL_LINK_STATUS, &ok); }
  while (glGetError()) {} if (ok) return g; if (g) glDeleteProgram(g); it->second.sum = ~it->second.sum; return 0;  // made anew, and that one is added
}
static void keepProg(const Key& k, GLuint g) {  // 0: these two do not belong together, which is kept too (without data), so that it is not tried at every start
  if (!g_keep) return; GLint n = 0; std::vector<u8> d; GLsizei got = 0; GLenum f = 0; if (g) { glGetProgramiv(g, GL_PROGRAM_BINARY_LENGTH, &n); if (n < 1) return; d.resize((size_t)n); getBin(g, n, &got, &f, d.data()); if (glGetError() || got < 1) return; d.resize((size_t)got); }
  long at = g_keepEnd(); Rec r{k, sumOf(d), f, (u32)got}; if (fseek(g_keep, at, SEEK_SET) || fwrite(&r, sizeof r, 1, g_keep) != 1 || fwrite(d.data(), 1, d.size(), g_keep) != d.size() || fflush(g_keep)) { rlog("no room to keep shader programs"); fclose(g_keep); g_keep = nullptr; return; }
  g_kept[k] = {at + (long)sizeof r, f, r.len, r.sum};
}
GLuint prog_new() { return newProg(); }
GLuint prog_from(const std::string& s) { return fromKept(keyOf({&s})); }
void prog_keep(const std::string& s, GLuint g) { keepProg(keyOf({&s}), g); }

// The game makes nearly all of its shaders in one go while it starts, each vertex shader next to the pixel shader it is drawn with. Programs are made from all these pairs
// before the first picture, so that none has to be made in the middle of playing. Programs with the same source are one.
static const std::string NONE = "#version 320 es\nprecision highp float;\nvoid main() {}\n";
static std::map<Key, GLuint> g_ready;
static std::string behindGs(const DxShader& p) { std::string s = p.glsl, d; for (int r : p.linked) d += "#define p" + std::to_string(r) + " q" + std::to_string(r) + "\n"; size_t at = s.find("//varyings\n"); if (at != std::string::npos) s.replace(at, 11, d); return s; }
static GLuint link(GLuint v, GLuint f, GLuint ge) {
  GLuint g = newProg(); glAttachShader(g, v); glAttachShader(g, f); if (ge) glAttachShader(g, ge); glLinkProgram(g); GLint ok = 0; glGetProgramiv(g, GL_LINK_STATUS, &ok);
  if (!ok) { char b[2000]; GLsizei n = 0; glGetProgramInfoLog(g, 2000, &n, b); rlog("link failed: %.*s", n, b); glDeleteProgram(g); return 0; }
  static auto off = (PFNGLDETACHSHADERPROC)glh_proc("glDetachShader"); if (off) { off(g, v); off(g, f); if (ge) off(g, ge); } return g;
}
static std::mutex g_madeM; static std::vector<Made> g_made;
void shader_made(int k, const DxShader& s) { return; if (s.glsl.empty() || !s.err.empty() || (k != K_VS && k != K_PS && k != K_GS)) return; std::lock_guard<std::mutex> l(g_madeM); g_made.push_back({k, s.glsl, k == K_PS ? behindGs(s) : ""}); }
std::vector<Made> shaders_made() { std::lock_guard<std::mutex> l(g_madeM); std::vector<Made> r; r.swap(g_made); return r; }
void shaders_prepare(const std::vector<Made>& m) {
  struct Job { Key k; const std::string *v, *p, *g; }; std::vector<Job> todo; std::set<Key> seen; auto t0 = std::chrono::steady_clock::now(); int had = 0; keepOpen();
  for (size_t i = 0; i < m.size();) {
    const Made *v = nullptr, *p = nullptr, *g = nullptr; size_t j = i; for (; j < m.size() && !(v && p); j++) { const Made*& x = m[j].k == K_VS ? v : m[j].k == K_PS ? p : g; if (x) break; x = &m[j]; }
    if (!v || !p) { i = std::max(j, i + 1); continue; } if (!g && j < m.size() && m[j].k == K_GS) g = &m[j++]; i = j;
    const std::string* ps = g ? &p->behind : &p->glsl; Job b{g ? keyOf({&v->glsl, ps, &g->glsl}) : keyOf({&v->glsl, ps}), &v->glsl, ps, g ? &g->glsl : nullptr}; if (!seen.insert(b.k).second || g_ready.count(b.k)) continue;
    if (auto z = g_kept.find(b.k); z != g_kept.end() && !z->second.len) continue;
    if (GLuint q = fromKept(b.k)) { g_ready[b.k] = q; had++; } else todo.push_back(b);
  }
  g_shDone = 0; g_shAll = (int)todo.size(); std::map<const std::string, GLuint> sh; auto get = [&](GLenum t, const std::string& s) { GLuint& x = sh[s]; if (!x) x = compile(t, s); return x; };
  for (auto& b : todo) { GLuint q = link(get(GL_VERTEX_SHADER, *b.v), get(GL_FRAGMENT_SHADER, *b.p), b.g ? get(GL_GEOMETRY_SHADER, *b.g) : 0); g_ready[b.k] = q; keepProg(b.k, q); g_shDone++; }
  for (auto& s : sh) glDeleteShader(s.second); while (glGetError()) {}
  rlog("shaders: %d programs kept from before, %u made, %.1f s", had, (u32)todo.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
}
// D3D links the two stages by semantic name, GL by location (= register here). Where the vertex shader keeps a semantic in another register, the pixel
// shader's input moves there; an input the vertex shader does not write at all becomes zero, as it is undefined in D3D anyway.
static std::string matchPs(const DxShader& vs, const DxShader& ps) {
  auto up = [](std::string x) { for (auto& c : x) c = (char)toupper((unsigned char)c); return x; }; std::string g = ps.glsl; bool changed = false;
  std::map<u32, const DxSig*> first; for (auto& i : ps.in) if (!first.count(i.reg)) first[i.reg] = &i;
  for (auto& f : first) {
    const DxSig& i = *f.second; std::string n = up(i.name); if (n.rfind("SV_", 0) == 0) continue; int to = -1;
    for (auto& o : vs.out) if (o.index == i.index && up(o.name) == n) { to = (int)o.reg; break; } if (to == (int)i.reg) continue;
    for (const char* fl : {"", "flat "}) for (const char* ty : {"vec4", "uvec4"}) {
      char b[160]; snprintf(b, sizeof b, "layout(location = %u) %sin highp %s p%u;\n", i.reg, fl, ty, i.reg); size_t at = g.find(b); if (at == std::string::npos) continue;
      char e[160]; if (to >= 0) snprintf(e, sizeof e, "layout(location = %d) %sin highp %s p%u;\n", to, fl, ty, i.reg); else snprintf(e, sizeof e, "highp %s p%u = %s(0);\n", ty, i.reg, ty);
      g.replace(at, strlen(b), e); changed = true;
    }
  }
  if (changed) { static int k; if (k++ < 10) rlog("pixel shader %s: inputs moved to match vertex shader %s", ps.tag.c_str(), vs.tag.c_str()); }
  return g;
}
static GLuint progOf(Shd* v, Shd* p, Shd* ge) {
  std::array<u32, 3> k{v->serial, p ? p->serial : 0u, ge ? ge->serial : 0u}; auto it = g_progs.find(k); if (it != g_progs.end()) return it->second;
#ifdef _WIN32
  if (const char* d = getenv("GLSLDUMP")) for (Shd* s : {v, p, ge}) if (s) if (FILE* o = fopen((std::string(d) + "/" + s->s.tag + (s == v ? ".vert" : s == p ? ".frag" : ".geom")).c_str(), "wb")) { fwrite(s->s.glsl.data(), 1, s->s.glsl.size(), o); fclose(o); }
#endif
  std::string q; if (p && ge) q = behindGs(p->s); else if (p) q = matchPs(v->s, p->s); const std::string& ps = !p ? NONE : q; Key c = ge ? keyOf({&v->s.glsl, &ps, &ge->s.glsl}) : keyOf({&v->s.glsl, &ps}); auto r = g_ready.find(c);
  if (r == g_ready.end()) {
    GLuint g = fromKept(c); if (!g) {  // not one of the pairs: made now, and kept for the next start
      GLuint a = compile(GL_VERTEX_SHADER, v->s.glsl), b = compile(GL_FRAGMENT_SHADER, ps), e = ge ? compile(GL_GEOMETRY_SHADER, ge->s.glsl) : 0; g = link(a, b, e); keepProg(c, g); glDeleteShader(a); glDeleteShader(b); if (e) glDeleteShader(e); static int n; rlog("shader program made while playing (%d): %s %s %s", ++n, v->s.tag.c_str(), p ? p->s.tag.c_str() : "-", ge ? ge->s.tag.c_str() : "-"); }
    r = g_ready.emplace(c, g).first; }
  gl_check("program"); return g_progs[k] = r->second;
}
static GLenum cmpf(u32 f) { return GL_NEVER + (f ? f - 1 : 7); }
static GLuint makeSamp(Samp* s, bool nr) {
  GLuint id; glGenSamplers(1, &id); u32 f = s->d[0]; bool an = (f & 0x7f) == 0x55, mn = !nr && (an || f & 16), mg = !nr && (an || f & 4), mp = !nr && (an || f & 1);
  auto w = [](u32 m) -> GLint { return m == 2 ? GL_MIRRORED_REPEAT : m == 3 || m == 5 ? GL_CLAMP_TO_EDGE : m == 4 ? GL_CLAMP_TO_BORDER : GL_REPEAT; };
  glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, mn ? (mp ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST) : (mp ? GL_NEAREST_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST));
  glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, mg ? GL_LINEAR : GL_NEAREST);
  glSamplerParameteri(id, GL_TEXTURE_WRAP_S, w(s->d[1])); glSamplerParameteri(id, GL_TEXTURE_WRAP_T, w(s->d[2])); glSamplerParameteri(id, GL_TEXTURE_WRAP_R, w(s->d[3]));
  if (f & 0x80 && !nr) { glSamplerParameteri(id, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glSamplerParameteri(id, GL_TEXTURE_COMPARE_FUNC, cmpf(s->d[6])); }
  float lo, hi; memcpy(&lo, &s->d[11], 4); memcpy(&hi, &s->d[12], 4);
  glSamplerParameterf(id, GL_TEXTURE_MIN_LOD, std::max(lo, -1000.f)); glSamplerParameterf(id, GL_TEXTURE_MAX_LOD, std::min(hi, 1000.f));
  if (an && s->d[5] > 1) glSamplerParameterf(id, 0x84FE, (float)std::min(s->d[5], 4u));
  if (s->d[1] == 4 || s->d[2] == 4) glSamplerParameterfv(id, GL_TEXTURE_BORDER_COLOR, (float*)&s->d[7]);
  gl_check("sampler"); return id;
}
static GLuint sampOf(Samp* s, bool depthNoCmp) { GLuint& r = depthNoCmp ? s->nearest : s->id; if (!r) r = makeSamp(s, depthNoCmp); return r; }  // ES cannot filter plain depth
static void vformat(const Elem& e) {
  Fmt f = fmtOf(e.fmt); int n = 4; GLenum t = f.ty;
  if (f.fmt == GL_RGB) n = 3; else if (f.fmt == GL_RG || f.fmt == GL_RG_INTEGER) n = 2; else if (f.fmt == GL_RED || f.fmt == GL_RED_INTEGER) n = 1;
  if (!f.fmt || f.swapRB || f.depth) rlog("vertex format %u is not handled", e.fmt);
  if (f.integer) glVertexAttribIFormat(e.loc, n, t, e.off); else glVertexAttribFormat(e.loc, n, t, t != GL_FLOAT && t != GL_HALF_FLOAT, e.off);
  glVertexAttribBinding(e.loc, e.slot); glEnableVertexAttribArray(e.loc);
}
static void blendState() {
  static const GLenum F[16] = {GL_ONE, GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA_SATURATE, GL_ONE, GL_ONE, GL_CONSTANT_COLOR, GL_ONE_MINUS_CONSTANT_COLOR};
  static const GLenum E[6] = {GL_FUNC_ADD, GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX};
  for (int i = 0; i < 4; i++) {
    if (!G.bl) { glDisablei(GL_BLEND, i); glColorMaski(i, 1, 1, 1, 1); continue; }
    auto& r = G.bl->rt[G.bl->indep ? i : 0];
    if (L.now && !i) {  // the layer keeps how much of the picture below still shows
      GLenum s = r.en ? F[r.s & 15] : GL_ONE, t = r.en ? F[r.d & 15] : GL_ZERO; bool over = t == GL_ONE_MINUS_SRC_ALPHA; glEnablei(GL_BLEND, 0); glBlendFuncSeparatei(0, s, t, r.en && !over ? GL_ZERO : GL_ONE, !r.en ? GL_ZERO : over ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE); glBlendEquationSeparatei(0, r.en ? E[r.o % 6] : GL_FUNC_ADD, GL_FUNC_ADD);
      glColorMaski(0, r.mask & 1, r.mask >> 1 & 1, r.mask >> 2 & 1, r.mask & 7 ? 1 : 0); continue;
    }
    if (r.en) { glEnablei(GL_BLEND, i); glBlendFuncSeparatei(i, F[r.s & 15], F[r.d & 15], F[r.sa & 15], F[r.da & 15]); glBlendEquationSeparatei(i, E[r.o % 6], E[r.oa % 6]); } else glDisablei(GL_BLEND, i);
    glColorMaski(i, r.mask & 1, r.mask >> 1 & 1, r.mask >> 2 & 1, r.mask >> 3 & 1);
  }
  glBlendColor(G.bf[0], G.bf[1], G.bf[2], G.bf[3]);
  if (G.bl && G.bl->a2c) glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE); else glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
}
static void depthState() {
  if (!G.dss) { glEnable(GL_DEPTH_TEST); glDepthMask(1); glDepthFunc(GL_LESS); glDisable(GL_STENCIL_TEST); return; }
  auto& s = G.dss->d;
  if (s.en) { glEnable(GL_DEPTH_TEST); glDepthFunc(cmpf(s.fn)); glDepthMask(s.wr != 0); } else glDisable(GL_DEPTH_TEST);
  if (!s.sten) { glDisable(GL_STENCIL_TEST); return; }
  static const GLenum T[9] = {GL_KEEP, GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP};
  glEnable(GL_STENCIL_TEST); glStencilMask(s.wm);
  for (int k = 0; k < 2; k++) { const u32* o = k ? s.b : s.f; GLenum fc = k ? GL_BACK : GL_FRONT; glStencilFuncSeparate(fc, cmpf(o[3]), G.sref, s.rm); glStencilOpSeparate(fc, T[o[0] % 9], T[o[1] % 9], T[o[2] % 9]); }
}
static void rastState() {
  Rast::D d{3, 3, 0, 0, 0, 0, 1, 0, 0, 0}; if (G.ra) d = G.ra->d;
  if (d.cull == 1) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(d.cull == 2 ? GL_FRONT : GL_BACK); }
  glFrontFace(d.ccw ? GL_CW : GL_CCW);  // drawn upside down, so the direction turns round too
  if (d.bias || d.slope != 0) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(d.slope, (float)d.bias); } else glDisable(GL_POLYGON_OFFSET_FILL);
  if (d.sci) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
  if (g_clamp) { if (!d.clip) glEnable(0x864F); else glDisable(0x864F); }
}
// instance data for vertex shaders, as a buffer texture of four-number texels
static std::map<std::pair<GLuint, int>, GLint> g_toff;  // where a program keeps the start of an R32UI buffer view
static void bufTex(View* v, int u, int stride) {
  Buf* b = v && v->res && v->res->kind == K_BUF ? (Buf*)v->res : nullptr; if (!b) { static int k; if (k++ < 8) rlog("instance data %d is not set", u); return; }
  bool r32 = stride < 0; if (r32) stride = -stride; bool raw = v->raw[1] == 11 && v->raw[4] & 1;  // BUFFEREX with the raw flag: offsets in bytes/4
  if (!b->gcur.pg) makeBuf(b); u32 o = v->raw[1] ? v->raw[2] * (raw ? 4 : stride) : 0, n = std::min(v->raw[3] * (u32)(raw ? 4 : stride), b->size - std::min(o, b->size)); if (v->raw[1] == 0 || !n) n = b->size; u32 skip = 0; GLuint id = b->gl(o);
  if (r32) { skip = o % g_tbAlign; o -= skip; n += skip; GLint& at = g_toff.try_emplace({g_prog, u}, -2).first->second; if (at == -2) at = glGetUniformLocation(g_prog, ("toff" + std::to_string(u)).c_str()); if (at >= 0) glUniform1i(at, (int)(skip / 4)); }
  if (o % g_tbAlign) { static int k; if (k++ < 4) rlog("instance data at odd place %u", o); }
  if (!v->bufTex) glGenTextures(1, &v->bufTex); glActiveTexture(GL_TEXTURE0 + u); if (g_unitTex[u] != v->bufTex || g_unitTgt[u] != GL_TEXTURE_BUFFER) { glBindTexture(GL_TEXTURE_BUFFER, v->bufTex); g_unitTex[u] = v->bufTex; g_unitTgt[u] = GL_TEXTURE_BUFFER; }
  if (v->bufId != id || v->bufOff != o || v->bufLen != n || v->bufR32 != r32) { v->bufR32 = r32; glTexBufferRange(GL_TEXTURE_BUFFER, r32 ? GL_R32UI : GL_RGBA32UI, id, o, r32 ? n & ~3u : n & ~15u); v->bufId = id; v->bufOff = o; v->bufLen = n; static const bool chk = getenv("GL_CHECK") != nullptr; if (chk) gl_check("instance data"); }
}
static void prepare() {
  settle(true); u32 d = G.dirty; G.dirty = 0;
  if (d & D_FB) { if (L.now) bindFb(L.f); else useFb(G.rt, 8, G.ds); if (g_perf) perf::begin(L.now ? "layer" : perf::name()); if (G.ps) for (int u : G.ps->s.images) d |= D_PROG; }
  if (d & D_PROG) { GLuint p = G.vs ? progOf(G.vs, G.ps, G.gs) : 0; if (G.ps) for (int u : G.ps->s.images) { View* v = G.puav[u & 15]; GLenum tg; if (v && v->t) glBindImageTexture(u, viewId(v, tg), v->view ? 0 : v->mip, GL_FALSE, 0, GL_READ_WRITE, GL_R32UI); else { static int k; if (k++ < 4) rlog("picture %d for writing is not set", u); } } if (p != g_prog) { glUseProgram(p); g_prog = p; } d |= D_CB | D_TEX; }
#define CK(x) if (chk) gl_check(x)
  static const bool chk = getenv("GL_CHECK") != nullptr; CK("program state");
  if (d & D_BLEND) blendState(); CK("blend");
  if (d & D_DEPTH) depthState(); CK("depth state");
  if (d & D_RAST) rastState(); CK("raster");
  if (d & D_VP && L.now) { float a = L.k, b = L.ky; int x = (int)std::lround(G.vp[0] * a), y = (int)std::lround(G.vp[1] * b); glViewport(x, y, (int)std::lround((G.vp[0] + G.vp[2]) * a) - x, (int)std::lround((G.vp[1] + G.vp[3]) * b) - y); glDepthRangef(G.vp[4], G.vp[5]); x = (int)std::floor(G.sc[0] * a); y = (int)std::floor(G.sc[1] * b); glScissor(x, y, std::max(0, (int)std::ceil(G.sc[2] * a) - x), std::max(0, (int)std::ceil(G.sc[3] * b) - y)); }
  else if (d & D_VP) { glViewport((int)G.vp[0], (int)G.vp[1], (int)G.vp[2], (int)G.vp[3]); glDepthRangef(G.vp[4], G.vp[5]); glScissor(G.sc[0], G.sc[1], std::max(0, G.sc[2] - G.sc[0]), std::max(0, G.sc[3] - G.sc[1])); }
  CK("viewport"); Shd* sh[3] = {G.ps, G.vs, G.gs};
  if (d & D_CB) for (auto* s : sh) if (s) for (auto& c : s->s.cbs) {
    Buf* b = G.cb[s->s.stage][c.slot & 15]; if (!b) continue; u32 o = 0; GLuint id = b->gl(o); if (!id) continue;
    u32 at = (u32)(s->s.stage * 16 + c.slot) & 63, z = b->gcur.pg ? std::max<u32>(b->size, c.size * 16) : b->size; auto& was = g_ub[at]; if (was.id == id && was.o == o && was.n == z) continue; was = {id, o, z};
    glBindBufferRange(GL_UNIFORM_BUFFER, at, id, o, z); if (chk) if (GLenum e = glGetError()) { static int k; if (k++ < 10) rlog("constant buffer error %x: slot %d stage %d id %u offset %u size %u shader wants %d", e, c.slot, s->s.stage, id, o, b->size, c.size * 16); }  // the shader may declare more than the buffer holds
  }
  if (d & D_TEX) for (auto* s : sh) if (s) for (auto& x : s->s.tex) {
    View* v = G.srv[s->s.stage][x.t & 31]; if (x.dim == 1) { bufTex(v, x.unit, x.stride); continue; } Samp* m = x.s >= 0 ? G.smp[s->s.stage][x.s & 15] : nullptr; int u = x.unit;
    GLenum tg = x.dim == 3 ? GL_TEXTURE_2D : x.dim == 4 ? GL_TEXTURE_2D_MULTISAMPLE : x.dim == 8 ? GL_TEXTURE_2D_ARRAY : x.dim == 5 ? GL_TEXTURE_3D : GL_TEXTURE_CUBE_MAP; GLuint id = v && v->t ? viewId(v, tg) : 0, si = m ? sampOf(m, !x.cmp && v && v->t && v->t->f.depth) : g_nearest;
    if (g_unitTex[u] != id || g_unitTgt[u] != tg) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(tg, id); g_unitTex[u] = id; g_unitTgt[u] = tg; }
    if (g_unitSmp[u] != si) { glBindSampler(u, si); g_unitSmp[u] = si; }
  }
}
static void layout(u32 startInst) {
  Lay* l = G.lay; if (!l) { if (g_vao != g_vao0) glBindVertexArray(g_vao = g_vao0); return; }
  if (l->gen != g_bufGen) { l->gen = g_bufGen; memset(l->vb, 0xff, sizeof l->vb); l->ib = ~0u; }
  if (!l->vao) { glGenVertexArrays(1, &l->vao); glBindVertexArray(g_vao = l->vao); for (auto& e : l->e) { vformat(e); glVertexBindingDivisor(e.slot, e.cls ? std::max(1u, e.step) : 0); } } else if (g_vao != l->vao) glBindVertexArray(g_vao = l->vao);
  u32 seen = 0;
  for (auto& e : l->e) {
    if (seen >> e.slot & 1) continue; seen |= 1u << e.slot;
    Buf* b = G.vb[e.slot]; u32 o = G.voff[e.slot], st = G.vstr[e.slot]; GLuint id = b ? b->gl(o) : 0; if (e.cls && startInst) o += st * startInst;
    if (l->vb[e.slot] != id || l->vo[e.slot] != o || l->vs[e.slot] != st) { glBindVertexBuffer(e.slot, id, o, st); l->vb[e.slot] = id; l->vo[e.slot] = o; l->vs[e.slot] = st; }
  }
}
// Test aid: how much of a picture is filled
static void probe(const char* w, Tex* t) {
  if (!t || !t->id || t->ms || t->f.depth || t->f.integer || t->dim == 3) return; GLuint f; glGenFramebuffers(1, &f); GLint old; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->id, 0);
  std::vector<u8> p((size_t)t->w * t->h * 4); glPixelStorei(GL_PACK_ALIGNMENT, 1); bool fl = t->f.ty != GL_UNSIGNED_BYTE; std::vector<float> q; if (fl) { q.resize(p.size()); glReadPixels(0, 0, t->w, t->h, GL_RGBA, GL_FLOAT, q.data()); for (size_t i = 0; i < p.size(); i++) p[i] = (u8)(std::max(0.f, std::min(1.f, q[i])) * 255); } else glReadPixels(0, 0, t->w, t->h, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
  size_t a = 0, c = 0; for (size_t i = 0; i < p.size(); i += 4) { a += p[i + 3] > 8; c += p[i] + p[i + 1] + p[i + 2] > 24; } GLenum e = glGetError(); glBindFramebuffer(GL_FRAMEBUFFER, old); glDeleteFramebuffers(1, &f);
  rlog("  %s %p %ux%u f%u in %x: %zu with alpha, %zu with colour, error %x", w, (void*)t, t->w, t->h, t->fmt, t->f.in, a, c, e);
}
void gfx_list() { extern int g_listWish; g_listWish = 1; }
int g_listWish = 0;
static int g_list;  // 1: write down every draw of the coming frame, 2: doing it
static void listDraw(u32 n, u32 inst) {
  std::string s; char t[300]; auto tex = [&](View* v) { if (!v || !v->t) return; sprintf(t, " %p %ux%u f%u->%u m%u", (void*)v->t, v->t->w, v->t->h, v->t->fmt, v->fmt, v->t->mips); s += t; };
  for (auto* r : G.rt) if (r) { s += " RT"; tex(r); } if (G.ds) { s += " DS"; tex(G.ds); }
  for (auto& x : G.ps ? G.ps->s.tex : std::vector<DxShader::Tex>()) { sprintf(t, " | t%d", x.t); s += t; tex(G.srv[0][x.t & 31]); }
  auto* b = G.bl ? &G.bl->rt[0] : nullptr; sprintf(t, " | blend %u %u %u mask %x z %u %u st %u cull %u sci %u vp %g %g %g %g", b ? b->en : 0, b ? b->s : 0, b ? b->d : 0, b ? b->mask : 15, G.dss ? G.dss->d.en : 1, G.dss ? G.dss->d.fn : 2, G.dss ? G.dss->d.sten : 0, G.ra ? G.ra->d.cull : 3, G.ra ? G.ra->d.sci : 0, G.vp[0], G.vp[1], G.vp[2], G.vp[3]); s += t;
  rlog("draw %u: n %u x%u vs %s ps %s%s", g_draws, n, inst, G.vs->s.tag.c_str(), G.ps ? G.ps->s.tag.c_str() : "-", s.c_str());
}
// ---- Draw distance. The box around a thing (from its vertices) goes through its matrix to the screen; what would be only a few pixels there is left out.
// Shadows: what would fill less than about two dots of the shadow picture always is.
std::atomic<int> g_far{0};
static bool boxOf(Buf* b, const Elem& e, u32 off, u32 st) {
  if (b->box) return b->box == 1; b->box = 2; Fmt f = fmtOf(e.fmt); u32 bytes = f.ty == GL_FLOAT ? 12 : 6; if (b->first.empty() || !st || (f.ty != GL_FLOAT && f.ty != GL_HALF_FLOAT) || (f.fmt != GL_RGB && f.fmt != GL_RGBA)) { std::vector<u8>().swap(b->first); return false; }
  auto half = [](u16 h) { u32 x = h >> 10 & 31, m = h & 1023; float v = x == 31 ? 1e9f : x ? std::ldexp((float)(m | 1024), (int)x - 25) : std::ldexp((float)m, -24); return h & 0x8000 ? -v : v; };
  for (int i = 0; i < 3; i++) b->lo[i] = 1e30f, b->hi[i] = -1e30f;
  for (size_t p = off + e.off; p + bytes <= b->first.size(); p += st) for (int i = 0; i < 3; i++) { float v; if (f.ty == GL_FLOAT) memcpy(&v, &b->first[p + i * 4], 4); else { u16 h; memcpy(&h, &b->first[p + i * 2], 2); v = half(h); } if (!(std::fabs(v) < 1e8f)) { std::vector<u8>().swap(b->first); return false; } b->lo[i] = std::min(b->lo[i], v); b->hi[i] = std::max(b->hi[i], v); }
  std::vector<u8>().swap(b->first); if (b->lo[0] > b->hi[0]) return false; b->box = 1; return true;
}
u32 g_no[16]; static bool no(int i) { g_no[i]++; return false; }  // for the PERF aid
static float g_ext[4];
static bool tooSmall() {
  g_ext[0] = g_ext[1] = g_ext[2] = g_ext[3] = 0;
  bool shade = !G.ps || !(G.rt[0] && G.rt[0]->t && G.rt[0]->t->w == g_back->w && G.rt[0]->t->h == g_back->h); int far_ = g_far; if (L.now || !G.ds || !G.ds->t || !G.lay || G.gs || !G.dss || !G.dss->d.en) return no(1);
  if (shade ? G.ds->t->w != G.ds->t->h : !far_) return no(2); auto& m = G.vs->s.mat; if (m.slot < 0 || m.wvp < 0) return no(3);
  Lay* l = G.lay; const Elem* e = nullptr; for (auto& x : l->e) { if (x.cls) return no(4); if (x.loc == 0) e = &x; if (x.fmt == 30 || x.fmt == 3 || x.fmt == 12) return no(5); } if (!e) return no(6);  // bone numbers: the shape is not the one in the buffer
  Buf *v = G.vb[e->slot], *c = G.cb[1][m.slot & 15]; if (!v || v->gcur.pg || !c || !c->gcur.pg || m.wvp + 64u > c->size || !boxOf(v, *e, G.voff[e->slot], G.vstr[e->slot])) return no(7);
  float M[16]; memcpy(M, c->gcur.ptr() + m.wvp, 64); float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  for (int k = 0; k < 8; k++) { float p[3] = {k & 1 ? v->hi[0] : v->lo[0], k & 2 ? v->hi[1] : v->lo[1], k & 4 ? v->hi[2] : v->lo[2]}, o[4]; for (int i = 0; i < 4; i++) o[i] = p[0] * M[i] + p[1] * M[4 + i] + p[2] * M[8 + i] + M[12 + i]; if (o[3] < 0.1f) return no(8); float x = o[0] / o[3], y = o[1] / o[3]; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
  float w = (x1 - x0) / 2, h = (y1 - y0) / 2; g_ext[0] = x0; g_ext[1] = x1; g_ext[2] = y0; g_ext[3] = y1;  // parts of the screen
  if (shade && (x0 > 1 || x1 < -1 || y0 > 1 || y1 < -1)) return true;  // beside the shadow picture: the game draws these too
  if (shade) { float dot = 1.f / (float)G.ds->t->w; return std::max(w, h) < dot * (far_ == 2 ? 16.f : far_ ? 8.f : 2.f); }
  return std::max(w * 16 / 9, h) < (far_ == 2 ? 0.075f : 0.035f);
}
void draw(u32 n, u32 first, int base, u32 inst, u32 startInst, bool idx) {
  static const GLenum T[14] = {GL_TRIANGLES, GL_POINTS, GL_LINES, GL_LINE_STRIP, GL_TRIANGLES, GL_TRIANGLE_STRIP, GL_TRIANGLES, GL_TRIANGLES, GL_TRIANGLES, GL_TRIANGLES, GL_LINES_ADJACENCY, GL_LINE_STRIP_ADJACENCY, GL_TRIANGLES_ADJACENCY, GL_TRIANGLE_STRIP_ADJACENCY};
  if (!G.vs || !n || !inst) return;
  static const bool chk = getenv("GL_CHECK") != nullptr; if (chk) gl_check("before draw");
  layerPick(n); if (idx && inst == 1 && tooSmall()) { g_cut++; return; }
#ifdef _WIN32
  if (perf::rec && getenv("PERF")[0] == '3' && n * inst > 3000) { std::string t; if (G.lay) for (auto& x : G.lay->e) t += " " + std::to_string(x.loc) + ":" + std::to_string(x.fmt) + "/" + std::to_string(x.slot); Buf* v = G.lay && G.lay->e.size() ? G.vb[G.lay->e[0].slot] : nullptr; rlog("BIG tri %u x%u vs %s mat %d %d ds %d box %d dyn %d size %u%s; clip %g %g %g %g", n / 3, inst, G.vs->s.tag.substr(0, 6).c_str(), G.vs->s.mat.slot, G.vs->s.mat.wvp, G.ds && G.ds->t ? G.ds->t->w : 0, v ? v->box : -1, v ? v->gcur.pg != nullptr : 0, v ? v->size : 0, t.c_str(), g_ext[0], g_ext[1], g_ext[2], g_ext[3]); }
#endif
  prepare(); if (!g_prog) return; if (chk) gl_check("prepare");
  cameraDraw(); layout(startInst); if (chk) gl_check("layout"); GLenum t = G.topo < 14 ? T[G.topo] : GL_TRIANGLES; g_draws++; if (g_perf) perf::draw(n, inst);
  if (g_list == 2) listDraw(n, inst);
  if (!idx) glDrawArraysInstanced(t, first, n, inst);
  else if (G.ib) {
    u32 o = G.ibo; GLuint id = G.ib->gl(o); bool w = G.ibf == 42, s = G.topo == 3 || G.topo == 5; if (GLuint& was = G.lay ? G.lay->ib : g_ib0; was != id || !G.lay) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, was = id);
    if (s) glEnable(GL_PRIMITIVE_RESTART_FIXED_INDEX);
    glDrawElementsInstancedBaseVertex(t, n, w ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT, (void*)(u64)(o + first * (w ? 4 : 2)), inst, base);
    if (s) glDisable(GL_PRIMITIVE_RESTART_FIXED_INDEX);
  }
  if (G.ps && !G.ps->s.images.empty()) glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
  if (g_list == 2 && G.rt[0]) probe("after it", G.rt[0]->t);
  if (chk) { static int k; GLenum e = glGetError(); if (e && k++ < 12) { rlog("GL error %x: draw n %u first %u base %d inst %u start %u indexed %d topo %u", e, n, first, base, inst, startInst, idx, G.topo); listDraw(n, inst); if (G.lay) for (auto& x : G.lay->e) rlog("  attribute %d format %u slot %u off %u stride %u buffer %u size %u", x.loc, x.fmt, x.slot, x.off, G.vstr[x.slot], G.lay->vb[x.slot], G.vb[x.slot] ? G.vb[x.slot]->size : 0); } }
}
const char* imgFormat(GLenum f) {  // GLES image formats; anything else cannot be written by a compute shader
  switch (f) { case GL_RGBA32F: return "rgba32f"; case GL_RGBA16F: return "rgba16f"; case GL_R32F: return "r32f"; case GL_RGBA8: return "rgba8"; case GL_RGBA8_SNORM: return "rgba8_snorm"; case GL_RGBA32I: return "rgba32i"; case GL_RGBA16I: return "rgba16i"; case GL_RGBA8I: return "rgba8i"; case GL_R32I: return "r32i"; case GL_RGBA32UI: return "rgba32ui"; case GL_RGBA16UI: return "rgba16ui"; case GL_RGBA8UI: return "rgba8ui"; case GL_R32UI: return "r32ui"; }
  return nullptr;
}
void dispatch(u32 x, u32 y, u32 z) {
  Shd* s = G.cs; if (!s || s->s.glsl.empty() || !x || !y || !z) return;
  settle(false); for (int i = 32; i < 48; i++) g_ub[i].id = 0;
  std::string defs; for (int u : s->s.stores) {  // the format of each written picture goes into the program
    View* v = G.uav[u & 15]; const char* f = v && v->t ? imgFormat(store(v->f)) : nullptr; if (!f) { static int k; if (k++ < 10) rlog("compute %s: picture %d %s (view %p, format %u, gl %x)", s->s.tag.c_str(), u, v && v->t ? "has a format GLES cannot write" : "is not set", (void*)v, v ? v->fmt : 0, v && v->t ? store(v->f) : 0); return; }
    defs += "#define IMG" + std::to_string(u) + " " + f + "\n";
  }
  auto& pv = s->imgProgs[defs]; GLuint prog = pv.first; GLint* off = pv.second.data();
  if (!prog) {
    std::string src = s->s.glsl; size_t at = src.find("//varyings\n"); if (at != std::string::npos) src.replace(at, 11, defs);
    prog = prog_from(src); bool made = !prog; if (made) { GLuint id = compile(GL_COMPUTE_SHADER, src); prog = newProg(); glAttachShader(prog, id); glLinkProgram(prog); glDeleteShader(id); } GLint ok = 0; glGetProgramiv(prog, GL_LINK_STATUS, &ok); if (!ok) { char b[1000]; GLsizei n = 0; glGetProgramInfoLog(prog, 1000, &n, b); rlog("compute link failed: %.*s", n, b); } else if (made) prog_keep(src, prog);
    for (auto& b : s->s.bufs) off[b.bind & 15] = glGetUniformLocation(prog, ("off" + std::to_string(b.bind)).c_str()); pv.first = prog; if (!ok) return;
  }
  if (g_prog != prog) { glUseProgram(prog); g_prog = prog; G.dirty |= D_PROG; }
  for (auto& c : s->s.cbs) { Buf* b = G.cb[2][c.slot & 15]; u32 o = 0; GLuint id = b ? b->gl(o) : 0; if (id) glBindBufferRange(GL_UNIFORM_BUFFER, 32 + c.slot, id, o, b->gcur.pg ? std::max<u32>(b->size, c.size * 16) : b->size); }
  for (auto& b : s->s.bufs) {
    View* v = b.write ? G.uav[b.slot & 15] : G.srv[2][b.slot & 31]; Buf* r = v && v->res && v->res->kind == K_BUF ? (Buf*)v->res : nullptr; if (!r) { static int k; if (k++ < 8) rlog("compute: buffer %d is not set", b.slot); return; }
    if (!r->gcur.pg) makeBuf(r); u32 o = 0; GLuint id = r->gl(o); glBindBufferRange(GL_SHADER_STORAGE_BUFFER, b.bind, id, o, r->size & ~3u); glUniform1i(off[b.bind & 15], (int)(v->raw[1] ? v->raw[2] * (b.stride ? b.stride / 4 : 1) : 0));
  }
  for (auto& t : s->s.tex) {  // textures the compute shader reads
    View* v = G.srv[2][t.t & 31]; if (t.dim == 1) { bufTex(v, t.unit, t.stride); continue; } Samp* m = t.s >= 0 ? G.smp[2][t.s & 15] : nullptr; int u = t.unit & 63;
    GLenum tg = t.dim == 5 ? GL_TEXTURE_3D : t.dim == 8 ? GL_TEXTURE_2D_ARRAY : t.dim == 6 ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_2D; GLuint id = v && v->t ? viewId(v, tg) : 0, si = m ? sampOf(m, !t.cmp && v && v->t && v->t->f.depth) : g_nearest;
    if (g_unitTex[u] != id || g_unitTgt[u] != tg) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(tg, id); g_unitTex[u] = id; g_unitTgt[u] = tg; }
    if (g_unitSmp[u] != si) { glBindSampler(u, si); g_unitSmp[u] = si; }
  }
  for (int u : s->s.stores) {
    View* v = G.uav[u & 15]; GLenum tg = 0; GLuint id = viewId(v, tg); bool layered = tg == GL_TEXTURE_3D || tg == GL_TEXTURE_2D_ARRAY || tg == GL_TEXTURE_CUBE_MAP;
    glBindImageTexture(u, id, v->view ? 0 : v->mip, layered ? GL_TRUE : GL_FALSE, 0, GL_READ_WRITE, store(v->f));
  }
  glDispatchCompute(x, y, z); glMemoryBarrier(GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT | GL_ELEMENT_ARRAY_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT | GL_UNIFORM_BARRIER_BIT | (s->s.stores.empty() ? 0 : GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT)); gl_check("compute");
}
void clearView(View* v, const float* c) {
  if (g_list == 2 && v && v->t) rlog("clear %p f%u->%u to %g %g %g %g", (void*)v->t, v->t->fmt, v->fmt, c[0], c[1], c[2], c[3]);
  if (isBack(v)) { L.on = L.used = L.scene = false; }
  if (!v->f.integer && !isBack(v)) { Clr k{v, false, 0, 0, {c[0], c[1], c[2], c[3]}}; later(k); return; }
  settle(false); useFb(&v, 1, nullptr); glDisable(GL_SCISSOR_TEST); glColorMaski(0, 1, 1, 1, 1);
  if (v->f.integer) { GLint i[4] = {(int)c[0], (int)c[1], (int)c[2], (int)c[3]}; glClearBufferiv(GL_COLOR, 0, i); } else glClearBufferfv(GL_COLOR, 0, c);
  gl_check("clear"); G.dirty |= D_FB | D_BLEND | D_RAST;
}
void clearUint(View* v, const u32* c) {
  settle(false);
  useFb(&v, 1, nullptr); glDisable(GL_SCISSOR_TEST); glColorMaski(0, 1, 1, 1, 1); if (v->f.integer) glClearBufferuiv(GL_COLOR, 0, c); else { float f[4] = {}; glClearBufferfv(GL_COLOR, 0, f); } gl_check("number clear"); G.dirty |= D_FB | D_BLEND | D_RAST;
}
void clearDepth(View* v, u32 fl, float d, u32 s) {
  if (!v || !v->t) return; if (L.on && L.ds && v->t == L.ds->t) { bindFb(L.f); glDisable(GL_SCISSOR_TEST); glDepthMask(1); glStencilMask(255); glClearBufferfi(GL_DEPTH_STENCIL, 0, fl & 1 ? d : 1.f, (GLint)s); }
  if (fl & 3) { Clr k{v, true, fl & 3, s, {d, 0, 0, 0}}; later(k); } G.dirty |= D_FB | D_DEPTH | D_RAST;
}
void genMips(View* v) { if (!v) return; settle(false); GLenum tg; GLuint id = viewId(v, tg); if (id) { work(tg, id); glGenerateMipmap(tg); gl_check("mips"); } }

static void peek(View& v, Tex* t, u32 mip, u32 layer) { v.t = t; v.mip = mip; v.first = layer; v.fmt = t->fmt; v.f = t->f; v.made = true; }
void copyTex(Tex* d, u32 dm, u32 dl, u32 dx, u32 dy, u32 dz, Tex* s, u32 sm, u32 sl, u32 x, u32 y, u32 z, u32 w, u32 h, u32 n) {
  if (s->usage == 3) {
    u32 rp = s->rowOf(sm), k = s->f.block ? 4 : 1; const u8* p = &s->mem[s->sub[sm + sl * s->mips]] + (size_t)z * s->sliceOf(sm) + (size_t)(y / k) * rp + (size_t)(x / k) * s->f.bpp;
    if (d->usage != 3) { upload(d, dm, dl, dx, dy, dz, w, h, n, p, rp, s->sliceOf(sm)); return; }
    u8* q = &d->mem[d->sub[dm + dl * d->mips]] + (size_t)(dy / k) * d->rowOf(dm) + (size_t)(dx / k) * d->f.bpp;
    for (u32 r = 0; r < (h + k - 1) / k; r++) memcpy(q + (size_t)r * d->rowOf(dm), p + (size_t)r * rp, (size_t)(w + k - 1) / k * s->f.bpp);
    return;
  }
  settle(false); makeTex(s);
  if (d->usage == 3) {  // read back
    if (s->f.block || s->f.depth) { static int c; if (c++ < 5) rlog("read back of format %u is not handled", s->fmt); return; }
    View v(K_RTV); peek(v, s, sm, s->dim == 3 ? z : sl); bindFb(g_tmpFb[0]); attach(GL_COLOR_ATTACHMENT0, &v); glReadBuffer(GL_COLOR_ATTACHMENT0); glPixelStorei(GL_PACK_ALIGNMENT, 1);
    u32 rp = d->rowOf(dm), b = d->f.bpp; u8* p = &d->mem[d->sub[dm + dl * d->mips]] + (size_t)dy * rp + (size_t)dx * b;
    if (d->f.ty == GL_UNSIGNED_BYTE && !d->f.integer) {  // always allowed: RGBA bytes
      std::vector<u8> t((size_t)w * h * 4); glReadPixels(x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, t.data());
      for (u32 r = 0; r < h; r++) for (u32 i = 0; i < w; i++) { u8* c = &t[((size_t)r * w + i) * 4]; if (d->f.swapRB) std::swap(c[0], c[2]); memcpy(p + (size_t)r * rp + i * b, c, b); }
    } else { glPixelStorei(GL_PACK_ROW_LENGTH, rp / b); glReadPixels(x, y, w, h, d->f.fmt, d->f.ty, p); glPixelStorei(GL_PACK_ROW_LENGTH, 0); }
    gl_check("read back"); G.dirty |= D_FB; return;
  }
  decide(d, s->f, true); makeTex(d);
  if (soft(s->f) != soft(d->f) || (s->f.block != 0) != (d->f.block != 0)) { static int c; if (c++ < 5) rlog("copy between texture kinds %u and %u", s->fmt, d->fmt); return; }
  glCopyImageSubData(s->id, s->target, sm, x, y, s->dim == 3 ? z : sl, d->id, d->target, dm, dx, dy, d->dim == 3 ? dz : dl, w, h, n); gl_check("copy"); if (g_list == 2) { probe("copy from", s); probe("copy to", d); }
}
void resolveTex(Tex* d, u32 ds, Tex* s, u32 ss) {
  settle(false);
  if (!s->id && open(s->fmt)) return;  // nothing was drawn into it yet: making it now would fix its format too early (Adreno draws nothing through an sRGB view of a multisampled texture)
  decide(s, d->f, d->id != 0); makeTex(s); decide(d, s->f, true); makeTex(d); View a(K_RTV), b(K_RTV); peek(a, s, ss % s->mips, ss / s->mips); peek(b, d, ds % d->mips, ds / d->mips);
  if (d->f.in != s->f.in) { static int c; if (c++ < 5) rlog("resolve from format %x to %x", s->f.in, d->f.in); }
  bindFb(g_tmpFb[1]); attach(GL_COLOR_ATTACHMENT0, &b); bindFb(g_tmpFb[0]); attach(GL_COLOR_ATTACHMENT0, &a);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_tmpFb[1]); glDisable(GL_SCISSOR_TEST); glBlitFramebuffer(0, 0, s->w, s->h, 0, 0, s->w, s->h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  if (g_list == 2) { rlog("resolve %p ms %d fb %x -> %p fb %x", (void*)s, s->ms, glCheckFramebufferStatus(GL_READ_FRAMEBUFFER), (void*)d, glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)); probe("resolved", d); }
  gl_check("resolve"); g_fb = ~0u; G.dirty |= D_FB | D_RAST;
}

static std::atomic<bool> g_shotReq{false}; static std::string g_shotName;
void gfx_shot(const char* path) { g_shotName = path; g_shotReq = true; if (strstr(path, "list")) g_list = 1; }  // raw file: width, height, RGBA rows
static std::deque<std::pair<GLsync, u64>> g_fences;
// The graphics chip's time: one frame in ten is measured, read a few frames later without waiting. Not while the PERF aid does its own.
std::atomic<float> g_msGame{0}, g_msDraw{0}, g_msGpu{0}; static GLuint g_tq; static int g_tq_at = -1, g_tqN; static void (GL_APIENTRYP g_q64)(GLuint, GLenum, GLuint64*);
static void times() {
  if (g_perf || !g_q64) return; if (g_tq_at == 0) { glEndQuery(0x88BF); g_tq_at = 1; return; }
  if (g_tq_at > 0 && ++g_tq_at > 4) { GLuint ok = 0; glGetQueryObjectuiv(g_tq, GL_QUERY_RESULT_AVAILABLE, &ok); if (!ok) return; GLuint64 v = 0; g_q64(g_tq, GL_QUERY_RESULT, &v); if (v < 1000000000) g_msGpu = g_msGpu * 0.6f + (float)v * 0.4e-6f; g_tq_at = -1; }
}
static void timeStart() { if (g_perf || !g_q64 || g_tq_at >= 0 || ++g_tqN % 6) return; if (!g_tq) glGenQueries(1, &g_tq); glBeginQuery(0x88BF, g_tq); g_tq_at = 0; }
void present(u64 frame, const float* player) {
  perf::frame(); settle(false); os_busy(1); times();
  static const bool pace = getenv("FPSLOG") != nullptr; if (pace) { static auto t0 = std::chrono::steady_clock::now(); static int n; n++; double d = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); if (d > 2) { rlog("%.1f frames per second, %u draws", n / d, g_draws); n = 0; t0 = std::chrono::steady_clock::now(); } }
  if (g_back) { makeTex(g_back); L.ww = 0; screenRect(); }
  if (g_back && L.ww > 0 && L.wh > 0) {
    int bw = g_back->w, bh = g_back->h; static const bool plain = getenv("NOLAYER") != nullptr; GLuint scene = L.scene || plain || !L.used ? g_back->id : 0, layer = L.used ? L.t : 0;  // nothing drawn at all: show what the back buffer has
    int sw = bw, sh = bh;
    auto show = [&](GLuint sc) {
      L.ww = 0; screenRect(); if (L.ww <= 0 || L.wh <= 0) return; if (L.x || L.y) { glBindFramebuffer(GL_FRAMEBUFFER, 0); glDisable(GL_SCISSOR_TEST); glColorMaski(0, 1, 1, 1, 1); float k[4] = {0, 0, 0, 1}; glClearBufferfv(GL_COLOR, 0, k); }
      up_show(sc, sw, sh, layer, 0, L.x, L.y, L.w, L.h, true); g_fb = ~0u;
    };
    if (g_shotReq.exchange(false)) {
      GLuint t, f; glGenTextures(1, &t); glGenFramebuffers(1, &f); work(GL_TEXTURE_2D, t); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, L.w, L.h); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); up_show(scene, sw, sh, layer, f, 0, 0, L.w, L.h, false);
      std::vector<u8> p((size_t)L.w * L.h * 4); glReadBuffer(GL_COLOR_ATTACHMENT0); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, L.w, L.h, GL_RGBA, GL_UNSIGNED_BYTE, p.data()); glDeleteTextures(1, &t); glDeleteFramebuffers(1, &f);
      if (FILE* o = fopen(g_shotName.c_str(), "wb")) { u32 z[2] = {(u32)L.w, (u32)L.h}; fwrite(z, 4, 2, o); fwrite(p.data(), 1, p.size(), o); fclose(o); }
      rlog("picture %dx%d, %u draws in this frame", L.w, L.h, g_draws);
    }
    J.cam.depth = J.cam.ok && J.depth ? J.depth->id : 0; J.cam.there = player != nullptr; if (player) memcpy(J.cam.at, player, 12); if (fg_frame(L.scene || plain ? scene : 0, sw, sh, J.cam, [&](unsigned t) { show(t); fg_pace(); glh_swap(); })) for (int u = 32; u < 41; u++) g_unitTex[u] = g_unitSmp[u] = ~0u;
    show(scene); fg_pace(); up_state(g_unitTex, g_unitSmp); g_prog = 0; G.dirty = ~0u; gl_check("show");
  }
  L.on = L.used = L.scene = L.now = false; J.n++; J.cam.ok = false; J.depth = nullptr; J.on = fg_on() && g_back;
  if (g_listWish) { g_listWish = 0; g_list = 1; } if (g_list) g_list = g_list == 1 ? 2 : 0;
  glh_swap(); g_fb = ~0u; G.dirty |= D_FB | D_RAST | D_BLEND | D_DEPTH; g_draws = 0; g_vao = ~0u; memset(g_ub, 0, sizeof g_ub); timeStart();
  g_fences.push_back({glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0), frame});
  while (!g_fences.empty()) {
    GLenum r = glClientWaitSync(g_fences.front().first, GL_SYNC_FLUSH_COMMANDS_BIT, g_fences.size() > 3 ? 1000000000 : 0); if (r == GL_TIMEOUT_EXPIRED) break;
    glDeleteSync(g_fences.front().first); g_gpuFrame = g_fences.front().second; g_fences.pop_front();
  }
}
// Runs after every command that could still use the object
std::atomic<u32> g_gone{0};
void destroy(Base* b) {
  g_gone.fetch_add(1, std::memory_order_release);
  if (b->kind == K_RTV || b->kind == K_DSV) for (auto& c : g_clr) if (c.v == b) { settle(false); break; }
  auto cut = [&](auto*& p) { if ((Base*)p == b) { p = nullptr; G.dirty = ~0u; } };
  auto tex = [&](GLuint& id) { if (!id) return; for (auto& u : g_unitTex) if (u == id) u = 0; glDeleteTextures(1, &id); id = 0; };
  Base* parent = nullptr;
  switch (b->kind) {
    case K_BUF: {
      auto* x = (Buf*)b; for (auto& s : G.cb) for (auto*& p : s) cut(p); for (auto*& p : G.vb) cut(p); cut(G.ib);
      if (x->own) { glDeleteBuffers(1, &x->own); g_bufGen++; for (auto& u : g_ub) u.id = 0; } mem_retire(x->cur); break;
    }
    case K_TEX: tex(((Tex*)b)->id); if (g_back == b) g_back = nullptr; break;
    case K_SRV: case K_RTV: case K_DSV: case K_UAV: {
      auto* x = (View*)b; for (auto& s : G.srv) for (auto*& p : s) cut(p); for (auto*& p : G.rt) cut(p); cut(G.ds); for (auto*& p : G.uav) cut(p); for (auto*& p : G.puav) cut(p); tex(x->bufTex);
      if (b->kind != K_SRV) dropFbs(x); tex(x->view); parent = x->res; break;
    }
    case K_LAY: cut(G.lay); g_vao = ~0u; if (((Lay*)b)->vao) glDeleteVertexArrays(1, &((Lay*)b)->vao); break;
    case K_VS: case K_PS: case K_CS: case K_GS: case K_OSH: {
      auto* x = (Shd*)b; cut(G.vs); cut(G.ps); cut(G.cs); cut(G.gs); if (x->prog) { if (g_prog == x->prog) { glUseProgram(0); g_prog = 0; G.dirty |= D_PROG; } glDeleteProgram(x->prog); }
      for (auto it = g_progs.begin(); it != g_progs.end();) {
        if (it->first[0] != x->serial && it->first[1] != x->serial && it->first[2] != x->serial) { ++it; continue; }
        it = g_progs.erase(it);  // the program itself stays in g_ready: the game makes the same shaders again
      }
      if (x->id) glDeleteShader(x->id); break;
    }
    case K_SAMP: {
      auto* x = (Samp*)b; for (auto& s : G.smp) for (auto*& p : s) cut(p);
      for (GLuint id : {x->id, x->nearest}) if (id) { for (auto& u : g_unitSmp) if (u == id) u = 0; glDeleteSamplers(1, &id); } break;
    }
    case K_BLEND: cut(G.bl); break;
    case K_DSS: cut(G.dss); break;
    case K_RAST: cut(G.ra); break;
  }
  delete b;
  if (parent && --parent->ref == 0) destroy(parent);
}
void gl_init(void* window) {
  if (!glh_open(window)) fatal("OpenGL ES 3.2 is not available");
#define X(P, n) if (!(gl##n = (PFNGL##P##PROC)glh_proc("gl" #n))) fatal("missing gl" #n);
  GLFN(X)
#undef X
  if (getenv("GL_CHECK")) if (auto f = (PFNGLDEBUGMESSAGECALLBACKPROC)glh_proc("glDebugMessageCallback")) { glEnable(GL_DEBUG_OUTPUT); glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); f([](GLenum, GLenum ty, GLuint, GLenum, GLsizei, const GLchar* m, const void*) { static int k; if (ty == GL_DEBUG_TYPE_ERROR && k++ < 40) rlog("GL says: %s", m); }, nullptr); }
  if (strstr((const char*)glGetString(GL_EXTENSIONS) ? (const char*)glGetString(GL_EXTENSIONS) : "", "GL_EXT_disjoint_timer_query")) g_q64 = (decltype(g_q64))glh_proc("glGetQueryObjectui64vEXT");
  if ((g_perf = getenv("PERF") != nullptr)) perf::q64 = (decltype(perf::q64))glh_proc("glGetQueryObjectui64vEXT");
  glBufferStorageEXT = (PFNGLBUFFERSTORAGEEXTPROC)glh_proc("glBufferStorageEXT");
  for (const char* n : {"glTextureViewOES", "glTextureViewEXT"}) if (!glTextureViewOES) glTextureViewOES = (PFNGLTEXTUREVIEWOESPROC)glh_proc(n);
  rlog("GL: %s / %s", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
  std::string ex = " "; GLint n = 0; glGetIntegerv(GL_NUM_EXTENSIONS, &n); for (int i = 0; i < n; i++) ex += std::string((const char*)glGetStringi(GL_EXTENSIONS, i)) + " ";
  auto has = [&](const char* e) { return ex.find(std::string(" ") + e + " ") != std::string::npos; };
  g_bc = has("GL_EXT_texture_compression_s3tc") && (has("GL_EXT_texture_compression_s3tc_srgb") || has("GL_NV_sRGB_formats"));
  g_bc7 = has("GL_EXT_texture_compression_bptc") && has("GL_EXT_texture_compression_rgtc"); g_clamp = has("GL_EXT_depth_clamp");
  if (getenv("GL_SOFTBC")) g_bc = g_bc7 = false;  // test what a phone GPU without the PC formats does
  rlog("GL: s3tc %d, bptc %d, depth clamp %d, texture view %d, buffer storage %d", g_bc, g_bc7, g_clamp, glTextureViewOES != nullptr, glBufferStorageEXT != nullptr);
  if (!glBufferStorageEXT) fatal("this graphics driver has no buffer storage");
  GLint a = 256; glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &a); g_ubAlign = std::max(64, a); a = 16; glGetIntegerv(GL_TEXTURE_BUFFER_OFFSET_ALIGNMENT, &a); g_tbAlign = std::max(1, a); g_ubAlign = std::max(g_ubAlign, g_tbAlign); GLint gi = 0, vt = 0, im = 0; glGetIntegerv(GL_MAX_GEOMETRY_OUTPUT_VERTICES, &gi); glGetIntegerv(GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS, &vt); glGetIntegerv(GL_MAX_FRAGMENT_IMAGE_UNIFORMS, &im); rlog("GL: alignment %d, buffer textures %d; geometry vertices %d, vertex textures %d, pixel pictures %d", g_ubAlign, g_tbAlign, gi, vt, im);
  glGenFramebuffers(2, g_tmpFb); glGenVertexArrays(1, &g_vao0); glGenSamplers(1, &g_nearest);
  glSamplerParameteri(g_nearest, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST); glSamplerParameteri(g_nearest, GL_TEXTURE_MAG_FILTER, GL_NEAREST); gl_check("start");
}
// One of the game's finished pictures as ARGB numbers: drawn once more into a plain texture, whatever format it has
static void readTex(Tex* t, const std::function<void(int, int, std::vector<u32>&&)>& got) {
  settle(false); g_vao = ~0u; if (!t->id || t->target != GL_TEXTURE_2D || t->f.integer || t->f.depth) return; static GLuint prog;
  if (!prog) {
    GLuint v = compile(GL_VERTEX_SHADER, "#version 320 es\nvoid main(){gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.);}\n"), f = compile(GL_FRAGMENT_SHADER, "#version 320 es\nprecision highp float;uniform sampler2D s;out vec4 o;void main(){o=texelFetch(s,ivec2(gl_FragCoord.xy),0);}\n");
    prog = glCreateProgram(); glAttachShader(prog, v); glAttachShader(prog, f); glLinkProgram(prog); glUseProgram(prog); glUniform1i(glGetUniformLocation(prog, "s"), 40);
  }
  GLuint o = 0; glGenTextures(1, &o); work(GL_TEXTURE_2D, o); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, t->w, t->h); bindFb(g_tmpFb[1]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, o, 0); const GLenum one = GL_COLOR_ATTACHMENT0; glDrawBuffers(1, &one); glReadBuffer(GL_COLOR_ATTACHMENT0);
  glUseProgram(prog); g_prog = prog; glBindVertexArray(g_vao0); work(GL_TEXTURE_2D, t->id); glBindSampler(40, 0); glViewport(0, 0, t->w, t->h); for (GLenum e : {GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_CULL_FACE, GL_BLEND}) glDisable(e); glColorMaski(0, 1, 1, 1, 1);
  glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1); std::vector<u32> p((size_t)t->w * t->h); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, t->w, t->h, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
  for (u32& c : p) c = (c & 0xff00ff00u) | (c >> 16 & 255) | (c & 255) << 16; glDeleteTextures(1, &o); g_fb = ~0u; G.dirty = ~0u; gl_check("picture"); got((int)t->w, (int)t->h, std::move(p));
}
void gfx_read(u64 tex, std::function<void(int, int, std::vector<u32>&&)> got) { Base* b = O<Base>(tex); if (b && b->kind == K_TEX) post([t = (Tex*)b, got] { readTex(t, got); }); }
// Two squares of a picture (and what is below them) change places, once for each texture
void gfx_turn(u64 tex, u32 a, u32 b, u32 size) {
  Base* o = O<Base>(tex); if (!o || o->kind != K_TEX || ((Tex*)o)->turned) return; Tex* t = (Tex*)o; t->turned = true;
  post([=] {
    if (!t->id || t->target != GL_TEXTURE_2D || t->w < std::max(a, b) + size) { rlog("button pictures left alone: %ux%u", t->w, t->h); return; } settle(false); GLuint c = 0; glGenTextures(1, &c); work(GL_TEXTURE_2D, c); glTexStorage2D(GL_TEXTURE_2D, (GLsizei)t->mips, t->f.in, (GLsizei)t->w, (GLsizei)t->h);
    for (u32 m = 0; m < t->mips; m++) {
      u32 s = size >> m, x = a >> m, y = b >> m, h = Tex::lv(t->h, m); if (!s || (t->f.block && (s & 3 || x & 3 || y & 3))) break; auto cp = [&](GLuint from, u32 fx, GLuint to, u32 tx) { glCopyImageSubData(from, GL_TEXTURE_2D, (GLint)m, (GLint)fx, 0, 0, to, GL_TEXTURE_2D, (GLint)m, (GLint)tx, 0, 0, (GLsizei)s, (GLsizei)h, 1); };
      cp(t->id, x, c, 0); cp(t->id, y, t->id, x); cp(c, 0, t->id, y);
    }
    glDeleteTextures(1, &c); G.dirty = ~0u; gl_check("button pictures"); rlog("button pictures: A and B changed places (%u sizes, format %x)", t->mips, t->f.in);
  });
}
