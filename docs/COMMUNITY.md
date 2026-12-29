# Community references

## hakios-developers.com (checked 2026-12-29)

Official HakiOS community portal: port list per device with code
browsable on site, 107 devices listed, mostly Qualcomm. Edge 60
Pro / cybert is not listed yet.

- Submit a port: 2-minute form, one link to a public git repo,
  Telegram sign-in; the site checks the repo. The invitation is
  for ports that already boot ("Got it booting?"), so submitting
  cybert now would be early -- revisit after first on-device boot.
- Rules match ours: sources only, nothing of Apple's, no firmware
  committed.
- A team developer is working on an OpenCore/own UEFI targeting
  Snapdragon, MediaTek, Kylin and Tensor -- could shorten the
  cybert path if it lands.
- "Most wanted" voting and a forum for porting questions.

## Official MediaTek reference (2026-12-29)

oosexgang/hakios-mt6768 (Infinix Hot 20, Helio G85) is public,
with its own loader -- the closest MediaTek reference inside
HakiOS itself, beside the TB375FC precedent. The ecosystem is a
common repo plus one repo per device; tools/hakios-device.py new
scaffolds a device repo, so hakios-cybert already fits the shape
they expect.
