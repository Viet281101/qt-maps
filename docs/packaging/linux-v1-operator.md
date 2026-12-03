# Linux v1.0 operator handoff

Target: Ubuntu 26.04 x86-64, Qt 5.15.18. The CI archive contains a
**synthetic fixture** for offline packaging checks; it cannot establish
nationwide or GUI acceptance. Keep the real OSM/Sentinel packages and graph
local, with direct handoff to the owner only.

The owner approved the synthetic candidate's NOTICE, LGPL-3.0 choice,
corresponding source and public runtime preview on 2026-12-02. CI uploads the
synthetic archive, manifest and checksums for seven days under GitHub's
default artifact limits, only after its offline smoke passes. The package
includes the selected notices and four pinned source snapshots. This
approval excludes real map/search/imagery and routing graph data.

For the CI fixture, verify the adjacent `SHA256SUMS`, extract the archive, read
`manifest.json` and `LICENSES/NOTICE`, then use `install.sh install STAGE DEST`
on a clean Ubuntu 26.04 target with networking disabled. The installer checks
the staged hashes, activates bundle and graph pointers, and rejects invalid
inputs. The CI job exercises this inside a `--network none` container and
checks restart, FTS5 search, ELF closure and a synthetic Valhalla route.

A real-data handoff additionally needs direct delivery to the owner and
checksum verification. The refreshed internal archive and receiving-machine
hash check are recorded in `docs/packaging/v1-c-internal-handoff-20261202.md`.
The real-data offline GUI, navigation, arrival, search, orthography, restart
and re-route proof on the Dell 7480 is in
`docs/packaging/v1-c-service-only-candidate-20261129.md`. The nationwide
graph and navigation evidence is in
`docs/routing/v1-a-national-graph-20261126.md` and
`docs/routing/v1-b-real-route-replay-20261126.md`. The Latitude 5480 reference
matrix, 30-minute soak and i915 orthography observation are in
`docs/benchmarks/v1-d-reference-5480-20261129.md`. Reconcile these results
with the final CI-built app and service hashes before tagging v1.0.

Known product limits: Hanoi-bounded detailed map/search/orthography, simulated
position rather than live GNSS, and Linux-only v1.0. A missing optional
orthography package must be shown as unavailable. No Windows binary is part
of this handoff.
