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

/* Bir ID'yi serbest bırakır ve belleğin son halini yazdırır */
static void free_and_show(Memory *m, int id) {
    int r = mem_free(m, id);
    printf("\n--- #%d serbest birakildi (sonuc: %d) ---\n", id, r);
    mem_print_blocks(m);
}

int main(void) {
    platform_init();

    Memory m;
    if (mem_init(&m, 1024) != 0) {
        printf("Bellek oluşturulamadı\n");
        return 1;
    }

         /* 100 + 200 + 300 + 150 + 274 = 1024: bellek tamamen dolar */
    mem_allocate(&m, 100, test_first_fit);   /* #1 adres 0   */
    mem_allocate(&m, 200, test_first_fit);   /* #2 adres 100 */
    mem_allocate(&m, 300, test_first_fit);   /* #3 adres 300 */
    mem_allocate(&m, 150, test_first_fit);   /* #4 adres 600 */
    mem_allocate(&m, 274, test_first_fit);   /* #5 adres 750 */

    printf("Baslangic:\n");
    mem_print_blocks(&m);

    free_and_show(&m, 2);   /* komşular dolu: birleşme yok */
    free_and_show(&m, 4);   /* komşular dolu: birleşme yok */
    free_and_show(&m, 3);   /* iki taraf boş: #2 + #3 + #4 birleşir */
    free_and_show(&m, 1);   /* sağ boş: sağıyla birleşir */
    free_and_show(&m, 5);   /* sol boş: soluyla birleşir */

    printf("\nAyni ID'yi tekrar birakma: %d\n", mem_free(&m, 5));
    printf("Olmayan ID: %d\n", mem_free(&m, 99));
    mem_print_blocks(&m);
    mem_destroy(&m);
    return 0;
}