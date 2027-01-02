# Cybert: original OS image inventory (2027-01-01)

This is a read-only research checkpoint for iOS 27.2 build 24B119 on Cybert.
It is not an installation image, a complete iOS boot, or device flash approval.

## Observations

- The locally supplied restore archive's OS image was identified as a raw APFS
  container despite its `.dmg` extension. A separate raw copy matched the source
  SHA-256 exactly; neither original image nor copy is distributed here.
- The original container has 2,397,696 blocks of 4,096 bytes (9,820,962,816 bytes)
  and one volume with System role `0x0001`. The minimal experiment has one
  generic role `0x0000`. The restore OS image alone does not provide evidence
  of the final installed Preboot/Data topology.
- Metadata reads in the audit succeeded without observed checksum errors.
  Neither complete filesystem integrity, a valid system seal, nor the Apple
  boot trust chain was established.
- An adapted ARM64e kernel previously reached diagnostic userspace on eight QEMU
  CPUs; original early userspace remained blocked at AMFI. This checkpoint
  does not claim that a security service or iOS boot has been implemented.

## Local use

Run with Python 3 and a trusted local copy of the upstream project's read-only
`tools/apfs/apfs.py` module:

```bash
python3 -B tools/audit_ios27_apfs_layout.py local-system.apfs \
  --reader /path/to/upstream/tools/apfs/apfs.py
python3 -B tools/test_audit_ios27_apfs_layout.py
```

An optional second positional argument inventories a separate bootstrap APFS
container. Its roles are not counted as System-container roles.

Six unit tests passed, covering raw-versus-UDIF format identification, malformed
geometry, misleading names, missing/bad metadata, and the distinction between
role/seal flags and verified trust. The auditor also ran successfully on local
diagnostic and original APFS images. Nothing in this checkpoint writes a physical device.

## Validated QEMU storage discovery

A subsequent local QEMU test with the adapted ARM64e kernel and eight virtual
CPUs reached `CYBERT SMP READY: 8/8 (RRRRRRRR)` and diagnostic PID 1, without
an observed panic. A single raw image was attached read-only through VirtIO;
the guest reported `/dev/rvblk0`, 19,181,568 sectors of 512 bytes, exactly
9,820,962,816 bytes. The input SHA-256 checks passed after QEMU stopped.
The diagnostic session ended at the configured timeout (124).

This verifies transport discovery and capacity, not a successful filesystem
mount or file read. The next checkpoint is a read-only mount and comparison
of a known file against the local source. No original userland was executed
in this storage test; runtime PAC, Apple trust and device installation remain
unverified.
