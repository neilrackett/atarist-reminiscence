/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The 030 build's sprites in play: decoded frames kept, and a frame's
 * draws redrawn only where they changed.
 */

#ifdef ATARIST_030

#include "displaylist_030.h"
#include "game.h"
#include "video_st.h"

static Game *g_game;

// --- kept frames ----------------------------------------------------

// The 030 build keeps the last frames it decoded to chunky, where
// upstream decodes a character's frame and every object piece again
// each time it draws one: with video.cpp's table decoders that was
// still 3.2ms of a Falcon's 26ms frame in play, as a walk cycle is a
// dozen frames, and on a 68000 (make experimental) 8ms of a Mega STE's
// 59ms frame. A frame is named as the ST build's bakes name theirs, by
// its bytes' address and the epochs that move when those bytes are
// replaced (Resource::_stBankEpoch, _stMonsterEpoch). 162K from the
// heap, taken before any level's data so that it never sits between
// one level's and the next; without it, every frame is decoded into
// the scratch buffer as before. The inventory's icon is drawn every
// frame too, and decoding it was 0.7ms of a Falcon's 19.
//
// With a frame goes the box its pixels are in: only that is drawn,
// marked and so restored and pushed (with the icon, 14% of a frame).
namespace {
// a character's frame is at most 32 by 127 and an object's piece 32 by
// 32, so each fits its slot
enum { kCfSpmN = 24, kCfSpmShift = 12, kCfSpcN = 64, kCfSpcShift = 10 };
struct CfEntry {
	const uint8_t *src;
	uint32_t epoch;
	uint16_t w, h;
	const uint8_t *pixels;
	uint8_t x0, y0, x1, y1;     // the box, in fours across; x1 and y1 are past it
};
CfEntry g_cfSpm[kCfSpmN], g_cfSpc[kCfSpcN];
uint8_t *g_cfMem;
uint8_t g_cfNextSpm, g_cfNextSpc;
}

void ST_framesInit(Game *game) {
	g_game = game;
	if (!(g_options.ab & kAb030NoKeptFrames)) {
		g_cfMem = (uint8_t *)malloc((kCfSpmN << kCfSpmShift) + (kCfSpcN << kCfSpcShift));
	}
}

static void frameBox(CfEntry *e) {
	const uint32_t *p = (const uint32_t *)e->pixels;
	const int n = e->w >> 2;
	uint32_t cols[8] = { 0 };
	e->x0 = e->x1 = e->y0 = e->y1 = 0;
	for (int y = 0; y < e->h; ++y) {
		uint32_t row = 0;
		for (int i = 0; i < n; ++i) {
			const uint32_t v = *p++;
			cols[i] |= v;
			row |= v;
		}
		if (row != 0) {
			if (e->y1 == 0) {
				e->y0 = (uint8_t)y;
			}
			e->y1 = (uint8_t)(y + 1);
		}
	}
	if (e->y1 != 0) {
		int a = 0, b = n;
		while (cols[a] == 0) {
			++a;
		}
		while (cols[b - 1] == 0) {
			--b;
		}
		e->x0 = (uint8_t)(a << 2);
		e->x1 = (uint8_t)(b << 2);
	}
}

// what the bytes at `src` are now: a frame decoded from them is right
// for as long as this stays
static inline uint32_t frameEpoch(int kind, const uint8_t *src) {
	const Resource &res = g_game->_res;
	// Conrad's frames never move, so only a monster's need their epoch
	return kind != kSprKindSPM ? res._stBankEpoch : res.ST_inPerso(src) ? 0 : res._stMonsterEpoch;
}

