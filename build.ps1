<#
.SYNOPSIS
  Build Silent Hunter III's sh3.exe from the reconstructed source (docs/BUILDING.md).

.DESCRIPTION
  1. setup (skipped with -SkipSetup): finds the toolchain installers in -Installers by SHA-256, unpacks
     them into the tooling folder -Tools WITHOUT installing anything (no Program Files, no registry, no
     PATH change, no shortcuts; deleting the folder removes everything), and checks every file the build
     uses against re\tools\data\sh3exe_build\tools.sha256.
  2. source path: the original build compiled from e:\ubi_projects\silenthunter_root (some headers'
     __FILE__ strings spell it out), so E:\ubi_projects must lead to this clone's src\ folder: a
     junction on an existing E: drive, or a temporary `subst E:` of a folder inside -Tools.
  3. build (-Mode, default cp+mod on this branch): re\tools\build_cp.py builds the community patches and
     the modernization (resolution / UI scaling) into sh3.exe in -Out, with communitypatches.ini next to it,
     and checks the GWX-DLL compatibility (re\tools\check_cp_compat.py). It first builds the byte-identical
     sh3.exe as its reference. -Mode vanilla runs only re\tools\build_sh3exe.py: the byte-identical 1.4b
     sh3.exe, compared with the recorded reference hash.

.PARAMETER Installers   folder holding the downloads (searched recursively, matched by size and SHA-256)
.PARAMETER VS2003       the Visual Studio .NET 2003 disc (mounted ISO / copy); only Vc7\atlmfc is used
.PARAMETER Tools        the tooling folder (default: <repo>\tools)
.PARAMETER Mode         what to build: cp+mod (default: community patches + modernization), cp (community
                        patches only), mod (modernization only), vanilla (the byte-identical 1.4b sh3.exe)
.PARAMETER Out          the output folder (default: <repo>\build\sh3exe for vanilla, <repo>\build\sh3exe_<mode>
                        otherwise, e.g. build\sh3exe_cp_mod)
.PARAMETER NoGwxCompat  cp / cp+mod: build without the TEMPORARY GWX-DLL compatibility layout (then GWX's
                        patched plugins must not be used; docs/community-patches/PLAN.md)
.PARAMETER NoLaa        cp / mod / cp+mod: leave out the large-address-aware (4 GB) flag
.PARAMETER GameExe      your own installed sh3.exe: only its icon is taken (the game's art is not in the repo)
.PARAMETER NoIcon       build without the icon (sh3.exe then differs in .rsrc and its size fields)
.PARAMETER SkipSetup    use an existing tooling folder as it is
.PARAMETER UseMsiexec   unpack the .msi files with `msiexec /a` (administrative image) instead of the
                        repository's reader (re\tools\msiextract.py); still no installation
.PARAMETER Jobs         parallel compiles (default 2)
.PARAMETER Python       the Python 3 interpreter (default: python)
.PARAMETER ClTmp        root of cl's private TMP folders (at most 20 characters; default <Tools>\t, else
                        E:\t on the subst drive, else E:\sh3_cltmp)
.PARAMETER SetupOnly    stop after the setup and the toolchain check
.PARAMETER NoRich       vanilla only: keep the Rich header link writes (default: the FITTED post-link step
                        writes the recovered entries of the original link; docs/BUILDING.md)
.PARAMETER AllowPathMismatch  build even when E:\ubi_projects cannot be made (other __FILE__ strings:
                        the image is not byte-identical)
#>
[CmdletBinding()]
param(
    [ValidateSet('cp+mod', 'cp', 'mod', 'vanilla')]
    [string]$Mode = 'cp+mod',
    [switch]$NoGwxCompat,
    [switch]$NoLaa,
    [string]$Installers,
    [string]$VS2003,
    [string]$Tools,
    [string]$Out,
    [string]$GameExe,
    [switch]$NoIcon,
    [switch]$SkipSetup,
    [switch]$UseMsiexec,
    [int]$Jobs = 2,
    [string]$Python = 'python',
    [string]$ClTmp,
    [switch]$SetupOnly,
    [switch]$NoRich,
    [switch]$AllowPathMismatch
)

$ErrorActionPreference = 'Stop'
$Repo = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Tools) { $Tools = Join-Path $Repo 'tools' }
if (-not $Out) {
    if ($Mode -eq 'vanilla') { $Out = Join-Path $Repo 'build\sh3exe' }
    else { $Out = Join-Path $Repo ('build\sh3exe_' + ($Mode -replace '\+', '_')) }
}
$Data = Join-Path $Repo 're\tools\data\sh3exe_build'
$MsiX = Join-Path $Repo 're\tools\msiextract.py'
$Tools = [System.IO.Path]::GetFullPath($Tools)
$Out = [System.IO.Path]::GetFullPath($Out)

