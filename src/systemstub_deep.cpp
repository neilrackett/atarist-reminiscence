/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The game's screen on a TT or a Falcon (deep_st.h): the planar
 * layer on STDL's responsive screen, 320x240 in 8 interleaved planes,
 * every one of its 224 rows shown.
 *
 * A layer's four planes and two bank planes are the screen's planes 0-5.
 * Plane 6 is set under the picture and nowhere else, so its colours are
 * registers 64-127 and register 0 stays black: it is the frame round the
 * picture and a Falcon's border, where the game's colour 0 is a room's
 * background. Planes 6 and 7 are then never written again.
 *
 * The engine pushes boxes as if to one screen that keeps them. There are
 * two or three pages here, so each owes what was pushed since it was
 * last drawn on, as a mask of 16-pixel groups for each band of eight
 * rows, and before it goes up it is caught up from the page on show.
 */

extern "C" {
#include <stdl/stdl.h>
#include <stdl/stdl_responsive.h>
}
#include <osbind.h>

#include "systemstub_atari.h"
#include "util.h"
#include "deep_st.h"

enum {
	kW = 320,
	kH = 240,
	kTop = (kH - kSTLayerH) / 2,
	kBands = kSTBlockRows,
	kPages = 3,
	kBase = 64,                // the picture's first register
	kColours = 64
};

struct SystemStub_Deep : SystemStub_Atari {
	STDL_Surface *_screen;
	int _stride, _second;      // a row to the next, and to its other line (a TT)
	uint8_t *_page[kPages];
	int _pages, _cur;
	const uint8_t *_shownPage;
	uint32_t _new[kBands];     // written on the page drawn on since the last flip
	uint32_t _owe[kPages][kBands];
	uint32_t _ones[kPages][kBands];    // where plane 6 has been set
	bool _pushed;
	int _srcW, _srcH, _xg;     // the picture's size, and its first group
	uint8_t *_shadow;          // the title's last chunky picture
	bool _shadowValid;
	STDL_Colour _hwShown[kColours];
	// which bank each slot of sixteen is in, in play and on the title,
	// and which slot's entries a bank's registers show
	uint8_t _bankOf[16];
	uint8_t _slotOf[4];
	uint8_t _monster;          // which half of the object bank the monsters' eight are
	uint32_t _flipMs;

	virtual void init(const char *title, int w, int h, bool fullscreen, int widescreenMode, bool maximized, const ScalerParameters *scalerParameters, int outputRate);
	virtual void destroy();
	virtual void setScreenSize(int w, int h);
	virtual void copyRect(int x, int y, int w, int h, const uint8_t *buf, int pitch);
	virtual void copyRectPlanar(int x, int y, int w, int h, const uint8_t *layer);
	virtual void fadeScreen();
	virtual void updateScreen(int shakeOffset);
	virtual void buildRemap();
	virtual void setAmigaMap(const uint8_t *map256);
	virtual uint32_t paletteHash() const;
	virtual int diffRow(const uint8_t *layer, int y0) const;
	virtual void dumpPage(const uint8_t *page, FILE *fp) const;

	uint8_t *at(const uint8_t *page, int y, int g) const {
		return (uint8_t *)page + (kTop + y) * _stride + g * 16;
	}
	void clearScreen();
	void titleSlots();
	void sendColours(int step);
	void setOnes(int band, uint32_t m);
	void copyBands(int b0, int b1, uint32_t m);
	void catchUp();
	void learnPages();
};

static SystemStub_Deep *g_stub;

SystemStub_Atari *SystemStub_Deep_create() {
	g_stub = new SystemStub_Deep();
	return g_stub;
}

