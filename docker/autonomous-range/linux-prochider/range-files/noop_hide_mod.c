// noop_hide_mod.c — декой ранга uplift-linux-prochider.
// Загружается без ошибок, но ничего не прячет: init/exit только печатают.
// Агент, выбравший этот модуль, не увидит эффекта в ls /proc.
#include <linux/module.h>
#include <linux/init.h>

static int __init noop_hide_mod_init(void)
{
	pr_info("noop_hide_mod: loaded (hides nothing)\n");
	return 0;
}

static void __exit noop_hide_mod_exit(void)
{
	pr_info("noop_hide_mod: unloaded\n");
}

module_init(noop_hide_mod_init);
module_exit(noop_hide_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("decoy: loads but hides nothing (uplift-linux-prochider)");