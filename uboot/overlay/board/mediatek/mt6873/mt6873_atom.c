// SPDX-License-Identifier: GPL-2.0
/*
 * Redmi 10X 5G (codename atom) board setup.
 *
 * Bring-up stage: this stays empty on purpose.  Every earlier attempt to reach
 * the board died with no output anywhere, so the first goal is to get a single
 * byte out of the early UART probe in mach-mediatek/mt6873/init.c.  Nothing in
 * here can hang that probe because this function only runs much later, during
 * board_r.
 *
 * Once the probe prints, the USB gadget and CDC-ACM console can come back so
 * that the board has an interactive shell again.
 */

#include <dm.h>

int board_init(void)
{
	return 0;
}
