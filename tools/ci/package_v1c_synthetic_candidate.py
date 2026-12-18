#!/usr/bin/env python3
"""Package a source-backed, synthetic-data Linux candidate for offline review."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess


SOURCES = ("maplibre-native-qt", "maplibre-native-core", "valhalla", "prime_server")
SOURCE_SENTINELS = {
    "maplibre-native-qt": "CMakeLists.txt",
    "maplibre-native-core": "vendor/boost/include/boost/type.hpp",
    "valhalla": "third_party/date/include/date/date.h",
    "prime_server": "src/logging/logging.hpp",
}
ELF_PATHS = {
    "app/qtmaps",
    "runtime/maplibre/lib/libQMapLibre.so",
    "runtime/maplibre/lib/libQMapLibre.so.3",
    "runtime/maplibre/lib/libQMapLibre.so.3.0.0",
    "runtime/maplibre/lib/libQMapLibreLocation.so",
    "runtime/maplibre/lib/libQMapLibreLocation.so.3",
    "runtime/maplibre/lib/libQMapLibreLocation.so.3.0.0",
    "runtime/maplibre/plugins/geoservices/libqtgeoservices_maplibre.so",
    "runtime/maplibre/qml/MapLibre/libdeclarative_locationplugin_maplibre.so",
    "runtime/valhalla/pyvalhalla.libs/libprime_server.so.0",
    "runtime/valhalla/valhalla/bin/valhalla_service",
}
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


def git(repo, *args):
    return subprocess.check_output(["git", *args], cwd=repo, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--maplibre-source", required=True, type=Path)
    parser.add_argument("--valhalla-source", required=True, type=Path)
    parser.add_argument("--prime-source", required=True, type=Path)
    parser.add_argument("--sources", required=True, type=Path,
                        help="directory containing four corresponding-source tar.zst files")
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    stage = args.stage.resolve()
    output = args.output.resolve()
    if output.exists():
        parser.error("output must not exist")
    if not (stage / "metadata/SHA256SUMS").is_file():
        parser.error("stage checksum list missing")
    subprocess.run(["sha256sum", "-c", "metadata/SHA256SUMS"], cwd=stage,
                   check=True, stdout=subprocess.DEVNULL)
    config = json.loads((stage / "generated/unit-04/valhalla/valhalla.json").read_text())
    if config["httpd"]["service"]["listen"] != "tcp://127.0.0.1:18002":
        parser.error("app and service ports differ")
    if config.get("mjolnir", {}).get("tile_extract", ""):
        parser.error("staged Valhalla config must leave mjolnir.tile_extract empty")
    valhalla = stage / "runtime/valhalla"
    actual = {p.relative_to(valhalla).as_posix() for p in valhalla.rglob("*") if p.is_file()}
    if actual != {"valhalla/bin/valhalla_service", "pyvalhalla.libs/libprime_server.so.0"}:
        parser.error(f"unexpected Valhalla runtime files: {sorted(actual)}")
    bundle = json.loads((stage / "data/bundle/bundle.json").read_text())
    if not bundle["bundle_id"].startswith("ci-synthetic-"):
        parser.error("refusing non-synthetic bundle")
    graph = json.loads((stage / "data/graph/routing.json").read_text())
    if graph["graph_id"] != "ci-synthetic-graph":
        parser.error("refusing non-synthetic graph")
    elf = {p.relative_to(stage).as_posix(): digest(p) for p in stage.rglob("*")
           if p.is_file() and p.open("rb").read(4) == b"\x7fELF"}
    if set(elf) != ELF_PATHS:
        parser.error(f"unexpected ELF inventory: {sorted(set(elf) ^ ELF_PATHS)}")
    service_dependencies = subprocess.check_output(
        ["readelf", "-d", str(valhalla / "valhalla/bin/valhalla_service")], text=True)
    if any(name in service_dependencies for name in ("librttopo", "libspatialite", "libgeos")):
        parser.error("service unexpectedly links a wheel-only geospatial library")
    root = output / "root"
    for part in ("LICENSES/MapLibre", "operator", "evidence", "sources"):
        (root / part).mkdir(parents=True)
    shutil.copytree(stage, root / "stage", copy_function=os.link)
    shutil.copy2(repo / "tools/unit14a-deliver.sh", root / "install.sh")
    shutil.copy2(repo / "docs/packaging/linux-v1-synthetic-candidate.md",
                 root / "operator/README.md")
    shutil.copy2(repo / "LICENSE", root / "LICENSES/QtMaps-MIT.txt")
    shutil.copytree(args.maplibre_source / "LICENSES", root / "LICENSES/MapLibre",
                    dirs_exist_ok=True)
    core = args.maplibre_source / "vendor/maplibre-native"
    shutil.copy2(core / "LICENSE.md", root / "LICENSES/MapLibre/MapLibre-core-LICENSE.md")
    shutil.copy2(core / "LICENSE.mbgl-core.md",
                 root / "LICENSES/MapLibre/MapLibre-core-third-party-notices.md")
    shutil.copy2(args.valhalla_source / "COPYING", root / "LICENSES/Valhalla-COPYING")
    shutil.copy2(args.prime_source / "COPYING", root / "LICENSES/prime_server-COPYING")
    third_party = args.valhalla_source / "third_party"
    for component in sorted(third_party.iterdir()):
        if component.is_dir():
            for license_file in sorted(component.rglob("*")):
                if license_file.is_file() and license_file.name.lower().startswith(
                        ("license", "copying", "notice")):
                    destination = (root / "LICENSES/Valhalla-third-party" /
                                   license_file.relative_to(third_party))
                    destination.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(license_file, destination)
    if not (root / "LICENSES/Valhalla-third-party/date/LICENSE.txt").is_file():
        parser.error("Valhalla vendored date notice missing")
    for name, source in EVIDENCE.items():
        shutil.copy2(repo / source, root / "evidence" / name)
    for name in SOURCES:
        source = args.sources / f"{name}.tar.zst"
        if not source.is_file():
            parser.error(f"corresponding source archive missing: {source}")
        listing = subprocess.check_output(["tar", "--zstd", "-tf", str(source)], text=True)
        names = {item.removeprefix("./") for item in listing.splitlines()}
        if SOURCE_SENTINELS[name] not in names:
            parser.error(f"source archive lacks required build input: {name}")
        shutil.copy2(source, root / "sources" / source.name)
    notice = (
        "QtMaps Linux synthetic-data candidate for review; not the real-data v1.0 release.\n"
        "QtMaps: MIT (LICENSES/QtMaps-MIT.txt). MapLibre Native Qt v3.0.0: "
        "Qt/QML bindings use the LGPL-3.0-only option; core uses BSD-2-Clause. "
        "Full license texts and upstream core third-party notices are under "
        "LICENSES/MapLibre/. Complete corresponding source archives and pinned "
        "revisions are under sources/ and manifest.json. The shared libraries "
        "remain replaceable through LD_LIBRARY_PATH, QT_PLUGIN_PATH and "
        "QML2_IMPORT_PATH as described in operator/README.md. Valhalla 3.9.1 "
        "and prime_server 0.7.2 source notices, plus Valhalla vendored "
        "component license texts, are included. Qt 5.15.18, "
        "libczmq4, libprotobuf-lite32t64, libcurl4t64, remaining system libraries and fonts "
        "are supplied by Ubuntu 26.04 packages; their notices remain under "
        "/usr/share/doc/<package>/copyright on the target. Map pixels, "
        "places and graph in this archive are generated synthetic fixtures, "
        "not OpenStreetMap or Copernicus data. The OSM URL and attribution "
        "fields in fixture manifests are validator contract sentinels. "
        "Real Hanoi data and the nationwide graph transfer privately.\n"
    )
    (root / "LICENSES/NOTICE").write_text(notice)
    revisions = {
        "maplibre_native_qt": git(args.maplibre_source, "rev-parse", "HEAD"),
        "maplibre_native_core": git(core, "rev-parse", "HEAD"),
        "valhalla": git(args.valhalla_source, "rev-parse", "HEAD"),
        "prime_server": git(args.prime_source, "rev-parse", "HEAD"),
    }
    expected_revisions = {
        "maplibre_native_qt": "d929c783737120787b43417d9ef05da88da75dfd",
        "maplibre_native_core": "0a4e5a4474b54a36ffbe331a0f058124b5a4783a",
        "valhalla": "bafb69902220615a48307d5c790fb6c943802ba4",
        "prime_server": "77e61628d78e97ce59eea6e1eeb254d1e68edcb6",
    }
    if revisions != expected_revisions:
        parser.error(f"source revisions differ from reviewed pins: {revisions}")
    manifest = {
        "kind": "synthetic-linux-release-candidate",
        "publication_status": "owner-approved-synthetic-preview; final-release-gates-open",
        "target": "ubuntu-26.04-x86_64",
        "artifact_retention_days": 7,
        "source_commit": git(repo, "rev-parse", "HEAD"),
        "qt": "5.15.18",
        "source_revisions": revisions,
        "valhalla_runtime_origin": "service-only-source-build",
        "app_sha256": digest(stage / "app/qtmaps"),
        "valhalla_service_sha256": digest(valhalla / "valhalla/bin/valhalla_service"),
        "elf_sha256": elf,
        "stage_sha256s_sha256": digest(stage / "metadata/SHA256SUMS"),
        "search_rows": 1,
        "orthography": "omitted",
        "real_data": "absent; internal owner handoff only",
        "benchmark": "separate exact-binary V1-D report; this candidate is not benchmarked",
        "review_files_sha256": {
            p.relative_to(root).as_posix(): digest(p)
            for folder in ("LICENSES", "operator", "evidence", "sources")
            for p in sorted((root / folder).rglob("*")) if p.is_file()
        },
    }
    (root / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    archive = output / "qtmaps-v1-candidate-linux-x86_64-synthetic.tar.zst"
    with subprocess.Popen(["tar", "--sort=name", "--owner=0", "--group=0",
                           "--numeric-owner", "--mtime=@" + git(repo, "show", "-s", "--format=%ct", "HEAD"),
                           "-C", str(root), "-cf", "-", "."], stdout=subprocess.PIPE) as tar:
        subprocess.run(["zstd", "-q", "-T2", "-o", str(archive)],
                       stdin=tar.stdout, check=True)
        tar.stdout.close()
        if tar.wait():
            raise SystemExit("tar failed")
    shutil.copy2(root / "manifest.json", output / "manifest.json")
    (output / "SHA256SUMS").write_text(
        f"{digest(archive)}  {archive.name}\n"
        f"{digest(output / 'manifest.json')}  manifest.json\n")
    print(archive, archive.stat().st_size, digest(archive))


if __name__ == "__main__":
    main()