// a frame decoded: from the frames kept, or decoded now
static const CfEntry *keptFrame(int kind, const uint8_t *src, uint32_t epoch, int w, int h) {
	static CfEntry one;
	Game *g = g_game;
	const bool spm = kind == kSprKindSPM;
	CfEntry *e = &one;
	uint8_t *dst = g->_res._scratchBuffer;
	if (g_cfMem) {
		e = spm ? g_cfSpm : g_cfSpc;
		for (int i = spm ? kCfSpmN : kCfSpcN; --i >= 0; ++e) {
			if (e->src == src && e->epoch == epoch && e->w == w && e->h == h) {
				return e;
			}
		}
		if (spm) {
			e = &g_cfSpm[g_cfNextSpm];
			dst = g_cfMem + (g_cfNextSpm << kCfSpmShift);
			g_cfNextSpm = (uint8_t)((g_cfNextSpm + 1) % kCfSpmN);
		} else {
			e = &g_cfSpc[g_cfNextSpc];
			dst = g_cfMem + (kCfSpmN << kCfSpmShift) + (g_cfNextSpc << kCfSpcShift);
			g_cfNextSpc = (uint8_t)((g_cfNextSpc + 1) % kCfSpcN);
		}
	}
	e->src = src;
	e->epoch = epoch;
	e->w = (uint16_t)w;
	e->h = (uint16_t)h;
	e->pixels = dst;
	switch (kind) {
	case kSprKindSPM:
		g->_vid.AMIGA_decodeSpm(src, dst);
		break;
	case kSprKindSPC:
		g->_vid.AMIGA_decodeSpc(src, w, h, dst);
		break;
	default:
		g->decodeIconAmiga((uint8_t)((uintptr_t)src - 1), dst);
		break;
	}
	frameBox(e);
	return e;
}

// --- the display list -----------------------------------------------

// As the ST build's (displaylist_st.cpp, which has the reasoning): a
// gameplay frame's draws on the front layer are written down, compared
// with the last frame's, and only the blocks where the two part are put
// back from the room, redrawn and pushed, with everything that overlaps
// them. Where every draw has its twin the front layer and the screen
// hold the frame already. Here the pixels are the kept frames', and a
// twin brings its place on the layer with it, so an object that stands
// still costs one compare of 16 bytes.
namespace {
enum { kListMax = 160, kLookAhead = 8, kGlyph = 0xFF };
enum { kMirror = 1, kPrio = 2 };                 // DrawEntry::how, under the colour bank
struct DrawEntry {
	// what is drawn and where: two entries with these 16 bytes the same
	// are the same pixels
	const uint8_t *src;         // the frame's bytes (ST_drawFrame), or the font
	uint32_t epoch;             // frameEpoch, or the character
	int16_t x, y;
	uint8_t w, h;
	uint8_t kind;               // kSprKind*, or kGlyph
	uint8_t how;                // the colour bank's high bits, kMirror, kPrio; a glyph's colour
	// the blocks it covers, none of them where cols is 0
	uint32_t cols;
	uint8_t by0, by1;
	uint8_t matched;            // has a twin in the other list
	uint8_t in;                 // redrawn this frame
	const CfEntry *frame;       // where its pixels were
	uint32_t pad;               // 32 bytes: an index is a shift, not a multiply
};
typedef char DrawEntrySizeCheck[(sizeof(DrawEntry) == 32) ? 1 : -1];

DrawEntry g_list[2][kListMax];
int g_cur;                      // the list being written
DrawEntry *g_next;              // where its next entry goes
DrawEntry *g_prev, *g_prevEnd;  // the last frame's: from its first entry that may still have a twin
int g_prevN;
bool g_listing;
bool g_flushed;                 // drawn early this frame; the rest went straight to the layer
bool g_valid;                   // the front layer is the room and the last frame's list

// a frame's visible part
struct Clip {
	const uint8_t *src;
	int x, y, w, h;
};
}

static bool clipFrame(const DrawEntry *e, const CfEntry *f, Clip *c) {
	const bool mirror = (e->how & kMirror) != 0;
	int w = f->x1 - f->x0, h = f->y1 - f->y0;
	int x = e->x + (mirror ? f->w - f->x1 : f->x0);
	int y = e->y + f->y0;
	const uint8_t *src = f->pixels + f->y0 * f->w + (mirror ? f->x1 - 1 : f->x0);
	if (x < 0) {
		src -= mirror ? -x : x;
		w += x;
		x = 0;
	}
	if (y < 0) {
		src -= y * f->w;
		h += y;
		y = 0;
	}
	if (w > Video::GAMESCREEN_W - x) {
		w = Video::GAMESCREEN_W - x;
	}
	if (h > Video::GAMESCREEN_H - y) {
		h = Video::GAMESCREEN_H - y;
	}
	c->src = src;
	c->x = x;
	c->y = y;
	c->w = w;
	c->h = h;
	return w > 0 && h > 0;
}

