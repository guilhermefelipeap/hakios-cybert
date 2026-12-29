/*
 * cybert connsys skeleton. MT6685 (mediatek,mt6685-consys),
 * wifi/consys at 0x18000000; same family as the TB375FC
 * precedent, which reached scan/WPA2/DHCP in-kernel with
 * Apple80211 unfinished and Bluetooth to HCI_Reset.
 * NOT RUN ON A PHONE.
 */
#ifndef CYBERT_CONNSYS_H
#define CYBERT_CONNSYS_H
#include <stdint.h>
#define CYBERT_CONNSYS_BASE 0x18000000u
int cybert_wifi_scan(void);
int cybert_bt_hci_reset(void);
#endif
