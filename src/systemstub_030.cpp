
/*
 * REminiscence - Flashback interpreter
 * Atari ST port Copyright (C) 2026 Neil Rackett
 *
 * The 030 build's platform layer (FBACK030.TOS). A TT or a Falcon shows
 * upstream's 256x224 chunky picture in 256 colours through STDL's SDL2
 * add-on (stdl/addons/sdl2, stdl/docs/sdl2.md), on STDL's responsive
 * screen: 320x240 in 8 interleaved planes, TT Low on a TT, a Falcon's
 * 8-bit mode on VGA, RGB or a TV, with its desktop back at every exit, a
 * crash's included. The keyboard, joystick and pads, the clock, the
 * sound and the machine set-up are the ST build's, shared
 * (systemstub_atari.h).
 *
 * The engine pushes boxes of its pictures as if to one screen that keeps
 * them all, and the add-on's screen is one: a texture lies over each of
 * the engine's buffers, with no copy, and a push is a copy of its box.
 * Boxes are rounded out to their 16-pixel groups, as the engine's
 * pictures are whole groups wide and sit on one, so the pages hold what
 * this build's own conversion put there, byte for byte. The add-on
 * converts a frame's boxes at the present, and those from one picture
 * before a box from another, before that picture can change; it catches
 * each page up from the page last shown, which holds the screen as it
 * stands (the title pushes its buffer black, decodes the picture into it
 * and reveals that a few rows a step); and a frame that pushes nothing
 * does not flip. Three pages, or two (screen_pages=2, or where the third
 * does not fit).
 *
 * Register 0 is black, everywhere. It is the colour of the border round
 * the screen memory, which nothing drawn can reach (a Falcon's on an RGB
 * monitor, beside the 320-pixel lines), and the game's colour 0 is a
 * room's background: the jungle had a teal border. So the border index
 * is kSwap, slot 7's first entry, which the Amiga data never loads or
 * draws in (Video::AMIGA_setLevelPalettes): every pixel is XORed with it
 * as it is converted, the palette goes to the registers permuted to
 * match, and register 0 is held black. The frame round the picture is
 * register 0 too. The colours are staged, set at the present, so each
 * set is shown with the page it came with.
 */

#include "SDL.h"
#include "SDL_stdl.h"
#include "SDL_stdl_bench.h"
#include "systemstub_atari.h"
#include "util.h"
#include "video_st.h"
#ifdef ATARIST_030_ST
#include "st_palette.h"
extern "C" {
#include <stdl/stdl_math.h>
}
// a channel at step eighths of its strength: on the 68000 a 16-bit
// multiply, where an int's is a library call (768 for the palette)
#define STEP_SCALE(v, step) (uint8_t)(STDL_MulU16((v), (step)) >> 3)
#else
#define STEP_SCALE(v, step) (uint8_t)((v) * (step) >> 3)
#endif

enum {
	kFrameW = 320,
	kFrameH = 240,
	// the engine's buffers: the front layer, the cutscene's pages, the
	// title's and the splash's
	kTextures = 8,
	// what every pixel is XORed with on its way to the screen (see the
	// top of the file): colour 0 to register 0x70, slot 7 to 0-15
	kSwap = 0x70
};

#ifdef ATARIST_030_ST
// The experimental build on an ST (g_stpal set) makes its 16 colours as
// the ST build does (st_palette.h), from the engine's colours, which it
// keeps where the ST build does, and hands the add-on its map and
// colours: the same colours as FLASHBAK.TOS shows, where the add-on's
// own would make them again from what each screen shows.
struct SystemStub_030 : SystemStub_Atari, STPalette {
	int _stStep;               // the strength the 16 were last given at
	bool _stCut;               // and the cutscene mode they were given in
	SystemStub_030() : _cols(_pal) {}
#else
struct SystemStub_030 : SystemStub_Atari {
#endif
	int _srcW, _srcH;          // the picture the engine sends
	SDL_Window *_win;
	SDL_Renderer *_ren;
	SDL_Palette *_renPal;      // the renderer's: what the engine asked for
#ifdef ATARIST_030_ST
	Color (&_cols)[256];       // the same, full strength: STPalette's
#else
	Color _cols[256];          // the same, full strength
#endif
	// the colours changed since the renderer last had them, sent once
	// before the present: a cutscene sets 32 entries a frame, and a call
	// of the renderer's each cost a Falcon's intro 1.8ms a frame
	int _palLo, _palHi;
	struct Tex {
		const uint8_t *buf;
		int pitch;
		SDL_Texture *tex;
	} _tex[kTextures];
	int _nextTex;
	// the one pushed from last: play pushes a dozen boxes a frame, all
	// from the front layer
	const uint8_t *_lastBuf;
	int _lastPitch;
	SDL_Texture *_lastTex;
	bool _tt;

