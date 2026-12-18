// Frame generation: pictures between the game's own frames, made by the compute programs inside the player's own Lossless.dll
#pragma once
#include <functional>
#include <string>
bool fg_check(const std::string& dll);                                   // does this file have the programs, and can they be translated
void fg_set(int times, float refresh, const std::string& dll);           // 1 = off; refresh = frames per second the display shows. Any thread
int fg_cap(int fps);                                                     // frames per second the game itself should make for this cap
// GL thread. scene: the 3D picture of this frame without the menus and texts over it, 0 when there is none. show() puts such a picture (with the texts) on the
// screen and swaps. Returns true when it changed GL state
struct FgCam { float vp[16]; bool ok; unsigned depth; float at[3]; bool there; };                 // world to clip space (clip[i] = row i dot position), the depth picture, and where the farmer stands
bool fg_on();
bool fg_frame(unsigned scene, int w, int h, const FgCam& cam, const std::function<void(unsigned)>& show);
void fg_pace();                                                          // before the swap of the real frame
