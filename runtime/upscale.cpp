#include "upscale.h"
#include "d3d_int.h"
#include <atomic>
#include <cmath>
static std::atomic<int> g_mode{0};
void up_set(int m) { g_mode = std::max(0, std::min(2, m)); rlog("upscaler %d", (int)g_mode); }
int up_mode() { return g_mode; }
static const char* VERT = "#version 320 es\nprecision highp float;\nuniform float flip;\nout vec2 uv;\nvoid main() { vec2 p = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0); uv = vec2(p.x, flip > 0.5 ? 1.0 - p.y : p.y); gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }\n";
static const char* HEAD = "#version 320 es\nprecision highp float;\nprecision highp int;\nuniform highp sampler2D s;\nuniform highp vec4 size;\nin highp vec2 uv;\nlayout(location = 0) out vec4 o;\n";  // size: 1/w, 1/h, w, h of the small picture
static const char* COPY = "void main() { o = vec4(textureLod(s, uv, 0.0).rgb, 1.0); }\n";
// Gamma and the HDR look: adj.x is 1/gamma; adj.y 1 turns the game's high-contrast HDR look into a plain one (shadows lifted, colour a little softer)
static const char* ADJ = "uniform vec4 adj;\nvoid main() { vec3 c = pow(max(textureLod(s, uv, 0.0).rgb, vec3(0.0)), vec3(adj.x));\n  if (adj.y > 0.5) { c = 1.0 - pow(1.0 - clamp(c, 0.0, 1.0), vec3(1.45)); float l = dot(c, vec3(0.2126, 0.7152, 0.0722)); c = mix(vec3(l), c, 0.85); }\n  o = vec4(clamp(c, 0.0, 1.0), 1.0); }\n";
static std::atomic<int> g_gamma{100}, g_hdr{1};
void up_adjust(int gamma, int hdr) { g_gamma = std::max(50, std::min(250, gamma)); g_hdr = hdr ? 1 : 0; rlog("gamma %d, hdr %d", (int)g_gamma, (int)g_hdr); }
static const char* OVER = "void main() { o = textureLod(s, uv, 0.0); }\n";
// AMD FidelityFX Super Resolution 1.0 (EASU, then RCAS). Copyright (c) 2021 Advanced Micro Devices, Inc. MIT licence, see NOTICES.txt
static const char* EASU = R"(
vec3 px(ivec2 p) { return texelFetch(s, clamp(p, ivec2(0), ivec2(size.zw) - 1), 0).rgb; }
float luma(vec3 c) { return c.b * 0.5 + (c.r * 0.5 + c.g); }
void edge(inout vec2 dir, inout float len, float w, float lA, float lB, float lC, float lD, float lE) {
  float dc = lD - lC, cb = lC - lB, lx = max(max(abs(dc), abs(cb)), 1e-6), dx = lD - lB; dir.x += dx * w; lx = clamp(abs(dx) / lx, 0.0, 1.0); len += lx * lx * w;
  float ec = lE - lC, ca = lC - lA, ly = max(max(abs(ec), abs(ca)), 1e-6), dy = lE - lA; dir.y += dy * w; ly = clamp(abs(dy) / ly, 0.0, 1.0); len += ly * ly * w;
}
void tap(inout vec3 aC, inout float aW, vec2 off, vec2 dir, vec2 len, float lob, float clp, vec3 c) {
  vec2 v = vec2(dot(off, dir), dot(off, vec2(-dir.y, dir.x))) * len; float d2 = min(dot(v, v), clp), wB = 0.4 * d2 - 1.0, wA = lob * d2 - 1.0; wB *= wB; wA *= wA; wB = 1.5625 * wB - 0.5625; float w = wB * wA; aC += c * w; aW += w;
}
void main() {
  vec2 pp = uv * size.zw - 0.5, fp = floor(pp); pp -= fp; ivec2 q = ivec2(fp);
  vec3 b = px(q + ivec2(0, -1)), c = px(q + ivec2(1, -1)), e = px(q + ivec2(-1, 0)), f = px(q), g = px(q + ivec2(1, 0)), h = px(q + ivec2(2, 0)), i = px(q + ivec2(-1, 1)), j = px(q + ivec2(0, 1)), k = px(q + ivec2(1, 1)), l = px(q + ivec2(2, 1)), n = px(q + ivec2(0, 2)), m = px(q + ivec2(1, 2));
  float bL = luma(b), cL = luma(c), eL = luma(e), fL = luma(f), gL = luma(g), hL = luma(h), iL = luma(i), jL = luma(j), kL = luma(k), lL = luma(l), nL = luma(n), mL = luma(m);
  vec2 dir = vec2(0.0); float len = 0.0;
  edge(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL); edge(dir, len, pp.x * (1.0 - pp.y), cL, fL, gL, hL, kL);
  edge(dir, len, (1.0 - pp.x) * pp.y, fL, iL, jL, kL, nL); edge(dir, len, pp.x * pp.y, gL, jL, kL, lL, mL);
  float r = dot(dir, dir); bool zero = r < 1.0 / 32768.0; r = zero ? 1.0 : inversesqrt(r); if (zero) dir.x = 1.0; dir *= r; len *= 0.5; len *= len;
  float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y)); vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len); float lob = 0.5 + (0.21 - 0.5) * len, clp = 1.0 / lob;
  vec3 aC = vec3(0.0); float aW = 0.0;
  tap(aC, aW, vec2(0.0, -1.0) - pp, dir, len2, lob, clp, b); tap(aC, aW, vec2(1.0, -1.0) - pp, dir, len2, lob, clp, c); tap(aC, aW, vec2(-1.0, 1.0) - pp, dir, len2, lob, clp, i); tap(aC, aW, vec2(0.0, 1.0) - pp, dir, len2, lob, clp, j);
  tap(aC, aW, -pp, dir, len2, lob, clp, f); tap(aC, aW, vec2(-1.0, 0.0) - pp, dir, len2, lob, clp, e); tap(aC, aW, vec2(1.0, 1.0) - pp, dir, len2, lob, clp, k); tap(aC, aW, vec2(2.0, 1.0) - pp, dir, len2, lob, clp, l);
  tap(aC, aW, vec2(2.0, 0.0) - pp, dir, len2, lob, clp, h); tap(aC, aW, vec2(1.0, 0.0) - pp, dir, len2, lob, clp, g); tap(aC, aW, vec2(1.0, 2.0) - pp, dir, len2, lob, clp, m); tap(aC, aW, vec2(0.0, 2.0) - pp, dir, len2, lob, clp, n);
  o = vec4(clamp(aC / aW, min(min(f, g), min(j, k)), max(max(f, g), max(j, k))), 1.0);
}
)";
static const char* RCAS = R"(
vec3 px(ivec2 p) { return texelFetch(s, clamp(p, ivec2(0), ivec2(size.zw) - 1), 0).rgb; }
void main() {
  ivec2 q = ivec2(uv * size.zw); vec3 b = px(q + ivec2(0, -1)), d = px(q + ivec2(-1, 0)), e = px(q), f = px(q + ivec2(1, 0)), h = px(q + ivec2(0, 1)), mn = min(min(b, d), min(f, h)), mx = max(max(b, d), max(f, h));
  vec3 lo = min(mn, e) / (4.0 * mx + 1e-5), hi = (1.0 - max(mx, e)) / (4.0 * mn - 4.0 - 1e-5), l3 = max(-lo, hi); float lobe = max(-0.1875, min(max(l3.r, max(l3.g, l3.b)), 0.0)) * 0.84;
  o = vec4(clamp((lobe * (b + d + f + h) + e) / (4.0 * lobe + 1.0), 0.0, 1.0), 1.0);
}
)";
// Snapdragon Game Super Resolution 1 (with edge direction). Copyright (c) 2025, Qualcomm Innovation Center, Inc. BSD-3-Clause, see NOTICES.txt
static const char* SGSR1 = R"(
float lanczos(float x) { float wA = x - 4.0, wB = x * wA - wA; wA *= wA; return wB * wA; }
vec2 weightY(float dx, float dy, float c, vec3 data) { float e = dx * data.z + dy * data.y, x = dx * dx + dy * dy + e * e * (clamp(c * c * data.x, 0.0, 1.0) * 0.7 - 1.0), w = lanczos(x); return vec2(w, w * c); }
vec2 direction(vec4 l, vec4 r) { float a = r.x - l.z, b = r.w - l.y; vec2 d = vec2(a + b, a - b); return d * inversesqrt(d.x * d.x + 3.075740e-05 + d.y * d.y); }
void main() {
  vec4 color = vec4(textureLod(s, uv, 0.0).rgb, 1.0);
  vec2 at = uv * size.zw + vec2(-0.5, 0.5), px = floor(at), coord = px * size.xy, pl = at - px; vec4 left = textureGather(s, coord, 1);
  if (abs(left.z - left.y) + abs(color.y - left.y) + abs(color.y - left.z) > 8.0 / 255.0) {
    coord.x += size.x; vec4 right = textureGather(s, coord + vec2(size.x, 0.0), 1), ud; ud.xy = textureGather(s, coord + vec2(0.0, -size.y), 1).wz; ud.zw = textureGather(s, coord + vec2(0.0, size.y), 1).yx;
    float mean = (left.y + left.z + right.x + right.w) * 0.25; left -= mean; right -= mean; ud -= mean; float cw = color.y - mean;
    float sum = dot(abs(left), vec4(1.0)) + dot(abs(right), vec4(1.0)) + dot(abs(ud), vec4(1.0)), sm = 10.14185 / max(sum, 1e-5); vec3 data = vec3(sm * sm, direction(left, right));
    vec2 a = weightY(pl.x, pl.y + 1.0, ud.x, data); a += weightY(pl.x - 1.0, pl.y + 1.0, ud.y, data); a += weightY(pl.x - 1.0, pl.y - 2.0, ud.z, data); a += weightY(pl.x, pl.y - 2.0, ud.w, data);
    a += weightY(pl.x + 1.0, pl.y - 1.0, left.x, data); a += weightY(pl.x, pl.y - 1.0, left.y, data); a += weightY(pl.x, pl.y, left.z, data); a += weightY(pl.x + 1.0, pl.y, left.w, data);
    a += weightY(pl.x - 1.0, pl.y - 1.0, right.x, data); a += weightY(pl.x - 2.0, pl.y - 1.0, right.y, data); a += weightY(pl.x - 2.0, pl.y, right.z, data); a += weightY(pl.x - 1.0, pl.y, right.w, data);
    float hi = max(max(left.y, left.z), max(right.x, right.w)), lo = min(min(left.y, left.z), min(right.x, right.w)), dy = clamp(2.0 * a.y / a.x, lo, hi) - cw;
    color.rgb = clamp(color.rgb + clamp(dy, -23.0 / 255.0, 23.0 / 255.0), 0.0, 1.0);
  }
  o = color;
}
)";
struct P { GLuint p = 0; GLint flip = 0, size = 0; };
static GLuint sh(GLenum t, const std::string& s) {
#ifdef _WIN32
  if (const char* d = getenv("GLSLDUMP")) { static int k; char f[300]; snprintf(f, 300, "%s/%s%03d.%s", d, "up", k++, t == GL_VERTEX_SHADER ? "vert" : "frag"); if (FILE* o = fopen(f, "wb")) { fwrite(s.data(), 1, s.size(), o); fclose(o); } }
#endif
  GLuint c = glCreateShader(t); const char* p = s.c_str(); glShaderSource(c, 1, &p, nullptr); glCompileShader(c); GLint ok = 0; glGetShaderiv(c, GL_COMPILE_STATUS, &ok); if (!ok) { char b[1500]; GLsizei n = 0; glGetShaderInfoLog(c, 1500, &n, b); rlog("upscaler: %.*s", n, b); } return c; }
