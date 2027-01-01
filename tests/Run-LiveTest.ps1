# Opt-in Garage Lens test. Never started by the production plugin.
[CmdletBinding()]
param(
    [string]$GameDir = 'C:\Games\vodka',
    [string]$Runner,
    [string]$ReplayLog,
    [switch]$RequireDraw,
    [switch]$NoWalk
)
$ErrorActionPreference='Stop'
$models='growler baller8 elegyventuras emerus sultan gauntlet4 emerus carbonizzare thrax zorrusso tempesta penumbraff'.Split(' ')
$route=@(0..11)+@(10..0)

function Test-GarageRoute([string]$LogText, [bool]$CheckDraws) {
    if ($LogText -notmatch 'GLQA PASS\b' -or $LogText -notmatch 'Native: list size 12\b') {throw "Expected a complete 12-car run."}
    $expectedKeys='1304459735 3431608412 2504619392 1323778901 970598228 1934384720 1323778901 2072687711 1044193113 3612858749 272929391 3552468748'.Split(' ')
    $titles=[regex]::Matches($LogText,"Native: label row (\d+) (\d+) ([\w-]+)")
    if ($titles.Count -ne 12) {throw "Missing row title log."}
    # Require the same title/model pairs, including both Emerus entries.
    # The player's active vehicles can change the order of the phone list.
    $remaining=[Collections.Generic.List[string]]::new()
    foreach($key in $expectedKeys){$remaining.Add($key)}
    $ordered=@()
    for ($k=0; $k -lt $titles.Count; $k++){
        $m=$titles[$k].Groups
        $key=$m[2].Value
        if ([int]$m[1].Value -ne $k -or !$remaining.Remove($key)) {throw "Unexpected title ID at row $k."}
        $model=$models[[array]::IndexOf($expectedKeys,$key)]
        if ($m[3].Value -cne $model) {throw "Wrong title match at row $k."}
        $ordered+=$model
    }
    $rows=@()
    foreach ($m in [regex]::Matches($LogText,'Native: row (\d+) ([\w-]+)')) {
        $entry=$m.Groups[1].Value+' '+$m.Groups[2].Value
        if (!$rows.Count -or $rows[-1] -ne $entry) {$rows+=$entry}
    }
    $draws=@([regex]::Matches($LogText,'Native: drawn ([\w-]+)') | ForEach-Object {$_.Groups[1].Value})
    if ($rows.Count -ne $route.Count) {throw "Expected 23 selections, got $($rows.Count). Check the reference garage and the native log."}
    $expectedDraws=@()
    for ($i=0;$i -lt $route.Count;$i++) {
        $id=$ordered[$route[$i]]
        $expected="$($route[$i]) $id"
        if ($rows[$i] -ne $expected) {throw "Selection $i expected '$expected', got '$($rows[$i])'."}
        # The renderer logs only the first draw of each portrait revision.
        if (!$expectedDraws.Count -or $expectedDraws[-1] -ne $id) {$expectedDraws+=$id}
    }
    if ($CheckDraws -or $draws.Count) {
        if ($draws.Count -ne $expectedDraws.Count) {throw "Expected $($expectedDraws.Count) HUD revisions, got $($draws.Count)."}
        for ($i=0;$i -lt $expectedDraws.Count;$i++) {
            if ($draws[$i] -cne $expectedDraws[$i]) {throw "HUD $i expected '$($expectedDraws[$i])', got '$($draws[$i])'."}
        }
    }
    $capture=[regex]::Match($LogText,'Native: capture (\d+) ticks, (\d+) ms')
    $gap=[regex]::Match($LogText,'Native: largest HUD gap in launch window (\d+) ms')
    if (!$capture.Success -or !$gap.Success) {throw "Missing launch timing. Keep the game focused."}
    $ms=[int]$capture.Groups[2].Value
    if ($ms -gt 100) {throw "Capture took $ms ms, above the 100 ms regression threshold."}
    $hud=if ($draws.Count) {"$($draws.Count) HUD revisions"} else {"selection-only legacy log"}
    Write-Output "PASS | 23 selections | $hud | capture $ms ms | largest HUD interval $($gap.Groups[1].Value) ms"
}

