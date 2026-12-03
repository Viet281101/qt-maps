# V1-C internal real-data handoff — 2026-12-02

The refreshed Ubuntu 26.04 x86-64 archive remains local and was transferred
directly over SSH to the owner's Dell Latitude 7480. It was not uploaded to
GitHub, CI, a release or a shared artifact service. The owner-designated
directory is `/home/viet-anh/QtMaps-v1c-20261202-final-review/`; its archive
and adjacent `manifest.json` both passed `sha256sum -c SHA256SUMS` on the
receiving machine. The archive is 823,789,934 bytes, SHA-256
`1b8bd81477184d8736d877d0200715a0452c1ce4e1087154dc858b81c9e0ac36`.

This archive adds MapLibre core's missing third-party notice, Valhalla
vendored component license texts, four complete source snapshots and the
corrected `libczmq4`, `libprotobuf-lite32t64` and `libcurl4t64` system
prerequisites. Its manifest records 40 notice/source file hashes. The
1,037-file stage SHA256SUMS hash remains
`bc45d136d597b9e947069c1379e7b35eca83863c00e0567ddbd94289ebaaee9e`,
exactly matching the stage that passed the clean Dell VM GUI, navigation,
arrival and re-route checks on 2026-11-29. The app SHA-256 remains
`116bc596f426f94963ee9c7afa2e9d88bcc0bd6c9490d2b9743a26d7f4c58511`;
the service SHA-256 remains
`74328cb7de04f9b1f04375391d10af867092b1762d92fdc1376c868c102e7705`.
The clean GUI run was not repeated because its executable, runtime, graph
and data stage are byte-identical. The outer archive's new notices, sources
and runbook were checked separately.

The exact archive passed local Ubuntu 26.04 `--network none` container
verification of outer hashes, inner manifest and all notice/source hashes,
stage hashes, install/rollback, FTS5 with 9,094 rows, startup restart and
two real nationwide routes: Hà Nội–Hải Phòng 126.714 km/33 maneuvers and
Thủ Dầu Một–Dĩ An 17.905 km/18 maneuvers. The ignored local smoke log is
`generated/v1-release-plan-worktree/generated/v1c-internal-candidate-final-review-r2-smoke.log`.

The manifest source commit is the earlier packaging-worktree head
`8baac5a29e841ef00aa2a24061398487729d1fe6`, while the manifest records
the exact measured app hash above. This is an internal review/handoff
archive, not the final CI-built release artifact. A later executable or
service change still requires affected V1-D measurements and clean-target
checks before tagging v1.0. The public CI candidate contains only generated
synthetic data and is tracked separately.
