# Builds the parts of maps made by code (see LevelBuilder.cs) and writes them into their layers of the maps.
# Run from any folder:  powershell -ExecutionPolicy Bypass -File Tools/LevelBuilder/Build.ps1
# Close the map in TrenchBroom first, or reload it there afterwards: TrenchBroom would write its own copy over this one.
# Windows PowerShell 5.1 compiles the C# files on the fly (Add-Type).

$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Add-Type -Path (Join-Path $PSScriptRoot "LevelBuilder.cs"), (Join-Path $PSScriptRoot "ChapelShell.cs"), (Join-Path $PSScriptRoot "ChapelExterior.cs"),
               (Join-Path $PSScriptRoot "ChapelInterior.cs"), (Join-Path $PSScriptRoot "BellTower.cs"),
               (Join-Path $PSScriptRoot "Graveyard.cs"), (Join-Path $PSScriptRoot "Courtyard.cs"),
               (Join-Path $PSScriptRoot "Props.cs"), (Join-Path $PSScriptRoot "Terrain.cs"),
               (Join-Path $PSScriptRoot "Shores.cs"), (Join-Path $PSScriptRoot "Streets.cs"),
               (Join-Path $PSScriptRoot "Houses.cs"), (Join-Path $PSScriptRoot "Outbuildings.cs"),
               (Join-Path $PSScriptRoot "Town.cs"), (Join-Path $PSScriptRoot "Forest.cs"), (Join-Path $PSScriptRoot "Lights.cs"), (Join-Path $PSScriptRoot "StreetProps.cs"),
               (Join-Path $PSScriptRoot "Reflections.cs"), (Join-Path $PSScriptRoot "Water.cs")
$chapel = Join-Path $repositoryRoot "Assets\Maps\Chapel.map"
[ChapelShell]::Run($chapel)
[ChapelInterior]::Run($chapel)
[BellTower]::Run($chapel)
[Graveyard]::Run($chapel)
[Courtyard]::Run($chapel)
[Props]::Run($chapel)
[Terrain]::Run($chapel)
[Shores]::Run($chapel)
[Streets]::Run($chapel)
[Town]::Run($chapel)
[Forest]::Run($chapel)
[Lights]::Run($chapel)
[StreetProps]::Run($chapel)
[Water]::Run($chapel)
[Reflections]::Run($chapel)
