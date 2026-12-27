param(
    [string]$Stage = "",
    [string]$Char = "leo",
    [switch]$CombatLab,
    [int]$Port = 20042,
    [string]$WndSize = "1280x720",
    [string]$LiveModDll = "",
    [switch]$NoBuild,
    [string]$GameDir = "C:\TMNT2-CMM\TMNT2-Test"
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$devExeDest = Join-Path $GameDir "TMNT2_Dev.exe"
$overrideDir = Join-Path $GameDir "dev_override"
$symbolsDest = "C:\TMNT2-CMM\Symbols\dev-live"

if (-not (Test-Path $GameDir)) {
    throw "Game directory not found: $GameDir"
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$hasMsvc = $false
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $hasMsvc = -not [string]::IsNullOrWhiteSpace($vsPath)
}

if (-not $NoBuild) {
    if (-not $hasMsvc) {
        Write-Warning "Local VS 2022 Build Tools not installed; skipping build. Run scripts\install_vs2022_buildtools_admin.ps1 for 3-second local incremental builds."
    } else {
        Write-Host "Running incremental Win32 Release build..."
        & cmake --preset vs2022 -DOPT_EU_BUILD=OFF -DOPT_DEBUG_TOOLS=ON -S $repoRoot
        if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
        & cmake --build --preset vs2022-release --parallel
        if ($LASTEXITCODE -ne 0) { throw "CMake build failed" }

        $builtExe = Get-ChildItem (Join-Path $repoRoot "bin\win") -Recurse -File -Filter "TMNT2.exe" |
            Where-Object { $_.FullName -match "\\release\\" } |
            Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
        if (-not $builtExe) { throw "Built TMNT2.exe not found under bin\win" }

        # Copy to TMNT2_Dev.exe so T2 Mod Manager's TMNT2.exe, TMNT.DAT, and state.json stay untouched.
        Copy-Item $builtExe.FullName $devExeDest -Force
        New-Item -ItemType Directory -Force -Path $symbolsDest | Out-Null
        Get-ChildItem $repoRoot -Recurse -File -Include "TMNT2.pdb","TMNT2.map" |
            Where-Object { $_.FullName -notmatch "\\vendor\\" } |
            Sort-Object LastWriteTimeUtc -Descending |
            Select-Object -First 2 |
            ForEach-Object { Copy-Item $_.FullName $symbolsDest -Force }
        Write-Host "Deployed dev binary to $devExeDest (T2 Mod Manager TMNT2.exe untouched)."
    }
}

if (-not (Test-Path $devExeDest)) {
    throw "TMNT2_Dev.exe not found at $devExeDest. Build locally or stage a CI build artifact first."
}

New-Item -ItemType Directory -Force -Path $overrideDir | Out-Null

$argList = @("-wnd", "-wndsize=$WndSize", "-devbridge=$Port", "-devoverride=dev_override")
if ($CombatLab) {
    $argList += "--combat-lab"
} elseif (-not [string]::IsNullOrWhiteSpace($Stage)) {
    $argList += "-devstage=$Stage"
    $argList += "-devchar=$Char"
}
if (-not [string]::IsNullOrWhiteSpace($LiveModDll)) {
    $absDll = [IO.Path]::GetFullPath($LiveModDll)
    $argList += "-devdll=$absDll"
}

Write-Host "Launching: $devExeDest $($argList -join ' ')"
Start-Process -FilePath $devExeDest -WorkingDirectory $GameDir -ArgumentList $argList
