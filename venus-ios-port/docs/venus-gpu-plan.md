# Mi 11 `venus` GPU bring-up plan

Mi 11 uses the Qualcomm SM8350 platform and Adreno 660. The GPU is the main
piece of hardware that prevents a direct Android-to-iOS transplant: Apple
AGX/Metal interfaces are private and are not compatible with Qualcomm's A660
command processor. A working port therefore needs a small, testable graphics
stack of its own.

The target is a staged bring-up. Every stage keeps the CPU-rendered splash
framebuffer as a fallback so a GPU failure cannot hide boot and storage
diagnostics.

## G0: identify the live GPU boundary

Use the Mi 11 recovery DTB and a read-only diagnostic shim to record:

- the `qcom,lahaina-gpucc` base and the GPU/GMU interrupt lines;
- the SMMU context-bank and IOMMU stream identifiers used by the GPU;
- power, clock and reset dependencies visible through the DTB;
- the GMU firmware names and sizes exposed by the `venus` Android/Lineage
  device configuration.

The current recovery DTB confirms the GPU clock controller at `0x03d90000`,
the KGSL/GMU/SMMU register windows and their declared interrupts. The compact
readback is emitted by `tools/venus_hw_summary.py`; it is still a Recovery DTB
inventory, not a stock-kernel runtime log. G0 writes no GPU registers.

### Recovery-DTB inventory (2026-10-29)

| Block | DTB evidence |
| --- | --- |
| KGSL/A660 | `0x03d00000/0x40000` plus the auxiliary windows; SPI 300 |
| GMU | `0x03d69000/0x34000` and `0x0b290000/0x10000`; SPI 304 and 305 |
| GPUCC | `0x03d90000/0x9000` (`qcom,lahaina-gpucc`) |
| GPU SMMU | `0x03da0000/0x20000` with TCU `0x03dc2000/0x20`; SPI 672, 673, 678–687 |
| GMU IOMMU reference | raw DTB cells `[235, 5, 1024]`; the SMMU declares `#iommu-cells = 2` |
| GPU carve-out | `pil_gpu_region`, `0x8e71a000/0x2000` |

These ranges and interrupt IDs are copied from the live Lineage Recovery DTB
at `/sys/firmware/fdt`. They do not establish that a future XNU driver may
write the registers, or that the stock HyperOS panel and firmware selection
match the Recovery configuration.

### Recovery runtime readback (2026-10-29)

With **Enable ADB** selected, the Recovery kernel exposed root ADB and the
`kgsl-3d` driver. Its read-only sysfs values were:

- `gpu_model=Adreno660v2`;
- current clock 315 MHz, with ten available levels from 315 to 840 MHz;
- `gpu_busy_percentage=0%` and `reset_count=0` during the idle sample;
- the bound driver path `kgsl-3d` and the same KGSL DTB node listed above.

The mounted Recovery roots contained no `a660_*`, `adreno`, `gmu`, `zap` or
`sqe` firmware file. This is expected to be incomplete because `/vendor` is
not mounted in this Recovery session. The runtime sample proves device
registration, not a GMU firmware handshake or a submitted GPU workload.

The public `android_device_xiaomi_venus` device tree lists the matching
graphics firmware names `a660_gmu.bin`, `a660_sqe.fw` and the `a660_zap.*`
bundle. The binary payloads and hashes are not present in this repository, so
G1 still requires a device-specific, separately hashed firmware pull.

## G1: boot the A660 firmware under a minimal XNU driver

The first driver should perform only the sequence already established by the
Linux `msm`/`a6xx` driver: map the GMU and GPU blocks, enable the required
RPMh/clock/power dependencies, load the matching A660 GMU/SQE/ZAP firmware,
wait for the GMU handshake, and report firmware and ring-buffer status.

Firmware is a device-specific binary dependency. Keep pulled files under
`research/` and record their SHA-256 and source partition; never commit them
or silently substitute an A650 blob. A firmware handshake is the acceptance
criterion for G1. No drawing or iOS framework is involved yet.

## G2: submit one controlled command buffer

Add the minimum memory-management layer needed for a single 2D clear:

1. allocate physically contiguous command and fence buffers;
2. map them through the GPU SMMU with explicit cache maintenance;
3. submit one validated ring-buffer packet;
4. wait for a fence or timeout and display the result in the CPU framebuffer.

The first output should be a solid-color rectangle or a small software-built
test pattern. A timeout must reset the GPU and return to the CPU path. This
stage proves that the A660 can execute work on `venus`; it does not claim
Metal, CoreAnimation or App Store compatibility.

## G3: choose the userland graphics API

There are two practical routes:

- keep the early iOS/XNU UI on the CPU framebuffer and expose a small private
  `SweetGPU` service to test programs;
- port Mesa's freedreno path to that service, then provide an OpenGL ES/OSMesa
  compatibility layer for applications that need acceleration.

The second route can make ordinary rendering useful without pretending that
the Qualcomm GPU implements Apple's AGX ABI. A future CoreAnimation-like
surface bridge can be built on top of the same fences and buffers after G2 is
stable.

## Acceptance gates

| Stage | Evidence | Device writes |
| --- | --- | --- |
| G0 | Recovery-DTB inventory and KGSL runtime registration; direct register readback still pending | none |
| G1 | GMU firmware handshake and timeout log | temporary GPU power/clock setup |
| G2 | one fence-complete clear shown on the framebuffer | command buffers only |
| G3 | repeatable userland render test with CPU fallback | controlled graphics workload |

Until G1 and G2 pass on the real `venus`, an “iOS image with GPU support”
would only be a boot shim plus software rendering. The current repository is
at the inventory/diagnostic-shim stage; this plan intentionally leaves the
GPU registers and firmware hand-off unmodified while the first evidence is
collected.
