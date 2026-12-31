# Installs and removes the finished Windows installer on a throwaway machine and checks what is there after each step.
# It writes to Program Files: never run it on a PC you use. After ÄfÄX's installer/windows/test-installer.ps1.
param(
    [Parameter(Mandatory)] [string] $Setup,
    [Parameter(Mandatory)] [string] $FlHost,     # poljin_fl_host.exe
    [Parameter(Mandatory)] [string] $Pluginval
)
$ErrorActionPreference = 'Stop'

$vst3 = "$env:CommonProgramFiles\VST3\Poljin.vst3"
$clap = "$env:CommonProgramFiles\CLAP\Poljin.clap"
$app = "$env:ProgramFiles\Poljin"
$exe = "$app\Poljin.exe"
$startMenu = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Poljin.lnk"
$group = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Poljin"
$papers = 'Quick-Start', 'Manual', 'Boards-Reference' | ForEach-Object { "$app\Manual\Poljin-$_.pdf" }
$papers += "$app\LICENSE.txt", "$app\THIRD_PARTY_NOTICES.txt"
$desktop = "$env:PUBLIC\Desktop\Poljin.lnk"
$imageLine = "$env:ProgramFiles\Image-Line"
$fl = @("$imageLine\FL Studio 2025", "$imageLine\FL Studio 2026")
$folders = $fl | ForEach-Object { "$_\Plugins\Fruity\Effects\Poljin" }
$failed = 0

function Check([bool] $ok, [string] $what) {
    if ($ok) { Write-Host "  ok    $what" } else { Write-Host "::error::$what"; $script:failed++ }
}
function Run([string] $exe, [string[]] $arguments) {
    (Start-Process -FilePath $exe -ArgumentList $arguments -Wait -PassThru).ExitCode
}

if (Test-Path $imageLine) { throw "There is an FL Studio folder here already: $imageLine" }
$fl | ForEach-Object { New-Item -ItemType Directory -Force "$_\Plugins\Fruity\Effects" | Out-Null }

$silent = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART')
foreach ($round in 'installed', 'installed over itself') {
    # The desktop icon only where it is asked for: the second time.
    $icon = $round -ne 'installed'
    $arguments = $silent + "/LOG=`"$env:RUNNER_TEMP\install.log`""
    if ($icon) { $arguments += '/TASKS=desktopicon' }
    Check ((Run $Setup $arguments) -eq 0) $round
    foreach ($f in @("$vst3\Contents\x86_64-win\Poljin.vst3", $clap, $exe, $startMenu, "$app\Poljin.ico", "$group\Quick Start.lnk") + $papers + ($folders | ForEach-Object { "$_\Poljin_x64.dll" })) {
        Check (Test-Path -LiteralPath $f -PathType Leaf) $f
    }
    Check ((Test-Path -LiteralPath $desktop) -eq $icon) "an icon on the desktop: $icon"
}
& $FlHost "$($folders[1])\Poljin_x64.dll"
Check ($LASTEXITCODE -eq 0) 'the installed FL Studio plugin works'
Check ((Run $Pluginval @('--strictness-level', '5', '--validate-in-process', "`"$vst3`"")) -eq 0) 'the installed VST3 works'

# The app opens its window with no audio device on this machine, and closes like any other program.
$p = Start-Process -FilePath $exe -PassThru
$null = $p.Handle # or its exit code is lost
for ($k = 0; $k -lt 120 -and -not $p.HasExited -and $p.MainWindowHandle -eq 0; $k++) { Start-Sleep -Milliseconds 250; $p.Refresh() }
Check (-not $p.HasExited -and $p.MainWindowTitle -eq 'Poljin') 'the app opens'
Start-Sleep -Seconds 2
if (-not $p.HasExited) { $null = $p.CloseMainWindow() }
Check ($p.WaitForExit(15000) -and $p.ExitCode -eq 0) 'the app closes'
if (-not $p.HasExited) { $p.Kill() }
Check (Test-Path -LiteralPath "$env:APPDATA\Poljin\Poljin.settings") 'the app remembers'

Check ((Run "$app\unins000.exe" $silent) -eq 0) 'removed'
for ($k = 0; $k -lt 40 -and (Test-Path $app); $k++) { Start-Sleep -Milliseconds 250 }
foreach ($f in @($vst3, $clap, $app, $startMenu, $group, $desktop) + $folders) { Check (-not (Test-Path -LiteralPath $f)) "gone: $f" }

if ($failed) { Write-Host "$failed failed"; exit 1 }
