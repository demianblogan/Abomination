# Generates the game textures into Assets/Textures, the HUD icons into Assets/UI/Icons, preview sheets into Build/TexturePreviews and the image of the
# episode palettes into Documentation/Images.
# Run from any folder:  powershell -ExecutionPolicy Bypass -File Tools/TextureGenerator/Generate.ps1
# Windows PowerShell 5.1 compiles TextureGenerator.cs on the fly (Add-Type); System.Drawing writes the PNG files.

$repositoryRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..")
New-Item -ItemType Directory -Force (Join-Path $repositoryRoot "Documentation\Images") | Out-Null
Add-Type -Path (Join-Path $PSScriptRoot "TextureGenerator.cs"), (Join-Path $PSScriptRoot "HouseTextures.cs"),
              (Join-Path $PSScriptRoot "WaterTextures.cs"), (Join-Path $PSScriptRoot "PuddleTextures.cs"),
              (Join-Path $PSScriptRoot "GrassTextures.cs"), (Join-Path $PSScriptRoot "IronTextures.cs"),
              (Join-Path $PSScriptRoot "FogTextures.cs"), (Join-Path $PSScriptRoot "LeafTextures.cs"),
              (Join-Path $PSScriptRoot "CrowTextures.cs"), (Join-Path $PSScriptRoot "MuzzleFlashTextures.cs"),
              (Join-Path $PSScriptRoot "FlyTextures.cs"), (Join-Path $PSScriptRoot "BloodTextures.cs") `
              -ReferencedAssemblies System.Drawing
[TextureGen]::Run((Join-Path $repositoryRoot "Assets\Textures"),
                  (Join-Path $repositoryRoot "Build\TexturePreviews"),
                  (Join-Path $repositoryRoot "Documentation\Images\EpisodePalettes.png"))
[TextureGen]::RunIcons((Join-Path $repositoryRoot "Assets\UI\Icons"),
                       (Join-Path $repositoryRoot "Build\TexturePreviews\HUDIcons.png"))
[TextureGen]::RunWeaponIcons((Join-Path $repositoryRoot "Assets\UI\Icons"),
                             (Join-Path $repositoryRoot "Build\TexturePreviews\WeaponIcons.png"))
[TextureGen]::RunLetterIcon((Join-Path $repositoryRoot "Assets\UI\Icons"))
[TextureGen]::RunHUDEffects((Join-Path $repositoryRoot "Assets\UI\Images"),
                            (Join-Path $repositoryRoot "Assets\Textures\Episode1\Wall_MossyBrick.png"),
                            (Join-Path $repositoryRoot "Build\TexturePreviews\HUDEffects.png"))
[TextureGen]::RunShell((Join-Path $repositoryRoot "Assets\Textures\Weapons"),
                       (Join-Path $repositoryRoot "Build\TexturePreviews\ShotgunShell.png"))
[TextureGen]::RunBoltOpening((Join-Path $repositoryRoot "Assets\Textures\Weapons"),
                             (Join-Path $repositoryRoot "Build\TexturePreviews\ShotgunOpening.png"))
[MuzzleFlashTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Effects"))
[TextureGen]::RunFire((Join-Path $repositoryRoot "Assets\Textures\Effects"),
                      (Join-Path $repositoryRoot "Build\TexturePreviews"))
[TextureGen]::RunAxeImpacts((Join-Path $repositoryRoot "Assets\Textures\Effects"),
                            (Join-Path $repositoryRoot "Build\TexturePreviews\AxeImpacts.png"))
[TextureGen]::RunRoof((Join-Path $repositoryRoot "Assets\Textures\Episode1"),
                      (Join-Path $repositoryRoot "Build\TexturePreviews\Roof.png"))
[HouseTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Episode1"))
[HouseTextures]::RunLitWindow((Join-Path $repositoryRoot "Assets\Textures\Episode1"))
[WaterTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Episode1"))
[WaterTextures]::RunPreview((Join-Path $PSScriptRoot "WaterPreview.html"),
                            (Join-Path $repositoryRoot "Build\TexturePreviews\WaterPreview.html"))
[PuddleTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Episode1"))
[PuddleTextures]::RunPreview((Join-Path $repositoryRoot "Assets\Textures\Episode1"),
                             (Join-Path $repositoryRoot "Build\TexturePreviews\Puddles.png"))
[GrassTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Episode1"))
[GrassTextures]::RunLeaves((Join-Path $repositoryRoot "Assets\Textures\Episode1"),
                           (Join-Path $repositoryRoot "Build\TexturePreviews\Leaves.png"))
[GrassTextures]::RunPreview((Join-Path $repositoryRoot "Assets\Textures\Episode1"),
                            (Join-Path $repositoryRoot "Build\TexturePreviews\Grass.png"))
[IronTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Episode1"))
[FogTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Effects"))
[LeafTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Effects"))
[LeafTextures]::RunPreview((Join-Path $repositoryRoot "Assets\Textures\Episode1"),
                           (Join-Path $repositoryRoot "Build\TexturePreviews\LitterLeaves.png"))
[BloodTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Effects"))
[CrowTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Effects"))
[FlyTextures]::Run((Join-Path $repositoryRoot "Assets\Textures\Effects"))
[CrowTextures]::RunPreview((Join-Path $repositoryRoot "Build\TexturePreviews\Crow.png"))
Write-Host "Textures written to Assets\Textures, HUD icons and effects to Assets\UI, previews to Build\TexturePreviews"
