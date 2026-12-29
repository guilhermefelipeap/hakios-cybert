/*
 * MT6897 storage/USB skeleton for cybert.
 * ufshci 0x112b0000 (ufscfg_ao 0x112b8000, ufscfg_pdn
 * 0x112bb000), ssusb usb0 0x11201000 (matches cybert
 * cmdline androidboot.usbcontroller). UFS proven HS-G4 on
 * the TB375FC precedent, same SoC. Read-only first; writes
 * only inside a GPT-bounded darwin partition, per plan.
 * NOT RUN ON A PHONE.
 */
#ifndef MT6897_STORAGE_H
#define MT6897_STORAGE_H
#include <stdint.h>
#define MT6897_UFSHCI_BASE 0x112b0000u
#define MT6897_SSUSB_BASE  0x11201000u
int mt6897_ufs_read(uint64_t lba, void *buf, unsigned blocks);
int mt6897_usb_gadget_log(const char *line);
#endif