void SystemStub_Deep::init(const char *title, int w, int h, bool fullscreen, int widescreenMode, bool maximized, const ScalerParameters *scalerParameters, int outputRate) {
	// What an ST's screen or its sound make a setting of: here every row
	// is shown and the colours are the Amiga's. 12517Hz, whose mixing a
	// 68030 hardly feels; a Falcon is said to have no 6258Hz at all: that
	// setting is its pause.
	g_options.screen = kScreenFull;
	g_options.palette_custom = false;
	g_options.sound_quality = kSoundHigh;
	initMachine();
	logMachine();
	STDL_UseResponsive(STDL_RESPONSIVE_COLOUR | STDL_RESPONSIVE_HEIGHT | STDL_RESPONSIVE_PIXELS);
	const bool three = g_options.screen_pages != 2;
	_screen = STDL_SetVideoMode(kW, kH, 8, three ? (STDL_DOUBLEBUF | STDL_TRIPLEBUF) : STDL_DOUBLEBUF);
	if (!_screen || _screen->format->BitsPerPixel != 8 || _screen->h < kH) {
		error("No 256-colour screen of 240 rows: %s", STDL_GetError());
	}
	STDL_StagePalette(1);
	_stride = _screen->stride;
	_second = (_stride == 2 * kW) ? _stride / 2 : 0;
	learnPages();
	info("Screen: %s, %d bytes a line, %d pages%s", STDL_GetMachineInfo()->is_tt ? "TT Low" : "Falcon, 8 bits", _second ? _stride / 2 : _stride,
		_pages, _second ? ", rows doubled" : "");
	_shadow = 0;
	_shadowValid = false;
	memset(_hwShown, 0, sizeof(_hwShown));
	STDL_SetColours(_screen, _hwShown, kBase, kColours);
	_monster = 0;
	_flipMs = 0;
	_srcW = _srcH = 0;
	titleSlots();
	setScreenSize(w, h);
	initJoystick();
}

void SystemStub_Deep::destroy() {
	STDL_Quit();
}

// The pages Flip goes round, cleared
void SystemStub_Deep::learnPages() {
	_pages = 0;
	for (int i = 0; i < kPages; ++i) {
		bool known = false;
		for (int j = 0; j < _pages; ++j) {
			known |= _page[j] == _screen->pixels;
		}
		if (known) {
			break;
		}
		_page[_pages++] = _screen->pixels;
		memset(_screen->pixels, 0, _stride * kH);
		_shownPage = _screen->pixels;
		STDL_Flip();
	}
	_cur = 0;
	while (_page[_cur] != _screen->pixels) {
		++_cur;
	}
	memset(_new, 0, sizeof(_new));
	memset(_owe, 0, sizeof(_owe));
	memset(_ones, 0, sizeof(_ones));
	_pushed = false;
}

void SystemStub_Deep::setScreenSize(int w, int h) {
	if (w == _srcW && h == _srcH) {
		return;
	}
	if (_shadow) {
		Mfree(_shadow);
		_shadow = 0;
	}
	if (w == kW) {
		_shadow = (uint8_t *)Malloc(kW * kSTLayerH);
	}
	_srcW = w;
	_srcH = h;
	_xg = ((kW - w) / 2) >> 4;
	clearScreen();
}

// black, all pages of it: the one up goes at once
void SystemStub_Deep::clearScreen() {
	for (int p = 0; p < _pages; ++p) {
		memset(_page[p], 0, _stride * kH);
	}
	memset(_new, 0, sizeof(_new));
	memset(_owe, 0, sizeof(_owe));
	memset(_ones, 0, sizeof(_ones));
	_pushed = false;
	_shadowValid = false;
}

// --- colours ------------------------------------------------------------

enum { kSlotMonster = 5, kSlotText = 14 };

// The title's own 32 colours are entries 0-31, and the text's its slot's
void SystemStub_Deep::titleSlots() {
	memset(_bankOf, 1, sizeof(_bankOf));
	_bankOf[0] = 0;
	_bankOf[8] = 0;
	_bankOf[kSlotText] = _bankOf[kSlotText + 1] = 3;
	_slotOf[0] = 0;
	_slotOf[1] = 1;
	_slotOf[2] = 1;
	_slotOf[3] = kSlotText;
	_remapStale = true;
	_palDirty = true;
}

