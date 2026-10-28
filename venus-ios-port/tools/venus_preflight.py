#!/usr/bin/env python3
"""Validate that a local build is still scoped to Xiaomi Mi 11 `venus`."""

from __future__ import annotations

import argparse
import json
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--profile", type=Path, default=Path("devices/venus/profile.json"))
    args = parser.parse_args()
    profile = json.loads(args.profile.read_text())
    errors: list[str] = []
    device = profile.get("device", {})
    soc = profile.get("soc", {})
    if device.get("codename") != "venus":
        errors.append("device.codename must be venus")
    if soc.get("qualcomm") != "SM8350":
        errors.append("soc.qualcomm must be SM8350")
    if profile.get("port", {}).get("verified_on_hardware"):
        errors.append("verified_on_hardware cannot be true before a readback is recorded")
    if profile.get("port", {}).get("state") != "inventory-only":
        errors.append("port.state must remain inventory-only until the first device inventory")
    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1
    print("venus profile preflight: PASS (inventory-only; no device write authorized)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
