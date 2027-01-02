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

## Validated original APFS mount and file read (2027-01-02)

The subsequent isolated socket-console test mounted the original System-role
volume on `/mnt` through `/dev/rvblk0` with the backing image attached read-only.
All eight virtual CPUs were ready; the diagnostic shell ran without an observed
panic. The guest reported 228,988 files, 258,559 directories, and 2,259,107 used
4 KiB blocks. A guest read of `System/Library/CoreServices/SystemVersion.plist`
returned 571 bytes and FNV-1a `aca36b16d6034fbd`, matching the independently
extracted local reference (iOS 27.2, build 24B119). QEMU and the socket probe
both exited with status 0. All input SHA-256 checks passed after the test.

This demonstrates a read-only mount and sampled file read from the original
restore volume, not full filesystem integrity or cryptographic authentication.
FNV-1a is a noncryptographic comparison, and the running PID 1 remained the
project's diagnostic program on `md0`. No original program was executed from
the mounted volume. Runtime PAC, Apple trust, full installed volume topology,
and physical-device installation are not verified.

## Validated multi-file read (2027-01-02)

The same eight-CPU diagnostic boot and read-only mount were repeated successfully.
The fixed-command console probe compared three files with the local extracted
reference. All byte counts and noncryptographic FNV-1a values matched:

| Sample | Bytes | FNV-1a |
| --- | ---: | --- |
| `SystemVersion.plist` | 571 | `aca36b16d6034fbd` |
| `/sbin/launchd` | 639568 | `508f70305de35d84` |
| `/usr/lib/dyld` | 1446480 | `1d0a68acdab147ae` |

The probe reported `all_file_samples_match: true`, `panic: false`, and exit 0;
all source input SHA-256 checks passed afterward. This repeatable result confirms
sampled reads of original executable files **as data only**, not execution,
cryptographic identity proof, ABI compatibility, or installation readiness.

## Consolidated storage and diagnostic runtime checkpoint (2027-01-02)

- Original volume traversal: 521,072 directory entries, 258,559 directories,
  259,772 regular-file entries, 2,741 symbolic links, and zero other entries.
  The census checked 58,232 metadata-block checksums with zero bad results.
- Independent inode accounting found 228,988 unique regular file IDs, equal
  to the superblock count. The 30,784 additional file references were accounted
  for by 5,615 multiply referenced IDs; every observed link count matched.
  No repeated directory references or unreadable multiply referenced IDs were
  observed. This explains the count discrepancy without inferring corruption.
- A repeated eight-CPU QEMU diagnostic run mounted the raw APFS read-only;
  read-only private mappings of the original launchd and dyld agreed with
  normal reads. The diagnostic program exchanged 128 Mach messages with
  itself and completed its eight-thread test. The run exited 0 without an
  observed panic; its input SHA-256 checks passed afterward.
- Static indexing found all ten direct launchd dependencies (including weak
  dependencies) in the original dyld cache, with matching install names and
  declared minimum versions. This is not runtime dependency resolution.

The storage checkpoint is complete within the above scope. It does not
establish full data integrity, an authenticated seal, a valid Apple boot trust
chain, or readiness for physical installation. Earlier original launchd
experiments stopped at the missing AMFI service; the current diagnostic kernel
uses upstream security stand-ins, not equivalent authenticated Apple services.
No verification bypass, flash, or original executable change was made in this
checkpoint. Further storage counts do not address that boot blocker.