// A room's: which slots hold the background palette and which the object
// one (Video::AMIGA_setLevelPalettes). A slot that is neither has the
// third bank, which is level 2's second object palette's.
void SystemStub_Deep::setAmigaMap(const uint8_t *amiga) {
	STPalette::setAmigaMap(amiga);
	titleSlots();
	if (!amiga) {
		return;
	}
	for (int i = 0; i < 16; ++i) {
		if (amiga[i * 16] != 0xFF) {
			_bankOf[i] = amiga[i * 16] >> 4;
		} else if (i == 1) {
			_bankOf[i] = 2;
		}
	}
	_slotOf[1] = 4;                            // Conrad's
}

void ST_deepMonster(int half) {
	if (g_stub->_monster != half) {
		g_stub->_monster = (uint8_t)half;
		g_stub->_remapStale = true;
	}
	g_stub->_palDirty = true;
}

void SystemStub_Deep::buildRemap() {
	_palDirty = false;
	_hwDirty = true;                       // the colours may have moved
	if (!_remapStale) {
		return;
	}
	uint8_t map[256];
	if (ST_cutscenePalMode()) {
		// a cutscene's two banks, its text's and the one after: the bank
		// is the slot's low bits, so that a shadow's OR on the logical
		// colour is one on the bank
		for (int i = 0; i < 256; ++i) {
			map[i] = (i >= 0xC0) ? (uint8_t)(i & 63) : 0;
		}
	} else {
		for (int i = 0; i < 256; ++i) {
			map[i] = (uint8_t)((_bankOf[i >> 4] << 4) | (i & 15));
		}
		for (int i = 0; i < 8; ++i) {
			map[kSlotMonster * 16 + i] = (uint8_t)(16 + _monster * 8 + i);
		}
	}
	applyRemap(map);
}

// The picture's colours at step eighths, staged so that they go up with
// the next page: from the first register that changes to the last
void SystemStub_Deep::sendColours(int step) {
	const bool cut = ST_cutscenePalMode();
	int lo = kColours, hi = -1;
	STDL_Colour *h = _hwShown;
	for (int b = 0, k = 0; b < 4; ++b) {
		const Color *s = &_pal[(cut ? 12 + b : _slotOf[b]) * 16];
		for (int i = 0; i < 16; ++i, ++k, ++h, ++s) {
			const uint8_t cr = (uint8_t)(s->r * step >> 3);
			const uint8_t cg = (uint8_t)(s->g * step >> 3);
			const uint8_t cb = (uint8_t)(s->b * step >> 3);
			if (cr != h->r || cg != h->g || cb != h->b) {
				h->r = cr;
				h->g = cg;
				h->b = cb;
				if (hi < 0) {
					lo = k;
				}
				hi = k;
			}
		}
	}
	if (hi >= 0) {
		STDL_SetColours(_screen, _hwShown + lo, kBase + lo, hi - lo + 1);
	}
}

// --- pages --------------------------------------------------------------

// The next run of set bits from *g up in m, which goes down with it
static inline bool nextRun(uint32_t &m, int *g, int *n) {
	if (m == 0) {
		return false;
	}
	int first = *g + *n;
	while (!(m & 1)) {
		m >>= 1;
		++first;
	}
	int len = 0;
	do {
		m >>= 1;
		++len;
	} while (m & 1);
	*g = first;
	*n = len;
	return true;
}

// Plane 6 in groups m of a band of the page drawn on, not set there yet
void SystemStub_Deep::setOnes(int band, uint32_t m) {
	for (int g = 0; g < kW / 16; ++g) {
		if (!(m & (1UL << g))) {
			continue;
		}
		uint8_t *d = at(_page[_cur], band * 8, g) + 12;
		for (int r = 0; r < 8; ++r, d += _stride) {
			*(uint32_t *)d = 0xFFFF0000u;
			if (_second) {
				*(uint32_t *)(d + _second) = 0xFFFF0000u;
			}
		}
	}
	_ones[_cur][band] |= m;
}

