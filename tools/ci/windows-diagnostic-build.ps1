param(
    [Parameter(Mandatory = $true)] [string] $QtRoot,
    [string] $MapLibreInstall,
    [string] $OutputRoot = 'generated/windows-diagnostic'
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$qt = (Resolve-Path $QtRoot).Path
& (Join-Path $PSScriptRoot 'windows-qt-preflight.ps1') -QtRoot $qt
if ($LASTEXITCODE -ne 0) { throw 'Qt preflight failed' }

$output = if ([IO.Path]::IsPathRooted($OutputRoot)) { $OutputRoot } else { Join-Path $repo $OutputRoot }
$build = Join-Path $output 'build'
$stage = Join-Path $output 'stage'
New-Item -ItemType Directory -Force -Path @($output, $stage) | Out-Null
$qtBin = if ($env:QTMAPS_VCPKG_ROOT) { Join-Path $qt 'tools/qt5/bin' } else { Join-Path $qt 'bin' }
$env:Path = "$qtBin;$(Join-Path $qt 'bin');$env:Path"

$cmakeArgs = @('-S', $repo, '-B', $build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_PREFIX_PATH=$qt", '-DQTMAPS_MIN_QT_VERSION=5.15.18', '-DBUILD_TESTING=OFF')
if ($env:QTMAPS_VCPKG_ROOT) {
    $cmakeArgs += "-DCMAKE_TOOLCHAIN_FILE=$(Join-Path $env:QTMAPS_VCPKG_ROOT 'scripts/buildsystems/vcpkg.cmake')"
    $cmakeArgs += '-DVCPKG_TARGET_TRIPLET=x64-windows'
    $cmakeArgs += "-DVCPKG_INSTALLED_DIR=$(Split-Path $qt -Parent)"
}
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

if ($env:QTMAPS_VCPKG_ROOT) {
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
function Invoke-SmokeProbe([string]$Name, [string[]]$ProbeArgs) {
    Write-Host "Running $Name smoke..."
    $pOut = Join-Path $output "$Name.stdout.log"
    $pErr = Join-Path $output "$Name.stderr.log"
    $proc = Start-Process -FilePath (Join-Path $stage 'qtmaps.exe') -ArgumentList $ProbeArgs -PassThru -RedirectStandardOutput $pOut -RedirectStandardError $pErr
    if (-not $proc.WaitForExit(20000)) {
        $proc.Kill()
        $log = (Get-Content -Raw $pOut -ErrorAction SilentlyContinue) + (Get-Content -Raw $pErr -ErrorAction SilentlyContinue)
        throw "Deployed EXE $Name smoke timed out after 20s: $log"
    }
    $log = (Get-Content -Raw $pOut -ErrorAction SilentlyContinue) + (Get-Content -Raw $pErr -ErrorAction SilentlyContinue)
    if ($proc.ExitCode -ne 0) { throw "Deployed EXE $Name smoke failed (exit $($proc.ExitCode)): $log" }
    Write-Host "$Name smoke passed"
}
Invoke-SmokeProbe 'version' @('--version')
Invoke-SmokeProbe 'blank-probe' @('--blank-probe', '--exit-after', '2', '--disable-instrumentation')
if ($MapLibreInstall) {
    $probeOut = Join-Path $output 'maplibre-probe.stdout.log'
    $probeErr = Join-Path $output 'maplibre-probe.stderr.log'
    $probe = Start-Process -FilePath (Join-Path $stage 'qtmaps.exe') -ArgumentList @('--maplibre-probe', '--exit-after', '3', '--disable-instrumentation') -PassThru -RedirectStandardOutput $probeOut -RedirectStandardError $probeErr
    if (-not $probe.WaitForExit(15000)) {
        $probe.Kill()
        throw 'Deployed MapLibre plugin discovery smoke timed out'
    }
    $probeLog = (Get-Content -Raw $probeOut) + (Get-Content -Raw $probeErr)
    if ($probe.ExitCode -ne 0 -or $probeLog -notmatch 'availableServiceProviders=.*maplibre') {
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
