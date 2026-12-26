/**
 * @file deadlock.h
 * @brief Grup 24 - Kilitlenme (Deadlock) Tespit Modülü Arayüzü.
 *
 * ResourceTracker üzerinde Bekleme Grafiği (Wait-For Graph - WFG) döngü
 * analizi yapan izleyici iş parçacığının giriş noktasını tanımlar.
 */

#ifndef DEADLOCK_H
#define DEADLOCK_H

#include "common/utils.h"

/**
 * @brief Kilitlenme izleyici (Deadlock Monitor) iş parçacığı giriş fonksiyonu.
 * @param arg SimContext * türünde paylaşılan simülasyon bağlamı.
 * @return Her zaman NULL.
 */
void *deadlock_monitor_thread(void *arg);

#endif /* DEADLOCK_H */
