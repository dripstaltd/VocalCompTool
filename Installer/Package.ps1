param(
    [string]$Build = "$PSScriptRoot\..\build",
    [string]$Wix = "$Build\wix314"
)
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path -LiteralPath $Build).Path
$bundle = Join-Path $Build 'VocalComp_artefacts\Release\VST3\Vocal Comp.vst3'
$readme = Join-Path $PSScriptRoot 'README.txt'
$info = Get-Content -LiteralPath "$bundle\Contents\Resources\moduleinfo.json" -Raw
if ($info -notmatch '"Version"\s*:\s*"(\d+\.\d+\.\d+)"') { throw 'Missing VST3 version' }
$version = $Matches[1]
if (!(Get-Content -LiteralPath $readme -First 1).Contains(" $version ")) { throw 'Update README.txt version' }
$dir = Join-Path $Build "release-$version"
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$base = Join-Path $dir "Vocal-Comp-$version-Windows-x64"
& "$Wix\candle.exe" -nologo -arch x64 "-dBundle=$bundle" "-dVersion=$version" "-dReadme=$readme" -out "$Build\VocalComp.wixobj" "$PSScriptRoot\VocalComp.wxs"
if ($LASTEXITCODE) { throw 'WiX compiler failed' }
& "$Wix\light.exe" -nologo -ext WixUIExtension -spdb -out "$base.msi" "$Build\VocalComp.wixobj"
if ($LASTEXITCODE) { throw 'WiX linker failed' }
Copy-Item -LiteralPath $readme -Destination $dir -Force
Add-Type -AssemblyName System.IO.Compression.FileSystem
$stream = [IO.File]::Create("$base.zip")
$zip = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($part in @('Plugin.ico','desktop.ini','Contents/Resources/moduleinfo.json','Contents/x86_64-win/Vocal Comp.vst3')) {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$bundle/$part", "Vocal Comp.vst3/$part") | Out-Null
    }
    [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $readme, 'README.txt') | Out-Null
} finally { $zip.Dispose() }
Get-FileHash -LiteralPath "$base.msi","$base.zip","$dir\README.txt" | ForEach-Object {
    "$($_.Hash.ToLower())  $([IO.Path]::GetFileName($_.Path))"
} | Set-Content -LiteralPath "$dir\SHA256SUMS.txt" -Encoding ascii
Get-Content -LiteralPath "$dir\SHA256SUMS.txt"