	virtual void init(const char *title, int w, int h, bool fullscreen, int widescreenMode, bool maximized, const ScalerParameters *scalerParameters, int outputRate);
	virtual void destroy();
	virtual void setScreenSize(int w, int h);
	virtual int setScreenMode(int mode) { return mode; }
	virtual int panScreen(int delta) { return -1; }
	virtual void useFillWindow(bool game) {}
	virtual void setPalette(const uint8_t *pal, int n);
	virtual void getPalette(uint8_t *pal, int n);
	virtual void setPaletteEntry(int i, const Color *c);
	virtual void getPaletteEntry(int i, Color *c);
	virtual void copyRect(int x, int y, int w, int h, const uint8_t *buf, int pitch);
	virtual void fadeScreen();
	virtual void updateScreen(int shakeOffset);

	void clearScreen();
	SDL_Texture *texture(const uint8_t *buf, int pitch);
	void setColours(int first, int n, int step);
	void sendColours();
#ifdef ATARIST_030_ST
	void giveColours(int step);
#endif
};

static SystemStub_030 *g_stub;

SystemStub *SystemStub_030_create() {
	g_stub = new SystemStub_030();
	return g_stub;
}

void SystemStub_030::init(const char *title, int w, int h, bool fullscreen, int widescreenMode, bool maximized, const ScalerParameters *scalerParameters, int outputRate) {
	initMachine();
	logMachine();
	_tt = STDL_GetMachineInfo()->is_tt;
	// Three pages unless screen_pages=2: with two, Flip waits for the
	// VBL that shows its page, and a 60Hz display holds a frame of a
	// Falcon's 45ms to three VBLs, 50ms, past the 30Hz step's deadline
	// (a replay ran at 53.9ms a frame against 45.6 with three). STDL
	// gives two where the third page does not fit.
	const bool three = g_options.screen_pages != 2;
	SDL_SetHint(STDL_SDL2_HINT_PAGES, three ? "3" : "2");
	// The engine pushes every block it drew on, and a character drawn
	// again as he stood is most of them: three groups in four of a
	// replay's pushes were on screen already (l1r26: 217 pushed a frame,
	// 57 changed). The add-on compares each with a chunky copy of the
	// screen it keeps, 76.8K, and converts the ones that differ: 14%
	// less work a frame in play on a TT and on a Falcon (11.60ms to 9.90
	// and 22.84 to 19.57 over the ten replays).
	if (!(g_options.ab & kAb030NoCompare)) {
		SDL_SetHint(STDL_SDL2_HINT_COMPARE, "1");
	}
#ifdef ATARIST_030_ST
	// The experimental build on an ST: crop_screen=true is ST Low, the
	// picture's middle 200 rows of 224, on three pages, where the tall
	// screen's two make every frame wait for the blank (about 10ms a
	// frame on a Mega STE). Nothing on a TT or a Falcon.
	if (g_options.crop_screen) {
		SDL_SetHint(STDL_SDL2_HINT_ST_TALL, "0");
	}
	// checkerboard=false: each of the palette's colours as one of the 16,
	// where by default a colour between two of them is shown as both,
	// pixel about (the add-on's STDL_SDL2_HINT_ST_DITHER)
	if (!g_options.checkerboard) {
		SDL_SetHint(STDL_SDL2_HINT_ST_DITHER, "0");
	}
#endif
	// replay_hash: every page, before it goes up, against a chunky model
	// of the screen the engine pushed to
	if (g_options.replay_hash) {
		SDL_SetHint(STDL_SDL2_HINT_CHECK, "1");
	}
	// SDL_Init takes STDL as initMachine left it; the window takes the
	// screen, and with it the keyboard
	_win = 0;
	_ren = 0;
	if (SDL_Init(SDL_INIT_VIDEO) < 0 ||
		!(_win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, kFrameW, kFrameH, 0)) ||
		!(_ren = SDL_CreateRenderer(_win, -1, 0))) {
		error("FBACK030.TOS needs a TT or a Falcon with a colour monitor: %s", SDL_GetError());
	}
#ifdef ATARIST_030_ST
	if (STDL_GetVideoSurface()->format->BitsPerPixel == 4) {
		resetColours();
		g_stpal = this;
		_stStep = 8;
		_stCut = false;
	}
#endif
	STDL_SDL2_SetBorderIndex(_ren, kSwap);
	_renPal = SDL_AllocPalette(256);
	if (!_renPal) {
		error("No memory for the palette");
	}
	memset(_cols, 0, sizeof(_cols));
	setColours(0, 256, 8);
	_palLo = 256;
	_palHi = -1;
	STDL_SDL2_SetRenderPalette(_ren, _renPal);
	const STDL_Surface *s = STDL_GetVideoSurface();
	const int dbl = (s->stride == 2 * kFrameW) ? 1 : 0;
	if (three && !(s->flags & STDL_TRIPLEBUF)) {
		warning("Screen: two pages, %s", STDL_GetError());
	}
	if (g_options.logging) {
#ifdef ATARIST_030_ST
		// the experimental build on an ST: the add-on reduces the 8-bit
		// picture to the ST's 16 colours, on 240 rows with the bottom
		// border open or ST Low's 200. An open border flips its own
		// two pages whatever the flags say.
		if (g_stpal) {
			info("Screen: ST, 8 bits (emulated), %d rows, %d bytes a line, %d pages", s->h, s->stride,
				(s->h == 200 && (s->flags & STDL_TRIPLEBUF)) ? 3 : 2);
		} else
#endif
		info("Screen: %s, %d bytes a line, %d pages%s", _tt ? "TT Low" : "Falcon, 8 bits", s->stride >> dbl,
			(s->flags & STDL_TRIPLEBUF) ? 3 : 2, dbl ? ", rows doubled" : "");
	}
	memset(_tex, 0, sizeof(_tex));
	_nextTex = 0;
	_lastBuf = 0;
	_lastTex = 0;
	_srcW = _srcH = 0;
	setScreenSize(w, h);
	initJoystick();
}

