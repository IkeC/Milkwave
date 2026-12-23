<#
.SYNOPSIS
    Shared texture knowledge for MilkDrop presets.

.DESCRIPTION
    Dot-source this file from other build scripts. It only defines functions and data; it does
    not run anything on its own.

    The texture-name resolution mirrors CShaderParams::CacheParams() in
    Visualizer\milkwave\plugin_shaders.cpp:
      * the "sampler_" prefix is stripped,
      * a two letter filtering prefix such as "pw_"/"fc_" is stripped,
      * main/blurN/fft and the generated noise* textures are built in,
      * "randNN" and "randNN_prefix" pick files from the textures folder at runtime,
      * everything else must exist as jpg/jpeg/jfif/dds/png/tga/bmp/dib.
#>

# order matters: the visualizer loads the first matching extension in this order
$script:PresetTextureExtensions = @('jpg', 'jpeg', 'jfif', 'dds', 'png', 'tga', 'bmp', 'dib')

# textures MilkDrop generates (or binds) itself; see plugin_shaders.cpp / plugin_dx9.cpp
$script:BuiltinPresetTextures = @(
    'main', 'fft',
    'blur1', 'blur2', 'blur3', 'blur4', 'blur5', 'blur6',
    'noise_lq', 'noise_lq_lite', 'noise_mq', 'noise_hq',
    'noisevol_lq', 'noisevol_hq'
)

function Get-PresetTextureReferences {
    <#
    .SYNOPSIS
        Returns the textures a preset references.

    .DESCRIPTION
        Parses the shader code of a .milk preset and returns one object per referenced texture:

            Root         the texture name without the sampler_/two-letter prefix
            IsRandom     true for randNN and randNN_prefix references
            RandomPrefix the prefix of a randNN_prefix reference ('' for plain randNN)

        Built-in textures, macro aliases, sampler declarations that the shader compiler
        optimizes away and preset supplied texsize_* constants are not returned.
    #>
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][string]$Path
    )

    $samplerRegex = [regex]'sampler_([A-Za-z0-9_]+)'
    $texsizeRegex = [regex]'texsize_([A-Za-z0-9_]+)'
    $defineRegex = [regex]'#\s*define\s+((?:sampler|texsize)_[A-Za-z0-9_]+)'
    $randRegex = [regex]'^rand(\d\d)(?:_(.*))?$'
    # "warp_1=`sampler sampler_x;" or "sampler sampler_x = sampler_state {" - declaration only
    $declarationRegex = [regex]'^\s*(?:[A-Za-z0-9_]+\s*=\s*`)?\s*(?:sampler|sampler1D|sampler2D|sampler3D|samplerCUBE)\s+(?:[A-Za-z0-9_]+\s*,\s*)*$'
    $texsizeDeclarationRegex = [regex]'^\s*(?:[A-Za-z0-9_]+\s*=\s*`)?\s*(?:float|float2|float3|float4|half|half2|half3|half4|vector)\s+(?:texsize_[A-Za-z0-9_]+\s*,\s*)*$'
    # "texsize_x = ..." is a value the preset brings along, not an engine lookup
    $texsizeDefinitionRegex = [regex]'texsize_([A-Za-z0-9_]+)\s*='

    $textureReferences = @(
        # a sampled texture; the filtering prefix (pw_/fc_/...) is peeled off
        @{ Name = 'sampler'; Regex = $samplerRegex; Declaration = $declarationRegex; StripPrefix = $true }
        # a texsize_* parameter, which is bound to an already loaded texture; no prefix peeling
        @{ Name = 'texsize'; Regex = $texsizeRegex; Declaration = $texsizeDeclarationRegex; StripPrefix = $false }
    )

    $lines = [System.IO.File]::ReadAllLines($Path)

    $defines = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    # presets may provide their own "static const float4 texsize_x = ..."; those never
    # reach the engine, so they are not a texture size lookup
    $ownTexsize = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)

    # first pass: collect macro aliases and preset supplied texsize constants
    foreach ($line in $lines) {
        if ($line.IndexOf('#define', [System.StringComparison]::Ordinal) -ge 0) {
            foreach ($match in $defineRegex.Matches($line)) { [void]$defines.Add($match.Groups[1].Value) }
        }
        if ($line.IndexOf('=', [System.StringComparison]::Ordinal) -ge 0 -and
            $line.IndexOf('texsize_', [System.StringComparison]::Ordinal) -ge 0) {
            foreach ($match in $texsizeDefinitionRegex.Matches($line)) { [void]$ownTexsize.Add($match.Groups[1].Value) }
        }
    }

    $found = [System.Collections.Generic.List[object]]::new()
    $seen = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)

    foreach ($line in $lines) {
        # drop line comments and "/* ... */" fragments, they are not compiled
        $code = $line
        $comment = $code.IndexOf('//')
        if ($comment -ge 0) { $code = $code.Substring(0, $comment) }
        $code = [regex]::Replace($code, '/\*.*?\*/', '')
        if ($code.Length -eq 0) { continue }

        # "sampler_state { ... }" is an HLSL keyword, not a texture
        $code = $code.Replace('sampler_state', '')

        foreach ($reference in $textureReferences) {
            if ($code.IndexOf($reference.Name, [System.StringComparison]::OrdinalIgnoreCase) -lt 0) { continue }

            foreach ($match in $reference.Regex.Matches($code)) {
                if ($defines.Contains($match.Value)) { continue }  # alias, e.g. "#define sampler_pic sampler_cells"
                if ($reference.Name -eq 'texsize' -and $ownTexsize.Contains($match.Groups[1].Value)) { continue }
                # unused declarations are optimized away by the shader compiler and never
                # trigger a texture load, so only real references matter here
                if ($reference.Declaration.IsMatch($code.Substring(0, $match.Index))) { continue }

                $root = $match.Groups[1].Value
                if ($reference.StripPrefix -and $root.Length -gt 3 -and $root[2] -eq '_') { $root = $root.Substring(3) }
                if ($script:BuiltinPresetTextures -contains $root) { continue }

                $isRandom = $false
                $randomPrefix = ''
                $rand = $randRegex.Match($root)
                if ($rand.Success -and [int]$rand.Groups[1].Value -le 15) {
                    $isRandom = $true
                    $randomPrefix = $rand.Groups[2].Value
                }

                if (-not $seen.Add($root)) { continue }
                $found.Add([pscustomobject]@{
                    Root         = $root
                    IsRandom     = $isRandom
                    RandomPrefix = $randomPrefix
                })
            }
        }
    }

    return $found
}
