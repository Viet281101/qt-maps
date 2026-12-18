param(
    [Parameter(Mandatory = $true)] [string] $QtRoot,
    [string] $MapLibreInstall,
    [string] $OutputRoot = 'generated/windows-diagnostic',
    [string] $ValhallaSite,
    [string] $FixtureDir,
    [switch] $RunTests
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
. (Join-Path $PSScriptRoot 'windows-qt-helpers.ps1')
$layout = Resolve-QtKitLayout -QtRoot $QtRoot
$qt = $layout.QtRoot
& (Join-Path $PSScriptRoot 'windows-qt-preflight.ps1') -QtRoot $qt
if ($LASTEXITCODE -ne 0) { throw 'Qt preflight failed' }

$output = if ([IO.Path]::IsPathRooted($OutputRoot)) { $OutputRoot } else { Join-Path $repo $OutputRoot }
$build = Join-Path $output 'build'
$stage = Join-Path $output 'stage'
New-Item -ItemType Directory -Force -Path @($output, $stage) | Out-Null
$qtBin = $layout.BinDir
$env:Path = "$qtBin;$(Join-Path $qt 'bin');$env:Path"

$buildTesting = if ($RunTests) { 'ON' } else { 'OFF' }
$cmakeArgs = @('-S', $repo, '-B', $build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_PREFIX_PATH=$qt", '-DQTMAPS_MIN_QT_VERSION=5.15.18', "-DBUILD_TESTING=$buildTesting") + $layout.CMakeToolchainArgs
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw 'Windows CMake configure failed' }
$testTargets = @(
    'qtmaps_offline_package_contract_tests',
    'qtmaps_search_fts5_spike_tests',
    'qtmaps_search_tests',
    'qtmaps_perf_tests',
    'qtmaps_routing_tests',
    'qtmaps_package_readiness_tests'
)
$buildTargets = @('qtmaps')
if ($RunTests) {
    $buildTargets += $testTargets
}
& cmake --build $build --target @buildTargets --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'Windows QtMaps build failed' }

$app = Join-Path $build 'qtmaps.exe'
Copy-Item $app $stage
$windeployArgs = @('--release', '--qmldir', (Join-Path $repo 'qml'), '--dir', $stage)
if (-not (Test-Path (Join-Path $qt 'bin/libGLESv2.dll') -PathType Leaf)) { $windeployArgs += '--no-angle' }
$windeployArgs += (Join-Path $stage 'qtmaps.exe')
& (Join-Path $qtBin 'windeployqt.exe') @windeployArgs
if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed' }
foreach ($category in @('platforms', 'scenegraph')) {
    $sourcePlugins = Join-Path $qt "plugins/$category"
    if (Test-Path $sourcePlugins) {
        $destPlugins = Join-Path $stage $category
        New-Item -ItemType Directory -Force -Path $destPlugins | Out-Null
        Get-ChildItem -Path $sourcePlugins -Filter '*.dll' -File | Copy-Item -Destination $destPlugins
    }
}
if (-not (Test-Path (Join-Path $stage 'platforms/qoffscreen.dll'))) {
    throw 'Portable stage is missing the offscreen platform plugin required by CI smoke'
}
if (-not (Test-Path (Join-Path $stage 'sqldrivers/qsqlite.dll'))) {
    throw 'Portable stage is missing the SQLite driver'
}
if ($MapLibreInstall) {
    $maplibre = (Resolve-Path $MapLibreInstall).Path
    $geo = Join-Path $maplibre 'plugins/geoservices/qtgeoservices_maplibre.dll'
    $qml = Join-Path $maplibre 'qml/MapLibre/declarative_locationplugin_maplibre.dll'
    foreach ($file in @($geo, $qml, (Join-Path $maplibre 'qml/MapLibre/qmldir'))) {
        if (-not (Test-Path -Path $file -PathType Leaf)) { throw "MapLibre payload missing: $file" }
    }
    New-Item -ItemType Directory -Force -Path @((Join-Path $stage 'geoservices'), (Join-Path $stage 'qml/MapLibre')) | Out-Null
    Copy-Item (Join-Path $maplibre 'bin/*.dll') $stage
    Copy-Item (Join-Path $maplibre 'plugins/geoservices/*.dll') (Join-Path $stage 'geoservices')
    Copy-Item (Join-Path $maplibre 'qml/MapLibre/*') (Join-Path $stage 'qml/MapLibre')
}

