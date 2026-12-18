// Shared inside the Direct3D layer: command stream, per-frame memory and the objects the game creates.
#pragma once
#include <array>
#include <map>
#include <string>
#include "rt.h"
#include "d3d_gl.h"
#include "dxbc.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>

// ---- command stream: the game's calls are written down, one GL thread carries them out
struct Cmd { void (*run)(Cmd*); u32 size; };
const u32 CHUNK = 131072;
struct Chunk { std::unique_ptr<u8[]> m{new u8[CHUNK]}; u32 n = 0; };
// Taken for every call written down, thousands of times a frame and nearly always by the same thread: as light as a lock can be, and one thread may take it again
struct QLock {
  std::atomic<const void*> who{nullptr}; u32 deep = 0; static const void* me() { static thread_local char c; return &c; }
  void lock() { const void* m = me(); if (who.load(std::memory_order_relaxed) == m) { deep++; return; } for (int n = 0;; n++) { const void* z = nullptr; if (who.compare_exchange_weak(z, m, std::memory_order_acquire, std::memory_order_relaxed)) break; if (n > 40) std::this_thread::sleep_for(std::chrono::microseconds(n > 200 ? 200 : 0)); } deep = 1; }
  void unlock() { if (!--deep) who.store(nullptr, std::memory_order_release); }
};
extern QLock g_qm;
extern Chunk* g_cur;
void q_send();  // g_qm held
void q_flush();
void q_sync();  // waits until everything written so far has run
template <class F> void post(F&& f) {
  typedef std::decay_t<F> T;
  struct C : Cmd { T f; C(T&& g) : f(std::move(g)) {} };
  static_assert(sizeof(C) < CHUNK / 2);
  u32 z = (u32)((sizeof(C) + 15) & ~15);
  std::lock_guard<QLock> l(g_qm);
  if (!g_cur) g_cur = new Chunk;
  if (g_cur->n + z > CHUNK) q_send();
  C* c = new (g_cur->m.get() + g_cur->n) C(T(std::forward<F>(f)));
  c->size = z;
  c->run = [](Cmd* p) { C* q = (C*)p; q->f(); q->~C(); };
  g_cur->n += z;
  if (g_cur->n > CHUNK / 4) q_send();
}

// ---- memory for data that changes every frame: mapped once, handed out in pieces, reused when the GPU is done with the frame
struct Page { GLuint buf = 0; u8* p = nullptr; u32 size = 0, at = 0; std::atomic<int> live{0}; std::atomic<u64> last{0}; };
struct Alloc { Page* pg = nullptr; u32 off = 0, size = 0; u8* ptr() const { return pg->p + off; } };
Alloc mem_alloc(u32 n);
void mem_retire(const Alloc& a);
extern std::atomic<u64> g_frame, g_gpuFrame;

struct PerfN { std::atomic<u32> allocs{0}, allocB{0}, texB{0}, subs{0}, subB{0}, waitUs{0}, idleUs{0}; }; extern PerfN g_pn;  // counted for the PERF test aid
// ---- objects
enum { K_DEV, K_CTX, K_BUF, K_TEX, K_SRV, K_RTV, K_DSV, K_UAV, K_LAY, K_VS, K_PS, K_CS, K_GS, K_OSH, K_BLEND, K_DSS, K_RAST, K_SAMP, K_QUERY, K_FACTORY, K_ADAPTER, K_OUTPUT, K_SWAP, K_DXDEV, K_N };
extern u64* g_vt[K_N];
struct Base;
struct Face { u64* vt; Base* o; };  // what the game holds: its vtable pointer, then our object
struct Base {
  std::atomic<int> ref{1}; int kind; Face face;
  Base(int k) : kind(k), face{g_vt[k], this} {}
  virtual ~Base() {}
  u64 g() { return (u64)&face; }
};
template <class T> T* O(u64 f) { return f ? static_cast<T*>(((Face*)f)->o) : nullptr; }

