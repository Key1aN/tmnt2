param(
    [string]$TargetDir = "C:\TMNT2-CMM\_toolchain\dxsdk",
    [switch]$SetUserEnv = $true
)

$ErrorActionPreference = "Stop"

$includeOut = Join-Path $TargetDir "Include"
$libOut = Join-Path $TargetDir "Lib\x86"
$tmpRoot = Join-Path $env:TEMP "tmnt2-dxsdk-stage"
New-Item -ItemType Directory -Force -Path $includeOut, $libOut, $tmpRoot | Out-Null

$sdkPackageVersion = "10.0.26100.7705"

function Get-VerifiedNuGetPackage {
    param([string]$PackageName, [string]$ExpectedHash, [string]$OutputName)
    $url = "https://api.nuget.org/v3-flatcontainer/$PackageName/$sdkPackageVersion/$PackageName.$sdkPackageVersion.nupkg"
    $zip = Join-Path $tmpRoot "$OutputName.zip"
    $out = Join-Path $tmpRoot $OutputName
    if (-not (Test-Path $zip) -or ((Get-FileHash $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne $ExpectedHash)) {
        Write-Host "Downloading $PackageName $sdkPackageVersion..."
        & curl.exe --location --fail --retry 3 --retry-delay 2 --output $zip $url
        if ($LASTEXITCODE -ne 0) { throw "Failed to download $PackageName" }
        $actual = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($actual -ne $ExpectedHash) { throw "$PackageName hash mismatch: $actual" }
    }
    if (-not (Test-Path $out)) {
        Expand-Archive -Path $zip -DestinationPath $out -Force
    }
    return $out
}

$x86 = Get-VerifiedNuGetPackage `
    -PackageName "microsoft.windows.sdk.cpp.x86" `
    -ExpectedHash "4a8504308e253842054f0c385817522a895306308bf4d6dc11f09064bb27c280" `
    -OutputName "winsdk-x86"

$kitsRoot = "${env:ProgramFiles(x86)}\Windows Kits\10"
$d3d9 = $null
if (Test-Path "$kitsRoot\Include") {
    $d3d9 = Get-ChildItem "$kitsRoot\Include" -Recurse -File -Filter "d3d9.h" |
        Where-Object { $_.DirectoryName -match "\\(shared|um)$" } |
        Sort-Object FullName -Descending | Select-Object -First 1
}

if ($d3d9) {
    $headers = Get-Item (Split-Path $d3d9.DirectoryName -Parent)
} else {
    $headersPackage = Get-VerifiedNuGetPackage `
        -PackageName "microsoft.windows.sdk.cpp" `
        -ExpectedHash "ff455660bee071a744715a9665666fa29c07681579d3d815959a9eec5a556424" `
        -OutputName "winsdk-headers"
    $headers = Get-ChildItem "$headersPackage\c\Include" -Directory |
        Where-Object {
            (Test-Path (Join-Path $_.FullName "shared\d3d9.h")) -and
            (Test-Path (Join-Path $_.FullName "um\dinput.h")) -and
            (Test-Path (Join-Path $_.FullName "um\dsound.h"))
        } | Sort-Object Name -Descending | Select-Object -First 1
}

if (-not $headers) { throw "DirectX headers not found" }

Write-Host "Copying DirectX headers from $($headers.FullName)..."
Copy-Item "$($headers.FullName)\um\*" $includeOut -Recurse -Force
Copy-Item "$($headers.FullName)\shared\*" $includeOut -Recurse -Force

foreach ($library in @("d3d9.lib", "dinput8.lib", "dxguid.lib", "dsound.lib")) {
    $source = Join-Path $x86 "c\um\x86\$library"
    if (-not (Test-Path $source)) { throw "Missing DirectX library: $library" }
    Copy-Item $source $libOut -Force
}

if ($SetUserEnv) {
    [Environment]::SetEnvironmentVariable("DXSDK_DIR", $TargetDir, "User")
    $env:DXSDK_DIR = $TargetDir
    Write-Host "Set user environment variable DXSDK_DIR=$TargetDir"
}

Remove-Item -LiteralPath $tmpRoot -Recurse -Force -ErrorAction SilentlyContinue
Write-Host "DXSDK staged successfully at $TargetDir"
