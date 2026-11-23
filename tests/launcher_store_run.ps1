# All compiler output and runtime logs stay on F:. No dependency installation.
. F:\ESP32Platform\src\esp32-platform\scripts\Enter-Project.ps1
$storeCompiler = & 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe' -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'VC\Tools\MSVC\**\bin\Hostx64\x64\cl.exe' | Select-Object -First 1
if (-not $storeCompiler) { throw 'Existing MSVC compiler not found' }
$storeMsvc = (Get-Item -LiteralPath $storeCompiler).Directory.Parent.Parent.Parent.FullName
$storeSdk = 'C:\Program Files (x86)\Windows Kits\10'
$storeSdkVersion = Get-ChildItem -LiteralPath "$storeSdk\Include" -Directory |
    Where-Object { Test-Path -LiteralPath "$($_.FullName)\ucrt\assert.h" } |
    Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty Name
$previousInclude = $env:INCLUDE
$previousLib = $env:LIB
try {
    $env:INCLUDE = "$storeMsvc\include;$storeSdk\Include\$storeSdkVersion\ucrt;$storeSdk\Include\$storeSdkVersion\shared;$storeSdk\Include\$storeSdkVersion\um"
    $env:LIB = "$storeMsvc\lib\x64;$storeSdk\Lib\$storeSdkVersion\ucrt\x64;$storeSdk\Lib\$storeSdkVersion\um\x64"
    & F:\ESP32Platform\envs\backup\Scripts\python.exe "$PSScriptRoot\launcher_store_run.py" --compiler $storeCompiler
    if ($LASTEXITCODE -ne 0) { throw 'Launcher store source checks failed' }
} finally {
    $env:INCLUDE = $previousInclude
    $env:LIB = $previousLib
}
