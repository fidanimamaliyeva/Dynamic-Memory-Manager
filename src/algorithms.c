#include <stddef.h>
#include "algorithms.h"

/* İlk yeterli boş blokta durur */
Block *first_fit(Memory *m, int size) {
    for (Block *b = m->head; b != NULL; b = b->next) {
        m->blocks_scanned++;
        if (b->is_free && b->size >= size)
            return b;
    }
    return NULL;
}

/* Yeterli olanların EN KÜÇÜĞÜNÜ seçer */
Block *best_fit(Memory *m, int size) {
    Block *best = NULL;
    for (Block *b = m->head; b != NULL; b = b->next) {
        m->blocks_scanned++;
        if (b->is_free && b->size >= size) {
            if (best == NULL || b->size < best->size)
                best = b;
            if (b->size == size)
                break;              /* tam oturan bulundu, daha iyisi olamaz */
        }
    }
    return best;
}

/* Yeterli olanların EN BÜYÜĞÜNÜ seçer */
Block *worst_fit(Memory *m, int size) {
    Block *worst = NULL;
    for (Block *b = m->head; b != NULL; b = b->next) {
        m->blocks_scanned++;
        if (b->is_free && b->size >= size)
            if (worst == NULL || b->size > worst->size)
                worst = b;
    }
    return worst;
}

/* Bonus: aramaya son tahsisin yapıldığı yerden başlar,
   listenin sonuna gelince başa döner */
Block *next_fit(Memory *m, int size) {
    Block *start = (m->last_pos != NULL) ? m->last_pos : m->head;
    Block *b = start;
    do {
        m->blocks_scanned++;
        if (b->is_free && b->size >= size)
            return b;
        b = (b->next != NULL) ? b->next : m->head;   /* sondaysak başa dön */
    } while (b != start);                            /* tam tur attıysak dur */
    return NULL;
}