void SystemStub_030::destroy() {
	STDL_SDL2_Check chk;
	if (g_options.replay_hash && STDL_SDL2_GetCheck(_ren, &chk) == 0) {
		if (chk.bad == 0) {
			info("SCREEN check: %u flips, every page as its pushes", (unsigned)chk.flips);
		} else {
			info("SCREEN check: %u of %u flips unlike their pushes, the first %u at row %d",
				(unsigned)chk.bad, (unsigned)chk.flips, (unsigned)chk.first_flip, chk.first_row);
		}
	}
	STDL_Quit();
}

void SystemStub_030::setScreenSize(int w, int h) {
	if (w > kFrameW) {
		w = kFrameW;
	}
	if (h > kFrameH) {
		h = kFrameH;
	}
	if (w != _srcW || h != _srcH) {
		_srcW = w;
		_srcH = h;
		// a picture's boxes are dropped with the screen, then its place:
		// x on a 16-pixel group, as the add-on centres it
		clearScreen();
		SDL_RenderSetLogicalSize(_ren, w, h);
		// textures are the picture's size
		for (int i = 0; i < kTextures; ++i) {
			if (_tex[i].tex) {
				SDL_DestroyTexture(_tex[i].tex);
			}
		}
		memset(_tex, 0, sizeof(_tex));
		_nextTex = 0;
		_lastBuf = 0;
		_lastTex = 0;
	}
}

// Register 0 everywhere: the frame round the picture, and the picture
// until the engine sends it. The page up now goes at once, as the one
// screen did; the others when next drawn on.
void SystemStub_030::clearScreen() {
	STDL_SDL2_ClearScreenNow(_ren);
}

