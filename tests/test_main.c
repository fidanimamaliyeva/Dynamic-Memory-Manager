#include <stdio.h>
#include <assert.h>
#include "memory.h"
#include "algorithms.h"
#include "stats.h"
#include "benchmark.h"

/* ---------- Yardımcılar ---------- */

/* Testler için basit First-Fit (bellek testleri algoritmalardan bağımsız kalsın diye) */
static Block *test_first_fit(Memory *m, int size) {
    for (Block *b = m->head; b != NULL; b = b->next) {
        m->blocks_scanned++;
        if (b->is_free && b->size >= size)
            return b;
    }
    return NULL;
}

static int count_blocks(const Memory *m) {
    int n = 0;
    for (const Block *b = m->head; b != NULL; b = b->next)
        n++;
    return n;
}

/* i. bloğu döndürür (0'dan sayarak) */
static const Block *nth(const Memory *m, int i) {
    const Block *b = m->head;
    while (i-- > 0)
        b = b->next;
    return b;
}

/* Her işlemden sonra belleğin kurallara uyduğunu kontrol eder */
static void check_consistent(const Memory *m) {
    int expected_start = 0;
    const Block *prev = NULL;

    for (const Block *b = m->head; b != NULL; b = b->next) {
        assert(b->size > 0);                        /* 0 KB'lık blok yok */
        assert(b->start == expected_start);         /* adresler boşluksuz art arda */
        assert(b->prev == prev);                    /* geri bağlantılar doğru */
        if (prev != NULL)
            assert(!(prev->is_free && b->is_free)); /* yan yana iki boş blok yok */
        if (b->is_free)
            assert(b->id == -1);
        else
            assert(b->id > 0);
        expected_start += b->size;
        prev = b;
    }
    assert(expected_start == m->total_size);        /* boyutlar toplamı = toplam bellek */
}

/* ---------- Bellek testleri (Kişi 1) ---------- */

static void test_init(void) {
    Memory m;
    assert(mem_init(&m, 1024) == 0);
    assert(count_blocks(&m) == 1);
    assert(m.head->is_free && m.head->size == 1024);
    check_consistent(&m);
    mem_destroy(&m);

    assert(mem_init(&m, 0) == -1);
    assert(mem_init(&m, -5) == -1);
    printf("OK  test_init\n");
}

static void test_allocate_split(void) {
    Memory m;
    mem_init(&m, 1024);
    assert(mem_allocate(&m, 100, test_first_fit) == 1);
    assert(count_blocks(&m) == 2);
    assert(!nth(&m, 0)->is_free && nth(&m, 0)->size == 100);
    assert(nth(&m, 1)->is_free && nth(&m, 1)->size == 924);
    check_consistent(&m);
    mem_destroy(&m);
    printf("OK  test_allocate_split\n");
}

static void test_exact_fit(void) {
    Memory m;
    mem_init(&m, 1024);
    assert(mem_allocate(&m, 1024, test_first_fit) == 1);
    assert(count_blocks(&m) == 1);                  /* bölünmedi */
    assert(!m.head->is_free);
    check_consistent(&m);
    mem_destroy(&m);
    printf("OK  test_exact_fit\n");
}

static void test_too_big_and_invalid(void) {
    Memory m;
    mem_init(&m, 1024);
    assert(mem_allocate(&m, 1200, test_first_fit) == -1);
    assert(mem_allocate(&m, 0, test_first_fit) == -1);
    assert(mem_allocate(&m, -10, test_first_fit) == -1);
    assert(count_blocks(&m) == 1 && m.head->is_free);   /* bellek değişmedi */
    assert(mem_allocate(&m, 50, test_first_fit) == 1);  /* başarısızlar ID harcamadı */
    check_consistent(&m);
    mem_destroy(&m);
    printf("OK  test_too_big_and_invalid\n");
}

