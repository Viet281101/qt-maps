#!/usr/bin/env python3
"""Package a local real-data review candidate; never upload it to public CI."""

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import subprocess


EVIDENCE = {
    "unit-14a-real-hanoi.md": "docs/rehearsal/unit-14a-7480-vm-results.md",
    "v1-a-national-graph.md": "docs/routing/v1-a-national-graph-20261126.md",
    "v1-b-real-route-replay.md": "docs/routing/v1-b-real-route-replay-20261126.md",
    "v1-d-reference-benchmark.md": "docs/benchmarks/v1-d-reference-5480-20261129.md",
}


def digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", type=pathlib.Path, required=True)
    parser.add_argument("--output", type=pathlib.Path, required=True)
    parser.add_argument("--maplibre-licenses", type=pathlib.Path, required=True)
    parser.add_argument("--maplibre-source", type=pathlib.Path)
    parser.add_argument("--sources", type=pathlib.Path,
                        help="four corresponding-source tar.zst archives for the service-only runtime")
    parser.add_argument("--valhalla-metadata", type=pathlib.Path)
    parser.add_argument("--valhalla-source-copying", type=pathlib.Path)
    parser.add_argument("--prime-source-copying", type=pathlib.Path)
    parser.add_argument("--expected-app-sha256")
    args = parser.parse_args()
    service_only = bool(args.valhalla_source_copying or args.prime_source_copying)
    if service_only == bool(args.valhalla_metadata) or (service_only and not
            (args.valhalla_source_copying and args.prime_source_copying)):
        parser.error("provide either wheel metadata or both service-only source notices")
    if service_only and not (args.maplibre_source and args.sources):
        parser.error("service-only candidate requires MapLibre core notices and corresponding source")
    repo = pathlib.Path(__file__).resolve().parents[2]
    output = args.output.resolve()
    if output.exists():
        parser.error("output must not exist")
    stage = args.stage.resolve()
    if not (stage / "metadata/SHA256SUMS").is_file():
        parser.error("stage checksum manifest missing")
    config = json.loads((stage / "generated/unit-04/valhalla/valhalla.json")
                        .read_text(encoding="utf-8"))
    if config["httpd"]["service"]["listen"] != "tcp://127.0.0.1:18002":
        parser.error("staged Valhalla listen port must match the app's default 18002")
    if config.get("mjolnir", {}).get("tile_extract", ""):
        parser.error("staged Valhalla config must leave mjolnir.tile_extract empty")
    if service_only and not args.expected_app_sha256:
        parser.error("service-only candidate requires the measured app SHA-256")
    if args.expected_app_sha256 and digest(stage / "app/qtmaps") != args.expected_app_sha256:
        parser.error("staged app does not match the measured binary SHA-256")
    subprocess.run(["sha256sum", "-c", "metadata/SHA256SUMS"], cwd=stage,
                   stdout=subprocess.DEVNULL, check=True)
    root = output / "root"
    (root / "LICENSES/MapLibre").mkdir(parents=True)
    (root / "operator").mkdir()
    (root / "evidence").mkdir()
    shutil.copytree(stage, root / "stage", copy_function=os.link)
    shutil.copy2(repo / "tools/unit14a-deliver.sh", root / "install.sh")
    shutil.copy2(repo / "docs/packaging/linux-v1-internal-candidate.md",
                 root / "operator/README.md")
    shutil.copy2(repo / "LICENSE", root / "LICENSES/QtMaps-MIT.txt")
    shutil.copytree(args.maplibre_licenses, root / "LICENSES/MapLibre", dirs_exist_ok=True)
    if service_only:
        core = args.maplibre_source / "vendor/maplibre-native"
        shutil.copy2(core / "LICENSE.md", root / "LICENSES/MapLibre/MapLibre-core-LICENSE.md")
        shutil.copy2(core / "LICENSE.mbgl-core.md",
                     root / "LICENSES/MapLibre/MapLibre-core-third-party-notices.md")
        (root / "sources").mkdir()
        for name in ("maplibre-native-qt", "maplibre-native-core", "valhalla", "prime_server"):
            source = args.sources / (name + ".tar.zst")
            if not source.is_file():
                parser.error(f"corresponding source archive missing: {source}")
            shutil.copy2(source, root / "sources" / source.name)
        expected = {
            "valhalla/bin/valhalla_service",
            "pyvalhalla.libs/libprime_server.so.0",
        }
        actual = {
            str(path.relative_to(stage / "runtime/valhalla"))
            for path in (stage / "runtime/valhalla").rglob("*") if path.is_file()
        }
        if actual != expected:
            parser.error("service-only stage has unexpected Valhalla runtime files: " +
                         repr(sorted(actual ^ expected)))
        shutil.copy2(args.valhalla_source_copying, root / "LICENSES/Valhalla-COPYING")
        shutil.copy2(args.prime_source_copying, root / "LICENSES/prime_server-COPYING")
        third_party = args.valhalla_source_copying.parent / "third_party"
        for source in sorted(third_party.rglob("*")):
            if source.is_file() and source.name.lower().startswith(
                    ("license", "copying", "notice")):
                destination = (root / "LICENSES/Valhalla-third-party" /
                               source.relative_to(third_party))
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source, destination)
    else:
        shutil.copy2(args.valhalla_metadata / "licenses/COPYING",
                     root / "LICENSES/pyvalhalla-COPYING")
        shutil.copy2(args.valhalla_metadata / "sboms/auditwheel.cdx.json",
                     root / "LICENSES/pyvalhalla-auditwheel.cdx.json")
    for name, source in EVIDENCE.items():
        shutil.copy2(repo / source, root / "evidence" / name)
    valhalla_notice = ("Valhalla and prime_server source notices are included. "
                       if service_only else "pyvalhalla wheel texts are included. ")
    maplibre_notice = (
        "MapLibre Qt/QML bindings use the LGPL-3.0-only option and core uses "
        "BSD-2-Clause. License texts, core third-party notices and corresponding "
        "source archives and Valhalla vendored notices are included. " if service_only else
        "MapLibre license texts are included; core third-party notice and "
        "corresponding source review remains open. ")
    approval_notice = (
        "The owner approved the LGPL-3.0 choice, notices and source bundle on "
        "2026-12-02. Real data remains approved only for direct internal handoff.\n"
        if service_only else "Wheel runtime notice review remains open.\n")
    (root / "LICENSES/NOTICE").write_text(
        "Internal real-data candidate only; not v1.0. Qt 5.15.18, system "
        "libraries and fonts come from Ubuntu 26.04 packages; their notices "
        "remain in /usr/share/doc/<package>/copyright. " + maplibre_notice + valhalla_notice +
        "OSM/ODbL and Copernicus attribution is recorded in the data manifests. "
        + approval_notice)
    commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=repo,
                                     text=True).strip()
    commit_time = subprocess.check_output(["git", "show", "-s", "--format=%ct", "HEAD"],
                                          cwd=repo, text=True).strip()
    manifest = {
        "kind": "internal-real-data-review-candidate",
        "release_status": "not-v1.0; runtime-notice-and-clean-target-gates-open",
        "target": "ubuntu-26.04-x86_64",
        "source_commit": commit,
        "qt": "5.15.18", "maplibre_native_qt": "3.0.0", "valhalla": "3.9.1",
        "valhalla_runtime_origin": "service-only-source-build" if service_only else "pyvalhalla-wheel",
        "valhalla_service_sha256": digest(stage / "runtime/valhalla/valhalla/bin/valhalla_service"),
        "stage_sha256s_sha256": digest(stage / "metadata/SHA256SUMS"),
        "app_sha256": digest(stage / "app/qtmaps"),
        "graph_source_pbf_sha256": "4e5243c3116dc089a298f4cd7218e1257adf4b48355e42936360df5ce3200d43",
        "review_files_sha256": {
            str(path.relative_to(root)): digest(path)
            for path in sorted((root / "evidence").iterdir())
        },
        "notice_and_source_sha256": {
            str(path.relative_to(root)): digest(path)
            for folder in ("LICENSES", "sources") if (root / folder).is_dir()
            for path in sorted((root / folder).rglob("*")) if path.is_file()
        },
    }
    (root / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    archive = output / "qtmaps-v1-candidate-internal-linux-x86_64.tar.zst"
    with subprocess.Popen(["tar", "--sort=name", "--owner=0", "--group=0",
                           "--numeric-owner", "--mtime=@" + commit_time,
                           "-C", str(root), "-cf", "-", "."],
                          stdout=subprocess.PIPE) as tar:
        subprocess.run(["zstd", "-q", "-T2", "-o", str(archive)], stdin=tar.stdout,
                       check=True)
        tar.stdout.close()
        if tar.wait() != 0:
            raise SystemExit("tar failed")
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (output / "SHA256SUMS").write_text(
        f"{digest(archive)}  {archive.name}\n"
        f"{digest(output / 'manifest.json')}  manifest.json\n")
    print(archive, archive.stat().st_size, digest(archive))


if __name__ == "__main__":
    main()
