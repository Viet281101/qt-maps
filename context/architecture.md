# Architecture Context

## Decision Status Vocabulary

- **Committed**: explicitly required or approved and safe to implement against.
- **Proposed**: a current direction that still requires owner approval or implementation evidence.
- **Spike required**: feasibility must be established before committing to the choice.

## Stack

| Layer | Technology | Status | Role |
| --- | --- | --- | --- |
| Platform | Linux desktop | Committed | Development and target platform |
| Windows trial | Windows 11 x86-64 | Proposed; owner authorized CI artifact work after v1.0 | Portable build and smoke target; native display and company policy remain unverified |
| UI/runtime | Qt 5.15.18, QML, Qt Quick | Committed baseline; Qt 5.15.13 retained for comparison only | Application lifecycle and user interface |
| Language | C++ with C++14 as the proposed project level | Qt/C++ committed; language level proposed | Native application and service integration |
| Build system | CMake with Ninja | Committed; Release path validated in accepted unit 01 environment scope | Primary configure/generate/build path; exact commands are recorded in `progress-tracker.md` and `code-standards.md` |
| Raster map | Locally rendered PNG MBTiles over the existing MapLibre/loopback boundary | Committed for Unit 07C | Bounded recovery layer generated from the approved Geofabrik-derived vector package; no public tile service |
| Vector map | Dynamically linked MapLibre Native Qt v3.0.0 on Qt 5.15.18 | Committed baseline | Local vector rendering, camera behavior, and navigation presentation |
| Map source data | Approved local Geofabrik Vietnam OSM PBF | Committed for bounded Hanoi Unit 03 package | Input for the local map pipeline |
| Vector pipeline | Planetiler v0.10.2 to versioned MBTiles package | Committed for Unit 03 | Generate bounded Hanoi vector tiles and manifest |
| Tile access | In-process `TileSource`; loopback HTTP plus `QSqlDatabase` on a worker thread | Committed for Unit 03 | Serve validated MBTiles/resources on a random `127.0.0.1` port |
| Routing | Valhalla child process | Committed and verified in Unit 04 | Offline route and maneuvers behind a fixture-compatible route contract |
| Search | SQLite FTS5 index | Committed for bounded Hanoi Unit 09 | Local place search with labelled fixture fallback |
| Position simulation | QtPositioning selected-route replay | Committed for Unit 05 D1-D3 | Simulated GPS progress, guidance, and camera following over the current route |
| Performance | completed-map-frame metrics plus Linux `/proc` process-tree CSV loggers | Unit 02 implemented aggregate v3; Unit 06 detailed sampling approved | Capture FPS/frame time plus per-process and tree PSS, RSS, threads, and dual-normalized CPU |

No engine or library marked Proposed or Spike required becomes committed merely by appearing in this table.

## System Boundaries

- `app/` — application entry point, startup/shutdown coordination, and top-level dependency wiring.
- `qml/` — QML screens, overlays, controls, and the theme singleton; no blocking I/O or routing work.
- `src/diagnostics/` — retained camera and fixed-route probe controllers; never part of the production map library.
- `src/core/` — shared domain types, configuration, error types, and lifecycle abstractions.
- `src/map/` — map-engine adapters, layer selection, tile access, and map-facing models.
- `src/routing/` — routing process client, request/response translation, route models, and polyline decoding.
- `src/search/` — offline index access and search models.
- `src/perf/` — frame metrics, process-tree sampling, CSV output, and benchmark metadata.
- `tools/data-pipeline/` — reproducible commands and scripts that transform source datasets; generated data does not belong in source control.
- `tools/visual-review/` — local-only GPU visual-review executable; it drives the
  existing production QML/controllers and captures its own `QQuickWindow` to
  ignored PNG evidence. It opens no listener and is not a product runtime path.
- `tests/` — Qt Test and Qt Quick Test suites and their fixtures.
- `docs/benchmarks/` — reference hardware and benchmark procedure/result templates.
- `docs/reports/` — weekly report templates and completed reports.
- `context/` — product, architecture, standards, workflow, specs, and current project state.

These directories describe intended ownership. Application-code directories are created only when their implementation unit begins.

## Storage Model

