#Requires -Version 7.2
[CmdletBinding()]
param(
    [switch] $Quick,
    [string] $Sdk = (Join-Path $PSScriptRoot 'vendor\asio-sdk'),
    [Parameter(Mandatory)]
    [string] $Compiler,
    [string] $Output = (Join-Path $PSScriptRoot 'build')
)

$ErrorActionPreference = 'Stop'
$Sdk = (Resolve-Path -LiteralPath $Sdk).ProviderPath
$Compiler = (Get-Command $Compiler -CommandType Application -ErrorAction Stop).Source
$resourceCompiler = Join-Path (Split-Path -Parent $Compiler) 'x86_64-w64-mingw32-windres.exe'
if (-not (Test-Path -LiteralPath $resourceCompiler -PathType Leaf)) {
    throw 'The LLVM-MinGW x64 resource compiler was not found next to the C++ compiler.'
}
foreach ($file in 'asio.h', 'asiosys.h', 'iasiodrv.h') {
    if (-not (Test-Path -LiteralPath (Join-Path $Sdk "common\$file") -PathType Leaf)) {
        throw "ASIO SDK header common/$file is missing."
    }
}
$Output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
New-Item -ItemType Directory -Path $Output -Force | Out-Null
$flags = @('-std=c++20', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-O2', '-static', '-I', (Join-Path $Sdk 'common'))
Push-Location -LiteralPath $PSScriptRoot
try {
    $resources = Join-Path $Output 'BufferPanel.obj'
    & $resourceCompiler -c 65001 -i BufferPanel.rc -O coff -o $resources
    if ($LASTEXITCODE) { throw "Resource build failed with exit code $LASTEXITCODE." }
    $extra = Join-Path $Output 'Engine.obj'
    & $resourceCompiler -c 65001 -i Engine.rc -O coff -o $extra
    if ($LASTEXITCODE) {throw 'Engine resources failed'}
    & $Compiler @flags -municode -mwindows Engine.cpp BufferSettings.cpp $resources $extra -lole32 -luuid -lavrt -lwinusb -lcfgmgr32 -lcomctl32 -lshell32 -ladvapi32 -luser32 -lwinmm -o (Join-Path $Output 'UX2Audio.exe')
    if ($LASTEXITCODE) {throw 'Engine failed'}
    & $Compiler @flags -shared Driver.cpp BufferSettings.cpp Exports.def $resources -lole32 -luuid -lavrt -lwinusb -lcfgmgr32 -lcomctl32 -lshell32 -ladvapi32 -luser32 -lwinmm -lwinusb -lcfgmgr32 -o (Join-Path $Output 'UX2Revival.dll')
    if ($LASTEXITCODE) { throw "DLL build failed with exit code $LASTEXITCODE." }
    & $Compiler @flags -municode SmokeHost.cpp -lole32 -luuid -o (Join-Path $Output 'SmokeHost.exe')
    if ($LASTEXITCODE) { throw "Host build failed with exit code $LASTEXITCODE." }
    & $Compiler @flags -municode -mwindows Panel.cpp BufferSettings.cpp $resources -lcomctl32 -lshell32 -ladvapi32 -luser32 -lwinmm -lwinusb -lcfgmgr32 -o (Join-Path $Output "UX2Settings.exe")
    if ($LASTEXITCODE) {throw "Panel failed"}
    & $Compiler @flags -municode UX2Check.cpp $resources -lwinmm -lwinusb -lcfgmgr32 -ladvapi32 -o (Join-Path $Output 'UX2Check.exe')
    if ($LASTEXITCODE) {throw 'UX2Check failed'}
    & $Compiler @flags -municode -mwindows Init.cpp $resources -lwinmm -ladvapi32 -lwinusb -lcfgmgr32 -o (Join-Path $Output "UX2Init.exe")
    if ($LASTEXITCODE) {throw "UX2Init failed"}
    & $Compiler @flags SharedTest.cpp -lole32 -luuid -o (Join-Path $Output 'SharedTest.exe')
    if ($LASTEXITCODE) {throw 'SharedTest failed'}
    & $Compiler @flags -shared LegacyMidi.cpp $resources -lwinmm -o (Join-Path $Output 'UX2Midi.dll')
    if ($LASTEXITCODE) {throw 'Legacy MIDI failed'}
    if ($Quick) {return}
    foreach ($tool in 'Probe','TestUsb','Bind','MeterTest','MidiMonitor','Controls','ClipTest','MidiTest','VirtualPorts') {
        & $Compiler -std=c++20 -O2 -static -municode  "$tool.cpp" $resources -lwinusb -lcfgmgr32 -lwinmm -lole32 -lsetupapi -ladvapi32 -o (Join-Path $Output "$tool.exe")
        if ($LASTEXITCODE) {throw "$tool failed"}
    }
} finally {
    Pop-Location
}
