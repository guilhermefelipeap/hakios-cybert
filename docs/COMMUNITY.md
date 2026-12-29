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

## Public MediaTek port reference: IOS-for-Merlinx (2026-12-29)

Yousef13710/IOS-for-Merlinx @ efd7f1b is publicly clonable (unlike
oosexgang/hakios-mt6768, listed but not clonable). Full iOS 16.5
natively on Redmi Note 9 (merlinx, Helio G85 MT6768, Mali-G52),
based on HakiOS: SpringBoard, apps, touch, Wi-Fi, partial
Bluetooth, persistent ext2 data, USB usbmuxd. Repo carries
mtkloader, xnuloader, userland, wifi and bring-up notes.

Reuse for cybert: structure of a complete public MediaTek port
and its bring-up notes. Caveats: Mali-G52 is Bifrost, cybert's
G615 is Valhall/CSF, so graphics do not transfer directly; their
installer wipes the whole phone, far more destructive than this
project's plan.

## Galaxy S9+ iOS 27.2.1 at 60 fps (danstronics)

Reported 2026-12-29: iOS 27.2.1 on a Galaxy S9+ (Exynos
9810, Mali-G72) at 60 fps, GPU/Metal with Liquid Glass,
Wi-Fi, Safari, hardware video, camera, speakers/mic, IPA
install, 8 cores, looksmgr resolution switching
(828x1702 for 60 fps). Built on Scion + HakiOS + Mesa.
Lesson for cybert: render below native resolution for
fluency; the much stronger MT6897 has headroom. Caveat:
Mali-G72 is Bifrost, cybert's Mali-G615 is Valhall/CSF,
and the Motorola MediaTek unlock gate remains cybert's
bottleneck. Reference only; no Apple files involved here.
