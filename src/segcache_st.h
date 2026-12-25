/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The cutscene polygon cache's records (video_st.cpp keeps them), for
 * the two that draw from it: video_st.cpp's assembler, and deep_st.cpp
 * on a TT or a Falcon.
 */

#ifndef SEGCACHE_ST_H__
#define SEGCACHE_ST_H__

#include "video_st.h"

struct SegEntry {
	const void *key;
	SegEntry *next;
	int16_t ytop, rows;          // relative to the shape's origin
	int16_t xlo, xhi;            // vertex x extent, likewise
	// rows spans follow: each row's xl <= xr (words, from the origin)
};
enum { kSegBuckets = 256 };

// segHit's context (offsets in the asm): the page and clip of the
// shape being drawn, its colour tables, and the box its hits grow
struct SegCtx {
	unsigned long pv;            // a bake's priority word (sp_go's mode 1)
	uint8_t *layer;
	const uint8_t *remap;
	const unsigned long *fill01, *fill23;
	SegEntry **hash;
	unsigned long lim;
	int16_t crx, cry, xmaxv, ylast;
	int16_t bxlo, bxhi, by0, by1;
	uint32_t hits;
	uint8_t bake, pad[3];        // fill in mode 1, marking coverage
};
extern "C" SegCtx g_segCtx;

#endif // SEGCACHE_ST_H__
