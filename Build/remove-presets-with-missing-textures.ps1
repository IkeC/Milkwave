<#
.SYNOPSIS
    Deletes the presets in a Milkwave release folder that reference textures we don't ship.

.DESCRIPTION
    Presets that sample a texture which is neither bundled in resources\textures nor one
    of MilkDrop's generated textures render with a broken texture and report a "could not
    load texture" error at runtime, so they are removed here. Sampler declarations that
    the shader compiler optimizes away are ignored, because those never get loaded.

    The texture-name resolution mirrors CShaderParams::CacheParams() in
    Visualizer\milkwave\plugin_shaders.cpp:
      * the "sampler_" prefix is stripped,
      * a two letter filtering prefix such as "pw_"/"fc_" is stripped,
      * main/blurN/fft and the generated noise* textures are built in,
      * "randNN", "randNN_prefix" and "[randNN] prefix*" pick files from the
        textures folder at runtime and are only a problem when no file matches,
      * everything else must exist as jpg/jpeg/jfif/dds/png/tga/bmp/dib in
        resources\textures (or next to the presets).

.PARAMETER PresetRoot
    The preset folder of the release, for example Release\resources\presets.

.PARAMETER TextureRoot
    The texture folder of the release, for example Release\resources\textures.

.PARAMETER Folder
    Names of the preset sub folders to scan, "." for the preset root itself.
    Defaults to the preset root and every sub folder.

.PARAMETER ChangedSince
    Only scan the presets that the upstream git history lists as changed since this date or
    commit (e.g. "2026-12-01"). Needs -UpstreamRoot. An incremental run then reads only the
    changed presets instead of all ~12k files.

.PARAMETER UpstreamRoot
    The presets folder of the BeatDrop checkout (the one holding the four upstream
    collections), used with -ChangedSince to ask git for the changed preset paths.

.PARAMETER DryRun
    Only report what would be deleted.

.EXAMPLE
    .\remove-presets-with-missing-textures.ps1 -PresetRoot ..\Milkwave\Release\resources\presets -TextureRoot ..\Milkwave\Release\resources\textures -DryRun
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$PresetRoot,
    [Parameter(Mandatory = $true)][string]$TextureRoot,
    [string[]]$Folder = @(),
    [string]$ChangedSince = '',
    [string]$UpstreamRoot = '',
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'

# "powershell -File" hands over comma separated values as a single string, so split them
if ($Folder.Count -eq 1 -and $Folder[0].Contains(',')) {
    $Folder = $Folder[0].Split(',')
}

. (Join-Path $PSScriptRoot 'preset-textures.ps1')

$textureExtensions = $script:PresetTextureExtensions

$textureNames = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$textureFileNames = [System.Collections.Generic.List[string]]::new()
foreach ($dir in @($TextureRoot, $PresetRoot)) {
    if (-not (Test-Path -LiteralPath $dir)) { continue }
    foreach ($file in Get-ChildItem -LiteralPath $dir -File) {
        if ($textureExtensions -notcontains $file.Extension.TrimStart('.').ToLowerInvariant()) { continue }
        [void]$textureNames.Add($file.BaseName)
        $textureFileNames.Add($file.Name)
    }
}

