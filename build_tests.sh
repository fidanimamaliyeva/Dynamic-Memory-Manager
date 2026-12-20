#!/bin/sh
# src içindeki main.c dışındaki tüm .c dosyalarını testlerle birlikte derler ve çalıştırır
FILES=$(ls src/*.c | grep -v 'src/main.c')
gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_main.c $FILES -o run_tests && ./run_tests