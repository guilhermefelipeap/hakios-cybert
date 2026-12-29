/*
 * cybert NFC skeleton. ST21NFC in the exact-build overlays
 * (NXP PN5xx was the other multi-source variant); SAR
 * Semtech SX937x, regulator HL7603. NOT RUN ON A PHONE.
 */
#ifndef CYBERT_NFC_H
#define CYBERT_NFC_H
#include <stdint.h>
int cybert_nfc_probe(void);
int cybert_sar_read(int *proximity);
#endif
