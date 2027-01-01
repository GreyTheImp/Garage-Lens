# Offline checks against extracted VISE Windows release archives.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Bundle,
    [Parameter(Mandatory)][string]$Sdk
)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
$manifest=Get-Content -Raw -LiteralPath (Join-Path $Bundle 'vise-bundle.json') | ConvertFrom-Json
if ($manifest.target_build -ne '1.0.2.1' -or $manifest.version -notmatch '^\d+\.\d+\.\d+$' -or
    [version]$manifest.version -lt [version]'0.5.0' -or $manifest.abi -notmatch '^1\.\d+$' -or
    $manifest.platform -ne 'windows-x64' -or $manifest.bundled_plugins -notcontains 'plugins/vise-luau.asi') { throw 'Unexpected VISE bundle.' }
$profile=Get-Content -Raw -LiteralPath (Join-Path $Bundle 'profiles/1.0.2.1.json') | ConvertFrom-Json
if ($profile.pe_image_size -ne 184995840 -or $profile.coff_timestamp -ne '0x6AF783D4') {throw 'Wrong game profile.'}
$map=Join-Path $Bundle 'profiles/natives.1.0.2.1.json'
$natives=(Get-Content -Raw -LiteralPath $map | ConvertFrom-Json).natives
$expected=@{
    'UIEVENTS::EVENTS_UI_PEEK_MESSAGE' = @('0x0D8086C86FDC8EFC','0x044CCBA0')
    'UIEVENTS::_EVENTS_UI_NOTIFY_ARRAY_ADDED_AT' = @('0x8B6E7A69382F1CE0','0x044CC680')
    'VEHICLE::GET_MAKE_NAME_FROM_VEHICLE_MODEL' = @('0x0ED48AFE8A2DE9E3','0x04A83FD0')
    'VEHICLE::_GET_VEHICLE_MAKE_TEXT_FROM_MODEL' = @('0x9226881282A84EA0','0x04A86960')
    'VEHICLE::_GET_VEHICLE_MODEL_FROM_ITEM' = @('0x745232A5EAF4CDBF','0x04A86CA0')
}
foreach ($name in $expected.Keys) {
    $entries=@($natives | Where-Object { $_.name -ceq $name })
    if ($entries.Count -ne 1 -or $entries[0].hash -ne $expected[$name][0] -or $entries[0].rva -ne $expected[$name][1]) {
        throw "Native changed or missing - $name"
    }
}
function Get-ApiFields([string]$Path, [string]$Api='vise_host_api_v1') {
    $header=Get-Content -LiteralPath $Path -Raw
    $type=[regex]::Match($header,"(?s)typedef struct $Api\s*\{(.*?)\}\s*$Api;")
    if (!$type.Success) { throw "Missing VISE host API in $Path" }
    return (($type.Groups[1].Value -replace '(?s)/\*.*?\*/','') -replace '\s+','')
}
$baseline=Get-ApiFields (Join-Path $repo 'source/vise.h')
if ((Get-Content -Raw -LiteralPath (Join-Path $Sdk 'include/vise.h')) -notmatch '(?m)^\s*#define\s+VISE_ABI_MAJOR\s+1\b') {
    throw 'Unsupported VISE SDK ABI major version.'
}
$current=Get-ApiFields (Join-Path $Sdk 'include/vise.h')
if (!$current.StartsWith($baseline,[StringComparison]::Ordinal)) { throw 'VISE host ABI prefix changed.' }
$draw=Get-ApiFields (Join-Path $repo 'source/vise.h') 'vise_draw_api_v1'
$sdkDraw=Get-ApiFields (Join-Path $Sdk 'include/vise.h') 'vise_draw_api_v1'
if (!$sdkDraw.StartsWith($draw,[StringComparison]::Ordinal) -and !$draw.StartsWith($sdkDraw,[StringComparison]::Ordinal)) {
    throw 'VISE HUD ABI prefix changed.'
}
Write-Output "PASS | VISE $($manifest.version) | game profile, 5 native names, hashes and offsets, host and HUD ABI prefixes"
& (Join-Path $Sdk 'bin/vise-mod-test.exe') (Join-Path $repo 'scripts') --tests $PSScriptRoot --lib (Join-Path $Sdk 'scripts/lib') --natives $map
if ($LASTEXITCODE -ne 0) { throw 'VISE Luau tests failed.' }
