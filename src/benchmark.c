#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "benchmark.h"
#include "algorithms.h"
#include "stats.h"

/* ---------- İş yükü ---------- */

static void workload_init(Workload *w, int mem_size) {
    w->mem_size = mem_size;
    w->count    = 0;
    w->capacity = 0;
    w->ops      = NULL;
}

/* Listeye bir işlem ekler; dizi dolarsa iki katına büyütür */
static void workload_add(Workload *w, OpType type, int value) {
    if (w->count == w->capacity) {
        w->capacity = (w->capacity == 0) ? 64 : w->capacity * 2;
        Op *bigger = realloc(w->ops, w->capacity * sizeof(Op));
        if (bigger == NULL) {
            fprintf(stderr, "Hata: is yuku icin yer ayrilamadi\n");
            exit(1);
        }
        w->ops = bigger;
    }
    w->ops[w->count].type  = type;
    w->ops[w->count].value = value;
    w->count++;
}

void workload_free(Workload *w) {
    free(w->ops);
    w->ops = NULL;
    w->count = w->capacity = 0;
}

/* Dosya formatı (her satırda bir komut, # sonrası yorum):
     MEM 1000    bellek boyutu (KB), ilk komut olmalı
     A 300       300 KB tahsis et
     F 0         0. tahsis isteğini serbest bırak */
int workload_load(Workload *w, const char *path) {
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return -1;

    workload_init(w, 0);
    char line[128];
    int  line_no = 0;

    while (fgets(line, sizeof line, f) != NULL) {
        line_no++;
        char *hash = strchr(line, '#');
        if (hash != NULL)
            *hash = '\0';                       /* yorumu at */

        char cmd[16];
        int  value;
        int  n = sscanf(line, "%15s %d", cmd, &value);
        if (n <= 0)
            continue;                           /* boş satır */
        if (n != 2) {
            fprintf(stderr, "%s:%d: hatali satir\n", path, line_no);
            fclose(f);
            workload_free(w);
            return -1;
        }

        if (strcmp(cmd, "MEM") == 0 && value > 0)
            w->mem_size = value;
        else if (strcmp(cmd, "A") == 0 && value > 0)
            workload_add(w, OP_ALLOC, value);
        else if (strcmp(cmd, "F") == 0 && value >= 0)
            workload_add(w, OP_FREE, value);
        else {
            fprintf(stderr, "%s:%d: bilinmeyen komut '%s'\n", path, line_no, cmd);
            fclose(f);
            workload_free(w);
            return -1;
        }
    }
    fclose(f);

    if (w->mem_size <= 0) {
        fprintf(stderr, "%s: MEM satiri eksik\n", path);
        workload_free(w);
        return -1;
    }
    return 0;
}

/* ---------- Çalıştırma ---------- */

/* İş yükünü bir kez çalıştırır.
   r != NULL ise ölçümleri doldurur; timeline != NULL ise her işlemden sonraki F değerini oraya yazar. */
static void run_once(const Workload *w, FitFunc fit, RunResult *r, double *timeline) {
    Memory m;
    mem_init(&m, w->mem_size);

    /* ids[k] = k. tahsis isteğine verilen ID (başarısızsa -1) */
    int *ids = malloc((w->count + 1) * sizeof(int));
    if (ids == NULL) {
        fprintf(stderr, "Hata: yer ayrilamadi\n");
        exit(1);
    }
    int alloc_count = 0;
    double frag_sum = 0.0, util_sum = 0.0;

    for (int i = 0; i < w->count; i++) {
        const Op *op = &w->ops[i];

        if (op->type == OP_ALLOC) {
            int id = mem_allocate(&m, op->value, fit);
            ids[alloc_count++] = id;
            if (r != NULL) {
                if (id > 0) r->success++;
                else        r->failed++;
            }
        } else {
            /* Var olan ve başarılı olmuş bir isteği serbest bırak; diğerlerini atla */
            if (op->value < alloc_count && ids[op->value] > 0) {
                mem_free(&m, ids[op->value]);
                ids[op->value] = -1;
            }
        }

        if (r != NULL || timeline != NULL) {
            MemStats s = stats_compute(&m);
            frag_sum += s.ext_frag;
            util_sum += s.utilization;
            if (timeline != NULL)
                timeline[i] = s.ext_frag;
        }
    }

    if (r != NULL) {
        MemStats s = stats_compute(&m);
        r->avg_frag       = (w->count > 0) ? frag_sum / w->count : 0.0;
        r->avg_util       = (w->count > 0) ? util_sum / w->count : 0.0;
        r->final_frag     = s.ext_frag;
        r->final_largest  = s.largest_free;
        r->blocks_scanned = m.blocks_scanned;
    }

    free(ids);
    mem_destroy(&m);
}

