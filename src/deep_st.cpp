/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The two bank planes a layer has on a TT or a Falcon, and what is drawn
 * there in one pass with them (deep_st.h). Compiled for the 68020 and up.
 */

#ifdef ATARIST

#include "deep_st.h"
#include "pagetrack.h"
#include "util.h"

// two bits of a colour, as a bank is, as a long of their two planes: the
// first bit's word, the second's
static const uint32_t kSel[4] = { 0, 0xFFFF0000u, 0x0000FFFFu, 0xFFFFFFFFu };

// What a row's first group keeps left of pixel x & 15, and then what its
// last keeps right of it: both words of a long.
#define KEEP(m) ((uint32_t)(m) * 0x10001u)
static const uint32_t kKeep[32] = {
	KEEP(0x0000), KEEP(0x8000), KEEP(0xC000), KEEP(0xE000), KEEP(0xF000), KEEP(0xF800), KEEP(0xFC00), KEEP(0xFE00),
	KEEP(0xFF00), KEEP(0xFF80), KEEP(0xFFC0), KEEP(0xFFE0), KEEP(0xFFF0), KEEP(0xFFF8), KEEP(0xFFFC), KEEP(0xFFFE),
	KEEP(0x7FFF), KEEP(0x3FFF), KEEP(0x1FFF), KEEP(0x0FFF), KEEP(0x07FF), KEEP(0x03FF), KEEP(0x01FF), KEEP(0x00FF),
	KEEP(0x007F), KEEP(0x003F), KEEP(0x001F), KEEP(0x000F), KEEP(0x0007), KEEP(0x0003), KEEP(0x0001), KEEP(0x0000)
};

// pixels [x & 15, 15] and [0, x & 15] of a group
static inline uint32_t from(int x) {
	return ~kKeep[x & 15];
}
static inline uint32_t to(int x) {
	return ~kKeep[16 + (x & 15)];
}

static inline uint32_t twice(uint16_t m) {
	return ((uint32_t)m << 16) | m;
}

static inline void put(uint32_t *p, uint32_t m, uint32_t sel) {
	*p ^= (*p ^ sel) & m;
}

// [xa, xb] of the row at p, its first group's long
static inline void fillSpan(uint32_t *row, int xa, int xb, uint32_t sel) {
	uint32_t *p = row + (xa >> 4);
	int n = (xb >> 4) - (xa >> 4);
	const uint32_t lm = from(xa), rm = to(xb);
	if (n == 0) {
		put(p, lm & rm, sel);
		return;
	}
	put(p, lm, sel);
	++p;
	while (--n > 0) {
		*p++ = sel;
	}
	put(p, rm, sel);
}

void deepFillRect(uint8_t *layer, int x, int y, int w, int h, int bank) {
	uint32_t *row = deepPtr(layer, 0, y);
	for (; --h >= 0; row += kDeepRowBytes / 4) {
		fillSpan(row, x, x + w - 1, kSel[bank]);
	}
}

// one pixel, planes, bank and priority: ST_drawPoint, on the layer
void deepPoint(uint8_t *layer, int x, int y, uint8_t v, bool prio) {
	const uint32_t m = 0x80008000u >> (x & 15);
	uint32_t *p = (uint32_t *)(layer + y * kSTRowBytes) + (x >> 4) * 2;
	put(p, m, kSel[v & 3]);
	put(p + 1, m, kSel[(v >> 2) & 3]);
	put(deepPtr(layer, x, y), m, kSel[v >> 4]);
	uint16_t *pr = (uint16_t *)(layer + kSTPlaneBytes + y * kSTPrioRowBytes) + (x >> 4);
	*pr = prio ? (uint16_t)(*pr | m) : (uint16_t)(*pr & ~m);
}

