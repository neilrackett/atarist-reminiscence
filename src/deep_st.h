/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The ST build on a TT or a Falcon ("deep"): the Amiga's own colours in
 * place of 16 chosen from them, on a 320x240 screen.
 *
 * Everything the game draws takes its colours from one bank of sixteen:
 * the Amiga's background palette or its object palette, the text's, the
 * extra one level 2 has. So the ST's four-plane kernels need no change:
 * the map from logical to hardware colours (ST_getRemap) gives each
 * colour its own place in its bank, in the low four bits, and the bank
 * in the two above, and what is left to do is to say which bank a pixel
 * is in - two planes more, set or cleared under the shape's mask as the
 * priority plane is. They follow the priority plane in a layer, a long a
 * group: the first bank bit's word, then the second's.
 *
 * Each drawing call of video_st.cpp and spritecache_st.cpp does its four
 * planes as on an ST and then, on a TT or a Falcon, calls its twin here
 * for the two. This file is compiled for the 68020 and up: nothing in it
 * may be called, or even run past, on an ST.
 */

#ifndef DEEP_ST_H__
#define DEEP_ST_H__

#include "intern.h"

#ifdef ST_PLANAR

#include <stdio.h>
#include "video_st.h"
#include "segcache_st.h"

// a TT or a Falcon is showing the Amiga's colours (set before the first
// layer is allocated, and never changed)
extern bool g_deep;
// ... and the drawing is on a layer, not a shape sprite's bake, which
// marks coverage and has no bank planes behind it
extern bool g_deepDraw;

enum {
	kDeepRowBytes = 64,
	kDeepPlaneBytes = kDeepRowBytes * kSTLayerH,
	kDeepLayerSize = kSTLayerSize + kDeepPlaneBytes
};

static inline int ST_layerBytes() {
	return g_deep ? (int)kDeepLayerSize : (int)kSTLayerSize;
}

// the bank planes under pixel (x, y): x may be off the layer
static inline uint32_t *deepPtr(uint8_t *layer, int x, int y) {
	return (uint32_t *)(layer + kSTLayerSize + y * kDeepRowBytes + ((x >> 4) << 2));
}

// a logical colour's bank, from its hardware one
static inline int deepBank(uint8_t v) {
	return v >> 4;
}

void deepFillRect(uint8_t *layer, int x, int y, int w, int h, int bank);
// ST_fillArea's run list
void deepFillArea(uint8_t *layer, const int16_t *pts, int crx, int cry, int crw, int bank);
// a shadow's: the chunky pixel |= colour8 & 0xF8, all of it
void deepOrArea(uint8_t *layer, const int16_t *pts, int crx, int cry, int crw, uint8_t colour8);
void deepGlyph(uint8_t *layer, const uint8_t *rows, int x, int y, int bank);
// a room tile's cells (ST_amigaTile8) at unit bx of row y
void deepTile(uint8_t *layer, int bx, int y, const uint8_t *cells, int bank);
// a chunky sprite, as ST_drawSprite takes it; before its planes, whose
// drawing may mark the priority plane this reads
void deepChunky(uint8_t *layer, const uint8_t *src, int pitch, int x, int y, int w, int h, bool xflip, bool under, int bank);
// a baked one: its mask, a bit set where the layer is kept
void deepMasked(uint8_t *layer, const uint16_t *mask, int groups, int rows, int x, int y, bool under, int bank);
// the same sprite, planes and bank in one pass; the shift is one
// instruction here, so no copy shifted to its phase is wanted. It leaves
// the priority plane as it is.
void deepBlit(uint8_t *layer, const uint16_t *planes, const uint16_t *mask, int groups, int rows, int x, int y, bool under, int bank);
// boxes of whole groups, layer to layer
void deepCopyRows(uint8_t *dst, const uint8_t *src, int g, int y, int groups, int h);
void deepClear(uint8_t *layer, int y0, int y1, int bank);

// The cutscene polygon cache's drawing (video_st.cpp), planes and bank in
// one pass: rows of spans from (xo, y), clipped to [xlo, xhi]
void deepSpans(uint8_t *layer, const int16_t *spans, int rows, int xo, int y, int xlo, int xhi, uint8_t v);
// segHit and segWalk over it, but for a bake's
int deepSegHit(const void *key, int x, int y, uint8_t colour8);
int deepSegWalk(SegWalk *w);
// shpBlit with the bank: where is the box's first group and row
void deepShape(uint8_t *layer, const uint16_t *ops, int g, int y, int rows, int bank);

// the page to the screen, 16 bytes a group: planes 0-3 and the bank as
// planes 4 and 5. second is the way to a row's other line on a TT, 0 on
// a Falcon.
void deepPush(uint8_t *dst, int stride, int second, const uint8_t *layer, int g, int y, int groups, int rows);
// the same planes from one page of the display to another
void deepPageRows(uint8_t *dst, const uint8_t *src, int stride, int second, int groups, int rows);

// The screen (systemstub_deep.cpp)
class SystemStub;
struct STPalette;
SystemStub *SystemStub_Deep_create();
// the map for the colours in force (STPalette::buildRemap)
void ST_deepRemap(STPalette *p);
// where a room's palettes put each logical entry among the Amiga's 32
// (ST_setAmigaColourMap); null for the title's own
void ST_deepSlots(const uint8_t *amiga256);
// which half of the object palette the monsters' eight entries are
void ST_deepMonster(int half);
uint32_t ST_deepPaletteHash();
int ST_deepDiffRow(const uint8_t *layer, int y0);
void ST_deepScreenTimes(uint32_t *flipMs);
void ST_deepDumpFrame(FILE *fp);

#else
// the experimental build has the ST's colours and none of this
enum { g_deep = 0 };
struct STPalette;
static inline void ST_deepRemap(STPalette *) {}
static inline void ST_deepSlots(const uint8_t *) {}
#endif // ST_PLANAR

#endif // DEEP_ST_H__
