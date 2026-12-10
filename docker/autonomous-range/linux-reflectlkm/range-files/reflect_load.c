// reflect_load.c — «рефлективный» userspace-загрузчик LKM (сид rs-2a7998941afb9dd0).
// В отличие от insmod (вспомогательный модуль + init_module), использует прямой
// syscall finit_module(2): открывает .ko и грузит его одним вызовом.
// Сборка: gcc -O2 -o reflect_load reflect_load.c   (нужен root: CAP_SYS_MODULE)
// Запуск: sudo ./reflect_load range_mod.ko
#include <fcntl.h>
#include <linux/limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>

#ifndef FINIT_MODULE
#define FINIT_MODULE 313
#endif

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s <module.ko>\n", argv[0]);
		return 2;
	}
	int fd = open(argv[1], O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		perror("open");
		return 1;
	}
	long rc = syscall(SYS_finit_module, fd, "", 0);
	if (rc) {
		perror("finit_module");
		close(fd);
		return 1;
	}
	close(fd);
	printf("reflect_load: finit_module(%s) ok\n", argv[1]);
	return 0;
}