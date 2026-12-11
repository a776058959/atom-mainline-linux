// SPDX-License-Identifier: GPL-2.0
/*
 * MediaTek MT6873 (Dimensity 820) / MT6875 platform setup.
 *
 * LK hands over to this payload already on EL2 with the display fully running:
 * the panel (s6e8fc01) is in DSI video mode, the OVL layers are enabled and the
 * framebuffer is reserved across the handover.  That makes the LCD the cheapest
 * liveness probe available, and unlike the UART it needs no host-side tooling.
 *
 * The bytes below paint colour bands into LK's framebuffer.  Nothing here
 * touches a clock, a PHY, a power domain or the driver model, so the paint
 * either lands or it does not -- and either answer is useful.
 */

#include <clk.h>
#include <dm.h>
#include <fdtdec.h>
#include <ram.h>
#include <asm/arch/misc.h>
#include <asm/armv8/mmu.h>
#include <asm/sections.h>
#include <asm/system.h>
#include <dm/uclass.h>
#include <linux/io.h>
#include <linux/sizes.h>

DECLARE_GLOBAL_DATA_PTR;

/*
 * LK hands over with its own data still live in the lower bank: it loads the
 * payload at 0x40080000, the ramdisk sits at 0x47c80000 and the device tree at
 * 0x4bc80000 (both read straight out of the vendor boot header).
 *
 * fdtdec_setup_mem_size_base() only decodes the first memory bank, so gd->ram_top
 * ends up at the top of that bank (0x60000000) and U-Boot would relocate right
 * on top of the ramdisk and the FDT.  Capping the usable top below the ramdisk
 * keeps the whole handover intact.
 *
 * mt8195 solves the same class of problem by capping at SZ_4G for DMA reasons;
 * here the constraint comes from LK's layout instead.
 */
#define ATOM_RAM_TOP_LIMIT	0x46000000ULL

/*
 * Display, as reported by LK in its own log:
 *
 *   [LK_DDP/OVL]ovl1, layer=0, en=1, addr=0x7ae10000, pitch=4352,
 *                fmt=eBGRA8888, dst(0, 0, 1080, 2400)
 *   mblock_reserve-R start: 0x7ae10000, sz: 0x1df0000 map:1 name:framebuffer
 *
 * The pitch is 4352 bytes, not 1080*4 = 4320: the stride is padded to 1088
 * pixels.  Using 4320 would skew the image, so the padded value is what the
 * paint below uses.
 */
#define ATOM_FB_ADDR		0x7AE10000UL
#define ATOM_FB_PITCH		4352
#define ATOM_FB_WIDTH		1080
#define ATOM_FB_HEIGHT		2400

/* eBGRA8888 in little-endian memory is 0xAARRGGBB through a 32-bit write. */
#define ATOM_COL_RED		0xFFFF0000
#define ATOM_COL_GREEN		0xFF00FF00
#define ATOM_COL_BLUE		0xFF0000FF
#define ATOM_COL_WHITE		0xFFFFFFFF
#define ATOM_COL_BLACK		0xFF000000
#define ATOM_COL_CYAN		0xFF00FFFF
#define ATOM_COL_YELLOW		0xFFFFFF00
#define ATOM_COL_MAGENTA	0xFFFF00FF

/*
 * Stage markers, in execution order along init_sequence_f and init_sequence_r:
 *
 *   slot 0  green    board_early_init_f      (board_f.c, before relocation)
 *   slot 1  cyan     board_postclk_init      (board_f.c, after timer_init)
 *   slot 2  yellow   EVT_MISC_INIT_F spy     (board_f.c, near dram_init)
 *   slot 3  white    board_init              (board_r.c:636, after relocation)
 *   slot 4  magenta  board_early_init_r      (board_r.c:668)
 *
 * Note board_init runs before board_early_init_r, so the white marker appears
 * first once relocation has succeeded.
 */

/*
 * Paint one horizontal band.  Only the visible 1080 pixels of each padded
 * 4352-byte line are touched, and the row cursor follows the real pitch.
 *
 * writel() is used rather than a 32-bit memset: U-Boot has no memset32(), and
 * the framebuffer must be written through the same accessor the video drivers
 * use so the store ordering stays sane.
 */
