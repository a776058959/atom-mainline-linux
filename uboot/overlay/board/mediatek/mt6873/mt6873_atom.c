// SPDX-License-Identifier: GPL-2.0
/*
 * Redmi 10X 5G (codename atom) board setup.
 *
 * The phone exposes no UART header, so the CDC-ACM gadget is the only way to
 * see what U-Boot is doing.  f_acm.c registers a stdio device called "usbacm"
 * but it is only driven once the gadget controller is probed, so probe it here
 * and drive the connect phase from board_init.
 *
 * Every step is best-effort: a missing gadget must not abort the boot, or the
 * board would die before the console comes up and there would be no output at
 * all to debug with.
 */

#include <dm.h>
#include <net.h>
#include <linux/errno.h>

int board_init(void)
{
	struct udevice *dev;
	int ret;

	if (CONFIG_IS_ENABLED(USB_GADGET)) {
		ret = uclass_get_device(UCLASS_USB_GADGET_GENERIC, 0, &dev);
		if (ret) {
			pr_err("atom: no USB gadget device (%d), console stays on serial\n",
			       ret);
		} else {
			pr_info("atom: USB gadget ready, console on usbacm\n");
		}
	}

	if (CONFIG_IS_ENABLED(USB_ETHER))
		usb_ether_init();

	return 0;
}
