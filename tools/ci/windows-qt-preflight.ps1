param(
    [Parameter(Mandatory = $true)] [string] $QtRoot
)

$ErrorActionPreference = 'Stop'
$qt = (Resolve-Path $QtRoot).Path
$bin = Join-Path $qt 'bin'
$qmake = Join-Path $bin 'qmake.exe'
foreach ($tool in @($qmake, (Join-Path $bin 'lrelease.exe'), (Join-Path $bin 'windeployqt.exe'))) {
    if (-not (Test-Path -Path $tool -PathType Leaf)) { throw "Required Qt tool missing: $tool" }
}
$version = (& $qmake -query QT_VERSION).Trim()
if ($LASTEXITCODE -ne 0 -or $version -ne '5.15.18') {
    throw "Expected Qt 5.15.18; qmake reported '$version'"
}
$prefix = (& $qmake -query QT_INSTALL_PREFIX).Trim()
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $prefix)) {
    throw "Qt prefix is unavailable: $prefix"
}
if ((Resolve-Path $prefix).Path -ne $qt) {
    throw "Qt kit is not installed at its configured prefix: expected '$qt', got '$prefix'"
}
foreach ($component in @('Core', 'Gui', 'Location', 'Network', 'Positioning', 'Qml', 'Quick', 'Sql', 'Test')) {
    $config = Join-Path $qt "lib/cmake/Qt5${component}/Qt5${component}Config.cmake"
    if (-not (Test-Path -Path $config -PathType Leaf)) { throw "Qt component missing: $component ($config)" }
}
Write-Host "Qt $version preflight passed at $qt"
