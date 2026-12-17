param([string]$Thumbprint)
$ErrorActionPreference='Stop'
if($Thumbprint){$cert=Get-Item "Cert:\CurrentUser\My\$Thumbprint"}
else{
 $cert=Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert | Where-Object {$_.Subject -eq 'CN=UX2 Revival Local Test' -and $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date)} | Select-Object -First 1
 if(!$cert){$cert=New-SelfSignedCertificate -Subject 'CN=UX2 Revival Local Test' -Type CodeSigningCert -HashAlgorithm SHA256 -KeyLength 3072 -KeyExportPolicy NonExportable -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddYears(2)}
}
foreach($file in 'UX2Revival.dll','UX2Midi.dll','UX2Settings.exe','UX2Audio.exe','UX2Init.exe','UX2Check.exe','SmokeHost.exe','Bind.exe','ClipTest.exe','MidiTest.exe','VirtualPorts.exe','MidiMonitor.exe','Controls.exe','MeterTest.exe','Probe.exe','TestUsb.exe'){
 $path=Join-Path $PSScriptRoot "build\$file"
 $sig=Set-AuthenticodeSignature -FilePath $path -Certificate $cert -HashAlgorithm SHA256
 $check=Get-AuthenticodeSignature $path
 if($check.SignerCertificate.Thumbprint -ne $cert.Thumbprint -or $check.Status -in 'NotSigned','HashMismatch'){throw "Signature failed $file $($sig.StatusMessage)"}
 "$file $($check.Status) $($cert.Thumbprint)"
}
