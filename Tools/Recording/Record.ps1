# Records a short film of the game (MP4, 30 frames per second, no sound), to look at something that moves without the game:
# on a phone, for the README. The game plays by itself, frame by frame, with nobody at the controls (see
# LaunchOptions::recordedSeconds); Blender makes the film of its pictures.
#
#   .\Record.ps1 -Film Crows.mp4 -Seconds 8 -Start "384,-2400,-22,90,12"     the level, from there (see --start)
#   .\Record.ps1 -Film Menu.mp4                                              the scene of the main menu
param(
    [Parameter(Mandatory)] [string]$Film,
    [int]$Seconds = 8,
    [string]$Start = "",
    [int]$Height = 1080,
    [string]$Blender = "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe")

$ErrorActionPreference = "Stop"
$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$binaries = Join-Path $repositoryRoot "Build\windows-msvc\Binaries\Release"
$frames = Join-Path $binaries "Recording"

# The pictures of the last recording: only what the game itself writes there.
if (Test-Path $frames) { Get-ChildItem $frames -Filter "Frame????.png" | Remove-Item }

$gameArguments = @("--record=$Seconds")
if ($Start) { $gameArguments += "--start=$Start" }
Start-Process (Join-Path $binaries "Abomination.exe") -ArgumentList $gameArguments -Wait

$filmPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Film)
$script = Join-Path $PSScriptRoot "MakeFilm.py"
& $Blender -b --factory-startup --python-exit-code 1 --python $script -- $frames $filmPath 30 $Height | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Blender could not make the film." }
Get-ChildItem $frames -Filter "Frame????.png" | Remove-Item
Write-Host "Film: $filmPath ($([math]::Round((Get-Item $filmPath).Length / 1MB, 1)) MB)"
