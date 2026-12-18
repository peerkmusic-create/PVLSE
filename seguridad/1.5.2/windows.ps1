$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$work = Join-Path $env:RUNNER_TEMP 'pvlse152'
$stage = Join-Path $work 'package'
$base = Join-Path $stage 'Motor_1.5'
$null = New-Item -ItemType Directory -Path $base -Force
$installer = Join-Path $work 'PVLSE_1.5.exe'
$hostfile = Join-Path $base 'PVLSE.exe'
$tool = Join-Path $stage 'PVLSE_1.5.2.exe'
function Confirm-FileHash([string] $File, [string] $Expected) {
    if ((Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash -ne $Expected) { throw "Huella inesperada: $File" }
}
$expected = '7563efaf45eea453f80e8896da11ff3ded3880fd5f2ca7a1777252ab64e25c63'
curl.exe --fail --location --silent --show-error --retry 2 --proto '=https' --proto-redir '=https' -o $installer 'https://github.com/peerkmusic-create/PVLSE/releases/download/v1.5/PVLSE_1.5.exe'
if ($LASTEXITCODE -ne 0) { throw 'No se pudo obtener el instalador oficial de la 1.5' }
Confirm-FileHash $installer 'dfdad35ec612ae0059c6859d8b58968feb59bcec59b93ba605c7bc9251165f55'
# Extraer como datos. No ejecutar el instalador ni el motor.
& 'C:\Program Files\7-Zip\7z.exe' e $installer '-y' "-o$base" '$PLUGINSDIR/payload/PVLSE.exe'
if ($LASTEXITCODE -ne 0) { throw 'Fallo en la extracción del motor' }
Confirm-FileHash $hostfile $expected
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$common = @('/nologo','/warnaserror+','/platform:x64','/codepage:65001','/r:System.Management.dll','/r:System.Drawing.dll','/r:System.Windows.Forms.dll','/r:System.Core.dll')
& $compiler @common /target:winexe /win32icon:PVLSE.ico "/out:$tool" Repair.cs Window.cs
if ($LASTEXITCODE -ne 0) { throw 'No se ha podido compilar la herramienta' }
$tests = Join-Path $work 'Tests.exe'
& $compiler @common /target:exe /main:Pvlse.Tests "/out:$tests" Repair.cs Window.cs Tests.cs
if ($LASTEXITCODE -ne 0) { throw 'Fallo al compilar las pruebas' }
& $tests $hostfile
if ($LASTEXITCODE -ne 0) { throw 'Fallo en las pruebas de la reparación' }
if ((Get-Item $tool).VersionInfo.FileVersion -ne '1.5.2.0') { throw 'Versión inválida' }
Copy-Item LEEME.txt $stage
$defender = $null
if (Get-Command Get-MpComputerStatus -ErrorAction SilentlyContinue) {
    try { $defender = Get-MpComputerStatus -ErrorAction Stop } catch { Write-Host 'No se ha podido consultar Defender en el agente.' }
}
if ($defender -and $defender.AntivirusEnabled -and $defender.AMServiceEnabled) {
    $mp = Join-Path $env:ProgramFiles 'Windows Defender\MpCmdRun.exe'
    Write-Host "Defender en el agente: $($defender.AntivirusSignatureVersion)"
    & $mp -Scan -ScanType 3 -File $stage
    if ($LASTEXITCODE -ne 0) { throw 'Defender no completó la revisión' }
    if (Get-MpThreat | Where-Object IsActive) { throw 'Amenaza activa en el agente' }
    Write-Host 'Defender completó el examen del paquete.'
} else { Write-Host 'Defender no disponible en el agente. Pruebas de flujo con simulador.' }
Confirm-FileHash $hostfile $expected
if (!(Test-Path $tool -PathType Leaf)) { throw 'Falta el ejecutable del reparador' }
$zip=Join-Path $work 'PVLSE_1.5.2.zip'
Compress-Archive -Path "$stage\*" -DestinationPath $zip
$verify=Join-Path $work 'verify'
Expand-Archive -Path $zip -DestinationPath $verify
if (@(Get-ChildItem -File -Recurse $verify).Count -ne 3) { throw 'Contenido inesperado' }
Confirm-FileHash (Join-Path $verify 'Motor_1.5\PVLSE.exe') $expected
Confirm-FileHash (Join-Path $verify 'PVLSE_1.5.2.exe') (Get-FileHash $tool).Hash
Confirm-FileHash (Join-Path $verify 'LEEME.txt') (Get-FileHash LEEME.txt).Hash
Get-FileHash $zip,$tool,$hostfile | Format-List
