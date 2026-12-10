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

DECLARE_GLOBAL_DATA_PTR;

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
