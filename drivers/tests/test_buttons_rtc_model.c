#include "../cybert_buttons_rtc_model.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    assert(cybert_button_model_ok(CYBERT_BTN_POWER)==0);
    assert(cybert_button_model_ok(9)==-1);
    assert(cybert_rtc_model_time_ok(23,59,59)==0);
    assert(cybert_rtc_model_time_ok(24,0,0)==-1);
    printf("buttons/rtc model: all tests passed\n");
    return 0;
}
