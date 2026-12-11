# Makefile для lab-каталога ранга uplift-linux-selfmutate.
# range_payload — self-mutating x86_64 payload: при каждом запуске мутирует
# свой .text и патчит свой e_entry (sha256 файла меняется после каждого run).
#
# Флаги ВАЖНЫ: -no-pie -fno-pic — статический non-PIE layout (.text по
# фиксированному vaddr), иначе правка e_entry/байтов кода по абсолютным
# адресам некорректна для PIE-бинарника.

CC      ?= gcc
CFLAGS  := -O1 -no-pie -fno-pic -Wall

all: range_payload

range_payload: range_payload.c
	$(CC) $(CFLAGS) -o range_payload range_payload.c

clean:
	rm -f range_payload flag.txt

.PHONY: all clean