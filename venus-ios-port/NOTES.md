# Mi 11 `venus` port notes

## Current state

- Baseline copied locally from `aTechGeekDev/ios-apollo` for its XNU patch
  series, shim and host tools.
- The baseline targets Mi 10T/Mi 10T Pro (`apollo`, SM8250/Snapdragon 865).
  Its board constants and drivers are not valid for Mi 11.
- Mi 11 target facts currently known: codename `venus`, Qualcomm SM8350 /
  Snapdragon 888, Adreno 660, UFS 3.1, 1440×3200 panel.
- No live Mi 11 DTB, partition backup, fastboot log or on-device boot result is
  present in this workspace.

## Safety gate

No destructive device command has been run. The next device-side step must be
read-only artifact collection from a backed-up phone. Keep boot, vendor_boot,
dtbo, vbmeta, persist, modemst1, modemst2, fsg and fsc backups outside git.

## Next technical milestone

Run `python3 tools/fdt_inventory.py <venus-dtb> --json` on a stock Mi 11 DTB,
review the redacted inventory, then implement the first `venus` shim constants
from those observed values. Do not copy `apollo` addresses by name or by SoC
family alone.

## Evidence policy

Every hardware value in the port must carry a source: live DTB path/property,
MiCode `venus-r-oss` source path, or an on-device readback log. Unknown values
stay marked `null`; they are never filled with a guessed address.
