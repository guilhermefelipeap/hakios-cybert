#include "cybert_buttons_rtc_model.h"
int cybert_button_model_ok(int b){ return (b>=0 && b<=2)?0:-1; }
int cybert_rtc_model_time_ok(unsigned h, unsigned m, unsigned s){
    return (h<24 && m<60 && s<60)?0:-1;
}
