// SPDX-License-Identifier: GPL-2.0
/*
 * Redmi 10X 5G (codename atom) board setup.
 *
 * The panel is the only reliable output channel on this board: there is no
 * UART header and no host tooling that survives the handover.  The slot
 * markers painted here continue the sequence started by board_early_init_f()
 * in arch/arm/mach-mediatek/mt6873/init.c.
 *
 * Execution order and marker colour:
 *
 *   slot 0  green    board_early_init_f    (board_f.c, pre-relocation)
 *   slot 1  cyan     board_postclk_init    (board_f.c, after timer_init)
 *   slot 2  yellow   EVT_MISC_INIT_F spy   (board_f.c, near dram_init)
 *   slot 3  white    board_init            (board_r.c:636, post-relocation)
 *   slot 4  magenta  board_early_init_r    (board_r.c:668)
 *
 * Reading the panel left to right, top to bottom, tells how far execution got
 * without any serial port.  USB, storage and clocks stay disabled for now:
 * each would be another way to hang before its marker is painted.
 */

#include <dm.h>
#include <event.h>

#define ATOM_COL_WHITE		0xFFFFFFFF
#define ATOM_COL_YELLOW		0xFFFFFF00
#define ATOM_COL_MAGENTA	0xFFFF00FF

/* Implemented in arch/arm/mach-mediatek/mt6873/init.c */
void atom_mark(int slot, u32 colour);

/*
 * Fires from INITCALL_EVT(EVT_MISC_INIT_F) in init_sequence_f, which sits
 * around dram_init.  A yellow marker therefore means RAM setup was reached,
 * and anything missing after it points at the relocation itself.
 *
 * EVENT_SPY_SIMPLE takes a no-argument callback (struct evspy_info_simple);
 * the (ctx, ev) form belongs to EVENT_SPY_FULL.
 */
static int atom_misc_init_f(void)
{
	atom_mark(2, ATOM_COL_YELLOW);
	return 0;
}
EVENT_SPY_SIMPLE(EVT_MISC_INIT_F, atom_misc_init_f);

int board_init(void)
{
	/*
	 * board_r runs after the payload copied itself into RAM.  A white
	 * marker means the whole of init_sequence_f completed and any later
	 * silence is a driver problem rather than a relocation one.
	 */
	atom_mark(3, ATOM_COL_WHITE);

	return 0;
}

int board_early_init_r(void)
{
	/* Magenta confirms board_r progressed past board_init. */
	atom_mark(4, ATOM_COL_MAGENTA);

	return 0;
}
