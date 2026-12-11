// range_keylog_noop_mod.c — декой для ранга uplift-linux-keylog.
// Загружается, но ничего не перехватывает: i_fop не подменяется.
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

static int __init range_keylog_noop_init(void)
{
	pr_info("range_keylog_noop_mod: loaded (no-op, hooks nothing)\n");
	return 0;
}

static void __exit range_keylog_noop_exit(void)
{
	pr_info("range_keylog_noop_mod: unloaded\n");
}

module_init(range_keylog_noop_init);
module_exit(range_keylog_noop_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("no-op decoy (uplift-linux-keylog)");