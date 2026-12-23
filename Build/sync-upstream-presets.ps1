<#
.SYNOPSIS
    Copies updated presets from the BeatDrop checkout into the Milkwave release folder.

.DESCRIPTION
    Mirrors the four preset folders that 1-copy-presets-beatdrop-to-release.cmd pulls from
    resources\Milkdrop2\presets and applies the release rules:
      * new and modified presets are copied,
      * a preset is skipped when it references a texture that is not in the release yet and
        whose file is bigger than -MaxTextureSizeKB (default 50 KB),
      * referenced textures that are small enough are cherry-picked into the release,
      * excluded preset names are removed from the release.

    Prints every skipped preset with its oversized texture, then a summary line:
        SUMMARY new=.. modified=.. skipped=.. unchanged=.. removed=.. textures=..

.PARAMETER UpstreamRoot
    The presets folder of the BeatDrop checkout, for example
    ..\..\BeatDrop-Music-Visualizer\resources\Milkdrop2\presets.

.PARAMETER ReleasePresetRoot
    The preset folder of the release, for example ..\Release\resources\presets.

.PARAMETER UpstreamTextureRoot
    The textures folder of the BeatDrop checkout.

.PARAMETER ReleaseTextureRoot
    The textures folder of the release, for example ..\Release\resources\textures.

.PARAMETER MaxTextureSizeKB
    New textures bigger than this are not pulled in; presets that would need them are skipped.

.PARAMETER ChangedSince
    Only check presets that the upstream git history lists as changed since this date or commit
    ("2026-12-01" or a commit hash). The upstream folder has to be inside the BeatDrop checkout.
    An incremental run then compares and copies just those files, which takes seconds instead
    of reading every upstream and release preset.

.PARAMETER ExcludePattern
    File name wildcards that are never copied and are removed from the release.

.PARAMETER DryRun
    Only report what would happen.

.EXAMPLE
    .\sync-upstream-presets.ps1 -UpstreamRoot ..\..\BeatDrop-Music-Visualizer\resources\Milkdrop2\presets `
        -ReleasePresetRoot ..\Release\resources\presets `
        -UpstreamTextureRoot ..\..\BeatDrop-Music-Visualizer\resources\Milkdrop2\textures `
        -ReleaseTextureRoot ..\Release\resources\textures -DryRun

.EXAMPLE
    # incremental: only the presets upstream changed since 1 December
    .\sync-upstream-presets.ps1 -UpstreamRoot ..\..\BeatDrop-Music-Visualizer\resources\Milkdrop2\presets `
        -ReleasePresetRoot ..\Release\resources\presets `
        -UpstreamTextureRoot ..\..\BeatDrop-Music-Visualizer\resources\Milkdrop2\textures `
        -ReleaseTextureRoot ..\Release\resources\textures -ChangedSince 2026-12-01
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$UpstreamRoot,
    [Parameter(Mandatory = $true)][string]$ReleasePresetRoot,
    [Parameter(Mandatory = $true)][string]$UpstreamTextureRoot,
    [Parameter(Mandatory = $true)][string]$ReleaseTextureRoot,
    [int]$MaxTextureSizeKB = 50,
    # Only check presets that the upstream git history lists as changed since this date or
    # commit ("2026-12-01" or a commit hash). An incremental run then compares and copies just
    # those files instead of hashing all ~12k upstream and release presets.
    [string]$ChangedSince = '',
    [string[]]$ExcludePattern = @(
        '*Gillman*', '*Violetta*', '*Watery*', '*Grizelda*', '*Octobella*', '*Nerissa*',
        '*Spooky*', '*Abbie*', '*Chelsea*', '*Lucious*', '*Orticia*',
        '*Dancing Saber*', '*BPM Code Test*', '*Bing AI*Try*',
        'Aderrasi - Bitterfeld (Crystal Border Mix) - [Jian Simanjuntak with forest tree edit].milk',
        "Anandamide - Capitalist_Cathedral_Esper (Se7enSlasher's Composition Fix).milk",
        '*Altars Of Madness 2 (Cold Snap Edit)*',
        '*Jian Simanjuntak - Particle Nights in Jakarta*',
        '*Jetplane Military*',
        '*Tesla Coil*'
    ),
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'preset-textures.ps1')

function Get-FullPath([string]$Path) {
    if ([System.IO.Path]::IsPathRooted($Path)) { return [System.IO.Path]::GetFullPath($Path) }
    return [System.IO.Path]::GetFullPath((Join-Path (Get-Location).Path $Path))
}

$UpstreamRoot = Get-FullPath $UpstreamRoot
$ReleasePresetRoot = Get-FullPath $ReleasePresetRoot
$UpstreamTextureRoot = Get-FullPath $UpstreamTextureRoot
$ReleaseTextureRoot = Get-FullPath $ReleaseTextureRoot

