# V1-C service-only internal candidate — 2026-11-29

**Status:** exact local archive passed offline Ubuntu 26.04 container checks
and a clean Ubuntu 26.04.1 Desktop VM on the owner's Dell Latitude 7480,
including GUI arrival and real Valhalla re-route. Complete runtime notice
mapping remains open. This is an internal real-data review candidate, not
v1.0.

## Immutable candidate

| Item | Recorded value |
| --- | --- |
| Archive | `qtmaps-v1-candidate-internal-linux-x86_64.tar.zst` |
| Size | 515,333,486 bytes |
| SHA-256 | `05e54644f3f4095b7b8de31d90be84078a3efc2326c8f690b6a2cc1a99bbe0b0` |
| Manifest source commit | `ef6bbcbe9cf49141f58ecf11434f5ecec4b2db4d` |
| Measured QtMaps Release executable | `116bc596f426f94963ee9c7afa2e9d88bcc0bd6c9490d2b9743a26d7f4c58511` |
| Valhalla service | `74328cb7de04f9b1f04375391d10af867092b1762d92fdc1376c868c102e7705` |
| Stage manifest | `bc45d136d597b9e947069c1379e7b35eca83863c00e0567ddbd94289ebaaee9e` |

The local ignored archive is under
`generated/v1-c-service-only-candidate-20261129-port18002/` in the main
workspace. Its adjacent `SHA256SUMS` passed. The 1,037-file stage carries the
same graph and local Hanoi data as the earlier wheel candidate. Its Valhalla
runtime contains only `valhalla_service` and `libprime_server.so.0`; the
original wheel and its `librttopo`/SpatiaLite libraries are absent. The
service reads the 128 MiB shared-cache policy on local port 18002. Source
`COPYING` files for Valhalla and prime_server accompany the archive.

## Offline container proof

The exact archive was mounted read-only into an Ubuntu 26.04 GUI container
with `--network none`, all capabilities dropped and a 6 GiB limit. The
container checked the outer hash, manifest and review-file hashes, all 1,037
stage hashes, installer/rollback, 9,094 real FTS5 rows, national graph and
two Valhalla routes: Hanoi–Hai Phong 126.714 km/33 maneuvers and Thu Dau Mot–Di
An 17.905 km/18 maneuvers. The installed Qt Quick app selected the active
graph, rendered the map and applied a real 7,294 m/14-maneuver route. Visual
inspection of the 1440×900 screenshot showed the blue route, guidance and
OSM attribution. Its SHA-256 is
`304373c6443fb078997605b742a061dff489927d3325af8ef6ea6335bf6c9f05`.

A second process of the **exact installed executable** ran the 60-second
offline `navigation_replay` scenario. It started simulated navigation,
requested an off-route Valhalla route, received 6,491 m/14 maneuvers, and
reported `reroute_finished success=true` with 118 ms latency and final
`result success=true`. The container used llvmpipe, so its FPS is a
functional smoke observation, not the V1-D reference benchmark. The raw
ignored logs and screenshot are under
`generated/v1-c-service-only-final-gui-replay-r3-20261129/` in the main
workspace.

## Clean Dell 7480 VM proof

The owner reopened the Dell 7480 on 2026-11-29. A separate 60 GiB qcow2 was
converted from the existing Unit 14A **provisioned** snapshot, leaving the
earlier candidate VM intact. QEMU/KVM used two vCPU, 6 GiB RAM, no NIC and
no GPU passthrough. The Ubuntu 26.04.1 guest reported kernel
`7.0.0-30-generic`, glibc 2.43, Qt 5.15.18 and loopback only, with no IPv4
or IPv6 default route. The exact 515,333,486-byte archive moved by direct
SSH on the owner's LAN to the Dell, without a public upload. Its adjacent
`SHA256SUMS` passed on the Dell host and again in the guest over 9p. The
guest verified the source commit, measured app hash and all 1,037 stage
files, then installed into a new destination. The installer activated bundle
`vietnam-v1-candidate` and graph `vietnam-national-valhalla391`, checked
9,094 FTS5 rows and rollback, and preserved the app/service hashes above.

The service-only binary initially had one unresolved guest library:
`libprotobuf-lite.so.32`. The clean VM lacked Ubuntu 26.04's
`libprotobuf-lite32t64`, in addition to `libczmq4` and its four missing
dependencies. Six exact Ubuntu 26.04 `.deb` files were verified and installed
with networking absent. `libczmq4` was 4.2.1-3build1 and
`libprotobuf-lite32t64` was 3.21.12-15ubuntu1.1; `ldd` then had no `not
found` entry. The archive's embedded operator notes list only `libczmq4`;
the tracked [source runbook](linux-v1-internal-candidate.md) now lists both
prerequisites. A future publishable archive must include that correction.

The installed GUI selected the national graph, rendered a real 7,294 m,
523.659 s, 14-maneuver Hanoi route with OSM attribution, and displayed a
labelled simulated-position navigation session. At 4×, maneuver text and
camera progressed; the UI then showed `0 m`, arrival and route completion.
Raster fallback and local Sentinel 10 m orthography both rendered with the
route overlay; the Sentinel view showed its Hanoi/z15 boundary and
Copernicus attribution. `Hoan Kiem` returned local OSM places including
Hoàn Kiếm. After a graceful close, no Valhalla service remained; relaunch
selected the same national graph and applied the same real route.

A 60-second offline benchmark-mode `navigation_replay` of the **installed
archive executable** also succeeded in the guest. It requested an off-route
Valhalla route and received 6,493 m/14 maneuvers in 318 ms;
`reroute_finished success=true` and final `result success=true` were logged.
The VM used llvmpipe, so its 5.67 FPS is not reference performance evidence;
the Latitude 5480 V1-D report remains the reference. The VM shut down
cleanly, `qemu-img check` found no errors, and all 41 owner-local evidence
files passed their `SHA256SUMS` manifest, whose SHA-256 is
`87b40ff98fe3f8ec6ecbe13865ac2df83681d4121748e860ff1aece9aa3f0dc4`.
The owner-local evidence is under
`/home/viet-anh/QtMaps-v1c-20261129/evidence/`; selected ignored local
copies are under `generated/v1-c-dell-7480-service-only-20261129/` in the
main workspace. The route, arrival, orthography, search and restart PNG
hashes are respectively `e7a21913`, `ae1755d6`, `340e440e`, `108e701f`
and `fed056b0` (SHA-256 prefixes). No screenshots were committed.

## Release gate

The owner permits a public runtime preview but real data/graph stay local
for direct handoff only. The clean target functional gate is passed for this
exact archive. Public binary upload and v1.0 tagging remain gated by exact
binary-to-notice mapping, including MapLibre's chosen license path and its
missing third-party notice file, then a final release review. No archive or
screenshot was uploaded publicly.
