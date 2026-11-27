param(
    [string]$Version = 'beta.3',
    [string]$BuildDirectory = ''
)

$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if ([string]::IsNullOrWhiteSpace($BuildDirectory)) {
    $BuildDirectory = Join-Path $projectRoot 'build/Release'
}
$buildRoot = (Resolve-Path -LiteralPath $BuildDirectory).Path
$distRoot = [IO.Path]::GetFullPath((Join-Path $projectRoot 'dist'))
$packageName = "BiggerFISTs-$Version-windows-x64"
$stage = [IO.Path]::GetFullPath((Join-Path $distRoot $packageName))
$archive = [IO.Path]::GetFullPath((Join-Path $distRoot "$packageName.zip"))

if ($Version -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$') {
    throw 'Version may contain only letters, numbers, periods, underscores, and hyphens.'
}
$cmakeCache = Join-Path (Split-Path -Parent $buildRoot) 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $cmakeCache -PathType Leaf) -or
    -not ((Get-Content -LiteralPath $cmakeCache) -contains
        "BIGGERFISTS_BUILD_LABEL:STRING=$Version")) {
    throw "Configure CMake with -DBIGGERFISTS_BUILD_LABEL=$Version before packaging."
}
if (-not $stage.StartsWith($distRoot + [IO.Path]::DirectorySeparatorChar,
        [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Package path is outside dist.'
}

function Copy-RequiredFile {
    param([string]$RelativePath)
    $relative = $RelativePath.Replace('/', [IO.Path]::DirectorySeparatorChar)
    if ([IO.Path]::IsPathRooted($relative) -or
        $relative.Split([IO.Path]::DirectorySeparatorChar) -contains '..') {
        throw "Invalid package path: $RelativePath"
    }
    $source = Join-Path $buildRoot $relative
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
        throw "Required Release file is missing: $source"
    }
    $destination = Join-Path $stage $relative
    $parent = Split-Path -Parent $destination
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
}

function Copy-ReleaseFile {
    param([string]$Source, [string]$RelativePath)
    if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) {
        throw "Required release file is missing: $Source"
    }
    $destination = Join-Path $stage $RelativePath
    New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
    Copy-Item -LiteralPath $Source -Destination $destination -Force
}

if (Test-Path -LiteralPath $stage) {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
New-Item -ItemType Directory -Path $stage -Force | Out-Null

foreach ($file in @('BiggerFISTsSDL.exe', 'SDL3.dll',
        'gameplay.cfg', 'telemetry.cfg', 'input.cfg', 'display.cfg',
        'combat-feedback.cfg', 'player-combat.cfg', 'battlefield-scene.cfg',
        'combat-altitude.cfg',
        'battle-assets.cfg', 'day1-encounter.cfg', 'day2-encounter.cfg',
        'enemy-combat.cfg', 'projectile-combat.cfg', 'boss-combat.cfg',
        'unit-collision.cfg', 'story-pages.cfg',
        'shaders/triangle.vert.dxil', 'shaders/triangle.frag.dxil',
        'shaders/ui.vert.dxil', 'shaders/ui.frag.dxil')) {
    Copy-RequiredFile $file
}

$modelPaths = [System.Collections.Generic.HashSet[string]]::new(
    [StringComparer]::OrdinalIgnoreCase)
foreach ($config in @('battlefield-scene.cfg', 'battle-assets.cfg')) {
    foreach ($line in (Get-Content -LiteralPath (Join-Path $buildRoot $config))) {
        $tokens = $line.Trim() -split '\s+'
        if ($tokens[0] -eq 'model' -and $tokens.Length -eq 2) {
            [void]$modelPaths.Add($tokens[1])
        } elseif ($tokens[0] -eq 'asset' -and $tokens.Length -eq 3) {
            [void]$modelPaths.Add($tokens[2])
        }
    }
}
if ($modelPaths.Count -eq 0) { throw 'No runtime models were found in the battle configs.' }

foreach ($modelPath in ($modelPaths | Sort-Object)) {
    $relativeObj = "assets/models/$modelPath"
    Copy-RequiredFile $relativeObj
    $modelDirectory = [IO.Path]::GetDirectoryName($modelPath).Replace('\', '/')
    $obj = Join-Path $buildRoot $relativeObj
    $materialNames = @(Get-Content -LiteralPath $obj | ForEach-Object {
        if ($_ -match '^\s*mtllib\s+(.+?)\s*$') { $Matches[1] }
    } | Sort-Object -Unique)
    if ($materialNames.Count -ne 1) { throw "Expected one material library in $relativeObj" }
    $relativeMtl = "assets/models/$modelDirectory/$($materialNames[0])"
    Copy-RequiredFile $relativeMtl
    $mtl = Join-Path $buildRoot $relativeMtl
    $textures = @(Get-Content -LiteralPath $mtl | ForEach-Object {
        if ($_ -match '^\s*map_Kd\s+(.+?)\s*$') { $Matches[1] }
    } | Sort-Object -Unique)
    if ($textures.Count -eq 0) { throw "No diffuse texture in $relativeMtl" }
    foreach ($texture in $textures) {
        Copy-RequiredFile "assets/models/$modelDirectory/$texture"
    }
}

foreach ($directory in @('assets/ui', 'assets/story')) {
    $files = @(Get-ChildItem -LiteralPath (Join-Path $buildRoot $directory) -Filter '*.png' -File)
    if ($files.Count -eq 0) { throw "No PNG files in $directory" }
    foreach ($file in $files) { Copy-RequiredFile "$directory/$($file.Name)" }
}
foreach ($directory in @('assets/sound', 'assets/sound/BGM',
        'assets/sound/Tutorial', 'assets/sound/Tutorial/system')) {
    $files = @(Get-ChildItem -LiteralPath (Join-Path $buildRoot $directory) -Filter '*.wav' -File |
        Where-Object { $_.Name -ne 'personnel.wav' })
    if ($files.Count -eq 0) { throw "No WAV files in $directory" }
    foreach ($file in $files) { Copy-RequiredFile "$directory/$($file.Name)" }
}

Copy-ReleaseFile (Join-Path $PSScriptRoot '.itch.toml') '.itch.toml'
Copy-ReleaseFile (Join-Path $PSScriptRoot 'PLAYER_README.txt') 'README.txt'
Copy-ReleaseFile (Join-Path $PSScriptRoot 'CREDITS.txt') 'CREDITS.txt'
Copy-ReleaseFile (Join-Path $projectRoot 'vendor/SDL/LICENSE.txt') 'licenses/SDL3-LICENSE.txt'

$gitCommit = (& git -C $projectRoot rev-parse HEAD).Trim()
$fileRows = Get-ChildItem -LiteralPath $stage -Recurse -File | ForEach-Object {
    $relative = [IO.Path]::GetRelativePath($stage, $_.FullName).Replace('\', '/')
    $hash = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $relative"
} | Sort-Object
$fileRows | Set-Content -LiteralPath (Join-Path $stage 'SHA256SUMS.txt') -Encoding utf8

if (Test-Path -LiteralPath $archive) { Remove-Item -LiteralPath $archive -Force }
Compress-Archive -Path (Join-Path $stage '*') `
    -DestinationPath $archive -CompressionLevel Optimal
Write-Output "Source commit: $gitCommit"
Write-Output "Package: $archive"
Write-Output "Files: $($fileRows.Count + 1)"
Write-Output "Size: $([math]::Round((Get-Item -LiteralPath $archive).Length / 1MB, 2)) MiB"