function Say($msg) { Write-Host "[build] $msg" }
function Fail($msg) { Write-Host "[build] ERROR: $msg" -ForegroundColor Red; exit 1 }

function Invoke-Py {
    # a simple function: every argument (also --only ..) reaches python unchanged through $args
    $pyArgs = @($args)
    & $Python @pyArgs
    if ($LASTEXITCODE -ne 0) { Fail "python $($pyArgs -join ' ') failed ($LASTEXITCODE)" }
}

# ------------------------------------------------------------------ the installers
# name, size, SHA-256 (the copies the project was built with; see docs/BUILDING.md)
$Downloads = @(
    @{ Id = 'vctk';   Name = 'VCToolkitSetup.exe (Visual C++ Toolkit 2003, 1.01)'; Size = 32948392;
       Sha = 'c040f6ffbc2259426dd523b7561575fe1704b58bc37092fbfe27b64aefc449f6' },
    @{ Id = 'netsdk'; Name = 'setup.exe (.NET Framework SDK 1.1)'; Size = 111366152;
       Sha = 'ebcc8af65b21e7d736797a03b1fbf2fc7f929955cf57f6488c3f52e902d0f7dc' }
)
$PsdkCabs = @(
    'e20fa695e5ac114671cc975e48a73ba593670434ab4b8dce895df0234d93f9df', 'd65e116ce802cd2d01c74251dd309465bbea83d34bf5a609c8ac9093d82344b3',
    '2b7bb79ed2db093a88566280e85c187525a9085f1ab6a0ab6ae4dea95d3f153f', '7af87c1f182c1c0ee5583e796672ddacb0cf1fa9742ac4803777f3233a439708',
    '8cb82051eed5697bd24333eae1cfb749829237e530844d6475eec8e0551b70d8', '71fac82b1d213fb4a0aed4a7a71e304521fe842cbd66cca8017ef570a342c581',
    '1873c835afa4a6c47fd2a24fe5203641aff743863f6ac5e3938fac94e804cd67', 'eb4e0447554f117f719da09859547979913420beb0e666f65220689afe713eba',
    '66759d83844b7497903bdd20a8164a31bf46c4648f11a6dd04aaa067b054d6fe', 'a802fcca9eff773d44fb7306c01ec34072098fecdaed570fdb8ab049af458594',
    'a0bf3e3467026ca7e8dc33e4e7977ce1ae8ec22d91e0d0ea93ba9d9233f650d2', '6c208a15529be78f92c1c5e937b4e87aa5b23b8fd5f93d129050579687b20786',
    '350e24f5dd52d8c5c7d20afc5874b2c0867429d95d59b18ad2cd7d4466006b48')
for ($i = 1; $i -le 13; $i++) {
    $Downloads += @{ Id = "psdk$i"; Name = "PSDK-FULL.$i.cab (Platform SDK February 2003)";
                     Size = $(if ($i -eq 13) { 24343136 } else { 26221140 }); Sha = $PsdkCabs[$i - 1] }
}
$AtlsSha = '8b352ea9c19c64d158086b50041d604d8b0a20930c74feedfa5a2c831ba31bf4'

