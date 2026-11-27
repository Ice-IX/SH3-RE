<#
.SYNOPSIS
  Build Silent Hunter III's sh3.exe, Kernel.dll and the other 26 game DLLs / plugins from the reconstructed
  source (docs/BUILDING.md).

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
  4. Kernel.dll (every mode, unless -NoKernel): re\tools\build_kernel.py builds our Kernel.dll
     (the functional build with MSAA and the TEMPORARY GWX collision layout) into <Out>\kernel, checks it
     against your original Kernel.dll, and Kernel.dll / Kernel.map are copied next to sh3.exe. Needs the
     DirectX 9.0a SDK (dxsdk_2003\ in the tooling folder, checked against re\tools\data\kernel_build\tools.sha256).
  5. the other 26 DLLs / plugins (unless -NoDlls or -NoKernel): re\tools\build_all_dlls.py builds them into
     <Out>\dlls\<image>, each checked against the original in your game folder (-GameDir), and copies them
     next to sh3.exe (the game folder keeps every DLL and .act in its root).  With the GWX-compatible exe
     (-Mode cp / cp+mod without -NoGwxCompat) the six plugins GWX ships patched go to <Out>\steam_plugins
     instead, so GWX's own copies stay in use (-NativeGwxPlugins: next to sh3.exe too).  Sound.act needs the
     third-party sources (libogg 1.0, libvorbis 1.0, LAME 3.96.1): the setup finds their archives in
     -Installers by SHA-256, else downloads them from re\tools\data\third_party.json's URLs (not with
     -NoDownload), verifies and extracts them into -ThirdParty (re\tools\third_party.py).

.PARAMETER Installers   folder holding the downloads (searched recursively, matched by size and SHA-256); with
                        -SkipSetup only used to add the DirectX 9.0a SDK to a tooling folder that lacks it
.PARAMETER VS2003       the Visual Studio .NET 2003 disc (mounted ISO / copy); only Vc7\atlmfc is used
.PARAMETER Tools        the tooling folder (default: <repo>\tools)
.PARAMETER Mode         what to build: cp+mod (default: community patches + modernization), cp (community
                        patches only), mod (modernization only), vanilla (the byte-identical 1.4b sh3.exe)
.PARAMETER Out          the output folder (default: <repo>\build\sh3exe for vanilla, <repo>\build\sh3exe_<mode>
                        otherwise, e.g. build\sh3exe_cp_mod)
.PARAMETER NoGwxCompat  cp / cp+mod: build without the TEMPORARY GWX-DLL compatibility layout (then GWX's
                        patched plugins must not be used; docs/community-patches/PLAN.md)
.PARAMETER NoLaa        cp / mod / cp+mod: leave out the large-address-aware (4 GB) flag
.PARAMETER NoKernel     do not build Kernel.dll, nor the other DLLs, which link it (sh3.exe only: then neither
                        the DirectX 9.0a SDK nor the third-party archives are needed)
.PARAMETER NoDlls       build sh3.exe and Kernel.dll only, not the other 26 DLLs / plugins (then the
                        third-party archives are not needed)
.PARAMETER Native       cp / cp+mod: the native mode (docs/community-patches/NATIVE_DLLS.md): every image is
                        ours, the six plugins GWX ships patched included, which carry the H.sie / Stiebler /
                        GWX plugin-side features through sh3.exe's interface (each controlled by its
                        communitypatches.ini key; no ini = vanilla).  Same as -NoGwxCompat -NoGwxCollision.
                        For Steam / retail 1.4b installs and GWX installs alike; GWX's own patched plugins
                        must then not be used.  Without -Native: the GWX-compatible mode (our sh3.exe and
                        Kernel.dll with GWX's patched plugins)
.PARAMETER NativeGwxPlugins  cp / cp+mod with the GWX compatibility: put our builds of the six plugins GWX
                        ships patched (CameraBehavior, EnvSim, SH3Collisions, SH3Sim, SH3Sound, FileManager)
                        next to sh3.exe as well, instead of into <Out>\steam_plugins (our plugins work with
                        this exe too: they take the plugin-side features over through its interface)
.PARAMETER NoGwxCollision  Kernel.dll without the TEMPORARY GWX collision layout device (build_kernel.py
                        --no-gwx-collision; GWX's SH3Collisions collision-damage fix then does not apply, ours
                        does: it needs no layout device)
.PARAMETER KernelOriginal  your original Kernel.dll, which the Kernel build's check compares with (default:
                        Kernel.dll in -GameDir)
