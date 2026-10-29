# iOS 16 research port for Xiaomi Mi 11 (`venus`)

This tree is a working base for adapting the public `ios-sweet`/`ios-apollo`
XNU bring-up to the standard Xiaomi Mi 11. The Mi 11 is `venus` with a
Qualcomm SM8350/Snapdragon 888 and Adreno 660. It is a different board from
the Mi 10T (`apollo`), Mi 11 Lite 5G (`renoir`) and POCO X5 Pro (`redwood`).

The current state is **hardware inventory plus a diagnostic shim update**. The
copied `xnu/patches/` and generic shim are still a reference baseline; they do
not claim to boot `venus` or iOS. A real Mi 11 was used to obtain a root DTB
readback through the official Lineage Recovery. The B-slot recovery-related
partitions now contain the verified Lineage images; the Android system
partition was not written.

The port must be built in this order:

1. obtain a stock Mi 11 boot image/DTB and read-only device facts;
2. generate a redacted hardware inventory and fill `devices/venus/profile.json`;
3. add the `venus` boot shim, memory map, GIC/PSCI topology and UFS root path;
4. add display/touch/GPU and other drivers one subsystem at a time;
5. build and run host/QEMU checks;
6. only then test a diagnostic image on a spare phone. The current phone has
   already supplied Recovery evidence, but no iOS image has been booted.

The iOS root and Apple firmware are not included. Do not download or use an
image labelled “Mi 11 iOS” until it is tied to this `venus` profile and has a
reproducible source build.

See [docs/venus-porting-status.md](docs/venus-porting-status.md),
[devices/venus/profile.json](devices/venus/profile.json),
[tools/fdt_inventory.py](tools/fdt_inventory.py), and
[tools/venus_hw_summary.py](tools/venus_hw_summary.py).