bool mat_invert(const double* m, double* o);
static P make(const std::string& frag) {
  P r; const std::string all = std::string(VERT) + frag; GLint ok = 1; r.p = prog_from(all);
  if (!r.p) { GLuint v = sh(GL_VERTEX_SHADER, VERT), f = sh(GL_FRAGMENT_SHADER, frag); r.p = prog_new(); glAttachShader(r.p, v); glAttachShader(r.p, f); glLinkProgram(r.p); glGetProgramiv(r.p, GL_LINK_STATUS, &ok); glDeleteShader(v); glDeleteShader(f); if (ok) prog_keep(all, r.p); }
  if (!ok) { char b[1500]; GLsizei n = 0; glGetProgramInfoLog(r.p, 1500, &n, b); rlog("upscaler link: %.*s", n, b); }
  glUseProgram(r.p); const char* T[3] = {"s", "s1", "s2"}; for (int i = 0; i < 3; i++) glUniform1i(glGetUniformLocation(r.p, T[i]), 41 + i); r.flip = glGetUniformLocation(r.p, "flip"); r.size = glGetUniformLocation(r.p, "size"); gl_check("upscaler program"); return r;
}
static PFNGLUNIFORM1FPROC u1f; static PFNGLUNIFORM4FPROC u4f; static PFNGLUNIFORM4FVPROC u4fv; static GLuint g_vao, g_lin, g_near;
static void start() {
  if (!g_vao) {
    u1f = (PFNGLUNIFORM1FPROC)glh_proc("glUniform1f"); u4f = (PFNGLUNIFORM4FPROC)glh_proc("glUniform4f"); u4fv = (PFNGLUNIFORM4FVPROC)glh_proc("glUniform4fv"); glGenVertexArrays(1, &g_vao); GLuint s[2]; glGenSamplers(2, s); g_lin = s[0]; g_near = s[1];
    for (GLuint x : s) { for (GLenum f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glSamplerParameteri(x, f, x == g_lin ? GL_LINEAR : GL_NEAREST); for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glSamplerParameteri(x, w, GL_CLAMP_TO_EDGE); }
  }
  glBindVertexArray(g_vao); for (GLenum e : {GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_CULL_FACE, GL_BLEND, GL_POLYGON_OFFSET_FILL}) glDisable(e); glColorMaski(0, 1, 1, 1, 1);
}
static void tex(int u, GLuint t, GLuint samp) { glActiveTexture(GL_TEXTURE0 + 41 + u); glBindTexture(GL_TEXTURE_2D, t); glBindSampler(41 + u, samp); }
static void quad(const P& p, GLuint t, int w, int h, GLuint fbo, int x, int y, int dw, int dh, bool flip, bool nearest = false) {
  glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(x, y, dw, dh); glUseProgram(p.p); u1f(p.flip, flip ? 1.f : 0.f); if (p.size >= 0) u4f(p.size, 1.f / w, 1.f / h, (float)w, (float)h); tex(0, t, nearest ? g_near : g_lin); glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
}
struct Target { GLuint t = 0, f = 0; int w = 0, h = 0; GLenum in = 0; };
static void target(Target& a, int w, int h, GLenum in) {
  if (a.t && a.w == w && a.h == h) return; if (a.t) glDeleteTextures(1, &a.t); if (!a.f) glGenFramebuffers(1, &a.f); glActiveTexture(GL_TEXTURE0 + 41); glGenTextures(1, &a.t); glBindTexture(GL_TEXTURE_2D, a.t); glTexStorage2D(GL_TEXTURE_2D, 1, in, w, h); a.w = w; a.h = h;
  glBindFramebuffer(GL_FRAMEBUFFER, a.f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, a.t, 0); const GLenum one = GL_COLOR_ATTACHMENT0; glDrawBuffers(1, &one); const float k[4] = {0, 0, 0, 0}; glDisable(GL_SCISSOR_TEST); glClearBufferfv(GL_COLOR, 0, k); gl_check("upscaler picture");
}
static void show(GLuint scene, int w, int h, GLuint layer, GLuint fbo, int x, int y, int dw, int dh, bool flip) {
  static P copy, over, easu, rcas, sgsr; start(); int m = g_mode;
  if (scene) {
    if (w == dw && h == dh && m == UP_SGSR) m = UP_OFF;
    if (m == UP_FSR) {
      static Target mid; if (!easu.p) easu = make(std::string(HEAD) + EASU), rcas = make(std::string(HEAD) + RCAS); GLuint from = scene;
      if (w != dw || h != dh) { target(mid, dw, dh, GL_RGBA8); quad(easu, scene, w, h, mid.f, 0, 0, dw, dh, false, true); from = mid.t; }
      quad(rcas, from, dw, dh, fbo, x, y, dw, dh, flip, true);
    } else if (m == UP_SGSR) { if (!sgsr.p) sgsr = make(std::string(HEAD) + SGSR1); quad(sgsr, scene, w, h, fbo, x, y, dw, dh, flip); }
    else { if (!copy.p) copy = make(std::string(HEAD) + COPY); quad(copy, scene, w, h, fbo, x, y, dw, dh, flip); }
  } else { glBindFramebuffer(GL_FRAMEBUFFER, fbo); glEnable(GL_SCISSOR_TEST); glScissor(x, y, dw, dh); const float k[4] = {0, 0, 0, 1}; glClearBufferfv(GL_COLOR, 0, k); glDisable(GL_SCISSOR_TEST); }
  if (layer) { if (!over.p) over = make(std::string(HEAD) + OVER); glEnablei(GL_BLEND, 0); glBlendEquationSeparatei(0, GL_FUNC_ADD, GL_FUNC_ADD); glBlendFuncSeparatei(0, GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); quad(over, layer, dw, dh, fbo, x, y, dw, dh, flip, true); glDisablei(GL_BLEND, 0); }
  gl_check("upscaler");
}
// Gamma and HDR apply to the whole picture as it goes to the screen (the game often draws its 3D picture among the menus)
void up_show(GLuint scene, int w, int h, GLuint layer, GLuint fbo, int x, int y, int dw, int dh, bool flip) {
  if (g_gamma == 100 && g_hdr) { show(scene, w, h, layer, fbo, x, y, dw, dh, flip); return; }
  static P adj; static GLint at = -1; static Target all; start(); if (!adj.p) { adj = make(std::string(HEAD) + ADJ); at = glGetUniformLocation(adj.p, "adj"); }
  target(all, dw, dh, GL_RGBA8); show(scene, w, h, layer, all.f, 0, 0, dw, dh, false);
  start(); glUseProgram(adj.p); u4f(at, 100.f / g_gamma, g_hdr ? 0.f : 1.f, 0, 0); quad(adj, all.t, dw, dh, fbo, x, y, dw, dh, flip, true); gl_check("picture adjust");
}
void up_state(unsigned* units, unsigned* samplers) { for (int u = 41; u < 44; u++) units[u] = samplers[u] = ~0u; }
