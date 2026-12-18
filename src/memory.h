#ifndef MEMORY_H
#define MEMORY_H

/* Bellekteki tek bir blok (boş ya da dolu).
   Bloklar adrese göre sıralı, çift yönlü bağlı listede tutulur. */
typedef struct Block {
    int start;              /* başlangıç adresi (KB) */
    int size;               /* boyut (KB) */
    int is_free;            /* 1 = boş, 0 = dolu */
    int id;                 /* dolu blokta tahsis ID'si, boşta -1 */
    struct Block *prev;     /* soldaki (önceki) blok */
    struct Block *next;     /* sağdaki (sonraki) blok */
} Block;

/* Bellek yöneticisinin tamamı */
typedef struct Memory {
    int    total_size;      /* toplam bellek (KB) */
    Block *head;            /* listenin ilk bloğu (adres 0) */
    int    next_id;         /* sıradaki tahsise verilecek ID (1'den başlar) */
    Block *last_pos;        /* Next-Fit için son tahsis konumu (bonus) */
    long   blocks_scanned;  /* algoritmaların incelediği blok sayısı */
} Memory;

/* Uygun boş bloğu bulan algoritma fonksiyonlarının ortak imzası.
   first_fit, best_fit, worst_fit bu tipe uyar (Kişi 2 yazar). */
typedef Block *(*FitFunc)(Memory *m, int size);

int  mem_init(Memory *m, int total_kb);              /* 0 = başarılı, -1 = hata */
void mem_reset(Memory *m);                           /* başlangıç haline döndürür */
void mem_destroy(Memory *m);                         /* tüm düğümleri free eder */
int  mem_allocate(Memory *m, int size, FitFunc fit); /* ID ya da -1 */
int  mem_free(Memory *m, int id);                    /* 0 ya da -1 (ID yok) */
void mem_print_blocks(const Memory *m);              /* blokları tablo halinde yazar */
void mem_print_map(const Memory *m, int width);  /* bellek haritası */

void mem_compact(Memory *m);                         /* bonus: sıkıştırma */

#endif