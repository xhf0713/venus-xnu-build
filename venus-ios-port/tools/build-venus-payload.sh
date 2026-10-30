#!/usr/bin/env bash
# Build a Venus ADT + SWEETXNU payload and put it in a temporary boot image.
# This script only creates local files; use `fastboot boot` separately for a
# RAM-only device test and never replace it with `fastboot flash`.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)

if [ "$#" -lt 3 ] || [ "$#" -gt 4 ]; then
	cat >&2 <<'USAGE'
usage: build-venus-payload.sh XNU_MACHO TEMPLATE_BOOT OUT_DIR [ROOT_IMAGE]

XNU_MACHO must be a plain arm64 SWEET kernel Mach-O. TEMPLATE_BOOT must be a
verified Android Boot Header v3 image such as the Lineage venus boot image.
ROOT_IMAGE, when supplied, is packed as the iOS md0 ramdisk segment.
USAGE
	exit 2
fi

kernel=$1
template=$2
out=$3
root_image=${4:-}
mkdir -p "$out"

adt="$out/venus.adt"
payload="$out/SWEETXNU.payload"
boot="$out/shim-boot.img"

python3 "$here/mkadt.py" "$adt" --venus
payload_args=(python3 "$here/mkpayload.py" "$kernel" "$adt" "$payload"
	--cmdline 'debug=0xc serial=3 cpus=1 keepsyms=1 venus=1 sweetgpu=0 sweetwifi=0 sweettouch=0 sweetkeys=0 sweetusb=0 sweetcpufreq=0 rd=ufsroot0 ufsroot=userdata ufsrw=1 rootrw=1 unentitled_ios_sim_launch=1 ignition_level=1 launchd_unsecure_cache=1 wdt_test=no_user_checkin wdt=-1')
if [ -n "$root_image" ]; then
	payload_args+=(--ramdisk "$root_image")
fi
"${payload_args[@]}"

[ -f "$root/out-clang-venus/Image" ] || "$root/shim/build-clang.sh"
python3 "$here/mkbootv3.py" "$template" "$root/out-clang-venus/Image" "$boot" --ramdisk "$payload"
echo "ADT=$adt"
echo "PAYLOAD=$payload"
echo "BOOT=$boot"
