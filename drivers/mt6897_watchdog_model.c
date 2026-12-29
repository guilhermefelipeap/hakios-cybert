#include "mt6897_watchdog_model.h"
int mt6897_watchdog_model_timeout_ok(unsigned s){ return (s>=10 && s<=600)?0:-1; }
