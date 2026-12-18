// Puts the game's 3D picture on the screen, made larger the way the player chose, with the menus and texts drawn over it at full sharpness
#pragma once
#include "d3d_gl.h"
enum { UP_OFF, UP_FSR, UP_SGSR };
void up_set(int mode); int up_mode();   // any thread
void up_adjust(int gamma, int hdr);     // any thread: gamma x100 (100 as the game makes it), hdr 0 for a plain, brighter look
// GL thread from here. scene 0: there is no 3D picture, layer 0: there is nothing over it. Draws to fbo at x, y; flip: that one has its first row at the bottom
void up_show(GLuint scene, int w, int h, GLuint layer, GLuint fbo, int x, int y, int dw, int dh, bool flip);
void up_state(unsigned* units, unsigned* samplers);     // forget what was bound where
