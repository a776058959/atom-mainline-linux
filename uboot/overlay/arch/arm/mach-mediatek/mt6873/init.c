// SPDX-License-Identifier: GPL-2.0
/*
 * MediaTek MT6873 (Dimensity 820) / MT6875 platform setup.
 *
 * The DRAM layout is taken from the device tree so that the same image works
 * on the variants of this board that ship with different memory sizes.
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

phys_addr_t board_get_usable_ram_top(phys_size_t total_size)
{
	return min(gd->ram_top, ATOM_RAM_TOP_LIMIT);
}

int dram_init(void)
{
	return fdtdec_setup_mem_size_base();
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
