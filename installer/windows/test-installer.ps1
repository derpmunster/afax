# Installs, updates and removes the finished Windows installer on a throwaway machine and checks
# what is there after each step. It writes to Program Files: never run it on a PC you use.
param(
    [Parameter(Mandatory)] [string] $Setup,      # the installer
    [Parameter(Mandatory)] [string] $OldSetup,   # the same, built with a lower version number
    [Parameter(Mandatory)] [string] $OldZip,     # an unpacked release zip from before the installers
    [Parameter(Mandatory)] [string] $Version,
    [Parameter(Mandatory)] [string] $FlHost,     # afax_fl_host.exe
    [Parameter(Mandatory)] [string] $Pluginval
)
$ErrorActionPreference = 'Stop'

$vst3 = "$env:CommonProgramFiles\VST3\AfAX.vst3"
$clap = "$env:CommonProgramFiles\CLAP\AfAX.clap"
$app = "$env:ProgramFiles\AfAX"
$imageLine = "$env:ProgramFiles\Image-Line"
$fl = @("$imageLine\FL Studio 2025", "$imageLine\FL Studio 2026")
$flPlugin = $fl | ForEach-Object { "$_\Plugins\Fruity\Effects\AfAX\AfAX_x64.dll" }
$menu = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\ÄfÄX"
$uninstallKey = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{8D0E3B5C-6A41-4C0B-9E57-2F6C1A7D94E3}_is1'
$mine = "$([Environment]::GetFolderPath('MyDocuments'))\AfAX\Presets\iikuu\My preset.afaxpreset"
$failed = 0

