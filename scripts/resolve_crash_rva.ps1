param(
    [Parameter(Mandatory = $true)]
    [string]$MapPath,

    [Parameter(Mandatory = $true)]
    [string]$Rva,

    [int]$ContextCount = 3
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $MapPath)) {
    throw "MAP file not found: $MapPath"
}

$rvaVal = [Convert]::ToUInt32(($Rva -replace '^0x', ''), 16)
$preferredBase = [uint32]0x00400000

$lines = Get-Content -LiteralPath $MapPath
foreach ($line in $lines) {
    if ($line -match 'Preferred load address is ([0-9a-fA-F]+)') {
        $preferredBase = [Convert]::ToUInt32($Matches[1], 16)
        break
    }
}

$targetVa = if ($rvaVal -ge $preferredBase) { $rvaVal } else { $preferredBase + $rvaVal }
Write-Host ("Preferred Base : 0x{0:X8}" -f $preferredBase)
Write-Host ("Target VA      : 0x{0:X8} (RVA 0x{1:X8})" -f $targetVa, ($targetVa - $preferredBase))

$symbols = New-Object System.Collections.Generic.List[object]
$symRegex = '^\s*([0-9a-fA-F]{4}):([0-9a-fA-F]{8})\s+(\S+)\s+([0-9a-fA-F]{8})\s*(.*)$'

foreach ($line in $lines) {
    if ($line -match $symRegex) {
        $va = [Convert]::ToUInt32($Matches[4], 16)
        if ($va -ge $preferredBase) {
            $symbols.Add([PSCustomObject]@{
                VA      = $va
                RVA     = $va - $preferredBase
                Section = "$($Matches[1]):$($Matches[2])"
                Symbol  = $Matches[3]
                Object  = $Matches[5].Trim()
            })
        }
    }
}

$sorted = $symbols | Sort-Object VA
$bestIdx = -1
for ($i = 0; $i -lt $sorted.Count; $i++) {
    if ($sorted[$i].VA -le $targetVa) {
        $bestIdx = $i
    } else {
        break
    }
}

if ($bestIdx -lt 0) {
    Write-Warning "No symbol found at or before 0x$($targetVa.ToString('X8'))."
    exit 1
}

$best = $sorted[$bestIdx]
$offset = $targetVa - $best.VA
Write-Host ""
Write-Host ("MATCH: {0} + 0x{1:X}  (VA 0x{2:X8}, RVA 0x{3:X8})" -f $best.Symbol, $offset, $best.VA, $best.RVA) -ForegroundColor Green
Write-Host ("OBJ  : {0}" -f $best.Object)
Write-Host ""
Write-Host "Nearby symbols:"
$start = [Math]::Max(0, $bestIdx - $ContextCount)
$end = [Math]::Min($sorted.Count - 1, $bestIdx + $ContextCount)
for ($i = $start; $i -le $end; $i++) {
    $marker = if ($i -eq $bestIdx) { ">>>" } else { "   " }
    $s = $sorted[$i]
    Write-Host ("{0} 0x{1:X8} (RVA 0x{2:X8})  {3}  [{4}]" -f $marker, $s.VA, $s.RVA, $s.Symbol, $s.Object)
}
