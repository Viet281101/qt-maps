# Ubuntu 26.04 synthetic release candidate

This archive contains a generated, tiny map/search/graph fixture. It is an
offline installation check, not proof of nationwide map coverage or GUI/GPU
performance. The protected Hanoi data and nationwide routing graph are kept
locally and handed directly to the owner. The position source is simulated.

Check the adjacent `SHA256SUMS` before extraction. Read `manifest.json` and
`LICENSES/NOTICE`. On Ubuntu 26.04 x86-64, install the Qt 5.15.18 runtime,
Qt Location/QML plugins, Noto fonts, `libczmq4`, `libprotobuf-lite32t64`,
`libcurl4t64` and
their package dependencies from trusted system packages. Their installed
copyright files are under `/usr/share/doc/<package>/copyright`. The release
build uses dynamically linked libraries, so no Qt runtime is copied into the
archive. Offline smoke requires these packages to be provisioned first.

Disable outbound networking, extract the archive, and run
`bash install.sh install STAGE DEST` with the extracted `stage/` directory.
The installer verifies all staged hashes, activates the synthetic map and
graph, and writes startup metadata. Run `bash install.sh run DEST` on a
display to examine the synthetic route and simulated guidance. This fixture
omits orthography; do not treat it as real Hanoi or nationwide evidence.

## Shared-library replacement and corresponding source

`sources/` holds exact pinned, complete source snapshots for MapLibre Native
Qt, its MapLibre Native core submodule, Valhalla and prime_server. The source
revisions and archive hashes are in `manifest.json`. MapLibre Native Qt is
built using the repository's `make maplibre-qt51518` target with the pinned
Qt 5.15.18 private-header overlay; the build invocation and configuration
are in `.github/workflows/unit14c-linux.yml` and `Makefile` at
`manifest.json`'s `source_commit`. The `tools/ci/v1c-service-runtime.Dockerfile`
at that commit records the Valhalla/prime_server build flags and Ubuntu 26.04
build dependencies. No project patches to those source snapshots are applied.
To reconstruct the MapLibre tree, unpack `maplibre-native-qt.tar.zst`, create
its `vendor/maplibre-native/` directory and unpack
`maplibre-native-core.tar.zst` there. Keep the included nested vendor sources.
For the service build, unpack `prime_server.tar.zst` and `valhalla.tar.zst`
as sibling `prime_server/` and `valhalla/` directories in a Docker context,
then run the tracked Dockerfile against that context. The exact Qt private
header tarball URL and SHA-256 are in the CI workflow.

The launcher deliberately chooses shared libraries through
`LD_LIBRARY_PATH`, `QT_PLUGIN_PATH` and `QML2_IMPORT_PATH` for the launched
process. An ABI-compatible locally rebuilt MapLibre library or plugin can be
substituted in a copied installation under `runtime/maplibre/{lib,plugins,qml}`;
the service and prime_server can be replaced under `runtime/valhalla/`.
Update the copied stage's `metadata/SHA256SUMS` after a local replacement,
then launch with the same environment shown by `bash install.sh run DEST`.
These checksums protect transfer integrity, not a lock against modified
libraries. Keep all copyright and license notices with the modified copy.

The source archive is a review candidate. Final release requires the exact
binary and notice review, clean target evidence, and the V1-E gate.
