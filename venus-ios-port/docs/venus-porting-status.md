# `venus` porting status

## What has been established

The standard Xiaomi Mi 11 is a Qualcomm SM8350 board with an Adreno 660 and
UFS 3.1. Existing public work proves the general XNU/iOS 16 approach on other
Qualcomm boards, but the port is board-specific: the boot shim, device tree,
memory layout, panel, touch controller, power rails, storage controller and
firmware hand-off all have to be adapted.

The local baseline is the Mi 10T `apollo` project. It is useful for generic
XNU patches and the build tooling, but its `SM8250` MMIO constants, panel
driver, touch driver, GPU firmware and Wi-Fi path must not be reused as Mi 11
facts.

On 2026-10-29 the Mi 11 bootloader was unlocked through Xiaomi's official
China API client. The official LineageOS `venus` recovery set (`dtbo`,
`vendor_boot`, `boot`, build 23.2/20261028) was written to slot `b` and booted
successfully. Recovery's root ADB exported `/sys/firmware/fdt` (776,903 bytes)
and exposed read-only UFS block nodes. The captured DTB is a Lineage Recovery
DTB: it is valid evidence for SoC, memory, GIC, UFS and controller addresses,
but its primary panel node is a simulator panel, so stock panel timings remain
unverified.

## Gates before a real boot

| Gate | State | Evidence required |
| --- | --- | --- |
| Identify exact model | done | Android reported `M2011K2C`; Recovery USB descriptor reported `M2011K2G`; both are supported `venus` aliases |
| Extract live DTB | done | root ADB readback from `/sys/firmware/fdt`; stock HyperOS DTB still pending |
| Parse memory/GIC/PSCI/UFS map | done for Recovery DTB | redacted `fdt_inventory.py` output and `venus_hw_summary.py` |
| Host shim checks | pending | `clang` host tests and payload validation |
| XNU build for `venus` | not started | CI build with a dedicated machine profile |
| Temporary boot | blocked on device facts | unlocked spare phone and `fastboot boot` readback |
| iOS UI | unverified | on-device log plus screen/readback evidence |

## Known blockers

- No public `venus` iOS build is being treated as verified here.
- Mi 11's Adreno 660, 2K panel and touch controller are different from the
  `apollo` baseline and need their own driver work.
- A stock Android DTB is still required for final panel, touch and firmware
  selection; the Recovery DTB intentionally selects a simulator DSI panel.
- The initial target will be a diagnostic XNU boot. It will not promise Wi-Fi,
  cellular, camera, audio, App Store or Apple account support.
