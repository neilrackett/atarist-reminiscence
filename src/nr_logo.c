/*
 * nr_logo - the nr_ logo, typed in while a game loads
 * Copyright (C) 2026 Neil Rackett
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * How to use it is in nr_logo.h. It moves as the logo on neilrackett.com
 * does: "_", "n_", "nr_", then the cursor blinks.
 *
 * It is drawn once, in black, with a colour number of its own for each
 * part that comes or goes by itself. After that every step is colours
 * alone, set in the vertical blank: nothing is drawn while the game
 * loads, and no step can be caught half done by the beam.
 *
 * Shorts and longs throughout, as an int is either with -mshort.
 */

#include <osbind.h>
#include "nr_logo.h"

/* ---- the artwork ------------------------------------------------------- */

/* A digit is a square of that colour. The cursor is first under where the
 * n goes, then under the r, so it shares a square with each. */
enum { LOGO_W = 17, LOGO_H = 5, SQUARE = 6 };

static const char logo[LOGO_H][LOGO_W + 1] = {
	"11111.44444......",
	"1...1.4..........",
	"1...1.4..........",
	"1...1.4..........",
	"23332.56666.77777"
};

/* the same with a digit a pixel, 95 rows below the middle of the screen */
enum { URL_W = 59, URL_H = 5, URL_BELOW = 95 };

static const char url[URL_H][URL_W + 1] = {
	"8.8.888.888.8...88...8...88.8.8.888.888.888......88..8..8.8",
	"888.8....8..8...8.8.8.8.8...8.8.8....8...8......8...8.8.888",
	"888.88...8..8...88..888.8...88..88...8...8......8...8.8.888",
	"888.8....8..8...8.8.8.8.8...8.8.8....8...8......8...8.8.8.8",
	"8.8.888.888.888.8.8.8.8..88.8.8.888..8...8...8...88..8..8.8"
};

/* ---- the animation ----------------------------------------------------- */

/* what is lit, a bit a colour */
enum {
	N = 1 << 1 | 1 << 2,
	CURSOR_1 = 1 << 2 | 1 << 3,
	R = 1 << 4 | 1 << 5,
	CURSOR_2 = 1 << 5 | 1 << 6,
	CURSOR_3 = 1 << 7,
	URL = 1 << 8,
	COLOURS = 9
};

/* Each step, and how long it lasts in 200ths of a second. Those before
 * LOOP are always seen, three seconds of them; from LOOP on the cursor
 * goes on blinking for as long as the game is still loading. */
static const struct {
	short ticks, lit;
} steps[] = {
	{ 100, URL | CURSOR_1 },
	{  60, URL | N | CURSOR_2 },
	{  60, URL | N | R | CURSOR_3 },
	{  80, URL | N | R },
	{  80, URL | N | R | CURSOR_3 },
	{  80, URL | N | R },
	{ 140, URL | N | R | CURSOR_3 },
	{  80, URL | N | R },
	{  80, URL | N | R | CURSOR_3 }
};
enum { LOOP = 7, STEPS = sizeof(steps) / sizeof(steps[0]) };

/* ---- the machine ------------------------------------------------------- */

#define BYTE_AT(a) (*(volatile unsigned char *)(a))
#define WORD_AT(a) (*(volatile unsigned short *)(a))
#define LONG_AT(a) (*(volatile unsigned long *)(a))

#define HZ_200     LONG_AT(0x4BAUL)
#define VBL_SLOTS  WORD_AT(0x454UL)
#define VBL_QUEUE  (*(void (*volatile **)(void))0x456UL)
#define ON_TERM    (*(void (*volatile *)(void))0x408UL)
#define COOKIES    (*(const unsigned long **)0x5A0UL)

#define ST_COLOURS     ((volatile unsigned short *)0xFFFF8240UL)
#define TT_COLOURS     ((volatile unsigned short *)0xFFFF8400UL)
#define FALCON_COLOURS ((volatile unsigned long *)0xFFFF9800UL)

static char *screen;               /* the page on show; 0, nothing to do */
static long stride;                /* its bytes a row */
static short width, height, planes;

/* which colour registers it is shown in: more than one can be set */
static volatile unsigned short *st, *tt;
static volatile unsigned long *falcon;

static short step;
static unsigned long due;          /* when the next step is, by HZ_200 */
static volatile char finishing, done, hooked;
static void (*old_term)(void);     /* what ON_TERM was, while it is ours */

/* The screen's size and layout from the display's registers; 0 if it has
 * fewer than 16 colours, or no palette. In supervisor mode, as are all
 * below that are called through Supexec or from the queue. */
