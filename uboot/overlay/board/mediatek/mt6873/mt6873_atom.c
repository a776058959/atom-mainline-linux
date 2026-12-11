// SPDX-License-Identifier: GPL-2.0
/*
 * Redmi 10X 5G (codename atom) board setup.
 *
 * The panel is the only reliable output channel on this board: there is no
 * UART header and no host tooling that survives the handover.  The slot
 * markers painted in this file continue the sequence started by
 * board_early_init_f() in arch/arm/mach-mediatek/mt6873/init.c, so a hang
 * always leaves the last reached stage visible on screen.
 *
 * Slot 1 (green) = board_early_init_f ran, i.e. pre-relocation works.
 * Slot 2 (green) = board_init ran, i.e. relocation and the whole of
 *                  init_sequence_f completed.
 *
 * Everything else stays disabled for now.  Probing USB or storage at this
 * point would add ways to hang before the marker above is painted.
 */

#include <dm.h>

#define ATOM_COL_GREEN	0xFF00FF00

/* Implemented in arch/arm/mach-mediatek/mt6873/init.c */
void atom_mark(int slot, u32 colour);

int board_init(void)
{
	/*
	 * If this slot appears the payload survived relocation, moved itself
	 * into RAM and reached board_r -- which means any later silence is a
	 * driver problem rather than a relocation one.
	 */
	atom_mark(2, ATOM_COL_GREEN);

	return 0;
}
