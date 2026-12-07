function Resolve-QtKitLayout {
    param(
        [Parameter(Mandatory = $true)] [string] $QtRoot
    )

    $qt = (Resolve-Path $QtRoot).Path
    $isVcpkg = Test-Path (Join-Path $qt 'share/cmake/Qt5/Qt5Config.cmake')
    $binDir = if ($isVcpkg) { Join-Path $qt 'tools/qt5/bin' } else { Join-Path $qt 'bin' }
    $cmakeArgs = @()
    if ($isVcpkg -and $env:QTMAPS_VCPKG_ROOT) {
        $cmakeArgs += "-DCMAKE_TOOLCHAIN_FILE=$(Join-Path $env:QTMAPS_VCPKG_ROOT 'scripts/buildsystems/vcpkg.cmake')"
        $cmakeArgs += '-DVCPKG_TARGET_TRIPLET=x64-windows'
        $cmakeArgs += "-DVCPKG_INSTALLED_DIR=$(Split-Path $qt -Parent)"
    }
    return [pscustomobject]@{
        QtRoot = $qt
        IsVcpkg = $isVcpkg
        BinDir = $binDir
        CMakeConfigRoot = if ($isVcpkg) { 'share/cmake' } else { 'lib/cmake' }
        CMakeToolchainArgs = $cmakeArgs
    }
}

function Invoke-BoundedSmokeProbe {
    param(
        [Parameter(Mandatory = $true)] [string] $Name,
        [Parameter(Mandatory = $true)] [string] $Executable,
        [Parameter(Mandatory = $true)] [string[]] $ProbeArgs,
        [Parameter(Mandatory = $true)] [string] $WorkingDirectory,
        [Parameter(Mandatory = $true)] [string] $LogDirectory,
        [int] $TimeoutMs = 20000
    )

    Write-Host "Running $Name smoke..."
    $pOut = Join-Path $LogDirectory "$Name.stdout.log"
    $pErr = Join-Path $LogDirectory "$Name.stderr.log"
    $proc = Start-Process -FilePath $Executable -ArgumentList $ProbeArgs -WorkingDirectory $WorkingDirectory -PassThru -RedirectStandardOutput $pOut -RedirectStandardError $pErr
    if (-not $proc.WaitForExit($TimeoutMs)) {
        $proc.Kill()
        $log = (Get-Content -Raw $pOut -ErrorAction SilentlyContinue) + (Get-Content -Raw $pErr -ErrorAction SilentlyContinue)
        throw "Deployed EXE $Name smoke timed out after $($TimeoutMs / 1000)s: $log"
    }
    $log = (Get-Content -Raw $pOut -ErrorAction SilentlyContinue) + (Get-Content -Raw $pErr -ErrorAction SilentlyContinue)
    if ($proc.ExitCode -ne 0) {
        throw ("Deployed EXE $Name smoke failed (exit 0x{0:X8}): {1}" -f $proc.ExitCode, $log)
    }
    Write-Host "$Name smoke passed"
    return $log
}
