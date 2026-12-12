# The preview of the houses of the town (see Houses.cs): builds a map of its own with the nine templates and a page to look
# at it in 3D in the browser, without the game: Build/HousePreview/Houses.html (plain WebGL, no library).
# Run from any folder:  powershell -ExecutionPolicy Bypass -File Tools/LevelBuilder/Preview.ps1
$ErrorActionPreference = "Stop"
$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$outputDirectory = Join-Path $repositoryRoot "Build\HousePreview"
$mapPath = Join-Path $outputDirectory "Houses.map"
Add-Type -Path (Join-Path $PSScriptRoot "LevelBuilder.cs"), (Join-Path $PSScriptRoot "Houses.cs")
$labels = [Houses]::RunPreview($mapPath)
$mapText = [IO.File]::ReadAllText($mapPath)

# Every texture the map uses, put into the page itself (base64), with its size: the page needs it for the texture
# coordinates.
Add-Type -AssemblyName System.Drawing
$names = [regex]::Matches($mapText, '\) (Episode1/[A-Za-z_]+) \[') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
$entries = foreach ($name in $names)
{
    $path = Join-Path $repositoryRoot "Assets\Textures\$name.png"
    $image = [System.Drawing.Image]::FromFile($path)
    $data = "data:image/png;base64," + [Convert]::ToBase64String([IO.File]::ReadAllBytes($path))
    "'$name': { width: $($image.Width), height: $($image.Height), data: '$data' }"
    $image.Dispose()
}
$page = [IO.File]::ReadAllText((Join-Path $PSScriptRoot "Preview.html"))
$page = $page.Replace("/*TITLE*/", "Houses A1-C3").Replace('/*MAP*/``', '`' + $mapText.Replace('`', '') + '`')
$page = $page.Replace("/*TEXTURES*/{}", "{" + ($entries -join ",`n") + "}").Replace("/*LABELS*/[]", $labels)
$pagePath = Join-Path $outputDirectory "Houses.html"
[IO.File]::WriteAllText($pagePath, $page, (New-Object Text.UTF8Encoding($false)))
Write-Host "Preview written to $pagePath"
