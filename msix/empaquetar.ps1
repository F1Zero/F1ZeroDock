# Crea build\F1ZeroDock-<version>.msix para la Microsoft Store.
#   1) Compila antes con build.bat
#   2) powershell -ExecutionPolicy Bypass -File msix\empaquetar.ps1            -> paquete para subir a Partner Center
#      powershell -ExecutionPolicy Bypass -File msix\empaquetar.ps1 -Prueba    -> ademas lo firma con un certificado
#                                                                                de prueba para instalarlo en tu equipo
# La Store firma el paquete con el certificado de Microsoft: no necesitas comprar uno.
param([switch]$Prueba)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" | Sort-Object FullName | Select-Object -Last 1
if (-not $sdk) { throw "No se encontro el Windows SDK (makeappx.exe). Instala el SDK de Windows 10/11." }
$bin = $sdk.DirectoryName

# identidad y version
$id = @{}
Get-Content "$PSScriptRoot\identidad.ini" | Where-Object { $_ -match '^\s*([^;=]+?)\s*=\s*(.*?)\s*$' } | ForEach-Object { $id[$Matches[1]] = $Matches[2] }
$ver = ([regex]::Match((Get-Content "$root\src\main.cpp" -Raw), '#define APP_VER\s+L"([\d.]+)"')).Groups[1].Value
$parts = @($ver.Split('.')) + @('0', '0', '0') | Select-Object -First 3
$version = ($parts -join '.') + '.0'          # la Store exige que el 4.o numero sea 0
if ($Prueba) { $id.Name = 'F1Zero.F1ZeroDock.Prueba'; $id.Publisher = 'CN=F1Zero Dock Prueba' }   # identidad de prueba para instalar en tu equipo

# carpeta del paquete
$lay = "$root\build\msix-layout"
if (Test-Path $lay) { Remove-Item $lay -Recurse -Force }
New-Item -ItemType Directory "$lay\Assets" | Out-Null
Copy-Item "$root\build\F1ZeroDock.exe" $lay
Copy-Item "$PSScriptRoot\Assets\*.png" "$lay\Assets"
$m = Get-Content "$PSScriptRoot\AppxManifest.template.xml" -Raw -Encoding UTF8
$m = $m.Replace('{{NAME}}', $id.Name).Replace('{{PUBLISHER}}', [Security.SecurityElement]::Escape($id.Publisher)).
        Replace('{{PUBLISHER_DISPLAY}}', [Security.SecurityElement]::Escape($id.PublisherDisplayName)).Replace('{{VERSION}}', $version)
[IO.File]::WriteAllText("$lay\AppxManifest.xml", $m, (New-Object Text.UTF8Encoding $false))

# recursos (escalas e idiomas) y paquete
& "$bin\makepri.exe" createconfig /cf "$root\build\priconfig.xml" /dq es-MX /pv 10.0.0 /o | Out-Null
& "$bin\makepri.exe" new /pr $lay /cf "$root\build\priconfig.xml" /mn "$lay\AppxManifest.xml" /of "$lay\resources.pri" /o | Out-Null
if ($LASTEXITCODE) { throw "makepri fallo ($LASTEXITCODE)" }
$out = "$root\build\F1ZeroDock-$version.msix"
& "$bin\makeappx.exe" pack /d $lay /p $out /o | Out-Null
if ($LASTEXITCODE) { throw "makeappx fallo ($LASTEXITCODE)" }

if ($Prueba) {
    $cert = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq $id.Publisher -and $_.NotAfter -gt (Get-Date) } | Select-Object -First 1
    if (-not $cert) {
        $cert = New-SelfSignedCertificate -Type Custom -Subject $id.Publisher -KeyUsage DigitalSignature -FriendlyName "F1Zero Dock (prueba)" `
            -CertStoreLocation Cert:\CurrentUser\My -TextExtension @("2.5.29.37={text}1.3.6.1.5.5.7.3.3", "2.5.29.19={text}")
    }
    Export-Certificate -Cert $cert -FilePath "$root\build\F1ZeroDock-prueba.cer" | Out-Null
    & "$bin\signtool.exe" sign /fd SHA256 /sha1 $cert.Thumbprint $out | Out-Null
    if ($LASTEXITCODE) { throw "signtool fallo ($LASTEXITCODE)" }
}
Write-Output "Paquete: $out  (version $version, identidad $($id.Name))"
