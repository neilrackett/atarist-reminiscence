/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The display list's entries (see displaylist_st.cpp), for the two
 * modules that write them: displaylist_st.cpp, and spritecache_st.cpp,
 * which writes a sprite's in ST_sprDraw itself - two of every three
 * sprites drawn are only written down, and through a call into the
 * other module each paid for its arguments twice and its registers three
 * times over.
 */

#ifndef DISPLAYLIST_ST_H__
#define DISPLAYLIST_ST_H__

#include "video_st.h"

// A frame draws a few dozen things at most - sprites, an icon or two, a
// line of text; one that draws more is redrawn whole
enum { kDlMax = 160 };

struct DlEntry {
	const uint8_t *data;        // sprite bytes, or the glyph's pixels
	uint32_t ident;             // sprite identity, or the glyph's pitch
	int16_t x, y;
	uint16_t hash;              // the fields below folded, compared first
	uint16_t bmask;             // block columns covered
	uint8_t by0, by1;           // block rows covered
	uint8_t type;               // 0 sprite, 1 glyph
	uint8_t kind;               // sprite kind
	uint8_t w, h;
	uint8_t colMask;            // sprite colour bank
	uint8_t token;              // sprite palette token, or the glyph's hardware colour
	uint8_t flags;              // kSTSprite*
	uint8_t setPrio;
	uint8_t matched;            // has a twin in the other frame
	uint8_t in;                 // redrawn this frame
	uint8_t pad[4];             // 32 bytes: an index is a shift, not a multiply
};
typedef char DlEntrySizeCheck[(sizeof(DlEntry) == 32) ? 1 : -1];

extern DlEntry *g_dlNext;       // where the frame's next entry goes
extern DlEntry *g_dlEnd;

// the list is full: what it holds is drawn now, and nothing more is
// written this frame (ST_dlFlushNow) - whoever asked draws it directly
void ST_dlFull();

// What entry e covers: [x, x+w) x [y, y+h), some of it on the layer.
// 16-bit throughout: as ints gcc 4.6 kept most of it on the stack.
static inline __attribute__((always_inline)) void dlPlace(DlEntry *e, int16_t x, int16_t y, int16_t w, int16_t h) {
	e->x = x;
	e->y = y;
	int16_t x1 = (int16_t)(x + w - 1), y1 = (int16_t)(y + h - 1);
	if (x < 0) {
		x = 0;
	}
	if (y < 0) {
		y = 0;
	}
	if (x1 > kSTLayerW - 1) {
		x1 = kSTLayerW - 1;
	}
	if (y1 > kSTLayerH - 1) {
		y1 = kSTLayerH - 1;
	}
	e->by0 = (uint8_t)(y >> 3);
	e->by1 = (uint8_t)(y1 >> 3);
	e->bmask = (uint16_t)(kSTColsFrom[x >> 4] & kSTColsTo[x1 >> 4]);
}

// compared before the fields; the same function every frame is all it
// needs (shifts by 16 are a swap)
static inline uint16_t dlEntryHash(const DlEntry *e) {
	const uint32_t d = (uint32_t)e->data;
	return (uint16_t)((uint16_t)(d >> 2) ^ (uint16_t)(d >> 16) ^ (uint16_t)e->x ^ (uint16_t)(e->y << 7)
	                  ^ (uint16_t)(e->token << 3) ^ e->flags ^ (uint16_t)e->ident);
}

#endif
