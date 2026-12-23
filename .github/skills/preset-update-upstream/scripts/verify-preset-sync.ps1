<#
.SYNOPSIS
    Verifies the Milkwave preset sync from the upstream BeatDrop Music Visualizer repository.

.DESCRIPTION
    -Rehearse runs the sync pipeline (Build\sync-upstream-presets.ps1 + the texture scan) into a
    scratch tree seeded with the shipped textures and proves that
      * the sync script runs clean,
      * the texture scan finds no preset that still references a texture we do not ship.
    -Compare proves that the git-tracked Visualizer tree matches the Release tree (counts per
    collection and file hashes) and that the tracked presets reference no missing texture.
    -ChangedSince limits both modes to the presets the upstream git history lists as changed
    since a date or commit ("2026-12-01" or a commit hash); the counts always cover the whole
    collections. Without it the full walk hashes all ~12k presets (minutes).
    Both modes run when no switch is given.

.PARAMETER Rehearse
    Run the sync pipeline into %TEMP%\milkwave-preset-rehearsal.

.PARAMETER Compare
    Compare Release\resources\presets with Visualizer\resources\presets.

.PARAMETER SkipScan
    Skip the texture scan of the tracked tree in -Compare mode.

.PARAMETER ChangedSince
    Only hash and scan the presets upstream changed since this date or commit.

.PARAMETER RepoRoot
    Milkwave repository root. Defaults to the repository this script lives in.

.PARAMETER Upstream
    Upstream preset folder. Defaults to the sibling BeatDrop-Music-Visualizer checkout.

.EXAMPLE
    .\verify-preset-sync.ps1 -Rehearse

.EXAMPLE
    .\verify-preset-sync.ps1 -Compare -ChangedSince 2026-12-01

.EXAMPLE
    .\verify-preset-sync.ps1 -Compare -SkipScan
#>
[CmdletBinding()]
param(
    [switch]$Rehearse,
    [switch]$Compare,
    [switch]$SkipScan,
    [string]$ChangedSince = '',
    [string]$RepoRoot = '',
    [string]$Upstream = ''
)

$ErrorActionPreference = 'Stop'

$collections = @('BeatDrop', 'Butterchurn', 'Incubo_', 'Milkdrop2077')

if (-not $RepoRoot) { $RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..\..')).Path }
if (-not $Upstream) { $Upstream = Join-Path (Split-Path $RepoRoot -Parent) 'BeatDrop-Music-Visualizer' }
$Upstream = Join-Path $Upstream 'resources\Milkdrop2\presets'
$UpstreamTextures = Join-Path (Split-Path $Upstream -Parent) 'textures'
$UpstreamGitRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $Upstream))

$releasePresets = Join-Path $RepoRoot 'Release\resources\presets'
$trackedPresets = Join-Path $RepoRoot 'Visualizer\resources\presets'
$releaseTextures = Join-Path $RepoRoot 'Release\resources\textures'
$trackedTextures = Join-Path $RepoRoot 'Visualizer\resources\textures'
$syncScript = Join-Path $RepoRoot 'Build\sync-upstream-presets.ps1'
$scanScript = Join-Path $RepoRoot 'Build\remove-presets-with-missing-textures.ps1'

if (-not $Rehearse -and -not $Compare) { $Rehearse = $true; $Compare = $true }

$script:failed = $false
function Pass([string]$message) { "  PASS  $message" }
function Fail([string]$message) { $script:failed = $true; "  FAIL  $message" }
function Info([string]$message) { "        $message" }

# The four upstream collections mapped to the release collections; the top level of the upstream
# preset folder becomes BeatDrop.
$collectionMap = @(
    @{ Prefix = 'resources/Milkdrop2/presets/'; Collection = 'BeatDrop'; Flat = $true }
    @{ Prefix = 'resources/Milkdrop2/presets/Butterchurn Presets/'; Collection = 'Butterchurn'; Flat = $false }
    @{ Prefix = "resources/Milkdrop2/presets/Incubo's Presets/"; Collection = 'Incubo_'; Flat = $false }
    @{ Prefix = 'resources/Milkdrop2/presets/Milkdrop2077 Presets/'; Collection = 'Milkdrop2077'; Flat = $false }
)

