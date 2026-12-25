param(
    [Parameter(Mandatory = $true)] [string] $OriginalExe,
    [Parameter(Mandatory = $true)] [string] $CoreExe,
    [Parameter(Mandatory = $true)] [string] $Output
)

$ErrorActionPreference = 'Stop'

function Get-Sha256([string] $Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function New-DataOnlyDelta([string] $Source, [string] $Target, [string] $Destination) {
    $sourceBytes = [IO.File]::ReadAllBytes($Source)
    $targetBytes = [IO.File]::ReadAllBytes($Target)
    $stream = [IO.File]::Open($Destination, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try {
        $writer = [IO.BinaryWriter]::new($stream, [Text.Encoding]::UTF8, $true)
        try {
            $writer.Write([Text.Encoding]::ASCII.GetBytes('T2DELTA1'))
            $writer.Write([uint32] 1)
            $writer.Write([int64] $sourceBytes.Length)
            $writer.Write([int64] $targetBytes.Length)
            $writer.Write([Security.Cryptography.SHA256]::HashData($sourceBytes))
            $writer.Write([Security.Cryptography.SHA256]::HashData($targetBytes))
            $chunkSize = 1024 * 1024
            $count = [int] [Math]::Ceiling($targetBytes.Length / [double] $chunkSize)
            $writer.Write($count)
            for ($offset = 0; $offset -lt $targetBytes.Length; $offset += $chunkSize) {
                $length = [Math]::Min($chunkSize, $targetBytes.Length - $offset)
                $raw = [byte[]]::new($length)
                [Array]::Copy($targetBytes, $offset, $raw, 0, $length)
                $compressedStream = [IO.MemoryStream]::new()
                try {
                    $brotli = [IO.Compression.BrotliStream]::new($compressedStream, [IO.Compression.CompressionLevel]::Optimal, $true)
                    try { $brotli.Write($raw, 0, $raw.Length) } finally { $brotli.Dispose() }
                    $compressed = $compressedStream.ToArray()
                } finally { $compressedStream.Dispose() }
                $writer.Write([byte] 1)
                $writer.Write([int] $raw.Length)
                $writer.Write([int] $compressed.Length)
                $writer.Write($compressed)
            }
        } finally { $writer.Dispose() }
    } finally { $stream.Dispose() }
}

$knownExeHash = 'b827478461e1687f9404679211fc2d2d47bd7222aeb81a8554bd793575a89564'
$original = Get-Item -LiteralPath $OriginalExe
if (($original.Length -ne 4796416) -or ((Get-Sha256 $OriginalExe) -ne $knownExeHash)) {
    throw "Unexpected retail executable: $OriginalExe"
}
if (Test-Path -LiteralPath $Output) { throw "Refusing to overwrite: $Output" }

$temporaryDirectory = Join-Path ([IO.Path]::GetTempPath()) ('Debug-Tools-Enemy-Health-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($temporaryDirectory) | Out-Null
try {
    $delta = Join-Path $temporaryDirectory 'Debug_Tools_F4.t2delta'
    New-DataOnlyDelta $OriginalExe $CoreExe $delta
    $coreItem = Get-Item -LiteralPath $CoreExe
    $deltaItem = Get-Item -LiteralPath $delta

    $manifest = [ordered]@{
        schemaVersion = 1
        id = 'Debug_Tools_F4'
        displayName = 'Debug Tools - All-Enemy Parry Readability'
        version = '1.2.44'
        description = 'Updated cumulative F4 Debug Tools core. Every enemy remains eligible for the impact-relative warning even when its native observer already controls animation speed, including Foot Tech (invisible) Ninjas and Elite Foot Type C. The envelope scales and restores each attack native speed so enemy-specific rhythm is preserved. Each combo opener uses its first authored hitbox time for a per-enemy anticipation envelope, returning to native speed for the final 50 ms and all active/recovery frames. Follow-ups remain independently parryable but are not slowed. Includes the existing 180 ms parry window, miss recovery, cancellation cleanup, live timing diagnostics, Enemy Health Bars, and the cumulative core required by Playable Ultimate Shredder v2.10.1, whose feature stays off unless its separate package is enabled.'
        target = [ordered]@{ game = 'TMNT2_Battle_Nexus_PC'; region = 'US/NA'; architecture = 'x86'; executableSha256 = $knownExeHash; archiveSha256 = 'cadae3cea3ad60a1f61acf4984f47adb15efccc880fe82c254b332196caa04b2' }
        resources = @(
            [ordered]@{ id = 'file:TMNT2.exe'; mode = 'exclusive' },
            [ordered]@{ id = 'feature:debug-tools-f4'; mode = 'exclusive' })
        dependencies = @()
        conflicts = @()
        core = [ordered]@{
            id = 'TMNT2_Composable_Core_v1_US'
            priority = 176
            capabilities = @('intro-skip','msaa','brutal-difficulties','widescreen','ultimate-slashuur','debug-tools-f4','karai-boss-variant','combo-assist','enhanced-graphics','cool-lighting','custom-combo-architect','playable-shredder')
        }
        featureFlags = @('debug-tools-f4')
        operations = @(
            [ordered]@{
                type = 'apply-t2delta'
                target = 'TMNT2.exe'
                payload = 'payload/Debug_Tools_F4.t2delta'
                payloadSha256 = (Get-Sha256 $delta)
                payloadSize = $deltaItem.Length
                expectedInputSha256 = $knownExeHash
                expectedInputSize = 4796416
                expectedOutputSha256 = (Get-Sha256 $CoreExe)
                expectedOutputSize = $coreItem.Length
            })
    }

    $manifestPath = Join-Path $temporaryDirectory 'manifest.json'
    [IO.File]::WriteAllText($manifestPath, ($manifest | ConvertTo-Json -Depth 8), [Text.UTF8Encoding]::new($false))
    $outputDirectory = Split-Path -Parent ([IO.Path]::GetFullPath($Output))
    [IO.Directory]::CreateDirectory($outputDirectory) | Out-Null
    $archive = [IO.Compression.ZipFile]::Open($Output, [IO.Compression.ZipArchiveMode]::Create)
    try {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $manifestPath, 'manifest.json', [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $delta, 'payload/Debug_Tools_F4.t2delta', [IO.Compression.CompressionLevel]::NoCompression) | Out-Null
    } finally { $archive.Dispose() }
} finally {
    if (Test-Path -LiteralPath $temporaryDirectory) { Remove-Item -LiteralPath $temporaryDirectory -Recurse -Force }
}

Write-Output ([IO.Path]::GetFullPath($Output))
