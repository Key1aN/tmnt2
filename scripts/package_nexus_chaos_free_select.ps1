param(
    [Parameter(Mandatory = $true)] [string] $OriginalExe,
    [Parameter(Mandatory = $true)] [string] $CoreExe,
    [Parameter(Mandatory = $true)] [string] $OriginalDat,
    [Parameter(Mandatory = $true)] [string] $NexusOutput,
    [Parameter(Mandatory = $true)] [string] $FreeSelectOutput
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

function Write-T2Mod([string] $Output, [System.Collections.IDictionary] $Manifest, [System.Collections.IDictionary] $Payloads) {
    if (Test-Path -LiteralPath $Output) { throw "Refusing to overwrite: $Output" }
    $manifestPath = Join-Path $script:temporaryDirectory (([guid]::NewGuid().ToString('N')) + '.json')
    [IO.File]::WriteAllText($manifestPath, ($Manifest | ConvertTo-Json -Depth 8), [Text.UTF8Encoding]::new($false))
    [IO.Directory]::CreateDirectory((Split-Path -Parent ([IO.Path]::GetFullPath($Output)))) | Out-Null
    $archive = [IO.Compression.ZipFile]::Open($Output, [IO.Compression.ZipArchiveMode]::Create)
    try {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $manifestPath, 'manifest.json', [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        foreach ($entry in $Payloads.GetEnumerator()) {
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $entry.Value, ('payload/' + $entry.Key), [IO.Compression.CompressionLevel]::Optimal) | Out-Null
        }
    } finally { $archive.Dispose() }
}

$knownExeHash = 'b827478461e1687f9404679211fc2d2d47bd7222aeb81a8554bd793575a89564'
$knownDatHash = 'cadae3cea3ad60a1f61acf4984f47adb15efccc880fe82c254b332196caa04b2'
Assert-File $OriginalExe 4796416 $knownExeHash
Assert-File $OriginalDat 502067200 $knownDatHash

$script:temporaryDirectory = Join-Path ([IO.Path]::GetTempPath()) ('Nexus-Chaos-FreeSelect-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($script:temporaryDirectory) | Out-Null
try {
    $delta = Join-Path $script:temporaryDirectory 'TMNT2_Core_Nexus_Chaos_Free_Select_v1_US.t2delta'
    New-DataOnlyDelta $OriginalExe $CoreExe $delta
    $coreItem = Get-Item -LiteralPath $CoreExe
    $deltaItem = Get-Item -LiteralPath $delta
    $core = [ordered]@{
        id = 'TMNT2_Composable_Core_v1_US'
        priority = 180
        capabilities = @(
            'intro-skip',
            'msaa',
            'brutal-difficulties',
            'widescreen',
            'ultimate-slashuur',
            'debug-tools-f4',
            'karai-boss-variant',
            'combo-assist',
            'enhanced-graphics',
            'cool-lighting',
            'custom-combo-architect',
            'playable-shredder',
            'nexus-chaos',
            'free-character-select'
        )
    }
    $target = [ordered]@{
        game = 'TMNT2_Battle_Nexus_PC'; region = 'US/NA'; architecture = 'x86'
        executableSha256 = $knownExeHash; archiveSha256 = $knownDatHash
    }
    $exeOperation = [ordered]@{
        type = 'apply-t2delta'; target = 'TMNT2.exe'; payload = 'payload/core.t2delta'
        payloadSha256 = (Get-Sha256 $delta); payloadSize = $deltaItem.Length
        expectedInputSha256 = $knownExeHash; expectedInputSize = 4796416
        expectedOutputSha256 = (Get-Sha256 $CoreExe); expectedOutputSize = $coreItem.Length
    }

    $nexusManifest = [ordered]@{
        schemaVersion = 1; id = 'Nexus_Chaos'; displayName = 'Nexus Chaos'; version = '1.0.2'
        description = 'Adds a separate ten-round randomized Battle Nexus run. Eight of the first nine rounds contain two or more random bosses; the finale is selected from eight authored boss groups. Uses retail compiled enemy resources for mixed encounters, tracks player damage for rounds 1-5, and applies a visible 20% attack balance penalty when the leader is at least 20% ahead.'
        target = $target
        resources = @([ordered]@{ id = 'file:TMNT2.exe'; mode = 'exclusive' }, [ordered]@{ id = 'feature:nexus-chaos'; mode = 'exclusive' })
        dependencies = @(); conflicts = @(); core = $core; featureFlags = @('nexus-chaos')
        operations = @($exeOperation)
    }
    Write-T2Mod $NexusOutput $nexusManifest @{ 'core.t2delta' = $delta }

    $freeManifest = [ordered]@{
        schemaVersion = 1; id = 'Free_Coop_Character_Select'; displayName = 'Free Co-op Character Select'; version = '1.0.2'
        description = 'Lets every local player independently select any unlocked or secret playable character while preventing duplicate character identities. Uses the assets supplied by Playable Ultimate Shredder v2.10.1 or newer.'
        target = $target
        resources = @(
            [ordered]@{ id = 'file:TMNT2.exe'; mode = 'exclusive' },
            [ordered]@{ id = 'feature:free-character-select'; mode = 'exclusive' })
        dependencies = @([ordered]@{ id = 'Playable_Shredder'; versionRange = '>=2.10.1' }); conflicts = @(); core = $core; featureFlags = @('free-character-select')
        operations = @($exeOperation)
    }
    Write-T2Mod $FreeSelectOutput $freeManifest @{ 'core.t2delta' = $delta }
} finally {
    if (Test-Path -LiteralPath $script:temporaryDirectory) { Remove-Item -LiteralPath $script:temporaryDirectory -Recurse -Force }
}

Write-Output ([IO.Path]::GetFullPath($NexusOutput))
Write-Output ([IO.Path]::GetFullPath($FreeSelectOutput))
