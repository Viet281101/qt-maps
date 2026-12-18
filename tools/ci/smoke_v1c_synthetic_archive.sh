#!/usr/bin/env bash
set -euo pipefail

archive="${1:?archive path required}"
checksums="${2:?SHA256SUMS path required}"
[[ "$(getconf GNU_LIBC_VERSION)" == 'glibc 2.43' ]] || {
    echo 'Unit 14C: Ubuntu 26.04/glibc 2.43 userland required' >&2
    exit 1
}
[[ -z "$(ip -4 route show default)" && -z "$(ip -6 route show default)" ]] || {
    echo 'Unit 14C: smoke container has a default route' >&2
    exit 1
}
printf 'OS: '; . /etc/os-release; echo "$PRETTY_NAME"
printf 'Network: '; ip -br addr
printf 'Routes: '; ip -4 route; ip -6 route
cd /input
sha256sum -c "$checksums"
mkdir -p /proof/archive
tar --no-same-owner --zstd -xf "$archive" -C /proof/archive
cd /proof/archive
test -f manifest.json
python3 - <<'PY'
import json
import hashlib
from pathlib import Path
o = json.load(open('manifest.json'))
assert o['kind'] == 'synthetic-linux-release-candidate', o
assert o['target'] == 'ubuntu-26.04-x86_64', o
assert o['search_rows'] == 1, o
assert len(o['source_commit']) == 40, o
assert o['publication_status'] == 'owner-approved-synthetic-preview; final-release-gates-open', o
assert o['artifact_retention_days'] == 7, o
assert o['valhalla_runtime_origin'] == 'service-only-source-build', o
assert o['real_data'] == 'absent; internal owner handoff only', o
for name, expected in o['review_files_sha256'].items():
    assert name.startswith(('LICENSES/', 'operator/', 'evidence/', 'sources/')), name
    assert hashlib.sha256(Path(name).read_bytes()).hexdigest() == expected, name
assert len(o['source_revisions']) == 4, o
assert hashlib.sha256(Path('stage/app/qtmaps').read_bytes()).hexdigest() == o['app_sha256']
assert hashlib.sha256(Path('stage/metadata/SHA256SUMS').read_bytes()).hexdigest() == o['stage_sha256s_sha256']
assert hashlib.sha256(Path('stage/runtime/valhalla/valhalla/bin/valhalla_service').read_bytes()).hexdigest() == o['valhalla_service_sha256']
actual_elf = {p.relative_to('stage').as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
              for p in Path('stage').rglob('*') if p.is_file() and p.open('rb').read(4) == b'\x7fELF'}
assert actual_elf == o['elf_sha256'], 'ELF inventory differs from reviewed manifest'
print('Artifact scope:', o['kind'], o['target'])
PY
test -f LICENSES/NOTICE
test -f LICENSES/QtMaps-MIT.txt
test -f LICENSES/MapLibre/MapLibre-core-third-party-notices.md
test -f LICENSES/MapLibre/LGPL-3.0-only.txt
test -f LICENSES/Valhalla-COPYING
test -f LICENSES/prime_server-COPYING
test -f LICENSES/Valhalla-third-party/date/LICENSE.txt
test -f LICENSES/Valhalla-third-party/tz/LICENSE
test -f stage/metadata/SHA256SUMS
cd stage
sha256sum -c metadata/SHA256SUMS >/dev/null
export LD_LIBRARY_PATH="$PWD/runtime/maplibre/lib:$PWD/runtime/valhalla/pyvalhalla.libs"
for elf in app/qtmaps runtime/maplibre/lib/libQMapLibre.so.3.0.0 \
    runtime/maplibre/plugins/geoservices/libqtgeoservices_maplibre.so \
    runtime/valhalla/valhalla/bin/valhalla_service; do
    output="$(ldd "$elf" 2>&1)"
    if grep -Eq 'not found|version .* not found' <<< "$output"; then
        printf 'Unresolved dependencies for %s:\n%s\n' "$elf" "$output" >&2
        exit 1
    fi
done
printf 'ELF dependency closure: app, MapLibre plugin and service resolved\n'

