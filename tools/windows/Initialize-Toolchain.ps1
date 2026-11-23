[CmdletBinding()]
param(
    [string]$PlatformRoot = 'F:\ESP32Platform',
    [switch]$InstallCoreAndLibraries
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Environment.ps1')
$project = Get-OutriggerWindowsEnvironment $PlatformRoot

$zipName = 'arduino-cli_1.5.1_Windows_64bit.zip'
$zipPath = Join-Path $project.Download $zipName
$releaseRoot = 'https://github.com/arduino/arduino-cli/releases/download/v1.5.1'
# Pinned from the release's official 1.5.1-checksums.txt; recheck that source too.
$expected = 'fabe42e0eb04d00e776a66178299ff95a46c623dbc260f997e58fd514853dd40'
$checksums = Join-Path $project.Download 'checksums.txt'
Invoke-WebRequest -Uri "$releaseRoot/1.5.1-checksums.txt" -OutFile $checksums
$line = @(Get-Content $checksums | Where-Object { $_ -match "\s$([regex]::Escape($zipName))$" })
if ($line.Count -ne 1 -or ($line[0] -split '\s+')[0].ToLowerInvariant() -ne $expected) {
    throw 'Official Arduino CLI release checksum differs from the pinned value'
}
if (-not (Test-Path -LiteralPath $zipPath)) {
    Invoke-WebRequest -Uri "$releaseRoot/$zipName" -OutFile $zipPath
}
if ((Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {
    throw "Arduino CLI archive checksum mismatch: $zipPath"
}

# Validate the installed executable against the already verified release archive.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($zipPath)
try {
    $entry = $archive.GetEntry('arduino-cli.exe')
    if (-not $entry) { throw 'No Arduino CLI executable in the verified archive' }
    $stream = $entry.Open()
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $exeHash = ([BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-','').ToLowerInvariant() }
    finally { $stream.Dispose(); $sha.Dispose() }
} finally { $archive.Dispose() }
$installedHash = if (Test-Path -LiteralPath $project.Cli) {
    (Get-FileHash -LiteralPath $project.Cli -Algorithm SHA256).Hash.ToLowerInvariant()
} else { '' }
if ($installedHash -ne $exeHash) {
    $toolDir = Split-Path $project.Cli -Parent
    New-Item -ItemType Directory -Path $toolDir -Force | Out-Null
    Expand-Archive -LiteralPath $zipPath -DestinationPath $toolDir -Force
}
Invoke-OutriggerCli -Environment $project -Arguments @('version')

if ($InstallCoreAndLibraries) {
    Invoke-OutriggerCli -Environment $project -Arguments @('core','update-index')
    Invoke-OutriggerCli -Environment $project -Arguments @('core','install','esp32:esp32@3.3.12')
    Invoke-OutriggerCli -Environment $project -Arguments @('lib','install','lvgl@9.6.0','GFX Library for Arduino@1.6.9')
}

$coreJson = & $project.Cli --config-file $project.CliConfig core list --format json
if ($LASTEXITCODE -ne 0) { throw 'Core inventory failed' }
$libraryJson = & $project.Cli --config-file $project.CliConfig lib list --format json
if ($LASTEXITCODE -ne 0) { throw 'Library inventory failed' }
$inventory = [ordered]@{
    cliVersion = '1.5.1'; cliZipSha256 = $expected; cliExeSha256 = $exeHash
    cli = $project.Cli; configuration = $project.CliConfig
    core = $coreJson | ConvertFrom-Json
    libraries = $libraryJson | ConvertFrom-Json
}
$inventoryFile = Join-Path $project.Download 'installed-inventory.json'
[IO.File]::WriteAllText($inventoryFile, ($inventory | ConvertTo-Json -Depth 12), [Text.UTF8Encoding]::new($false))
Write-Host "Verified toolchain inventory: $inventoryFile"
