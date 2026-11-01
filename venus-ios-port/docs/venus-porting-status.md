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
| GPU/GMU/SMMU inventory | Recovery DTB plus KGSL runtime registration done | KGSL, GMU, GPUCC, SMMU registers/IRQs, GPU carve-out and `Adreno660v2` sysfs readback |
| Host shim checks | done for the diagnostic artifact | Homebrew LLVM cross-build, zero C `ABS64` relocations, zero unresolved symbols, and host framebuffer render |
| XNU build for `venus` | CI run 41159917002, commit f72d542, built patches through 0143; its build job passed | use the verified kernel and Venus ADT; the separate advisory validate job failed |
| Diagnostic shim temporary boot | passed | `fastboot boot` returned `OKAY`; user photo shows shim loader and read-only UFS/GPT probe |
| XNU temporary boot | **done 2026-10-30**: public arm64 SWEET kernel + binary `0136` patch boots on venus to BSD userland (`execve("/sbin/launchd")`) | screen photos transcribed in `NOTES.md` |
| iOS root and services | journaled HFSX mount and natural keychain database creation verified on 2026-11-01 UTC after restoring the original Keychains uid | matched persistent-log readback and raw catalog metadata; the earlier migration traps are absent in this captured run |
| iOS UI | **visible lock screen verified 2026-11-01 UTC**; user photo and advancing clock establish refreshing UI | touch does not respond; interactive desktop remains unverified |
| Touch hardware | Recovery binds ST FTS on SE11/SPI at 0xa8c000 and produces press/release events; ABS ranges 0..1439 / 0..3199 | the current iOS image skips touch initialization; a separate Venus driver and HID geometry adaptation are in progress |

## Known blockers

- This remains a research port. The verified UI milestone is a refreshing
  lock screen, not an interactive desktop or a daily-use ROM.
- Patch 0135 intentionally excludes Apollo hardware initializers on Venus.
  Its Novatek touch driver must not be enabled on the Venus ST controller;
  the shared HID layer also needs to use the actual 1440x3200 display size.
- Recovery confirms working resident touch firmware, but fastboot-handoff
  clocks, pin state and power must be checked in the new XNU driver. Recovery
  lacks CONFIG_DEVMEM and CONFIG_DEBUG_FS; its register state is not claimed.
- Mi 11's Adreno 660, panel power control and remaining input/peripheral
  drivers still need their own verified implementations. The visible UI uses
  the framebuffer path; it does not establish GPU acceleration.
- The Recovery DTB intentionally selects a simulator DSI panel. Stock panel
  timing/selection remains unverified. Wi-Fi, cellular, camera, audio, App
  Store and Apple account support have not been established.

## GPU work order

The A660-specific work is tracked in
[docs/venus-gpu-plan.md](venus-gpu-plan.md). The first device milestone is a
read-only GPU/GMU inventory, followed by a firmware handshake and one fenced
2D command. CPU framebuffer output remains the fallback throughout these
stages.

The next concrete step (root build for venus, why dyld fails, and the Linux
runbook) is [venus-root-plan.md](venus-root-plan.md).
