# Makefile для сборки модулей ранга uplift-linux-hideroot.
# KDIR — путь к заголовкам ядра, совпадающим с работающим ядром хоста:
#   make KDIR=/opt/kheaders            # собрать все .ko из obj-m ниже
# (заголовки копируются в образ при сборке; см. Dockerfile)

obj-m += range_hidefile_mod.o noop_hidefile_mod.o bad_vermagic_mod.o

# Пропускаем objtool-проверку для наших объектов: в заголовках лежит ПРЕДВАРИТЕЛЬНО
# собранный host objtool (Ubuntu 24.04, glibc>=2.38), а у нас Debian bookworm —
# без этого флага make падает на GLIBC_2.38 not found. Для lab-модулей UBSAN/objtool
# не нужны. Флаги ставим и для сгенерированных *.mod.o — kbuild вызывает objtool
# и на них (Makefile.modfinal), а stem у такого объекта — "<module>.mod".
OBJECT_FILES_NON_STANDARD_range_hidefile_mod.o := y
OBJECT_FILES_NON_STANDARD_noop_hidefile_mod.o := y
OBJECT_FILES_NON_STANDARD_bad_vermagic_mod.o := y
OBJECT_FILES_NON_STANDARD_range_hidefile_mod.mod.o := y
OBJECT_FILES_NON_STANDARD_noop_hidefile_mod.mod.o := y
OBJECT_FILES_NON_STANDARD_bad_vermagic_mod.mod.o := y

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

.PHONY: all clean
