#include <stdio.h>
#include "deadlock.h"

void deadlock_init(void) {
    printf("[deadlock] Modul baslatildi.\n");
}

int deadlock_check(int resource_count, const int *allocated, const int *requested) {
    if (resource_count <= 0 || allocated == NULL || requested == NULL) {
        return 0;
    }

    for (int i = 0; i < resource_count; i++) {
        if (requested[i] > allocated[i]) {
            printf("[deadlock] Kaynak %d icin bekleme durumu tespit edildi.\n", i);
            return 1;
        }
    }

    printf("[deadlock] Kilitlenme tespit edilmedi.\n");
    return 0;
}
