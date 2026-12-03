#!/usr/bin/env python3
"""Replace a fixture stage's wheel runtime with the pinned service-only build."""

import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path)
    parser.add_argument("service", type=Path)
    parser.add_argument("prime_server", type=Path)
    args = parser.parse_args()
    root = args.stage.resolve()
    checksums = root / "metadata/SHA256SUMS"
    if not checksums.is_file() or not args.service.is_file() or not args.prime_server.is_file():
        parser.error("stage, service or prime_server is missing")
    subprocess.run(["sha256sum", "-c", "metadata/SHA256SUMS"], cwd=root,
                   check=True, stdout=subprocess.DEVNULL)
    runtime = root / "runtime/valhalla"
    if not (runtime / "valhalla/bin/valhalla_service").is_file():
        parser.error("staged service is missing")
    shutil.rmtree(runtime)
    service = runtime / "valhalla/bin/valhalla_service"
    prime = runtime / "pyvalhalla.libs/libprime_server.so.0"
    service.parent.mkdir(parents=True)
    prime.parent.mkdir(parents=True)
    shutil.copy2(args.service, service)
    shutil.copy2(args.prime_server, prime)
    service.chmod(0o755)
    actual = {p.relative_to(runtime).as_posix() for p in runtime.rglob("*") if p.is_file()}
    expected = {"valhalla/bin/valhalla_service", "pyvalhalla.libs/libprime_server.so.0"}
    if actual != expected:
        parser.error("unexpected Valhalla runtime inventory")
    entries = []
    for path in sorted(root.rglob("*")):
        if path.is_symlink():
            parser.error(f"unsafe stage symlink: {path}")
        if path.is_file() and path != checksums:
            entries.append(f"{digest(path)}  {path.relative_to(root).as_posix()}")
    checksums.write_text("\n".join(entries) + "\n")
    print(f"Service-only stage: {len(entries)} files; app {digest(root / 'app/qtmaps')}")


if __name__ == "__main__":
    main()