# "collection\relative path" of every preset the upstream git history lists as changed since the
# cutoff. Only call it when $ChangedSince is set.
function Get-ChangedRelative {
    $repo = & git -C $UpstreamGitRoot rev-parse --show-toplevel 2>$null
    if ($LASTEXITCODE -ne 0 -or -not $repo) {
        throw "-ChangedSince needs the upstream folders inside the BeatDrop git checkout: $Upstream"
    }
    $changed = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($line in (& git -C $UpstreamGitRoot log "--since=$ChangedSince" --name-only --pretty=format: -- resources/Milkdrop2/presets 2>$null)) {
        $path = ([string]$line).Trim()
        if (-not $path) { continue }
        foreach ($entry in $collectionMap) {
            if (-not $path.StartsWith($entry.Prefix, [System.StringComparison]::OrdinalIgnoreCase)) { continue }
            $rest = $path.Substring($entry.Prefix.Length)
            if ($entry.Flat -and $rest.Contains('/')) { continue }  # only the top level becomes BeatDrop
            [void]$changed.Add($entry.Collection + '\' + ($rest -replace '/', '\'))
            break
        }
    }
    return $changed
}

function Invoke-Scan([string]$presetRoot, [string]$textureRoot, [string[]]$folders, [switch]$DryRun) {
    $arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $scanScript,
        '-PresetRoot', $presetRoot, '-TextureRoot', $textureRoot,
        '-Folder', ($folders -join ','))
    if ($DryRun) { $arguments += '-DryRun' }
    if ($ChangedSince) { $arguments += @('-ChangedSince', $ChangedSince, '-UpstreamRoot', $Upstream) }
    $output = & powershell @arguments 2>&1
    $entries = @()
    $summary = ''
    foreach ($line in $output) {
        $text = [string]$line
        if ($text -match '^\s*(.+?)\s+==>\s+(.+)$') {
            $entries += [pscustomobject]@{ Preset = $matches[1]; Textures = $matches[2] }
        } elseif ($text -match 'of \d+ presets') {
            $summary = $text.Trim()
        }
    }
    [pscustomobject]@{ Entries = $entries; Summary = $summary }
}

function Invoke-Rehearsal {
    ''
    '== Rehearsal (sync pipeline into a scratch tree) =='
    if (-not (Test-Path $Upstream)) { Fail "upstream presets not found: $Upstream"; return }
    if (-not (Test-Path $syncScript)) { Fail "sync script not found: $syncScript"; return }
    if (-not (Test-Path $releaseTextures)) { Fail "textures not found: $releaseTextures"; return }

    $scratch = Join-Path $env:TEMP 'milkwave-preset-rehearsal'
    if (Test-Path $scratch) { Remove-Item -LiteralPath $scratch -Recurse -Force }
    $scratchPresets = Join-Path $scratch 'presets'
    $scratchTextures = Join-Path $scratch 'textures'
    New-Item -ItemType Directory -Path $scratchPresets, $scratchTextures | Out-Null
    try {
        robocopy $releaseTextures $scratchTextures /NFL /NDL /NJH /NJS /NP | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "robocopy failed for the shipped textures ($LASTEXITCODE)" }

        $syncArguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $syncScript,
            '-UpstreamRoot', $Upstream,
            '-ReleasePresetRoot', $scratchPresets,
            '-UpstreamTextureRoot', $UpstreamTextures,
            '-ReleaseTextureRoot', $scratchTextures)
        if ($ChangedSince) { $syncArguments += @('-ChangedSince', $ChangedSince) }
        $syncOutput = & powershell @syncArguments 2>&1
        if ($LASTEXITCODE -ne 0) {
            Fail "sync-upstream-presets.ps1 failed (exit $LASTEXITCODE)"
            $syncOutput | ForEach-Object { Info ([string]$_) }
            return
        }
        $summary = ($syncOutput | Where-Object { [string]$_ -match '^SUMMARY ' } | Select-Object -Last 1)
        if (-not $summary) { Fail 'sync-upstream-presets.ps1 printed no SUMMARY line'; return }
        Info ([string]$summary)
        foreach ($line in $syncOutput) {
            if ([string]$line -match '^SKIP\s') { Info ([string]$line) }
        }
        Pass 'sync-upstream-presets.ps1 ran clean'

        $scan = Invoke-Scan $scratchPresets $scratchTextures $collections -DryRun
        if ($scan.Summary -match '^0 of') {
            Pass "texture scan of the scratch tree: $($scan.Summary)"
        } else {
            Fail "texture scan of the scratch tree: $($scan.Summary)"
            $scan.Entries | ForEach-Object { Info "  $($_.Preset) ==> $($_.Textures)" }
        }
    } finally {
        Remove-Item -LiteralPath $scratch -Recurse -Force -ErrorAction SilentlyContinue
    }
}

