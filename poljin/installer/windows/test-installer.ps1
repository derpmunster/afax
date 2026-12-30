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
    Check ((Run $Setup ($silent + "/LOG=`"$env:RUNNER_TEMP\install.log`"")) -eq 0) $round
    foreach ($f in @("$vst3\Contents\x86_64-win\Poljin.vst3", $clap) + ($folders | ForEach-Object { "$_\Poljin_x64.dll" })) {
        Check (Test-Path -LiteralPath $f -PathType Leaf) $f
    }
}
& $FlHost "$($folders[1])\Poljin_x64.dll"
Check ($LASTEXITCODE -eq 0) 'the installed FL Studio plugin works'
Check ((Run $Pluginval @('--strictness-level', '5', '--validate-in-process', "`"$vst3`"")) -eq 0) 'the installed VST3 works'

Check ((Run "$app\unins000.exe" $silent) -eq 0) 'removed'
for ($k = 0; $k -lt 40 -and (Test-Path $app); $k++) { Start-Sleep -Milliseconds 250 }
foreach ($f in @($vst3, $clap, $app) + $folders) { Check (-not (Test-Path -LiteralPath $f)) "gone: $f" }

if ($failed) { Write-Host "$failed failed"; exit 1 }
