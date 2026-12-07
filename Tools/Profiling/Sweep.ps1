# The render sweep: what every feature of the renderer costs at one place, in one run of the game (see
# Application/RenderSweep.h). Needs no profiler: the game measures the GPU itself.
# Run from any folder:  powershell -ExecutionPolicy Bypass -File Tools/Profiling/Sweep.ps1 -Label nave -Start "384,700,0,90"
#
# 1. Builds the Release game, unless -NoBuild.
# 2. Runs it with --sweep: the view stands still, the features go off one at a time, everything on measured between them
#    (6 seconds a step: about 2 minutes for all of them, less with -Steps).
# 3. Keeps the report as Build/Profiles/<date>-<time>-sweep-<label>.txt and shows it.

param(
    # A word for the file name: "nave", "yard-before".
    [string]$Label = "sweep",

    # Where the player stands, "x,y,z,angle" in map units (see --start in Application/LaunchOptions.h).
    [string]$Start = "",

    # With the flashlight of the player on (see --flashlight).
    [switch]$Flashlight,

    # Only these steps, their keys with commas: "ao,aoread" (see the keys in Application/RenderSweep.cpp). All by default.
    [string]$Steps = "",

    # Measure the game as it is built now.
    [switch]$NoBuild
)

$ErrorActionPreference = "Stop"
$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")

# --- 1. Build -------------------------------------------------------------------------------------------------------------
if (-not $NoBuild)
{
    # The CMake that comes with Visual Studio (see Capture.ps1).
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $visualStudio = & $vswhere -latest -prerelease -property installationPath
    $cmake = Join-Path $visualStudio "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    Push-Location $repositoryRoot
    try
    {
        & $cmake --build --preset release
        if ($LASTEXITCODE -ne 0) { throw "The build failed (exit code $LASTEXITCODE)." }
    }
    finally
    {
        Pop-Location
    }
}

$game = Join-Path $repositoryRoot "Build\windows-msvc\Binaries\Release\Abomination.exe"
if (-not (Test-Path $game)) { throw "$game not found: build the Release configuration first." }

# --- 2. The sweep ---------------------------------------------------------------------------------------------------------
$report = Join-Path (Split-Path $game) "Sweep.txt"
if (Test-Path $report) { Remove-Item $report }

$gameArguments = @(if ($Steps -ne "") { "--sweep=$Steps" } else { "--sweep" })
if ($Start -ne "") { $gameArguments += "--start=$Start" }
if ($Flashlight) { $gameArguments += "--flashlight" }
Write-Host "Running the render sweep. Do not close the game window."
$sweep = Start-Process -FilePath $game -ArgumentList $gameArguments -WorkingDirectory (Split-Path $game) -PassThru -Wait
if ($sweep.ExitCode -ne 0) { throw "The game exited with code $($sweep.ExitCode); see Abomination.log next to it." }
if (-not (Test-Path $report)) { throw "No report was written; see Abomination.log next to the game." }

# --- 3. The report --------------------------------------------------------------------------------------------------------
$profilesDirectory = Join-Path $repositoryRoot "Build\Profiles"
New-Item -ItemType Directory -Force $profilesDirectory | Out-Null
$kept = Join-Path $profilesDirectory ("{0}-sweep-{1}.txt" -f (Get-Date -Format "yyyy-MM-dd-HHmm"), $Label)
Copy-Item $report $kept
Get-Content $kept
Write-Host ""
Write-Host "Saved: $kept"
