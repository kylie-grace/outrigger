$ErrorActionPreference = 'Stop'
. F:\ESP32Platform\src\esp32-platform\scripts\Enter-Project.ps1
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
if (-not $repo.StartsWith('F:\ESP32Platform\', [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Host test outputs must stay on the approved project volume'
}
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = (& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath).Trim()
if (-not $vs) { throw 'MSVC Build Tools were not found' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$out = Join-Path $repo 'build\host\launcher-update'
New-Item -ItemType Directory -Force -Path $out | Out-Null
Push-Location $repo
try {
    $compile = 'call "' + $vcvars + '" >nul && cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /DOUTRIGGER_LAUNCHER_MANAGED=1 /Itests\launcher_update\stubs /Ifirmware\waveshare_169 tests\launcher_update\test_launcher_update.cpp firmware\waveshare_169\launcher_update.cpp firmware\waveshare_169\launcher_store.cpp /Fe:build\host\launcher-update\test.exe /Fo:build\host\launcher-update\ /Fd:build\host\launcher-update\test.pdb'
    & cmd.exe /d /s /c $compile
    if ($LASTEXITCODE -ne 0) { throw 'Managed updater host compilation failed' }
    & (Join-Path $out 'test.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Managed updater host assertions failed' }
} finally { Pop-Location }
