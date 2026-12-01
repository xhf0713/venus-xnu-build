# Xiaomi Mi 11 (`venus`) iOS 16 / XNU Port — 小米 11 刷机 iOS 16 / XNU 内核与用户态移植

> Native **XNU / iOS 16** kernel, boot shim, Adreno 660 GPU, 120 Hz AMOLED display, and WCN6855 Wi-Fi research port running on real **Xiaomi Mi 11 (`venus`, Qualcomm Snapdragon 888 / SM8350)** hardware.
>
> **Companion Project (Separate Repo)**: Looking for the **Xiaomi Mi 11 (`venus`) ColorOS 17 (Android 17) Port**? See [`xhf0713/xiaomi-mi11-venus-coloros17`](https://github.com/xhf0713/xiaomi-mi11-venus-coloros17).

---

## Latest Real-Hardware Milestone (`W5-v4 / Patch 0224`)

Verified on physical **Xiaomi Mi 11 (`venus`, SM8350, Slot B)** with zero kernel panics and zero SMMU faults:

| Subsystem | Status | Verified Highlights |
| --- | --- | --- |
| **Boot Shim & XNU Kernel** | Working | Boot Header v3 `shim-boot` + `vendor_boot` ramdisk handoff, 224 contiguous XNU patches (`0001`–`0224`), `SweetGPU` / `SweetFramebuffer` / `SweetHID` / UFS rootfs. |
| **Display (Samsung E4 AMOLED 1440×3200)** | Working (60 ↔ 120 Hz Adaptive) | Peak **`118.7 fps`** live Home swipe fluidity (`pres_avg=15 us`, zero-copy flips), dynamic adaptive `60 ↔ 120 Hz` panel switching (`debug.venus_dvfs_mode=2`). |
| **Adreno 660 GPU & CoreAnimation** | Working (Hardware Accelerated) | Native Venus GMU + HFI `840 MHz / 12.48 GB/s` boost & `315 MHz / 1.76 GB/s` idle, `-O3` dirty-rect `libsweet-gl.dylib` CA bridge, persistent Mesa `ir3` shader cache. |
| **CPU / GPU Dynamic DVFS & Thermals** | Working | EPSS LUT governor (`1.08 GHz` idle ↔ `1.80 / 2.42 / 2.84 GHz` boost, `<2 us` touch boost), automatic `bt_tamer` watchdog keeping idle userland CPU around **`~5%`**. |
| **Touchscreen & Keyboard** | Working | Responsive multi-touch, Dock, Notes, Safari, and fixed `123` software keyboard + CoreImage guard (`libvenus-uifix.dylib`). |
| **Wi-Fi (Qualcomm WCN6855 / `ath11k`)** | Working | 2.4 GHz & 5 GHz AP scanning, WPA2-CCMP association, auto-join / auto-rejoin, `en0` DHCP, live **Safari** web browsing. |
| **Wireless Debug & Live Screenshot** | Working | On-device `venus-debugd` over LAN Wi-Fi + host `venus-ctl.py` (`klog`, `sysctls`, `screenshot`, `sample`, `rm`). |

---

## Repository Layout

All source code, XNU patches, boot shim, userland libraries, Wi-Fi glue, tools, and full engineering logs live inside [`venus-ios-port/`](venus-ios-port/):

```text
venus-ios-port/
├── xnu/                # 224 contiguous XNU kernel patches (0001..0224) for SM8350 / Mi 11 venus
├── shim/               # Freestanding AArch64 Boot Header v3 -> XNU handoff shim
├── userland/           # CoreAnimation GL bridge (libsweet-gl), venus-uifix, venus-debugd, venus-snap
├── wifi/               # Qualcomm WCN6855 (ath11k) firmware/station integration
├── devices/            # Xiaomi Mi 11 (venus) hardware profile & DTB/ADT definitions
├── tools/              # Payload builders, image verifiers, validate-repo.py, venus-ctl.py
├── docs/               # Porting status, GPU plan, bootstrap validation, QEMU testing guides
├── README.md           # Original bring-up & build instructions
└── NOTES.md            # Complete chronological real-hardware trial & milestone log (through W5-v4 / 0224)
```

---

## Key Documentation

- Detailed engineering log & real-hardware test receipts (through W5-v4 / 0224): [`venus-ios-port/NOTES.md`](venus-ios-port/NOTES.md)
- Bring-up architecture & shim build instructions: [`venus-ios-port/README.md`](venus-ios-port/README.md)
- Subsystem porting status & GPU plan: [`venus-ios-port/docs/venus-porting-status.md`](venus-ios-port/docs/venus-porting-status.md), [`venus-ios-port/docs/venus-gpu-plan.md`](venus-ios-port/docs/venus-gpu-plan.md)
- Bootstrap host validation: [`venus-ios-port/docs/venus-bootstrap-host-validation.md`](venus-ios-port/docs/venus-bootstrap-host-validation.md)

---

## Legal & Proprietary Files Notice

- **No Apple iOS root filesystem, Apple proprietary binaries, or Qualcomm/Xiaomi proprietary firmware blobs** are redistributed in this repository.
- This repository contains only open-source porting patches, freestanding boot shim code, userland shims/tooling, and documentation for educational and systems-research purposes.
- Based on the public `ios-sweet` / `ios-apollo` XNU bring-up research work. See [`venus-ios-port/LICENSE`](venus-ios-port/LICENSE) for licensing details.
