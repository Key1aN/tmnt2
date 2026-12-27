param(
    [Parameter(Position = 0, Mandatory = $true)][string]$Command,
    [Parameter(Position = 1)][string]$Arg1 = "",
    [Parameter(Position = 2)][string]$Arg2 = "",
    [Parameter(Position = 3)][string]$Arg3 = "",
    [int]$Port = 20042
)

$ErrorActionPreference = "Stop"
$base = "http://127.0.0.1:$Port"

function Invoke-T2([string]$Method, [string]$Path) {
    $resp = Invoke-RestMethod -Method $Method -Uri "$base$Path" -TimeoutSec 5
    $resp | ConvertTo-Json -Depth 5
}

switch ($Command.ToLowerInvariant()) {
    "ping"       { Invoke-T2 "Get"  "/ping" }
    "state"      { Invoke-T2 "Get"  "/state" }
    "reload"     { Invoke-T2 "Post" "/stage/reload" }
    "overrides"  { Invoke-T2 "Get"  "/override/list" }
    "gfxkeys"    { Invoke-T2 "Get"  "/graphics/keys" }
    "lgtkeys"    { Invoke-T2 "Get"  "/lighting/keys" }
    "reload-gfx" { Invoke-T2 "Post" "/reload/graphics" }
    "reload-lgt" { Invoke-T2 "Post" "/reload/lighting" }
    "warp" {
        if (-not $Arg1) { throw "Usage: t2.ps1 warp <stage> [char] [costume]" }
        $q = "stage=$([Uri]::EscapeDataString($Arg1))"
        if ($Arg2) { $q += "&char=$([Uri]::EscapeDataString($Arg2))" }
        if ($Arg3) { $q += "&costume=$([Uri]::EscapeDataString($Arg3))" }
        Invoke-T2 "Post" "/stage/warp?$q"
    }
    "box" {
        $item = if ($Arg1) { $Arg1 } else { "red" }
        Invoke-T2 "Post" "/spawn/box?item=$([Uri]::EscapeDataString($item))"
    }
    "item" {
        $item = if ($Arg1) { $Arg1 } else { "red" }
        Invoke-T2 "Post" "/spawn/item?item=$([Uri]::EscapeDataString($item))"
    }
    "enemy" {
        if (-not $Arg1) { throw "Usage: t2.ps1 enemy <id> [count]" }
        $count = if ($Arg2) { $Arg2 } else { "1" }
        Invoke-T2 "Post" "/spawn/enemy?id=$([Uri]::EscapeDataString($Arg1))&count=$([Uri]::EscapeDataString($count))"
    }
    "hp" {
        if (-not $Arg1) { throw "Usage: t2.ps1 hp <value>" }
        Invoke-T2 "Post" "/player/set?hp=$([Uri]::EscapeDataString($Arg1))"
    }
    "god" {
        $v = if ($Arg1 -eq "off" -or $Arg1 -eq "0" -or $Arg1 -eq "false") { "0" } else { "1" }
        Invoke-T2 "Post" "/player/set?god=$v"
    }
    "tp" {
        if (-not $Arg1 -or -not $Arg2 -or -not $Arg3) { throw "Usage: t2.ps1 tp <x> <y> <z>" }
        Invoke-T2 "Post" "/player/set?x=$Arg1&y=$Arg2&z=$Arg3"
    }
    "gfx" {
        if (-not $Arg1 -or -not $Arg2) { throw "Usage: t2.ps1 gfx <key|enabled|preset> <value>" }
        if ($Arg1 -eq "enabled" -or $Arg1 -eq "preset") {
            Invoke-T2 "Post" "/graphics/set?$Arg1=$([Uri]::EscapeDataString($Arg2))"
        } else {
            Invoke-T2 "Post" "/graphics/set?key=$([Uri]::EscapeDataString($Arg1))&value=$([Uri]::EscapeDataString($Arg2))"
        }
    }
    "lgt" {
        if (-not $Arg1 -or -not $Arg2) { throw "Usage: t2.ps1 lgt <key|enabled> <value>" }
        if ($Arg1 -eq "enabled") {
            Invoke-T2 "Post" "/lighting/set?enabled=$([Uri]::EscapeDataString($Arg2))"
        } else {
            Invoke-T2 "Post" "/lighting/set?key=$([Uri]::EscapeDataString($Arg1))&value=$([Uri]::EscapeDataString($Arg2))"
        }
    }
    "shaders" {
        $q = if ($Arg1) { "?dir=$([Uri]::EscapeDataString([IO.Path]::GetFullPath($Arg1)))" } else { "" }
        Invoke-T2 "Post" "/reload/shaders$q"
    }
    "shot" {
        $out = if ($Arg1) { [IO.Path]::GetFullPath($Arg1) } else { "C:\TMNT2-CMM\TMNT2-Test\TMNT2_dev_shot.bmp" }
        Invoke-T2 "Post" "/screenshot?out=$([Uri]::EscapeDataString($out))"
    }
    "dll" {
        $q = if ($Arg1) { "?path=$([Uri]::EscapeDataString([IO.Path]::GetFullPath($Arg1)))" } else { "" }
        Invoke-T2 "Post" "/dll/reload$q"
    }
    "hud"      { Invoke-T2 "Get"  "/hud/state" }
    "hudsave"  { Invoke-T2 "Post" "/hud/save" }
    "hudreset" { Invoke-T2 "Post" "/hud/reset" }
    "hudedit" {
        $q = if ($Arg1) { "?open=$(if ($Arg1 -eq 'off' -or $Arg1 -eq '0') { '0' } else { '1' })" } else { "" }
        Invoke-T2 "Post" "/hud/editor$q"
    }
    "hudset" {
        if (-not $Arg1 -or -not $Arg2) { throw "Usage: t2.ps1 hudset <elem> <anchor|x|y|scale|unstretch|visible> <val>" }
        $q = "elem=$([Uri]::EscapeDataString($Arg1))&$Arg2=$([Uri]::EscapeDataString($Arg3))"
        Invoke-T2 "Post" "/hud/set?$q"
    }
    default {
        throw "Unknown command '$Command'. Supported: ping, state, warp, reload, box, item, enemy, hp, god, tp, gfx, gfxkeys, lgt, lgtkeys, reload-gfx, reload-lgt, shaders, shot, dll, overrides, hud, hudedit, hudset, hudsave, hudreset"
    }
}