function Test-RandomTexturePrefix([string]$prefix) {
    # PickRandomTexture() matches the prefix against the file names, extension included.
    foreach ($name in $textureFileNames) {
        if ($name.Length -ge $prefix.Length -and $name.Substring(0, $prefix.Length).Equals($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
            return $true
        }
    }
    return $false
}

if ($Folder.Count -gt 0) {
    $presetDirs = foreach ($name in $Folder) {
        if ($name -eq '.') { $PresetRoot } else { Join-Path $PresetRoot $name }
    }
    $presetDirs = $presetDirs | Where-Object { Test-Path -LiteralPath $_ }
} else {
    $presetDirs = @($PresetRoot) + (Get-ChildItem -LiteralPath $PresetRoot -Directory).FullName
}

$presets = foreach ($dir in $presetDirs) {
    if ($dir -eq $PresetRoot) {
        # the copy step mirrors the top level of the preset folder into its own sub folder
        Get-ChildItem -LiteralPath $dir -File -Filter *.milk
    } else {
        Get-ChildItem -LiteralPath $dir -Recurse -File -Filter *.milk
    }
}

# -ChangedSince: ask the upstream git checkout which presets changed and keep only those
# that exist in the scanned release folders.
if ($ChangedSince) {
    if (-not $UpstreamRoot) { throw "-ChangedSince needs -UpstreamRoot (the BeatDrop presets folder)" }
    $UpstreamRoot = (Resolve-Path -LiteralPath $UpstreamRoot).Path
    $gitRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $UpstreamRoot))
    $gitTop = & git -C $gitRoot rev-parse --show-toplevel 2>$null
    if ($LASTEXITCODE -ne 0 -or -not $gitTop) {
        throw "-ChangedSince needs UpstreamRoot to be inside the BeatDrop git checkout: $UpstreamRoot"
    }
    $collections = @(
        @{ Prefix = 'resources/Milkdrop2/presets/'; Collection = 'BeatDrop'; Flat = $true }
        @{ Prefix = 'resources/Milkdrop2/presets/Butterchurn Presets/'; Collection = 'Butterchurn'; Flat = $false }
        @{ Prefix = "resources/Milkdrop2/presets/Incubo's Presets/"; Collection = 'Incubo_'; Flat = $false }
        @{ Prefix = 'resources/Milkdrop2/presets/Milkdrop2077 Presets/'; Collection = 'Milkdrop2077'; Flat = $false }
    )
    $changedRelative = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($line in (& git -C $gitRoot log "--since=$ChangedSince" --name-only --pretty=format: -- resources/Milkdrop2/presets 2>$null)) {
        $path = ([string]$line).Trim()
        if (-not $path) { continue }
        foreach ($entry in $collections) {
            if (-not $path.StartsWith($entry.Prefix, [System.StringComparison]::OrdinalIgnoreCase)) { continue }
            $rest = $path.Substring($entry.Prefix.Length)
            if ($entry.Flat -and $rest.Contains('/')) { continue }  # only the top level becomes BeatDrop
            [void]$changedRelative.Add($entry.Collection + '\' + ($rest -replace '/', '\'))
            break
        }
    }
    $presets = @($presets | Where-Object { $changedRelative.Contains($_.FullName.Substring($PresetRoot.Length).TrimStart('\')) })
    'ChangedSince {0}: {1} changed presets to scan.' -f $ChangedSince, @($presets).Count
}

$removed = [System.Collections.Generic.List[object]]::new()
$missingTextures = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)

foreach ($preset in $presets) {
    $missing = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)

    foreach ($reference in (Get-PresetTextureReferences -Path $preset.FullName)) {
        if ($reference.IsRandom) {
            $prefix = $reference.RandomPrefix
            if ($prefix.Length -eq 0 -or (Test-RandomTexturePrefix $prefix)) { continue }
        } elseif ($textureNames.Contains($reference.Root)) {
            continue
        }

        [void]$missing.Add($reference.Root)
    }

    if ($missing.Count -eq 0) { continue }

    foreach ($name in $missing) { [void]$missingTextures.Add($name) }
    $removed.Add([pscustomobject]@{
        Preset   = $preset.FullName.Substring($PresetRoot.Length).TrimStart('\')
        Textures = ($missing | Sort-Object) -join ', '
    })
    if (-not $DryRun) { Remove-Item -LiteralPath $preset.FullName -Force }
}

$removed = $removed | Sort-Object Preset
foreach ($entry in $removed) {
    '{0}  ==>  {1}' -f $entry.Preset, $entry.Textures
}

'{0} of {1} presets {2}, {3} distinct textures missing.' -f `
    $removed.Count, $presets.Count, $(if ($DryRun) { 'would be removed' } else { 'removed' }), $missingTextures.Count
