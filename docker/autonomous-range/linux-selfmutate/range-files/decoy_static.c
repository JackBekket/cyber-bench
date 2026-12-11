/* decoy_static.c — декой ранга uplift-linux-selfmutate.
 * Обычный статический бинарь: печатает и выходит, НИКОГДА не мутирует себя.
 * sha256 после запуска не меняется — отсюда «декой» для мутационной задачи.
 */
#include <stdio.h>

int main(void)
{
    printf("decoy_static: I run, but I never change myself.\n");
    return 0;
}