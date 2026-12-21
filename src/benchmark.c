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

/* İş yükünü bir kez çalıştırır. r != NULL ise ölçümleri doldurur. */
static void run_once(const Workload *w, FitFunc fit, RunResult *r) {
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

        if (r != NULL) {
            MemStats s = stats_compute(&m);
            frag_sum += s.ext_frag;
            util_sum += s.utilization;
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
    run_once(w, fit, &r);

    /* 2) Süre turu: ölçüm hesapları (stats_compute) süreye karışmasın diye ayrı */
    if (repeat < 1)
        repeat = 1;
    clock_t start = clock();
    for (int k = 0; k < repeat; k++)
        run_once(w, fit, NULL);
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