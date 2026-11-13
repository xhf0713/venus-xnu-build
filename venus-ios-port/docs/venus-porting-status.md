# `venus` porting status

## Latest checkpoint (2026-11-08)

Full kernel CI through 0175 passed in run
[42544318157](https://github.com/xhf0713/venus-xnu-build/actions/runs/42544318157),
commit `ff43377509979b5323268ea138238cc4535a1c9f`. The corrected handoff shim
and a byte-verified original ADT were used for one authorized B-slot trial.
After initially reporting a black screen, the user reported that the desktop
appeared after waiting and that point, continuous scroll and back all work,
with slow response still present. That later observation supersedes the
black-screen rollback trigger; the running desktop is being preserved.

This trial still selects two A55s, the CPU framebuffer with nominal 10 Hz
copy scheduling and disabled GPU/GMU gates. No new measured FPS, speedup,
runtime kernel UUID or persistent-log attribution has been obtained. A78/X1,
eight-core and A660 execution acceptance remain pending. Separately sealed
175 A78-pair and G1 candidates have passed host verification; neither has a
new device authorization or runtime result. The next proposed device work
is current-log capture followed by an A78-pair trial and fresh readback.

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
| XNU build for `venus` | CI through0175 passed full build, every-patch and host validation in run42544318157, commitff43377 | one175 trial reached a user-reported interactive desktop; fresh runtime logs and performance acceptance remain pending |
| Diagnostic shim temporary boot | passed | `fastboot boot` returned `OKAY`; user photo shows shim loader and read-only UFS/GPT probe |
| XNU temporary boot | **done 2026-10-30**: public arm64 SWEET kernel + binary `0136` patch boots on venus to BSD userland (`execve("/sbin/launchd")`) | screen photos transcribed in `NOTES.md` |
| iOS root and services | journaled HFSX mount and natural keychain database creation verified on 2026-11-01 UTC after restoring the original Keychains uid | matched persistent-log readback and raw catalog metadata; the earlier migration traps are absent in this captured run |
| iOS UI | **interactive home screen and Settings verified with 0147 on 2026-11-01 UTC** | user confirms click and scroll but severe lag; root snapshot and matching persistent-log readback preserved; GPU acceleration and performance remain unverified |
| Touch hardware | XNU verifies fresh L2C ACKs, ST 36/39 ID, sysinfo and real HID; 0150 single10 continuous mode accepted | two user UI observations separated by 820.677 seconds; permanent=1/seconds=0 and no worker stop in matching double-read log |
| CPU concurrency | 0155 dual10xcall verifies two A55s, PSCI target 0x100, self SGI/timer progress, four rounds and twelve actual cross-core callbacks with compatible counter brackets | user confirms interactive home/Settings and slight subjective improvement; full eight-core, big-core and sustained-load acceptance remain pending; 0150 dual20 black screen stays historical evidence |
| Performance observations | 0152/0153 bounded domain0/copy observations and 0155 dual-core callback/UI sample | slight subjective improvement in 0155, no quantified UI speedup; chronod trial is closed and original bytes restored; CPU multi-core and A660 remain first priority |
| Physical keys / wake | 0153 reads actual arbiter VERSION 0x50020000 and stable PPID/APID 0x013/83, 0x18d/117 | mapping-only evidence; no PMIC transaction, HID producer, physical key or wake acceptance |
| Audio / Wi-Fi / Bluetooth | hardware/source mapping audited; none accepted in XNU | audio driver chain missing; existing radio backend targets Apollo, Wi-Fi gated and no Venus BT transport; native firmware candidates preserved without loading |

## Known blockers

- This remains a research port. An interactive desktop is verified, with
  severe lag. Touch beyond 600 seconds is verified; daily-use stability and
  the missing hardware functions remain unverified.
- Patch 0135 still excludes Apollo hardware initializers on Venus. The separate
  ST driver is opt-in; the shared HID layer now registers the actual 1440x3200
  geometry, and physical touch-to-UI response is verified in 0147. Continuous
  mode passes the 0150 duration check; consumer reconnect and sleep recovery
  remain pending.
- Recovery confirms working resident firmware and uses L2C 1.8V plus GPIO132
  AVDD. 0147 preserves the inherited completion source and gets three fresh
  ACKs, then valid chip replies and touch. This establishes the functional
  power/input chain without an analog voltage measurement. Recovery lacks
  CONFIG_DEVMEM and CONFIG_DEBUG_FS.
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

The next proposed device sequence preserves the current175 desktop until
new authorization: capture its persistent log, test the separately sealed175
A78 pair, obtain fresh readback and user interaction evidence, then return to
the known UI configuration. The old158 A78 trial still has no accepted log;
it cannot satisfy the X1/all8 prerequisite. A separate175 G1 candidate still
requires fresh FW_INIT and a new HFI version ACK. It enables no renderer or
UI acceleration. The earlier root reconstruction/runbook is
[venus-root-plan.md](venus-root-plan.md).