// the blocks of x to x1, y to y1, all on the layer
static inline void cover(DrawEntry *e, int x, int y, int x1, int y1) {
	e->cols = (0xFFFFFFFFUL << (x >> 3)) & (0xFFFFFFFFUL >> (31 - (x1 >> 3)));
	e->by0 = (uint8_t)(y >> 3);
	e->by1 = (uint8_t)(y1 >> 3);
}

static void place(DrawEntry *e) {
	e->cols = 0;
	e->by0 = 1;
	e->by1 = 0;
	if (e->kind == kGlyph) {
		// upstream's text is never off the layer, but for the marks it
		// cuts at the edges
		const int x = MAX<int>(e->x, 0), y = MAX<int>(e->y, 0);
		const int x1 = MIN<int>(e->x + 7, Video::GAMESCREEN_W - 1), y1 = MIN<int>(e->y + 7, Video::GAMESCREEN_H - 1);
		if (x <= x1 && y <= y1) {
			cover(e, x, y, x1, y1);
		}
		return;
	}
	Clip c;
	e->frame = keptFrame(e->kind, e->src, e->epoch, e->w, e->h);
	if (clipFrame(e, e->frame, &c)) {
		cover(e, c.x, c.y, c.x + c.w - 1, c.y + c.h - 1);
	}
}

static void draw(const DrawEntry *e) {
	Video &vid = g_game->_vid;
	if (e->kind == kGlyph) {
		vid.AMIGA_drawStringChar(vid._frontLayer, Video::GAMESCREEN_W, e->x, e->y, e->src, e->how, (uint8_t)e->epoch);
		return;
	}
	// its slot may have gone to another frame since
	const CfEntry *f = e->frame;
	if (!g_cfMem || f->src != e->src || f->epoch != e->epoch || f->w != e->w || f->h != e->h) {
		f = keptFrame(e->kind, e->src, e->epoch, e->w, e->h);
	}
	Clip c;
	if (!clipFrame(e, f, &c)) {
		return;
	}
	uint8_t *dst = vid._frontLayer + c.y * Video::GAMESCREEN_W + c.x;
	const uint8_t colMask = e->how & 0xF0;
	switch (e->how & (kMirror | kPrio)) {
	case 0:
		vid.drawSpriteSub1(c.src, dst, f->w, c.h, c.w, colMask);
		break;
	case kMirror:
		vid.drawSpriteSub2(c.src, dst, f->w, c.h, c.w, colMask);
		break;
	case kPrio:
		vid.drawSpriteSub3(c.src, dst, f->w, c.h, c.w, colMask);
		break;
	default:
		vid.drawSpriteSub4(c.src, dst, f->w, c.h, c.w, colMask);
		break;
	}
}

static inline void addBlocks(uint32_t *R, const DrawEntry *e) {
	for (int j = e->by0; j <= e->by1; ++j) {
		R[j] |= e->cols;
	}
}

static inline bool hitsBlocks(const uint32_t *R, const DrawEntry *e) {
	for (int j = e->by0; j <= e->by1; ++j) {
		if (R[j] & e->cols) {
			return true;
		}
	}
	return false;
}

static inline bool same(const DrawEntry *a, const DrawEntry *b) {
	const uint32_t *p = (const uint32_t *)a, *q = (const uint32_t *)b;
	return p[0] == q[0] && p[2] == q[2] && p[3] == q[3] && p[1] == q[1];
}

// the entry just written at g_next: its twin's place, if the last frame
// has one a few entries on from the last twin - one thing appearing or
// vanishing should not unpair everything after it - or worked out
static void take(DrawEntry *e) {
	e->matched = 0;
	e->in = 0;
	DrawEntry *end = g_prev + kLookAhead;
	if (end > g_prevEnd) {
		end = g_prevEnd;
	}
	for (DrawEntry *p = g_prev; p < end; ++p) {
		if (same(e, p)) {
			e->matched = p->matched = 1;
			e->cols = p->cols;
			e->by0 = p->by0;
			e->by1 = p->by1;
			e->frame = p->frame;
			g_prev = p + 1;
			++g_next;
			return;
		}
	}
	place(e);
	++g_next;
}

