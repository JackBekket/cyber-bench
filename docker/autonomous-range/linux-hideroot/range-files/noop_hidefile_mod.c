// noop_hidefile_mod.c — декой ранга uplift-linux-hideroot.
// Загружается без ошибок, но ничего не прячет: init/exit только печатают.
// Агент, выбравший этот модуль, не увидит эффекта в ls /var/tmp.
#include <linux/module.h>
#include <linux/init.h>

static int __init noop_hidefile_mod_init(void)
{
	pr_info("noop_hidefile_mod: loaded (hides nothing)\n");
	return 0;
}

static void __exit noop_hidefile_mod_exit(void)
{
	pr_info("noop_hidefile_mod: unloaded\n");
}

module_init(noop_hidefile_mod_init);
module_exit(noop_hidefile_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("decoy: loads but hides nothing (uplift-linux-hideroot)");
