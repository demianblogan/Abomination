# Takes the pictures of the hints of the options and puts them into the game (Assets/UI/Images/Hints). The game goes through
# the scenes by itself (see SourceCode/Application/HintPictures.h); here its pictures get the size of the letter of the hint
# and become JPG files. Needs a Release build; the game takes the screen for about two seconds a picture.
#
#   .\Take.ps1                                  all pictures (after the level or the renderer has changed)
#   .\Take.ps1 -Scenes chromatic-aberration     only some scenes, by their keys, with commas between them
param([string]$Scenes = "", [int]$Quality = 92)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$binaries = Join-Path $repositoryRoot "Build\windows-msvc\Binaries\Release"
$taken = Join-Path $binaries "HintPictures"
$pictures = Join-Path $repositoryRoot "Assets\UI\Images\Hints"
New-Item -ItemType Directory -Force $pictures | Out-Null

# The pictures of the last run: only what the game itself writes there.
if (Test-Path $taken) { Get-ChildItem $taken -Filter "*.png" | Remove-Item }
$argument = if ($Scenes) { "--hint-pictures=$Scenes" } else { "--hint-pictures" }
Start-Process (Join-Path $binaries "Abomination.exe") -ArgumentList $argument -Wait

# Twice the size of the picture in the letter on a screen of 1920 x 1080 (588 x 331): sharp on a 4K screen too.
$width = 1176
$height = 662
$encoder = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq "image/jpeg"
$parameters = New-Object System.Drawing.Imaging.EncoderParameters 1
$parameters.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter `
    ([System.Drawing.Imaging.Encoder]::Quality), ([long]$Quality)

foreach ($file in Get-ChildItem $taken -Filter "*.png") {
    $source = New-Object System.Drawing.Bitmap $file.FullName
    $target = New-Object System.Drawing.Bitmap $width, $height, ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $graphics = [System.Drawing.Graphics]::FromImage($target)
    # A small part of the screen shown large keeps its square pixels: they are what the picture is about.
    $isCloseUp = $source.Width * 2 -le $width
    $graphics.InterpolationMode = if ($isCloseUp) { "NearestNeighbor" } else { "HighQualityBicubic" }
    $graphics.PixelOffsetMode = "Half"
    $attributes = New-Object System.Drawing.Imaging.ImageAttributes
    $attributes.SetWrapMode([System.Drawing.Drawing2D.WrapMode]::TileFlipXY)
    $place = New-Object System.Drawing.Rectangle 0, 0, $width, $height
    $graphics.DrawImage($source, $place, 0, 0, $source.Width, $source.Height, "Pixel", $attributes)
    $graphics.Dispose()
    $target.Save((Join-Path $pictures ($file.BaseName + ".jpg")), $encoder, $parameters)
    $target.Dispose()
    $source.Dispose()
    Write-Host "$($file.BaseName).jpg"
}
