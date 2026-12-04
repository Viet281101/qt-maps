param(
    [Parameter(Mandatory = $true)] [string] $QtRoot,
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
$env:Path = "$(Join-Path $qt 'bin');$env:Path"

& cmake -S $repo -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" -DQTMAPS_MIN_QT_VERSION=5.15.18 -DBUILD_TESTING=OFF
if ($LASTEXITCODE -ne 0) { throw 'Windows CMake configure failed' }
& cmake --build $build --target qtmaps --parallel 2
if ($LASTEXITCODE -ne 0) { throw 'Windows QtMaps build failed' }

$app = Join-Path $build 'qtmaps.exe'
Copy-Item $app $stage
& (Join-Path $qt 'bin/windeployqt.exe') --release --qmldir (Join-Path $repo 'qml') --dir $stage (Join-Path $stage 'qtmaps.exe')
if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed' }
if (-not (Test-Path (Join-Path $stage 'sqldrivers/qsqlite.dll'))) {
    throw 'Portable stage is missing the SQLite driver'
}

$env:QT_QPA_PLATFORM = 'offscreen'
$env:QT_QUICK_BACKEND = 'software'
& (Join-Path $stage 'qtmaps.exe') --version
if ($LASTEXITCODE -ne 0) { throw 'Deployed EXE version smoke failed' }
& (Join-Path $stage 'qtmaps.exe') --blank-probe --exit-after 2 --disable-instrumentation
if ($LASTEXITCODE -ne 0) { throw 'Deployed EXE blank-window smoke failed' }

$archive = Join-Path $output 'qtmaps-windows-diagnostic-qt51518.zip'
if (Test-Path $archive) { Remove-Item $archive }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $archive
Get-FileHash -Algorithm SHA256 $archive | Format-List
Write-Host "Diagnostic ZIP: $archive"
