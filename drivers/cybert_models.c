#include "cybert_models.h"
int cybert_storage_model_write_ok(uint64_t s, uint64_t z, uint64_t off, uint64_t len){
    (void)s;
    if(len==0 || off>=z || len>z-off) return -1;
    return 0;
}
int cybert_wifi_model_rssi_ok(int r){ return (r>=-100 && r<=-20)?0:-1; }
int cybert_volume_model_ok(unsigned p){ return p<=100?0:-1; }
int cybert_flash_model_ok(unsigned p){ return p<=100?0:-1; }
int mt6897_gpu_clock_model_ok(unsigned m){ return (m>=200 && m<=1200)?0:-1; }
