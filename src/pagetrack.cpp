
/*
 * REminiscence - Flashback interpreter
 * Atari port Copyright (C) 2026 Neil Rackett
 *
 * Cutscene page tracking (see pagetrack.h).
 */

#ifdef ATARIST

#include "pagetrack.h"

int16_t g_bandY0 = 0, g_bandY1 = kSTLayerH;
int16_t g_bandFill = -1;
bool g_trk;
uint8_t *g_trkPage[2];
uint8_t *g_trkAux;
TrkBox g_trkBox[2];
TrkBox g_scrBox;

// group-rows the drawing on a tracked page touched, box by box (the
// per-frame stats: what one box per page costs against these)
uint32_t g_stCutTouchGR;
bool g_stCutStats;

static void markBand(TrkBox *b) {
	boxAdd(b, 0, 16, g_bandY0, g_bandY1);
}

const TrkBox *ST_pageCopyBox(uint8_t *dst, const uint8_t *src) {
	static TrkBox r;
	TrkBox *move = &r;
	if (!g_trk) {
		return 0;
	}
	TrkBox *bd = trkBoxOf(dst);
	TrkBox *bs = trkBoxOf(src);
	if (src == g_trkAux && bd) {
		// the restore: put back what this page drew over
		*move = *bd;
		boxClear(bd);
	} else if (dst == g_trkAux && bs) {
		// a new background: it moves only where src differed,
		// and everything else now differs from it there too
		*move = *bs;
		boxUnion(&g_trkBox[bs == &g_trkBox[0] ? 1 : 0], bs);
		boxUnion(&g_scrBox, bs);
		boxClear(bs);
	} else if (bd && bs) {
		// page to page: they differ only where either differs
		// from the background
		*move = *bd;
		boxUnion(move, bs);
		*bd = *bs;
	} else {
		return 0;
	}
	if (move->y0 < g_bandY0) move->y0 = g_bandY0;
	if (move->y1 > g_bandY1) move->y1 = g_bandY1;
	return move;
}

void ST_pageClear(const uint8_t *layer, int fill) {
	if (g_bandFill >= 0 && fill != g_bandFill) {
		// the rows outside the band are in the old colour on every
		// page: from here on the band is the whole page
		g_bandY0 = 0;
		g_bandY1 = kSTLayerH;
	}
	if (g_trk) {
		// nothing is known about how a cleared page compares with
		// the background; a cleared background, likewise the others
		if (layer == g_trkAux) {
			markBand(&g_trkBox[0]);
			markBand(&g_trkBox[1]);
			markBand(&g_scrBox);
		} else if (TrkBox *b = trkBoxOf(layer)) {
			markBand(b);
		}
	}
}

void ST_pageBandStart(int y0, int y1, uint8_t colour8, uint8_t *front, uint8_t *back, uint8_t *aux) {
	g_bandY0 = (int16_t)(y0 < 0 ? 0 : y0);
	g_bandY1 = (int16_t)(y1 > kSTLayerH ? kSTLayerH : y1);
	g_bandFill = ST_getRemap()[colour8];
	g_trk = true;
	g_trkPage[0] = front;
	g_trkPage[1] = back;
	g_trkAux = aux;
	boxClear(&g_trkBox[0]);
	boxClear(&g_trkBox[1]);
	boxClear(&g_scrBox);
}

void ST_pageBandEnd() {
	g_bandY0 = 0;
	g_bandY1 = kSTLayerH;
	g_bandFill = -1;
	g_trk = false;
	g_trkPage[0] = g_trkPage[1] = g_trkAux = 0;
}

bool ST_pageShowRect(const uint8_t *page, bool full, int *x, int *y, int *w, int *h) {
	// untracked (no band in force): the whole page, as a band would be
	const TrkBox *bp = g_trk ? trkBoxOf(page) : 0;
	TrkBox r;
	if (full || !bp) {
		r.g0 = 0; r.g1 = 16; r.y0 = 0; r.y1 = kSTLayerH;
	} else {
		r = *bp;
		boxUnion(&r, &g_scrBox);
		if (r.y0 < g_bandY0) r.y0 = g_bandY0;
		if (r.y1 > g_bandY1) r.y1 = g_bandY1;
	}
	if (bp) {
		g_scrBox = *bp;
	}
	if (r.y0 >= r.y1 || r.g0 >= r.g1) {
		return false;
	}
	// the exact width: every width has a movem path now (copyRowN),
	// so widening a wide box to whole rows only copies clean groups
	*x = r.g0 * 16;
	*w = (r.g1 - r.g0) * 16;
	*y = r.y0;
	*h = r.y1 - r.y0;
	return true;
}


#endif // ATARIST