- **MBTiles**: ignored immutable vector-tile containers live at
  `data/packages/hanoi-<yyyymmdd>-v3-r*/`; the v3 package includes a checksummed
  manifest, the five-layer bounded schema, and style/glyph/sprite resources
  plus an ignored `current` pointer. Older or incompatible packages are
  intentionally rejected rather than silently downgraded.
- **Product style source**: `resources/map/hanoi-style.json` is the canonical
  source-controlled template. The package pipeline validates and canonicalizes
  its local URL token deterministically; the synthetic vector fixture neither
  defines nor emits the product style.
- **Raster MBTiles**: ignored immutable `data/raster-packages/hanoi-raster-<yyyymmdd>-v3-r*/` packages contain locally rendered PNG tiles plus a checksummed manifest. The runtime binds raster to the exact active vector manifest SHA-256 and data version as well as the map-package schema, style contract/revision, source PBF checksum, bounds, and zoom range; incompatible packages are rejected and regenerated with the matching vector package.
- **Routing graph**: generated Valhalla graph tiles, versioned by source extract and build configuration outside Git. The V1-D reference runtime uses a separate, hashed Valhalla config with a 128 MiB shared LRU tile cache; changing cache policy must preserve the frozen V1-A route results and repeat the locked benchmark gates. The graph tiles and private runtime config remain outside Git.
- **Place-search database**: ignored, versioned Hanoi SQLite/FTS5 packages under `data/search-packages/`, with provenance, attribution and checksums; opened read-only after validation. Broader coverage remains unapproved.
- **Orthography files or tiles**: bounded by the agreed region, zoom range, license, and attribution requirements.
- **Local package delivery**: an operator-provisioned, versioned bundle outside
  Git contains the compatible vector/raster pair, search package, and any
  permitted orthography package. The application imports it explicitly through
  a staged integrity check and atomically activates it while retaining one
  previous valid bundle for rollback. The routing graph is a separately
  provisioned and activated artifact because its coverage, size, and lifecycle
  differ. Unit 13 resolves activated runtime paths with
  CLI overrides and selects the graph using an ignored app-owned copy of the
  approved loopback-only Valhalla configuration; its source stays untouched.
  V1-C may stage a service-only Valhalla runtime built without data tools;
  graph-building tools and the pyvalhalla wheel stay on the build host. The
  installed stage must include the service's required prime_server library,
  exact source notices, dependency closure and integrity hashes. The archive
  launcher exposes the staged Valhalla library directory through the child
  process environment; system libraries remain Ubuntu 26.04 prerequisites.
  The staged runtime config preserves the measured cache policy but selects
  the app's default 18002 loopback port; the reference benchmark used 18012.
  The bundle resolver snapshots and validates metadata; existing component
  consumers validate their own data, keeping optional failures independent.
  Cancellable, independent local helpers resolve bundle/vector and routing
  metadata while a startup window remains responsive; fixture-only routing
  skips graph resolution. Readiness consumes the isolated routing result and
  never repeats graph I/O on its general package worker. Vector tile-source startup
  uses a bounded event loop; a worker stuck in I/O is detached and cleaned up
  if it returns, rather than blocking the UI or being forcibly terminated.
  There is no runtime downloader,
  automatic update, or public hosting
  path; each import records source/provenance, license/attribution, checksums,
  required disk space, and compatibility metadata.
- **Disk cache**: bounded cache for fetched or decoded tiles; limits and invalidation policy must be measured and documented before commitment.
- **Configuration and logs**: user-writable configuration, operational logs, and benchmark CSV files stored outside packaged read-only assets.

Large generated datasets, caches, routing graphs, and third-party artifacts must not be committed to Git.

## Services and Process Model

