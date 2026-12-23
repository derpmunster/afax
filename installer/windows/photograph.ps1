# Clicks through the finished installer on a throwaway machine and saves a picture of every page.
param([Parameter(Mandatory)] [string] $Setup, [Parameter(Mandatory)] [string] $Out)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
New-Item -ItemType Directory -Force $Out | Out-Null
foreach ($year in 2025, 2026) { New-Item -ItemType Directory -Force "$env:ProgramFiles\Image-Line\FL Studio $year\Plugins\Fruity\Effects" | Out-Null }

$setupProcess = Start-Process $Setup -PassThru
$shell = New-Object -ComObject WScript.Shell
function Page([string] $name, [string[]] $keys, [int] $seconds = 2) {
    Start-Sleep $seconds
    [void] $shell.AppActivate('ÄfÄX')
    $area = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $picture = New-Object System.Drawing.Bitmap $area.Width, $area.Height
    [System.Drawing.Graphics]::FromImage($picture).CopyFromScreen($area.Location, [System.Drawing.Point]::Empty, $area.Size)
    $picture.Save("$Out\$name.png")
    foreach ($k in $keys) { [System.Windows.Forms.SendKeys]::SendWait($k); Start-Sleep -Milliseconds 300 }
}
Page '1-welcome' '%n' 5
Page '2-licence' '%a', '%n'
Page '3-what' '%n'
Page '4-fl-studio' '%n'
Page '5-ready' '%i'
Page '6-done' ' ', '%f' 15 # the space unticks the Quick Start
if (-not $setupProcess.WaitForExit(20000)) { Page '7-stuck' @(); $setupProcess.Kill(); throw 'The installer did not finish.' }
