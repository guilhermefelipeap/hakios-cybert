/* Host-side models for the remaining driver families.
 * NOT RUN ON A PHONE. */
#ifndef CYBERT_MODELS_H
#define CYBERT_MODELS_H
#include <stdint.h>
/* storage: writes only inside the darwin partition bounds */
int cybert_storage_model_write_ok(uint64_t part_start, uint64_t part_size, uint64_t off, uint64_t len);
/* connsys: scan result validation */
int cybert_wifi_model_rssi_ok(int rssi_dbm);
/* audio/nfc/camera/fingerprint/gpu/modem state checks */
int cybert_volume_model_ok(unsigned percent);
int cybert_flash_model_ok(unsigned percent);
int mt6897_gpu_clock_model_ok(unsigned mhz);
#endif