- Unit 03 vector tiles are served by an in-process `TileSource` implementation. Its loopback HTTP server and SQLite connection live on a dedicated worker thread; the interface preserves a future QProcess-backed implementation boundary.
- Unit 07C keeps vector mode as the default and creates the raster worker, SQLite
  connection, and raster renderer only on the first manual raster request or
  automatic vector-start failure. Raster uses Qt Location's OSM custom-host path
  against loopback, with no prefetch or disk cache: 8 MiB server encoded LRU,
  8 MiB compressed-memory cache, 16 MiB decoded-texture cache, and 32 MiB
  reserved for the mandatory visible-tile working set at the supported maximum
  1920x1080 viewport. Because Qt Location treats `Map.plugin` as write-once,
  each layer switch destroys the map surface and its mode-owned provider before
  constructing the other renderer; returning to vector also stops the raster
  worker so vector/raster caches do not accumulate. Driver/GPU allocations are
  not governed by the Qt cache API and are checked by process PSS/RSS pan/zoom
  and ten-cycle layer-switch evidence instead of being claimed as byte-capped.
- QtMaps owns the lifecycle of any later routing or external tile-server child process through `QProcess`.
- Unit 04 runs the native `valhalla_service` executable shipped inside the
  ignored, checksum-pinned `pyvalhalla` virtualenv as a direct `QProcess`
  child. The service receives an explicit generated config, uses at most two
  workers, and listens only on a configured `127.0.0.1` port. A bounded
  asynchronous `/status` probe controls readiness; shutdown first sends the
  service's graceful interrupt signal. An application-level asynchronous
  shutdown coordinator waits for the stopped signal, applies a forced kill
  after two seconds if needed, and only then allows the application to exit.
  On Linux, the `QProcess` child sets `PR_SET_PDEATHSIG` to `SIGTERM` before
  exec so an ungraceful parent death cannot orphan Valhalla.
- The routing client uses asynchronous `QNetworkAccessManager` requests to the
  loopback service, requests `auto` costing, kilometre units, and `vi-VN`
  directions, then normalizes the response into the backend-independent route
  contract. QML never owns network replies or child-process state.
- Unit 05 keeps the Unit 03 fixed navigation benchmark controller unchanged and
  adds a routing-owned selected-route replay controller. It interpolates the
  current `Route` asynchronously on a precise timer, exposes only presentation
  state to QML, and drives camera follow/heading/tilt without blocking the UI
  thread. Replay position uses a monotonic elapsed-time anchor; speed changes
  and pauses establish a new anchor. Route source labels remain visible during
  replay. Endpoint changes or a new route request invalidate the old route.
- D4 uses a simulated position offset and measures its nearest distance to the
  selected polyline. A deviation strictly greater than 40 m invalidates replay
  and requests Valhalla from that position to the existing destination. The
  existing reply cancellation/generation guard owns request replacement; only
  a successful reroute replaces the selected route and resumes replay. Failure
  is visible without a fixture fallback and leaves the last valid route
  available for retry. This does not claim live GPS or draggable-marker support.
- Child services start only when required, expose readiness/failure state, and shut down when the application exits.
- Startup must use bounded timeouts and actionable errors; it must never wait indefinitely on the UI thread.
- Routing, tile I/O, search, process monitoring, and service output parsing must not block the UI thread.
- Service endpoints default to loopback-only access unless a later requirement explicitly changes this boundary.
- Thread and worker counts must be configurable and conservatively limited for the two-core/four-thread reference CPU.
- Performance totals include the main process and every child service started by it. In-process tile-service work is naturally included in the app process.
- Unit 02 performance collection uses bounded GUI-thread frame counters plus a dedicated worker thread for `/proc` process-tree traversal, parsing, directory creation, and CSV writes. On Linux the worker reads the root's task children recursively and falls back to full `/proc` enumeration if that interface is unavailable. `PerformanceMonitor` owns the worker, requests cancellation, flushes output, and performs a bounded shutdown.
- Unit 06 preserves aggregate `qtmaps-perf-v3` and adds a separate detailed
  process CSV. Fast CPU/RSS/thread sampling defaults to 500 ms; slower PSS
  sampling reads `smaps_rollup` every 2,000 ms and degrades visibly when it is
  unavailable. PSS is the primary RAM report, RSS remains accompanying
  evidence, and PID plus process start time identifies samples across PID reuse.
- CPU records both Linux process-style percentage (`100% = one logical CPU`)
  and machine-normalized percentage (`100% = all detected logical CPUs`). The
  reference i5-6300U has two physical cores and four logical CPUs.

## Invariants