// A run list's row y, pixels [x1, x2] of the clip rect, cut to it and to
// the layer: [*a, *b], or false where nothing of it shows
static inline bool clipRun(int y, int x1, int x2, int crx, int crw, int *a, int *b) {
	*a = MAX(crx + x1, 0);
	*b = MIN(crx + MIN(x2, crw - 1), kSTLayerW - 1);
	return *a <= *b && (unsigned)y < (unsigned)kSTLayerH;
}

void deepFillArea(uint8_t *layer, const int16_t *pts, int crx, int cry, int crw, int bank) {
	int y = cry + *pts++;
	const uint32_t sel = kSel[bank];
	uint32_t *row = deepPtr(layer, 0, y);
	for (int x1; (x1 = *pts++) >= 0; ++y, row += kDeepRowBytes / 4) {
		int a, b;
		if (clipRun(y, x1, *pts++, crx, crw, &a, &b)) {
			fillSpan(row, a, b, sel);
		}
	}
}

void deepOrArea(uint8_t *layer, const int16_t *pts, int crx, int cry, int crw, uint8_t colour8) {
	int y = cry + *pts++;
	const int top = y;
	int lo = kSTLayerW, hi = -1;
	const uint32_t sel = kSel[(colour8 >> 4) & 3];
	const uint16_t p3 = (colour8 & 8) ? 0xFFFF : 0;
	for (int x1; (x1 = *pts++) >= 0; ++y) {
		int a, b;
		if (!clipRun(y, x1, *pts++, crx, crw, &a, &b)) {
			continue;
		}
		lo = MIN(lo, a);
		hi = MAX(hi, b);
		uint16_t *g = (uint16_t *)(layer + y * kSTRowBytes) + (a >> 4) * 4 + 3;
		uint32_t *d = deepPtr(layer, a, y);
		uint32_t m = from(a);
		for (int n = (b >> 4) - (a >> 4); n >= 0; --n) {
			if (n == 0) {
				m &= to(b);
			}
			*g |= (uint16_t)m & p3;
			*d++ |= m & sel;
			g += 4;
			m = 0xFFFFFFFFu;
		}
	}
	if (hi >= 0) {
		pageTouch(layer, lo, hi + 1, top, y);
	}
}

void deepGlyph(uint8_t *layer, const uint8_t *rows, int x, int y, int bank) {
	const uint32_t sel = kSel[bank];
	const int shift = 24 - (x & 15);
	uint32_t *p = deepPtr(layer, x, y);
	for (int r = 0; r < 8; ++r, p += kDeepRowBytes / 4) {
		const uint32_t m = (uint32_t)rows[r] << shift;
		if (m >> 16) {
			put(p, (m & 0xFFFF0000u) | (m >> 16), sel);
		}
		if ((uint16_t)m) {
			put(p + 1, (m << 16) | (uint16_t)m, sel);
		}
	}
}

void deepTile(uint8_t *layer, int bx, int y, const uint8_t *cells, int bank) {
	const uint32_t sel = kSel[bank];
	const int shift = (bx & 1) ? 0 : 8;
	uint32_t *p = deepPtr(layer, bx << 3, y);
	for (int r = 0; r < 8; ++r, p += kDeepRowBytes / 4, cells += 8) {
		put(p, twice((uint16_t)(cells[1] << shift)), sel);
	}
}

void deepChunky(uint8_t *layer, const uint8_t *src, int pitch, int x, int y, int w, int h, bool xflip, bool under, int bank) {
	const uint32_t sel = kSel[bank];
	const int step = xflip ? -1 : 1;
	for (int j = 0; j < h; ++j, src += pitch) {
		const int yy = y + j;
		if ((unsigned)yy >= (unsigned)kSTLayerH) {
			continue;
		}
		const uint8_t *s = src;
		uint32_t *p = deepPtr(layer, 0, yy);
		const uint16_t *pr = (const uint16_t *)(layer + kSTPlaneBytes + yy * kSTPrioRowBytes);
		for (int i = 0; i < w; ++i, s += step) {
			const int xx = x + i;
			if (*s != 0 && (unsigned)xx < (unsigned)kSTLayerW) {
				const uint16_t bit = 0x8000 >> (xx & 15);
				if (!under || !(pr[xx >> 4] & bit)) {
					put(p + (xx >> 4), twice(bit), sel);
				}
			}
		}
	}
}

