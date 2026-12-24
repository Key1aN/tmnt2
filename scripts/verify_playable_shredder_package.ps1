param(
    [Parameter(Mandatory = $true)] [string] $Package,
    [Parameter(Mandatory = $true)] [string] $OriginalExe
)

$ErrorActionPreference = 'Stop'
$temporaryDirectory = Join-Path ([IO.Path]::GetTempPath()) ('verify-playable-shredder-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($temporaryDirectory) | Out-Null
try {
    [IO.Compression.ZipFile]::ExtractToDirectory($Package, $temporaryDirectory)
    $manifest = Get-Content -LiteralPath (Join-Path $temporaryDirectory 'manifest.json') -Raw | ConvertFrom-Json
    foreach ($operation in $manifest.operations) {
        $payload = Join-Path $temporaryDirectory ($operation.payload -replace '/', '\')
        $item = Get-Item -LiteralPath $payload
        $hash = (Get-FileHash -LiteralPath $payload -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($item.Length -ne $operation.payloadSize -or $hash -ne $operation.payloadSha256) {
            throw "Payload does not match manifest: $($operation.payload)"
        }
    }

    $deltaOperation = @($manifest.operations | Where-Object { $_.type -eq 'apply-t2delta' })[0]
    if (-not $deltaOperation) { throw 'Package has no executable delta operation' }
    $delta = Join-Path $temporaryDirectory ($deltaOperation.payload -replace '/', '\')
    $appliedExe = Join-Path $temporaryDirectory 'applied.exe'
    $deltaStream = [IO.File]::OpenRead($delta)
    $reader = [IO.BinaryReader]::new($deltaStream)
    $output = [IO.File]::Open($appliedExe, [IO.FileMode]::CreateNew)
    try {
        if ([Text.Encoding]::ASCII.GetString($reader.ReadBytes(8)) -ne 'T2DELTA1' -or $reader.ReadUInt32() -ne 1) {
            throw 'Invalid delta header'
        }
        $sourceLength = $reader.ReadInt64()
        $targetLength = $reader.ReadInt64()
        $sourceHash = $reader.ReadBytes(32)
        $targetHash = $reader.ReadBytes(32)
        $instructionCount = $reader.ReadInt32()
        if ($sourceLength -ne (Get-Item -LiteralPath $OriginalExe).Length) { throw 'Invalid delta source size' }
        $actualSourceHash = (Get-FileHash -LiteralPath $OriginalExe -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($actualSourceHash -ne [Convert]::ToHexString($sourceHash).ToLowerInvariant()) { throw 'Invalid delta source hash' }

        for ($index = 0; $index -lt $instructionCount; $index++) {
            if ($reader.ReadByte() -ne 1) { throw "Unexpected delta opcode at $index" }
            $rawLength = $reader.ReadInt32()
            $compressedLength = $reader.ReadInt32()
            $compressed = $reader.ReadBytes($compressedLength)
            $before = $output.Position
            $compressedStream = [IO.MemoryStream]::new($compressed, $false)
            $brotli = [IO.Compression.BrotliStream]::new($compressedStream, [IO.Compression.CompressionMode]::Decompress)
            try { $brotli.CopyTo($output) } finally { $brotli.Dispose(); $compressedStream.Dispose() }
            if ($output.Position - $before -ne $rawLength -or $output.Position -gt $targetLength) {
                throw "Invalid delta data instruction at $index"
            }
        }
        $output.Flush()
        if ($output.Length -ne $targetLength -or $deltaStream.Position -ne $deltaStream.Length) {
            throw 'Invalid delta output framing'
        }
    } finally {
        $output.Dispose()
        $reader.Dispose()
        $deltaStream.Dispose()
    }

    $appliedHash = (Get-FileHash -LiteralPath $appliedExe -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($appliedHash -ne [Convert]::ToHexString($targetHash).ToLowerInvariant()) { throw 'Delta output hash mismatch' }
    [PSCustomObject]@{
        Package = [IO.Path]::GetFullPath($Package)
        PackageBytes = (Get-Item -LiteralPath $Package).Length
        PackageSha256 = (Get-FileHash -LiteralPath $Package -Algorithm SHA256).Hash.ToLowerInvariant()
        Id = $manifest.id
        Version = $manifest.version
        Resources = $manifest.resources.id -join ', '
        Operations = $manifest.operations.Count
        AppliedExeBytes = (Get-Item -LiteralPath $appliedExe).Length
        AppliedExeSha256 = $appliedHash
    }
} finally {
    $resolved = [IO.Path]::GetFullPath($temporaryDirectory)
    $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    if ($resolved.StartsWith($tempRoot, [StringComparison]::OrdinalIgnoreCase) -and
        (Split-Path -Leaf $resolved).StartsWith('verify-playable-shredder-')) {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    } else {
        throw 'Refusing unsafe verification cleanup'
    }
}