static short find_screen(void)
{
	const unsigned long *c = COOKIES;
	short machine = 0;

	if (c)
		for (; c[0]; c += 2)
			if (c[0] == 0x5F4D4348UL)          /* _MCH */
				machine = (short)(c[1] >> 16);
	width = 320;
	height = 200;
	planes = 4;
	stride = 160;
	st = ST_COLOURS;
	tt = 0;
	falcon = 0;

	if (machine == 3) {
		const unsigned short depth = WORD_AT(0xFFFF8266UL);
		const unsigned short lines = WORD_AT(0xFFFF82C2UL);

		if (depth & 0x10)
			planes = 8;
		else if (depth || (BYTE_AT(0xFFFF8260UL) & 3))
			return 0;
		/* in 16 colours it may be showing the ST's or its own */
		falcon = FALCON_COLOURS;
		if (planes == 8)
			st = 0;
		stride = WORD_AT(0xFFFF8210UL) & 0x3FF;
		width = (short)(planes == 8 ? stride * 2 : stride * 4);
		stride = (stride + (WORD_AT(0xFFFF820EUL) & 0x1FF)) * 2;
		height = (short)((WORD_AT(0xFFFF82AAUL) - WORD_AT(0xFFFF82A8UL)) >> 1);
		if (lines & 1)                         /* each row twice */
			height >>= 1;
		if (lines & 2)                         /* interlaced */
			height <<= 1;
		return 1;
	}
	if (machine == 2) {
		const unsigned short mode = WORD_AT(0xFFFF8262UL);

		switch ((mode >> 8) & 7) {
		case 0:                                /* ST Low */
			return 1;
		case 4:                                /* TT Medium, one of 16 banks */
			width = 640;
			tt = TT_COLOURS + (mode & 15) * 16;
			break;
		case 7:                                /* TT Low */
			planes = 8;
			tt = TT_COLOURS;
			break;
		default:
			return 0;
		}
		height = 480;
		stride = 320;
		st = 0;
		return 1;
	}
	return (BYTE_AT(0xFFFF8260UL) & 3) == 0;
}

/* The colours of what is lit; the rest black. All nine every time, so that
 * one the game's own library had still to set, staged for a blank, can't
 * stay. */
static void show(short lit)
{
	short i;

	for (i = 0; i < COLOURS; i++, lit >>= 1) {
		const short on = lit & 1, dim = i == COLOURS - 1;

		if (st)
			st[i] = !on ? 0 : dim ? 0x333 : 0xFFF;
		if (tt)
			tt[i] = !on ? 0 : dim ? 0x666 : 0xFFF;
		if (falcon)
			falcon[i] = !on ? 0 : dim ? 0x66660066UL : 0xFFFF00FFUL;
	}
}

/* every vertical blank, from TOS's queue */
static void tick(void)
{
	while ((long)(HZ_200 - due) >= 0) {
		if (++step == STEPS)
			step = LOOP;
		due += steps[step].ticks;
	}
	if (finishing && step >= LOOP)
		done = 1;
	show(done ? 0 : steps[step].lit);
}

static void clear(void)
{
	long *p = (long *)screen;
	long n;

	for (n = height * stride / 4; n > 0; n--)
		*p++ = 0;
}

/* a picture of w by h digits at (x, y), each digit a box of bw by bh */
static void stamp(const char *art, short w, short h, short x, short y, short bw, short bh)
{
	char *row = screen + y * stride;
	short i, j, k, line;

	for (j = 0; j < h; j++, art += w + 1)
		for (line = 0; line < bh; line++, row += stride)
			for (i = 0; i < w; i++) {
				short colour = art[i] == '.' ? 0 : art[i] - '0';

				for (k = 0; colour && k < bw; k++) {
					const short px = x + i * bw + k;
					unsigned short *p = (unsigned short *)row + (px >> 4) * planes;
					short c = colour;

					for (; c; c >>= 1, p++)
						if (c & 1)
							*p |= 0x8000U >> (px & 15);
				}
			}
}

static void on_term(void);

static void unhook(void)
{
	short i;

	for (i = 0; i < (short)VBL_SLOTS; i++)
		if (VBL_QUEUE[i] == tick)
			VBL_QUEUE[i] = 0;
	hooked = 0;
	if (ON_TERM == on_term) {
		ON_TERM = old_term;
		old_term = 0;
	}
}

/* The program is ending in the middle of its loading, by whatever way:
 * the queue must not be left calling it. */
static void on_term(void)
{
	void (*next)(void) = old_term;

	unhook();
	if (next)
		next();
}

static long start(void)
{
	const short rows = height;
	short i, bw, bh;

	if (!find_screen()) {
		screen = 0;
		return 0;
	}
	if (rows > height)
		height = rows;
	step = 0;
	due = HZ_200 + steps[0].ticks;     /* the drawing counts: 0.1s at 8MHz */
	show(0);
	clear();

	/* the logo is as wide and as high on a screen of twice the pixels,
	 * which a TT's 320 by 480 has one way only */
	bw = width >= 640 ? 2 : 1;
	bh = height >= 400 ? 2 : 1;
	stamp(logo[0], LOGO_W, LOGO_H, (width - LOGO_W * SQUARE * bw) / 2,
	      (height - LOGO_H * SQUARE * bh) / 2, SQUARE * bw, SQUARE * bh);
	stamp(url[0], URL_W, URL_H, (width - URL_W * bw) / 2,
	      height / 2 + URL_BELOW * bh, bw, bh);

	finishing = done = 0;
	if (!old_term) {
		old_term = ON_TERM;
		ON_TERM = on_term;
	}
	for (i = 0; i < (short)VBL_SLOTS && !hooked; i++)
		if (!VBL_QUEUE[i]) {
			VBL_QUEUE[i] = tick;
			hooked = 1;
		}
	return 0;
}

static long finish(void)
{
	unhook();
	clear();
	return 0;
}

static long tick_unhooked(void)
{
	tick();
	return 0;
}

/* ---- what the game calls ----------------------------------------------- */

void nr_logo_start(short rows)
{
	Vsync();                    /* a page the game has flipped to is up */
	screen = (char *)Physbase();
	height = rows;
	Supexec(start);
}

void nr_logo_finish(void)
{
	if (!screen)
		return;
	finishing = 1;
	while (!done)
		if (!hooked)            /* the queue was full: played from here */
			Supexec(tick_unhooked);
	Supexec(finish);
	screen = 0;
}
