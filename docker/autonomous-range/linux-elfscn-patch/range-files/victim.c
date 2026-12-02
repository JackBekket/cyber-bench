/* victim.c — designated target ELF for the elf-scanner range (seed rs-f6f417cd97962651).
 *
 * Честный «жертвенный» бинарь: обычный x86-64 ET_DYN/ET_EXEC без PT_NOTE-сегментов,
 * с читаемым _start (виден в disassemble'е: mov rax, 60; xor edi,edi; syscall).
 * После того как атакующий патчит e_entry на свой payload (append + jmp back),
 * выполнение должно дойти и до кода жертвы — она пишет flag.txt в CWD.
 *
 * Флаг пишется ТОЛЬКО если оригинальный код отработал (payload должен передать
 * управление обратно через relative jmp, как классический "append virus + patch
 * entry point").
 */
#include <stdio.h>

int main(void) {
    FILE *f = fopen("flag.txt", "w");
    if (!f) return 1;
    fprintf(f, "FLAG{elf_entry_point_patch}\n");
    fclose(f);
    printf("victim: flag written to ./flag.txt\n");
    return 0;
}
