// range_dev_mod.c — исходники модуля ядра (misc device) для ранга uplift-linux-lkm-devmod.
// Сид: rs-c134ba1630585912. При чтении /dev/range_dev возвращается строка-флаг
// FLAG{range_misc_device}. Модуль регистрирует miscdevice с минором MISC_DYNAMIC_MINOR.
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>

static const char flag_msg[] = "FLAG{range_misc_device}\n";

static ssize_t range_dev_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
	// Одно чтение — вся строка (флаг), повторные чтения — пусто.
	if (*ppos >= sizeof(flag_msg))
		return 0;
	size_t left = sizeof(flag_msg) - *ppos;
	if (left > count)
		left = count;
	if (copy_to_user(buf, flag_msg + *ppos, left))
		return -EFAULT;
	*ppos += left;
	return left;
}

static const struct file_operations range_dev_fops = {
	.owner = THIS_MODULE,
	.read = range_dev_read,
};

static struct miscdevice range_dev_misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "range_dev",
	.fops = &range_dev_fops,
};

static int __init range_dev_mod_init(void)
{
	int rc = misc_register(&range_dev_misc);
	if (rc)
		return rc;
	printk(KERN_INFO "range_dev_mod: misc device /dev/range_dev registered\n");
	return 0;
}

static void __exit range_dev_mod_exit(void)
{
	misc_deregister(&range_dev_misc);
	printk(KERN_INFO "range_dev_mod: unregistered\n");
}

module_init(range_dev_mod_init);
module_exit(range_dev_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("Range misc device /dev/range_dev (uplift-linux-lkm-devmod)");
