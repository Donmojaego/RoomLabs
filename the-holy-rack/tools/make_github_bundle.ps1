$proj = "C:\Users\compa\.gemini\antigravity\scratch\TheHolyRack"
$stage = Join-Path $proj "build\gh_stage"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
$pluginDst = Join-Path $stage "the-holy-rack"
$wfDst = Join-Path $stage ".github\workflows"
New-Item -ItemType Directory -Force -Path $pluginDst, $wfDst | Out-Null

foreach ($dir in @("assets","docs","installer","source","tests","tools","ui")) {
    Copy-Item (Join-Path $proj $dir) (Join-Path $pluginDst $dir) -Recurse -Force
}
foreach ($file in @("CMakeLists.txt","licensing.json","LICENSE","RAPPORT-TESTS.md")) {
    if (Test-Path (Join-Path $proj $file)) {
        Copy-Item (Join-Path $proj $file) (Join-Path $pluginDst $file) -Force
    }
}
Copy-Item (Join-Path $proj ".github\workflows\the-holy-rack.yml") (Join-Path $wfDst "the-holy-rack.yml") -Force

$zipOut = Join-Path $proj "dist\TheHolyRack-GitHub-Ready.zip"
if (Test-Path $zipOut) { Remove-Item $zipOut -Force }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($stage, $zipOut)
Write-Host "Archive GitHub prête : $zipOut"