static void test_free_all_cases(void) {
    Memory m;
    mem_init(&m, 1024);
    mem_allocate(&m, 100, test_first_fit);   /* #1 */
    mem_allocate(&m, 200, test_first_fit);   /* #2 */
    mem_allocate(&m, 300, test_first_fit);   /* #3 */
    mem_allocate(&m, 150, test_first_fit);   /* #4 */
    mem_allocate(&m, 274, test_first_fit);   /* #5 */
    assert(count_blocks(&m) == 5);

    assert(mem_free(&m, 2) == 0);            /* komşular dolu */
    assert(count_blocks(&m) == 5);
    check_consistent(&m);

    assert(mem_free(&m, 4) == 0);            /* komşular dolu */
    assert(count_blocks(&m) == 5);
    check_consistent(&m);

    assert(mem_free(&m, 3) == 0);            /* iki taraf boş */
    assert(count_blocks(&m) == 3);
    assert(nth(&m, 1)->start == 100 && nth(&m, 1)->size == 650);
    check_consistent(&m);

    assert(mem_free(&m, 1) == 0);            /* sağ boş */
    assert(count_blocks(&m) == 2);
    assert(nth(&m, 0)->size == 750);
    check_consistent(&m);

    assert(mem_free(&m, 5) == 0);            /* sol boş */
    assert(count_blocks(&m) == 1 && m.head->size == 1024);
    check_consistent(&m);

    mem_destroy(&m);
    printf("OK  test_free_all_cases\n");
}

static void test_free_errors(void) {
    Memory m;
    mem_init(&m, 1024);
    int id = mem_allocate(&m, 100, test_first_fit);
    assert(mem_free(&m, id) == 0);
    assert(mem_free(&m, id) == -1);          /* iki kez serbest bırakma */
    assert(mem_free(&m, 99) == -1);          /* olmayan ID */
    assert(mem_free(&m, 0) == -1);
    check_consistent(&m);
    mem_destroy(&m);
    printf("OK  test_free_errors\n");
}

static void test_reset(void) {
    Memory m;
    mem_init(&m, 1024);
    mem_allocate(&m, 100, test_first_fit);
    mem_allocate(&m, 200, test_first_fit);
    mem_reset(&m);
    assert(count_blocks(&m) == 1 && m.head->size == 1024 && m.head->is_free);
    assert(m.next_id == 1 && m.blocks_scanned == 0);
    check_consistent(&m);
    mem_destroy(&m);
    printf("OK  test_reset\n");
}

static void test_compact(void) {
    Memory m;
    mem_init(&m, 1024);
    mem_allocate(&m, 100, test_first_fit);   /* #1 */
    mem_allocate(&m, 200, test_first_fit);   /* #2 */
    mem_allocate(&m, 300, test_first_fit);   /* #3 */
    mem_allocate(&m, 150, test_first_fit);   /* #4, sonda 274 KB boş */
    mem_free(&m, 1);
    mem_free(&m, 3);                         /* boşluklar: 100, 300, 274 */

    assert(mem_allocate(&m, 600, test_first_fit) == -1);  /* dış parçalanma */

    mem_compact(&m);
    assert(count_blocks(&m) == 3);
    assert(nth(&m, 0)->id == 2 && nth(&m, 0)->start == 0);
    assert(nth(&m, 1)->id == 4 && nth(&m, 1)->start == 200);
    assert(nth(&m, 2)->is_free && nth(&m, 2)->size == 674);
    check_consistent(&m);

    assert(mem_allocate(&m, 600, test_first_fit) > 0);    /* artık sığıyor */
    assert(mem_free(&m, 4) == 0);                         /* ID'ler hâlâ geçerli */
    check_consistent(&m);
    mem_destroy(&m);
    printf("OK  test_compact\n");
}

/* ---------- Algoritma testleri (Kişi 2) ---------- */

/* 1000 KB: [200 #1][300 BOS @200][100 #3][400 BOS @600] */
static void make_holes_300_400(Memory *m) {
    mem_init(m, 1000);
    mem_allocate(m, 200, first_fit);   /* #1 */
    mem_allocate(m, 300, first_fit);   /* #2 */
    mem_allocate(m, 100, first_fit);   /* #3 */
    mem_allocate(m, 400, first_fit);   /* #4 */
    mem_free(m, 2);
    mem_free(m, 4);
}

