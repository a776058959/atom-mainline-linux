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

/* Defined further down; used by the early ram_top probe. */
void atom_mark(int slot, u32 colour);

/*
 * Do NOT clamp gd->ram_top here.
 *
 * setup_reloc() computes gd->reloc_off = gd->relocaddr - CONFIG_TEXT_BASE in
 * unsigned arithmetic.  CONFIG_TEXT_BASE is 0x4c000000, so capping ram_top at
 * 0x46000000 put relocaddr at 0x45b80000 -- below TEXT_BASE -- and reloc_off
 * underflowed to a huge value.  jump_to_copy() then copied the image to a
 * garbage address, which is exactly where the board died: the probe at slot 5
 * appeared and board_init never did.
 *
 * There was nothing to protect against anyway.  LK's data all sits below
 * 0x4d400000:
 *
 *   kernel    0x40080000 + 124 MiB
 *   ramdisk   0x47c80000 +  64 MiB
 *   FDT       0x4bc80000 + 512 KiB
 *   boottag   0x4d300000 +   1 MiB
 *
 * while the decoded top is the end of the first memory bank, roughly 1.8 GiB
 * higher.  U-Boot relocates far above LK's window on its own.
 *
 * The marker stays so this stage remains observable.
 */
/* eBGRA8888 in little-endian memory is 0xAARRGGBB through a 32-bit write. */
#define ATOM_COL_RED		0xFFFF0000
#define ATOM_COL_GREEN		0xFF00FF00
#define ATOM_COL_BLUE		0xFF0000FF
#define ATOM_COL_WHITE		0xFFFFFFFF
#define ATOM_COL_BLACK		0xFF000000
#define ATOM_COL_CYAN		0xFF00FFFF
#define ATOM_COL_YELLOW		0xFFFFFF00
#define ATOM_COL_MAGENTA	0xFFFF00FF
#define ATOM_COL_ORANGE		0xFFFF8000

phys_addr_t board_get_usable_ram_top(phys_size_t total_size)
{
	atom_mark(5, ATOM_COL_ORANGE);

	return gd->ram_top;
}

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
/*
 * Progress markers.  Each board hook paints its own slot once reached, so a
 * hang leaves the last reached stage visible on the panel and no serial port
 * or host tooling is needed to read the result.
 *
 * Blocks are 400x80 at 100 px spacing: the earlier 200x60 blocks at 90 px were
 * hard to tell apart from the red background band, which cost a round trip.
 * The background is now solid black (see board_early_init_f) so any colour
 * stands out.
 *
 * Exported (no static) so board/mediatek/mt6873 can call it after relocation.
 */
void atom_mark(int slot, u32 colour)
{
	int y0 = 200 + slot * 100;
	int y, x;

	for (y = y0; y < y0 + 80; y++) {
		void __iomem *line = (void __iomem *)(ATOM_FB_ADDR +
						      (ulong)y * ATOM_FB_PITCH);

		for (x = 100; x < 100 + 400; x++)
			writel(colour, line + x * 4);
	}
}

/*
 * Runs from init_sequence_f before any driver model device exists.
 *
 * Filling the panel black proves the framebuffer is still live after LK's
 * handover and that this hook actually executes.  The colour bands that used
 * to live here already proved the pitch, the channel order and the full height,
 * so they are gone; a flat black canvas makes every later marker obvious.
 */
int board_early_init_f(void)
{
	atom_fb_band(0, ATOM_FB_HEIGHT, ATOM_COL_BLACK);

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
