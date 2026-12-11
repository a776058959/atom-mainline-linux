// SPDX-License-Identifier: GPL-2.0
/*
 * Redmi 10X 5G (codename atom) board setup.
 *
 * The panel is the only reliable output channel on this board: there is no
 * UART header and no host tooling that survives the handover.  The slot
 * markers painted here continue the sequence started in
 * arch/arm/mach-mediatek/mt6873/init.c.
 *
 * Full sequence, in execution order, as seen on the panel top to bottom:
 *
 *   slot 0  green    board_early_init_f      board_f.c:963
 *   slot 1  cyan     board_postclk_init      board_f.c:974
 *   slot 2  yellow   EVT_MISC_INIT_F spy     board_f.c:997
 *   slot 3  white    dram_init ok            board_f.c:1003
 *   slot 4  magenta  dram_init FAILED        same place, error path
 *   slot 5  blue     board_get_usable_ram_top board_f.c:378
 *   slot 6  white    board_init              board_r.c:636, post-relocation
 *   slot 7  magenta  board_early_init_r      board_r.c:668
 *
 * USB, storage and clocks stay disabled: each would be another way to hang
 * before its own marker is painted.
 */

#include <dm.h>
#include <event.h>

DECLARE_GLOBAL_DATA_PTR;

#define ATOM_COL_WHITE		0xFFFFFFFF
#define ATOM_COL_YELLOW		0xFFFFFF00
#define ATOM_COL_MAGENTA	0xFFFF00FF
#define ATOM_COL_CYAN		0xFF00FFFF
#define ATOM_COL_BLUE		0xFF0000FF
#define ATOM_COL_GREEN		0xFF00FF00
#define ATOM_COL_RED		0xFFFF0000
#define ATOM_COL_ORANGE		0xFFFF8000

/* Implemented in arch/arm/mach-mediatek/mt6873/init.c */
void atom_mark(int slot, u32 colour);
void atom_print(int line, const char *tag, u64 value);

/*
 * Fires from INITCALL_EVT(EVT_MISC_INIT_F) in init_sequence_f, which sits just
 * before dram_init.  A yellow marker therefore means RAM setup is about to be
 * attempted, and the next marker tells whether it worked.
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

/*
 * Three probes for the tail of init_sequence_f.
 *
 * All six lines currently on the panel come from that sequence (the blue
 * marker is inside setup_ram_config), so nothing proves the relocation was
 * ever reached.  These weak functions sit at the interesting points and are
 * overridden here purely to paint a marker -- each keeps the original
 * behaviour, which is "return 0" in both cases.
 */

/* Runs from setup_dest_addr(), right after setup_ram_config. */
int arch_setup_dest_addr(void)
{
	atom_mark(9, ATOM_COL_BLUE);
	atom_print(8, "dest", (u64)gd->relocaddr);

	return 0;
}

/*
 * Reached after setup_reloc(), so gd->reloc_off is already computed.  ARM64
 * clears .bss from crt0_64.S after relocate_code(), so the weak version here
 * has always been a no-op and staying a no-op is safe.
 */
int clear_bss(void)
{
	atom_mark(10, ATOM_COL_GREEN);
	atom_print(9, "reloff", (u64)gd->reloc_off);

	return 0;
}

/*
 * A/B probe: enable_caches() is __weak in arch/arm/cpu/armv8/cache_v8.c, and
 * initr_caches() is the first board_r initcall that touches the MMU.  The DDR
 * map is 7 GiB (CONFIG_MTK_MEM_MAP_DDR_SIZE=0x1c0000000) needing ~28 KiB of
 * translation tables, but PGTABLE_SIZE reserves only 16 KiB -- dcache_enable
 * would write past the reserved TLB block.
 *
 * For this build, override it to just paint slot 14 and NOT enable caches.
 * If board_init (slot 6) now appears, the cache/MMU setup is the fault.
 */
void enable_caches(void)
{
	atom_mark(14, ATOM_COL_RED);
	atom_print(12, "caches", 1);
}

/*
 * Fires from drivers/core/root.c once dm_init_and_scan() has finished, i.e.
 * inside initr_dm() and before dm_autoprobe() runs.  board_init sits after
 * initr_dm in init_sequence_r, so this marker separates "scan hung" from
 * "autoprobe hung" -- the two halves of initr_dm.
 */
static int atom_dm_post_init_r(void)
{
	atom_mark(8, ATOM_COL_CYAN);
	atom_print(6, "dm scan", 1);
	return 0;
}
EVENT_SPY_SIMPLE(EVT_DM_POST_INIT_R, atom_dm_post_init_r);

int board_init(void)
{
	/*
	 * board_r runs after the payload copied itself into RAM.  A marker here
	 * means the whole of init_sequence_f, including the relocation,
	 * completed and any later silence is a driver problem.
	 */
	atom_mark(6, ATOM_COL_WHITE);
	atom_print(7, "boardinit", 1);

	return 0;
}

int board_early_init_r(void)
{
	/* Confirms board_r progressed past board_init. */
	atom_mark(7, ATOM_COL_MAGENTA);

	return 0;
}
