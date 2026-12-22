# Builds the mod with the MSVC x64 toolset:
#   build\EawAccess.asi      the loader (src\loader + log.cpp, memory.cpp, MinHook): stays in the game
#   build\EawAccessCore.dll  the core (src\core\*.cpp + log.cpp): swapped while the game runs
# -Release leaves the development server out of the core (no socket).
# -CoreOnly skips the loader (deploy.ps1 while the game runs).
# -Launcher also builds the mod launcher into build\launcher_new (EawLauncher.exe with .NET inside,
#  its catalog, prism.dll), -LauncherOnly nothing else; needs the .NET 10 SDK.
param([switch]$Release, [switch]$CoreOnly, [switch]$Launcher, [switch]$LauncherOnly)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
function BuildLauncher {
    dotnet publish "$root\src\launcher\EawLauncher.csproj" -c Release -o "$root\build\launcher_new" --nologo -v q
    if ($LASTEXITCODE -ne 0) { throw "launcher build failed ($LASTEXITCODE)" }
    Write-Host "Built $root\build\launcher_new\EawLauncher.exe"
}
if ($LauncherOnly) { BuildLauncher; return }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio C++ build tools not found' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$env:PATH = "$(Split-Path $vswhere);$env:PATH"  # vcvars calls vswhere by bare name
New-Item -ItemType Directory -Force "$root\build\core", "$root\build\loader", "$root\build\minhook" | Out-Null
$common = "/nologo /std:c++17 /O2 /MT /EHsc /utf-8 /W3 /Zi /MP /FS /I`"$root\lib\prism\include`" /I`"$root\vendor\minhook\include`""

function Quote($files) { ($files | ForEach-Object { "`"$($_.FullName)`"" }) -join ' ' }

$coreSources = Quote ((Get-ChildItem "$root\src\core\*.cpp") + (Get-Item "$root\src\log.cpp", "$root\src\memory.cpp", "$root\src\lang.cpp"))
$dev = if ($Release) { '' } else { '/DEAW_DEV' }
$cmd = "`"$vcvars`" >nul && cl $common $dev /LD $coreSources " +
       "/Fo`"$root\build\core\\`" /Fd`"$root\build\core\\`" /Fe`"$root\build\EawAccessCore.dll`" /link /DLL /DEBUG /OPT:REF /OPT:ICF /PDBALTPATH:%_PDB% user32.lib ws2_32.lib"
cmd /c $cmd
if ($LASTEXITCODE -ne 0) { throw "core build failed ($LASTEXITCODE)" }
Write-Host "Built $root\build\EawAccessCore.dll$(if ($Release) { ' (release)' } else { ' (dev server on)' })"

if (-not $CoreOnly) {
    $mh = Quote (Get-Item "$root\vendor\minhook\src\hook.c", "$root\vendor\minhook\src\buffer.c",
                          "$root\vendor\minhook\src\trampoline.c", "$root\vendor\minhook\src\hde\hde64.c")
    $cmd = "`"$vcvars`" >nul && cl /nologo /c /O2 /MT /W1 /I`"$root\vendor\minhook\include`" $mh /Fo`"$root\build\minhook\\`""
    cmd /c $cmd
    if ($LASTEXITCODE -ne 0) { throw "MinHook build failed ($LASTEXITCODE)" }
    $mhObj = Quote (Get-ChildItem "$root\build\minhook\*.obj")
    $loaderSources = Quote ((Get-ChildItem "$root\src\loader\*.cpp") + (Get-Item "$root\src\log.cpp", "$root\src\memory.cpp", "$root\src\lang.cpp"))
    $cmd = "`"$vcvars`" >nul && cl $common /LD $loaderSources $mhObj " +
           "/Fo`"$root\build\loader\\`" /Fd`"$root\build\loader\\`" /Fe`"$root\build\EawAccess.asi`" /link /DLL /DEBUG /OPT:REF /OPT:ICF /PDBALTPATH:%_PDB% user32.lib version.lib"
    cmd /c $cmd
    if ($LASTEXITCODE -ne 0) { throw "loader build failed ($LASTEXITCODE)" }
    Write-Host "Built $root\build\EawAccess.asi"
}

if ($Launcher) { BuildLauncher }
