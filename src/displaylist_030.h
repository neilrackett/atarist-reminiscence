/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The 030 build's sprites in play: decoded frames kept, and a frame's
 * draws redrawn only where they changed (displaylist_030.cpp).
 */

#ifndef DISPLAYLIST_030_H__
#define DISPLAYLIST_030_H__

#include "intern.h"

struct Game;

// before any level's data is loaded (see kept frames)
void ST_framesInit(Game *game);

// A character's frame, an object's piece or an icon (kSprKind*), its
// w by h pixels from `src` (an icon's number + 1) at x, y on the front
// layer: mirrored or not, over the scenery's front or, with prio,
// behind it. Written down inside a listed frame, drawn at once outside.
void ST_drawFrame(int kind, const uint8_t *src, int w, int h, int x, int y, bool mirror, bool prio, uint8_t colMask);
// the same for a character of text; false when the caller must draw it
bool ST_listGlyph(const uint8_t *fnt, uint8_t color, uint8_t chr, int x, int y);

// A gameplay frame: begin before the logic runs, end once everything is
// drawn and before Video::updateScreen, pushed after it; abort if it
// will not be drawn.
void ST_listBegin();
void ST_listEnd();
void ST_listPushed();
void ST_listAbort();
// what is written down so far is drawn now, and the rest of the frame
// as it comes: the bytes the list names are about to be replaced
void ST_listFlush();
bool ST_listing();

#endif
