#include <assert.h>
#include <stdio.h>
#include "../cybert_virtio_ownership.h"

int main(void)
{
    enum cybert_virtio_owner owner = CYBERT_VIRTIO_IDLE;
    assert(cybert_virtio_begin(&owner) == 0);
    assert(cybert_virtio_begin(&owner) == -1);
    assert(cybert_virtio_complete(&owner, 65535, 0, 0, 65537, 65536, 0) == 0);
    assert(owner == CYBERT_VIRTIO_IDLE);
    assert(cybert_virtio_begin(&owner) == 0);
    cybert_virtio_quarantine(&owner);
    assert(cybert_virtio_begin(&owner) == -1);
    assert(cybert_virtio_complete(&owner, 0, 1, 0, 65537, 65536, 0) == -1);
    assert(owner == CYBERT_VIRTIO_QUARANTINED);
    for (unsigned i = 0; i < 4; ++i) {
        owner = CYBERT_VIRTIO_IDLE; /* new disposable instance */
        assert(cybert_virtio_begin(&owner) == 0);
        assert(cybert_virtio_complete(&owner, 0, i == 0 ? 2 : 1, i == 1 ? 1 : 0,
                                      i == 2 ? 65536 : 65537, 65536, i == 3 ? 1 : 0) == -1);
        assert(owner == CYBERT_VIRTIO_QUARANTINED);
    }
    puts("Cybert VirtIO ownership model: exact completion + timeout quarantine OK");
    return 0;
}
