param(
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][string]$OutputDir
)
$ErrorActionPreference = 'Stop'
$root = New-Item -ItemType Directory -Path $OutputDir
$folder = New-Item -ItemType Directory -Path "$root/InternetBilling"
$app = "$folder/InternetBilling.exe"
Copy-Item -LiteralPath $Executable -Destination $app
Copy-Item "$PSScriptRoot/licenses" -Destination $folder -Recurse
& windeployqt.exe --release --no-translations --no-compiler-runtime --no-opengl-sw --no-system-d3d-compiler --verbose 0 $app
if ($LASTEXITCODE) { throw 'windeployqt failed' }
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'MSVC not found' }
$crt = Get-ChildItem "$vs/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT" -Directory |
    Sort-Object { [version]$_.Parent.Parent.Name } -Descending | Select-Object -First 1
if (!$crt) { throw 'No x64 CRT directory' }
Copy-Item "$($crt.FullName)/*.dll" -Destination $folder
foreach ($file in 'platforms/qwindows.dll','sqldrivers/qsqlite.dll','Qt6Sql.dll','msvcp140.dll','vcruntime140.dll') {
    if (!(Test-Path "$folder/$file")) { throw "Missing $file" }
}
$zip = "$root/InternetBilling-1.0.0-win64.zip"
[IO.Compression.ZipFile]::CreateFromDirectory($folder.FullName,$zip,[IO.Compression.CompressionLevel]::Optimal,$true)
$verify = "$root/check"
[IO.Compression.ZipFile]::ExtractToDirectory($zip,$verify)
$oldPath = $env:Path
try {
    $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
    $proc = Start-Process -FilePath "$verify/InternetBilling/InternetBilling.exe" -WorkingDirectory "$verify/InternetBilling" -ArgumentList '--demo','--smoke-test' -WindowStyle Hidden -PassThru
    if (!$proc.WaitForExit(30000) -or $proc.ExitCode -ne 0) { throw 'Packaged application failed smoke test' }
} finally {
    $env:Path = $oldPath
}
Get-FileHash $zip
