#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "memory.h"
#include "algorithms.h"
#include "stats.h"
#include "benchmark.h"

#define MAP_WIDTH 64

/* Menüde seçilebilen algoritmalar: adı ve fonksiyonu */
typedef struct {
    const char *name;
    FitFunc     fit;
} Algorithm;

static const Algorithm ALGORITHMS[] = {
    { "First-Fit", first_fit },
    { "Best-Fit",  best_fit  },
    { "Worst-Fit", worst_fit },
    { "Next-Fit",  next_fit  },
};
#define ALGORITHM_COUNT 4

/* Kullanıcıdan [min, max] aralığında bir tam sayı okur.
   Harf, boş satır ya da aralık dışı değerde tekrar sorar.
   Giriş kapanırsa (EOF) -1 döner. */
static int read_int(const char *prompt, int min, int max) {
    char line[64];
    for (;;) {
        printf("%s", prompt);
        fflush(stdout);
        if (fgets(line, sizeof line, stdin) == NULL)
            return -1;

        char *end;
        long value = strtol(line, &end, 10);
        if (end == line) {                      /* hiç rakam yok: harf ya da boş satır */
            printf("  Lütfen bir sayı girin.\n");
            continue;
        }
        while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')
            end++;                              /* sondaki boşlukları atla */

        if (*end != '\0') {                     /* sayıdan sonra başka şey var: 12abc */
            printf("  Lütfen bir sayı girin.\n");
            continue;
        }
        if (value < min || value > max) {
            printf("  Değer %d ile %d arasında olmalı.\n", min, max);
            continue;
        }
        return (int)value;
    }
}

/* Kullanıcıdan bir satır metin okur (sondaki Enter silinir). EOF'ta -1 döner. */
static int read_line(const char *prompt, char *buf, int size) {
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buf, size, stdin) == NULL)
        return -1;
    buf[strcspn(buf, "\r\n")] = '\0';
    return 0;
}

static void print_menu(const Memory *m, int alg) {
    printf("\n===== Dinamik Bellek Yöneticisi =====\n");
    printf("Bellek: %d KB   Algoritma: %s\n\n", m->total_size, ALGORITHMS[alg].name);
    printf("1) Belleği yeniden oluştur (boyut seç)\n");
    printf("2) Algoritma seç\n");
    printf("3) Bellek tahsis et\n");
    printf("4) Belleği serbest bırak\n");
    printf("5) Bellek durumunu göster\n");
    printf("6) Sıkıştır (compaction)\n");
    printf("7) Senaryo dosyasıyla algoritmaları karşılaştır\n");
    printf("8) Büyük deney: rastgele iş yükleri (CSV'ye yazar)\n");
    printf("0) Çıkış\n");
}

int main(void) {
    platform_init();

    Memory m;
    mem_init(&m, 1024);       /* varsayılan bellek */
    int alg = 0;              /* varsayılan: First-Fit */

    for (;;) {
        print_menu(&m, alg);
        int choice = read_int("Seçiminiz: ", 0, 8);
        if (choice == -1 || choice == 0)
            break;

        switch (choice) {
        case 1: {
            int size = read_int("Yeni bellek boyutu (KB): ", 1, 1048576);
            if (size == -1) break;
            mem_destroy(&m);
            mem_init(&m, size);
            printf("  %d KB bellek oluşturuldu.\n", size);
            break;
        }
        case 2: {
            for (int i = 0; i < ALGORITHM_COUNT; i++)
                printf("  %d) %s\n", i + 1, ALGORITHMS[i].name);
            int a = read_int("Algoritma: ", 1, ALGORITHM_COUNT);
            if (a == -1) break;
            alg = a - 1;
            printf("  %s seçildi.\n", ALGORITHMS[alg].name);
            break;
        }
        case 3: {
            int size = read_int("İstenen boyut (KB): ", 1, 1048576);
            if (size == -1) break;
            int id = mem_allocate(&m, size, ALGORITHMS[alg].fit);
            if (id > 0) {
                printf("  %d KB tahsis edildi. ID: %d\n\n", size, id);
                mem_print_map(&m, MAP_WIDTH);
            } else {
                printf("  Tahsis başarısız: %d KB'lık bitişik boş alan yok.\n", size);
            }
            break;
        }
        case 4: {
            int id = read_int("Serbest bırakılacak ID: ", 1, 1000000);
            if (id == -1) break;
            if (mem_free(&m, id) == 0) {
                printf("  #%d serbest bırakıldı.\n\n", id);
                mem_print_map(&m, MAP_WIDTH);
            } else {
                printf("  Hata: #%d ID'li dolu bir blok yok.\n", id);
            }
            break;
        }
        case 5: {
            mem_print_map(&m, MAP_WIDTH);
            printf("\n");
            mem_print_blocks(&m);
            printf("\n");
            MemStats s = stats_compute(&m);
            stats_print(&s);
            break;
        }
        case 6:
            mem_compact(&m);
            printf("  Bellek sıkıştırıldı.\n\n");
            mem_print_map(&m, MAP_WIDTH);
            break;
        case 7: {
            printf("  1) tests/scenarios/best_fit_wins.txt\n");
            printf("  2) tests/scenarios/worst_fit_wins.txt\n");
            printf("  3) Başka bir dosya\n");
            int c = read_int("Senaryo: ", 1, 3);
            if (c == -1) break;

            char path[256];
            if (c == 1)
                strcpy(path, "tests/scenarios/best_fit_wins.txt");
            else if (c == 2)
                strcpy(path, "tests/scenarios/worst_fit_wins.txt");
            else if (read_line("Dosya yolu: ", path, sizeof path) == -1)
                break;

            Workload w;
            if (workload_load(&w, path) != 0) {
                printf("  Dosya açılamadı ya da hatalı: %s\n", path);
                break;
            }
            compare_on_workload(&w, 1000);
            workload_free(&w);
            break;
        }
        case 8:
            printf("  Deney çalışıyor, birkaç saniye sürebilir...\n");
            if (run_experiment() != 0)
                printf("  Hata: results klasörüne yazılamadı. Programı proje klasöründen çalıştırın.\n");
            break;
        }
    }

    mem_destroy(&m);
    printf("Çıkılıyor.\n");
    return 0;
}