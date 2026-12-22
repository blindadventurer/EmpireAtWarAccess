# Runs the installer on made-up copies of the game under build\setup-test and checks what it
# writes. The real game, its data and its settings are only read (StarWarsG.exe is copied from it), so it may run while the player plays. The cases do not depend on each other and
# run at the same time, each with its own game copy and its own TEMP; about half a minute in all.
# Usage: pwsh -File tools\installer\test-setup.ps1 -Zip release\EmpireAtWarAccess-<version>.zip [-Only install,collect] [-NoBuild]
param(
    [Parameter(Mandatory = $true)][string]$Zip,
    [string]$Game = 'S:\SteamLibrary\steamapps\common\Star Wars Empire at War',
    [string[]]$Only,
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$root = Split-Path (Split-Path $here)
$Zip = (Resolve-Path -LiteralPath $Zip).Path
$base = Join-Path $root 'build\setup-test'
$exe = Join-Path $base 'EmpireAtWarAccess-Setup.exe'
$next = Join-Path $base 'EmpireAtWarAccess-Setup-next.exe'
New-Item -ItemType Directory -Force $base | Out-Null

if (-not $NoBuild) {
    # The installer, and the same one calling itself 99.0 for the self-update.
    $text = [IO.File]::ReadAllText("$here\setup.cpp") -replace 'kSetupVersion\[\] = L"[0-9.]+"', 'kSetupVersion[] = L"99.0"'
    [IO.File]::WriteAllText("$base\setup-next.cpp", $text, (New-Object Text.UTF8Encoding $false))
    $jobs = @(
        (Start-ThreadJob { & "$using:here\build-setup.ps1" -OutExe $using:exe -AsInvoker *>&1 }),
        (Start-ThreadJob { & "$using:here\build-setup.ps1" -OutExe $using:next -AsInvoker -Source "$using:base\setup-next.cpp" *>&1 }))
    $jobs | Wait-Job | ForEach-Object { if ($_.State -ne 'Completed') { throw "build failed: $(Receive-Job $_ -ErrorAction SilentlyContinue)" } }
}

# What every case gets: its folder $T, a game copy $R (corruption), Setup, Check.
$common = {
    param($T, $exe, $game)
    $ErrorActionPreference = 'Stop'
    $script:results = [Collections.Generic.List[string]]::new()
    function Check([bool]$ok, [string]$what) { $script:results.Add($(if ($ok) { "  ok    $what" } else { "  FAIL  $what" })) }
    function Setup([string[]]$a, [string]$program = $exe) {
        $i = [Diagnostics.ProcessStartInfo]::new($program)
        $i.UseShellExecute = $false
        foreach ($x in $a) { $i.ArgumentList.Add($x) }
        $i.Environment['TEMP'] = $i.Environment['TMP'] = "$T\temp"
        $i.Environment['LOCALAPPDATA'] = "$T\local"
        $p = [Diagnostics.Process]::Start($i)
        if (-not $p.WaitForExit(50000)) { $p.Kill(); throw "setup hangs: $a" }
        $script:exit = $p.ExitCode
        return [IO.File]::ReadAllText("$T\temp\EmpireAtWarAccess-setup.log")
    }
    function Hash([string]$p) { if (Test-Path -LiteralPath $p) { (Get-FileHash -LiteralPath $p).Hash } else { '' } }
    $R = "$T\game\corruption"; $lnk = "$T\desktop\Empire at War Access.lnk"
    foreach ($d in $R, "$T\game\GameData", "$T\temp", "$T\desktop", "$T\local\CrashDumps", "$T\local\EawAccessLauncher", "$T\data\Save") { New-Item -ItemType Directory -Force $d | Out-Null }
    Copy-Item -LiteralPath "$game\corruption\StarWarsG.exe" $R
    [IO.File]::WriteAllText("$R\swfoc.exe", 'stub')
    [IO.File]::WriteAllText("$T\game\GameData\StarWarsG.exe", 'the base game')
}

$cases = [ordered]@{}
$cases['install'] = {
    $before = Hash "$R\StarWarsG.exe"
    $log = Setup @('/auto', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$zip")
    $want = & "$env:SystemRoot\System32\tar.exe" -tf $zip | Where-Object { $_ -notlike '*/' }
    Check ($log -match 'установлен в папку') 'fresh install reports success'
    Check (-not ($want | Where-Object { -not (Test-Path -LiteralPath "$R\$_") })) "all $($want.Count) files of the zip are there"
    $rec = [IO.File]::ReadAllText("$R\scripts\EawAccess\install.txt")
    Check (($rec -split "`r`n" | Where-Object { $_ -like 'file=*' }).Count -eq $want.Count) 'install.txt names every file'
    Check ($log -notmatch 'ещё не проверялся') 'the proven game build brings no warning'
    $target = (New-Object -ComObject WScript.Shell).CreateShortcut($lnk).TargetPath
    Check ($target -like '*\game\corruption\scripts\EawAccess\launcher\EawLauncher.exe' -and (Test-Path -LiteralPath $target)) 'the desktop shortcut opens the launcher'
    # an update from a version that had one file more, with the player's own state kept
    [IO.File]::WriteAllText("$R\scripts\EawAccess\old-data.ini", 'x')
    [IO.File]::WriteAllText("$R\scripts\EawAccess\language.txt", 'en')
    [IO.File]::WriteAllText("$R\scripts\EawAccess\install.txt", ($rec -replace 'version=[^\r]+', 'version=0.0.1') + "file=scripts\EawAccess\old-data.ini`r`nfile=..\outside.txt`r`n")
    [IO.File]::WriteAllText("$T\game\outside.txt", 'not ours')
    Remove-Item -LiteralPath "$R\winmm.dll"
    $log = Setup @('/auto', "/game:$R", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$zip")
    Check ($log -match 'Обновить до версии' -and $log -match 'Часть файлов мода пропала') 'an update names the version and the missing file'
    Check (-not (Test-Path "$R\scripts\EawAccess\old-data.ini")) 'a file the new version lacks is gone'
    Check ((Test-Path "$R\winmm.dll") -and (Test-Path "$R\scripts\EawAccess\language.txt")) 'the loader is back, the player''s language kept'
    $log = Setup @('/auto', "/game:$T\game\GameData", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$zip")
    Check ($log -match 'Переустановить версию') 'the same version is offered as a reinstall'
    # a folder link inside the mod's folder: removal must not reach through it
    New-Item -ItemType Directory "$T\elsewhere" | Out-Null; [IO.File]::WriteAllText("$T\elsewhere\mine.txt", 'keep')
    New-Item -ItemType Junction -Path "$R\scripts\EawAccess\link" -Target "$T\elsewhere" | Out-Null
    $log = Setup @('/auto', '/uninstall', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop")
    Check (Test-Path "$T\elsewhere\mine.txt") 'removal does not follow a folder link'
    Check ($log -match 'удалены\. Сама игра' -and -not (Test-Path "$R\winmm.dll") -and -not (Test-Path "$R\scripts") -and -not (Test-Path $lnk)) 'removal leaves nothing of the mod'
    Check ((Hash "$R\StarWarsG.exe") -eq $before -and (Test-Path "$T\game\outside.txt")) 'the game file and a file outside corruption are untouched'
}
$cases['foreign'] = {
    [IO.File]::WriteAllText("$R\winmm.dll", 'another mod')
    New-Item -ItemType Directory "$R\scripts" | Out-Null
    [IO.File]::WriteAllText("$R\scripts\other.asi", 'another mod')
    $log = Setup @('/auto', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$zip")
    Check ($log -match 'уже есть другой файл winmm\.dll' -and (Test-Path "$R\winmm.dll.before-access")) 'a foreign winmm.dll is asked about and kept'
    $null = Setup @('/auto', '/uninstall', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop")
    Check ([IO.File]::ReadAllText("$R\winmm.dll") -eq 'another mod' -and -not (Test-Path "$R\winmm.dll.before-access")) 'removal puts it back'
    Check ((Test-Path "$R\scripts\other.asi") -and -not (Test-Path "$R\scripts\EawAccess.asi")) 'another mod''s asi stays'
}
$cases['byhand'] = {
    & "$env:SystemRoot\System32\tar.exe" -xf $zip -C $R
    [IO.File]::WriteAllBytes("$R\StarWarsG.exe", [Text.Encoding]::ASCII.GetBytes('MZ' + 'x' * 5000))
    $log = Setup @('/auto', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$zip")
    Check ($log -match 'Обновить до версии' -and $log -match 'отличается от того') 'a hand-made install is updated, an unknown game build asked about'
    Remove-Item "$R\scripts\EawAccess\install.txt"
    $null = Setup @('/auto', '/uninstall', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop")
    Check (-not (Test-Path "$R\winmm.dll") -and -not (Test-Path "$R\scripts")) 'it is removed without install.txt too'
    $log = Setup @('/auto', '/uninstall', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop")
    Check ($log -match 'Мод не установлен') 'removing twice says so'
    New-Item -ItemType Directory "$T\empty" | Out-Null
    $log = Setup @('/auto', "/game:$T\empty", "/source:$zip")
    Check ($log -match 'Игра не найдена') 'a folder without the game is refused'
}
$cases['collect'] = {
    $user = Split-Path $env:USERPROFILE -Leaf
    $null = Setup @('/auto', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$zip")
    [IO.File]::WriteAllText("$R\scripts\EawAccess.log", "2026-01-01 EawAccess loader loaded | exe=C:\Users\$user\x`r`n" + "C:\\Users\\$($user.ToUpper())\\y on $env:COMPUTERNAME; C:/users/$user/z; C:\Users\${user}2\other $env:COMPUTERNAME\$user S-1-5-21-1-22-333-1001`r`n")
    [IO.File]::WriteAllText("$T\local\EawAccessLauncher\launcher.log", "path C:\Users\$user\AppData`r`n")
    [IO.File]::WriteAllText("$T\local\EawAccessLauncher\settings.json", '{}')
    [IO.File]::WriteAllText("$T\data\Save\Saved Game 1.sav", 'save')
    [IO.File]::WriteAllText("$R\scripts\EawAccess\language.txt", 'en')
    New-Item -ItemType Directory "$R\Mods\SomeMod" | Out-Null
    # a real small dump, of this PowerShell, under the game's name
    $sig = '[DllImport("dbghelp.dll", SetLastError = true)] public static extern bool MiniDumpWriteDump(IntPtr p, int id, IntPtr f, int type, IntPtr a, IntPtr b, IntPtr c);'
    $dbg = Add-Type -MemberDefinition $sig -Name Dbg -Namespace EawTest -PassThru
    $dump = "$T\local\CrashDumps\StarWarsG.exe.124.dmp"
    $f = [IO.File]::Create($dump); $me = [Diagnostics.Process]::GetCurrentProcess()
    $null = $dbg::MiniDumpWriteDump($me.Handle, $me.Id, $f.SafeFileHandle.DangerousGetHandle(), 1, 0, 0, 0)  # 1: with data segments
    $f.Dispose(); $dump = Get-Item $dump
    [IO.File]::WriteAllText("$T\local\CrashDumps\StarWarsG.exe.123.dmp", 'not a dump')
    # the log is held open for writing, as the game holds its own
    $held = [IO.File]::Open("$R\scripts\EawAccess.log", 'Append', 'Write', 'ReadWrite')
    try { $log = Setup @('/auto', "/collectto:$T\out", "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop") } finally { $held.Dispose() }
    $made = @(Get-ChildItem "$T\out" -Filter 'EmpireAtWarAccess-logs-*.zip')
    Check ($made.Count -eq 1) 'one zip is made'
    New-Item -ItemType Directory "$T\unzipped" | Out-Null
    & "$env:SystemRoot\System32\tar.exe" -xf $made[0].FullName -C "$T\unzipped"
    $have = (Get-ChildItem "$T\unzipped").Name
    foreach ($n in 'EawAccess.log', 'system-info.txt', 'launcher.log', 'launcher-settings.json', 'mod-language.txt', 'setup-installed.log', 'setup-this-run.log', 'dump-StarWarsG.exe.123.dmp') {
        Check ($have -contains $n) "the zip holds $n"
    }
    Check (-not ($have -like '*Save*') -and $have -notcontains 'mod-install.txt') 'no saves in it'
    $texts = Get-ChildItem "$T\unzipped" -Exclude '*.dmp' | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }
    $all = $texts -join "`n"
    Check ($all -match 'SomeMod;') 'the game mods are listed'
    Check ($all -notmatch "(?i)[\\/]$([regex]::Escape($user))(?![\w-])") 'the user name is masked in every text'
    Check ($all -notmatch [regex]::Escape($env:COMPUTERNAME)) 'the computer name is masked'
    Check ($all -notmatch 'S-1-5-21-\d') 'the account identifier is masked'
    Check ($all.Contains("Users\${user}2\other")) 'another name that begins the same is left alone'
    if ($dump) {
        $small = Get-Item "$T\unzipped\dump-$($dump.Name)"
        Check ($small.Length -lt $dump.Length) "the dump got smaller: $([int]($dump.Length / 1MB)) MB to $([Math]::Round($small.Length / 1MB, 1)) MB, zip $([Math]::Round($made[0].Length / 1MB, 1)) MB"
        # every kept memory range holds the original's bytes
        $a = [IO.File]::ReadAllBytes($dump.FullName); $b = [IO.File]::ReadAllBytes($small.FullName)
        $ranges = {
            param($d)
            $dir = [BitConverter]::ToUInt32($d, 12); $map = @{}
            for ($i = 0; $i -lt [BitConverter]::ToUInt32($d, 8); $i++) {
                if ([BitConverter]::ToUInt32($d, $dir + 12 * $i) -ne 5) { continue }
                $at = [BitConverter]::ToUInt32($d, $dir + 12 * $i + 8)
                for ($k = 0; $k -lt [BitConverter]::ToUInt32($d, $at); $k++) {
                    $e = $at + 4 + 16 * $k
                    $map["$([BitConverter]::ToUInt64($d, $e))"] = @([BitConverter]::ToUInt32($d, $e + 8), [BitConverter]::ToUInt32($d, $e + 12))
                }
            }
            $map
        }
        $ma = & $ranges $a; $mb = & $ranges $b; $bad = 0; $sha = [Security.Cryptography.SHA256]::Create()
        foreach ($k in $mb.Keys) {
            $x = $ma[$k]; $y = $mb[$k]
            if (-not $x -or $x[0] -ne $y[0] -or [Convert]::ToBase64String($sha.ComputeHash($a, $x[1], $x[0])) -ne [Convert]::ToBase64String($sha.ComputeHash($b, $y[1], $y[0]))) { $bad++ }
        }
        Check ($mb.Count -gt 0 -and $bad -eq 0) "$($mb.Count) of $($ma.Count) memory ranges kept, all as in the original"
    }
}
$cases['selfupdate'] = {
    $dir = "$T\EmpireAtWarAccess-9.9.9"
    New-Item -ItemType Directory $dir | Out-Null
    & "$env:SystemRoot\System32\tar.exe" -xf $zip -C $dir
    $mine = "$T\EmpireAtWarAccess-Setup.exe"
    Copy-Item $exe $mine
    $sha = (Get-FileHash $next).Hash.ToLower(); $size = (Get-Item $next).Length
    [IO.File]::WriteAllText("$dir\scripts\EawAccess\setup.txt", "version=99.0`r`nsha256=$('0' * 64)`r`nsize=$size`r`n")
    $log = Setup @('/auto', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$dir", "/setupsource:$next") $mine
    Check ($log -match 'self-update FAILED: sha256' -and $log -match 'установлен в папку') 'an installer with a wrong hash is not run, the install goes on'
    [IO.File]::WriteAllText("$dir\scripts\EawAccess\setup.txt", "version=99.0`r`nsha256=$sha`r`nsize=$size`r`n")
    $null = Setup @('/auto', "/game:$T\game", "/appdata:$T\data", "/desktop:$T\desktop", "/source:$dir", "/setupsource:$next") $mine
    for ($i = 0; $i -lt 60; $i++) {  # the new installer runs on after the old one ended
        Start-Sleep -Milliseconds 250
        $log = try { [IO.File]::ReadAllText("$T\temp\EmpireAtWarAccess-setup.log") } catch { '' }
        if ($log -match 'setup 99\.0' -and $log -match 'tell:') { break }
    }
    Check ($log -match 'setup 99\.0 .* updated from' -and $log -match 'Установщик обновился' -and $log -match 'установлен в папку') 'the newer installer takes over and installs'
    Check ((Get-Item $mine).VersionInfo.ProductVersion -eq '99.0' -and -not (Test-Path "$mine.old")) 'it took the old one''s place'
}
$cases['github'] = {  # /check needs a published release
    $log = Setup @('/check')
    Check ($exit -eq 0 -and $log -match 'check ok') "the newest release is found on GitHub and unpacks: $([regex]::Match($log, 'latest [^\r]+').Value)"
    $log = Setup @('/check', '/repo:blindadventurer/no-such-repository')
    Check ($exit -eq 1 -and $log -match 'check FAILED') 'a missing repository ends with an error'
    $log = Setup @('/find')
    Check ($exit -eq 0 -and $log -match 'found the game \(Steam') 'the installed game is found in Steam''s libraries'
}

$Only = @($Only -split ',' | Where-Object { $_ })  # pwsh -File hands "a,b" over as one string
$names = @($cases.Keys | Where-Object { -not $Only -or $Only -contains $_ })
if (-not $names -or @($Only | Where-Object { $_ -notin $cases.Keys })) { throw "unknown case in -Only: $Only" }
$sandbox = Join-Path $base 'cases'
if (Test-Path -LiteralPath $sandbox) { Remove-Item -LiteralPath $sandbox -Recurse -Force }
$clock = [Diagnostics.Stopwatch]::StartNew()
$running = foreach ($n in $names) {
    Start-ThreadJob -Name $n -ThrottleLimit 4 -ArgumentList $common.ToString(), $cases[$n].ToString(), "$sandbox\$n", $exe, $next, $Zip, $Game -ScriptBlock {
        param($commonText, $caseText, $T, $exe, $next, $zip, $game)
        . ([scriptblock]::Create($commonText)) $T $exe $game
        $took = [Diagnostics.Stopwatch]::StartNew()
        try { . ([scriptblock]::Create($caseText)) } catch { Check $false "stopped: $_ $($_.InvocationInfo.PositionMessage)" }
        $script:results
        "        $([int]$took.Elapsed.TotalSeconds) s"
    }
}
$failures = 0
foreach ($j in $running) {
    $out = @($j | Wait-Job | Receive-Job)
    Write-Host "$($j.Name)"
    $out | ForEach-Object { Write-Host $_ }
    if (-not $out) { $failures++; Write-Host '  FAIL  no result' }
    $failures += @($out | Where-Object { $_ -like '  FAIL*' }).Count
}
Write-Host "$(if ($failures) { "$failures FAILED" } else { 'All checks pass' }), $([int]$clock.Elapsed.TotalSeconds) s"
exit $(if ($failures) { 1 } else { 0 })