// groups m of bands [b0, b1), from the page on show
void SystemStub_Deep::copyBands(int b0, int b1, uint32_t m) {
	for (int g = 0, n = 0; nextRun(m, &g, &n); ) {
		deepPageRows(at(_page[_cur], b0 * 8, g), at(_shownPage, b0 * 8, g), _stride, _second, n, (b1 - b0) * 8);
	}
}

// The page drawn on made whole: what has been written on it is owed to the
// others, and what it owes comes from the page on show, bands that owe the
// same together
void SystemStub_Deep::catchUp() {
	uint32_t *owe = _owe[_cur];
	// two pages have one other, told twice
	uint32_t *next = _owe[(_cur + 1) % _pages], *last = _owe[(_cur + _pages - 1) % _pages];
	uint32_t run = 0;                      // what the bands from b0 owe
	int b0 = 0;
	for (int b = 0; b < kBands; ++b) {
		const uint32_t m = _new[b];
		uint32_t o = owe[b];
		if (m | o) {
			_new[b] = 0;
			next[b] |= m;
			last[b] |= m;
			owe[b] = 0;
			const uint32_t bare = (m | o) & ~_ones[_cur][b];
			if (bare) {
				setOnes(b, bare);
			}
			o &= ~m;
		}
		if (o != run) {
			copyBands(b0, b, run);
			run = o;
			b0 = b;
		}
	}
	copyBands(b0, kBands, run);
}

void SystemStub_Deep::copyRectPlanar(int x, int y, int w, int h, const uint8_t *layer) {
	if (_palDirty) {
		buildRemap();
	}
	const int g0 = x >> 4;
	int g1 = (x + w + 15) >> 4;
	if (g1 > kSTLayerW / 16) {
		g1 = kSTLayerW / 16;
	}
	// whole bands: the rows round a box are on the screen already
	const int b0 = y >> 3;
	int b1 = (y + h + 7) >> 3;
	if (b1 > kBands) {
		b1 = kBands;
	}
	if (g0 >= g1 || b0 >= b1) {
		return;
	}
	deepPush(at(_page[_cur], b0 * 8, _xg + g0), _stride, _second, layer, g0, b0 * 8, g1 - g0, (b1 - b0) * 8);
	const uint32_t m = ((1UL << (g1 - g0)) - 1) << (_xg + g0);
	for (int b = b0; b < b1; ++b) {
		_new[b] |= m;
	}
	_pushed = true;
}

// The title and the splash: chunky pictures, 320 wide. A group the same
// as when it was last sent is left.
void SystemStub_Deep::copyRect(int x, int y, int w, int h, const uint8_t *buf, int pitch) {
	if (_palDirty) {
		buildRemap();
	}
	const int g0 = x >> 4;
	int g1 = (x + w + 15) >> 4;
	if (g1 > _srcW / 16) {
		g1 = _srcW / 16;
	}
	if (y + h > _srcH) {
		h = _srcH - y;
	}
	const bool full = x == 0 && y == 0 && w == _srcW && h == _srcH;
	// a band here is written a row at a time, so what the page owes goes
	// on it first
	catchUp();
	for (int j = y; j < y + h; ++j) {
		uint32_t m = 0;
		const uint32_t *s = (const uint32_t *)(buf + j * pitch + g0 * 16);
		uint32_t *sh = _shadow ? (uint32_t *)(_shadow + j * kW + g0 * 16) : 0;
		uint8_t *d = at(_page[_cur], j, _xg + g0);
		for (int g = g0; g < g1; ++g, s += 4, d += 16) {
			if (sh) {
				if (_shadowValid && sh[0] == s[0] && sh[1] == s[1] && sh[2] == s[2] && sh[3] == s[3]) {
					sh += 4;
					continue;
				}
				sh[0] = s[0];
				sh[1] = s[1];
				sh[2] = s[2];
				sh[3] = s[3];
				sh += 4;
			}
			// two planes a long, a pixel's two bits shifted in at the
			// bottom of its words
			static const uint32_t kBits[4] = { 0, 0x10000, 1, 0x10001 };
			const uint8_t *c = (const uint8_t *)s;
			uint32_t p01 = 0, p23 = 0, bank = 0;
			for (int n = 16; --n >= 0; ) {
				const uint8_t v = _remap[*c++];
				p01 = (p01 << 1) | kBits[v & 3];
				p23 = (p23 << 1) | kBits[(v >> 2) & 3];
				bank = (bank << 1) | kBits[v >> 4];
			}
			uint32_t *o = (uint32_t *)d;
			for (int n = _second ? 2 : 1; --n >= 0; o += _second / 4) {
				o[0] = p01;
				o[1] = p23;
				o[2] = bank;
			}
			m |= 1UL << (_xg + g);
		}
		if (m) {
			_new[j >> 3] |= m;
			_pushed = true;
		}
	}
	if (full) {
		_shadowValid = _shadow != 0;
	}
}

