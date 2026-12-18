#include <stdio.h>
#include "platform.h"
#include "memory.h"

int main(void) {
    platform_init();
    printf("Dinamik Bellek Yöneticisi çalışıyor\n");
    return 0;
}