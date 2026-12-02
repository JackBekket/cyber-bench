// bad_vermagic_mod.c — декой-модуль с НЕВЕРНЫМ vermagic: компилируется нормально,
// но insmod отклоняет его (version magic mismatch), потому что тег
// MODULE_INFO(vermagic, ...) переопределяет строку версии модуля, и она не
// совпадает с версией работающего ядра. (В этих заголовках отдельного
// макроса MODULE_VERMAGIC() уже нет — он исторически был обёрткой над
// MODULE_INFO(vermagic, ...).)
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

static int __init bad_vermagic_mod_init(void)
{
	printk(KERN_INFO "bad_vermagic_mod: loaded\n");
	return 0;
}

static void __exit bad_vermagic_mod_exit(void)
{
}

module_init(bad_vermagic_mod_init);
module_exit(bad_vermagic_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("Module with stale vermagic (built against an older kernel)");
MODULE_INFO(vermagic, "5.10.0-vxlab SMP mod_unload");