if ($ReplayLog) {
    $runs=([IO.File]::ReadAllText((Resolve-Path -LiteralPath $ReplayLog).Path) -split 'GLQA ready')
    $n=0
    foreach ($run in $runs | Select-Object -Skip 1) {
        if ($run -match '(?s)^.*?GLQA PASS\b') { Test-GarageRoute $Matches[0] ([bool]$RequireDraw);$n++ }
    }
    if (!$n -or $runs[-1] -notmatch 'GLQA PASS\b') {throw "Last run missing or incomplete."}
    return
}
$root=(Resolve-Path -LiteralPath $GameDir).Path
$game=if ($Runner) {
    $target=(Resolve-Path -LiteralPath $Runner).Path
    Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($target)) -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -eq $target }
} else {
    Get-Process -Name cnf,vodka,larp,tequila,beer,darner,jbox,jbox-native,shi8-game,shiraz-game -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -and (Split-Path -Parent $_.Path) -eq $root }
}
$game=@($game | Where-Object { $_ })
if ($game.Count -ne 1) {throw "Expected one game process with the reference save loaded. Specify its path with -Runner and the VISE root with -GameDir."}
$log=Join-Path $root 'vise.log'
if (!(Select-String -LiteralPath $log -SimpleMatch 'Garage Lens 0.6.2 loaded' -Quiet) -or
    !(Select-String -LiteralPath $log -SimpleMatch 'Garage Lens: native phone reader ready' -Quiet)) {throw "Garage Lens 0.6.2 is not ready."}
if (!(Select-String -LiteralPath (Join-Path $root 'vise.ini') -Pattern '^\s*enable_luau_watch\s*=\s*true\b' -Quiet)) {throw "This test requires VISE script watching."}
$dest=Join-Path $root 'scripts\GarageLensLocalQA.luau'
if (Test-Path -LiteralPath $dest) {throw "A local test is already installed. Leaving it untouched."}
$tag=[Guid]::NewGuid().ToString('N')
$tmp=$dest+'.'+$tag+'.tmp'
$template=Join-Path $PSScriptRoot 'phone.fixture'
if (!(Test-Path -LiteralPath $template)) {$template=Join-Path $PSScriptRoot 'phone.luau'}
$source=[IO.File]::ReadAllText($template)
if ($NoWalk) {$source=$source.Replace('local walkFirst=true','local walkFirst=false')}
if (!$source.Contains('log("ready")')) {throw "Missing test marker."}
$source=$source.Replace('log("ready")','log("ready '+$tag+'")')
Write-Host "Return to $($game[0].ProcessName) within 6 seconds. Start on foot with the phone closed and room to step forward. Leave controls idle."
Start-Sleep -Seconds 6
$installed=$false
try {
    [IO.File]::WriteAllText($tmp,$source,[Text.UTF8Encoding]::new($false))
    $hash=(Get-FileHash -LiteralPath $tmp).Hash
    [IO.File]::Move($tmp,$dest)
    $installed=$true
    $timer=[Diagnostics.Stopwatch]::StartNew()
    while ($timer.Elapsed.TotalSeconds -lt 55) {
        Start-Sleep -Milliseconds 400
        $tail=(Get-Content -LiteralPath $log -Tail 1500) -join [Environment]::NewLine
        $start=$tail.IndexOf("GLQA ready $tag")
        if ($start -lt 0) {continue}
        $part=$tail.Substring($start)
        if ($part -match 'GLQA PASS\b') {Test-GarageRoute $part $true;return}
        if ($part -match '(?m)GLQA (?!ready|event|press)([^\r\n]+)') {throw "Test stopped. $($Matches[1])"}
    }
    throw 'Timed out waiting for the VISE test. Check the running game and script watcher.'
} finally {
    if ($installed -and (Test-Path -LiteralPath $dest) -and (Get-FileHash -LiteralPath $dest).Hash -eq $hash) {
        Remove-Item -LiteralPath $dest
    }
    if (Test-Path -LiteralPath $tmp) {Remove-Item -LiteralPath $tmp}
}
