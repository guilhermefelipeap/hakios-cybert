#include "../cybert_models.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    uint64_t gib=1024ull*1024*1024;
    assert(cybert_storage_model_write_ok(0,48*gib,0,4096)==0);
    assert(cybert_storage_model_write_ok(0,48*gib,48*gib-100,200)==-1);
    assert(cybert_storage_model_write_ok(0,48*gib,48*gib,1)==-1);
    assert(cybert_wifi_model_rssi_ok(-55)==0);
    assert(cybert_wifi_model_rssi_ok(0)==-1);
    assert(cybert_volume_model_ok(50)==0 && cybert_volume_model_ok(101)==-1);
    assert(cybert_flash_model_ok(0)==0 && cybert_flash_model_ok(200)==-1);
    assert(mt6897_gpu_clock_model_ok(820)==0);
    assert(mt6897_gpu_clock_model_ok(2000)==-1);
    printf("remaining models: all tests passed\n");
    return 0;
}
