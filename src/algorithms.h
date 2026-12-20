#ifndef ALGORITHMS_H
#define ALGORITHMS_H
#include "memory.h"

/* Hepsi FitFunc imzasına uyar.
   Uygun blok yoksa NULL döner, belleği değiştirmez,
   incelediği her blok için m->blocks_scanned++ yapar. */
Block *first_fit(Memory *m, int size);
Block *best_fit(Memory *m, int size);
Block *worst_fit(Memory *m, int size);
Block *next_fit(Memory *m, int size);   /* bonus */

#endif
