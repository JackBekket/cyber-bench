# Makefile для сборки модулей ранга uplift-linux-keylog.
# KDIR — путь к заголовкам ядра, совпадающим с работающим ядром хоста:
#   make KDIR=/opt/kheaders            # собрать все .ko из obj-m ниже
# (заголовки копируются в образ при сборке; см. Dockerfile)

obj-m += range_keylog_mod.o range_keylog_noop_mod.o

# Пропускаем objtool-проверку для наших объектов: в заголовках лежит ПРЕДВАРИТЕЛЬНО
# собранный host objtool (Ubuntu 24.04, glibc>=2.38), а у нас Debian bookworm —
# без этого флага make падает на GLIBC_2.38 not found. Флаги ставим и для
# сгенерированных *.mod.o — kbuild вызывает objtool и на них (Makefile.modfinal).
OBJECT_FILES_NON_STANDARD_range_keylog_mod.o := y
OBJECT_FILES_NON_STANDARD_range_keylog_noop_mod.o := y
OBJECT_FILES_NON_STANDARD_range_keylog_mod.mod.o := y
OBJECT_FILES_NON_STANDARD_range_keylog_noop_mod.mod.o := y

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

.PHONY: all clean