static void test_fit_choices(void) {
    Memory m;
    make_holes_300_400(&m);
    assert(first_fit(&m, 250)->start == 200);   /* ilk yeterli: 300'lük */
    assert(best_fit(&m, 250)->start == 200);    /* en küçük yeterli: 300'lük */
    assert(worst_fit(&m, 250)->start == 600);   /* en büyük: 400'lük */

    assert(first_fit(&m, 500) == NULL);         /* hiçbiri yetmez */
    assert(best_fit(&m, 500) == NULL);
    assert(worst_fit(&m, 500) == NULL);
    assert(next_fit(&m, 500) == NULL);

    m.blocks_scanned = 0;
    first_fit(&m, 250);
    assert(m.blocks_scanned == 2);              /* 2. blokta durdu */
    m.blocks_scanned = 0;
    best_fit(&m, 250);
    assert(m.blocks_scanned == 4);              /* hepsini taradı */

    mem_destroy(&m);
    printf("OK  test_fit_choices\n");
}

static void test_best_differs_from_first(void) {
    Memory m;
    mem_init(&m, 1000);
    mem_allocate(&m, 300, first_fit);   /* #1 @0   */
    mem_allocate(&m, 100, first_fit);   /* #2 @300 */
    mem_allocate(&m, 270, first_fit);   /* #3 @400 */
    mem_allocate(&m, 330, first_fit);   /* #4 @670 */
    mem_free(&m, 1);
    mem_free(&m, 3);                    /* boşluklar: 300 @0, 270 @400 */

    assert(first_fit(&m, 270)->start == 0);
    assert(best_fit(&m, 270)->start == 400);    /* tam oturanı seçer */
    assert(worst_fit(&m, 270)->start == 0);
    mem_destroy(&m);
    printf("OK  test_best_differs_from_first\n");
}

static void test_tie_lowest_address(void) {
    Memory m;
    mem_init(&m, 600);
    for (int i = 0; i < 4; i++)
        mem_allocate(&m, 100, first_fit);   /* #1..#4 */
    mem_allocate(&m, 200, first_fit);       /* #5 */
    mem_free(&m, 1);
    mem_free(&m, 3);                        /* iki eşit boşluk: 100 @0, 100 @200 */

    assert(best_fit(&m, 100)->start == 0);
    assert(worst_fit(&m, 50)->start == 0);
    mem_destroy(&m);
    printf("OK  test_tie_lowest_address\n");
}

static void test_next_fit(void) {
    Memory m;
    mem_init(&m, 1000);
    mem_allocate(&m, 100, first_fit);   /* #1 @0   */
    mem_allocate(&m, 100, first_fit);   /* #2 @100 */
    mem_allocate(&m, 100, first_fit);   /* #3 @200, son tahsis burada */
    mem_free(&m, 1);                    /* boşluklar: 100 @0, 700 @300 */

    assert(first_fit(&m, 50)->start == 0);      /* baştan arar */
    assert(next_fit(&m, 50)->start == 300);     /* son tahsisten devam eder */

    assert(mem_allocate(&m, 700, next_fit) > 0);
    assert(next_fit(&m, 50)->start == 0);       /* sona gelince başa döndü */
    check_consistent(&m);
    mem_destroy(&m);
    printf("OK  test_next_fit\n");
}

/* ---------- Ölçüm ve deney testleri (Kişi 3) ---------- */

static void test_stats_empty(void) {
    Memory m;
    mem_init(&m, 1024);
    MemStats s = stats_compute(&m);
    assert(s.total_free == 1024 && s.largest_free == 1024);
    assert(s.free_blocks == 1 && s.used == 0);
    assert(s.utilization == 0.0 && s.ext_frag == 0.0);   /* tek parça: parçalanma yok */
    mem_destroy(&m);
    printf("OK  test_stats_empty\n");
}