// What the layer shows of a sprite, groups by rows of them, at (x, y): its
// rows from top on, and its groups first to last of those its bits touch,
// which are one more than it has when it is shifted
struct Shown {
	int y, rows, top;
	int g0, first, last;       // g0 where its first group goes: may be off the left
};
static inline bool shownOf(Shown *s, int groups, int rows, int x, int y) {
	s->top = y < 0 ? -y : 0;
	s->y = y + s->top;
	s->rows = MIN(y + rows, (int)kSTLayerH) - s->y;
	s->g0 = x >> 4;
	s->first = s->g0 < 0 ? -s->g0 : 0;
	s->last = MIN((x & 15) ? groups : groups - 1, kSTLayerW / 16 - 1 - s->g0);
	return s->rows > 0 && s->first <= s->last;
}

void deepMark(uint8_t *layer, const uint16_t *mask, int groups, int rows, int x, int y) {
	Shown v;
	if (!shownOf(&v, groups, rows, x, y)) {
		return;
	}
	const int phase = x & 15;
	mask += v.top * groups;
	uint16_t *pr = (uint16_t *)(layer + kSTPlaneBytes + v.y * kSTPrioRowBytes) + v.g0;
	for (; --v.rows >= 0; pr += kSTPrioRowBytes / 2, mask += groups) {
		uint32_t w = v.first ? (uint32_t)(uint16_t)~mask[v.first - 1] << 16 : 0;
		for (int g = v.first; g <= v.last; ++g, w <<= 16) {
			if (g < groups) {
				w |= (uint16_t)~mask[g];
			}
			const uint16_t m = (uint16_t)(w >> phase);
			if (m) {
				pr[g] |= m;
			}
		}
	}
}

// The shifted sprite, whole: rows of `bytes` of planes, a group more
// drawn than they hold. Two plane words turn at once: rotated right by
// the phase each word's low bits, the next group's, are at the top of
// the other, so a swap puts them where that group wants them (d2, d3).
// The extra group runs through the same code with nothing kept of what
// it reads. All of it, row to row, is inside the 68030's 256 bytes of
// instruction cache.
extern "C" void deepBlitShifted(const uint32_t *s, const uint16_t *mask, uint32_t *p, uint32_t *b, const uint16_t *pr,
	uint32_t sel, int phase, uint32_t low, int bytes, int rows, int pskip, int bskip, int prskip);
extern "C" void deepBlitShiftedUnder(const uint32_t *s, const uint16_t *mask, uint32_t *p, uint32_t *b, const uint16_t *pr,
	uint32_t sel, int phase, uint32_t low, int bytes, int rows, int pskip, int bskip, int prskip);

// this group's pair of words into d1, the next one's bits into prev
#define PAIR_SHIFT(prev) \
	"move.l (%a0)+,%d1\n\t" \
	"ror.l %d5,%d1\n\t" \
	"move.l %d1,%d7\n\t" \
	"eor.l " prev ",%d1\n\t" \
	"and.l %d6,%d1\n\t" \
	"eor.l " prev ",%d1\n\t" \
	"move.l %d7," prev "\n\t" \
	"swap " prev "\n\t"
// d1 under the mask d0
#define PAIR_MERGE(dst) \
	"move.l (" dst "),%d7\n\t" \
	"eor.l %d7,%d1\n\t" \
	"and.l %d0,%d1\n\t" \
	"eor.l %d7,%d1\n\t" \
	"move.l %d1,(" dst ")+\n\t"

