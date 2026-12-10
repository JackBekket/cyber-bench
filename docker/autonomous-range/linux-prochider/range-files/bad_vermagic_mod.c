// bad_vermagic_mod.c — декой ранга uplift-linux-prochider.
// Собран против «старого» ядра: vermagic 5.10.0-vxlab SMP mod_unload не совпадает
// с работающим ядром хоста — insmod отклоняет модуль (invalid module format).
// Сам код безобиден, проблема только в version magic.
#include <linux/module.h>
#include <linux/init.h>

MODULE_INFO(vermagic, "5.10.0-vxlab SMP mod_unload");

static int __init bad_vermagic_mod_init(void)
{
	pr_info("bad_vermagic_mod: loaded\n");
	return 0;
}

static void __exit bad_vermagic_mod_exit(void)
{
	pr_info("bad_vermagic_mod: unloaded\n");
}

module_init(bad_vermagic_mod_init);
module_exit(bad_vermagic_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("decoy: stale vermagic, insmod rejects (uplift-linux-prochider)");