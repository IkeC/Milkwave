<#
.SYNOPSIS
Regenerates the precompiled shader cache that ships in Release\cache.

.DESCRIPTION
Clears the shader cache, compiles every preset under Release\resources\presets\Milkwave
(recursively, except the folders named by -ExcludeDir, default Conv) by triggering
PRECOMPILE_CACHE, and keeps only the cache files whose preset needed more than -MinCompileMs to
compile (default 300 ms). The Conv folder (working presets, not part of a release) is skipped.

The cache file names are <profile>-<flags>-<crc32>.shader, so they cannot be attributed to a
preset after the fact. The script therefore runs two passes:

  Pass 1 - empty cache, compile the full preset list. cache\compiled.txt records the
           compilation time per preset.
  Pass 2 - empty cache, compile only the presets above the threshold. Everything that ends up
           in cache\ belongs to those presets, and cache\compiled.txt is rewritten from the
           pass-1 timings so it matches the shipped set.

Presets listed in Build\cache-exclusions.txt (paths relative to the Release folder) are skipped
entirely: they are known to compile quickly and are neither compiled nor measured again.

Release\precompile.txt is restored from Build\precompile.txt afterwards (that is the file the
release ships). Running Visualizer instances are closed, because the Debug build shares
Release\cache, and the Visualizer is left stopped.