RunResult run_workload(const Workload *w, FitFunc fit, const char *name, int repeat) {
    RunResult r;
    memset(&r, 0, sizeof r);
    r.name = name;

    /* 1) Ölçüm turu: sonuçlar her seferinde aynı olduğu için bir kez yeterli */
    run_once(w, fit, &r, NULL);

    /* 2) Süre turu: ölçüm hesapları (stats_compute) süreye karışmasın diye ayrı */
    if (repeat < 1)
        repeat = 1;
    clock_t start = clock();
    for (int k = 0; k < repeat; k++)
        run_once(w, fit, NULL, NULL);
    clock_t end = clock();
    r.time_ms = 1000.0 * (double)(end - start) / CLOCKS_PER_SEC / repeat;

    return r;
}

/* ---------- Karşılaştırma ---------- */

void compare_on_workload(const Workload *w, int repeat) {
    const char *names[] = { "First-Fit", "Best-Fit", "Worst-Fit", "Next-Fit" };
    FitFunc     fits[]  = { first_fit,   best_fit,   worst_fit,   next_fit   };

    printf("\nBellek: %d KB, islem sayisi: %d, tekrar: %d\n\n", w->mem_size, w->count, repeat);
    printf("%-10s %8s %9s %8s %8s %9s %9s %9s %10s\n",
           "Algoritma", "Basarili", "Basarisiz", "Ort. F", "Son F",
           "EnBuyuk", "Ort.Kul.", "Taranan", "Sure(ms)");

    for (int i = 0; i < 4; i++) {
        RunResult r = run_workload(w, fits[i], names[i], repeat);
        printf("%-10s %8d %9d %8.3f %8.3f %9d %8.1f%% %9ld %10.4f\n",
               r.name, r.success, r.failed, r.avg_frag, r.final_frag,
               r.final_largest, r.avg_util * 100.0, r.blocks_scanned, r.time_ms);
    }
}

/* ---------- Rastgele iş yükü ---------- */

/* Kendi rastgele sayı üretecimiz (xorshift32).
   C'deki rand() Windows ve Mac'te farklı sayılar ürettiği için,
   aynı seed'in her bilgisayarda aynı iş yükünü vermesi için bunu kullanıyoruz. */
static unsigned rng_state;

