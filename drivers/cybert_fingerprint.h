/*
 * cybert fingerprint skeleton. Goodix in the exact-build
 * overlays (Egis was the other multi-source variant).
 * No Secure Enclave: biometrics stay local-only.
 * NOT RUN ON A PHONE.
 */
#ifndef CYBERT_FINGERPRINT_H
#define CYBERT_FINGERPRINT_H
#include <stdint.h>
int cybert_fingerprint_probe(void);
int cybert_fingerprint_enroll(void);
#endif