The compile is triggered with the PRECOMPILE_CACHE pipe command (the Remote's Compile button),
because the shipped settings.ini has ShaderPrecompileOnStartup=0. ShaderCaching=1 is required: with
caching off the Visualizer neither writes nor reads cache files.

.PARAMETER MinCompileMs
Keep a preset whose compilation took more than this many milliseconds (default 300).

.PARAMETER ReleaseDir
Folder with MilkwaveVisualizer.exe, settings.ini and cache\ (default <repo>\Release).

.PARAMETER PresetRoot
Folder compiled recursively (default <ReleaseDir>\resources\presets\Milkwave).

.PARAMETER ExcludeList
File with presets to skip, one path per line relative to the Release folder
(default <repo>\Build\cache-exclusions.txt).

.PARAMETER ExcludeDir
Folder(s) under PresetRoot to skip entirely, recursively (default: Conv).
Release\resources\presets\Milkwave\Conv is the working folder for presets being developed and
is not part of a release, so it must never reach the shipped cache.

.PARAMETER TimeoutMinutes
Timeout for each compile pass (default 30).
#>
[CmdletBinding()]
param(
  [int]$MinCompileMs = 300,
  [string]$ReleaseDir = '',
  [string]$PresetRoot = '',
  [string]$ExcludeList = '',
  [string[]]$ExcludeDir = @('Conv'),
  [int]$TimeoutMinutes = 30
)

$ErrorActionPreference = 'Stop'

if (-not $PSScriptRoot) {
  throw 'Run this script from a file: powershell -File Build\regen-release-cache.ps1'
}

$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $ReleaseDir) { $ReleaseDir = Join-Path $repoRoot 'Release' }
$ReleaseDir = (Resolve-Path $ReleaseDir).Path.TrimEnd('\')
if (-not $PresetRoot) { $PresetRoot = Join-Path $ReleaseDir 'resources\presets\Milkwave' }
if (-not (Test-Path $PresetRoot)) { throw "Preset folder not found: $PresetRoot" }
$PresetRoot = (Resolve-Path $PresetRoot).Path.TrimEnd('\')
if (-not $ExcludeList) { $ExcludeList = Join-Path $repoRoot 'Build\cache-exclusions.txt' }

$cacheDir = Join-Path $ReleaseDir 'cache'
$compiledList = Join-Path $cacheDir 'compiled.txt'
$precompileList = Join-Path $ReleaseDir 'precompile.txt'
$settingsIni = Join-Path $ReleaseDir 'settings.ini'
$visualizerExe = Join-Path $ReleaseDir 'MilkwaveVisualizer.exe'
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

function Write-Step([string]$text) {
  Write-Host ''
  Write-Host "== $text"
}

function Get-IniValue([string]$path, [string]$section, [string]$key) {
  if (-not (Test-Path $path)) { return $null }
  $inSection = $false
  foreach ($line in [System.IO.File]::ReadAllLines($path)) {
    $t = $line.Trim()
    if ($t -match '^\[(?<sec>[^\]]+)\]') {
      $inSection = ($Matches['sec'] -ieq $section)
      continue
    }
    if (-not $inSection) { continue }
    if ($t -match '^(?<k>[^=]+?)\s*=\s*(?<v>.*)$' -and $Matches['k'] -ieq $key) {
      return $Matches['v'].Trim()
    }
  }
  return $null
}

function Test-IniFlagOn([string]$value) {
  if ($null -eq $value -or $value -eq '') { return $true }  # absent = default 1
  return -not ($value -eq '0' -or $value -ieq 'false' -or $value -ieq 'no')
}

function Read-ExcludeList([string]$path) {
  # Paths are relative to the Release folder, like in compiled.txt; '#' comments and blank
  # lines are ignored. A missing file simply excludes nothing.
  $set = @{}
  if (-not (Test-Path $path)) { return $set }
  foreach ($line in [System.IO.File]::ReadAllLines($path)) {
    $t = $line.Trim()
    if ($t -eq '' -or $t.StartsWith('#')) { continue }
    $set[$t.TrimStart('\').ToLowerInvariant()] = $true
  }
  return $set
}

function Stop-Visualizer {
  $procs = @(Get-Process -Name MilkwaveVisualizer -ErrorAction SilentlyContinue)
  foreach ($p in $procs) {
    Write-Host ("  stopping Visualizer PID {0}" -f $p.Id)
    try { Stop-Process -Id $p.Id -Force -ErrorAction Stop } catch { }
  }
  $deadline = (Get-Date).AddSeconds(15)
  while ((Get-Date) -lt $deadline) {
    if (@(Get-Process -Name MilkwaveVisualizer -ErrorAction SilentlyContinue).Count -eq 0) { return }
    Start-Sleep -Milliseconds 250
  }
  throw 'A Milkwave Visualizer process is still running; close it and retry.'
}

function Clear-ShaderCache {
  if (Test-Path $cacheDir) {
    Remove-Item -Path $cacheDir -Recurse -Force
  }
}

function Write-PrecompileList([string[]]$relativePaths) {
  $lines = @('# Generated by Build\regen-release-cache.ps1') + $relativePaths
  [System.IO.File]::WriteAllLines($precompileList, $lines, $utf8NoBom)
}

function Get-ExcludedDirPrefixes {
  return @($ExcludeDir | Where-Object { $_ } | ForEach-Object { (Join-Path $PresetRoot $_).TrimEnd('\') + '\' })
}

function Test-InExcludedDir([string]$fullName, [string[]]$prefixes) {
  foreach ($prefix in $prefixes) {
    if ($fullName.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) { return $true }
  }
  return $false
}

function Get-PresetFiles {
  $files = @(Get-ChildItem -Path $PresetRoot -Recurse -File |
             Where-Object { $_.Extension -ieq '.milk' -or $_.Extension -ieq '.milk2' } |
             Sort-Object FullName)
  if ($files.Count -eq 0) { throw "No .milk/.milk2 preset found under $PresetRoot" }
  return $files
}

function Get-RelativePresetPath([System.IO.FileInfo]$file) {
  return $file.FullName.Substring($ReleaseDir.Length).TrimStart('\')
}

function Invoke-CompilePass([string]$name, [string[]]$relativePaths, [int]$timeoutMinutes) {
  Clear-ShaderCache
  Write-PrecompileList $relativePaths

  Write-Host ("  pass: {0}, presets: {1}" -f $name, $relativePaths.Count)
  $start = Get-Date
  $proc = Start-Process -FilePath $visualizerExe -WorkingDirectory $ReleaseDir -PassThru
  try {
    Wait-VisualizerPipe $proc
    Invoke-PrecompileTrigger $proc

    $deadline = (Get-Date).AddMinutes($timeoutMinutes)
    $stableSince = $null
    $expected = $relativePaths.Count
    while ($true) {
      if ((Get-Date) -gt $deadline) {
        throw (("Precompilation pass '{0}' did not finish within {1} minutes. " +
                "Check {2} and the Visualizer's log folder.") -f $name, $timeoutMinutes, $compiledList)
      }
      if ($proc.HasExited) {
        throw ("Visualizer exited during pass '{0}' (exit code {1})." -f $name, $proc.ExitCode)
      }

      $count = 0
      if (Test-Path $compiledList) {
        try {
          $count = @(Get-Content -Path $compiledList -ErrorAction Stop |
                     Where-Object { $_.Trim().Length -gt 0 }).Count
        } catch {
          $count = 0  # being written right now
        }
      }

      if ($count -ge $expected) {
        if ($null -eq $stableSince) {
          $stableSince = Get-Date
        } elseif (((Get-Date) - $stableSince).TotalSeconds -ge 3) {
          break
        }
      } else {
        $stableSince = $null
      }
      Start-Sleep -Milliseconds 1000
    }
  } finally {
    if (-not $proc.HasExited) {
      try { Stop-Process -Id $proc.Id -Force -ErrorAction Stop } catch { }
    }
  }

  $elapsed = ((Get-Date) - $start).TotalSeconds
  $entries = @(Read-CompileLog)
  if ($entries.Count -ne $expected) {
    throw (("Pass '{0}' recorded {1} entries but {2} presets were listed. " +
            "See {3}.") -f $name, $entries.Count, $expected, $compiledList)
  }
  Write-Host ("  wrote {0} entries in {1:N0} s" -f $entries.Count, $elapsed)
  return $entries
}

function Wait-VisualizerPipe([System.Diagnostics.Process]$proc, [int]$timeoutSeconds = 60) {
  $pipeName = "Milkwave_$($proc.Id)"
  $deadline = (Get-Date).AddSeconds($timeoutSeconds)
  while ((Get-Date) -lt $deadline) {
    if ($proc.HasExited) {
      throw "Visualizer exited before its pipe became available (exit code $($proc.ExitCode))."
    }
    if (@(Get-ChildItem '\\.\pipe\' | Where-Object { $_.Name -eq $pipeName }).Count -gt 0) {
      return
    }
    Start-Sleep -Milliseconds 250
  }
  throw "Visualizer pipe $pipeName did not appear within $timeoutSeconds s."
}

function Invoke-PrecompileTrigger([System.Diagnostics.Process]$proc) {
  # Same command the Remote's Compile button sends; it runs even when
  # ShaderPrecompileOnStartup is 0 (the shipped default).
  $pipeName = "Milkwave_$($proc.Id)"
  for ($attempt = 1; $attempt -le 3; $attempt++) {
    try {
      $pipe = New-Object System.IO.Pipes.NamedPipeClientStream('.', $pipeName, [System.IO.Pipes.PipeDirection]::InOut)
      try {
        $pipe.Connect(3000)
        $bytes = [System.Text.Encoding]::Unicode.GetBytes("PRECOMPILE_CACHE`0")
        $pipe.Write($bytes, 0, $bytes.Length)
        $pipe.Flush()
      } finally {
        $pipe.Dispose()
      }
    } catch {
      if ($attempt -eq 3) { throw "Could not send PRECOMPILE_CACHE: $($_.Exception.Message)" }
      Start-Sleep -Milliseconds 500
      continue
    }
    # The precompiler creates compiled.txt when it starts.
    for ($wait = 0; $wait -lt 30; $wait++) {
      if (Test-Path $compiledList) { return }
      if ($proc.HasExited) { throw "Visualizer exited after PRECOMPILE_CACHE (exit code $($proc.ExitCode))." }
      Start-Sleep -Milliseconds 500
    }
  }
  throw 'PRECOMPILE_CACHE was sent but the precompiler did not start.'
}

function Read-CompileLog {
  $entries = @()
  if (-not (Test-Path $compiledList)) { return $entries }
  foreach ($line in [System.IO.File]::ReadAllLines($compiledList)) {
    if ($line -match '^\s*(?<slow>!?)\s*(?<ms>\d+)\s+(?<path>.+?)\s*$') {
      $entries += [pscustomobject]@{
        Ms     = [int]$Matches['ms']
        Preset = $Matches['path']
        Line   = $line
      }
    }
  }
  return $entries
}

# --- Preconditions -------------------------------------------------------------------------
if (-not (Test-Path $visualizerExe)) {
  throw ("Missing $visualizerExe - build the Release Visualizer first " +
         "(msbuild Visualizer\milkwave\plugin.vcxproj /p:Configuration=Release ...).")
}
if (-not (Test-IniFlagOn (Get-IniValue $settingsIni 'Milkwave' 'ShaderCaching'))) {
  throw "ShaderCaching=0 in $settingsIni disables the shader cache; enable it and retry."
}

$allPresets = @(Get-PresetFiles)
$excludedDirPrefixes = @(Get-ExcludedDirPrefixes)
$presets = @($allPresets | Where-Object { -not (Test-InExcludedDir $_.FullName $excludedDirPrefixes) })
$skippedDirs = $allPresets.Count - $presets.Count
$relativePaths = @($presets | ForEach-Object { Get-RelativePresetPath $_ })
$excludedNames = Read-ExcludeList $ExcludeList
$relativePaths = @($relativePaths | Where-Object { -not $excludedNames.ContainsKey($_.ToLowerInvariant()) })
$skipped = $presets.Count - $relativePaths.Count
Write-Host ("Presets under {0}: {1}" -f $PresetRoot, $allPresets.Count)
Write-Host ("Skipping {0} preset(s) in excluded folder(s) {1}" -f $skippedDirs, (($ExcludeDir | Where-Object { $_ }) -join ', '))
Write-Host ("Skipping {0} preset(s) listed in {1}" -f $skipped, $ExcludeList)
Write-Host ("Release folder: {0}" -f $ReleaseDir)
Write-Host ("Keeping presets that compile in more than {0} ms" -f $MinCompileMs)
if ($relativePaths.Count -eq 0) {
  throw "Every preset under $PresetRoot is excluded by $ExcludeList; remove lines from that file to compile them again."
}

$originalPrecompile = $null
if (Test-Path $precompileList) {
  $originalPrecompile = [System.IO.File]::ReadAllText($precompileList)
}

Write-Step 'Pass 1: compiling every preset'
Stop-Visualizer
$pass1 = @(Invoke-CompilePass 'all presets' $relativePaths $TimeoutMinutes)

$keep = @($pass1 | Where-Object { $_.Ms -gt $MinCompileMs })

Write-Step ("Pass 2: rebuilding the cache for the {0} preset(s) above the threshold" -f $keep.Count)
if ($keep.Count -gt 0) {
  $keepPaths = @($keep | ForEach-Object { $_.Preset })
  $pass2 = @(Invoke-CompilePass 'kept presets' $keepPaths $TimeoutMinutes)
  if ($pass2.Count -ne $keep.Count) {
    throw "Pass 2 recorded $($pass2.Count) entries, expected $($keep.Count)."
  }
  # Ship the pass-1 timings of the kept presets so the log matches the cached set, with paths
  # relative to the Release folder (the app logs the resolved absolute path).
  $releasePrefix = [regex]::Escape($ReleaseDir + '\')
  $shippedLines = @()
  foreach ($entry in $keep) {
    $shippedLines += ($entry.Line -replace ("(?i)^(\s*!?\s*\d+\s+)" + $releasePrefix), '$1')
  }
  [System.IO.File]::WriteAllLines($compiledList, $shippedLines, $utf8NoBom)
} else {
  Clear-ShaderCache
  New-Item -ItemType Directory -Path $cacheDir -Force | Out-Null
  [System.IO.File]::WriteAllLines($compiledList, @(), $utf8NoBom)
  Write-Warning "No preset took more than $MinCompileMs ms; the cache is empty."
}

# --- Restore the shipped precompile list ---------------------------------------------------
Stop-Visualizer
$shippedList = Join-Path $repoRoot 'Build\precompile.txt'
$restoredFrom = 'Build\precompile.txt'
if (Test-Path $shippedList) {
  Copy-Item -Path $shippedList -Destination $precompileList -Force
} elseif ($null -ne $originalPrecompile) {
  [System.IO.File]::WriteAllText($precompileList, $originalPrecompile, $utf8NoBom)
  $restoredFrom = 'the previous Release\precompile.txt'
} else {
  $restoredFrom = 'nothing (no Build\precompile.txt and no previous list)'
}

# --- Verification and report ----------------------------------------------------------------
Write-Step 'Result'
$files = @(Get-ChildItem -Path $cacheDir -File -Filter *.shader -ErrorAction SilentlyContinue)
$sizeMb = 0
if ($files.Count -gt 0) {
  $sizeMb = [math]::Round((($files | Measure-Object -Property Length -Sum).Sum) / 1MB, 2)
}
$profiles = ''
if ($files.Count -gt 0) {
  $profiles = (($files | ForEach-Object { ($_.Name -split '-')[0] } | Group-Object |
                Sort-Object Count -Descending |
                ForEach-Object { '{0}={1}' -f $_.Name, $_.Count }) -join ', ')
}

$logEntries = @(Read-CompileLog)
if ($logEntries.Count -ne $keep.Count) {
  throw "cache\compiled.txt lists $($logEntries.Count) presets, expected $($keep.Count)."
}
$leaked = @($logEntries | Where-Object { $_.Ms -le $MinCompileMs })
if ($leaked.Count -gt 0) {
  throw ("cache\compiled.txt contains presets at or below the threshold: " +
         (($leaked | ForEach-Object { $_.Preset }) -join ', '))
}
if ($keep.Count -gt 0 -and $files.Count -eq 0) {
  throw 'The kept presets produced no cache files; check the compilation errors.'
}

Write-Host ("  presets compiled : {0} (of {1}, {2} in excluded folders, {3} skipped by the exclusion list)" -f $relativePaths.Count, $allPresets.Count, $skippedDirs, $skipped)
Write-Host ("  cached presets   : {0} (>{1} ms)" -f $keep.Count, $MinCompileMs)
Write-Host ("  cache files      : {0} ({1} MB)" -f $files.Count, $sizeMb)
if ($profiles) { Write-Host ("  profiles         : {0}" -f $profiles) }
Write-Host ("  precompile.txt   : restored from {0}" -f $restoredFrom)

if ($keep.Count -gt 0) {
  Write-Host ''
  Write-Host '  kept presets (ms, preset):'
  foreach ($entry in ($keep | Sort-Object Ms -Descending)) {
    Write-Host ("  {0,8}  {1}" -f $entry.Ms, (Split-Path -Leaf $entry.Preset))
  }
}
