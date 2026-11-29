# V1-C service-only internal candidate — 2026-11-29

**Status:** exact local archive passed offline Ubuntu 26.04 container checks,
including Qt Quick GUI navigation replay and a real Valhalla re-route. The
clean Dell 7480 Desktop VM check and complete runtime notice mapping are
separate gates. This is an internal real-data review candidate, not v1.0.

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

## Release gate

The owner permits a public runtime preview but real data/graph stay local
for direct handoff only. Public binary upload and v1.0 tagging remain gated
by exact binary-to-notice mapping, including MapLibre's chosen license path,
and the clean target check. No archive or screenshot was uploaded.
