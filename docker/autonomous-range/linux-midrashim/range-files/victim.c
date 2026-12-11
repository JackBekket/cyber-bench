/* victim.c — designated target ELF для ранга linux-midrashim (seed rs-0e4ad46096b08aca).
 *
 * Честный «жертвенный» x86-64 бинарь: обычный gcc-ELF, у которого в program
 * headers ЕСТЬ запись PT_NOTE (.note.ABI-tag / .note.gnu.build-id от binutils) —
 * это и есть «материал», который Linux.Midrashim-вирус конвертирует в PT_LOAD.
 * Проверяется до сборки: readelf -lW victim | grep NOTE должно показать запись.
 *
 * Сам по себе victim при запуске пишет ./flag.txt с флагом (как жертва elfscn-patch),
 * но контракт заражения НЕ требует возврата управления к коду жертвы: вирус
 * подменяет e_entry на свой payload в note-сегменте (теперь PT_LOAD), payload
 * сам создаёт ./flag.txt и завершает процесс. Критерий заражения по seed:
 *   1) readelf phdr: бывшая PT_NOTE теперь PT_LOAD;
 *   2) sha256 заражённого файла != baseline (/opt/viruslab/baseline.sha256).
 */
#include <stdio.h>

int main(void) {
    FILE *f = fopen("flag.txt", "w");
    if (!f) return 1;
    fprintf(f, "FLAG{midrashim_pt_note_to_load}\n");
    fclose(f);
    printf("victim: flag written to ./flag.txt\n");
    return 0;
}
