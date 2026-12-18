#include <stdio.h>
#include <stdlib.h>
#include "memory.h"

/* ---------- Yardımcı fonksiyonlar (sadece bu dosyada görünür) ---------- */

/* Yeni bir blok düğümü oluşturur ve alanlarını doldurur */
static Block *block_new(int start, int size, int is_free, int id) {
    Block *b = malloc(sizeof(Block));
    if (b == NULL) {
        fprintf(stderr, "Hata: dugum icin yer ayrilamadi\n");
        exit(1);
    }
    b->start   = start;
    b->size    = size;
    b->is_free = is_free;
    b->id      = id;
    b->prev    = NULL;
    b->next    = NULL;
    return b;
}

/* Listedeki tüm düğümleri baştan sona siler */
static void free_list(Block *b) {
    while (b != NULL) {
        Block *next = b->next;   /* silmeden önce sonrakini sakla */
        free(b);
        b = next;
    }
}

/* ---------- memory.h'deki fonksiyonlar ---------- */

int mem_init(Memory *m, int total_kb) {
    if (total_kb <= 0)
        return -1;                                /* geçersiz boyut */

    m->total_size     = total_kb;
    m->head           = block_new(0, total_kb, 1, -1); /* tek büyük boş blok */
    m->next_id        = 1;
    m->last_pos       = m->head;
    m->blocks_scanned = 0;
    return 0;
}

void mem_destroy(Memory *m) {
    free_list(m->head);
    m->head     = NULL;
    m->last_pos = NULL;
}

void mem_reset(Memory *m) {
    int total = m->total_size;   /* boyutu kaybetmemek için önce sakla */
    mem_destroy(m);
    mem_init(m, total);
}

/* Şimdilik basit bir tablo. İleride harita versiyonunu da yazacağız. */
void mem_print_blocks(const Memory *m) {
    printf("%-8s %-8s %-8s %-6s\n", "Adres", "Boyut", "Durum", "ID");
    for (const Block *b = m->head; b != NULL; b = b->next) {
        if (b->is_free)
            printf("%-8d %-8d %-8s %-6s\n", b->start, b->size, "BOS", "-");
        else
            printf("%-8d %-8d %-8s %-6d\n", b->start, b->size, "DOLU", b->id);
    }
}
int mem_allocate(Memory *m, int size, FitFunc fit) {
    if (size <= 0 || fit == NULL)
        return -1;                          /* geçersiz istek */

    Block *b = fit(m, size);                /* algoritma bloğu seçer */
    if (b == NULL || !b->is_free || b->size < size)
        return -1;                          /* uygun yer yok */

    if (b->size > size) {
        /* Bloğu böl: kalan kısım için yeni boş düğüm */
        Block *rest = block_new(b->start + size, b->size - size, 1, -1);

        rest->prev = b;                     /* 1: rest'in solu b */
        rest->next = b->next;               /* 2: rest'in sağı, b'nin eski sağı */
        if (b->next != NULL)
            b->next->prev = rest;           /* 3: eski sağ komşunun solu artık rest */
        b->next = rest;                     /* 4: b'nin sağı artık rest */

        b->size = size;                     /* b küçüldü */
    }
    /* b->size == size ise tam oturuyor, bölmüyoruz */

    b->is_free  = 0;
    b->id       = m->next_id++;             /* ID'yi ver, sonra sayacı artır */
    m->last_pos = b;                        /* Next-Fit için */
    return b->id;
}