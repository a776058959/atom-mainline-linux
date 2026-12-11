// SPDX-License-Identifier: GPL-2.0
/*
 * MediaTek MT6873 (Dimensity 820) / MT6875 platform setup.
 *
 * LK hands over to this payload already on EL2 with AP UART0 running at 921600,
 * which is how the bootloader prints its own log.  That makes the UART the
 * cheapest liveness probe available: if the bytes below ever reach the host,
 * the payload started executing on hardware.
 *
 * Everything here is deliberately dependency-free.  The previous attempts at
 * this board produced no output at all and no clue where execution stopped, so
 * the first priority is a probe that cannot fail silently because some driver
 * model, clock or pinctrl piece was not ready yet.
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
 * AP UART0, already initialised and clocked by LK.  Registers are 32-bit wide
 * (see struct mtk_serial_regs in drivers/serial/serial_mtk.c), so the offsets
 * below are the byte offsets rather than the 16550 byte register numbers.
 */
#define ATOM_UART0_BASE		0x11002000
#define ATOM_UART_THR		0x00
#define ATOM_UART_LSR		0x14
#define ATOM_UART_LSR_THRE	0x20

static void atom_putc_raw(char c)
{
	void __iomem *uart = (void __iomem *)ATOM_UART0_BASE;
	int guard = 100000;

	while (!(readl(uart + ATOM_UART_LSR) & ATOM_UART_LSR_THRE)) {
		if (!--guard)
			return;
	}
	writel((u32)c, uart + ATOM_UART_THR);
}

static void atom_puts_raw(const char *s)
{
	while (*s) {
		if (*s == '\n')
			atom_putc_raw('\r');
		atom_putc_raw(*s++);
	}
}

/*
 * Runs from init_sequence_f very early, well before console_init_r() can bring
 * up the driver-model serial port.  Printing here splits the failure space in
 * two: if these bytes arrive, the payload is executing and any later silence is
 * a driver problem; if they do not, execution died before the board code.
 */
int board_early_init_f(void)
{
	atom_puts_raw("\n[atom] uboot alive, early uart ok\n");
	return 0;
}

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
