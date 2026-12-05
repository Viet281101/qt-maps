param(
    [Parameter(Mandatory = $true)] [string] $QtRoot,
    [ValidateSet('msvc', 'mingw')] [string] $ExpectedToolchain
)

$ErrorActionPreference = 'Stop'
$qt = (Resolve-Path $QtRoot).Path
$vcpkg = Test-Path (Join-Path $qt 'share/cmake/Qt5/Qt5Config.cmake')
$bin = if ($vcpkg) { Join-Path $qt 'tools/qt5/bin' } else { Join-Path $qt 'bin' }
$qmake = Join-Path $bin 'qmake.exe'
foreach ($tool in @($qmake, (Join-Path $bin 'lrelease.exe'), (Join-Path $bin 'windeployqt.exe'))) {
    if (-not (Test-Path -Path $tool -PathType Leaf)) { throw "Required Qt tool missing: $tool" }
}
$version = (& $qmake -query QT_VERSION).Trim()
if ($LASTEXITCODE -ne 0 -or $version -ne '5.15.18') {
    throw "Expected Qt 5.15.18; qmake reported '$version'"
}
$spec = (& $qmake -query QMAKE_SPEC).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Cannot read the Qt kit compiler specification' }
if ($ExpectedToolchain -eq 'msvc' -and $spec -notmatch 'msvc') {
    throw "Expected an MSVC Qt kit; qmake reports '$spec'"
}
if ($ExpectedToolchain -eq 'mingw' -and $spec -notmatch '(mingw|g\+\+)') {
    throw "Expected a MinGW Qt kit; qmake reports '$spec'"
}
$prefix = (& $qmake -query QT_INSTALL_PREFIX).Trim()
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $prefix)) {
    throw "Qt prefix is unavailable: $prefix"
}
if (-not $vcpkg -and (Resolve-Path $prefix).Path -ne $qt) {
    throw "Qt kit is not installed at its configured prefix: expected '$qt', got '$prefix'"
}
foreach ($component in @('Core', 'Gui', 'Location', 'Network', 'Positioning', 'Qml', 'Quick', 'Sql', 'Test')) {
    $configRoot = if ($vcpkg) { 'share/cmake' } else { 'lib/cmake' }
    $config = Join-Path $qt "$configRoot/Qt5${component}/Qt5${component}Config.cmake"
    if (-not (Test-Path -Path $config -PathType Leaf)) { throw "Qt component missing: $component ($config)" }
}
Write-Host "Qt $version preflight passed at $qt ($spec)"
