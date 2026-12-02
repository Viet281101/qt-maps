# V1-C synthetic release candidate rehearsal — 2026-12-02

The new CI recipe packages a service-only Valhalla runtime, source snapshots,
exact notices, a manifest and checksums into an Ubuntu 26.04 x86-64 archive.
The generated map pixels, place and graph are synthetic. The real Hanoi and
nationwide data remain local for direct owner handoff.

## Local rehearsal

The ignored local rehearsal archive is
`generated/v1-release-plan-worktree/generated/v1c-local-candidate-r7/qtmaps-v1-candidate-linux-x86_64-synthetic.tar.zst`.
Its SHA-256 is
`9da14b2d22618ada5f29f4738c5b6c8495f4656fad0c6ddb6f1bec08cc8fba46`
and size is 316,516,595 bytes. The stage has 302 hashed files and 11 ELF
paths; its only Valhalla runtime files are `valhalla_service` and
`libprime_server.so.0`. Four source archives contain the pinned MapLibre Qt,
MapLibre core, Valhalla and prime_server sources, including build submodules.
The archive includes MapLibre core's `LICENSE.mbgl-core.md`, absent from the
earlier internal candidate, and the selected LGPL-3.0 license text.

With `--network none` and `--cap-drop ALL`, a clean Ubuntu 26.04.1 container
verified the outer archive and manifest hashes, notice and source hashes,
stage hashes, 11-file ELF inventory, dependency resolution, installer,
bundle/graph activation, FTS5 search, controlled rollback, restart and a
route with maneuvers on the synthetic graph. The first run found missing
`libcurl.so.4`; `libcurl4t64` is now named in the target package list and
the final rehearsal passed. Its local log is
`generated/v1-release-plan-worktree/generated/v1c-local-candidate-r7-smoke.log`.

This is a packaging rehearsal using the already measured V1-D application
binary (`116bc596f426f94963ee9c7afa2e9d88bcc0bd6c9490d2b9743a26d7f4c58511`),
not a CI-built final candidate. The local manifest's source commit is the
packaging worktree head and does not identify that older executable build.
Hosted CI must build and smoke its own exact executable and archive before
V1-C can pass. The pinned Docker recipe built Valhalla from the source tree
with required submodules locally in 807.8 seconds. Its service and prime_server
SHA-256 values matched the previously tested prototype exactly:
`74328cb7de04f9b1f04375391d10af867092b1762d92fdc1376c868c102e7705`
and `9e3ae67e78d6f24e5fa9003cf77fc2311a013258053420c0be8db584758ba3f1`.
The passing archive also copies Valhalla's vendored component license files.
The public packager rejected the real-data stage before creating an output
directory in a separate privacy guard check.

The owner confirmed review and approval of the NOTICE, LGPL-3.0 choice and
corresponding source on 2026-12-02. The workflow now uploads only the
synthetic candidate, manifest and checksums for seven days after its offline
smoke passes. V1-E remains open, including an exact final-binary benchmark
comparison and clean-target review after the final CI build.