if ($layout.IsVcpkg) {
    # windeployqt copies Qt5*.dll but skips vcpkg third-party runtime DLLs (zlib1, pcre2, icu, sqlite3, etc.).
    Get-ChildItem -Path (Join-Path $qt 'bin') -Filter '*.dll' -File | Where-Object { $_.Name -notlike 'Qt5*' } | ForEach-Object {
        $dest = Join-Path $stage $_.Name
        if (-not (Test-Path $dest)) { Copy-Item $_.FullName $dest }
    }
}
if ($ValhallaSite) {
    $valhallaSiteRoot = (Resolve-Path $ValhallaSite).Path
    $valhallaBin = Join-Path $valhallaSiteRoot 'valhalla/bin'
    $valhallaExe = Join-Path $valhallaBin 'valhalla_service.exe'
    if (-not (Test-Path -Path $valhallaExe -PathType Leaf)) {
        throw "valhalla_service.exe missing under $valhallaBin"
    }
    $valhallaDest = Join-Path $stage 'valhalla'
    New-Item -ItemType Directory -Force -Path $valhallaDest | Out-Null
    Copy-Item $valhallaExe $valhallaDest
    Get-ChildItem -Path $valhallaBin -Filter '*.dll' -File | Copy-Item -Destination $valhallaDest
    $valhallaLibs = Join-Path $valhallaSiteRoot 'pyvalhalla.libs'
    if (Test-Path $valhallaLibs) {
        Get-ChildItem -Path $valhallaLibs -Filter '*.dll' -File | Copy-Item -Destination $valhallaDest
    }
}

$env:Path = "$stage;$qtBin;$(Join-Path $qt 'bin');$env:SystemRoot\System32;$env:SystemRoot"
$env:QT_QPA_PLATFORM = 'offscreen'
$env:QT_QUICK_BACKEND = 'software'
$env:QT_PLUGIN_PATH = $stage
$env:QML2_IMPORT_PATH = Join-Path $stage 'qml'

if ($RunTests) {
    Write-Host 'Running Windows unit test suites...'
    $failedTests = @()
    foreach ($t in $testTargets) {
        $testExe = Join-Path $build "$t.exe"
        $testLog = Join-Path $output "$t.log"
        if (Test-Path $testLog) { Remove-Item $testLog }
        Write-Host "=== Running $t ==="
        & $testExe -o "$testLog,txt"
        $code = $LASTEXITCODE
        if (Test-Path $testLog) { Get-Content $testLog }
        if ($code -ne 0) {
            Write-Host ("FAILED: {0} (exit 0x{1:X8})" -f $t, $code)
            $failedTests += $t
        }
    }
    if ($failedTests.Count -gt 0) {
        throw ("Windows unit tests failed: {0}" -f ($failedTests -join ', '))
    }
}
$env:Path = "$stage;$env:SystemRoot\System32;$env:SystemRoot"

$stageExe = Join-Path $stage 'qtmaps.exe'
Invoke-BoundedSmokeProbe -Name 'version' -Executable $stageExe -ProbeArgs @('--version') -WorkingDirectory $stage -LogDirectory $output | Out-Null
Invoke-BoundedSmokeProbe -Name 'blank-probe' -Executable $stageExe -ProbeArgs @('--blank-probe', '--exit-after', '2', '--disable-instrumentation') -WorkingDirectory $stage -LogDirectory $output | Out-Null
if ($MapLibreInstall) {
    $probeLog = Invoke-BoundedSmokeProbe -Name 'maplibre-probe' -Executable $stageExe -ProbeArgs @('--maplibre-probe', '--exit-after', '3', '--disable-instrumentation') -WorkingDirectory $stage -LogDirectory $output -TimeoutMs 15000
    if ($probeLog -notmatch 'availableServiceProviders=.*maplibre') {
        throw "Deployed MapLibre plugin discovery smoke failed: $probeLog"
    }
}