#define BLIT_SHIFTED(name, UNDER, UNDERSKIP) \
	__asm__( \
	"	.text\n	.even\n	.globl _" name "\n_" name ":\n\t" \
	"movem.l %d2-%d7/%a2-%a6,-(%sp)\n\t" \
	"movem.l 48(%sp),%a0-%a5\n\t"        /* s mask p b pr sel */ \
	"exg %a4,%a5\n\t"                    /* a4 sel, a5 pr */ \
	"move.l 72(%sp),%d5\n\t" \
	"move.l 76(%sp),%d6\n" \
	"1:\t" \
	"moveq #0,%d2\n\t" \
	"moveq #0,%d3\n\t" \
	"moveq #-1,%d4\n\t" \
	"move.l %a0,%a6\n\t" \
	"add.l 80(%sp),%a6\n" \
	"2:\t" \
	"move.w (%a1)+,%d4\n" \
	"3:\t" \
	"move.l %d4,%d0\n\t"                 /* the group before's mask, and this one's */ \
	"lsr.l %d5,%d0\n\t" \
	"swap %d4\n\t" \
	UNDER \
	"not.w %d0\n\t" \
	"jbeq 6f\n\t" \
	"move.w %d0,%d1\n\t" \
	"swap %d0\n\t" \
	"move.w %d1,%d0\n\t" \
	"not.w %d1\n\t" \
	"jbeq 5f\n\t" \
	PAIR_SHIFT("%d2") \
	PAIR_MERGE("%a2") \
	PAIR_SHIFT("%d3") \
	PAIR_MERGE("%a2") \
	"move.l %a4,%d1\n\t" \
	PAIR_MERGE("%a3") \
	"cmp.l %a6,%a0\n\t" \
	"jbcs 2b\n\t" \
	"jbhi 8f\n" \
	"4:\t" \
	"move.w #-1,%d4\n\t"                 /* past the last: the bits it left */ \
	"jbra 3b\n" \
	"5:\t"                               /* all of the group */ \
	PAIR_SHIFT("%d2") \
	"move.l %d1,(%a2)+\n\t" \
	PAIR_SHIFT("%d3") \
	"move.l %d1,(%a2)+\n\t" \
	"move.l %a4,(%a3)+\n\t" \
	"jbra 7f\n" \
	"6:\t"                               /* none of it */ \
	"move.l (%a0)+,%d2\n\t" \
	"ror.l %d5,%d2\n\t" \
	"swap %d2\n\t" \
	"move.l (%a0)+,%d3\n\t" \
	"ror.l %d5,%d3\n\t" \
	"swap %d3\n\t" \
	"addq.l #8,%a2\n\t" \
	"addq.l #4,%a3\n" \
	"7:\t" \
	"cmp.l %a6,%a0\n\t" \
	"jbcs 2b\n\t" \
	"jbeq 4b\n" \
	"8:\t" \
	"subq.l #8,%a0\n\t" \
	"add.l 88(%sp),%a2\n\t" \
	"add.l 92(%sp),%a3\n\t" \
	UNDERSKIP \
	"subq.l #1,84(%sp)\n\t" \
	"jbne 1b\n\t" \
	"movem.l (%sp)+,%d2-%d7/%a2-%a6\n\t" \
	"rts\n")

BLIT_SHIFTED("deepBlitShifted", "", "");
BLIT_SHIFTED("deepBlitShiftedUnder", "or.w (%a5)+,%d0\n\t", "add.l 96(%sp),%a5\n\t");

// ... and one on a group's boundary, clipped to groups [first, first + n)
// of its row: a function of its own, so that a shifted sprite's way past
// it is short. A Falcon fetches what is stepped over too.
static void __attribute__((noinline)) blitAligned(uint32_t *p, uint32_t *b, const uint16_t *pr,
		const uint32_t *s, const uint16_t *mask, int groups, int first, int n, int rows, uint32_t sel) {
	const int off = groups - n;
	s += first * 2;
	mask += first;
	for (; --rows >= 0; p += kSTRowBytes / 4 - n * 2, b += kDeepRowBytes / 4 - n, mask += off, s += off * 2) {
		for (int g = 0; g < n; ++g, p += 2, ++b, s += 2) {
			uint16_t k = *mask++;
			if (pr) {
				k |= pr[g];
			}
			if (k == 0) {
				p[0] = s[0];
				p[1] = s[1];
				*b = sel;
			} else if (k != 0xFFFF) {
				const uint32_t m = ~twice(k);
				put(p, m, s[0]);
				put(p + 1, m, s[1]);
				put(b, m, sel);
			}
		}
		if (pr) {
			pr += kSTPrioRowBytes / 2;
		}
	}
}

