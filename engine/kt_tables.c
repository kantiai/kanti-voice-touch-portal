/* SPDX-License-Identifier: Apache-2.0
 * Writes the unpacked weights as text, for -DKT_TABLES='"kt_tables.h"'. "make tables" runs it. */
#include <stdio.h>
#include "kt.c"

int main(void) {
    kt_init();
    for (int i = 0; i < KT_RAM + 32; i++) printf("%u,%s", (unsigned)kt_ram[i], i % 32 == 31 ? "\n" : "");
    return 0;
}
