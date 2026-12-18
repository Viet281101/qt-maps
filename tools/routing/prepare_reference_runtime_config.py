#!/usr/bin/env python3
"""Derive the measured V1-D Valhalla runtime config without changing graph tiles."""

import argparse
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base-config", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--port", type=int, default=18012)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("port must be between 1 and 65535")
    if args.base_config.resolve() == args.output.resolve() or args.output.exists():
        parser.error("output must be a new file distinct from the base config")
    config = json.loads(args.base_config.read_text(encoding="utf-8"))
    mjolnir = config["mjolnir"]
    if not Path(mjolnir["tile_dir"]).is_dir():
        parser.error("base config tile_dir must exist")
    mjolnir["tile_extract"] = ""
    mjolnir["max_cache_size"] = 128 * 1024 * 1024
    mjolnir["use_lru_mem_cache"] = True
    mjolnir["lru_mem_cache_hard_control"] = True
    mjolnir["global_synchronized_cache"] = True
    config["httpd"]["service"]["listen"] = f"tcp://127.0.0.1:{args.port}"
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(config, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
