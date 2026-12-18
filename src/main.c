#include <stdio.h>
#include "platform.h"
#include "memory.h"

/* GEÇİCİ: Kişi 2'nin first_fit'i gelene kadar test için */
static Block *test_first_fit(Memory *m, int size) {
    for (Block *b = m->head; b != NULL; b = b->next) {
        m->blocks_scanned++;
        if (b->is_free && b->size >= size)
            return b;
    }
    return NULL;
}

int main(void) {
    platform_init();

    Memory m;
    if (mem_init(&m, 1024) != 0) {
        printf("Bellek oluşturulamadı\n");
        return 1;
    }

        int a = mem_allocate(&m, 200, test_first_fit);
    int b = mem_allocate(&m, 300, test_first_fit);
    int c = mem_allocate(&m, 600, test_first_fit);   /* sadece 524 KB kaldı: -1 beklenir */
    int d = mem_allocate(&m, 524, test_first_fit);   /* tam oturur: bölünmemeli */

    printf("ID'ler: a=%d b=%d c=%d d=%d\n\n", a, b, c, d);
    mem_print_blocks(&m);
    mem_destroy(&m);
    return 0;
}