.PARAMETER GameDir      your installed game folder (Silent Hunter III 1.4b), read as data only: the original
                        DLLs the checks compare with, RAD's binkw32.dll (movietex.act's import names)
                        (default: the folder of -GameExe; with neither, and no -VanillaDir:
                        <repo>\vanilla\steam\ and <repo>\GWX\ where they exist).  No game folder at all (e.g. a
                        -NoIcon build without -GameExe): Kernel.dll and the other DLLs are built without
                        their checks against the originals (a warning; binkw32's export names then come
                        from re\tools\data\binkw32_exports.json)
.PARAMETER VanillaDir   a second folder with 1.4b originals (a Steam / retail 1.4b install or a backup of
                        its DLLs): per image the checks use the copy that is the 1.4b original; an image
                        whose only copy is another one (GWX's six patched plugins) is built, its check
                        skipped with a warning
.PARAMETER ThirdParty   the extracted third-party sources for Sound.act (default: <Tools>\third_party)
.PARAMETER NoDownload   never download the third-party archives: they must be in -Installers (or already
                        in <ThirdParty>\_downloads)
.PARAMETER GameExe      your own installed sh3.exe: only its icon is taken (the game's art is not in the repo)
.PARAMETER NoIcon       build without the icon (sh3.exe then differs in .rsrc and its size fields)
.PARAMETER SkipSetup    use an existing tooling folder as it is
.PARAMETER UseMsiexec   unpack the .msi files with `msiexec /a` (administrative image) instead of the
                        repository's reader (re\tools\msiextract.py); still no installation
.PARAMETER Jobs         parallel compiles (default 2)
.PARAMETER Python       the Python 3 interpreter (default: python)
.PARAMETER ClTmp        root of cl's private TMP folders (at most 18 characters; default <Tools>\t, else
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
    [switch]$Native,
    [switch]$NoLaa,
    [switch]$NoKernel,
    [switch]$NoDlls,
    [switch]$NativeGwxPlugins,
    [switch]$NoGwxCollision,
    [string]$KernelOriginal,
    [string]$GameDir,
    [string]$VanillaDir,
    [string]$ThirdParty,
    [switch]$NoDownload,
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
$KData = Join-Path $Repo 're\tools\data\kernel_build'
$DData = Join-Path $Repo 're\tools\data\dll_build'
$MsiX = Join-Path $Repo 're\tools\msiextract.py'
$TpPy = Join-Path $Repo 're\tools\third_party.py'
$Tools = [System.IO.Path]::GetFullPath($Tools)
$Out = [System.IO.Path]::GetFullPath($Out)
if (-not $ThirdParty) { $ThirdParty = Join-Path $Tools 'third_party' }
$ThirdParty = [System.IO.Path]::GetFullPath($ThirdParty)
# every mode builds Kernel.dll and the other DLLs (the functional from-source builds) unless switched off;
# the other DLLs link our Kernel.dll's import library, so -NoKernel leaves them out too
$BuildKernel = -not $NoKernel
$BuildDlls = $BuildKernel -and -not $NoDlls
# the six images GWX ships patched (H.sie / Stiebler; docs/community-patches/PLAN.md): with the GWX-compatible
# exe they stay GWX's, so ours go to <Out>\steam_plugins unless -NativeGwxPlugins
$GwxPatched = @('CameraBehavior.act', 'EnvSim.act', 'SH3Collisions.act', 'SH3Sim.act', 'SH3Sound.act', 'FileManager.dll')
# -Native: our six plugins carry the plugin-side features (NATIVE_DLLS.md); the exe without the fixed GWX block,
# Kernel without the GWX collision layout device
if ($Native) {
    $NoGwxCompat = [switch]$true
    $NoGwxCollision = [switch]$true
}
$GwxExe = ($Mode -eq 'cp' -or $Mode -eq 'cp+mod') -and -not $NoGwxCompat
$HoldBack = $BuildDlls -and $GwxExe -and -not $NativeGwxPlugins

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
# the DirectX 9.0a SDK (the DLLs only, not sh3.exe): any one of these forms; the first one found is used.  The download
# dx90asdk.exe is an IExpress package holding the WinZip self-extractor dx9asdk.exe, which holds the SDK
# folder (an uncompressed .msi with its files beside it).  Only Include\ and Lib\d3d9.lib / d3dx9.lib (Kernel),
# dsound.lib (Sound.act) and strmiids.lib (Intro.dll) are taken.
$DxSdk = @(
    @{ Id = 'dx90a'; Kind = 'iexpress'; Name = 'dx90asdk.exe (DirectX 9.0a SDK, the download)'; Size = 228726880;
       Sha = 'cc4a64f9b408270ddf32d990dea11a70c7cf038167da051ec14546efed056815' },
    @{ Id = 'dx9a'; Kind = 'sfxzip'; Name = 'dx9asdk.exe (DirectX 9.0a SDK, the self-extractor inside dx90asdk.exe)';
       Size = 233182720; Sha = '248e37cc0c25463e7ea2f85a58e72ea79a0b4dd63b3f54792e14ef20bdcd68d0' },
    @{ Id = 'dxmsi'; Kind = 'msi'; Name = 'Microsoft DirectX 9.0 SDK.msi (DirectX 9.0a SDK, unpacked: the SDK folder)';
       Size = 3365376; Sha = '32c43dabe8f570f2226385ab429efb65f9e9a00a465a85bcc84af468a3d31d5e' }
)
$DxOnly = '^(include/|lib/(d3dx?9|dsound|strmiids)\.lib$)'
$DxHint = 'the DirectX 9.0a SDK is needed for Kernel.dll and the other DLLs: put dx90asdk.exe (228,726,880 bytes, SHA-256 cc4a64f9...; or the unpacked SDK folder with "Microsoft DirectX 9.0 SDK.msi") into -Installers, or build sh3.exe alone: -NoKernel'
# the .NET Framework SDK 1.1's VC 7.1 libraries: msvcrt / oldnames (sh3.exe, Kernel), libcmt / kernel32 (the
# static-CRT images StateMachine.dll and Intro.dll)
$NetOnly = '^program files/microsoft visual studio \.net 2003/vc7/lib/(msvcrt|oldnames|libcmt|kernel32)\.lib$'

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

function Find-DxSdk($dir) {
    # the first form of the DirectX 9.0a SDK found in $dir (by size and SHA-256), or $null
    if (-not $dir -or -not (Test-Path $dir)) { return $null }
    $files = Get-ChildItem -LiteralPath $dir -Recurse -File
    foreach ($d in $DxSdk) {
        foreach ($f in ($files | Where-Object { $_.Length -eq $d.Size })) {
            if ((Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLower() -eq $d.Sha) {
                Say "ok  $($d.Name): $($f.FullName)"
                return @{ Kind = $d.Kind; Path = $f.FullName }
            }
        }
    }
    return $null
}

function Invoke-DxSetup($dx, $dest = (Join-Path $Tools 'dxsdk_2003'), $only = $DxOnly) {
    # DirectX 9.0a SDK: Include\ and the libraries above -> <Tools>\dxsdk_2003 (nothing is run)
    if (Test-Path $dest) { Fail "$dest exists already: remove it first, or run with -SkipSetup" }
    Say 'DirectX 9.0a SDK: unpacking'
    $stage = Join-Path $Tools '_dxstage'
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    switch ($dx.Kind) {
        'iexpress' {
            Invoke-Py $MsiX iexpress $dx.Path $stage --only '^dx9asdk\.exe$'
            Invoke-Py $MsiX sfxzip (Join-Path $stage 'dx9asdk.exe') $dest --only $only
        }
        'sfxzip' { Invoke-Py $MsiX sfxzip $dx.Path $dest --only $only }
        'msi' { Expand-Msi $dx.Path $dest $only }
    }
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
}

function Get-Missing($manifest) {
    # the manifest's relative paths that are missing in the tooling folder
    $miss = @()
    foreach ($line in Get-Content -LiteralPath $manifest) {
        if (-not $line) { continue }
        $rel = ($line -split ' \*', 2)[1]
        if (-not (Test-Path -LiteralPath (Join-Path $Tools ($rel -replace '/', '\')))) { $miss += $rel }
    }
    return $miss
}

function Find-Download($dir, $id) {
    # one entry of $Downloads in $dir (by size and SHA-256), or $null
    $d = $Downloads | Where-Object { $_.Id -eq $id }
    foreach ($f in (Get-ChildItem -LiteralPath $dir -Recurse -File | Where-Object { $_.Length -eq $d.Size })) {
        if ((Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLower() -eq $d.Sha) {
            Say "ok  $($d.Name): $($f.FullName)"
            return $f.FullName
        }
    }
    return $null
}

function Complete-DllTools {
    # -SkipSetup on a tooling folder made before the other DLLs were added: unpack only the four libraries
    # they need beyond sh3.exe's and Kernel's (re\tools\data\dll_build\tools.sha256) from -Installers
    $miss = Get-Missing (Join-Path $DData 'tools.sha256')
    if (-not $miss -or -not $Installers -or -not (Test-Path $Installers)) { return }
    $stage = Join-Path $Tools '_dllstage'
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    $net = @($miss | Where-Object { $_ -like 'netsdk11/*' })
    if ($net) {
        $f = Find-Download $Installers 'netsdk'
        if ($f) {
            Say '.NET Framework SDK 1.1: adding libcmt.lib / kernel32.lib'
            Invoke-Py $MsiX iexpress $f (Join-Path $stage 'netsdk')
            Expand-Msi (Join-Path $stage 'netsdk\netfxsdk.msi') (Join-Path $stage 'net') $NetOnly
            foreach ($rel in $net) {
                Copy-Item -LiteralPath (Join-Path $stage ('net\' + ($rel.Substring(9) -replace '/', '\'))) -Destination (Join-Path $Tools ($rel -replace '/', '\'))
            }
        }
    }
    $dxm = @($miss | Where-Object { $_ -like 'dxsdk_2003/*' })
    if ($dxm -and (Test-Path (Join-Path $Tools 'dxsdk_2003'))) {
        $dx = Find-DxSdk $Installers
        if ($dx) {
            Say 'DirectX 9.0a SDK: adding dsound.lib / strmiids.lib'
            Invoke-DxSetup $dx (Join-Path $stage 'dx') '^lib/(dsound|strmiids)\.lib$'
            foreach ($rel in $dxm) {
                Copy-Item -LiteralPath (Join-Path $stage ('dx\' + ($rel.Substring(11) -replace '/', '\'))) -Destination (Join-Path $Tools ($rel -replace '/', '\'))
            }
        }
    }
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
}

function Invoke-ThirdPartySetup {
    # Sound.act's third-party sources: verified in place, else the archives from -Installers (by size and
    # SHA-256) or downloaded from the manifest's URLs, checked, extracted into $ThirdParty (nothing is run)
    & $Python $TpPy verify --root $ThirdParty | Out-Null
    if ($LASTEXITCODE -eq 0) { Say "third-party sources: verified ($ThirdParty)"; return }
    Say "third-party sources (libogg 1.0, libvorbis 1.0, LAME 3.96.1) -> $ThirdParty"
    $targs = @($TpPy, 'extract', '--root', $ThirdParty, '--downloads', (Join-Path $ThirdParty '_downloads'))
    if ($Installers -and (Test-Path $Installers)) { $targs += @('--search', $Installers) }
    if (-not $NoDownload) { $targs += '--download' }
    & $Python @targs
    if ($LASTEXITCODE -ne 0) {
        Fail 'the third-party sources Sound.act needs are missing (above: each archive, its URL and SHA-256, and where to put it); or build without the other DLLs: -NoDlls'
    }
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

function Test-Manifest($manifest = (Join-Path $Data 'tools.sha256'), $what = 'toolchain', $hint = '') {
    $bad = 0; $n = 0
    foreach ($line in Get-Content -LiteralPath $manifest) {
        if (-not $line) { continue }
        $sha, $rel = $line -split ' \*', 2
        $p = Join-Path $Tools ($rel -replace '/', '\')
        $n++
        if (-not (Test-Path -LiteralPath $p)) { Write-Host "  missing $rel"; $bad++; continue }
        if ((Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLower() -ne $sha) { Write-Host "  differs $rel"; $bad++ }
    }
    if ($bad) { Fail "$bad of $n $what files missing or different in $Tools$hint" }
    Say "${what}: all $n files the build uses are present and identical ($Tools)"
}

function Invoke-Setup {
    $found = Find-Installers $Installers
    $atl = Find-Atlmfc $VS2003
    $dx = Find-DxSdk $Installers
    if (-not $dx) {
        if ($BuildKernel) { Fail $DxHint }
        Say 'DirectX 9.0a SDK not in -Installers: not unpacked (only Kernel.dll needs it)'
    }
    $stage = Join-Path $Tools '_stage'
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    New-Item -ItemType Directory -Force $stage | Out-Null
    $dirs = @('vc71', 'psdk2003', 'netsdk11', 'vs2003')
    if ($dx) { $dirs += 'dxsdk_2003' }
    foreach ($d in $dirs) {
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
    Expand-Msi (Join-Path $stage 'netsdk\netfxsdk.msi') (Join-Path $Tools 'netsdk11') $NetOnly
    # Visual Studio .NET 2003: ATL 7.1 headers and atls.lib (copied from the disc)
    Say 'Visual Studio .NET 2003: copying ATL 7.1'
    Copy-Tree (Join-Path $atl 'include') (Join-Path $Tools 'vs2003\atlmfc\include')
    New-Item -ItemType Directory -Force (Join-Path $Tools 'vs2003\atlmfc\lib') | Out-Null
    Copy-Item (Join-Path $atl 'lib\atls.lib') (Join-Path $Tools 'vs2003\atlmfc\lib\atls.lib')
    Remove-Item -Recurse -Force $stage
    if ($dx) { Invoke-DxSetup $dx }
}

# ------------------------------------------------------------------ main
Say "repository $Repo"
& $Python -c "import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)"
if ($LASTEXITCODE -ne 0) { Fail "Python 3.8 or newer is needed ($Python)" }
$needMods = @()
if ((-not $SkipSetup -or $Installers) -and -not $UseMsiexec) { $needMods += 'olefile' }   # .msi reading (also -SkipSetup's additions)
if ($GameExe -or $BuildKernel) { $needMods += 'pefile' }      # the icon; Kernel.dll's check (check_dll.py)
foreach ($m in ($needMods | Select-Object -Unique)) {
    & $Python -c "import $m"
    if ($LASTEXITCODE -ne 0) { Fail "the Python package $m is missing: $Python -m pip install $m" }
}
if ($NoKernel -and ($NoGwxCollision -or $KernelOriginal -or $NoDlls -or $NativeGwxPlugins)) {
    Say 'WARNING: -NoKernel given: -NoGwxCollision / -KernelOriginal / -NoDlls / -NativeGwxPlugins ignored'
}
if ($NoKernel) { Say 'note: -NoKernel builds sh3.exe alone (the other DLLs link our Kernel.dll, so they are left out too)' }
if ($Native -and $Mode -ne 'cp' -and $Mode -ne 'cp+mod') {
    Say "note: -Native only matters with -Mode cp / cp+mod (the community patches); with -Mode $Mode every DLL goes next to sh3.exe anyway and the plugins' features stay off (no interface in this sh3.exe)"
}
if ($NativeGwxPlugins -and -not $GwxExe) {
    Say 'note: -NativeGwxPlugins only matters with the GWX-compatible exe (-Mode cp / cp+mod without -NoGwxCompat); every DLL goes next to sh3.exe anyway'
}

# the game folders the DLL checks read their originals from (as data only): -GameDir, else the folder of
# -GameExe, and -VanillaDir; with none of them, on the project machine, the repository's vanilla\steam\ and GWX\
$gameDirs = @()
if ($GameDir) {
    if (-not (Test-Path -LiteralPath $GameDir)) { Fail "-GameDir $GameDir does not exist" }
    $gameDirs += [System.IO.Path]::GetFullPath($GameDir)
} elseif ($GameExe) {
    $gameDirs += Split-Path -Parent ([System.IO.Path]::GetFullPath($GameExe))
}
if ($VanillaDir) {
    if (-not (Test-Path -LiteralPath $VanillaDir)) { Fail "-VanillaDir $VanillaDir does not exist" }
    $gameDirs += [System.IO.Path]::GetFullPath($VanillaDir)
}
if (-not $gameDirs) {
    foreach ($c in @((Join-Path $Repo 'vanilla\steam'), (Join-Path $Repo 'GWX'))) {
        if (Test-Path -LiteralPath (Join-Path $c 'Kernel.dll')) { $gameDirs += $c }
    }
}

# the original Kernel.dll the Kernel build's check compares with (read as data only)
$kOrig = $null
if ($BuildKernel) {
    $kOrig = $KernelOriginal
    if (-not $kOrig) {
        foreach ($d in $gameDirs) {
            $c = Join-Path $d 'Kernel.dll'
            if (Test-Path -LiteralPath $c) { $kOrig = $c; break }
        }
    }
    if ($KernelOriginal -and -not (Test-Path -LiteralPath $KernelOriginal)) { Fail "-KernelOriginal $KernelOriginal does not exist" }
    if (-not $kOrig) {
        # no game folder given (e.g. a -NoIcon build without -GameExe): build only, the check is skipped
        $SkipKernelCheck = $true
        Say "WARNING: no original Kernel.dll (no -GameExe / -GameDir / -KernelOriginal): Kernel.dll is built without its check against the original"
    } else {
        $kOrig = [System.IO.Path]::GetFullPath($kOrig)
        $kh = (Get-FileHash -LiteralPath $kOrig -Algorithm SHA256).Hash.ToLower()
        if ($kh -ne 'db47476c623976ba821bd0436c77c0cf7f308d819c9a653bacbb9c9c813f3242') {
            Say "WARNING: $kOrig is not the 1.4b Kernel.dll the project checks against (SHA-256 $kh); the check may fail"
        }
        Say "original Kernel.dll for the check: $kOrig"
    }
}
if ($BuildDlls) {
    if (-not $gameDirs) {
        $SkipDllChecks = $true
        Say "WARNING: no game folder (no -GameExe / -GameDir / -VanillaDir): the other DLLs are built without their checks against the originals"
    } else {
        Say "original DLLs for the checks: $($gameDirs -join ', ')"
    }
}

if (-not $SkipSetup) { Invoke-Setup }
elseif ($BuildKernel -and $Installers -and -not (Test-Path (Join-Path $Tools 'dxsdk_2003'))) {
    # -SkipSetup on a tooling folder made before the Kernel build was added: unpack only the DirectX SDK
    $dx = Find-DxSdk $Installers
    if (-not $dx) { Fail $DxHint }
    Invoke-DxSetup $dx
}
if ($SkipSetup -and $BuildDlls) { Complete-DllTools }
if ($BuildKernel) {
    Test-Manifest (Join-Path $KData 'tools.sha256') 'DirectX 9.0a SDK' (": $DxHint (-SkipSetup with -Installers adds it to an existing tooling folder)")
}
if ($BuildDlls) {
    Test-Manifest (Join-Path $DData 'tools.sha256') 'DLL build libraries' (': dsound.lib / strmiids.lib (DirectX 9.0a SDK) and libcmt.lib / kernel32.lib (.NET Framework SDK 1.1); -SkipSetup with -Installers (the .NET SDK setup.exe and the DirectX SDK) adds them to an existing tooling folder, or -NoDlls')
    Invoke-ThirdPartySetup
}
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
    # cl's TMP must be exactly 34 characters long (re\tools\cltmp.py): its root at most 20 for cl's
    # folders (cl.<pid>.<filler>) and 18 for the /LTCG links' (link.<pid>.<filler>: Kernel.dll, SH3Sim.act)
    if (-not $ClTmp) {
        $ClTmp = Join-Path $Tools 't'
        if ($ClTmp.Length -gt 18) {
            if ($madeSubst) { $ClTmp = 'E:\t' }
            elseif ($eDrive) { $ClTmp = 'E:\sh3_cltmp' }
            else { Fail "the tooling folder path is too long for cl's TMP: use a shorter -Tools (at most 16 characters) or -ClTmp" }
        }
    }
    if ($ClTmp.Length -gt 18) { Fail "-ClTmp must be at most 18 characters long (cl's and link's TMP folders below it are exactly 34)" }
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
    if ($BuildKernel) {
        # Kernel.dll: the functional build (MSAA; the TEMPORARY GWX collision layout unless -NoGwxCollision)
        $kOut = Join-Path $Out 'kernel'
        $env:SH3MATCH_TMP = Join-Path $kOut 'tmp'
        $kargs = @((Join-Path $Repo 're\tools\build_kernel.py'), $kOut, '--jobs', "$Jobs")
        if ($SkipKernelCheck) { $kargs += '--no-check' } else { $kargs += @('--original', $kOrig) }
        if ($NoGwxCollision) { $kargs += '--no-gwx-collision' }
        if ($Mode -ne 'vanilla') { $kargs += '--stability' }   # stage 2: the category A fixes ([Stability] Enabled)
        Say "building Kernel.dll into $kOut ..."
        & $Python @kargs
        $krc = $LASTEXITCODE
        # exit 1 = a check failed (check.json written after this build's link); a Python error also exits 1
        $kck = Join-Path $kOut 'check.json'
        $kdllNew = Join-Path $kOut 'Kernel.dll'
        if ($krc -eq 1 -and (Test-Path -LiteralPath $kck) -and (Test-Path -LiteralPath $kdllNew) -and
            ((Get-Item -LiteralPath $kck).LastWriteTime -ge (Get-Item -LiteralPath $kdllNew).LastWriteTime)) {
            Fail "Kernel.dll: the check against $kOrig failed ($kck)"
        }
        if ($krc -ne 0) { Fail "Kernel.dll: the compile or link failed ($krc; $kOut\link.log)" }
        foreach ($f in 'Kernel.dll', 'Kernel.map') { Copy-Item -LiteralPath (Join-Path $kOut $f) -Destination (Join-Path $Out $f) -Force }
    }
    if ($BuildDlls) {
        # the other 26 images (build_all_dlls.py, dependency order, each linking our import libraries; Kernel's
        # from <Out>\kernel), each checked against the original in the game folder(s)
        $dOut = Join-Path $Out 'dlls'
        $env:SH3MATCH_TMP = Join-Path $dOut 'tmp'
        $env:SH3_THIRD_PARTY = $ThirdParty
        $dargs = @((Join-Path $Repo 're\tools\build_all_dlls.py'), $dOut, '--jobs', "$Jobs", '--exclude', 'kernel',
                   '--implib-dir', $kOut)
        if ($SkipDllChecks) { $dargs += '--no-check' }
        if ($Mode -ne 'vanilla') { $dargs += '--stability' }   # stage 2: the category A fixes ([Stability] Enabled)
        foreach ($d in $gameDirs) { $dargs += @('--original-dir', $d) }
        Say "building the other 26 DLLs / plugins into $dOut (a few minutes) ..."
        & $Python @dargs
        $drc = $LASTEXITCODE
        $sumFile = Join-Path $dOut 'summary.json'
        if (-not (Test-Path -LiteralPath $sumFile)) { Fail "the DLL build stopped ($drc) before writing $sumFile" }
        # (Windows PowerShell 5.1 passes a JSON array down the pipeline as ONE object: unwrap it in a variable)
        $rows = Get-Content -Raw -LiteralPath $sumFile | ConvertFrom-Json
        $rows = @($rows)
        $bad = @($rows | Where-Object { -not $_.built -or ($_.check -ne 'PASS' -and $_.check -ne 'SKIPPED') })
        if ($bad -or $drc -ne 0 -or $rows.Count -ne 26) {
            foreach ($r in $bad) {
                $why = $(if (-not $r.built) { "not built: $($r.error)" } else { "check $($r.check): $(@($r.failures) -join '; ')" })
                Write-Host "  $($r.dll): $why"
            }
            Fail "the DLL build failed for $($bad.Count) image(s) (exit $drc; $($rows.Count) of 26 images in the summary): see above and $dOut\<image>\build.log / check.json"
        }
        $held = Join-Path $Out 'steam_plugins'
        if ($HoldBack) { New-Item -ItemType Directory -Force $held | Out-Null }
        foreach ($r in $rows) {
            $from = Join-Path (Join-Path $dOut $r.image) $r.dll
            $dest = $(if ($HoldBack -and ($GwxPatched -contains $r.dll)) { $held } else { $Out })
            Copy-Item -LiteralPath $from -Destination (Join-Path $dest $r.dll) -Force
            if ($HoldBack -and ($GwxPatched -contains $r.dll) -and (Test-Path -LiteralPath (Join-Path $Out $r.dll))) {
                Say "WARNING: $Out\$($r.dll) is left from an earlier build; this build keeps it in steam_plugins\ (GWX's patched copy stays in use)"
            }
        }
    }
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
} else {
    $exp = Get-Content -Raw (Join-Path $Data 'expected.json') | ConvertFrom-Json
    $want = $(if ($NoIcon) { $exp.sha256_no_icon } else { $exp.sha256 })
    if ($NoRich) { Say 'built with -NoRich: link''s own Rich header (not comparable with the reference hash)' }
    elseif ($h -eq $want) { Say "identical to the reference build of this source tree ($($exp.note))" }
    else { Say "differs from the reference build ($want); expected if the sources changed since re\tools\data\sh3exe_build was recorded, or with another icon" }
}
$copy = @('sh3.exe')
if ($Mode -ne 'vanilla') { $copy += 'communitypatches.ini' }
if ($BuildKernel) {
    $kdll = Join-Path $Out 'Kernel.dll'
    $kh = (Get-FileHash -LiteralPath $kdll -Algorithm SHA256).Hash.ToLower()
    $layout = $(if ($NoGwxCollision) { 'free layout (-NoGwxCollision)' } else { 'with the TEMPORARY GWX collision layout' })
    Say "Kernel.dll: $kdll ($layout; $(if ($SkipKernelCheck) { 'check SKIPPED: no original given' } else { 'check PASS' }); Kernel.map next to it for crash analysis)"
    Say "SHA-256: $kh (differs per build: link writes the current time; compare with re\tools\check_dll.py)"
    Say 'Kernel.dll and the other DLLs import MSVCR71.dll / MSVCP71.dll, as the originals do; the game folder ships them'
    $copy += 'Kernel.dll'
} elseif (Test-Path (Join-Path $Out 'Kernel.dll')) {
    Say "WARNING: $Out\Kernel.dll is left from an earlier build (-NoKernel builds none)"
}
if ($BuildDlls) {
    $inRoot = @($rows | Where-Object { -not ($HoldBack -and ($GwxPatched -contains $_.dll)) })
    $skipped = @($rows | Where-Object { $_.check -eq 'SKIPPED' })
    Say "the other DLLs / plugins: $($inRoot.Count) next to sh3.exe in $Out ($(if ($SkipDllChecks) { 'checks SKIPPED: no game folder given' } else { "check PASS$(if ($skipped) { ', ' + $skipped.Count + ' check(s) skipped' })" })); per-image builds, maps and checks in $Out\dlls\<image>\"
    if (-not $SkipDllChecks) { foreach ($r in $skipped) { Say "WARNING: $($r.dll): check skipped: $($r.check_skipped)" } }
    if ($HoldBack) {
        Say "GWX-compatible mode: kept apart in $Out\steam_plugins\: our $($GwxPatched -join ', ') - with GWX keep GWX's patched copies; for a Steam / retail 1.4b install use these (they carry the plugin-side features too, through sh3.exe's interface). All ours next to sh3.exe: build with -Native"
    } elseif ($GwxExe) {
        Say "-NativeGwxPlugins: our $($GwxPatched -join ', ') are next to sh3.exe too and carry the plugin-side features through sh3.exe's interface"
    } elseif ($Native) {
        Say "native mode: every image is ours; the six plugins GWX ships patched ($($GwxPatched -join ', ')) carry the H.sie / Stiebler / GWX plugin-side features (communitypatches.ini; no ini = vanilla). Do not use GWX's patched plugins with this sh3.exe"
    }
    $copy += '<the DLLs / .act files next to sh3.exe>'
} elseif ($BuildKernel) {
    $old = @($GwxPatched + @('DrawLib.dll', 'Sound.act', 'Multiplayer.act', 'Intro.dll') | Where-Object { Test-Path (Join-Path $Out $_) })
    if ($old) { Say "WARNING: $Out holds DLLs left from an earlier build ($($old -join ', ')...; -NoDlls builds none)" }
}
Say "install: $($copy -join ' + ') into a COPY of the game folder (every DLL and .act goes into the game folder's root, next to sh3.exe); back up the originals there first (docs/BUILDING.md, docs/dll-rebuild/KERNEL_TEST.md, docs/community-patches/STATUS.md, docs/modernization/RESOLUTION.md)"
exit 0
