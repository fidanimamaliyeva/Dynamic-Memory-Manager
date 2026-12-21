#ifndef STATS_H
#define STATS_H
#include "memory.h"

/* Belleğin o anki durumuna ait ölçümler */
typedef struct {
    int    total_free;      /* toplam boş bellek (KB) */
    int    largest_free;    /* en büyük boş blok (KB) */
    int    free_blocks;     /* boş blok (parça) sayısı */
    int    used;            /* dolu bellek (KB) */
    double utilization;     /* used / total_size  (0..1) */
    double ext_frag;        /* 1 - largest_free / total_free; total_free == 0 ise 0 */
} MemStats;

MemStats stats_compute(const Memory *m);
void     stats_print(const MemStats *s);

#endif