# Pre-Build Event for Release builds: checks that versionNumber in TT32App.cpp
# matches current.txt (the version uploaded for the update check at startup).
# Usage: CheckVersion.ps1 <path to current.txt> <path to TT32App.cpp>
# Does nothing if current.txt does not exist.
param($versionFile, $sourceFile)

if (-not (Test-Path $versionFile)) { exit 0 }

$file   = (Get-Content $versionFile -Raw).Trim()
$source = [regex]::Match((Get-Content $sourceFile -Raw), '(?<=versionNumber\s*=\s*")[^"]*').Value

if ($file -ne $source) {
    Write-Host "${sourceFile} : error : versionNumber ($source) differs from current.txt ($file)"
    exit 1
}

Write-Host "Version ${source}: TT32App.cpp and current.txt agree"
exit 0
