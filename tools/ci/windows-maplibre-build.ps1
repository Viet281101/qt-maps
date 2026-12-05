param(
    [Parameter(Mandatory = $true)] [string] $QtRoot,
    [string] $OutputRoot = 'generated/windows-maplibre'
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$qt = (Resolve-Path $QtRoot).Path
& (Join-Path $PSScriptRoot 'windows-qt-preflight.ps1') -QtRoot $qt

$output = if ([IO.Path]::IsPathRooted($OutputRoot)) { $OutputRoot } else { Join-Path $repo $OutputRoot }
$source = Join-Path $output 'source'
$build = Join-Path $output 'build'
$install = Join-Path $output 'install'
New-Item -ItemType Directory -Force -Path $output | Out-Null
if (-not (Test-Path (Join-Path $source '.git'))) {
    # The pinned Wagyu submodule contains deep fixture names that exceed Git for
    # Windows' default path limit. This runner-only setting reaches nested clones.
    & git config --global core.longpaths true
    if ($LASTEXITCODE -ne 0) { throw 'Cannot enable Git long paths for MapLibre clone' }
    & git clone --recurse-submodules --shallow-submodules --depth 1 --branch v3.0.0 https://github.com/maplibre/maplibre-native-qt.git $source
    if ($LASTEXITCODE -ne 0) { throw 'MapLibre source clone failed' }
}
$expected = 'd929c783737120787b43417d9ef05da88da75dfd'
$actual = (& git -C $source rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or $actual -ne $expected) {
    throw "MapLibre source commit mismatch: $actual"
}
$coreExpected = '0a4e5a4474b54a36ffbe331a0f058124b5a4783a'
$coreActual = (& git -C (Join-Path $source 'vendor/maplibre-native') rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or $coreActual -ne $coreExpected) {
    throw "MapLibre core submodule mismatch: $coreActual"
}
$qtBin = if ($env:QTMAPS_VCPKG_ROOT) { Join-Path $qt 'tools/qt5/bin' } else { Join-Path $qt 'bin' }
$env:Path = "$qtBin;$(Join-Path $qt 'bin');$env:Path"
$cmakeArgs = @('-S', $source, '-B', $build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_PREFIX_PATH=$qt", '-DQT_VERSION_MAJOR=5', '-DMLN_QT_WITH_WIDGETS=OFF', "-DCMAKE_INSTALL_PREFIX=$install")
if ($env:QTMAPS_VCPKG_ROOT) {
    $cmakeArgs += "-DCMAKE_TOOLCHAIN_FILE=$(Join-Path $env:QTMAPS_VCPKG_ROOT 'scripts/buildsystems/vcpkg.cmake')"
    $cmakeArgs += '-DVCPKG_TARGET_TRIPLET=x64-windows'
    $cmakeArgs += "-DVCPKG_INSTALLED_DIR=$(Split-Path $qt -Parent)"
}
if ($env:QTMAPS_VCPKG_ROOT) {
    # vcpkg Qt links the system zlib and ships no QtZlib/zlib.h, but MapLibre's
    # Windows+Qt sources include <QtZlib/zlib.h>. Forward that name to vcpkg's
    # zlib header and link its import library explicitly.
    $zlibHeader = Join-Path $qt 'include/zlib.h'
    if (-not (Test-Path -Path $zlibHeader -PathType Leaf)) { throw "vcpkg zlib header is missing: $zlibHeader" }
    $zlibLib = Get-ChildItem -Path (Join-Path $qt 'lib') -Filter '*.lib' | Where-Object { $_.Name -match '^(zlib.*|z)\.lib$' -and $_.Name -notmatch 'd\.lib$' } | Select-Object -First 1
    if (-not $zlibLib) {
        $zLibs = (Get-ChildItem -Path (Join-Path $qt 'lib') -Filter '*z*.lib' | Select-Object -ExpandProperty Name) -join ', '
        throw "vcpkg zlib import lib is missing under $(Join-Path $qt 'lib') (found *z*.lib: $zLibs)"
    }
    $shim = Join-Path $output 'qtzlib-shim'
    New-Item -ItemType Directory -Force -Path (Join-Path $shim 'QtZlib') | Out-Null
    Set-Content -Path (Join-Path $shim 'QtZlib/zlib.h') -Value '#include <zlib.h>' -Encoding ascii
    # Environment flags are appended to CMake's defaults (/EHsc etc.), unlike -DCMAKE_CXX_FLAGS.
    $env:CXXFLAGS = "/I`"$shim`" /I`"$(Join-Path $qt 'include')`""
    $env:LDFLAGS = "/LIBPATH:`"$(Join-Path $qt 'lib')`" /DEFAULTLIB:$($zlibLib.Name)"
}
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw 'MapLibre Windows CMake configure failed; check Qt 5.15.18 private development headers' }
& cmake --build $build --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'MapLibre Windows build failed' }
& cmake --install $build
if ($LASTEXITCODE -ne 0) { throw 'MapLibre Windows install failed' }

$core = Join-Path $install 'bin/QMapLibre.dll'
$location = Join-Path $install 'bin/QMapLibreLocation.dll'
$geoPlugin = Join-Path $install 'plugins/geoservices/qtgeoservices_maplibre.dll'
$qmlPlugin = Join-Path $install 'qml/MapLibre/declarative_locationplugin_maplibre.dll'
foreach ($file in @($core, $location, $geoPlugin, $qmlPlugin, (Join-Path $install 'qml/MapLibre/qmldir'))) {
    if (-not (Test-Path -Path $file -PathType Leaf)) { throw "MapLibre installation is incomplete: $file" }
}
Write-Host "MapLibre v3.0.0 built against Qt 5.15.18: $install"
