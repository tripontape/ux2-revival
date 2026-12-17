param([string]$Compiler,[string]$Kits="$PSScriptRoot\..\kits",[string]$Only)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$bin=Split-Path $Compiler
$wdk=(Resolve-Path "$Kits\microsoft.windows.wdk.x64\c").Path
$inc="$wdk\Include\10.0.26100.0"
$sdk=(Resolve-Path "$Kits\microsoft.windows.sdk.cpp\c\Include\10.0.26100.0").Path
$km="$wdk\Lib\10.0.26100.0\km\x64"
New-Item -ItemType Directory -Force obj,package|Out-Null
$flags=@('--target=x86_64-pc-windows-msvc','-fms-compatibility-version=19.40','-fms-extensions','-std=c++17','-fno-exceptions','-fno-rtti','-ffreestanding','-mno-red-zone','-fstack-protector-strong','-O2','-D_AMD64_','-DAMD64','-D_WIN64','-D_KERNEL_MODE','-D_WIN32_WINNT=0x0A00','-DNTDDI_VERSION=0x0A000008','-DUNICODE','-D_UNICODE','-DPC_IMPLEMENTATION','-D_USE_WAVERT_','-D_USE_IPortClsRuntimePower','-D_NEW_DELETE_OPERATORS_',"-I$inc\km","-I$inc\km\crt","-I$inc\shared","-I$sdk\shared","-I$sdk\um","-I$sdk\ucrt","-I$wdk\Include\wdf\kmdf\1.31",'-IInc','-IFilters','-IMain','-IUtilities','-I.','-Wno-ignored-attributes','-Wno-pragma-pack','-Wno-microsoft-anon-tag','-Wno-macro-redefined','-Wno-nonportable-include-path','-Wno-unknown-pragmas','-Wno-missing-exception-spec','-Wno-deprecated-declarations','-Wno-microsoft-enum-value','-Wno-ignored-pragmas','-Wno-microsoft-enum-forward-reference','-Wno-writable-strings')
$objs=foreach($f in Get-ChildItem Main,Filters,Utilities -Filter *.cpp){
 $obj="obj\$($f.BaseName).obj"
 if(!$Only -or $f.BaseName -eq $Only){
  & "$bin\clang-21.exe" @flags -c $f.FullName -o $obj
  if($LASTEXITCODE){throw $f.Name}
 }
 $obj
}
if($Only){return}
& "$bin\x86_64-w64-mingw32-windres.exe" -i UX2.rc -O coff -o obj\ux2icon.obj
if($LASTEXITCODE){throw "Icon"}
$objs+="obj\ux2icon.obj"
& "$bin\ld.lld.exe" -flavor link /driver /subsystem:native,10.00 /nodefaultlib /entry:FxDriverEntry /out:package\UX2Wdm.sys /machine:x64 /dynamicbase /nxcompat /integritycheck /opt:ref /opt:icf "/libpath:$km" "/libpath:$wdk\Lib\wdf\kmdf\x64\1.31" @objs ntoskrnl.lib hal.lib portcls.lib stdunk.lib libcntpr.lib ks.lib wmilib.lib wdmsec.lib wdfldr.lib wdfdriverentry.lib bufferoverflowfastfailk.lib
if($LASTEXITCODE){throw 'Link failed'}

& "$wdk\tools\10.0.26100.0\x64\infverif.exe" /w package\UX2Wdm.inf
if($LASTEXITCODE){throw 'InfVerif failed'}
$pkg=Join-Path $env:TEMP ("UX2Cat-"+[guid]::NewGuid())
New-Item $pkg -ItemType Directory|Out-Null
Copy-Item package\UX2Wdm.inf,package\UX2Wdm.sys,package\UX2.ico $pkg
& "$wdk\bin\10.0.26100.0\x86\Inf2Cat.exe" "/driver:$pkg" /os:10_VB_X64,10_CO_X64,10_NI_X64,10_GE_X64 /uselocaltime
if($LASTEXITCODE){throw 'Inf2Cat failed'}
Copy-Item "$pkg\UX2Wdm.cat" package -Force

