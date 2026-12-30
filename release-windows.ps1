<#
.SYNOPSIS
  Builds the Windows game, zips it and attaches the zip to a GitHub release.

.DESCRIPTION
  The Mac and Linux files of a release come from .github/workflows/release-mac-linux.yml, which runs
  when a v* tag is pushed and creates the release. This is the Windows half, run on a Windows machine
  after that:

    1. build.bat Release generals, the game alone and none of the tests (skipped with -SkipBuild);
    2. the files the build puts into GeneralsMD\Run, and only those, into a staging folder: generals.exe,
       the FFmpeg, DLSS and runtime DLLs, and the fork's own data from GeneralsMD\Code\Data,
       laid out as the build's post-build step lays it out (CMakeLists.txt, "generals.exe");
    3. that folder zipped as ZeroHourReforged-<tag>-Windows-x64.zip in the repository root;
    4. the zip uploaded to the release <tag> (skipped with -NoUpload).

  Run\ itself is never zipped: Tools\vendor.ps1 also puts the Reforged art add-ons there
  (Reforged*.big, over a gigabyte, which players get through the launcher), and a run leaves its logs.
  The game's own .big files are not needed: generals.exe finds the player's Zero Hour itself.

.EXAMPLE
  .\release-windows.ps1 -Tag v6.1.0
    Builds, zips and uploads to the release v6.1.0 of fjf2002/CnCGeneralsZH-Reforged.

.EXAMPLE
  .\release-windows.ps1 -Tag v6.1.0 -SkipBuild -NoUpload
    Zips the build already in GeneralsMD\Run and stops there, to look at the zip first.
#>
param(
	[Parameter(Mandatory = $true)][string]$Tag,
	[string]$Repo = 'fjf2002/CnCGeneralsZH-Reforged',
	[switch]$SkipBuild,
	[switch]$NoUpload
)

$ErrorActionPreference = 'Stop'
$Root = $PSScriptRoot
$RunDir = Join-Path $Root 'GeneralsMD\Run'
$DataDir = Join-Path $Root 'GeneralsMD\Code\Data'

function Fail([string]$message) {
	Write-Host "[release] ERROR: $message" -ForegroundColor Red
	exit 1
}

# --- before the long build: the release has to exist, and gh has to be able to write to it ---
if (-not $NoUpload) {
	$gh = Get-Command gh -ErrorAction SilentlyContinue
	if (-not $gh) { Fail 'gh (GitHub CLI) is not installed: winget install GitHub.cli, then gh auth login' }
	& gh auth status *> $null
	if ($LASTEXITCODE -ne 0) { Fail 'gh is not logged in: gh auth login' }
	& gh release view $Tag -R $Repo *> $null
	if ($LASTEXITCODE -ne 0) {
		Fail "$Repo has no release $Tag. Push the tag first (git push origin $Tag); the Mac and Linux workflow creates the release."
	}
}

# --- 1. the build ---
if (-not $SkipBuild) {
	Write-Host '[release] building Release generals'
	& cmd /c "`"$(Join-Path $Root 'build.bat')`" Release generals"
	if ($LASTEXITCODE -ne 0) { Fail 'build.bat Release generals failed' }
}

$exe = Join-Path $RunDir 'generals.exe'
if (-not (Test-Path $exe)) { Fail "$exe is not there: build first, or leave out -SkipBuild" }
if ($SkipBuild) {
	$commitTime = [DateTime]::Parse((& git -C $Root log -1 --format=%cI))
	if ((Get-Item $exe).LastWriteTime -lt $commitTime) {
		Write-Host '[release] WARNING: generals.exe is older than the last commit; it may not be this checkout''s build' -ForegroundColor Yellow
	}
}

# --- 2. the staging folder ---
$stage = Join-Path ([IO.Path]::GetTempPath()) "zhr-release-$Tag"
$game = Join-Path $stage 'ZeroHourReforged'
Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $game | Out-Null

function Copy-Required([string]$from, [string]$to) {
	if (-not (Test-Path $from)) { Fail "$from is missing" }
	$parent = Split-Path -Parent $to
	if ($parent) { New-Item -ItemType Directory -Force $parent | Out-Null }
	Copy-Item -Recurse -Force $from $to
}

# From Run\: what the build made there
Copy-Required $exe (Join-Path $game 'generals.exe')
$ffmpeg = @(Get-ChildItem -LiteralPath $RunDir -File | Where-Object { $_.Name -match '^(avcodec|avformat|avutil|swresample|swscale)-\d+\.dll$' })
if ($ffmpeg.Count -ne 5) { Fail "expected the five FFmpeg DLLs in $RunDir, found $($ffmpeg.Count)" }
$ffmpeg | ForEach-Object { Copy-Item $_.FullName $game }
foreach ($optional in @('BrowserEngine.dll', 'zhr_dlss.dll', 'nvngx_dlss.dll', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll')) {
	$file = Join-Path $RunDir $optional
	if (Test-Path $file) { Copy-Item $file $game }
}

# From Code\Data: the fork's own files, where the post-build step puts them
Copy-Required (Join-Path $DataDir 'INI') (Join-Path $game 'Data\INI')
Copy-Required (Join-Path $DataDir 'Patch.str') (Join-Path $game 'Data\Patch.str')
foreach ($folder in @('Cursors', 'Audio', 'Scripts', 'Turkish', 'German', 'Ukrainian', 'Russian', 'French', 'Arabic')) {
	Copy-Required (Join-Path $DataDir $folder) (Join-Path $game "Data\$folder")
}
Copy-Required (Join-Path $DataDir 'Install_Final.bmp') (Join-Path $game 'Install_Final.bmp')
Copy-Required (Join-Path $DataDir 'Art\Textures') (Join-Path $game 'Art\Textures')
Copy-Required (Join-Path $DataDir 'Art\W3D') (Join-Path $game 'Art\W3D')
foreach ($folder in @('Window', 'Scenarios', 'Cinema')) {
	Copy-Required (Join-Path $DataDir $folder) (Join-Path $game $folder)
}
$shaders = Join-Path $DataDir 'dx11shaders.shipped'
if (Test-Path $shaders) { Copy-Item $shaders $game }

Set-Content -Encoding ASCII -Path (Join-Path $game 'README.txt') -Value @"
Zero Hour Reforged $Tag for Windows

Unpack this folder anywhere and start generals.exe. It finds your own Command & Conquer Generals
Zero Hour (Steam, the EA app, retail or First Decade) by itself, and asks for its folder once if it
cannot. Nothing is written into your Zero Hour folder.

To name the folder yourself: generals.exe -root "C:\path\to\Zero Hour"
"@

# --- 3. the zip ---
$zip = Join-Path $Root "ZeroHourReforged-$Tag-Windows-x64.zip"
Remove-Item -Force $zip -ErrorAction SilentlyContinue
Write-Host "[release] zipping $game"
Compress-Archive -Path $game -DestinationPath $zip -CompressionLevel Optimal
Remove-Item -Recurse -Force $stage
$megabytes = [Math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host "[release] $zip ($megabytes MB)"

# --- 4. the upload ---
if ($NoUpload) {
	Write-Host '[release] -NoUpload: not uploaded'
	exit 0
}
& gh release upload $Tag $zip -R $Repo --clobber
if ($LASTEXITCODE -ne 0) { Fail 'gh release upload failed' }
Write-Host "[release] uploaded to https://github.com/$Repo/releases/tag/$Tag"
