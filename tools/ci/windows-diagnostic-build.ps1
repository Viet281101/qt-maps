param(
    [Parameter(Mandatory = $true)] [string] $QtRoot,
    [string] $MapLibreInstall,
    [string] $OutputRoot = 'generated/windows-diagnostic'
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

$cmakeArgs = @('-S', $repo, '-B', $build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_PREFIX_PATH=$qt", '-DQTMAPS_MIN_QT_VERSION=5.15.18', '-DBUILD_TESTING=OFF') + $layout.CMakeToolchainArgs
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw 'Windows CMake configure failed' }
& cmake --build $build --target qtmaps --parallel 2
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
$env:Path = "$stage;$env:SystemRoot\System32;$env:SystemRoot"
$env:QT_QPA_PLATFORM = 'offscreen'
$env:QT_QUICK_BACKEND = 'software'
$env:QT_PLUGIN_PATH = $stage
$env:QML2_IMPORT_PATH = Join-Path $stage 'qml'
$stageExe = Join-Path $stage 'qtmaps.exe'
Invoke-BoundedSmokeProbe -Name 'version' -Executable $stageExe -ProbeArgs @('--version') -WorkingDirectory $stage -LogDirectory $output | Out-Null
Invoke-BoundedSmokeProbe -Name 'blank-probe' -Executable $stageExe -ProbeArgs @('--blank-probe', '--exit-after', '2', '--disable-instrumentation') -WorkingDirectory $stage -LogDirectory $output | Out-Null
if ($MapLibreInstall) {
    $probeLog = Invoke-BoundedSmokeProbe -Name 'maplibre-probe' -Executable $stageExe -ProbeArgs @('--maplibre-probe', '--exit-after', '3', '--disable-instrumentation') -WorkingDirectory $stage -LogDirectory $output -TimeoutMs 15000
    if ($probeLog -notmatch 'availableServiceProviders=.*maplibre') {
        throw "Deployed MapLibre plugin discovery smoke failed: $probeLog"
    }
}

$archive = Join-Path $output 'qtmaps-windows-diagnostic-qt51518.zip'
if (Test-Path $archive) { Remove-Item $archive }
Write-Host "Creating diagnostic ZIP: $archive"
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($stage, $archive)
Get-FileHash -Algorithm SHA256 $archive | Format-List
Write-Host "Diagnostic ZIP: $archive"
