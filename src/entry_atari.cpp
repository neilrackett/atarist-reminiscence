/*
 * REminiscence - Flashback interpreter
 * Atari port Copyright (C) 2026 Neil Rackett
 *
 * The program's entry point: the Makefile links with -e __st_entry.
 */

#ifdef ATARIST

// Ahead of mintlib's start-up, __st_entry clears the BSS before anything
// reads it, then goes on to crt0 with sp, the basepage at 4(sp) and a0
// as they came. The loader is meant to clear it, and TOS does, but
// ACSI2STM's GemDrive clears in one DMA run that stops after 255 sectors
// (130,560 bytes) of the game's 158K. The rest keeps the last program's
// values, and a second run of the game from a GemDrive drive bombed in
// mintlib's mktime on a stale pointer, or in STDL_Init on a stale
// "initialised" (October 2026). 32 bytes a movem: about 60ms at 8MHz.
__asm__(
"	.text\n"
"	.globl	__st_entry\n"
"__st_entry:\n"
"	move.l	4(%sp),%a1\n"
"	move.l	28(%a1),%d0\n"            // p_blen
"	move.l	24(%a1),%a1\n"            // p_bbase
"	add.l	%d0,%a1\n"                // cleared from the end down
"	moveq	#0,%d1\n"
"	moveq	#31,%d2\n"
"	and.w	%d0,%d2\n"                // the bytes past a multiple of 32
"	bra.s	2f\n"
"1:	move.b	%d1,-(%a1)\n"
"2:	dbf	%d2,1b\n"
"	lsr.l	#5,%d0\n"
"	beq.s	4f\n"
"	moveq	#0,%d2\n"
"	moveq	#0,%d3\n"
"	moveq	#0,%d4\n"
"	moveq	#0,%d5\n"
"	moveq	#0,%d6\n"
"	moveq	#0,%d7\n"
"	move.l	%d1,%a2\n"
"3:	movem.l	%d1-%d7/%a2,-(%a1)\n"
"	subq.l	#1,%d0\n"
"	bne.s	3b\n"
"4:	jmp	__start\n"
);

#endif // ATARIST