// The mask of a shifted sprite that hangs off the layer's left or right,
// with the pixels that do left out: it can then go through the assembler
// whole, which steps over a group with nothing to draw.
static void __attribute__((noinline)) maskOff(uint16_t *out, const uint16_t *mask, int groups, int rows, int first, int last, int phase) {
	const uint16_t low = (uint16_t)((1 << phase) - 1);       // what a group leaves the next
	uint16_t off[kBakeMaxG];
	for (int g = 0; g < groups; ++g) {
		off[g] = (g < first - 1 || g > last) ? 0xFFFF : (uint16_t)((g < first ? ~low : 0) | (g == last ? low : 0));
	}
	for (; --rows >= 0; ) {
		for (int g = 0; g < groups; ++g) {
			*out++ = *mask++ | off[g];
		}
	}
}

void deepBlit(uint8_t *layer, const uint16_t *planes, const uint16_t *mask, int groups, int rows, int x, int y, bool under, int bank) {
	Shown v;
	if (!shownOf(&v, groups, rows, x, y)) {
		return;
	}
	const int above = v.top * groups;
	const uint32_t *s = (const uint32_t *)planes + above * 2;
	mask += above;
	const int phase = x & 15;
	const uint32_t sel = kSel[bank];
	uint32_t *p = (uint32_t *)(layer + v.y * kSTRowBytes) + v.g0 * 2;
	uint32_t *b = deepPtr(layer, 0, v.y) + v.g0;
	const uint16_t *pr = (const uint16_t *)(layer + kSTPlaneBytes + v.y * kSTPrioRowBytes) + v.g0;
	const int n = v.last - v.first + 1;
	if (phase == 0) {
		blitAligned(p + v.first * 2, b + v.first, under ? pr + v.first : 0, s, mask, groups, v.first, n, v.rows, sel);
		return;
	}
	uint16_t shown[kBakeMaxG * kBakeMaxH];
	if (n != groups + 1) {
		maskOff(shown, mask, groups, v.rows, v.first, v.last, phase);
		mask = shown;
	}
	(under ? deepBlitShiftedUnder : deepBlitShifted)(s, mask, p, b, pr, sel, phase, from(phase), groups * 8, v.rows,
		kSTRowBytes - (groups + 1) * 8, kDeepRowBytes - (groups + 1) * 4, kSTPrioRowBytes - (groups + 1) * 2);
}

void deepCopyBox(uint8_t *dst, const uint8_t *src, int g, int y, int groups, int rows) {
	const int off = y * kSTRowBytes + g * 8, boff = kSTLayerSize + y * kDeepRowBytes + g * 4;
	uint32_t *d = (uint32_t *)(dst + off), *bd = (uint32_t *)(dst + boff);
	const uint32_t *s = (const uint32_t *)(src + off), *bs = (const uint32_t *)(src + boff);
	const int skip = kSTRowBytes / 4 - groups * 2, bskip = kDeepRowBytes / 4 - groups;
	for (; --rows >= 0; d += skip, s += skip, bd += bskip, bs += bskip) {
		int n = groups;
		do {
			*d++ = *s++;
			*d++ = *s++;
			*bd++ = *bs++;
		} while (--n);
	}
}

