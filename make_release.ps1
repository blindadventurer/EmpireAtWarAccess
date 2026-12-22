# Builds the mod, its launcher and the installer and packs a release into release\:
#   EmpireAtWarAccess-<version>.zip  mirrors the game's corruption folder (extract it straight into
#                                    corruption): the mod, the launcher, the licences, the README,
#                                    proven.txt (game builds the mod was proven on) and setup.txt
#                                    (the installer below)
#   EmpireAtWarAccess-Setup.exe      the installer; it downloads the newest zip itself
# Upload both to the GitHub release v<version>: the installer finds the zip by its name, and
# older installers update themselves to the exe of the same release.
# The version comes from src\launcher\EawLauncher.csproj, so launcher and release agree.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$Version = ([xml](Get-Content "$root\src\launcher\EawLauncher.csproj" -Raw)).SelectSingleNode('//Version').InnerText

# The mod, the launcher and the installer do not depend on each other: built at the same time.
$setup = "$root\release\EmpireAtWarAccess-Setup.exe"
$jobs = @(
    (Start-ThreadJob { & "$using:root\build.ps1" -Release *>&1 }),
    (Start-ThreadJob { & "$using:root\build.ps1" -LauncherOnly *>&1 }),
    (Start-ThreadJob { & "$using:root\tools\installer\build-setup.ps1" -OutExe $using:setup *>&1 }))
foreach ($j in $jobs | Wait-Job) {
    Receive-Job $j | ForEach-Object { Write-Host $_ }
    if ($j.State -ne 'Completed') { throw 'a build failed' }
}

$stage = "$root\release\stage"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
$data = "$stage\scripts\EawAccess"
$files = @(
    @{ From = "$root\vendor\ual-9.7.4-x64\dinput8.dll"; To = "$stage\winmm.dll" },
    @{ From = "$root\build\EawAccess.asi";              To = "$stage\scripts\EawAccess.asi" },
    @{ From = "$root\build\EawAccessCore.dll";          To = "$data\EawAccessCore.dll" },
    @{ From = "$root\lib\prism\prism.dll";              To = "$data\prism.dll" },
    @{ From = "$root\build\launcher_new\EawLauncher.exe"; To = "$data\launcher\EawLauncher.exe" },
    @{ From = "$root\src\launcher\catalog.json";        To = "$data\launcher\catalog.json" },
    @{ From = "$root\src\launcher\catalog_en.json";     To = "$data\launcher\catalog_en.json" },
    @{ From = "$root\lib\prism\prism.dll";              To = "$data\launcher\prism.dll" },
    @{ From = "$root\tools\installer\proven.txt";       To = "$data\proven.txt" },
    @{ From = "$root\lib\prism\third-party\prism\mpl-2.0.txt"; To = "$data\third-party\prism\mpl-2.0.txt" },
    @{ From = "$root\lib\prism\third-party\prism\NOTICE";      To = "$data\third-party\prism\NOTICE" },
    @{ From = "$root\vendor\ual-9.7.4-x64\LICENSE.txt"; To = "$data\third-party\ultimate-asi-loader\LICENSE.txt" },
    @{ From = "$root\vendor\minhook\LICENSE.txt";       To = "$data\third-party\minhook\LICENSE.txt" },
    @{ From = "$root\LICENSE";                          To = "$data\LICENSE.txt" },
    @{ From = "$root\README.md";                        To = "$data\README.md" }
)
foreach ($f in $files) {
    New-Item -ItemType Directory -Force (Split-Path $f.To) | Out-Null
    Copy-Item $f.From $f.To -Force
}
# What names the installer for the self-update of older ones.
$setupVersion = (Get-Item $setup).VersionInfo.ProductVersion
[IO.File]::WriteAllText("$data\setup.txt", ("version=$setupVersion", "sha256=$((Get-FileHash $setup -Algorithm SHA256).Hash.ToLower())",
    "size=$((Get-Item $setup).Length)", '' -join "`r`n"))
# The Windows user name must not leave this PC (paths compiled into a DLL): ASCII and UTF-16. The
# launcher is compressed, so its own code is checked before packing. No development server either.
$check = @(Get-ChildItem $stage -Recurse -File) + (Get-Item $setup) +
         @(Get-ChildItem "$root\src\launcher\obj\Release\net10.0-windows" -Recurse -Filter EawLauncher.dll)
foreach ($f in $check) {
    $bytes = [IO.File]::ReadAllBytes($f.FullName)
    foreach ($enc in [Text.Encoding]::GetEncoding(28591), [Text.Encoding]::Unicode) {
        foreach ($skip in 0, 1) {
            if ($enc.GetString($bytes, $skip, $bytes.Length - $skip).IndexOf($env:USERNAME, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
                throw "User name found in $($f.FullName)"
            }
        }
    }
}
$zip = "$root\release\EmpireAtWarAccess-$Version.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
# tar.exe (Windows 10+) writes entries with forward slashes whatever PowerShell runs this.
& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $stage winmm.dll scripts
if ($LASTEXITCODE -ne 0) { throw "packing failed ($LASTEXITCODE)" }
Write-Host "Release $zip"
Write-Host "SHA-256 $((Get-FileHash $zip -Algorithm SHA256).Hash)"
Write-Host "Installer $setup ($setupVersion)"
Write-Host "SHA-256 $((Get-FileHash $setup -Algorithm SHA256).Hash)"
