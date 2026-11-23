[CmdletBinding()]
param(
    [string]$PlatformRoot = 'F:\ESP32Platform',
    [string]$OutputDirectory,
    [switch]$Compile
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Environment.ps1')
$project = Get-OutriggerWindowsEnvironment $PlatformRoot
if (-not (Test-Path -LiteralPath $project.Cli)) { throw 'Run Initialize-Toolchain.ps1 first' }
$version = & $project.Cli --config-file $project.CliConfig version --format json | ConvertFrom-Json
if ($LASTEXITCODE -ne 0 -or $version.VersionString -ne '1.5.1') { throw 'Arduino CLI 1.5.1 is required' }
$core = & $project.Cli --config-file $project.CliConfig core list --format json | ConvertFrom-Json
if ($LASTEXITCODE -ne 0) { throw 'Core inventory failed' }
$esp32 = @($core.platforms | Where-Object { $_.id -eq 'esp32:esp32' -and $_.installed_version -eq '3.3.12' })
if ($esp32.Count -ne 1) { throw 'ESP32 core 3.3.12 is required; run Initialize-Toolchain.ps1 -InstallCoreAndLibraries' }
$libraries = & $project.Cli --config-file $project.CliConfig lib list --format json | ConvertFrom-Json
if ($LASTEXITCODE -ne 0) { throw 'Library inventory failed' }
foreach ($wanted in @(@('lvgl','9.6.0'), @('GFX Library for Arduino','1.6.9'))) {
    $found = @($libraries.installed_libraries | Where-Object { $_.library.name -eq $wanted[0] -and $_.library.version -eq $wanted[1] })
    if ($found.Count -ne 1) { throw "Required library missing: $($wanted[0])@$($wanted[1])" }
}
$toolVersions = [ordered]@{
    arduinoCli=$version.VersionString; arduinoCliCommit=$version.Commit
    esp32Core=$esp32[0].installed_version; lvgl='9.6.0'; arduinoGfx='1.6.9'
}
$lockPath = Join-Path $project.Root 'audit\firmware-build.lock'
$compileLock = $null

Push-Location $project.Repo
try {
    $commit = (& git rev-parse HEAD).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Cannot identify source commit' }
    $sourceEpoch = (& git show -s --format=%ct HEAD).Trim()
    if ($LASTEXITCODE -ne 0 -or $sourceEpoch -notmatch '^\d+$') { throw 'Cannot identify source commit epoch' }
    $env:SOURCE_DATE_EPOCH = $sourceEpoch
    $dirty = if (@(& git status --porcelain).Count) { 1 } else { 0 }
    $shortCommit = $commit.Substring(0,7)
    if (-not $OutputDirectory) {
        $suffix = if ($dirty) { '-dirty' } else { '' }
        $OutputDirectory = Join-Path $project.Root "builds\outrigger-freenove_40-$shortCommit$suffix"
    }
    $output = Assert-OutriggerOutputPath $OutputDirectory $project.Root
    $buildPath = Join-Path $project.Cache 'freenove_40\hub-loader'
    $generated = Join-Path $project.Cache 'generated\freenove_40'
    New-Item -ItemType Directory -Force -Path $output,$buildPath,$generated | Out-Null
    if ($Compile) {
        # Same lock as the other platform MCU build wrappers. Acquire before
        # touching shared generated headers, retain through artifact hashing.
        New-Item -ItemType Directory -Force -Path (Split-Path $lockPath -Parent) | Out-Null
        try {
            $compileLock = [IO.File]::Open($lockPath, [IO.FileMode]::OpenOrCreate,
                [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
        } catch [IO.IOException] {
            throw "The shared firmware build slot is occupied: $lockPath"
        }
    }
    & $project.Python -I tools/boards.py check
    if ($LASTEXITCODE -ne 0) { throw 'Board validation failed' }
    & $project.Python -I tools/boards.py header freenove_40 (Join-Path $generated 'board_config.h')
    if ($LASTEXITCODE -ne 0) { throw 'Freenove board header generation failed' }
    # No --registry: release header is deliberately empty and contains no device IDs.
    & $project.Python -I tools/devices.py header (Join-Path $generated 'bench_boards.h')
    if ($LASTEXITCODE -ne 0) { throw 'Release bench header generation failed' }
    $versionText = "#define FW_VERSION 0x$shortCommit`n#define FW_DIRTY $dirty`n"
    $versionHeader = Join-Path $generated 'fw_version.h'
    if (-not (Test-Path -LiteralPath $versionHeader) -or [IO.File]::ReadAllText($versionHeader) -ne $versionText) {
        [IO.File]::WriteAllText($versionHeader, $versionText, [Text.UTF8Encoding]::new($false))
    }

    $fqbn = (& $project.Python -I tools/boards.py fqbn freenove_40).Trim()
    if ($LASTEXITCODE -ne 0 -or $fqbn -ne 'esp32:esp32:esp32s3:USBMode=default,FlashSize=16M,PSRAM=opi') {
        throw "Unexpected Freenove FQBN: $fqbn"
    }
    # Arduino CLI's Windows recipe passes embedded quotes inside -I tokens
    # through to GCC literally. The approved include roots have no spaces.
    $sketchInclude = Join-Path $project.Repo 'firmware\waveshare_169'
    $lvInclude = Join-Path $project.Repo 'firmware\config'
    foreach ($includePath in @($generated,$sketchInclude,$lvInclude)) {
        if ($includePath -match '\s') { throw "Unsupported whitespace in compiler include path: $includePath" }
    }
    $includeGenerated = '-I' + $generated.Replace('\','/')
    $includeSketch = '-I' + $sketchInclude.Replace('\','/')
    $lvConfig = '-DLV_CONF_INCLUDE_SIMPLE -I' + $lvInclude.Replace('\','/')
    $cppFlags = "$includeGenerated $includeSketch -DESP_USB_HOST_MAX_SERIAL_PORTS=0 -DAPP_LOADER=1 -DAPP_WEB_UI=1 -DFM1_LOADER_WRITES=1 -DOUTRIGGER_LAUNCHER_MANAGED=1 $lvConfig"
    $arguments = @('compile','--fqbn',$fqbn,
        '--build-property','upload.maximum_size=3145728',
        '--build-property',"compiler.cpp.extra_flags=$cppFlags",
        '--build-property',"compiler.c.extra_flags=$lvConfig")
    foreach ($library in @('midi_core','EspUsbHost','host_ui','board','platform','ota','fm1_loader','web_core')) {
        $arguments += @('--library', (Join-Path $project.Repo "lib\$library"))
    }
    # The Windows package's own ctags path is retained; no Homebrew override.
    $arguments += @('--build-path',$buildPath,'--output-dir',$output,(Join-Path $project.Repo 'firmware\waveshare_169'))
    $plan = [ordered]@{
        sourceCommit=$commit; dirty=[bool]$dirty; board='freenove_40'; appSet='hub-loader'
        sourceDateEpoch=[int64]$sourceEpoch; toolVersions=$toolVersions; buildLock=$lockPath
        pedalWrites=$true; launcherManaged=$true; fqbn=$fqbn; cli=$project.Cli
        configuration=$project.CliConfig; arguments=$arguments; status='prepared'
    }
    $planPath = Join-Path $output 'build-plan.json'
    [IO.File]::WriteAllText($planPath, ($plan | ConvertTo-Json -Depth 5), [Text.UTF8Encoding]::new($false))
    if (-not $Compile) {
        Write-Host "Prepared build plan only: $planPath"
        Write-Host 'No compile performed. Use -Compile after the shared MCU build slot is available.'
        return
    }
    Invoke-OutriggerCli -Environment $project -Arguments $arguments
    $raw = Join-Path $output 'waveshare_169.ino.bin'
    if (-not (Test-Path -LiteralPath $raw)) { throw 'Compile reported success without the raw sketch image' }
    $bytes = (Get-Item -LiteralPath $raw).Length
    if ($bytes -gt 3145728) { throw 'Raw app exceeds the 3 MiB build limit' }
    $result = [ordered]@{
        sourceCommit=$commit; dirty=[bool]$dirty; rawApp=$raw; bytes=$bytes
        sourceDateEpoch=[int64]$sourceEpoch; toolVersions=$toolVersions; buildLock=$lockPath
        sha256=(Get-FileHash -LiteralPath $raw -Algorithm SHA256).Hash.ToLowerInvariant()
        compiled=$true; hardwareTested=$false
    }
    [IO.File]::WriteAllText((Join-Path $output 'build-result.json'), ($result | ConvertTo-Json -Depth 4), [Text.UTF8Encoding]::new($false))
    Write-Host "Compiled raw app only: $raw"
    Write-Host 'Do not flash its generated table, bootloader or merged image; Launcher owns installation.'
} finally {
    if ($compileLock) { $compileLock.Dispose() }
    Pop-Location
}