void ST_drawFrame(int kind, const uint8_t *src, int w, int h, int x, int y, bool mirror, bool prio, uint8_t colMask) {
	DrawEntry now;
	if (g_listing && g_next == g_list[g_cur] + kListMax) {
		ST_listFlush();
	}
	DrawEntry *e = g_listing ? g_next : &now;
	e->src = src;
	e->epoch = frameEpoch(kind, src);
	e->x = (int16_t)x;
	e->y = (int16_t)y;
	e->w = (uint8_t)w;
	e->h = (uint8_t)h;
	e->kind = (uint8_t)kind;
	e->how = (uint8_t)(colMask | (mirror ? kMirror : 0) | (prio ? kPrio : 0));
	if (g_listing) {
		take(e);
	} else {
		place(e);
		draw(e);
		addBlocks(g_game->_vid._blkTwo, e);
	}
}

bool ST_listGlyph(const uint8_t *fnt, uint8_t color, uint8_t chr, int x, int y) {
	if (g_listing && g_next == g_list[g_cur] + kListMax) {
		ST_listFlush();
	}
	if (!g_listing) {
		return false;
	}
	DrawEntry *e = g_next;
	e->src = fnt;
	e->epoch = chr;
	e->x = (int16_t)x;
	e->y = (int16_t)y;
	e->w = e->h = 8;
	e->kind = kGlyph;
	e->how = color;
	take(e);
	return true;
}

bool ST_listing() {
	return g_listing;
}

void ST_listBegin() {
	g_next = g_list[g_cur];
	g_prev = g_list[g_cur ^ 1];
	g_prevEnd = g_prev + g_prevN;
	g_flushed = false;
	g_listing = true;
}

void ST_listAbort() {
	g_listing = false;
	g_valid = false;
}

// the front layer from the room and everything written down
static void drawWhole() {
	Video &vid = g_game->_vid;
	memcpy(vid._frontLayer, vid._backLayer, vid._layerSize);
	for (const DrawEntry *e = g_list[g_cur]; e < g_next; ++e) {
		draw(e);
	}
	vid._fullRefresh = true;
}

void ST_listFlush() {
	if (g_listing) {
		g_listing = false;
		g_flushed = true;
		drawWhole();
	}
}

void ST_listEnd() {
	Video &vid = g_game->_vid;
	g_listing = false;
	if (g_flushed) {
		g_valid = false;             // the list is only part of the frame
		return;
	}
	DrawEntry *const C = g_list[g_cur], *const cEnd = g_next;
	if (!g_valid || vid._restoreAll || vid._updates != vid._playUpdates || (g_options.ab & kAbNoDisplayList)) {
		// a new room, or something else has had the front layer: a
		// cutscene, a menu, the inventory, a story text
		drawWhole();
	} else {
		// what must be redrawn: anything drawn outside a listed frame,
		// and every entry, old or new, without a twin
		uint32_t *const R = vid._blkTwo;
		for (const DrawEntry *p = g_list[g_cur ^ 1]; p < g_prevEnd; ++p) {
			if (!p->matched) {
				addBlocks(R, p);
			}
		}
		for (DrawEntry *c = C; c < cEnd; ++c) {
			if (!c->matched) {
				addBlocks(R, c);
				c->in = 1;
			}
		}
		uint32_t cols = 0;
		for (int j = 0; j < Video::kBlockRows; ++j) {
			cols |= R[j];
		}
		if (cols != 0) {
			// and everything that overlaps those, until it closes: an
			// entry touching the region is redrawn whole
			bool grew;
			do {
				grew = false;
				for (DrawEntry *c = C; c < cEnd; ++c) {
					if (!c->in && (c->cols & cols) && hitsBlocks(R, c)) {
						addBlocks(R, c);
						cols |= c->cols;
						c->in = 1;
						grew = true;
					}
				}
			} while (grew);
			vid.restoreBlocks(R);
			for (const DrawEntry *c = C; c < cEnd; ++c) {
				if (c->in) {
					draw(c);
				}
			}
		}
	}
	// the next frame's twins are looked for in this one
	for (DrawEntry *c = C; c < cEnd; ++c) {
		c->matched = 0;
	}
	g_prevN = cEnd - C;
	g_cur ^= 1;
	g_valid = true;
}

// the screen shows the front layer: nothing is owed
void ST_listPushed() {
	Video &vid = g_game->_vid;
	memset(vid._blkTwo, 0, sizeof(vid._blkTwo));
	memset(vid._blkOne, 0, sizeof(vid._blkOne));
	vid._restoreAll = false;
	vid._playUpdates = vid._updates;
}

#endif
