# Windows-only project environment. Dot-source from the build/bootstrap scripts.
Set-StrictMode -Version Latest

function Get-OutriggerWindowsEnvironment {
    param([string]$PlatformRoot = 'F:\ESP32Platform')
    $approved = 'F:\ESP32Platform'
    $root = [IO.Path]::GetFullPath($PlatformRoot).TrimEnd('\')
    if (-not $root.Equals($approved, [StringComparison]::OrdinalIgnoreCase)) {
        throw "This workstation permits project writes only under $approved"
    }
    . (Join-Path $root 'src\esp32-platform\scripts\Enter-Project.ps1')
    $paths = [ordered]@{
        Root = $root
        Repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
        Cli = Join-Path $root 'tools\arduino-cli\1.5.1\arduino-cli.exe'
        CliConfig = Join-Path $root 'config\outrigger-arduino-cli.yaml'
        Download = Join-Path $root 'downloads\arduino-cli\1.5.1'
        ArduinoData = Join-Path $root 'tools\arduino-data'
        ArduinoDownloads = Join-Path $root 'downloads\arduino'
        ArduinoUser = Join-Path $root 'src\arduino'
        Cache = Join-Path $root 'caches\arduino-outrigger'
        Python = Join-Path $root 'envs\firmware\Scripts\python.exe'
    }
    if (-not $paths.Repo.StartsWith($root + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw 'The Outrigger checkout must also stay under the approved project root'
    }
    foreach ($name in @('Download','ArduinoData','ArduinoDownloads','ArduinoUser','Cache')) {
        New-Item -ItemType Directory -Path $paths[$name] -Force | Out-Null
    }
    $config = @"
board_manager:
  additional_urls:
    - https://espressif.github.io/arduino-esp32/package_esp32_index.json
directories:
  data: $($paths.ArduinoData.Replace('\','/'))
  downloads: $($paths.ArduinoDownloads.Replace('\','/'))
  user: $($paths.ArduinoUser.Replace('\','/'))
build_cache:
  path: $($paths.Cache.Replace('\','/'))
metrics:
  enabled: false
"@
    [IO.File]::WriteAllText($paths.CliConfig, $config, [Text.UTF8Encoding]::new($false))
    return [pscustomobject]$paths
}

function Assert-OutriggerOutputPath {
    param([string]$Path, [string]$PlatformRoot)
    $full = [IO.Path]::GetFullPath($Path)
    if (-not $full.StartsWith($PlatformRoot.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw "Output path must stay under $PlatformRoot : $full"
    }
    return $full
}

function Invoke-OutriggerCli {
    param($Environment, [string[]]$Arguments)
    & $Environment.Cli --config-file $Environment.CliConfig @Arguments
    if ($LASTEXITCODE -ne 0) { throw "arduino-cli failed ($LASTEXITCODE): $($Arguments[0])" }
}
