#include <stdio.h>
#include "platform.h"
#include "memory.h"

int main(void) {
    platform_init();

    Memory m;
    if (mem_init(&m, 1024) != 0) {
        printf("Bellek oluşturulamadı\n");
        return 1;
    }

    mem_print_blocks(&m);
    mem_destroy(&m);
    return 0;
}