function Invoke-Comparison {
    ''
    '== Release vs tracked Visualizer =='
    if (-not (Test-Path $releasePresets)) { Fail "release presets not found: $releasePresets"; return }
    if (-not (Test-Path $trackedPresets)) { Fail "tracked presets not found: $trackedPresets"; return }

    $changed = if ($ChangedSince) { Get-ChangedRelative } else { $null }
    $countMismatch = 0
    $hashMismatch = 0
    $hashed = 0
    foreach ($collection in $collections) {
        $releaseDir = Join-Path $releasePresets $collection
        $trackedDir = Join-Path $trackedPresets $collection
        $releaseFiles = @(Get-ChildItem -LiteralPath $releaseDir -Recurse -File -Filter *.milk)
        $trackedFiles = @(Get-ChildItem -LiteralPath $trackedDir -Recurse -File -Filter *.milk)
        Info ("{0,-14} Release={1,-6} Visualizer={2,-6}" -f $collection, $releaseFiles.Count, $trackedFiles.Count)
        if ($releaseFiles.Count -ne $trackedFiles.Count) { $countMismatch++ }

        $releaseHashes = @{}
        foreach ($file in $releaseFiles) {
            $relative = $file.FullName.Substring($releaseDir.Length).TrimStart('\')
            if ($changed -and -not $changed.Contains("$collection\$relative")) { continue }
            $releaseHashes[$relative] = (Get-FileHash -LiteralPath $file.FullName).Hash
        }
        foreach ($file in $trackedFiles) {
            $relative = $file.FullName.Substring($trackedDir.Length).TrimStart('\')
            $isChanged = -not $changed -or $changed.Contains("$collection\$relative")
            if (-not $isChanged -and -not $releaseHashes.ContainsKey($relative)) { continue }
            if (-not $releaseHashes.ContainsKey($relative)) {
                $hashMismatch++
                Info "  not in Release: $collection\$relative"
            } elseif ($releaseHashes[$relative] -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
                $hashMismatch++
                Info "  differs: $collection\$relative"
            } else {
                $hashed++
            }
        }
    }
    if ($countMismatch -eq 0) { Pass 'preset counts match for all four collections' } else { Fail "$countMismatch collection(s) with different preset counts" }
    if ($ChangedSince) { Info "hashed $hashed preset(s) changed since $ChangedSince" }
    if ($hashMismatch -eq 0) { Pass 'every checked tracked preset is byte-identical to its Release twin' } else { Fail "$hashMismatch tracked preset(s) missing or different in Release" }

    if ($SkipScan) { Info 'texture scan skipped (-SkipScan)'; return }
    $scan = Invoke-Scan $trackedPresets $trackedTextures $collections -DryRun
    if ($scan.Summary -match '^0 of') {
        Pass "texture scan of the tracked tree: $($scan.Summary)"
    } else {
        Fail "texture scan of the tracked tree: $($scan.Summary)"
        $scan.Entries | ForEach-Object { Info "  $($_.Preset) ==> $($_.Textures)" }
    }
}

"Milkwave preset sync verification"
"  repository:  $RepoRoot"
"  upstream:    $Upstream"
"  sync script: $syncScript"
if ($ChangedSince) { "  changed since: $ChangedSince" }

if ($Rehearse) { Invoke-Rehearsal }
if ($Compare) { Invoke-Comparison }

''
if ($script:failed) { 'RESULT: FAILED'; exit 1 } else { 'RESULT: OK'; exit 0 }
