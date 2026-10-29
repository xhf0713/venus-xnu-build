# Mi 11 `venus` port notes

## Current state

- Baseline copied locally from `aTechGeekDev/ios-apollo` for its XNU patch
  series, shim and host tools.
- The baseline targets Mi 10T/Mi 10T Pro (`apollo`, SM8250/Snapdragon 865).
  Its board constants and drivers are not valid for Mi 11.
- Mi 11 target facts currently known: codename `venus`, Qualcomm SM8350 /
  Snapdragon 888, Adreno 660, UFS 3.1, 1440×3200 panel.
- A live `venus` DTB was read from Lineage Recovery over root ADB on
  2026-10-29. The full raw DTB and extracted tree are kept under
  `/tmp/xiaomi-ios-research/fdt-20261029` and are intentionally outside git.
- The official Lineage Recovery set was written to slot `b`; its hashes match
  the official download manifest. The B-slot files in
  `/tmp/xiaomi-ios-research/lineage-b` are therefore Lineage images, not stock
  backups. Do not label them as originals.
- The attempted read of slot `a` returned all-zero images, so an original
  HyperOS boot backup is not available locally. Restore work must use an
  official `venus` fastboot package if needed.

## First read-only device check

- ADB device `venus` identified as model `M2011K2C`, SoC `SM8350`, board
  platform `lahaina`, Android 14, HyperOS `OS2.0.6.0.UKBCNXM`.
- Active slot is `_b`; `ro.boot.verifiedbootstate=green`,
  `ro.boot.vbmeta.device_state=locked`, `ro.boot.flash.locked=1`.
- SELinux is `Enforcing`. The shell account cannot read
  `/dev/block/by-name/boot_b` or `vendor_boot_b`, and cannot read the live DTB
  properties. No bypass was attempted.
- The only safe next route to obtain the stock DTB is an authorized backup or
  an unlocked-device/recovery path; unlocking may erase user data and requires
  a separate user decision after backup.

## Safety gate

The user authorized direct real-device work without a backup. Only the
official bootloader unlock and official Lineage Recovery partitions were
changed; no EDL/auth bypass or modem/persist/RPMB operation was attempted.
Keep boot, vendor_boot, dtbo, vbmeta, persist, modemst1, modemst2, fsg and
fsc artifacts outside git.

## Next technical milestone

Run `python3 tools/fdt_inventory.py <venus-dtb> --json` and
`python3 tools/venus_hw_summary.py <venus-dtb> --json`, review the redacted
inventory, then implement the first `venus` shim constants from those
observed values. Do not copy `apollo` addresses by name or by SoC family
alone. The current shim uses the live Recovery GIC/UFS/memory/framebuffer
values but remains a diagnostic build until stock panel timing and a real XNU
boot are proven.

## Evidence policy

Every hardware value in the port must carry a source: live DTB path/property,
MiCode `venus-r-oss` source path, or an on-device readback log. Unknown values
stay marked `null`; they are never filled with a guessed address.