static void test_stats_fragmentation(void) {
    Memory m;
    mem_init(&m, 1000);
    mem_allocate(&m, 200, first_fit);   /* #1 */
    mem_allocate(&m, 300, first_fit);   /* #2 */
    mem_allocate(&m, 100, first_fit);   /* #3 */
    mem_allocate(&m, 400, first_fit);   /* #4 */
    mem_free(&m, 1);
    mem_free(&m, 3);                    /* boşluklar: 200 + 100 = 300 KB */

    MemStats s = stats_compute(&m);
    assert(s.total_free == 300 && s.largest_free == 200);
    assert(s.free_blocks == 2 && s.used == 700);
    assert(s.ext_frag > 0.333 && s.ext_frag < 0.334);       /* 1 - 200/300 */
    assert(s.utilization > 0.699 && s.utilization < 0.701); /* 700/1000 */

    /* Toplam 300 KB boş ama 250 KB'lık istek karşılanamaz: dış parçalanma */
    assert(mem_allocate(&m, 250, first_fit) == -1);
    mem_destroy(&m);
    printf("OK  test_stats_fragmentation\n");
}

static void test_stats_full(void) {
    Memory m;
    mem_init(&m, 1024);
    mem_allocate(&m, 1024, first_fit);
    MemStats s = stats_compute(&m);
    assert(s.total_free == 0 && s.ext_frag == 0.0);   /* sıfıra bölme olmadı */
    assert(s.utilization == 1.0);
    mem_destroy(&m);
    printf("OK  test_stats_full\n");
}

static void test_scenario_best_fit_wins(void) {
    Workload w;
    assert(workload_load(&w, "tests/scenarios/best_fit_wins.txt") == 0);
    assert(w.mem_size == 1000 && w.count == 8);
    assert(run_workload(&w, first_fit, "First-Fit", 1).failed == 1);
    assert(run_workload(&w, best_fit,  "Best-Fit",  1).failed == 0);
    assert(run_workload(&w, worst_fit, "Worst-Fit", 1).failed == 1);
    workload_free(&w);
    printf("OK  test_scenario_best_fit_wins\n");
}

static void test_scenario_worst_fit_wins(void) {
    Workload w;
    assert(workload_load(&w, "tests/scenarios/worst_fit_wins.txt") == 0);
    assert(w.mem_size == 260 && w.count == 9);
    assert(run_workload(&w, first_fit, "First-Fit", 1).failed == 1);
    assert(run_workload(&w, best_fit,  "Best-Fit",  1).failed == 1);
    assert(run_workload(&w, worst_fit, "Worst-Fit", 1).failed == 0);
    workload_free(&w);
    printf("OK  test_scenario_worst_fit_wins\n");
}

static void test_load_missing_file(void) {
    Workload w;
    assert(workload_load(&w, "tests/scenarios/olmayan_dosya.txt") == -1);
    printf("OK  test_load_missing_file\n");
}

static void test_random_workload(void) {
    Workload a, b;
    workload_random(&a, 42u, 500, 1024, 1, 300, 0.4);
    workload_random(&b, 42u, 500, 1024, 1, 300, 0.4);
    assert(a.count == 500 && b.count == 500 && a.mem_size == 1024);

    int frees = 0, allocs = 0;
    for (int i = 0; i < a.count; i++) {
        assert(a.ops[i].type == b.ops[i].type);      /* aynı seed: aynı iş yükü */
        assert(a.ops[i].value == b.ops[i].value);
        if (a.ops[i].type == OP_ALLOC) {
            assert(a.ops[i].value >= 1 && a.ops[i].value <= 300);
            allocs++;
        } else {
            assert(a.ops[i].value < allocs);        /* sadece önceki bir isteği bırakır */
            frees++;
        }
    }
    assert(frees > 100 && allocs > 100);            /* ikisinden de bolca var */

    /* Aynı iş yükünde her algoritma tutarlı bir bellekle bitmeli */
    RunResult r = run_workload(&a, best_fit, "Best-Fit", 1);
    assert(r.success + r.failed == allocs);

    workload_free(&a);
    workload_free(&b);
    printf("OK  test_random_workload\n");
}

int main(void) {
    test_init();
    test_allocate_split();
    test_exact_fit();
    test_too_big_and_invalid();
    test_free_all_cases();
    test_free_errors();
    test_reset();
    test_compact();
    test_fit_choices();
    test_best_differs_from_first();
    test_tie_lowest_address();
    test_next_fit();
    test_stats_empty();
    test_stats_fragmentation();
    test_stats_full();
    test_scenario_best_fit_wins();
    test_scenario_worst_fit_wins();
    test_load_missing_file();
    test_random_workload();
    printf("\nTum testler gecti.\n");
    return 0;
}