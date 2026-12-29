#include "../mt6897_watchdog_model.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    assert(mt6897_watchdog_model_timeout_ok(300)==0);
    assert(mt6897_watchdog_model_timeout_ok(5)==-1);
    assert(mt6897_watchdog_model_timeout_ok(3600)==-1);
    printf("watchdog model: all tests passed\n");
    return 0;
}
