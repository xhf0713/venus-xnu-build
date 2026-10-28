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

## Gates before a real boot

| Gate | State | Evidence required |
| --- | --- | --- |
| Identify exact model | pending | `venus`/M2011K2C or M2011K2G readback |
| Extract stock DTB | pending | boot/vendor_boot artifact from the phone |
| Parse memory/GIC/PSCI/UFS map | pending | redacted `fdt_inventory.py` output |
| Host shim checks | pending | `clang` host tests and payload validation |
| XNU build for `venus` | not started | CI build with a dedicated machine profile |
| Temporary boot | blocked on device facts | unlocked spare phone and `fastboot boot` readback |
| iOS UI | unverified | on-device log plus screen/readback evidence |

## Known blockers

- No public `venus` iOS build is being treated as verified here.
- Mi 11's Adreno 660, 2K panel and touch controller are different from the
  `apollo` baseline and need their own driver work.
- A stock Android DTB is required for safe address and interrupt discovery;
  source code alone is not enough because Xiaomi's shipped DT can vary by
  region and firmware.
- The initial target will be a diagnostic XNU boot. It will not promise Wi-Fi,
  cellular, camera, audio, App Store or Apple account support.
