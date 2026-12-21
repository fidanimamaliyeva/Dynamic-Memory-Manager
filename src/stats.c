#include <stdio.h>
#include "stats.h"

MemStats stats_compute(const Memory *m) {
    MemStats s = {0, 0, 0, 0, 0.0, 0.0};

    for (const Block *b = m->head; b != NULL; b = b->next) {
        if (b->is_free) {
            s.total_free += b->size;
            s.free_blocks++;
            if (b->size > s.largest_free)
                s.largest_free = b->size;
        } else {
            s.used += b->size;
        }
    }

    s.utilization = (double)s.used / m->total_size;

    /* Hiç boş yer yoksa parçalanma da yoktur (sıfıra bölmeyi önler) */
    if (s.total_free == 0)
        s.ext_frag = 0.0;
    else
        s.ext_frag = 1.0 - (double)s.largest_free / s.total_free;

    return s;
}

void stats_print(const MemStats *s) {
    printf("Kullanılan: %d KB | Boş: %d KB (%d parça) | En büyük boş blok: %d KB\n",
           s->used, s->total_free, s->free_blocks, s->largest_free);
    printf("Bellek kullanımı: %%%.1f | Dış parçalanma (F): %.3f\n",
           s->utilization * 100.0, s->ext_frag);
}