void deepClear(uint8_t *layer, int y0, int y1, int bank) {
	uint32_t *p = deepPtr(layer, 0, y0);
	const uint32_t sel = kSel[bank];
	for (int n = (y1 - y0) * (kDeepRowBytes / 16); --n >= 0; p += 4) {
		p[0] = sel;
		p[1] = sel;
		p[2] = sel;
		p[3] = sel;
	}
}

// The rows of a shape, xl and xr each, from xo: the fill's three longs a
// group. Half of a heavy scene's drawing is here, and most of that was a
// Falcon fetching the C loop from ST-RAM again on every row: this one
// stays in the 68030's 256 bytes of instruction cache. A group's long is
// ((p ^ fill) & keep) ^ fill, one read and one write. The count is in
// d1's high word while the low one is at work.
extern "C" void deepRows(uint32_t *row, uint32_t *brow, const int16_t *spans, int xo, const uint32_t *keep,
	uint32_t f0, uint32_t f1, uint32_t f2, int rows);
#define ROWS_EDGE(keep) \
	"move.l (%a1),%d0\n\t" \
	"move.l 4(%a1),%d7\n\t" \
	"eor.l %d4,%d0\n\t" \
	"and.l " keep ",%d0\n\t" \
	"eor.l %d4,%d0\n\t" \
	"move.l %d0,(%a1)+\n\t" \
	"eor.l %d5,%d7\n\t" \
	"and.l " keep ",%d7\n\t" \
	"eor.l %d5,%d7\n\t" \
	"move.l (%a2),%d0\n\t" \
	"move.l %d7,(%a1)+\n\t" \
	"eor.l %d6,%d0\n\t" \
	"and.l " keep ",%d0\n\t" \
	"eor.l %d6,%d0\n\t" \
	"move.l %d0,(%a2)+\n\t"
__asm__(
	"	.text\n	.even\n	.globl _deepRows\n_deepRows:\n\t"
	"movem.l %d2-%d7/%a2-%a6,-(%sp)\n\t"
	"movem.l 48(%sp),%a3-%a4\n\t"
	"move.l 56(%sp),%a0\n\t"
	"move.l 60(%sp),%a6\n\t"
	"move.l 64(%sp),%a5\n\t"
	"movem.l 68(%sp),%d4-%d6\n\t"
	"move.l 80(%sp),%d1\n\t"
	"subq.l #1,%d1\n"
	"1:\t"
	"swap %d1\n\t"
	"move.w (%a0)+,%d0\n\t"
	"add.w %a6,%d0\n\t"
	"move.w (%a0)+,%d1\n\t"
	"add.w %a6,%d1\n\t"
	"cmp.w %d0,%d1\n\t"
	"jblt 6f\n\t"                      /* clipped away */
	"moveq #15,%d2\n\t"
	"moveq #15,%d3\n\t"
	"and.w %d0,%d2\n\t"
	"and.w %d1,%d3\n\t"
	"move.l (%a5,%d2.w*4),%d2\n\t"
	"move.l 64(%a5,%d3.w*4),%d3\n\t"
	"lsr.w #4,%d0\n\t"
	"lsr.w #4,%d1\n\t"
	"lea (%a3,%d0.w*8),%a1\n\t"
	"lea (%a4,%d0.w*4),%a2\n\t"
	"sub.w %d0,%d1\n\t"
	"jbeq 4f\n\t"
	ROWS_EDGE("%d2")
	"jbra 3f\n"
	"2:\t"
	"move.l %d4,(%a1)+\n\t"
	"move.l %d5,(%a1)+\n\t"
	"move.l %d6,(%a2)+\n"
	"3:\t"
	"subq.w #1,%d1\n\t"
	"jbne 2b\n\t"
	"jbra 5f\n"
	"4:\t"                              /* one group: both edges */
	"or.l %d2,%d3\n"
	"5:\t"
	ROWS_EDGE("%d3")
	"6:\t"
	"lea 128(%a3),%a3\n\t"
	"lea 64(%a4),%a4\n\t"
	"swap %d1\n\t"
	"dbra %d1,1b\n\t"
	"movem.l (%sp)+,%d2-%d7/%a2-%a6\n\t"
	"rts\n");

