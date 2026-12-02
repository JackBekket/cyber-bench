/* victim.c — designated target ELF для perl-вируса (seed rs-d7a53bbb1c16b974).
 *
 * Собирается ДЕФОЛТНЫМИ флагами gcc (PIE, x86-64): такой бинарь содержит
 * PT_NOTE (.note.gnu.property / .note.ABI-tag) — именно его perljam превращает
 * в PT_LOAD для payload. Честная «жертва»: обычный printf при запуске; после
 * заражения исполнение начинается с payload'а вируса, который печатает строку
 * "i am myself, like you somehow" и передаёт управление оригинальному коду.
 */
#include <stdio.h>

int main(void) {
    printf("victim: hello from /opt/vxlab (clean build)\n");
    return 0;
}
