#ifndef CYBERT_VIRTIO_OWNERSHIP_H
#define CYBERT_VIRTIO_OWNERSHIP_H
#include <stdint.h>

/* Serialized, QEMU diagnostic transport contract. A quarantined allocation
 * is never reused or freed while this instance is alive. */
enum cybert_virtio_owner { CYBERT_VIRTIO_IDLE, CYBERT_VIRTIO_PENDING, CYBERT_VIRTIO_QUARANTINED };
static inline int cybert_virtio_begin(enum cybert_virtio_owner *owner)
{
    if (*owner != CYBERT_VIRTIO_IDLE) return -1;
    *owner = CYBERT_VIRTIO_PENDING;
    return 0;
}

static inline void cybert_virtio_quarantine(enum cybert_virtio_owner *owner)
{
    *owner = CYBERT_VIRTIO_QUARANTINED;
}

/* A single outstanding chain starts at descriptor 0. On normal completion
 * the device has written len data bytes and one status byte. On any
 * unexpected metadata or failure, conservatively retain the allocation. */
static inline int cybert_virtio_complete(enum cybert_virtio_owner *owner,
    uint16_t previous, uint16_t observed, uint32_t head, uint32_t written,
    uint32_t requested, uint8_t status)
{
    if (*owner != CYBERT_VIRTIO_PENDING || observed != (uint16_t)(previous + 1u) ||
        head != 0 || requested == UINT32_MAX || written != requested + 1u || status != 0) {
        cybert_virtio_quarantine(owner);
        return -1;
    }
    *owner = CYBERT_VIRTIO_IDLE;
    return 0;
}
#endif