if ($FixtureDir) {
    $fixture = (Resolve-Path $FixtureDir).Path
    $smokeRoot = Join-Path $output 'smoke-runtime'
    if (Test-Path $smokeRoot) { Remove-Item -Recurse -Force $smokeRoot }
    $bundleA = Join-Path $smokeRoot 'bundle-a'
    $bundleB = Join-Path $smokeRoot 'bundle-b'
    $bundleAct = Join-Path $smokeRoot 'bundle-activation'
    $graphAct = Join-Path $smokeRoot 'routing-activation'
    New-Item -ItemType Directory -Force -Path @($bundleA, $bundleB, $bundleAct, $graphAct) | Out-Null
    foreach ($b in @($bundleA, $bundleB)) {
        Copy-Item (Join-Path $fixture 'vector') (Join-Path $b 'vector') -Recurse
        Copy-Item (Join-Path $fixture 'raster') (Join-Path $b 'raster') -Recurse
        Copy-Item (Join-Path $fixture 'search') (Join-Path $b 'search') -Recurse
        $bundleContract = @{
            schema_version = 'qtmaps-local-map-search-bundle-v1'
            bundle_id = (Split-Path $b -Leaf)
            components = @{ vector = 'vector'; raster = 'raster'; search = 'search' }
            source = @{ name = 'synthetic-ci-fixture'; retrieved_on = '2026-12-09' }
            attribution = '© OpenStreetMap contributors, ODbL 1.0'
            installed_size_bytes = 0
        } | ConvertTo-Json -Depth 4
        $bundleJsonPath = Join-Path $b 'bundle.json'
        [System.IO.File]::WriteAllText($bundleJsonPath, $bundleContract, [System.Text.UTF8Encoding]::new($false))
    }
    $fixtureMeta = Get-Content -Raw (Join-Path $fixture 'fixture.json') | ConvertFrom-Json
    $routingContractPath = Join-Path $smokeRoot 'routing-graph.json'
    $routingContract = @{
        schema_version = 'qtmaps-routing-graph-activation-v1'
        graph_id = 'ci-synthetic-graph'
        graph_path = 'graph-build/tiles'
        source_pbf_sha256 = $fixtureMeta.pbf_sha256
        attribution = '© OpenStreetMap contributors, ODbL 1.0'
        installed_size_bytes = 0
    } | ConvertTo-Json -Depth 4
    # Copy tiles relative to routing-graph.json and align runtime-18002.json tile_dir with the activated graph.
    Copy-Item (Join-Path $fixture 'graph-build') (Join-Path $smokeRoot 'graph-build') -Recurse
    [System.IO.File]::WriteAllText($routingContractPath, $routingContract, [System.Text.UTF8Encoding]::new($false))
    $runtimeCfgPath = Join-Path $smokeRoot 'graph-build/runtime-18002.json'
    $runtimeCfg = Get-Content -Raw $runtimeCfgPath | ConvertFrom-Json
    $runtimeCfg.mjolnir.tile_dir = (Resolve-Path (Join-Path $smokeRoot 'graph-build/tiles')).Path
    $runtimeCfg.mjolnir | Add-Member -NotePropertyName tile_extract -NotePropertyValue '' -Force
    Write-Host ("runtime mjolnir: tile_dir={0} tile_extract='{1}'" -f $runtimeCfg.mjolnir.tile_dir, $runtimeCfg.mjolnir.tile_extract)
    [System.IO.File]::WriteAllText($runtimeCfgPath, ($runtimeCfg | ConvertTo-Json -Depth 8), [System.Text.UTF8Encoding]::new($false))

    Invoke-BoundedSmokeProbe -Name 'install-bundle-a' -Executable $stageExe -ProbeArgs @('--install-local-bundle', $bundleA, '--bundle-activation-root', $bundleAct) -WorkingDirectory $stage -LogDirectory $output | Out-Null
    Invoke-BoundedSmokeProbe -Name 'install-bundle-b' -Executable $stageExe -ProbeArgs @('--install-local-bundle', $bundleB, '--bundle-activation-root', $bundleAct) -WorkingDirectory $stage -LogDirectory $output | Out-Null
    Invoke-BoundedSmokeProbe -Name 'rollback-bundle' -Executable $stageExe -ProbeArgs @('--rollback-local-bundle', '--bundle-activation-root', $bundleAct) -WorkingDirectory $stage -LogDirectory $output | Out-Null
    Invoke-BoundedSmokeProbe -Name 'activate-graph' -Executable $stageExe -ProbeArgs @('--activate-routing-graph', $routingContractPath, '--routing-activation-root', $graphAct) -WorkingDirectory $stage -LogDirectory $output | Out-Null

    $offlineArgs = @(
        '--unit03-local-map',
        '--routing-demo',
        '--bundle-activation-root', $bundleAct,
        '--routing-activation-root', $graphAct,
        '--valhalla-config', $runtimeCfgPath,
        '--valhalla-port', '18002',
        '--exit-after', '4',
        '--disable-instrumentation'
    )
    $valhallaStageExe = Join-Path $stage 'valhalla/valhalla_service.exe'
    if (Test-Path -Path $valhallaStageExe -PathType Leaf) {
        $offlineArgs += @('--valhalla-service', $valhallaStageExe)
    }
    $offlineLog = Invoke-BoundedSmokeProbe -Name 'offline-fixture-smoke' -Executable $stageExe -ProbeArgs $offlineArgs -WorkingDirectory $stage -LogDirectory $output -TimeoutMs 25000
    if ($offlineLog -notmatch 'Runtime packages:' -or $offlineLog -match 'Active bundle is invalid' -or $offlineLog -match 'Active routing graph is invalid') {
        throw "Offline fixture startup smoke failed: $offlineLog"
    }
    if ((Test-Path -Path $valhallaStageExe -PathType Leaf) -and ($offlineLog -notmatch 'probeMode=\s*unit04-routing-valhalla' -or $offlineLog -notmatch 'selected:\s*true')) {
        throw "Valhalla routing smoke failed: $offlineLog"
    }
    if (Test-Path -Path $valhallaStageExe -PathType Leaf) {
        $routeArgs = @(
            '--unit03-local-map',
            '--routing-demo',
            '--bundle-activation-root', $bundleAct,
            '--routing-activation-root', $graphAct,
            '--valhalla-service', $valhallaStageExe,
            '--valhalla-config', $runtimeCfgPath,
            '--valhalla-port', '18002',
            '--smoke-valhalla-route',
            '--disable-instrumentation'
        )
        $routeLog = Invoke-BoundedSmokeProbe -Name 'valhalla-route-smoke' -Executable $stageExe -ProbeArgs $routeArgs -WorkingDirectory $stage -LogDirectory $output -TimeoutMs 25000
        if ($routeLog -notmatch 'selected:\s*true' -or $routeLog -notmatch 'Valhalla route applied:' -or $routeLog -notmatch 'QTMAPS_VALHALLA_SMOKE_ROUTE_OK') {
            throw "Valhalla live route smoke failed: $routeLog"
        }
    }
}

$archive = Join-Path $output 'qtmaps-windows-diagnostic-qt51518.zip'
if (Test-Path $archive) { Remove-Item $archive }
Write-Host "Creating diagnostic ZIP: $archive"
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($stage, $archive)
Get-FileHash -Algorithm SHA256 $archive | Format-List
Write-Host "Diagnostic ZIP: $archive"
