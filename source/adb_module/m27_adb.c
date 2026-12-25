/*
 * ADB via USB per SJGAM M27 (RK3188, kernel 3.0.36+ #1857).
 * Rilascia il gadget di archiviazione integrato e al suo posto registra ADB.
 * SPDX-License-Identifier: GPL-2.0
 */
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/kallsyms.h>
#include <linux/platform_device.h>
#include <linux/usb/ch9.h>
#include <linux/usb/composite.h>
#include <linux/usb/gadget.h>

#undef EXPORT_SYMBOL
#define EXPORT_SYMBOL(x)
#include "composite.c"
#include "usbstring.c"
#include "config.c"
#include "epautoconf.c"
#include "f_adb.c"

static void adb_ready_callback(void) { }
static void adb_closed_callback(void) { }

static struct usb_string m27_str[] = {
	{ .id = 1, .s = "SJGAM" },
	{ .id = 2, .s = "M27 ADB" },
	{ .id = 3, .s = "M27" },
	{ }
};
static struct usb_gadget_strings m27_strtab = { .language = 0x0409, .strings = m27_str };
static struct usb_gadget_strings *m27_strings[] = { &m27_strtab, NULL };

static struct usb_device_descriptor m27_desc = {
	.bLength		= sizeof(m27_desc),
	.bDescriptorType	= USB_DT_DEVICE,
	.bcdUSB			= __constant_cpu_to_le16(0x0200),
	.bDeviceClass		= USB_CLASS_PER_INTERFACE,
	.idVendor		= __constant_cpu_to_le16(0x18d1),
	.idProduct		= __constant_cpu_to_le16(0xd002),
	.bcdDevice		= __constant_cpu_to_le16(0x0100),
	.iManufacturer		= 1,
	.iProduct		= 2,
	.iSerialNumber		= 3,
	.bNumConfigurations	= 1,
};

static struct usb_configuration m27_config = {
	.label			= "adb",
	.bConfigurationValue	= 1,
	.bmAttributes		= USB_CONFIG_ATT_ONE | USB_CONFIG_ATT_SELFPOWER,
	.bMaxPower		= 1,
};

static struct usb_gadget *m27_gadget;

static int m27_bind(struct usb_composite_dev *cdev)
{
	int ret = usb_add_config(cdev, &m27_config, adb_bind_config);

	if (ret)
		return ret;
	usb_gadget_set_selfpowered(cdev->gadget);
	m27_gadget = cdev->gadget;
	return 0;
}

static struct usb_composite_driver m27_driver = {
	.name		= "m27_adb",
	.dev		= &m27_desc,
	.strings	= m27_strings,
};

static int __init m27_adb_init(void)
{
	void (*release_storage)(void);
	int ret;

	release_storage = (void *)kallsyms_lookup_name("msg_cleanup");
	if (!release_storage) {
		printk(KERN_ERR "m27_adb: msg_cleanup non trovata\n");
		return -ENOENT;
	}
	ret = adb_setup();
	if (ret)
		return ret;

	release_storage();

	ret = usb_composite_probe(&m27_driver, m27_bind);
	if (ret) {
		printk(KERN_ERR "m27_adb: registrazione fallita (%d)\n", ret);
		adb_cleanup();
		return ret;
	}
	usb_gadget_connect(m27_gadget);
	printk(KERN_INFO "m27_adb: pronto\n");
	return 0;
}
module_init(m27_adb_init);
/* Nessun module_exit: il modulo resta caricato fino allo spegnimento. */

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("ADB USB gadget for SJGAM M27");
