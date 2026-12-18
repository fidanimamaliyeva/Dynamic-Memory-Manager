#include <stdio.h>
#include <assert.h>
#include "memory.h"

/* ---------- Yardımcılar ---------- */

/* Testler için basit First-Fit (gerçeği Kişi 2'de) */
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
        assert(b->size > 0);                       /* 0 KB'lık blok yok */
        assert(b->start == expected_start);        /* adresler boşluksuz art arda */
        assert(b->prev == prev);                   /* geri bağlantılar doğru */
        if (prev != NULL)
            assert(!(prev->is_free && b->is_free)); /* yan yana iki boş blok yok */
        if (b->is_free)
            assert(b->id == -1);
        else
            assert(b->id > 0);
        expected_start += b->size;
        prev = b;
    }
    assert(expected_start == m->total_size);       /* boyutlar toplamı = toplam bellek */
}

/* ---------- Testler ---------- */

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
    assert(count_blocks(&m) == 1);                 /* bölünmedi */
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


int main(void) {
    test_init();
    test_allocate_split();
    test_exact_fit();
    test_too_big_and_invalid();
    test_free_all_cases();
    test_free_errors();
    test_reset();
    test_compact();
    printf("\nTum testler gecti.\n");
    return 0;
}