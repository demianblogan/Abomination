# The preview of the buildings of the town (see Houses.cs and Outbuildings.cs): builds a map of its own with them and a
# page to look at it in 3D in the browser, without the game (plain WebGL, no library):
#   -Set houses        the nine houses A1..C3: Build/HousePreview/Houses.html
#   -Set chapel        the chapel with its bell tower: Build/HousePreview/Chapel.html
#   -Set town          the plan of the town from above: Build/HousePreview/Town.svg
#   -Set outbuildings  the sheds, the stable, the smithy, the warehouse, the mill, the boathouse and the bridge:
#                      Build/HousePreview/Outbuildings.html
# Run from any folder:  powershell -ExecutionPolicy Bypass -File Tools/LevelBuilder/Preview.ps1 -Set outbuildings
param(
    [ValidateSet("houses", "outbuildings", "town", "chapel")]
    [string]$Set = "houses"
)
$ErrorActionPreference = "Stop"
if ($Set -eq "town")
{
    # The plan of the town from above (see Town.cs): Build/HousePreview/Town.svg.
    $root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
    Add-Type -Path (Join-Path $PSScriptRoot "LevelBuilder.cs"), (Join-Path $PSScriptRoot "Terrain.cs"),
                   (Join-Path $PSScriptRoot "Streets.cs"), (Join-Path $PSScriptRoot "Houses.cs"),
                   (Join-Path $PSScriptRoot "Outbuildings.cs"), (Join-Path $PSScriptRoot "Town.cs"),
                   (Join-Path $PSScriptRoot "Props.cs"), (Join-Path $PSScriptRoot "Forest.cs")
    [Town]::WritePlan((Join-Path $root "Build\HousePreview\Town.svg"))
    [Forest]::AddToPlan((Join-Path $root "Build\HousePreview\Town.svg"))
    return
}
$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$outputDirectory = Join-Path $repositoryRoot "Build\HousePreview"
$name = if ($Set -eq "houses") { "Houses" } elseif ($Set -eq "chapel") { "Chapel" } else { "Outbuildings" }
$mapPath = Join-Path $outputDirectory "$name.map"
Add-Type -Path (Join-Path $PSScriptRoot "LevelBuilder.cs"), (Join-Path $PSScriptRoot "Houses.cs"),
               (Join-Path $PSScriptRoot "Outbuildings.cs"), (Join-Path $PSScriptRoot "ChapelShell.cs"),
               (Join-Path $PSScriptRoot "ChapelExterior.cs"), (Join-Path $PSScriptRoot "ChapelInterior.cs"),
               (Join-Path $PSScriptRoot "BellTower.cs")
$labels = if ($Set -eq "chapel") { [ChapelShell]::RunPreview($mapPath) } else { [Houses]::RunPreview($mapPath, $Set) }
$mapText = [IO.File]::ReadAllText($mapPath)

# Every texture the map uses, put into the page itself (base64), with its size: the page needs it for the texture
# coordinates.
Add-Type -AssemblyName System.Drawing
$names = [regex]::Matches($mapText, '\) (Episode1/[A-Za-z_]+) \[') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
$entries = foreach ($texture in $names)
{
    $path = Join-Path $repositoryRoot "Assets\Textures\$texture.png"
    $image = [System.Drawing.Image]::FromFile($path)
    $data = "data:image/png;base64," + [Convert]::ToBase64String([IO.File]::ReadAllBytes($path))
    "'$texture': { width: $($image.Width), height: $($image.Height), data: '$data' }"
    $image.Dispose()
}
$page = [IO.File]::ReadAllText((Join-Path $PSScriptRoot "Preview.html"))
$page = $page.Replace("/*TITLE*/", $name).Replace('/*MAP*/``', '`' + $mapText.Replace('`', '') + '`')
$page = $page.Replace("/*TEXTURES*/{}", "{" + ($entries -join ",`n") + "}").Replace("/*LABELS*/[]", $labels)
$pagePath = Join-Path $outputDirectory "$name.html"
[IO.File]::WriteAllText($pagePath, $page, (New-Object Text.UTF8Encoding($false)))
Write-Host "Preview written to $pagePath"
