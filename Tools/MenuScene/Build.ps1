# Makes the scene of the main menu (Assets/Maps/MainMenu.map) from the level (Assets/Maps/Chapel.map): see MenuScene.cs.
# Run from any folder after the level changes:  powershell -ExecutionPolicy Bypass -File Tools/MenuScene/Build.ps1
# Then bake its light:  Abomination.exe --bake --map=Maps/MainMenu.map
# Windows PowerShell 5.1 compiles the C# file on the fly (Add-Type).

$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
Add-Type -ReferencedAssemblies System.Drawing `
         -Path (Join-Path $PSScriptRoot "MenuScene.cs"), (Join-Path $PSScriptRoot "Visibility.cs"),
               (Join-Path $PSScriptRoot "CutAway.cs")
[MenuScene]::Run((Join-Path $repositoryRoot "Assets\Maps\Chapel.map"), (Join-Path $repositoryRoot "Assets\Maps\MainMenu.map"))
