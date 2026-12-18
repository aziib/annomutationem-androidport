// D3D11 shader bytecode -> GLSL ES 3.20
#pragma once
#include <cstdint>
#include <string>
#include <vector>
struct DxSig { std::string name; uint32_t index, sysval, type, reg; uint8_t mask; };  // type 1 uint, 2 int, 3 float
struct DxShader {
  int stage = 0;                                  // 0 pixel, 1 vertex, 2 compute, 3 geometry
  std::vector<DxSig> in, out;
  struct Cb { int slot, size; }; std::vector<Cb> cbs;       // size in vec4; GL binding = stage * 16 + slot
  struct Tex { int t, s, unit, dim; bool cmp; int stride = 0; }; std::vector<Tex> tex;   // texture slot + sampler slot pairs, GL unit = stage * 16 + index
  struct Ssbo { int slot, stride; bool write; int bind; }; std::vector<Ssbo> bufs;        // raw (stride 0) and structured buffers of compute shaders; view offset in uints: uniform off<bind>
  std::vector<int> images;                       // r32ui pictures a pixel shader writes to, by slot
  std::vector<int> stores;                       // pictures a compute shader writes to, by slot; their format is what the caller defines as IMG<slot> (rgba8, rgba16f) in place of "//varyings"
  struct { int slot = -1, vp = -1, w = -1, wvp = -1; } mat;   // where the matrices to the screen are: constant buffer, offsets in it of ViewProjXf, WorldXf, WorldViewProjXf
  std::vector<int> linked;                       // varyings a pixel shader reads
  std::string glsl, err, tag;
};
bool dxbc_translate(const uint8_t* d, size_t n, DxShader& o);