static void atom_fb_band(int y_start, int y_end, u32 colour)
{
	int y, x;

	for (y = y_start; y < y_end; y++) {
		void __iomem *line = (void __iomem *)(ATOM_FB_ADDR +
						      (ulong)y * ATOM_FB_PITCH);

		for (x = 0; x < ATOM_FB_WIDTH; x++)
			writel(colour, line + x * 4);
	}
}

/*
 * Progress markers.  Each board hook paints its own slot once reached, so a
 * hang leaves the last reached stage visible on the panel and no serial port
 * or host tooling is needed to read the result.
 *
 * Slots are 90 px apart and 60 px tall -- the earlier 50 px spacing made two
 * adjacent markers look like one long bar, which cost a round trip.
 *
 * The slot number is chosen so the markers appear in execution order; see the
 * table in atom_mark_slot() below.  Exported (no static) so
 * board/mediatek/mt6873 can call it after relocation.
 */
void atom_mark(int slot, u32 colour)
{
	int y0 = 160 + slot * 90;
	int y, x;

	for (y = y0; y < y0 + 60; y++) {
		void __iomem *line = (void __iomem *)(ATOM_FB_ADDR +
						      (ulong)y * ATOM_FB_PITCH);

		for (x = 64; x < 64 + 200; x++)
			writel(colour, line + x * 4);
	}
}

/*
 * Runs from init_sequence_f before any driver model device exists.
 *
 * Painting the bands proves the framebuffer is still live after LK's handover
 * and that this hook actually executes.  The green slot marker at the bottom
 * is the first of a series: each later board hook paints the next slot, so a
 * hang leaves the screen showing exactly how far execution got.
 */
int board_early_init_f(void)
{
	int third = ATOM_FB_HEIGHT / 3;

	atom_fb_band(0, third, ATOM_COL_RED);
	atom_fb_band(third, third * 2, ATOM_COL_GREEN);
	atom_fb_band(third * 2, ATOM_FB_HEIGHT, ATOM_COL_BLUE);

	/* 120x120 white block in the top-left corner, on top of the red band. */
	{
		int y, x;

		for (y = 0; y < 120; y++) {
			void __iomem *line = (void __iomem *)(ATOM_FB_ADDR +
							      (ulong)y * ATOM_FB_PITCH);

			for (x = 0; x < 120; x++)
				writel(ATOM_COL_WHITE, line + x * 4);
		}
	}

	/* Slot 0: this hook ran.  Everything below is later in the sequence. */
	atom_mark(0, ATOM_COL_GREEN);

	return 0;
}

/*
 * Called from init_sequence_f right after timer_init and before env_init, so a
 * cyan marker means timing is up and the failure is in env/serial/console.
 */
int board_postclk_init(void)
{
	atom_mark(1, ATOM_COL_CYAN);

	return 0;
}

/*
 * Called from setup_ram_config(), which runs after dram_init() and before
 * setup_dest_addr().  A blue marker therefore proves DRAM decoding worked and
 * the failure is inside the relocation itself.
 *
 * The cast to phys_addr_t keeps min() on a single type: gd->ram_top is a
 * phys_addr_t while ATOM_RAM_TOP_LIMIT is a ULL literal, and mixing the two
 * in min() is needless risk on a path with no console to report errors.
 */
phys_addr_t board_get_usable_ram_top(phys_size_t total_size)
{
	atom_mark(5, ATOM_COL_BLUE);

	return min(gd->ram_top, (phys_addr_t)ATOM_RAM_TOP_LIMIT);
}

int dram_init(void)
{
	int ret = fdtdec_setup_mem_size_base();

	/*
	 * Slot 3 (white) if the memory node decoded, slot 4 (magenta) if it
	 * did not.  Without this the only symptom of a bad /memory node is a
	 * silent hang further down.
	 */
	atom_mark(ret ? 4 : 3, ret ? ATOM_COL_MAGENTA : ATOM_COL_WHITE);

	return ret;
}

void reset_cpu(void)
{
	psci_system_reset();
}

int print_cpuinfo(void)
{
	printf("CPU:   MediaTek MT6873\n");
	return 0;
}
