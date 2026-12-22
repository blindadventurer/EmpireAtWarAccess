# Switches the game between the official 1C Russian localization and the original English files.
# usage: language.ps1 ru | en
# The Russian set (language\russian, from the Steam guide "Русификатор (исправленный)" by teflonny,
# v1.1.1 "Звук + Текст + FoC фикс") replaces the ENGLISH text and voice files in both GameData
# (Empire at War) and corruption (Forces of Corruption); the game keeps LANGUAGE=ENGLISH.
# language\english holds the game's own files saved before the first switch (2026-11-29).
# A Steam update or "verify files" puts the English files back: run "language.ps1 ru" again.
param([Parameter(Mandatory = $true)][ValidateSet('ru', 'en')][string]$Lang)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$game = 'S:\SteamLibrary\steamapps\common\Star Wars Empire at War'
if (Get-Process StarWarsG, swfoc, sweaw -ErrorAction SilentlyContinue) {
    Write-Host 'Игра запущена: закройте её и запустите команду снова.'
    exit 1
}
$set = Join-Path $root ($(if ($Lang -eq 'ru') { 'language\russian' } else { 'language\english' }))
$files = Get-ChildItem $set -Recurse -File | Where-Object { $_.Name -notlike '_*' }
foreach ($f in $files) {
    $rel = $f.FullName.Substring($set.Length + 1)
    $dst = Join-Path $game $rel
    New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
    Copy-Item $f.FullName $dst -Force
}
$name = $(if ($Lang -eq 'ru') { 'русский (озвучка и текст 1С)' } else { 'английский' })
Write-Host "Язык игры: $name. Файлов скопировано: $($files.Count)."
