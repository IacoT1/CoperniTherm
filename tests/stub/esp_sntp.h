#pragma once
// Minimal host stub of ESP-IDF esp_sntp.h (only what tstat_clock.h uses)
#include <cstdint>
#include <sys/time.h>
typedef enum { ESP_SNTP_OPMODE_POLL = 0, ESP_SNTP_OPMODE_LISTENONLY } esp_sntp_operatingmode_t;
typedef void (*sntp_sync_time_cb_t)(struct timeval *tv);
void esp_sntp_setoperatingmode(esp_sntp_operatingmode_t mode);
void esp_sntp_setservername(uint8_t idx, const char *server);
void esp_sntp_init(void);
void esp_sntp_stop(void);
bool esp_sntp_enabled(void);
void sntp_set_time_sync_notification_cb(sntp_sync_time_cb_t callback);