static unsigned rng_next(void) {
    unsigned x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

/* [lo, hi] aralığında rastgele tam sayı */
static int rng_range(int lo, int hi) {
    return lo + (int)(rng_next() % (unsigned)(hi - lo + 1));
}

/* İş yükü belleği en fazla bu oranda doldurmaya çalışır.
   Böylece başarısız tahsisler "bellek tamamen dolu" olduğu için değil,
   parçalanma yüzünden olur; algoritmalar arasındaki fark da bunu ölçer. */
#define TARGET_FILL 0.9

void workload_random(Workload *w, unsigned seed, int n_ops, int mem_size,
                     int min_kb, int max_kb, double free_ratio) {
    rng_state = (seed == 0) ? 1u : seed;       /* xorshift 0 ile çalışmaz */
    workload_init(w, mem_size);

    /* Henüz serbest bırakılmamış tahsis istekleri: sıra numarası ve boyutu */
    int *live_idx  = malloc((n_ops + 1) * sizeof(int));
    int *live_size = malloc((n_ops + 1) * sizeof(int));
    if (live_idx == NULL || live_size == NULL) {
        fprintf(stderr, "Hata: yer ayrilamadi\n");
        exit(1);
    }
    int live_count  = 0;
    int live_kb     = 0;                         /* canlı isteklerin toplam boyutu */
    int alloc_count = 0;
    int target_kb   = (int)(mem_size * TARGET_FILL);

    for (int i = 0; i < n_ops; i++) {
        double p    = (double)(rng_next() % 10000) / 10000.0;   /* 0..1 arası */
        int    size = rng_range(min_kb, max_kb);

        /* Serbest bırak: rastgele sırası geldiyse ya da yeni istek hedef doluluğu aşacaksa */
        int do_free = live_count > 0 &&
                      (p < free_ratio || live_kb + size > target_kb);

        if (do_free) {
            int k = rng_range(0, live_count - 1);
            workload_add(w, OP_FREE, live_idx[k]);
            live_kb -= live_size[k];
            live_count--;
            live_idx[k]  = live_idx[live_count];               /* listeden çıkar */
            live_size[k] = live_size[live_count];
        } else {
            workload_add(w, OP_ALLOC, size);
            live_idx[live_count]  = alloc_count++;
            live_size[live_count] = size;
            live_count++;
            live_kb += size;
        }
    }
    free(live_idx);
    free(live_size);
}

/* ---------- Büyük deney ---------- */

#define EXP_MEM_KB   1024
#define EXP_OPS      2000
#define EXP_SEEDS    10
#define EXP_REPEAT   20
#define EXP_FREE     0.4

int run_experiment(void) {
    const char *names[] = { "First-Fit", "Best-Fit", "Worst-Fit", "Next-Fit" };
    FitFunc     fits[]  = { first_fit,   best_fit,   worst_fit,   next_fit   };

    const char *profiles[] = { "kucuk",  "buyuk", "karisik" };
    const int   min_kb[]   = { 1,        50,      1         };
    const int   max_kb[]   = { 50,       300,     300       };

    FILE *csv = fopen("results/summary.csv", "w");
    if (csv == NULL)
        return -1;
    fprintf(csv, "profile,seed,algorithm,success,failed,avg_frag,final_frag,"
                 "final_largest,avg_util,blocks_scanned,time_ms\n");

    printf("\nDeney: %d KB bellek, %d islem, %d seed, %%%.0f serbest birakma\n",
           EXP_MEM_KB, EXP_OPS, EXP_SEEDS, EXP_FREE * 100);

    for (int p = 0; p < 3; p++) {
        /* Seed'ler üzerinden toplamlar (ortalama için) */
        double sum_fail[4] = {0}, sum_frag[4] = {0}, sum_util[4] = {0};
        double sum_scan[4] = {0}, sum_time[4] = {0};

        for (int seed = 1; seed <= EXP_SEEDS; seed++) {
            Workload w;
            workload_random(&w, (unsigned)seed, EXP_OPS, EXP_MEM_KB,
                            min_kb[p], max_kb[p], EXP_FREE);

            for (int a = 0; a < 4; a++) {
                RunResult r = run_workload(&w, fits[a], names[a], EXP_REPEAT);
                fprintf(csv, "%s,%d,%s,%d,%d,%.4f,%.4f,%d,%.4f,%ld,%.4f\n",
                        profiles[p], seed, r.name, r.success, r.failed,
                        r.avg_frag, r.final_frag, r.final_largest,
                        r.avg_util, r.blocks_scanned, r.time_ms);
                sum_fail[a] += r.failed;
                sum_frag[a] += r.avg_frag;
                sum_util[a] += r.avg_util;
                sum_scan[a] += (double)r.blocks_scanned;
                sum_time[a] += r.time_ms;
            }
            workload_free(&w);
        }

        printf("\nProfil: %s (%d-%d KB), %d seed ortalamasi\n",
               profiles[p], min_kb[p], max_kb[p], EXP_SEEDS);
        printf("%-10s %10s %8s %9s %12s %10s\n",
               "Algoritma", "Basarisiz", "Ort. F", "Ort.Kul.", "Taranan", "Sure(ms)");
        for (int a = 0; a < 4; a++)
            printf("%-10s %10.1f %8.3f %8.1f%% %12.0f %10.3f\n",
                   names[a], sum_fail[a] / EXP_SEEDS, sum_frag[a] / EXP_SEEDS,
                   100.0 * sum_util[a] / EXP_SEEDS, sum_scan[a] / EXP_SEEDS,
                   sum_time[a] / EXP_SEEDS);
    }
    fclose(csv);

    /* Zaman içinde parçalanma: karışık profil, seed 1, her işlemden sonraki F */
    FILE *tl = fopen("results/frag_timeline.csv", "w");
    if (tl == NULL)
        return -1;

    Workload w;
    workload_random(&w, 1u, EXP_OPS, EXP_MEM_KB, 1, 300, EXP_FREE);
    double *series[4];
    for (int a = 0; a < 4; a++) {
        series[a] = malloc(w.count * sizeof(double));
        if (series[a] == NULL) {
            fprintf(stderr, "Hata: yer ayrilamadi\n");
            exit(1);
        }
        run_once(&w, fits[a], NULL, series[a]);
    }

    fprintf(tl, "step,First-Fit,Best-Fit,Worst-Fit,Next-Fit\n");
    for (int i = 0; i < w.count; i++)
        fprintf(tl, "%d,%.4f,%.4f,%.4f,%.4f\n",
                i + 1, series[0][i], series[1][i], series[2][i], series[3][i]);

    for (int a = 0; a < 4; a++)
        free(series[a]);
    workload_free(&w);
    fclose(tl);

    printf("\nSonuclar yazildi: results/summary.csv, results/frag_timeline.csv\n");
    return 0;
}