struct Fmt { GLenum in = 0, fmt = 0, ty = 0; u8 bpp = 0, block = 0; bool depth = false, sten = false, swapRB = false, integer = false, alpha = false; };
Fmt fmtOf(u32 dxgi);
struct Buf : Base {
  u32 size = 0, usage = 0, bind = 0, cpu = 0, misc = 0, stride = 0;
  Alloc cur;            // game side: newest contents, for buffers that change
  std::vector<u8> now;  // game side: a copy of them for small constant buffers, to notice when nothing changed; empty: not known
  std::vector<u8> mem;  // staging buffers
  std::vector<u8> first; float lo[3], hi[3]; int box = 0;  // GL thread, vertex buffers that stay: contents until the box around them is known (box 1: known, 2: none)
  GLuint own = 0; Alloc gcur;  // GL thread
  Buf() : Base(K_BUF) {}
  GLuint gl(u32& off) { if (gcur.pg) { off += gcur.off; return gcur.pg->buf; } return own; }
};
struct Tex : Base {
  u32 dim = 2, w = 1, h = 1, d = 1, mips = 1, layers = 1, fmt = 0, samples = 1, usage = 0, bind = 0, cpu = 0, misc = 0;
  Fmt f; std::vector<u8> mem; std::vector<u32> sub; bool cube = false, lite = false, turned = false;  // lite: kept with 16 bits a channel instead of 32
  GLuint id = 0; GLenum target = GL_TEXTURE_2D; bool ms = false;  // GL thread
  Tex() : Base(K_TEX) {}
  static u32 lv(u32 v, u32 m) { return std::max(1u, v >> m); }
  u32 rowOf(u32 m) const { u32 x = lv(w, m); return f.block ? (x + 3) / 4 * f.bpp : x * f.bpp; }
  u32 rows(u32 m) const { u32 y = lv(h, m); return f.block ? (y + 3) / 4 : y; }
  u32 sliceOf(u32 m) const { return rowOf(m) * rows(m); }
};
struct View : Base {
  Base* res = nullptr; Tex* t = nullptr; u32 fmt = 0, vd = 0, mip = 0, nm = 1, first = 0, n = 1, raw[7]{}; Fmt f;
  GLuint view = 0; GLenum viewTarget = 0; bool made = false; GLuint bufTex = 0, bufId = 0; u32 bufOff = 0, bufLen = 0; bool bufR32 = false;  // GL thread
  View(int k) : Base(k) {}
};
struct Elem { int loc; u32 fmt, slot, off, cls, step; };
struct Lay : Base { std::vector<Elem> e; u32 gen = 0; GLuint ib = 0, vao = 0, vb[16]{}; u32 vo[16]{}, vs[16]{}; Lay() : Base(K_LAY) {} };
struct Shd : Base { DxShader s; GLuint id = 0, prog = 0; GLint off[16]; u32 serial = 0; std::map<std::string, std::pair<GLuint, std::array<GLint, 16>>> imgProgs; Shd(int k) : Base(k) {} };  // imgProgs: compute programs by the formats of the pictures they write
const char* imgFormat(GLenum f);  // the GLES image format name, null when a compute shader cannot write it
struct Made { int k; std::string glsl, behind; };  // a shader as the game made it; behind: as a pixel shader behind a geometry shader
void shader_made(int k, const DxShader& s); std::vector<Made> shaders_made(); void shaders_prepare(const std::vector<Made>& m);
GLuint prog_new(); GLuint prog_from(const std::string& s); void prog_keep(const std::string& s, GLuint g);  // programs of our own, kept between starts by their source
struct Blend : Base { struct { u32 en, s, d, o, sa, da, oa; u8 mask, pad[3]; } rt[8]; u32 a2c = 0, indep = 0; Blend() : Base(K_BLEND) {} };
struct Dss : Base { struct D { u32 en, wr, fn, sten; u8 rm, wm, pad[2]; u32 f[4], b[4]; } d; Dss() : Base(K_DSS) {} };
struct Rast : Base { struct D { u32 fill, cull, ccw; int bias; float clamp, slope; u32 clip, sci, ms, aa; } d; Rast() : Base(K_RAST) {} };
struct Samp : Base { u32 d[13]; GLuint id = 0, nearest = 0; Samp() : Base(K_SAMP) {} };
struct Query : Base { u32 type = 0, misc = 0; std::atomic<bool> done{false}; Query() : Base(K_QUERY) {} };

// ---- GL thread only (d3d_draw.cpp)
enum { D_FB = 1, D_BLEND = 2, D_DEPTH = 4, D_RAST = 8, D_VP = 16, D_CB = 32, D_TEX = 64, D_PROG = 128 };
struct GState {
  Shd *vs = nullptr, *ps = nullptr, *cs = nullptr, *gs = nullptr; Buf* cb[4][16]{}; View* srv[4][32]{}; View *uav[16]{}, *puav[16]{}; Samp* smp[4][16]{};  // [0] pixel, [1] vertex, [2] compute, [3] geometry; puav: written by pixel shaders
  Lay* lay = nullptr; Buf* vb[16]{}; u32 vstr[16]{}, voff[16]{}; Buf* ib = nullptr; u32 ibf = 0, ibo = 0, topo = 4;
  View* rt[8]{}; View* ds = nullptr; Blend* bl = nullptr; float bf[4]{1, 1, 1, 1}; Dss* dss = nullptr; u32 sref = 0; Rast* ra = nullptr;
  float vp[6]{0, 0, 1, 1, 0, 1}; int sc[4]{}; u32 dirty = ~0u;
};
extern GState G;
extern Tex* g_back;        // what is shown
extern int g_ubAlign;
void gl_init(void* window);
void gl_check(const char* where);
void makeBuf(Buf* b);
void makeTex(Tex* t);
void upload(Tex* t, u32 m, u32 layer, u32 x, u32 y, u32 z, u32 w, u32 h, u32 d, const u8* p, u32 rp, u32 sp);
void copyTex(Tex* d, u32 dm, u32 dl, u32 dx, u32 dy, u32 dz, Tex* s, u32 sm, u32 sl, u32 x, u32 y, u32 z, u32 w, u32 h, u32 n);
void resolveTex(Tex* d, u32 ds, Tex* s, u32 ss);
void clearView(View* v, const float* c);
void clearUint(View* v, const u32* c);
void clearDepth(View* v, u32 fl, float d, u32 s);
void genMips(View* v);
void draw(u32 n, u32 first, int base, u32 inst, u32 startInst, bool idx);
void dispatch(u32 x, u32 y, u32 z);
void present(u64 frame, const float* player);  // where the farmer is, null: nowhere
extern std::atomic<u32> g_gone;  // counts objects that are gone
void destroy(Base* b);
void os_busy(int who);  // see win.h
extern std::atomic<int> g_far;  // draw distance: 0 everything, 1 medium, 2 near
extern std::atomic<float> g_msGame, g_msDraw, g_msGpu;  // processor time of the game and of drawing, and the graphics chip's, for a frame
