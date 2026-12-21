#ifndef BENCHMARK_H
#define BENCHMARK_H
#include "memory.h"

/* İş yükündeki tek bir işlem.
   OP_ALLOC: value = istenen boyut (KB)
   OP_FREE : value = kaçıncı tahsis isteğinin serbest bırakılacağı (0'dan sayarak) */
typedef enum { OP_ALLOC, OP_FREE } OpType;
typedef struct { OpType type; int value; } Op;

/* Bir iş yükü: bellek boyutu + sıralı işlem listesi */
typedef struct {
    int mem_size;
    int count;
    int capacity;
    Op *ops;
} Workload;

/* Bir algoritmanın bir iş yükündeki sonuçları */
typedef struct {
    const char *name;
    int    success;          /* başarılı tahsis sayısı */
    int    failed;           /* başarısız tahsis sayısı */
    double avg_frag;         /* her işlemden sonraki F değerlerinin ortalaması */
    double final_frag;       /* iş yükü sonundaki F */
    int    final_largest;    /* iş yükü sonundaki en büyük boş blok (KB) */
    double avg_util;         /* ortalama bellek kullanımı (0..1) */
    long   blocks_scanned;   /* algoritmanın incelediği toplam blok */
    double time_ms;          /* iş yükünün bir kez çalışma süresi (ms) */
} RunResult;

int  workload_load(Workload *w, const char *path);  /* 0 = başarılı, -1 = dosya/format hatası */
void workload_free(Workload *w);

/* İş yükünü verilen algoritmayla çalıştırır. Süre, repeat kez çalıştırılıp ortalaması alınarak ölçülür. */
RunResult run_workload(const Workload *w, FitFunc fit, const char *name, int repeat);

/* Aynı iş yükünü dört algoritmayla çalıştırıp sonuç tablosunu yazar */
void compare_on_workload(const Workload *w, int repeat);

#endif