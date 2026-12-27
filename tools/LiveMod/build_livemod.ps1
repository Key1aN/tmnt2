param(
    [string]$Source = "tools\LiveMod\LiveModTemplate.cpp",
    [string]$OutDll = "build\livemod\TMNT2_LiveMod.dll",
    [int]$Port = 20042,
    [switch]$Reload
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$srcPath = if ([IO.Path]::IsPathRooted($Source)) { $Source } else { Join-Path $repoRoot $Source }
$outPath = if ([IO.Path]::IsPathRooted($OutDll)) { $OutDll } else { Join-Path $repoRoot $OutDll }
$outDir = Split-Path -Parent $outPath
$apiInc = Join-Path $repoRoot "src\System\PC"

if (-not (Test-Path $srcPath)) {
    throw "LiveMod source not found: $srcPath"
}
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$vsDevCmd = $null
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($vsPath) {
        $candidate = Join-Path $vsPath "Common7\Tools\VsDevCmd.bat"
        if (Test-Path $candidate) { $vsDevCmd = $candidate }
    }
}

$objDir = Join-Path $outDir "obj"
New-Item -ItemType Directory -Force -Path $objDir | Out-Null

if ($vsDevCmd) {
    $cmdLine = "call `"$vsDevCmd`" -arch=x86 -no_logo && cl /nologo /LD /O2 /MT /W4 /GR- /std:c++11 /I`"$apiInc`" `"$srcPath`" /Fo:`"$objDir\\`" /Fe:`"$outPath`" /link /MACHINE:X86 /DEBUG"
    & cmd.exe /c $cmdLine
} elseif (Get-Command cl.exe -ErrorAction SilentlyContinue) {
    & cl.exe /nologo /LD /O2 /MT /W4 /GR- /std:c++11 "/I$apiInc" "$srcPath" "/Fo:$objDir\" "/Fe:$outPath" /link /MACHINE:X86 /DEBUG
} else {
    throw "MSVC x86 compiler (cl.exe / VS 2022 Build Tools) not found. Run scripts\install_vs2022_buildtools_admin.ps1 first."
}

if ($LASTEXITCODE -ne 0) {
    throw "LiveMod DLL build failed with exit code $LASTEXITCODE"
}

Write-Host "Built LiveMod DLL: $outPath"

if ($Reload) {
    $encoded = [Uri]::EscapeDataString($outPath)
    $url = "http://127.0.0.1:$Port/dll/reload?path=$encoded"
    $resp = Invoke-RestMethod -Method Post -Uri $url -TimeoutSec 6
    Write-Host ($resp | ConvertTo-Json -Compress)
    if (-not $resp.ok) {
        throw "LiveMod hot-reload failed: $($resp | ConvertTo-Json -Compress)"
    }
}
