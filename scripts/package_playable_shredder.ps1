param(
    [Parameter(Mandatory = $true)] [string] $OriginalExe,
    [Parameter(Mandatory = $true)] [string] $CoreExe,
    [Parameter(Mandatory = $true)] [string] $OriginalDat,
    [Parameter(Mandatory = $true)] [string] $LeonardoLpac,
    [Parameter(Mandatory = $true)] [string] $CharacterSelectLpac,
    [Parameter(Mandatory = $true)] [string] $Output
)

$ErrorActionPreference = 'Stop'

function Get-Sha256([string] $Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Assert-File([string] $Path, [long] $Size, [string] $Sha256) {
    $item = Get-Item -LiteralPath $Path
    if ($item.Length -ne $Size -or (Get-Sha256 $Path) -ne $Sha256) {
        throw "Unexpected input file: $Path"
    }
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
                    $brotli = [IO.Compression.BrotliStream]::new(
                        $compressedStream,
                        [IO.Compression.CompressionLevel]::Optimal,
                        $true)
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
$knownDatHash = 'cadae3cea3ad60a1f61acf4984f47adb15efccc880fe82c254b332196caa04b2'
Assert-File $OriginalExe 4796416 $knownExeHash
Assert-File $OriginalDat 502067200 $knownDatHash
Assert-File $LeonardoLpac 1398400 '6601f9d2ed889c30b43e74154cdef88048c73e5e76247c61d6c892c70ab6555f'
Assert-File $CharacterSelectLpac 5419008 '3458a9d2b4d128a01597fb0d00bbcf551fb8ad9b7aca0e09f3cc2e1aabb76861'
if (Test-Path -LiteralPath $Output) { throw "Refusing to overwrite: $Output" }

$temporaryDirectory = Join-Path ([IO.Path]::GetTempPath()) ('Playable-Shredder-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($temporaryDirectory) | Out-Null
try {
    $delta = Join-Path $temporaryDirectory 'Playable_Shredder.t2delta'
    New-DataOnlyDelta $OriginalExe $CoreExe $delta

    $coreItem = Get-Item -LiteralPath $CoreExe
    $deltaItem = Get-Item -LiteralPath $delta
    $leoItem = Get-Item -LiteralPath $LeonardoLpac
    $selectItem = Get-Item -LiteralPath $CharacterSelectLpac
    $manifest = [ordered]@{
        schemaVersion = 1
        id = 'Playable_Shredder'
        displayName = 'Playable Ultimate Shredder (Mega Shredder)'
        version = '2.8.0'
        description = 'Final-boss Mega/Ultimate Shredder remains the third Leonardo-column character. Triangle performs the complete C Lightning Blobs sequence with distance-weighted smart targeting, excludes the 30-degree rear cone, distributes volleys across multiple enemies, and gives the large finishers longer range. Guard+Triangle remains unassigned. Heavy immediately performs E Thunder and Shredder charge-heavy is disabled. Charge Rush remembers the held guard-stick direction before smart targeting, steers during B1/B2, and locks B3/B4. Nage has no cooldown, uses the retail CAUGHT/LIFTED/THROWN_FRONT chain, reproduces the boss horizontal launch, applies touchdown damage, and forces the flat bound/get-up reaction. All Shredder-specific cooldowns are removed.'
        target = [ordered]@{ game = 'TMNT2_Battle_Nexus_PC'; region = 'US/NA'; architecture = 'x86'; executableSha256 = $knownExeHash; archiveSha256 = $knownDatHash }
        resources = @(
            [ordered]@{ id = 'file:TMNT2.exe'; mode = 'exclusive' },
            [ordered]@{ id = 'afs:TMNT.DAT:134'; mode = 'exclusive' },
            [ordered]@{ id = 'afs:TMNT.DAT:5'; mode = 'exclusive' },
            [ordered]@{ id = 'feature:playable-shredder'; mode = 'exclusive' })
        dependencies = @()
        conflicts = @()
        core = [ordered]@{
            id = 'TMNT2_Composable_Core_v1_US'
            priority = 174
            capabilities = @('intro-skip','msaa','brutal-difficulties','widescreen','ultimate-slashuur','debug-tools-f4','karai-boss-variant','combo-assist','enhanced-graphics','cool-lighting','custom-combo-architect','playable-shredder')
        }
        featureFlags = @('playable-shredder')
        operations = @(
            [ordered]@{ type = 'apply-t2delta'; target = 'TMNT2.exe'; payload = 'payload/Playable_Shredder.t2delta'; payloadSha256 = (Get-Sha256 $delta); payloadSize = $deltaItem.Length; expectedInputSha256 = $knownExeHash; expectedInputSize = 4796416; expectedOutputSha256 = (Get-Sha256 $CoreExe); expectedOutputSize = $coreItem.Length },
            [ordered]@{ type = 'replace-afs-entry'; target = 'TMNT.DAT'; payload = 'payload/leonardo_exa_shredder.lpac'; payloadSha256 = (Get-Sha256 $LeonardoLpac); payloadSize = $leoItem.Length; entryId = 134; logicalPath = 'player/leonardo/leonardo_exa.lpac'; expectedInputSha256 = 'bded9124d5f38a2fae808c726a775535536873c5202563a58a8afb631f159add'; expectedInputSize = 646528; expectedOutputSha256 = (Get-Sha256 $LeonardoLpac); expectedOutputSize = $leoItem.Length },
            [ordered]@{ type = 'replace-afs-entry'; target = 'TMNT.DAT'; payload = 'payload/charselect_shredder.lpac'; payloadSha256 = (Get-Sha256 $CharacterSelectLpac); payloadSize = $selectItem.Length; entryId = 5; logicalPath = 'menu/characterselect/charselect.lpac'; expectedInputSha256 = '4a23ea27916e636b7f4914512f5f041f14944b3908a6c98ad985023a586509fd'; expectedInputSize = 2785792; expectedOutputSha256 = (Get-Sha256 $CharacterSelectLpac); expectedOutputSize = $selectItem.Length })
    }

    $manifestPath = Join-Path $temporaryDirectory 'manifest.json'
    [IO.File]::WriteAllText($manifestPath, ($manifest | ConvertTo-Json -Depth 8), [Text.UTF8Encoding]::new($false))
    $outputDirectory = Split-Path -Parent ([IO.Path]::GetFullPath($Output))
    [IO.Directory]::CreateDirectory($outputDirectory) | Out-Null
    $archive = [IO.Compression.ZipFile]::Open($Output, [IO.Compression.ZipArchiveMode]::Create)
    try {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $manifestPath, 'manifest.json', [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $delta, 'payload/Playable_Shredder.t2delta', [IO.Compression.CompressionLevel]::NoCompression) | Out-Null
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $LeonardoLpac, 'payload/leonardo_exa_shredder.lpac', [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $CharacterSelectLpac, 'payload/charselect_shredder.lpac', [IO.Compression.CompressionLevel]::Optimal) | Out-Null
    } finally { $archive.Dispose() }
} finally {
    if (Test-Path -LiteralPath $temporaryDirectory) { Remove-Item -LiteralPath $temporaryDirectory -Recurse -Force }
}

Write-Output ([IO.Path]::GetFullPath($Output))
