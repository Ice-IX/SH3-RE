# sh3paths.ps1 -- dot-sourced by build.ps1 and build_vs.ps1: this machine's settings, by the same rules as
# re\tools\sh3config.py: the environment variable, else sh3paths.ini (SH3_PATHS_FILE, else <repo>\sh3paths.ini, else
# the main checkout's when this is a git worktree), else $null.  Write the file with
# `python -I re\tools\setup_paths.py`.
#
#   Get-Sh3Setting <key> <repo>     key: tools, build_path, third_party, vanilla, game, gwx, onealex, ffmpeg, pinned
#   Test-Sh3Pinned <repo>           $false when [toolset] pinned = 0 (or SH3_PINNED_TOOLSET=0)

$script:Sh3Keys = @{
    tools = @('paths', 'SH3_TOOLS'); build_path = @('paths', 'SH3_UBI'); third_party = @('paths', 'SH3_THIRD_PARTY')
    vanilla = @('paths', 'SH3_VANILLA'); game = @('paths', 'SH3_GAME'); gwx = @('paths', 'SH3_GWX')
    onealex = @('paths', 'SH3_ONEALEX'); ffmpeg = @('paths', 'SH3_FFMPEG_DIR'); pinned = @('toolset', 'SH3_PINNED_TOOLSET')
}
$script:Sh3Ini = $null

function Get-Sh3PathsFile([string]$Repo) {
    if ($env:SH3_PATHS_FILE) { return $env:SH3_PATHS_FILE }
    $f = Join-Path $Repo 'sh3paths.ini'
    if (Test-Path -LiteralPath $f) { return $f }
    # (only a git worktree, whose .git is a file, needs git; a downloaded copy has no .git and may have no git.
    # Under the callers' ErrorActionPreference Stop, PowerShell 5.1 turns git's stderr into a terminating error.)
    if (-not (Test-Path -LiteralPath (Join-Path $Repo '.git') -PathType Leaf)) { return $f }
    if (-not (Get-Command git -ErrorAction SilentlyContinue)) { return $f }
    $common = $null
    try {
        $eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
        $common = & git -C $Repo rev-parse --path-format=absolute --git-common-dir 2>$null
    } catch { $common = $null } finally { $ErrorActionPreference = $eap }
    if ($LASTEXITCODE -eq 0 -and $common -and (Split-Path -Leaf $common) -eq '.git') {
        $other = Join-Path (Split-Path -Parent $common) 'sh3paths.ini'
        if (Test-Path -LiteralPath $other) { return $other }
    }
    return $f
}

function Read-Sh3Ini([string]$Repo) {
    if ($null -ne $script:Sh3Ini) { return $script:Sh3Ini }
    $ini = @{}
    $f = Get-Sh3PathsFile $Repo
    if (Test-Path -LiteralPath $f) {
        $section = ''
        foreach ($line in Get-Content -LiteralPath $f -Encoding UTF8) {
            $t = ($line -replace '\s[;#].*$', '').Trim()
            if (-not $t -or $t.StartsWith(';') -or $t.StartsWith('#')) { continue }
            if ($t -match '^\[(.+)\]$') { $section = $Matches[1].Trim().ToLower(); continue }
            if ($t -match '^([^=]+)=(.*)$') { $ini["$section.$($Matches[1].Trim().ToLower())"] = $Matches[2].Trim().Trim('"') }
        }
    }
    $script:Sh3Ini = $ini
    return $ini
}

function Get-Sh3Setting([string]$Key, [string]$Repo) {
    $k = $script:Sh3Keys[$Key]
    $v = [Environment]::GetEnvironmentVariable($k[1])
    if (-not $v) { $v = (Read-Sh3Ini $Repo)["$($k[0]).$Key"] }
    if ($v) { return $v.Trim().Trim('"') }
    return $null
}

function Test-Sh3Pinned([string]$Repo) {
    $v = Get-Sh3Setting 'pinned' $Repo
    return -not ($v -and @('0', 'false', 'no', 'off') -contains $v.ToLower())
}
