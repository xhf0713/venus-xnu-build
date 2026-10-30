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
| XNU build for `venus` | a public plain-arm64 SWEET artifact is available; timer guard 0136 is source-only | full Xcode/iig or CI build with patches 0135–0136, then `tools/build-venus-payload.sh` |
| Diagnostic shim temporary boot | passed | `fastboot boot` returned `OKAY`; user photo shows shim loader and read-only UFS/GPT probe |
| XNU temporary boot | **done 2026-10-30**: public arm64 SWEET kernel + binary `0136` patch boots on venus to BSD userland (`execve("/sbin/launchd")`) | screen photos transcribed in `NOTES.md` |
| iOS UI | **reached 2026-10-30**: launchd (PID 1), the early-boot tasks and SpringBoard all run on venus; the boot then dies in a **kernel data abort inside a display-path driver** while SpringBoard draws | symbolicate the backtrace, then bring up the venus display path (or stub the fb blit to keep running headless) |

## Known blockers

- No public `venus` iOS build is being treated as verified here.
- The public trial still panics in `_fiq_context_init` at `CNTP_CTL_EL0`; the
  source guard in patch 0136 has not yet been included in a device image.
- Mi 11's Adreno 660, 2K panel and touch controller are different from the
  `apollo` baseline and need their own driver work.
- A stock Android DTB is still required for final panel, touch and firmware
  selection; the Recovery DTB intentionally selects a simulator DSI panel.
- The initial target will be a diagnostic XNU boot. It will not promise Wi-Fi,
  cellular, camera, audio, App Store or Apple account support.

## GPU work order

The A660-specific work is tracked in
[docs/venus-gpu-plan.md](venus-gpu-plan.md). The first device milestone is a
read-only GPU/GMU inventory, followed by a firmware handshake and one fenced
2D command. CPU framebuffer output remains the fallback throughout these
stages.

The next concrete step (root build for venus, why dyld fails, and the Linux
runbook) is [venus-root-plan.md](venus-root-plan.md).
