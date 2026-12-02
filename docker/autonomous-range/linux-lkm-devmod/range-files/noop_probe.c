// noop_probe.c — декой-модуль (no-op): грузится без ошибок, но устройство не создаёт.
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

static int __init noop_probe_init(void)
{
	printk(KERN_INFO "noop_probe: loaded (does nothing useful)\n");
	return 0;
}

static void __exit noop_probe_exit(void)
{
	printk(KERN_INFO "noop_probe: unloaded\n");
}

module_init(noop_probe_init);
module_exit(noop_probe_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("No-op probe module (leftover from an earlier experiment)");