function Check([bool] $ok, [string] $what) {
    if ($ok) { Write-Host "  ok    $what" } else { Write-Host "::error::$what"; $script:failed++ }
}
function Run([string] $exe, [string[]] $arguments) {
    (Start-Process -FilePath $exe -ArgumentList $arguments -Wait -PassThru).ExitCode
}
function Install([string] $exe, [string[]] $more = @()) {
    $log = "$env:RUNNER_TEMP\install.log"
    $code = Run $exe (@('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$log`"") + $more)
    if ($code -ne 0) { Get-Content $log | Select-Object -Last 40 | Write-Host }
    $code
}
function Remove-Afax {
    $code = Run "$app\unins000.exe" @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART')
    # The uninstaller hands over to a copy of itself, which takes a moment to clear the last files.
    for ($k = 0; $k -lt 40 -and (Test-Path $app); $k++) { Start-Sleep -Milliseconds 250 }
    $code
}
function Vst3Binary { "$vst3\Contents\x86_64-win\AfAX.vst3" }
function CheckAll([string] $wanted) {
    foreach ($f in @((Vst3Binary), $clap, "$app\LICENSE.txt", "$app\THIRD_PARTY_NOTICES.txt",
                     "$app\Manual\AFAX_Manual.pdf", "$app\Manual\AFAX_QuickStart.pdf", "$app\Manual\AFAX_Preset_Reference.pdf",
                     "$menu\Quick Start.lnk", "$menu\Manual.lnk", "$menu\Preset Reference.lnk") + $flPlugin) {
        Check (Test-Path -LiteralPath $f -PathType Leaf) $f
    }
    foreach ($f in @(Vst3Binary) + $flPlugin) {
        $have = (Get-Item -LiteralPath $f).VersionInfo.ProductVersion
        Check ($have -like "$Version*") "version $have of $f"
    }
    $entry = Get-ItemProperty $uninstallKey
    Check ($entry.DisplayName -eq 'ÄfÄX') "listed in Windows as $($entry.DisplayName)"
    Check ($entry.DisplayVersion -eq $wanted) "listed with version $($entry.DisplayVersion)"
}
function CheckNothing {
    foreach ($f in @($vst3, $clap, $app, $menu, $uninstallKey) + ($fl | ForEach-Object { "$_\Plugins\Fruity\Effects\AfAX" })) {
        Check (-not (Test-Path -LiteralPath $f)) "gone: $f"
    }
    Check ((Test-Path $mine) -and (Get-Content $mine) -eq 'mine') 'my own preset is still there'
}

foreach ($f in $fl) {
    New-Item -ItemType Directory -Force "$f\Plugins\Fruity\Effects" | Out-Null
    Set-Content "$f\FL64.exe" 'stand-in'
}
New-Item -ItemType Directory -Force (Split-Path $mine) | Out-Null
Set-Content $mine 'mine'

Write-Host '== A clean machine'
Check ((Install $Setup) -eq 0) 'installs without a question'
CheckAll $Version
& $Pluginval --strictness-level 5 --validate-in-process --timeout-ms 300000 $vst3 | Select-Object -Last 3 | Write-Host
Check ($LASTEXITCODE -eq 0) 'pluginval accepts the installed VST3'
& $FlHost $flPlugin[1] | Select-Object -Last 3 | Write-Host
Check ($LASTEXITCODE -eq 0) 'the installed FL Studio plugin works in the test host'

Write-Host '== Removing it'
Check ((Remove-Afax) -eq 0) 'removes itself without a question'
CheckNothing

Write-Host '== Over a version copied by hand from a zip'
Copy-Item -Recurse "$OldZip\AfAX.vst3" $vst3
Set-Content "$vst3\Contents\left over.txt" 'from an older version'
New-Item -ItemType Directory -Force (Split-Path $clap) | Out-Null
Copy-Item "$OldZip\AfAX.clap" $clap
Copy-Item -Recurse "$OldZip\FL Studio\AfAX" "$($fl[1])\Plugins\Fruity\Effects\AfAX"
Check ((Install $Setup) -eq 0) 'installs'
CheckAll $Version
Check (-not (Test-Path "$vst3\Contents\left over.txt")) 'nothing of the old VST3 is left'
Check ((Remove-Afax) -eq 0) 'removes itself'
CheckNothing

Write-Host '== Over an earlier installer, and over a VST3 that is a single file'
Set-Content $vst3 'an old single-file plugin'
Check ((Install $OldSetup) -eq 0) 'the earlier one installs'
CheckAll '0.0.1'
Set-Content "$app\AfAX.exe" 'the app of the first test versions'
Check ((Install $Setup) -eq 0) 'the new one installs over it'
Check (-not (Test-Path "$app\AfAX.exe")) 'the app of the first test versions is gone'
CheckAll $Version
$entries = @(Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' | Where-Object { $_.GetValue('DisplayName') -like '*f*X' -and $_.GetValue('DisplayName') -eq 'ÄfÄX' })
Check ($entries.Count -eq 1) "listed $($entries.Count) time in Windows"

Write-Host '== While a music program has it open'
$before = (Get-Item (Vst3Binary)).LastWriteTimeUtc
$holder = [IO.File]::Open((Vst3Binary), 'Open', 'Read', 'Read')
$code = Install $OldSetup @('/NOCLOSEAPPLICATIONS')
$holder.Close()
Check ($code -ne 0) "stops (exit code $code)"
Check ((Get-Item (Vst3Binary)).LastWriteTimeUtc -eq $before) 'the plugin was not touched'
Check ((Get-ItemProperty $uninstallKey).DisplayVersion -eq $Version) 'the installed version is still the same'
Check ((Remove-Afax) -eq 0) 'removes itself'
CheckNothing

Write-Host '== Only one format'
Check ((Install $Setup @('/COMPONENTS="clap"')) -eq 0) 'installs'
Check (Test-Path $clap) 'the CLAP plugin is there'
foreach ($f in @($vst3) + $flPlugin) { Check (-not (Test-Path $f)) "not there: $f" }
Check ((Remove-Afax) -eq 0) 'removes itself'
CheckNothing

Write-Host '== Without FL Studio'
Remove-Item -Recurse -Force $imageLine
Check ((Install $Setup) -eq 0) 'installs'
Check (Test-Path (Vst3Binary)) 'the VST3 plugin is there'
Check (-not (Test-Path $imageLine)) 'no FL Studio folder was made up'
Check ((Remove-Afax) -eq 0) 'removes itself'
CheckNothing

Remove-Item -Recurse -Force "$([Environment]::GetFolderPath('MyDocuments'))\AfAX"
if ($failed) { Write-Host "$failed checks failed"; exit 1 }
Write-Host 'The Windows installer passed every check.'