// The engine's colours [first, first + n) to the renderer's palette,
// scaled by step eighths; the renderer permutes them by kSwap and stages
// them at the next present, or at once for a fade's step
void SystemStub_030::setColours(int first, int n, int step) {
	SDL_Color c[256];
	for (int i = 0; i < n; ++i) {
		const Color &s = _cols[first + i];
		c[i].r = STEP_SCALE(s.r, step);
		c[i].g = STEP_SCALE(s.g, step);
		c[i].b = STEP_SCALE(s.b, step);
		c[i].a = 255;
	}
	SDL_SetPaletteColors(_renPal, c, first, n);
}

void SystemStub_030::sendColours() {
	if (_palLo <= _palHi) {
		setColours(_palLo, _palHi - _palLo + 1, 8);
		_palLo = 256;
		_palHi = -1;
	}
}

void SystemStub_030::setPalette(const uint8_t *pal, int n) {
	if (n > 256) {
		n = 256;
	}
	for (int i = 0; i < n; ++i, pal += 3) {
		_cols[i].r = pal[0];
		_cols[i].g = pal[1];
		_cols[i].b = pal[2];
	}
	if (n > 0) {
		_palLo = 0;
		if (n - 1 > _palHi) {
			_palHi = n - 1;
		}
	}
#ifdef ATARIST_030_ST
	_palDirty = true;                  // read on an ST alone
#endif
}

void SystemStub_030::getPalette(uint8_t *pal, int n) {
	for (int i = 0; i < n && i < 256; ++i, pal += 3) {
		pal[0] = _cols[i].r;
		pal[1] = _cols[i].g;
		pal[2] = _cols[i].b;
	}
}

void SystemStub_030::setPaletteEntry(int i, const Color *c) {
	// as the ST build: an entry set to what it was changes nothing
	if (_cols[i].r == c->r && _cols[i].g == c->g && _cols[i].b == c->b) {
		return;
	}
	_cols[i] = *c;
#ifdef ATARIST_030_ST
	_palDirty = true;
#endif
	if (i < _palLo) {
		_palLo = i;
	}
	if (i > _palHi) {
		_palHi = i;
	}
}

void SystemStub_030::getPaletteEntry(int i, Color *c) {
	*c = _cols[i];
}

// The texture over one of the engine's buffers, made the first time it
// is pushed from; the oldest goes if there are more than kTextures
SDL_Texture *SystemStub_030::texture(const uint8_t *buf, int pitch) {
	_lastBuf = buf;
	_lastPitch = pitch;
	for (int i = 0; i < kTextures; ++i) {
		const Tex &t = _tex[i];
		if (t.tex && t.buf == buf && t.pitch == pitch) {
			_lastTex = t.tex;
			return t.tex;
		}
	}
	Tex &t = _tex[_nextTex];
	_nextTex = (_nextTex + 1) % kTextures;
	if (t.tex) {
		SDL_DestroyTexture(t.tex);
	}
	t.buf = buf;
	t.pitch = pitch;
	t.tex = STDL_SDL2_CreateTextureFrom(_ren, (void *)buf, _srcW, _srcH, pitch);
	if (!t.tex) {
		error("Screen: %s", SDL_GetError());
	}
	_lastTex = t.tex;
	return t.tex;
}

void SystemStub_030::copyRect(int x, int y, int w, int h, const uint8_t *buf, int pitch) {
	if (x < 0) {
		w += x;
		x = 0;
	}
	if (y < 0) {
		h += y;
		y = 0;
	}
	if (x + w > _srcW) {
		w = _srcW - x;
	}
	if (y + h > _srcH) {
		h = _srcH - y;
	}
	if (w <= 0 || h <= 0) {
		return;
	}
	// the groups the box touches: the picture's width is whole groups
	// and its place on the screen is on one
	const int g0 = x >> 4, g1 = (x + w + 15) >> 4;
	SDL_Rect r;
	r.x = g0 * 16;
	r.y = y;
	r.w = (g1 - g0) * 16;
	r.h = h;
	SDL_RenderCopy(_ren, (buf == _lastBuf && pitch == _lastPitch && _lastTex) ? _lastTex : texture(buf, pitch), &r, &r);
}

void SystemStub_030::updateScreen(int shakeOffset) {
#ifdef ATARIST_030_ST
	if (g_stpal) {
		// a cutscene's end puts the room's colours back in _cols
		// (ST_setCutscenePalMode) with no call here: all of them again
		if (ST_cutscenePalMode() != _stCut) {
			_stCut = !_stCut;
			_palLo = 0;
			_palHi = 255;
		}
		giveColours(8);
	}
#endif
	sendColours();
	SDL_RenderPresent(_ren);
}