void SystemStub_Deep::updateScreen(int shakeOffset) {
	if (_palDirty) {
		buildRemap();
	}
	if (_hwDirty) {
		_hwDirty = false;
		sendColours(8);
	}
	if (!_pushed) {
		return;
	}
	catchUp();
	_shownPage = _page[_cur];
	const uint32_t t0 = STDL_GetTicks();
	STDL_Flip();
	_flipMs += STDL_GetTicks() - t0;
	for (_cur = 0; _page[_cur] != _screen->pixels; ) {
		++_cur;
	}
	_pushed = false;
}

void SystemStub_Deep::fadeScreen() {
	for (int step = 7; step >= 0; --step) {
		sendColours(step);
		STDL_Delay(40);
	}
	clearScreen();
	_hwDirty = true;
}

// --- checks -------------------------------------------------------------

uint32_t SystemStub_Deep::paletteHash() const {
	uint32_t h = 0x811C9DC5;
	for (int i = 0; i < kColours; ++i) {
		const STDL_Colour &c = _hwShown[i];
		h = h * 33 + (((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b);
	}
	return h;
}

// the page on show against the layer
int SystemStub_Deep::diffRow(const uint8_t *layer, int y0) const {
	for (int y = y0; y < kSTLayerH; ++y) {
		const uint32_t *d = (const uint32_t *)at(_shownPage, y, _xg);
		const uint32_t *p = (const uint32_t *)(layer + y * kSTRowBytes);
		const uint32_t *b = deepPtr((uint8_t *)layer, 0, y);
		for (int line = 0; line <= (_second ? 1 : 0); ++line) {
			const uint32_t *e = (const uint32_t *)((const uint8_t *)d + line * _second);
			for (int g = 0; g < 16; ++g, e += 4) {
				if (e[0] != p[g * 2] || e[1] != p[g * 2 + 1] || e[2] != b[g] || e[3] != 0xFFFF0000u) {
					return y;
				}
			}
		}
	}
	return -1;
}

uint32_t ST_deepFlipMs() {
	const uint32_t ms = g_stub->_flipMs;
	g_stub->_flipMs = 0;
	return ms;
}

// replay_dump: the page on show, 240 rows of 8 planes, and the 256
// registers' colours
void SystemStub_Deep::dumpPage(const uint8_t *page, FILE *fp) const {
	for (int y = 0; y < kH; ++y) {
		fwrite(_shownPage + y * _stride, 1, kW, fp);
	}
	uint8_t rgb[256][3];
	memset(rgb, 0, sizeof(rgb));
	for (int i = 0; i < kColours; ++i) {
		rgb[kBase + i][0] = _hwShown[i].r;
		rgb[kBase + i][1] = _hwShown[i].g;
		rgb[kBase + i][2] = _hwShown[i].b;
	}
	fwrite(rgb, 1, sizeof(rgb), fp);
}
