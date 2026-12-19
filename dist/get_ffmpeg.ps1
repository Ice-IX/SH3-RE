<#
.SYNOPSIS
  Fetches the FFmpeg DLLs the x64 build of Silent Hunter III needs for its menu movie, into the game folder.

.DESCRIPTION
  The x64 build plays the menu background movie (data\Movies\BackGrnd\Back1.bik, Bink) with FFmpeg, which it
  loads at run time from the game folder. This project does not ship FFmpeg; this script downloads it for you:

    1. asks GitHub for the newest FFmpeg 9.x "win64-lgpl-shared" build of BtbN's FFmpeg-Builds
       (https://github.com/BtbN/FFmpeg-Builds, now github.com/FFmpeg-Builds/FFmpeg-Builds),
    2. downloads it and checks its SHA-256 against the digest GitHub publishes for that file,
    3. copies only the five DLLs the game needs (avformat-63, avcodec-63, avutil-61, swscale-10,
       swresample-7) and FFmpeg's licence text (as FFmpeg-LICENSE.txt) into the game folder.

  Without these DLLs the x64 build still runs; the menu background is black and the log says why.
  The x86 build does not need FFmpeg (it uses the game's binkw32.dll).

  FFmpeg is licensed under the LGPL (these builds: LGPL version 3). Its source code is at https://ffmpeg.org/
  and, for the exact build, linked from the release page of FFmpeg-Builds.

  Only the 9.x series is used: FFmpeg keeps its binary interface within one major version only, and the game
  looks for these exact DLL names.

.PARAMETER GameFolder
  The folder with the x64 sh3.exe. Default: the folder this script is in.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File get_ffmpeg.ps1
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File get_ffmpeg.ps1 -GameFolder "D:\Games\SH3 x64"
#>
param(
    [string]$GameFolder = $PSScriptRoot
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'        # Invoke-WebRequest is very slow in 5.1 with the progress bar
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

$Major = 9
$Dlls = @('avformat-63.dll', 'avcodec-63.dll', 'avutil-61.dll', 'swscale-10.dll', 'swresample-7.dll')
$Api = 'https://api.github.com/repos/BtbN/FFmpeg-Builds/releases/latest'
$Headers = @{ 'User-Agent' = 'sh3-get-ffmpeg'; 'Accept' = 'application/vnd.github+json' }

function Get-PeMachine([string]$path) {
    $b = [IO.File]::ReadAllBytes($path)
    $pe = [BitConverter]::ToInt32($b, 0x3c)
    return [BitConverter]::ToUInt16($b, $pe + 4)
}

# --- the game folder ---
if (-not $GameFolder) { $GameFolder = (Get-Location).Path }
$GameFolder = (Resolve-Path -LiteralPath $GameFolder).Path
$exe = Join-Path $GameFolder 'sh3.exe'
if (-not (Test-Path -LiteralPath $exe)) {
    throw "No sh3.exe in '$GameFolder'. Put this script next to the x64 sh3.exe, or pass -GameFolder."
}
if ((Get-PeMachine $exe) -ne 0x8664) {
    throw "'$exe' is not the x64 build. Only the x64 build uses FFmpeg; the x86 build plays the movie with binkw32.dll."
}

# --- the newest 9.x lgpl-shared build ---
Write-Host "Asking GitHub for the newest FFmpeg $Major.x build ..."
$rel = Invoke-RestMethod -Uri $Api -Headers $Headers
$pattern = "^ffmpeg-n$Major\.(\d+)(\.\d+)?-latest-win64-lgpl-shared-$Major\.\d+(\.\d+)?\.zip$"
$asset = $rel.assets | Where-Object { $_.name -match $pattern } |
         Sort-Object { [int]([regex]::Match($_.name, $pattern).Groups[1].Value) } | Select-Object -Last 1
if (-not $asset) {
    throw "The latest FFmpeg-Builds release has no win64-lgpl-shared $Major.x archive. See $($rel.html_url)"
}
if (-not $asset.digest -or $asset.digest -notmatch '^sha256:([0-9a-fA-F]{64})$') {
    throw "GitHub publishes no SHA-256 digest for $($asset.name); not downloading it unchecked."
}
$want = $Matches[1].ToLowerInvariant()
Write-Host "Found $($asset.name) ($([math]::Round($asset.size / 1MB)) MB)."

# --- download, check, extract (in a new temporary folder) ---
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('sh3-ffmpeg-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tmp | Out-Null
try {
    $zip = Join-Path $tmp $asset.name
    Write-Host 'Downloading ...'
    Invoke-WebRequest -Uri $asset.browser_download_url -Headers @{ 'User-Agent' = 'sh3-get-ffmpeg' } -OutFile $zip -UseBasicParsing
    $got = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($got -ne $want) {
        throw "SHA-256 mismatch for $($asset.name): expected $want, got $got. Nothing was copied."
    }
    Write-Host "SHA-256 OK ($want)."

    $out = Join-Path $tmp 'x'
    Expand-Archive -LiteralPath $zip -DestinationPath $out
    $bin = Get-ChildItem -LiteralPath $out -Directory | ForEach-Object { Join-Path $_.FullName 'bin' } |
           Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    if (-not $bin) { throw "No bin folder in $($asset.name)." }
    foreach ($d in $Dlls) {
        $p = Join-Path $bin $d
        if (-not (Test-Path -LiteralPath $p)) {
            throw "$($asset.name) has no $d (a new FFmpeg release may have renamed it). Nothing was copied."
        }
        if ((Get-PeMachine $p) -ne 0x8664) { throw "$d in $($asset.name) is not an x64 DLL. Nothing was copied." }
    }
    $lic = Get-ChildItem -LiteralPath $out -Recurse -Filter 'LICENSE.txt' | Select-Object -First 1

    # --- copy into the game folder ---
    foreach ($d in $Dlls) {
        Copy-Item -LiteralPath (Join-Path $bin $d) -Destination $GameFolder -Force
        Write-Host "  copied $d"
    }
    if ($lic) {
        Copy-Item -LiteralPath $lic.FullName -Destination (Join-Path $GameFolder 'FFmpeg-LICENSE.txt') -Force
        Write-Host '  copied FFmpeg-LICENSE.txt'
    }
}
finally {
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host ''
Write-Host "Done: FFmpeg from $($asset.name) is in $GameFolder."
Write-Host 'FFmpeg is free software under the GNU LGPL (this build: version 3), by the FFmpeg developers;'
Write-Host 'source: https://ffmpeg.org/ and the FFmpeg-Builds release page. It is not part of this project.'