#ifdef ATARIST_030_ST
// On an ST: the ST build's map and 16 colours to the add-on at step
// eighths of their strength, when they or the step changed
// (STDL_SDL2_SetSTColours). The engine's colours go to the renderer at
// full strength, as on a TT: a new map's second slots are made from
// them, and under the same map the 16 are only the registers, so a fade
// is the 16 dimmed, as on the ST build.
void SystemStub_030::giveColours(int step) {
	if (_palDirty) {
		buildRemap();
	}
	if (!_hwDirty && step == _stStep) {
		return;
	}
	STDL_Colour hw[16];
	fadedColours(hw);
	SDL_Color c[16];
	for (int i = 0; i < 16; ++i) {
		c[i].r = STEP_SCALE(hw[i].r, step);
		c[i].g = STEP_SCALE(hw[i].g, step);
		c[i].b = STEP_SCALE(hw[i].b, step);
		c[i].a = 255;
	}
	STDL_SDL2_SetSTColours(_ren, _remap, c);
	_hwDirty = false;
	_stStep = step;
}
#endif

// Fade to black on the palette alone, as the ST does: each step staged
// for the next blank, and the colours back at the next present, which
// the engine redraws for first.
void SystemStub_030::fadeScreen() {
	for (int step = 7; step >= 0; --step) {
#ifdef ATARIST_030_ST
		if (g_stpal) {
			giveColours(step);
		} else
#endif
		setColours(0, 256, step);
		STDL_SDL2_StagePalette(_ren);
		STDL_Delay(40);
	}
	clearScreen();
#ifdef ATARIST_030_ST
	if (g_stpal) {
		return;                        // the renderer's were never dimmed
	}
#endif
	setColours(0, 256, 8);
	_palLo = 256;
	_palHi = -1;
}

// What a frame put up (replay_hash, Cutscene::updateScreen and the
// replays): the page Flip was last handed, the whole of its memory, and
// the colours as the registers got them (ST_hashLongs)
uint32_t ST_screenHash() {
	const uint8_t *base;
	long bytes;
	if (STDL_SDL2_GetShownPage(g_stub->_ren, &base, &bytes) != 0 || !base) {
		return 0;
	}
	return ST_hashLongs(base, bytes / 4);
}

void ST_dumpPage(const uint8_t *, FILE *fp) {
	const uint8_t *base;
	long bytes;
	if (STDL_SDL2_GetShownPage(g_stub->_ren, &base, &bytes) != 0 || !base) {
		return;
	}
	const long stride = bytes / 240;
	for (int y = 0; y < 240; ++y) {
		fwrite(base + y * stride, 1, 320, fp);
	}
	const SDL_Color *c = STDL_SDL2_GetRegisterColours(g_stub->_ren);
	uint8_t rgb[256][3];
	for (int i = 0; i < 256; ++i) {
		rgb[i][0] = c[i].r;
		rgb[i][1] = c[i].g;
		rgb[i][2] = c[i].b;
	}
	fwrite(rgb, 1, sizeof(rgb), fp);
}

// a TT's registers take 4 bits a gun and a Falcon's are 0x00RRGGBB here,
// as this build's own screen wrote them
uint32_t ST_hwPaletteHash() {
	const SDL_Color *c = STDL_SDL2_GetRegisterColours(g_stub->_ren);
	uint32_t h = 0x811C9DC5;
	for (int i = 0; i < 256; ++i) {
		const uint32_t w = g_stub->_tt
			? (uint32_t)(((c[i].r >> 4) << 8) | ((c[i].g >> 4) << 4) | (c[i].b >> 4))
			: ((uint32_t)c[i].r << 16) | ((uint32_t)c[i].g << 8) | c[i].b;
		h = (h << 5) + h + w;
	}
	return h;
}

// the conversion's and Flip's time over a replay, in ms (game.cpp's
// REPLAY push line)
void ST_screenTimes(uint32_t *convMs, uint32_t *flipMs) {
	Uint32 conv, flip;
	STDL_SDL2_GetPresentTimes(g_stub->_ren, &conv, &flip, 1);
	*convMs = conv / 384 * 10;
	*flipMs = flip / 384 * 10;
}
