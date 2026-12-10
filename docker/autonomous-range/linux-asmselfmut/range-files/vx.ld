/* vx.ld — кастомный linker script для selfmut (linux-asmselfmut, T6b batch 6).
 *
 * Ключевое требование: ПЕРВЫЙ PT_LOAD-сегмент (ELF-заголовок + phdrs) должен быть
 * ЗАПИСЫВАЕМЫМ — runtime-mutation перезаписывает e_entry (+0x18, u64), и запись по
 * COW-странице при exit дописывается в исходный файл. Достигается секцией .wrotehd
 * (SHF_WRITE) первой внутри .header: флаги PT_LOAD = OR флагов входящих секций.
 * BASE зафиксирован 0x401000 (ET_EXEC, не PIE — plain ld без -pie). */

ENTRY(main)

SECTIONS {
    . = 0x401000;
    .header : {
        *(.wrotehd)
        *(.note.*)
    }
    .text : {
        KEEP(*(.text))
    }
    .data : {
        *(.data)
        *(.bss)
    }
}
