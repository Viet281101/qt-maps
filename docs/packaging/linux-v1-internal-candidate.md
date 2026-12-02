# Internal real-data candidate operator notes

This archive is for owner-approved internal review on Ubuntu 26.04 x86-64.
It contains real Hanoi map/search/orthography data and the nationwide Vietnam
routing graph; it must not be uploaded to public CI or a public release.
Keep it on the local machine and hand it directly to the project owner only.
Verify the archive SHA-256 against the adjacent `SHA256SUMS` at handoff; do
not copy it to a shared drive or remote artifact service.
The position source remains simulated. The owner-designated Latitude 5480
benchmark and soak passed for the current PR binary, as recorded under
`evidence/v1-d-reference-benchmark.md`. This archive is not v1.0: runtime
notices and exact-archive clean-target review remain release gates.

Verify the adjacent `SHA256SUMS` before extraction. Read `manifest.json` and
`LICENSES/NOTICE`, then extract to a filesystem with enough space for both the
archive and an installed copy. With networking disabled, run
`bash install.sh install STAGE DEST` using the extracted `stage/` directory.
The installer verifies staged hashes and activates the map/search bundle and
the separate graph. On a suitable display, run `bash install.sh run DEST` and
verify vector, raster, permitted orthography, local search, a real route,
simulated replay, re-route and arrival. Retain the candidate manifest and
smoke result with the exact source commit. The Ubuntu 26.04 container smoke
checks the data and service path but does not replace GUI or performance proof.

The service-only Valhalla build requires Ubuntu 26.04's `libczmq4`,
`libprotobuf-lite32t64` and `libcurl4t64` system packages in addition to the existing
Qt/MapLibre prerequisites. Check `ldd` on the installed service before
launch; a missing dependency is a target prerequisite failure, not a route
failure. The container smoke image includes these packages. Their notices
are supplied by the target under `/usr/share/doc/<package>/copyright`.

Full VM and nationwide evidence is copied under `evidence/`. License texts
and owner-reviewed notices are under `LICENSES/`; four complete corresponding
source snapshots are under `sources/`. Reconstruct MapLibre Qt by unpacking
`maplibre-native-qt.tar.zst` and then unpacking
`maplibre-native-core.tar.zst` under `vendor/maplibre-native/`. Unpack the
Valhalla and prime_server snapshots as sibling source trees and build them
with the CI Dockerfile at the manifest's source commit. The dynamic library
paths in `install.sh run` permit a local ABI-compatible replacement in a
copied installation after updating its staged checksums. The real-data
archive remains restricted to direct owner handoff.
