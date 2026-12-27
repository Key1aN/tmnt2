<#
.SYNOPSIS
    Installs Visual Studio 2022 Build Tools (Desktop C++ x86/x64 workload) for fast local TMNT2 builds.
    Requires Administrator elevation (UAC).
#>
$ErrorActionPreference = "Stop"

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Host "Requesting Administrator elevation for Visual Studio 2022 Build Tools..."
    Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    exit 0
}

Write-Host "Installing Microsoft.VisualStudio.2022.BuildTools (VCTools workload) via winget..."
& winget install --id Microsoft.VisualStudio.2022.BuildTools --exact --source winget --accept-package-agreements --accept-source-agreements `
    --override "--wait --passive --norestart --nocache --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"

if ($LASTEXITCODE -ne 0) {
    throw "Visual Studio 2022 Build Tools installation exited with code $LASTEXITCODE"
}

Write-Host "Visual Studio 2022 Build Tools installed. You can now run:"
Write-Host "  cmake --preset vs2022 -DOPT_EU_BUILD=OFF -DOPT_DEBUG_TOOLS=ON"
Write-Host "  cmake --build --preset vs2022-release --parallel"
