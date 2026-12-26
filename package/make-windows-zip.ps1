# Builds the Windows version and makes dist\TeachMePiano Windows.zip, ready for itch.io.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$dist = Join-Path $root 'dist'
$folder = Join-Path $dist 'TeachMePiano'
$zip = Join-Path $dist 'TeachMePiano Windows.zip'

# both are only set by publish.yml
cmake -B "$root\build" -S $root "-DTEACHMEPIANO_ITCH_PAGE=$env:ITCH_PAGE" "-DTEACHMEPIANO_VERSION=$env:VERSION" | Out-Null
cmake --build "$root\build" --config Release --target TeachMePiano | Select-String 'error|TeachMePiano.exe'
if ($LASTEXITCODE -ne 0) { throw 'The build failed. Is the app still open?' }

New-Item -ItemType Directory -Force $folder | Out-Null
Copy-Item "$root\build\TeachMePiano_artefacts\Release\TeachMePiano.exe" $folder
Copy-Item "$PSScriptRoot\how-to-open-on-windows.txt" "$folder\How to open it.txt"
Copy-Item "$root\LICENSE" "$folder\License.txt"
Copy-Item "$root\Piano\CREDITS.md" "$folder\Credits, piano sound.txt"
Copy-Item "$root\Songs\CREDITS.md" "$folder\Credits, songs.txt"
Compress-Archive -Path $folder -DestinationPath $zip -Force
Get-Item $zip | Select-Object Name, Length