bash ../install.sh install "$PWD" /proof/installed
test -f /proof/installed/metadata/startup.json
python3 - <<'PY'
import json
import sqlite3
from pathlib import Path
root = Path('/proof/installed')
o = json.loads((root / 'metadata/startup.json').read_text())
assert o['bundleValid'] and o['vectorOk'], o
assert not o.get('orthography'), o
assert not (root / 'metadata/rollback-smoke/failure/current').exists()
database = root / 'data/bundle/search/places.sqlite'
with sqlite3.connect(f'file:{database}?mode=ro', uri=True) as search:
    hit = search.execute(
        'SELECT p.source_id FROM places_fts f JOIN places p ON p.id = f.rowid '
        'WHERE places_fts MATCH ?', ('Synthetic',)).fetchone()
assert hit == ('synthetic-1',), hit
print('Activation, FTS5 MATCH, optional orthography absence and controlled failure: passed')
PY

export QT_QPA_PLATFORM=offscreen
export QT_PLUGIN_PATH="/proof/installed/runtime/maplibre/plugins:/usr/lib/x86_64-linux-gnu/qt5/plugins"
export QML2_IMPORT_PATH="/proof/installed/runtime/maplibre/qml:/usr/lib/x86_64-linux-gnu/qt5/qml"
/proof/installed/app/qtmaps --internal-resolve-startup \
    --bundle-activation-root /proof/installed/activation/bundle \
    --routing-activation-root /proof/installed/activation/routing \
    > /proof/restart.json
python3 - <<'PY'
import json
o = json.load(open('/proof/restart.json'))
assert o['bundleValid'] and o['vectorOk'], o
print('Restart resolution: passed')
PY

python3 - <<'PY'
import json
from pathlib import Path
src = Path('/proof/installed/generated/unit-04/valhalla/valhalla.json')
o = json.loads(src.read_text())
o['mjolnir']['tile_dir'] = '/proof/installed/data/graph/tiles'
Path('/proof/route-config.json').write_text(json.dumps(o))
PY
/proof/installed/runtime/valhalla/valhalla/bin/valhalla_service \
    /proof/route-config.json route \
    '{"locations":[{"lat":21.025,"lon":105.845},{"lat":21.025,"lon":105.855}],"costing":"auto"}' \
    > /proof/route.json
python3 - <<'PY'
import json
o = json.load(open('/proof/route.json'))['trip']
assert o['summary']['length'] > 0
assert len(o['legs'][0]['maneuvers']) > 0
print('Synthetic graph route and maneuvers: passed')
PY

(
    cd /proof/installed
    export LD_LIBRARY_PATH="/proof/installed/runtime/maplibre/lib:/proof/installed/runtime/valhalla/pyvalhalla.libs"
    export QT_QUICK_BACKEND=software
    ./app/qtmaps --unit03-local-map --routing-demo \
        --bundle-activation-root /proof/installed/activation/bundle \
        --routing-activation-root /proof/installed/activation/routing \
        --valhalla-service /proof/installed/runtime/valhalla/valhalla/bin/valhalla_service \
        --valhalla-port 18002 \
        --smoke-valhalla-route \
        --disable-instrumentation
) > /proof/qtmaps-route-smoke.log 2>&1 || {
    cat /proof/qtmaps-route-smoke.log >&2
    exit 1
}
grep -q 'selected: true' /proof/qtmaps-route-smoke.log || {
    cat /proof/qtmaps-route-smoke.log >&2
    echo 'Missing selected: true in installed app routing smoke log' >&2
    exit 1
}
grep -q 'Valhalla route applied:' /proof/qtmaps-route-smoke.log || {
    cat /proof/qtmaps-route-smoke.log >&2
    echo 'Missing Valhalla route applied in installed app routing smoke log' >&2
    exit 1
}
grep -q 'QTMAPS_VALHALLA_SMOKE_ROUTE_OK' /proof/qtmaps-route-smoke.log || {
    cat /proof/qtmaps-route-smoke.log >&2
    echo 'Missing QTMAPS_VALHALLA_SMOKE_ROUTE_OK in installed app routing smoke log' >&2
    exit 1
}
echo 'Installed app offline Valhalla routing smoke: passed'
echo 'Unit 14C offline software smoke: passed; no GUI/GPU or performance claim'