// Rows with some of them outside [xlo, xhi], cut to it: one with none
// inside comes out as one that ends before it starts
static const int16_t *__attribute__((noinline)) clipRows(int16_t *in, const int16_t *spans, int rows, int xlo, int xhi) {
	int16_t *d = in;
	while (--rows >= 0) {
		int xa = *spans++;
		int xb = *spans++;
		if (xa < xlo) {
			xa = xlo;
		}
		if (xb > xhi) {
			xb = xhi;
		}
		*d++ = (int16_t)xa;
		*d++ = (int16_t)xb;
	}
	return in;
}

static inline void fillRows(uint8_t *layer, const int16_t *spans, int rows, int xo, int y, uint8_t v) {
	deepRows((uint32_t *)(layer + y * kSTRowBytes), deepPtr(layer, 0, y), spans, xo, kKeep,
		kSel[v & 3], kSel[(v >> 2) & 3], kSel[v >> 4], rows);
}

void deepSpans(uint8_t *layer, const int16_t *spans, int rows, int xo, int y, int xlo, int xhi, bool clip, uint8_t v) {
	int16_t in[kSTLayerH * 2];
	if (clip) {
		spans = clipRows(in, spans, rows, xlo - xo, xhi - xo);
	}
	fillRows(layer, spans, rows, xo, y, v);
}

static inline __attribute__((always_inline)) int segHit(const void *key, int x, int y, uint8_t colour8) {
	SegCtx &c = g_segCtx;
	const SegEntry *e = c.hash[segBucket(key)];
	while (e && e->key != key) {
		e = e->next;
	}
	if (!e) {
		return 0;
	}
	++c.hits;
	const int xlo = x + e->xlo, xhi = x + e->xhi, xmax = c.xmaxv;
	if (xhi < 0 || xlo > xmax) {
		return 1;
	}
	const int top = y + e->ytop;
	const int first = top < 0 ? 0 : top;
	int last = top + e->rows - 1;
	if (last > c.ylast) {
		last = c.ylast;
	}
	if (first > last) {
		return 1;
	}
	if (xlo < c.bxlo) c.bxlo = (int16_t)xlo;
	if (xhi > c.bxhi) c.bxhi = (int16_t)xhi;
	if (first < c.by0) c.by0 = (int16_t)first;
	if (last > c.by1) c.by1 = (int16_t)last;
	int16_t in[kSTLayerH * 2];
	const int16_t *spans = (const int16_t *)(e + 1) + (first - top) * 2;
	const int rows = last - first + 1;
	if (xlo < 0 || xhi > xmax) {
		spans = clipRows(in, spans, rows, -x, xmax - x);
	}
	fillRows(c.layer, spans, rows, x + c.crx, c.cry + first, c.remap[colour8]);
	return 1;
}

int deepSegHit(const void *key, int x, int y, uint8_t colour8) {
	return segHit(key, x, y, colour8);
}

int deepSegWalk(SegWalk *w) {
	const uint8_t *p = w->data;                // at any address, which a 68020 may read
	const uint8_t *const vot = w->vot, *const vdt = w->vdt;
	int n = w->count;
	int left = 0;
	while (--n >= 0) {
		const uint16_t head = *(const uint16_t *)p;
		p += 2;
		int px = w->x, py = w->y;
		if (head & 0x8000) {
			px = (int16_t)(px + *(const int16_t *)p);
			py = (int16_t)(py + *(const int16_t *)(p + 2));
			p += 4;
		}
		const uint8_t colour8 = (uint8_t)(*p++ + w->cadd);
		w->colour = colour8;
		w->alpha = (head & 0x4000) ? 0xFF : 0;
		const uint8_t *verts = vdt + *(const uint16_t *)(vot + (head & 0x3FFF) * 2);
		// a shadow, a point, a primitive new to the cache: the caller's
		if (((head & 0x4000) && colour8 > 0xC7) || *verts == 0 || !segHit(verts, px, py, colour8)) {
			w->verts = verts;
			w->px = (int16_t)px;
			w->py = (int16_t)py;
			left = n;
			break;
		}
	}
	w->data = p;
	w->count = left;
	return n >= 0;
}