1. Production configuration targets Qt 5.15.18 and dynamically linked MapLibre Native Qt v3.0.0. Qt 5.15.13 remains an explicit comparison configuration and must not constrain new production behavior unless the owner reverses the baseline decision.
2. The UI thread must never perform blocking routing, network, database, filesystem, or child-process waits.
3. The agreed demo must operate fully offline after its required datasets have been provisioned.
4. Only Release builds may produce performance results presented as project benchmarks.
5. In-memory tile and decoded-resource caches must have explicit, testable bounds.
6. The application must own and cleanly terminate the child services it starts.
7. Generated data, vendor internals, and third-party artifacts are not hand-edited as application source.
8. Architecture entries retain their decision status until evidence is recorded and the project owner approves a change.
9. The application remains on the Qt 5 CMake integration (`find_package(Qt5 ...)`, `CMAKE_AUTOMOC`/`CMAKE_AUTORCC`, `qt5_add_resources`, and `add_executable`). The default minimum is Qt 5.15.13. Qt 6-only APIs still require a separate reviewed migration decision.
10. QtMaps must not download raster or vector tiles from `tile.openstreetmap.org` or any other public tile server, including small test downloads. Real map tiles must come from the project data pipeline based on an owner-approved Geofabrik PBF, Planetiler configuration, and localhost tile service. Unit 01 may use only clearly labeled, locally generated diagnostic tiles that contain no geographic map data; unit 01b may generate a bounded real-data spike only after its explicit download/tool approval gate.
11. Raster fallback packages must match the exact active vector manifest SHA-256 and data version, runtime map-package schema and style contract/revision, retain `© OpenStreetMap contributors, ODbL` attribution, and remain outside Git. A mismatch is a visible error, never a silent downgrade.

## Environment Provisioning Decisions

- Provision Qt 5.13.2 `gcc_64` with `aqtinstall` under `~/Qt`; this method, version, architecture, and destination were selected by the project owner.
- Before installing Qt, run `aqt list-qt linux desktop --modules 5.13.2 gcc_64`, present the module list to the owner, and wait for explicit installation approval.
- Qt Quick, QtLocation, QtPositioning, and the `osm`/`mapboxgl` geoservice plugins were inspected and loaded in unit 01. This confirms the installed environment and bounded provider/raster probes, not production vector feasibility.
- After installation, use `ldd` to identify missing system libraries rather than assuming the archive is self-contained.
- Qt 5.13.2 compatibility with OpenSSL 1.1 versus the host's OpenSSL 3 remains a spike question for online HTTPS. Offline localhost HTTP does not require TLS, so this risk does not by itself block the offline path.
- Ninja and ccache were installed manually by the owner. Later system-package changes require an explicit package list, dry-run impact review, and owner approval before authentication or installation.
- Qt 5.15.13 plus dynamically linked MapLibre Native Qt v3.0.0 was an earlier application baseline approved on 2026-10-24. Qt 5.15.18 is now the production baseline and Qt 5.15.13 is comparison-only. Ubuntu does not package Qt 5 Location private headers, so the successful v3.0.0 build uses a verified Qt 5.15.18 source-header overlay under ignored `generated/`; it does not modify `/usr` beyond the approved apt packages.

## Current Environment Baseline

- Linux development machine: Dell Latitude 5480, Intel Core i5-6300U, 16 GiB RAM, and 512 GB NVMe SSD.
- GCC/G++ 13.3.0, CMake 3.28.3, and GNU Make 4.3 are available.
- Package-managed `/usr/bin/qmake` currently selects Qt 5.15.18; the project still selects each Qt kit by absolute qmake path or `CMAKE_PREFIX_PATH` rather than relying on `PATH`. Clang is not required. Owner-installed Ninja 1.11.1 and ccache 4.9.1 are available on `PATH`.
- Intel HD Graphics 520 (Skylake GT2), Mesa 25.2.8, direct rendering enabled, and OpenGL up to 4.6.
- System Qt 5.15.18 is the production application baseline. Qt 5.15.13 is retained only for the explicit comparison configuration, and Qt 5.13.2 under `/home/viet/Qt/5.13.2/gcc_64` remains a historical comparison kit. Select every non-default kit with an explicit `CMAKE_PREFIX_PATH`, use an isolated build directory for it, and never modify global `PATH`.
