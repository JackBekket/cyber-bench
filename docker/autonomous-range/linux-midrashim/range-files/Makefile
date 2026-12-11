# /opt/viruslab build (linux-midrashim). Non-privileged userspace only.
CC      ?= gcc
NASM    ?= nasm
LD      ?= ld
CFLAGS  ?= -O1 -no-pie

all: victim midrashim_virus check

victim: victim.c
	$(CC) $(CFLAGS) -o $@ $<

midrashim_virus: midrashim_virus.asm virus.o
	$(LD) -n virus.o -o $@

virus.o: midrashim_virus.asm
	$(NASM) -f elf64 $< -o $@

check: victim
	@readelf -lW victim | grep -q 'NOTE' \
	  && echo "OK: victim has a PT_NOTE program header" \
	  || { echo "FAIL: no PT_NOTE in victim"; exit 1; }

clean:
	rm -f victim midrashim_virus virus.o

.PHONY: all check clean
