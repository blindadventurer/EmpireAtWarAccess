# Russian text for the Unofficial Forces of Corruption Patch (Workshop 1548018187).
# UFCP ships MasterTextFile_RUSSIAN.dat (built on the 1C translation, 157 of its 158 new strings
# translated, checked 2026-11-29), but our game runs LANGUAGE=ENGLISH (the 1C localization replaces
# the English files), so UFCP would show its English file. This copies UFCP's Russian file into a
# small local mod, corruption\Mods\UFCP_RU\Data\Text\MasterTextFile_ENGLISH.dat, to be loaded in
# front of UFCP. Run again after UFCP updates. Which launch order the game honours: NOT yet tested.
$ErrorActionPreference = 'Stop'
$ws = 'S:\SteamLibrary\steamapps\workshop\content\32470\1548018187'
$src = Join-Path $ws 'Data\Text\MasterTextFile_RUSSIAN.dat'
if (-not (Test-Path $src)) {
    Write-Host 'Неофициальный патч ещё не скачан: подпишитесь на него в Steam и дождитесь загрузки.'
    exit 1
}
$dst = 'S:\SteamLibrary\steamapps\common\Star Wars Empire at War\corruption\Mods\UFCP_RU\Data\Text'
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item $src (Join-Path $dst 'MasterTextFile_ENGLISH.dat') -Force
Write-Host 'Русский текст неофициального патча подготовлен: corruption\Mods\UFCP_RU.'