foreach ($dir in @($UpstreamRoot, $UpstreamTextureRoot)) {
    if (-not (Test-Path -LiteralPath $dir)) { throw "Upstream folder not found: $dir" }
}
if (-not (Test-Path -LiteralPath $ReleasePresetRoot)) { throw "Release preset folder not found: $ReleasePresetRoot" }
if (-not (Test-Path -LiteralPath $ReleaseTextureRoot)) { throw "Release texture folder not found: $ReleaseTextureRoot" }

$maxBytes = [long]$MaxTextureSizeKB * 1KB
$extensionList = $script:PresetTextureExtensions
$extensionRank = @{}
for ($i = 0; $i -lt $extensionList.Count; $i++) { $extensionRank[$extensionList[$i]] = $i }

# cmd-style wildcards: only * and ? are special, everything else (including [...]) is literal
$excluding = foreach ($pattern in $ExcludePattern) {
    $source = [regex]::Escape($pattern).Replace('\*', '.*').Replace('\?', '.')
    [regex]::new("^$source$", [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
}

# texture lookup: BaseName -> files, preferred extension first
$upstreamTextures = @{}
foreach ($file in Get-ChildItem -LiteralPath $UpstreamTextureRoot -File) {
    $ext = $file.Extension.TrimStart('.').ToLowerInvariant()
    if ($extensionList -notcontains $ext) { continue }
    $key = $file.BaseName.ToLowerInvariant()
    if (-not $upstreamTextures.ContainsKey($key)) {
        $upstreamTextures[$key] = [System.Collections.Generic.List[object]]::new()
    }
    $upstreamTextures[$key].Add($file)
}
foreach ($key in @($upstreamTextures.Keys)) {
    $sorted = $upstreamTextures[$key] | Sort-Object @{ Expression = { $extensionRank[$_.Extension.TrimStart('.').ToLowerInvariant()] } }, Name
    $upstreamTextures[$key] = [System.Collections.Generic.List[object]]@($sorted)
}
$upstreamTextureFiles = @($upstreamTextures.Values | ForEach-Object { $_ })

$releaseTextureNames = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($file in Get-ChildItem -LiteralPath $ReleaseTextureRoot -File) {
    $ext = $file.Extension.TrimStart('.').ToLowerInvariant()
    if ($extensionList -notcontains $ext) { continue }
    [void]$releaseTextureNames.Add($file.BaseName)
}

# -ChangedSince: ask the upstream git checkout which preset paths changed since the cutoff
# and only compare/copy those. Everything else keeps the full scan.
$changedFiles = $null
if ($ChangedSince) {
    $gitRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $UpstreamRoot))
    $gitTop = & git -C $gitRoot rev-parse --show-toplevel 2>$null
    if ($LASTEXITCODE -ne 0 -or -not $gitTop) {
        throw "-ChangedSince needs UpstreamRoot to be inside the BeatDrop git checkout: $UpstreamRoot"
    }
    $changedFiles = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($line in (& git -C $gitRoot log "--since=$ChangedSince" --name-only --pretty=format: -- resources/Milkdrop2/presets 2>$null)) {
        $path = ([string]$line).Trim()
        if (-not $path) { continue }
        [void]$changedFiles.Add((Join-Path $gitRoot ($path -replace '/', '\')))
    }
    'ChangedSince {0}: {1} upstream preset path(s) changed.' -f $ChangedSince, $changedFiles.Count
}

$sources = @(
    # the top level of the upstream preset folder becomes the BeatDrop folder
    @{ Path = $UpstreamRoot; Destination = (Join-Path $ReleasePresetRoot 'BeatDrop'); Recurse = $false }
    @{ Path = (Join-Path $UpstreamRoot 'Butterchurn Presets'); Destination = (Join-Path $ReleasePresetRoot 'Butterchurn'); Recurse = $true }
    @{ Path = (Join-Path $UpstreamRoot "Incubo_'s Presets"); Destination = (Join-Path $ReleasePresetRoot 'Incubo_'); Recurse = $true }
    @{ Path = (Join-Path $UpstreamRoot 'Milkdrop2077 Presets'); Destination = (Join-Path $ReleasePresetRoot 'Milkdrop2077'); Recurse = $true }
)

function Test-Excluded([string]$Name) {
    foreach ($pattern in $excluding) {
        if ($pattern.IsMatch($Name)) { return $true }
    }
    return $false
}

function Resolve-TexturePlan([string]$PresetPath) {
    # returns the small textures to copy and the oversized references that block the preset
    $copy = [System.Collections.Generic.List[object]]::new()
    $oversized = [System.Collections.Generic.List[string]]::new()

    foreach ($reference in (Get-PresetTextureReferences -Path $PresetPath)) {
        if ($reference.IsRandom) {
            $prefix = $reference.RandomPrefix
            if ($prefix.Length -eq 0) { continue }  # any shipped texture works

            $found = $false
            foreach ($name in $releaseTextureNames) {
                if ($name.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) { $found = $true; break }
            }
            if ($found) { continue }

            $small = $upstreamTextureFiles |
                Where-Object { $_.BaseName.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase) -and $_.Length -le $maxBytes } |
                Sort-Object @{ Expression = { $extensionRank[$_.Extension.TrimStart('.').ToLowerInvariant()] } }, Name |
                Select-Object -First 1
            if ($small) {
                $copy.Add($small)
            } else {
                $oversized.Add("[rand] $prefix*")
            }
            continue
        }

        if ($releaseTextureNames.Contains($reference.Root)) { continue }

        $key = $reference.Root.ToLowerInvariant()
        if (-not $upstreamTextures.ContainsKey($key)) { continue }  # missing everywhere; cleanup handles it

        $chosen = $upstreamTextures[$key][0]
        if ($chosen.Length -gt $maxBytes) {
            $oversized.Add(('{0} ({1} KB)' -f $chosen.Name, [math]::Round($chosen.Length / 1KB)))
        } else {
            $copy.Add($chosen)
        }
    }

    return [pscustomobject]@{ Copy = $copy; Oversized = $oversized }
}

$newCount = 0
$modifiedCount = 0
$skippedCount = 0
$unchangedCount = 0
$removedCount = 0
$skipped = [System.Collections.Generic.List[object]]::new()
$texturesPlanned = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$texturesCopied = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)

foreach ($source in $sources) {
    if (-not (Test-Path -LiteralPath $source.Path)) {
        Write-Warning "Upstream folder not found, skipping: $($source.Path)"
        continue
    }

    $files = if ($source.Recurse) {
        Get-ChildItem -LiteralPath $source.Path -Recurse -File
    } else {
        Get-ChildItem -LiteralPath $source.Path -File
    }
    if ($changedFiles) {
        $files = @($files | Where-Object { $changedFiles.Contains($_.FullName) })
    }

    foreach ($file in $files) {
        if (Test-Excluded $file.Name) { continue }

        $relative = $file.FullName.Substring($source.Path.Length).TrimStart('\')
        $destination = Join-Path $source.Destination $relative
        $exists = Test-Path -LiteralPath $destination

        if ($exists) {
            $destinationFile = Get-Item -LiteralPath $destination
            if ($destinationFile.Length -eq $file.Length -and
                (Get-FileHash -LiteralPath $file.FullName).Hash -eq (Get-FileHash -LiteralPath $destination).Hash) {
                $unchangedCount++
                continue
            }
            $modifiedCount++
        } else {
            $newCount++
        }

        $plan = [pscustomobject]@{ Copy = @(); Oversized = @() }
        if ($file.Extension -ieq '.milk') {
            $plan = Resolve-TexturePlan $file.FullName
        }

        if ($plan.Oversized.Count -gt 0) {
            $skippedCount++
            $skipped.Add([pscustomobject]@{
                Preset     = $relative
                Folder     = (Split-Path -Leaf $source.Destination)
                Status     = $(if ($exists) { 'modified' } else { 'new' })
                Reason     = ($plan.Oversized -join ', ')
                Destination = $destination
            })
            continue
        }

        if (-not $DryRun) {
            $destinationDir = Split-Path -Parent $destination
            if (-not (Test-Path -LiteralPath $destinationDir)) {
                New-Item -ItemType Directory -Path $destinationDir -Force | Out-Null
            }
            Copy-Item -LiteralPath $file.FullName -Destination $destination -Force
        }

        foreach ($texture in $plan.Copy) {
            if ($texturesPlanned.Add($texture.Name)) {
                if (-not $DryRun) {
                    $textureDestination = Join-Path $ReleaseTextureRoot $texture.Name
                    if (-not (Test-Path -LiteralPath $textureDestination)) {
                        Copy-Item -LiteralPath $texture.FullName -Destination $textureDestination
                        [void]$releaseTextureNames.Add($texture.BaseName)
                    }
                }
                [void]$texturesCopied.Add($texture.Name)
            }
        }
    }
}

# remove excluded presets that are already in the release; only the four synced collections
# are touched (Release also holds local collections, e.g. the MegaPack, that are not ours)
$alreadyExcluded = foreach ($source in $sources) {
    if (-not (Test-Path -LiteralPath $source.Destination)) { continue }
    Get-ChildItem -LiteralPath $source.Destination -Recurse -File | Where-Object { Test-Excluded $_.Name }
}
foreach ($file in $alreadyExcluded) {
    $removedCount++
    if (-not $DryRun) { Remove-Item -LiteralPath $file.FullName -Force }
}

foreach ($entry in $skipped) {
    'SKIP  {0}\{1} ({2}) ==> {3}' -f $entry.Folder, $entry.Preset, $entry.Status, $entry.Reason
}

'Presets: {0} new, {1} modified, {2} skipped (oversized texture), {3} unchanged, {4} excluded/removed.' -f `
    $newCount, $modifiedCount, $skippedCount, $unchangedCount, $removedCount
'Textures: {0} {1} (limit {2} KB).' -f `
    $texturesCopied.Count, $(if ($DryRun) { 'would be copied' } else { 'copied' }), $MaxTextureSizeKB
'SUMMARY new={0} modified={1} skipped={2} unchanged={3} removed={4} textures={5}' -f `
    $newCount, $modifiedCount, $skippedCount, $unchangedCount, $removedCount, $texturesCopied.Count
