# Builds the mod and copies it into Forces of Corruption (corruption folder).
# The game closed: everything. The game running: the core only (hot reload: the loader notices the
# new EawAccessCore.dll within 2 s and swaps it in); the loader, winmm.dll and prism.dll stay, and a
# changed loader is reported as needing a restart. Game folder changes are listed in NOTEBOOK.md.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$game = 'S:\SteamLibrary\steamapps\common\Star Wars Empire at War\corruption'
$data = "$game\scripts\EawAccess"

$running = Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Name -in @('StarWarsG', 'StarWarsI', 'swfoc') }

if ($running) {
    & "$root\build.ps1" -CoreOnly
    $asi = Get-Item "$game\scripts\EawAccess.asi" -ErrorAction SilentlyContinue
    if (-not $asi) { throw 'The game runs without the loader: close it, then deploy again.' }
    $newer = Get-ChildItem "$root\src\loader\*", "$root\src\loader_api.h", "$root\src\log.cpp", "$root\src\memory.cpp" |
        Where-Object { $_.LastWriteTime -gt $asi.LastWriteTime }
    if ($newer) { Write-Host "Loader sources changed since the deployed loader: $($newer.Name -join ', '). Restart the game after a full deploy." }
} else {
    & "$root\build.ps1"
}

$files = @(
    @{ From = "$root\vendor\ual-9.7.4-x64\dinput8.dll"; To = "$game\winmm.dll"; Loader = $true },
    @{ From = "$root\vendor\ual-9.7.4-x64\LICENSE.txt"; To = "$data\third-party\ultimate-asi-loader\LICENSE.txt"; Loader = $true },
    @{ From = "$root\build\EawAccess.asi";              To = "$game\scripts\EawAccess.asi"; Loader = $true },
    @{ From = "$root\lib\prism\prism.dll";              To = "$data\prism.dll"; Loader = $true },
    @{ From = "$root\lib\prism\third-party\prism\mpl-2.0.txt"; To = "$data\third-party\prism\mpl-2.0.txt" },
    @{ From = "$root\lib\prism\third-party\prism\NOTICE";      To = "$data\third-party\prism\NOTICE" },
    # last: its new write time starts the hot reload
    @{ From = "$root\build\EawAccessCore.dll";          To = "$data\EawAccessCore.dll" }
)
New-Item -ItemType Directory -Force "$data\third-party\prism", "$data\third-party\ultimate-asi-loader" | Out-Null
foreach ($f in $files) {
    if ($running -and $f.Loader) { continue }
    $same = (Test-Path $f.To) -and ((Get-FileHash $f.From).Hash -eq (Get-FileHash $f.To).Hash)
    if ((Test-Path $f.To) -and ($f.To -like '*\winmm.dll') -and -not $same) {
        throw "$($f.To) exists and is not our loader. Not overwriting."
    }
    if ($same) { continue }
    Copy-Item $f.From $f.To -Force
    Write-Host "Copied $($f.From) -> $($f.To)"
}
if ($running) { Write-Host 'Game running: core copied, the loader reloads it within a few seconds.' }
