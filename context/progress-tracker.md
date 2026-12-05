# Progress Tracker

This file is the concise operational snapshot. Detailed implementation evidence
remains in the cited pull requests and Git history; generated data and raw
benchmark artifacts remain ignored.

## Current phase

- Units 03--08 are merged. Qt 5.15.18 is the production baseline; Qt 5.15.13
  is comparison-only.
- Unit 09 merged in PR #62. Unit 10's licensed Sentinel-2 layer merged in
  PR #63; final direct-i915 orthography observation passed and #15 closed on
  2026-12-03.
- Unit 11 (#64) is merged on the current `main` as `5436b2d` (PR #66): its
  readiness controller validates vector, raster, search, and orthography
  packages off the UI thread; shows a compact settings/readiness panel; and
  persists the Vietnamese/English preference. Local Release tests passed
  24/24 on 2026-11-17. Issue #64 is closed; both issue and PR are `Done`
  in Project #6, verified on 2026-11-18.
- Unit 14A/14C/14B merged in PRs #73/#78/#80; #71/#74/#75/#77/#79 are `Done`.
  PR #83 repaired the soak regression. Linux `v1.0` was tagged at
  `bafea54` on 2026-12-03 after exact-main CI, the reference matrix and soak,
  and offline real-data VM acceptance. See [#81](https://github.com/Viet281101/qt-maps/issues/81).
- The active GitHub milestone is `Post-demo stabilization` with no due date.
- [PR #53](https://github.com/Viet281101/qt-maps/pull/53) merged as `15d198a`
  on 2026-11-15 and closed #16. Project #6 records both items as `Done`.
- The management-demo vertical slice is accepted: #9 and #1 are closed and
  `Done` on Project #6. #15 (licensed orthography, `In Progress`, P1) has its
  integration merged in PR #63. #58 (offline SQLite FTS5 search
  spike, P1) is closed and `Done` on Project #6.

## Completed product baseline

- Local Hanoi vector and validated raster packages render through the MapLibre
  and loopback boundaries. The app keeps one readable app-owned OSM attribution
  pill, retains route/puck/map items across layer switches, and rejects
  incompatible raster/vector packages.
- Local Valhalla routing with fixture fallback and simulated navigation provide
  endpoint entry, route geometry, maneuvers, re-routing, bounded camera follow,
  and explicit simulation labels. The navigation banner owns the active replay
  instruction; nationwide routing acceptance remains open.
- Local Hanoi OSM search uses a validated SQLite FTS5 package with debounced
  states and A/B endpoint actions. A visibly labelled fixture is used when the
  package is unavailable; wider coverage and remote geocoding remain deferred.
- The local-only `qtmaps_visual_review` harness captures production QML in
  vector and forced-raster modes at 900x580, 1366x768, and 1920x1080. Its
  latest #53 review drives the actual search input and verifies the popover,
  connection pill, route, and navigation framing do not overlap.

## Original baseline requirements: acceptance status

The first management-demo slice and clean Linux delivery are complete. The
remaining gates distinguish real nationwide routing from fixture-backed or
simulated presentation.

1. **Local map delivery and offline proof — completed in Unit 14A.** A clean
   Ubuntu 26.04 VM passed real Hanoi vector/raster/orthography/search, route,
   restart and rollback offline. Coverage remains bounded; see its VM report.
2. **Real nationwide car routing.** Build and retain evidence for a Valhalla
   graph from the approved uncropped Geofabrik Vietnam PBF, including input
   hash, tool/version configuration, graph-build duration, and peak RAM. Wire
   arbitrary two-point requests in the application to that graph and verify
   routes that exercise national and provincial roads. The acceptance evidence
   must show route geometry and maneuvers from the routing engine, explicit
   failure/degraded states, and must not rely on a route fixture.
3. **Navigation from a real route.** Feed a successful real routing response
   into the existing selected-route replay so the guidance view, camera follow,
   rotation, maneuver progression, and re-route presentation are validated
   end to end. Keep the position source explicitly labelled as simulated until
   real GNSS/GPS support is separately approved; it must not be represented as
   live turn-by-turn navigation.
4. **Reference-laptop performance evidence.** After the i915 benchmark freeze
   is lifted, run the locked Release scenarios against the real local packages
   and nationwide routing graph. Publish FPS/frame-time, process-tree PSS/RSS,
   CPU, duration, viewport, data package, and network mode; compare them with
   the approved thresholds. Functional visual review is not a substitute for
   this benchmark.

## Current verified evidence

- PR #59 closed the QSQLITE FTS5 spike (#58); Release tests passed 19/19.
- The #61 fixture-only package builder validates Hanoi bounds and PBF provenance,
  emits a checksummed FTS5 SQLite package under the 20 MiB cap, and passed the
  isolated Release review with 20/20 tests.
- `make QT_EXPECTED_VERSION=5.15.18 review` passed for PR #53: formatting,
  isolated Release build, and 17/17 tests.
- Direct-GPU visual captures completed on the Intel HD 520 for the supported
  viewports and vector/raster states. This is functional-layout evidence, not
  a performance benchmark.
- Qt 5.15.18 requirements preflight passes; Qt 5.15.13 is comparison-only.

## Units 09–10 — Search and orthography

- Unit 09 merged in [PR #62](https://github.com/Viet281101/qt-maps/pull/62).
  The bounded Hanoi SQLite FTS5 package contains 9,094 named OSM records.
  Its checksum, attribution and integration evidence are in that PR.
- Unit 10 merged in [PR #63](https://github.com/Viet281101/qt-maps/pull/63).
  The local Sentinel-2 L2A package has 226 complete Hanoi z12–z15 tiles,
  weighs 14,700,544 bytes and records source SHA-256
  `e2de4c393374dd82b059dd69be14cb16e696cc1ef7d59418bf19d5d896f75232`.
  Final direct-i915 observation passed and closed #15 on 2026-12-03.

## Unit 11 — Offline readiness and application preferences (completed)
- PR #66 is represented by `5436b2d` on the local `main`; the controller
  validates required and optional packages asynchronously, reports actionable
  readiness, and persists Vietnamese/English preferences.
- The controller maintains timeout-safe worker ownership, probes SQLite FTS5
  read-only after manifest validation, and distinguishes fixture fallback,
  unavailable orthography, and missing raster.
- Release tests passed 24/24 on 2026-11-17. The functional QML review captured
  vector, raster, orthography, and route/navigation states at all supported
  viewports; the final single-blue route remained readable over both light maps
  and imagery. This is functional evidence, not a performance benchmark.
- Detailed implementation and review evidence remains in PR #66 and
  `context/feature-specs/unit-11-offline-package-readiness-plan.md`; issue #64
  and PR #66 are closed/merged and both are `Done` in Project #6, verified
  on 2026-11-17.

## Next delivery plan

- **Completed baseline:** Implementation for Units 09–14 is merged. Unit 14A real-data clean VM
  evidence is in `docs/rehearsal/unit-14a-7480-vm-results.md`; Unit 14C Linux
  CI passed 24/24 non-benchmark tests and networkless synthetic fixture smoke
  in [run #45760887328](https://github.com/Viet281101/qt-maps/actions/runs/45760887328).
  [#86](https://github.com/Viet281101/qt-maps/issues/86) and draft
  [PR #87](https://github.com/Viet281101/qt-maps/pull/87) track Unit 14B Windows
  CI in the Post-demo milestone and Project #6 (P2, After Demo, In Progress); native
  build, deployment, and target behavior are not yet verified.
  The Linux process sampler was isolated with an explicit Windows-unavailable
  boundary; Linux Release passed 25/25 and Linux CI passed. Windows run
  #47337380205 built pinned vcpkg Qt 5.15.18 and passed MSVC/module preflight,
  then failed cloning MapLibre's Wagyu fixtures at the Windows path limit.
  CI now uses Git long paths and a shorter MapLibre root; the ZIP will also be
  extracted, hash-checked and smoked on a separate clean Windows runner.
  Rerun #47354510151 (2026-12-04) cleared the clone and cached the Qt kit, then
  failed at MapLibre core compile step 344/413: `mbtiles_file_source.cpp` cannot
  open `QtZlib/zlib.h` (MSVC C1083; the source-built Qt kit lacks the bundled
  zlib headers). Uncommitted fix in `tools/ci/windows-maplibre-build.ps1`: a
  `QtZlib/zlib.h` shim forwarding to vcpkg's `zlib.h`, plus `/DEFAULTLIB:zlib.lib`.
  The fix and clean-runner extraction smoke job are queued for rerun on
  GitHub Actions and remain **unverified** until CI passes. No Windows EXE/ZIP exists yet.
  Activation also needs a Windows pointer format (`QFile::link` needs `.lnk`);
  native performance still requires platform metrics and thresholds.
  Unit 12/13 activation evidence: [PR #67](https://github.com/Viet281101/qt-maps/pull/67)
  and [PR #70](https://github.com/Viet281101/qt-maps/pull/70).
  #15 and Unit 14 issues #71/#74/#75/#77/#79 are closed and `Done`.
- **Now — V1-A:** The 2026-11-26 preflight verified the uncropped PBF SHA-256
  `4e5243c3116dc089a298f4cd7218e1257adf4b48355e42936360df5ce3200d43`,
  Valhalla native 3.9.1, about 10 GiB available RAM and 102 GiB free disk.
  The two-worker Valhalla 3.9.1 build finished in 6:01.84, peak RSS 4,242,968
  KiB, producing 734 graph tiles (1,164,439,264 bytes). Four frozen routes
  returned real geometry and maneuvers; a supplemental Thu Dau Mot–Di An route
  returned ĐT.743A and an out-of-coverage request returned an explicit error.
  App activation remains to verify. See
  `docs/routing/v1-a-national-graph-20261126.md`. Generated data remains outside
  Git. The Qt 5.15.18 Release suite passed 25/25 after provisioned map/runtime
  paths were linked into the isolated worktree. PR #82 carries V1-A
  implementation and the remaining release gates.
- **V1-B functional review completed:** Unit 12 activated the nationwide graph and Unit 13
  selected it through a private runtime config changing only `mjolnir.tile_dir`.
  The Release app's Valhalla child returned a real 7,294 m route with 14
  maneuvers. An opt-in Qt Test parsed a real Hue–Da Nang response, checked
  replay/maneuver progression, simulated deviation, replacement route and
  arrival. The regular Release suite passed 25/25. See
  `docs/routing/v1-b-real-route-replay-20261126.md`. Direct-rendering
  functional captures at supported viewports show route, camera rotation,
  simulated puck and banner from a real Valhalla route; the banner now labels
  the simulated position. Further GUI captures show Valhalla re-route and
  arrival. The long Hue–Da Nang replay passed at the controller boundary;
  Hanoi was used for GUI review within detailed map coverage. This is not
  benchmark evidence.
- **V1-C verified:** The owner approved the synthetic candidate NOTICE,
  LGPL-3.0/source bundle and seven-day retention. Exact-main CI
  [run 47013028632](https://github.com/Viet281101/qt-maps/actions/runs/47013028632)
  passed build, 25 tests, offline archive smoke and upload. Its source commit
  and hashes passed; real data remained outside public artifacts. The private
  archive with that exact app/runtime passed offline container and clean Dell
  7480 VM real-route GUI/replay/re-route/arrival checks, then direct owner
  transfer with receiving hashes. The PR #83 CI candidate also passed archive
  smoke; exact-main review after the fix remains. See the
  [handoff](../docs/packaging/v1-c-internal-handoff-20261202.md) and
  [notice inventory](../docs/packaging/v1-c-runtime-notice-inventory.md).
- **Now — release identity:** CMake declares 1.0.0, and the Linux operator
  runbook records the approved synthetic preview and direct private handoff.
- **V1-D/V1-E performance repair:** The [V1-D report](../docs/benchmarks/v1-d-reference-5480-20261129.md)
  records an earlier passing matrix/soak. Exact-main `73898ebe` passed 30/30
  matrix runs and direct-i915 orthography, but two 30-minute soaks missed only
  locked 1% low FPS (19.619, 19.764 vs 20.0). The owner required remediation.
  PR #83 replaces three GUI-thread full sorts per second with exact-rank
  `nth_element`; a 108,000-frame triplet fell from 25.583 to 3.977 ms. The
  repaired local Release app passed a 30-minute offline soak (12/12 thresholds,
  1% low 34.531, summary SHA `8998bd84926460e0cdbc3d5eec3a54f23e6312f243bb3fb8a71312d39b0d0d1c`).
  The PR #83 CI app passed 30/30 locked matrix runs (82/82 thresholds, summary
  SHA `f4227fec57e478fb82adcbaed33ff5ab0d7939f22e637364628bcd218d237ab5`).
  The final `bafea54` CI artifact passed 25 tests and offline smoke.
  The reference run passed 82/82 matrix checks and all 12 soak checks.
  Exact criteria, estimates and dependencies: [#81](https://github.com/Viet281101/qt-maps/issues/81),
  merged [PR #82](https://github.com/Viet281101/qt-maps/pull/82) and
  [PR #83](https://github.com/Viet281101/qt-maps/pull/83), and the
  [v1.0 completion plan](feature-specs/v1-linux-release-completion-plan.md).

## Risks and decisions requiring the owner

1. The owner lifted the i915 benchmark/soak freeze for V1-D on 2026-11-28.
   Latitude 5480 remains the v1.0 reference; GPU configuration changes still
   require separate evidence and review.
2. Orthography is now provisioned from an owner-supplied local Sentinel-2 L2A
   scene. Credentials and raw source data remain outside Git; nationwide or
   higher-resolution coverage still needs a separate decision.
3. Offline Hanoi search is integrated with bounded coverage; any broader data
   coverage or package expansion requires a separate decision.
4. The national graph build fits this host. The owner approved a public
   synthetic runtime preview with seven-day retention and internal real-data
   handoff to the owner only. The owner approved the synthetic candidate's
   runtime notices and source on 2026-12-02. Final acceptance is in #81.

## Post-v1.0 startup refactor

- On `codex/refactor-startup-cli` from `bafea54`, moved CLI registration and
  startup package path precedence into `app/StartupOptions`. Startup services,
  preflight, package validation, and QML wiring retain their existing entry points.
- Short-lived package activation, rollback, and internal startup helper commands
  now live in `app/StartupCommands`; the existing command tests cover them.
- The executable smoke test covers explicit override, absent orthography,
  invalid bundle handling, and cancellation of a stalled metadata read.
- Both Qt 5.15.18 Release builds passed 25/25 tests. Help, version, and CLI
  errors matched, and the expanded smoke passed against both binaries.
- The maneuver list and its scroll indicator now live in `ManeuverList.qml`.
  The route panel retains endpoint entry and navigation controls; the QML
  review exercises the same object names and compact viewport behavior.
- The final `4173912` Release executable passed the Latitude 5480 matrix:
  30/30 runs and 82/82 locked checks; summary SHA-256
  `035dfd8c9729206cfbe58e5c645f9f0ce919184cf904fd8ba74fe70c9b8a87c8`.
  Its 1,800-second offline replay passed 12/12 checks: 1% low 21.128 FPS,
  average 40.485 FPS and tree PSS average 327.245 MiB; summary SHA-256
  `3de93f7b56b22426302abbabbba8e1398f7b46f66eba963823464ed6f7b2f7e5`.
- The remaining render and Valhalla process code was audited. The render change
  is confined to the maneuver list; `MapCanvas` provider lifecycle and the
  tested `ValhallaServiceManager` state machine require no further changes
  for this maintenance pass. New behavior changes need separately scoped work.
- Offline bundle/routing activation and rollback replace symlink pointers
  atomically under a directory lock; dangling links cannot redirect writes,
  and regular-file pointer entries are rejected before mutation.
- Both loopback tile servers reject completed HTTP requests above 8192 bytes.
  Tests cover dangling/non-pointer entries and oversized requests: 25/25 pass.
- Commit `d5bc5f1` passed the Latitude 5480 real-data matrix: 30/30 runs,
  82/82 locked checks, 2/2 sampler checks; summary SHA-256
  `f911f12bd84bd7df418ac324b23b3d604be17e64e21c91ad4555cb07e7900d0a`.
  The 1,800-second offline soak passed 12/12 plus 2/2 sampler checks: average
  41.174 FPS, 1% low 21.009 FPS, frame p95 34.532 ms, PSS 330.781 MiB;
  summary SHA-256 `2604ee305252ccdd33f98dfe619472d36f7439008947367a15c6b19d1c5bac59`.
  Both used the approved Valhalla shared-cache 128 MiB config and port 18012.
- [PR #85](https://github.com/Viet281101/qt-maps/pull/85) tracks
  [#84](https://github.com/Viet281101/qt-maps/issues/84) in milestone
  `Post-demo stabilization`; both are `In Progress / P1 / After Demo` in Project #6.

## Working rules

- Before each code commit, run `make QT_EXPECTED_VERSION=5.15.18 test`; run
  `make QT_EXPECTED_VERSION=5.15.18 review` before review-ready handoff.
- Use Qt 5 CMake APIs with CMake/Ninja. Do not use Qt 6 APIs, force-push,
  rewrite pushed history, push directly to `main`, or commit generated data,
  build trees, raw benchmarks, credentials, or user-owned files.
- Each PR uses its canonical Issue, active milestone, Project #6, matching
  Priority/Demo Phase, assignment to `Viet281101`, and live-state verification
  after GitHub mutations.
- `tools/run-demo.sh --print-env` selects the approved Qt 5.15.18 payload. The
  explicit `maplibre-qt51518` rebuild remains owner-authorized work only.