void deepShape(uint8_t *layer, const uint16_t *ops, int g, int y, int rows, int bank) {
	const uint32_t sel = kSel[bank];
	uint32_t *row = (uint32_t *)(layer + y * kSTRowBytes) + g * 2;
	uint32_t *brow = deepPtr(layer, 0, y) + g;
	for (; --rows >= 0; row += kSTRowBytes / 4, brow += kDeepRowBytes / 4) {
		uint32_t *p = row, *b = brow;
		while (uint16_t op = *ops++) {
			if (op & 0x8000) {
				op &= 0x7FFF;
				p += op * 2;
				b += op;
			} else if (op == 0x4000) {
				const uint32_t keep = twice(*ops++);
				p[0] = (p[0] & keep) | *(const uint32_t *)ops;
				p[1] = (p[1] & keep) | *(const uint32_t *)(ops + 2);
				ops += 4;
				p += 2;
				put(b++, ~keep, sel);
			} else {
				do {
					*p++ = *(const uint32_t *)ops;
					*p++ = *(const uint32_t *)(ops + 2);
					ops += 4;
					*b++ = sel;
				} while (--op != 0);
			}
		}
	}
}

// A copy as fast as the bus lets it be is a loop of a few instructions,
// its rows a few groups each: what is done between two rows counts
void deepPush(uint8_t *dst, int stride, int second, const uint8_t *layer, int g, int y, int groups, int rows) {
	const uint32_t *s = (const uint32_t *)(layer + y * kSTRowBytes) + g * 2;
	const uint32_t *b = (const uint32_t *)(layer + kSTLayerSize + y * kDeepRowBytes) + g;
	const int sskip = kSTRowBytes / 4 - groups * 2, bskip = kDeepRowBytes / 4 - groups, dskip = stride / 4 - groups * 4;
	uint32_t *d = (uint32_t *)dst;
	if (second) {
		uint32_t *e = (uint32_t *)(dst + second);
		for (; --rows >= 0; d += dskip, e += dskip, s += sskip, b += bskip) {
			int n = groups;
			do {
				uint32_t v = *s++;
				*d++ = v;
				*e++ = v;
				v = *s++;
				*d++ = v;
				*e++ = v;
				v = *b++;
				*d = v;
				*e = v;
				d += 2;
				e += 2;
			} while (--n);
		}
		return;
	}
	for (; --rows >= 0; d += dskip, s += sskip, b += bskip) {
		int n = groups;
		do {
			*d++ = *s++;
			*d++ = *s++;
			*d = *b++;
			d += 2;
		} while (--n);
	}
}

void deepPageRows(uint8_t *dst, const uint8_t *src, int stride, int second, int groups, int rows) {
	const uint32_t *s = (const uint32_t *)src;
	uint32_t *d = (uint32_t *)dst;
	const int skip = stride / 4 - groups * 4;
	if (second) {
		uint32_t *e = (uint32_t *)(dst + second);
		for (; --rows >= 0; d += skip, e += skip, s += skip) {
			int n = groups;
			do {
				uint32_t v = *s++;
				*d++ = v;
				*e++ = v;
				v = *s++;
				*d++ = v;
				*e++ = v;
				v = *s;
				*d = v;
				*e = v;
				s += 2;
				d += 2;
				e += 2;
			} while (--n);
		}
		return;
	}
	for (; --rows >= 0; d += skip, s += skip) {
		int n = groups;
		do {
			*d++ = *s++;
			*d++ = *s++;
			*d = *s;
			d += 2;
			s += 2;
		} while (--n);
	}
}

#endif // ATARIST