function Find-Installers($dir) {
    if (-not $dir -or -not (Test-Path $dir)) { Fail "-Installers <folder with the downloads> is required for the setup (or use -SkipSetup)" }
    $files = Get-ChildItem -LiteralPath $dir -Recurse -File
    $found = @{}
    foreach ($d in $Downloads) {
        foreach ($f in ($files | Where-Object { $_.Length -eq $d.Size })) {
            if ((Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLower() -eq $d.Sha) { $found[$d.Id] = $f.FullName; break }
        }
        if (-not $found.ContainsKey($d.Id)) { Fail "not found in ${dir}: $($d.Name), $($d.Size) bytes, SHA-256 $($d.Sha)" }
        Say "ok  $($d.Name): $($found[$d.Id])"
    }
    # the PSDK set must sit in one folder under its own names (each cabinet names the next one)
    $psdkDir = Split-Path $found['psdk1']
    for ($i = 1; $i -le 13; $i++) {
        if ((Split-Path $found["psdk$i"]) -ne $psdkDir -or (Split-Path -Leaf $found["psdk$i"]) -ne "PSDK-FULL.$i.cab") {
            Fail "the 13 PSDK-FULL.N.cab files must be together in one folder under their original names"
        }
    }
    return $found
}

function Find-Atlmfc($root) {
    if (-not $root) { Fail "-VS2003 <Visual Studio .NET 2003 disc or copy> is required for the setup (ATL 7.1: atlmfc\include, atlmfc\lib\atls.lib)" }
    foreach ($rel in @('Program Files\Microsoft Visual Studio .NET 2003\Vc7\atlmfc', 'Vc7\atlmfc', 'atlmfc')) {
        $p = Join-Path $root $rel
        if (Test-Path (Join-Path $p 'lib\atls.lib')) {
            $h = (Get-FileHash -LiteralPath (Join-Path $p 'lib\atls.lib') -Algorithm SHA256).Hash.ToLower()
            if ($h -ne $AtlsSha) { Fail "$p\lib\atls.lib has SHA-256 $h, expected $AtlsSha (Visual Studio .NET 2003, ATL 7.10)" }
            Say "ok  ATL 7.1: $p"
            return $p
        }
    }
    Fail "no Vc7\atlmfc\lib\atls.lib below $root"
}

function Expand-Msi($msi, $dest, $only) {
    if ($UseMsiexec) {
        # administrative image: unpacks, registers nothing (UNTESTED on the project machine)
        New-Item -ItemType Directory -Force $dest | Out-Null
        $p = Start-Process -FilePath 'msiexec.exe' -ArgumentList @('/a', "`"$msi`"", '/qb', "TARGETDIR=`"$dest`"") -Wait -PassThru
        if ($p.ExitCode -ne 0) { Fail "msiexec /a $msi failed ($($p.ExitCode))" }
    } else {
        Invoke-Py $MsiX msi $msi $dest --only $only
    }
}

function Copy-Tree($from, $to) {
    New-Item -ItemType Directory -Force $to | Out-Null
    Copy-Item -Path (Join-Path $from '*') -Destination $to -Recurse -Force
}

function Test-Manifest {
    $bad = 0; $n = 0
    foreach ($line in Get-Content -LiteralPath (Join-Path $Data 'tools.sha256')) {
        if (-not $line) { continue }
        $sha, $rel = $line -split ' \*', 2
        $p = Join-Path $Tools ($rel -replace '/', '\')
        $n++
        if (-not (Test-Path -LiteralPath $p)) { Write-Host "  missing $rel"; $bad++; continue }
        if ((Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLower() -ne $sha) { Write-Host "  differs $rel"; $bad++ }
    }
    if ($bad) { Fail "$bad of $n toolchain files missing or different in $Tools" }
    Say "toolchain: all $n files the build uses are present and identical ($Tools)"
}

function Invoke-Setup {
    $found = Find-Installers $Installers
    $atl = Find-Atlmfc $VS2003
    $stage = Join-Path $Tools '_stage'
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    New-Item -ItemType Directory -Force $stage | Out-Null
    foreach ($d in 'vc71', 'psdk2003', 'netsdk11', 'vs2003') {
        if (Test-Path (Join-Path $Tools $d)) { Fail "$Tools\$d exists already: remove it first, or run with -SkipSetup" }
    }
    # Visual C++ Toolkit 2003 1.01: the .msi inside the InstallShield launcher, then its program folder
    Say 'Visual C++ Toolkit 2003: unpacking'
    Invoke-Py $MsiX isx $found['vctk'] (Join-Path $stage 'vctk') --only '\.msi$'
    $msi = Join-Path $stage 'vctk\Microsoft Visual C++ Toolkit 2003.msi'
    Expand-Msi $msi (Join-Path $stage 'vctk_admin') '.'
    Copy-Tree (Join-Path $stage 'vctk_admin\program files\Microsoft Visual C++ Toolkit 2003') (Join-Path $Tools 'vc71')
    # Platform SDK February 2003: CoreSDK (headers, libraries, RC, cvtres) and the IE SDK's Shlwapi.h
    Say 'Platform SDK February 2003: unpacking'
    Invoke-Py $MsiX cab $found['psdk1'] (Join-Path $stage 'psdk') --only '^setup/(CoreSDK-(x86|common)|IESDK-(x86|common))'
    Expand-Msi (Join-Path $stage 'psdk\setup\CoreSDK-x86.msi') (Join-Path $Tools 'psdk2003') `
        '^(common/include/|common/lib/[^/]+$|x86/bin/(rc\.exe|rcdll\.dll)$|bin/win64/(cvtres\.exe|msvcr70\.dll)$)'
    Expand-Msi (Join-Path $stage 'psdk\setup\IESDK-x86.msi') (Join-Path $stage 'iesdk') '^common/include/shlwapi\.h$'
    New-Item -ItemType Directory -Force (Join-Path $Tools 'psdk2003\iesdk\include') | Out-Null
    Copy-Item (Join-Path $stage 'iesdk\common\include\Shlwapi.h') (Join-Path $Tools 'psdk2003\iesdk\include\shlwapi.h')
    # .NET Framework SDK 1.1: the VC 7.1 msvcrt.lib / oldnames.lib
    Say '.NET Framework SDK 1.1: unpacking'
    Invoke-Py $MsiX iexpress $found['netsdk'] (Join-Path $stage 'netsdk')
    Expand-Msi (Join-Path $stage 'netsdk\netfxsdk.msi') (Join-Path $Tools 'netsdk11') `
        '^program files/microsoft visual studio \.net 2003/vc7/lib/(msvcrt|oldnames)\.lib$'
    # Visual Studio .NET 2003: ATL 7.1 headers and atls.lib (copied from the disc)
    Say 'Visual Studio .NET 2003: copying ATL 7.1'
    Copy-Tree (Join-Path $atl 'include') (Join-Path $Tools 'vs2003\atlmfc\include')
    New-Item -ItemType Directory -Force (Join-Path $Tools 'vs2003\atlmfc\lib') | Out-Null
    Copy-Item (Join-Path $atl 'lib\atls.lib') (Join-Path $Tools 'vs2003\atlmfc\lib\atls.lib')
    Remove-Item -Recurse -Force $stage
}

# ------------------------------------------------------------------ main
Say "repository $Repo"
& $Python -c "import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)"
if ($LASTEXITCODE -ne 0) { Fail "Python 3.8 or newer is needed ($Python)" }
$needMods = @()
if (-not $SkipSetup -and -not $UseMsiexec) { $needMods += 'olefile' }
if ($GameExe) { $needMods += 'pefile' }
foreach ($m in $needMods) {
    & $Python -c "import $m"
    if ($LASTEXITCODE -ne 0) { Fail "the Python package $m is missing: $Python -m pip install $m" }
}

if (-not $SkipSetup) { Invoke-Setup }
Test-Manifest
if ($SetupOnly) { exit 0 }

# the source path E:\ubi_projects -> <repo>\src
$src = Join-Path $Repo 'src'
$madeSubst = $false
$madeJunction = $null
$ubi = 'E:\ubi_projects'
$madeClTmp = $null
try {
    $eDrive = Get-PSDrive -Name E -PSProvider FileSystem -ErrorAction SilentlyContinue
    if ($eDrive) {
        if (Test-Path $ubi) {
            $item = Get-Item $ubi -Force
            $target = $item.Target
            if ($target -is [array]) { $target = $target[0] }
            if (-not $target -or ([System.IO.Path]::GetFullPath($target).TrimEnd('\') -ne $src.TrimEnd('\'))) {
                Fail "$ubi exists and does not lead to $src (it must be a junction to this clone's src folder; remove or repoint it)"
            }
            Say "source path: $ubi -> $src (existing junction)"
        } else {
            New-Item -ItemType Junction -Path $ubi -Target $src | Out-Null
            $madeJunction = $ubi
            Say "source path: made junction $ubi -> $src (removed again at the end)"
        }
    } else {
        $edir = Join-Path $Tools 'edrive'
        New-Item -ItemType Directory -Force $edir | Out-Null
        if (-not (Test-Path (Join-Path $edir 'ubi_projects'))) {
            New-Item -ItemType Junction -Path (Join-Path $edir 'ubi_projects') -Target $src | Out-Null
        }
        & subst.exe E: $edir
        if ($LASTEXITCODE -ne 0) {
            if (-not $AllowPathMismatch) { Fail "subst E: failed; free the drive letter E: or use -AllowPathMismatch" }
        } else {
            $madeSubst = $true
            Say "source path: subst E: -> $edir (E:\ubi_projects -> $src; removed again at the end)"
        }
    }
    if ($madeSubst -or $eDrive) {
        $env:SH3_UBI = $ubi
    } else {
        Say 'WARNING: building from the clone path itself: __FILE__ strings differ, the image is not byte-identical'
        $env:SH3_UBI = $src
    }
    # cl's TMP must be exactly 34 characters long (re\tools\cltmp.py): its root at most 20
    if (-not $ClTmp) {
        $ClTmp = Join-Path $Tools 't'
        if ($ClTmp.Length -gt 20) {
            if ($madeSubst) { $ClTmp = 'E:\t' }
            elseif ($eDrive) { $ClTmp = 'E:\sh3_cltmp' }
            else { Fail "the tooling folder path is too long for cl's TMP: use a shorter -Tools (at most 18 characters) or -ClTmp" }
        }
    }
    if ($ClTmp.Length -gt 20) { Fail "-ClTmp must be at most 20 characters long" }
    if (-not (Test-Path $ClTmp)) { New-Item -ItemType Directory -Force $ClTmp | Out-Null; $madeClTmp = $ClTmp }
    $clTmp = $ClTmp

    $env:SH3_TOOLS = $Tools
    $env:SH3_ROOT = $Repo
    $env:SH3_CLTMP_ROOT = $clTmp
    $env:BUILDTUS_OUT = Join-Path $Out 'tus'
    $env:SH3MATCH_TMP = Join-Path $Out 'tmp'
    New-Item -ItemType Directory -Force $Out | Out-Null
    if ($Mode -eq 'vanilla') {
        $bargs = @((Join-Path $Repo 're\tools\build_sh3exe.py'), $Out, '--jobs', "$Jobs")
        if ($NoRich) { $bargs += '--no-rich' }
    } else {
        $bargs = @((Join-Path $Repo 're\tools\build_cp.py'), $Out, '--jobs', "$Jobs", '--mode', $Mode)
        if ($NoGwxCompat) { $bargs += '--no-gwx-compat' }
        if ($NoLaa) { $bargs += '--no-laa' }
        if ($NoRich) { Say 'WARNING: -NoRich only applies to -Mode vanilla; ignored' }
    }
    if ($NoIcon) {
        $bargs += '--no-icon'
    } else {
        if (-not $GameExe) { Fail "-GameExe <your sh3.exe> (for the icon) or -NoIcon is required" }
        $ico = Join-Path $Out 'sh3.ico'
        Invoke-Py (Join-Path $Repo 're\tools\sh3_icon.py') $GameExe $ico
        $ih = (Get-FileHash -LiteralPath $ico -Algorithm SHA256).Hash.ToLower()
        if ($ih -ne 'd8d79052f8b25ebd4958d017c148b25f823c2c045d21c6b9706dabbc5ddfcc66') {
            Say "WARNING: the icon of $GameExe is not SH3 1.4b's (SHA-256 $ih): the image will differ in .rsrc"
        }
        $bargs += @('--icon', $ico)
    }
    if ($Mode -eq 'vanilla') { Say 'building the byte-identical sh3.exe (159 translation units, then the link) ...' }
    else { Say "building sh3.exe, mode $Mode (first the byte-identical reference, then the patched build) ..." }
    Invoke-Py @bargs
} finally {
    if ($madeJunction) { cmd.exe /c rmdir "$madeJunction" | Out-Null }
    if ($madeSubst) { & subst.exe E: /D | Out-Null }
    if ($madeClTmp -and (Test-Path $madeClTmp) -and -not (Get-ChildItem $madeClTmp -Force)) { Remove-Item $madeClTmp -Force }
}
$exe = Join-Path $Out 'sh3.exe'
$h = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLower()
Say "sh3.exe: $exe"
Say "SHA-256: $h"
if ($Mode -ne 'vanilla') {
    if ($Mode -ne 'mod' -and -not $NoGwxCompat) {
        $env:SH3_TOOLS = $Tools
        $env:SH3_ROOT = $Repo
        Invoke-Py (Join-Path $Repo 're\tools\check_cp_compat.py') $Out
    }
    $ini = Join-Path $Out 'communitypatches.ini'
    if (Test-Path $ini) { Say "communitypatches.ini (GWX settings): $ini - copy it next to sh3.exe (no ini = vanilla behaviour)" }
    Say 'install: sh3.exe + communitypatches.ini into a COPY of the game folder (docs/community-patches/STATUS.md, docs/modernization/RESOLUTION.md)'
    exit 0
}
$exp = Get-Content -Raw (Join-Path $Data 'expected.json') | ConvertFrom-Json
$want = $(if ($NoIcon) { $exp.sha256_no_icon } else { $exp.sha256 })
if ($NoRich) { Say 'built with -NoRich: link''s own Rich header (not comparable with the reference hash)' }
elseif ($h -eq $want) { Say "identical to the reference build of this source tree ($($exp.note))" }
else { Say "differs from the reference build ($want); expected if the sources changed since re\tools\data\sh3exe_build was recorded, or with another icon" }
