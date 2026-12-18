#include <stdio.h>
#include <stdlib.h>
#include "memory.h"

/* ANSI renk kodları (platform_init Windows'ta bunları açıyor) */
#define COLOR_RESET "\x1b[0m"
#define COLOR_FREE  "\x1b[90m"                /* gri yazı */

static const char *used_colors[] = {          /* dolu bloklar için arka plan renkleri */
    "\x1b[41m", "\x1b[42m", "\x1b[43m",       /* kırmızı, yeşil, sarı */
    "\x1b[44m", "\x1b[45m", "\x1b[46m"        /* mavi, mor, camgöbeği */
};
#define USED_COLOR_COUNT 6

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

/* b ile sağındaki bloğu birleştirir; sağdaki düğüm silinir */
static void merge_with_next(Memory *m, Block *b) {
    Block *n = b->next;          /* silinecek sağ komşu */

    b->size += n->size;          /* b büyür, sağdakini yutar */
    b->next  = n->next;          /* b artık n'nin sağını gösterir */
    if (n->next != NULL)
        n->next->prev = b;       /* n'nin sağındaki de b'yi göstersin */

    if (m->last_pos == n)        /* Next-Fit silinen düğümü göstermesin */
        m->last_pos = b;

    free(n);
}

/* ---------- Oluşturma / silme / sıfırlama ---------- */

int mem_init(Memory *m, int total_kb) {
    if (total_kb <= 0)
        return -1;                                     /* geçersiz boyut */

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

/* ---------- Tahsis ve serbest bırakma ---------- */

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

int mem_free(Memory *m, int id) {
    if (id <= 0)
        return -1;

    /* ID'si eşleşen DOLU bloğu bul */
    Block *b = m->head;
    while (b != NULL && (b->is_free || b->id != id))
        b = b->next;

    if (b == NULL)
        return -1;               /* böyle bir ID yok ya da zaten serbest */

    b->is_free = 1;
    b->id      = -1;

    /* Sağ komşu boşsa birleş */
    if (b->next != NULL && b->next->is_free)
        merge_with_next(m, b);

    /* Sol komşu boşsa: sol komşu b'yi yutar */
    if (b->prev != NULL && b->prev->is_free)
        merge_with_next(m, b->prev);

    return 0;
}

/* ---------- Görüntüleme ---------- */

/* Blokları tablo halinde yazar */
void mem_print_blocks(const Memory *m) {
    printf("%-8s %-8s %-8s %-6s\n", "Adres", "Boyut", "Durum", "ID");
    for (const Block *b = m->head; b != NULL; b = b->next) {
        if (b->is_free)
            printf("%-8d %-8d %-8s %-6s\n", b->start, b->size, "BOS", "-");
        else
            printf("%-8d %-8d %-8s %-6d\n", b->start, b->size, "DOLU", b->id);
    }
}

/* Belleği renkli bir şerit olarak çizer, altına açıklama yazar */
void mem_print_map(const Memory *m, int width) {
    if (width <= 0)
        width = 64;

    /* Şerit */
    printf("[");
    for (const Block *b = m->head; b != NULL; b = b->next) {
        int from = (int)((long)b->start * width / m->total_size);
        int to   = (int)((long)(b->start + b->size) * width / m->total_size);
        int n    = to - from;
        if (n < 1)
            n = 1;                                /* küçük blok da görünsün */

        if (b->is_free) {
            fputs(COLOR_FREE, stdout);
            for (int i = 0; i < n; i++) putchar('.');
        } else {
            fputs(used_colors[(b->id - 1) % USED_COLOR_COUNT], stdout);
            for (int i = 0; i < n; i++) putchar(' ');
        }
        fputs(COLOR_RESET, stdout);
    }
    printf("]  0 - %d KB\n", m->total_size);

    /* Açıklama */
    for (const Block *b = m->head; b != NULL; b = b->next) {
        if (b->is_free)
            printf("  " COLOR_FREE "...." COLOR_RESET "  bos    adres %5d   boyut %5d KB\n",
                   b->start, b->size);
        else
            printf("  %s    " COLOR_RESET "  #%-5d adres %5d   boyut %5d KB\n",
                   used_colors[(b->id - 1) % USED_COLOR_COUNT], b->id, b->start, b->size);
    }
}

/* ---------- Sıkıştırma (bonus) ---------- */

void mem_compact(Memory *m) {
    int    addr       = 0;       /* sıradaki dolu bloğun yeni adresi */
    int    free_total = 0;       /* toplanan boş alan */
    Block *new_head   = NULL;    /* yeni zincirin başı */
    Block *last       = NULL;    /* yeni zincirin son elemanı */
    Block *b          = m->head;

    while (b != NULL) {
        Block *next = b->next;   /* b'yi silebileceğimiz için önce sakla */

        if (b->is_free) {
            free_total += b->size;
            free(b);                         /* boş düğümü sil */
        } else {
            b->start = addr;                 /* yeni adres */
            addr    += b->size;
            b->prev  = last;                 /* yeni zincire bağla */
            if (last != NULL)
                last->next = b;
            else
                new_head = b;
            last = b;
        }
        b = next;
    }

    /* Toplanan boş alanı sona tek blok olarak ekle */
    if (free_total > 0) {
        Block *f = block_new(addr, free_total, 1, -1);
        f->prev = last;
        if (last != NULL)
            last->next = f;
        else
            new_head = f;                    /* bellek tamamen boştu */
        last = f;
    }

    last->next  = NULL;                      /* zincirin sonu */
    m->head     = new_head;
    m->last_pos = m->head;
}