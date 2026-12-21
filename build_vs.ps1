<#
.SYNOPSIS
  Build Silent Hunter III (sh3.exe and the game DLLs / plugins) with Visual Studio 2022 through sh3.sln:
  stage 3a, x86 (docs/BUILDING.md "Visual Studio 2022 build"; docs/modernization/STAGE3A_WORKPLAN.md section 5), and
  with -Arch x64 the x64 configuration of stage 3c (docs/modernization/STAGE3C_WORKPLAN.md step X2).
  The VC7.1 build stays build.cmd / build.ps1.

.DESCRIPTION
  1. finds Visual Studio through vswhere (%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe; no
     install path is assumed): the first installation that has the pinned MSVC toolset, and its MSBuild.exe;
  2. checks the pin (vs\Directory.Build.props: SH3PinVCToolsVersion, SH3PinWindowsSdk) and names the Visual Studio
     Installer component to add when something is missing.  MSBuild checks it again per project
     (vs\Directory.Build.targets SH3CheckToolchain), and every TU checks _MSC_FULL_VER (vs\shared\toolchain_check.h);
  3. the setup hook: when <Tools>\dxsdk_jun10 lacks the D3DX files (or with -Setup), runs WP1's
     vs\setup\dxsdk_jun10.py --tools <Tools> [--exe <DXSDK_Jun10.exe>] (Python; it extracts from Microsoft's exe as
     data, runs nothing in it);
  4. runs MSBuild on sh3.sln (Release|Win32, or Release|x64 with -Arch x64) with -Out / -Tools / -ThirdParty / -Icon
     as properties.
  5. after a Build / Rebuild: re\tools\check_crt_init.py <Out> (Python) checks in every linker map of <Out> that each
     [Stability] switch initializer lies in the C runtime's initializer table, and fails the build when one does
     not (such a switch would be ignored, always 0: the x64 SH3Sim.act of v3.0.1, vs\shared\toolchain_check.h).

.PARAMETER Arch         x86 (default: Release|Win32), x64 (Release|x64, stage 3c) or both (x86, then x64, each into
                        its default -Out; -Out is not allowed with both)
.PARAMETER Out          the output folder in the game folder's layout (default <repo>\build\vs2022\Release, for x64
                        <repo>\build\vs2022\x64\Release);
                        intermediates in <Out>\obj, the MSBuild log in <Out>\msbuild.log
.PARAMETER Tools        the tooling folder (default %SH3_TOOLS%, else sh3paths.ini tools, else <repo>\tools, as build.ps1);
                        holds dxsdk_jun10\
.PARAMETER ThirdParty   the extracted third-party sources: Sound.act's, and musl's for sh3libm (default <Tools>\third_party)
.PARAMETER Project      build only these projects (comma-separated names from sh3.sln, e.g. StateMachine,property)
                        and what they reference
.PARAMETER Target       Build (default), Rebuild, Clean, Validate (load and check every project, compile nothing), or
                        Compile (compile every TU of every project, no link, no ProjectReference build; a failing
                        project does not stop the others: the stage 3c x64 port's compile status)
.PARAMETER Setup        run the setup steps even when their outputs exist: D3DX (verifies), binkw32.lib, musl and
                        libvorbis 1.3.7 / libogg 1.3.6 (rebuilt into <Out>\obj\thirdparty; without -Setup they are
                        rebuilt when the third-party manifest changed)
.PARAMETER NoSetup      never run the setup hook
.PARAMETER DxSdkExe     DXSDK_Jun10.exe for the setup hook (default: found in -Installers, else the hook's default)
.PARAMETER Installers   a folder searched for DXSDK_Jun10.exe and the third-party archives
.PARAMETER NoDownload   never download Sound.act's third-party archives (libogg, libvorbis, dr_mp3): they must be
                        below -Installers or in <ThirdParty>\_downloads (default: a missing one is downloaded from
                        re\tools\data\third_party.json's URL and checked by size and SHA-256, as build.ps1 does)
.PARAMETER ArgLog       the INSTRUMENTED build of docs/modernization/TEST_PLAN.md T2 (record and replay):
                        /p:SH3ArgLog=true, i.e. SH3_ARGLOG in every TU and Kernel's recorder ArgLog.cpp; the
                        functions of Kernel\ArgLog.h's list then write their inputs to ArgLog.bin when
                        communitypatches.ini [Debug] ArgLog=N.  Default -Out build\vs2022\ArgLog (x64:
                        build\vs2022\x64\ArgLog; never mix it with a normal build's folder).  Never shipped.
.PARAMETER Icon         sh3.ico for sh3.exe (re\tools\sh3_icon.py writes it from your sh3.exe); without it sh3.exe
                        has no icon
.PARAMETER Jobs         parallel projects (MSBuild /m; default: the number of processors)
.PARAMETER Verbosity    MSBuild console verbosity (default minimal)
.PARAMETER MSBuildArgs  further MSBuild arguments, passed as they are (e.g. '/p:Foo=Bar')
#>
[CmdletBinding(PositionalBinding = $false)]
param(
    [ValidateSet('x86', 'x64', 'both')][string]$Arch = 'x86',
    [string]$Out,
    [string]$Tools,
    [string]$ThirdParty,
    [string]$Project,
    [ValidateSet('Build', 'Rebuild', 'Clean', 'Validate', 'Compile')][string]$Target = 'Build',
    [switch]$Setup,
    [switch]$NoSetup,
    [string]$DxSdkExe,
    [string]$Installers,
    [switch]$NoDownload,
    [string]$Icon,
    [switch]$ArgLog,
    [int]$Jobs = 0,
    [string]$Verbosity = 'minimal',
    [string]$Python = 'python',
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$MSBuildArgs
)
$ErrorActionPreference = 'Stop'
$Repo = Split-Path -Parent $MyInvocation.MyCommand.Path
. (Join-Path $Repo 'vs\sh3paths.ps1')       # this machine's sh3paths.ini (Get-Sh3Setting, Test-Sh3Pinned)

function Say($m) { Write-Host "[build_vs] $m" }
function Fail($m) { Write-Host "[build_vs] ERROR: $m" -ForegroundColor Red; exit 1 }

# -Arch both: this script once per architecture, each into its default output folder
if ($Arch -eq 'both') {
    if ($Out) { Fail '-Arch both builds each architecture into its default folder; give -Out only with -Arch x86 or x64' }
    foreach ($a in 'x86', 'x64') {
        $sub = @{}
        foreach ($key in $PSBoundParameters.Keys) { $sub[$key] = $PSBoundParameters[$key] }
        $sub['Arch'] = $a
        Say "-Arch both: $a"
        & $MyInvocation.MyCommand.Path @sub
        if ($LASTEXITCODE) { Fail "-Arch $a failed (exit $LASTEXITCODE)" }
    }
    exit 0
}
$Platform = if ($Arch -eq 'x64') { 'x64' } else { 'Win32' }

# ------------------------------------------------------------------ the pin (one place: vs\Directory.Build.props)
$propsFile = Join-Path $Repo 'vs\Directory.Build.props'
if (-not (Test-Path -LiteralPath $propsFile)) { Fail "$propsFile is missing" }
$props = [xml](Get-Content -LiteralPath $propsFile -Raw)
function Get-Pin($name) {
    $n = $props.Project.PropertyGroup | ForEach-Object { $_.$name } | Where-Object { $_ } | Select-Object -First 1
    if (-not $n) { Fail "vs\Directory.Build.props has no $name" }
    return [string]$n
}
$PinTools = Get-Pin 'SH3PinVCToolsVersion'
$PinSdk = Get-Pin 'SH3PinWindowsSdk'
$PinToolsComponent = Get-Pin 'SH3PinVCToolsComponent'
$PinSdkComponent = Get-Pin 'SH3PinWindowsSdkComponent'
# sh3paths.ini [toolset] pinned = 0 (SH3_PINNED_TOOLSET=0): the newest MSVC toolset of the newest Visual Studio 2022 and
# the newest Windows SDK instead of the pin, passed to MSBuild as the SH3Pin* values (toolchain_check.h: version 0)
$Pinned = Test-Sh3Pinned $Repo

# ------------------------------------------------------------------ Visual Studio through vswhere
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    Fail "vswhere.exe not found ($vswhere): install Visual Studio 2022 (Community is enough) with the workload 'Desktop development with C++'"
}
$json = & $vswhere -all -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json -utf8
$instances = @()
if ($json) { $instances = @(($json -join "`n") | ConvertFrom-Json) }
if (-not $instances) {
    Fail "no Visual Studio with the C++ x86/x64 build tools found by vswhere: install Visual Studio 2022 with 'Desktop development with C++' and the component $PinToolsComponent"
}
if (-not $Pinned) {
    $best = $null
    foreach ($i in $instances) {
        if (-not ([string]$i.installationVersion).StartsWith('17.')) { continue }     # Visual Studio 2022 (v143)
        $msvc = Join-Path $i.installationPath 'VC\Tools\MSVC'
        if (-not (Test-Path -LiteralPath $msvc)) { continue }
        foreach ($d in Get-ChildItem -LiteralPath $msvc -Directory) {
            if (-not (Test-Path -LiteralPath (Join-Path $d.FullName "bin\Hostx64\$Arch\cl.exe"))) { continue }
            try { $v = [version]$d.Name } catch { continue }
            if (-not $best -or $v -gt $best) { $best = $v; $bestName = $d.Name }
        }
    }
    if (-not $best) { Fail 'pinned = 0: no Visual Studio 2022 with an MSVC toolset found by vswhere' }
    if ($bestName -ne $PinTools) { Say "WARNING: not pinned (sh3paths.ini pinned = 0): MSVC $bestName instead of the pinned $PinTools; results may differ from the reference builds" }
    $PinTools = $bestName
}
$vs = $null
$seen = @()
foreach ($i in $instances) {
    $msvc = Join-Path $i.installationPath 'VC\Tools\MSVC'
    $have = @()
    if (Test-Path -LiteralPath $msvc) { $have = @(Get-ChildItem -LiteralPath $msvc -Directory | ForEach-Object { $_.Name }) }
    $seen += "  $($i.displayName) $($i.installationVersion) at $($i.installationPath): MSVC $($have -join ', ')"
    if (-not $vs -and (Test-Path -LiteralPath (Join-Path $msvc "$PinTools\bin\Hostx64\$Arch\cl.exe"))) { $vs = $i }
}
if (-not $vs) {
    Write-Host ($seen -join "`n")
    Fail "none of these Visual Studio installations has the pinned MSVC toolset $PinTools. Add it in the Visual Studio Installer (Modify, Individual components): $PinToolsComponent"
}
$msbuild = & $vswhere -path $vs.installationPath -find 'MSBuild\**\Bin\MSBuild.exe' | Where-Object { $_ -notmatch '\\(amd64|arm64)\\' } | Select-Object -First 1
if (-not $msbuild) { Fail "vswhere found no MSBuild.exe in $($vs.installationPath)" }

# the Windows SDK (its installation folder from the registry, as MSBuild finds it)
$sdkRoot = $null
foreach ($k in 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Microsoft SDKs\Windows\v10.0', 'HKLM:\SOFTWARE\Microsoft\Microsoft SDKs\Windows\v10.0') {
    try { $sdkRoot = (Get-ItemProperty -LiteralPath $k -Name InstallationFolder -ErrorAction Stop).InstallationFolder; break } catch {}
}
if (-not $Pinned -and $sdkRoot -and (Test-Path -LiteralPath (Join-Path $sdkRoot 'Include'))) {
    $sdks = @(Get-ChildItem -LiteralPath (Join-Path $sdkRoot 'Include') -Directory | Where-Object {
            $_.Name -like '10.*' -and (Test-Path -LiteralPath (Join-Path $_.FullName 'um\windows.h')) -and
            (Test-Path -LiteralPath (Join-Path $sdkRoot "Lib\$($_.Name)\um\$Arch\kernel32.lib")) } |
        Sort-Object { [version]$_.Name } | ForEach-Object { $_.Name })
    if (-not $sdks) { Fail "pinned = 0: no Windows 10/11 SDK in $sdkRoot" }
    $newest = $sdks[-1]
    if ($newest -ne $PinSdk) { Say "WARNING: not pinned: Windows SDK $newest instead of the pinned $PinSdk" }
    $PinSdk = $newest
}
if (-not $sdkRoot -or -not (Test-Path -LiteralPath (Join-Path $sdkRoot "Include\$PinSdk\um\windows.h"))) {
    Fail "the pinned Windows SDK $PinSdk is not installed$(if ($sdkRoot) { " (in $sdkRoot)" }). Add it in the Visual Studio Installer: $PinSdkComponent"
}
Say "Visual Studio: $($vs.displayName) $($vs.installationVersion) ($($vs.installationPath))"
Say "MSBuild: $msbuild"
if ($Pinned) { Say "pin: MSVC $PinTools, Windows SDK $PinSdk (present)" }
else { Say "not pinned (sh3paths.ini pinned = 0): MSVC $PinTools, Windows SDK $PinSdk" }

# ------------------------------------------------------------------ folders
if (-not $Tools) { $Tools = Get-Sh3Setting 'tools' $Repo }          # SH3_TOOLS, else sh3paths.ini
if (-not $Tools) { $Tools = Join-Path $Repo 'tools' }
if (-not $ThirdParty) { $ThirdParty = Get-Sh3Setting 'third_party' $Repo }
# default: build\vs2022\Release (x86), build\vs2022\x64\Release (x64); vs\Directory.Build.props has the same defaults
$archDir = if ($Arch -eq 'x64') { 'build\vs2022\x64' } else { 'build\vs2022' }
if (-not $Out) { $Out = if ($ArgLog) { Join-Path $Repo "$archDir\ArgLog" } else { Join-Path $Repo "$archDir\Release" } }
$Tools = [System.IO.Path]::GetFullPath($Tools).TrimEnd('\')
$Out = [System.IO.Path]::GetFullPath($Out).TrimEnd('\')
if ($ThirdParty) { $ThirdParty = [System.IO.Path]::GetFullPath($ThirdParty).TrimEnd('\') }
if ($Icon) {
    $Icon = [System.IO.Path]::GetFullPath($Icon)
    if (-not (Test-Path -LiteralPath $Icon)) { Fail "-Icon $Icon does not exist" }
}

# ------------------------------------------------------------------ the setup hook (WP1: vs\setup\)
$dxHeader = Join-Path $Tools 'dxsdk_jun10\Include\d3dx9.h'
$dxLib = Join-Path $Tools "dxsdk_jun10\Lib\$Arch\d3dx9.lib"
$hook = Join-Path $Repo 'vs\setup\dxsdk_jun10.py'
$needDx = -not ((Test-Path -LiteralPath $dxHeader) -and (Test-Path -LiteralPath $dxLib))
if (-not $NoSetup -and $Target -ne 'Clean' -and ($Setup -or $needDx)) {
    if (-not (Test-Path -LiteralPath $hook)) {
        Say "WARNING: the D3DX setup step ($hook) does not exist yet; Kernel.dll will report the missing files"
    } else {
        if (-not $DxSdkExe -and $Installers) {
            $DxSdkExe = Get-ChildItem -LiteralPath $Installers -Recurse -File -Filter 'DXSDK_Jun10.exe' -ErrorAction SilentlyContinue |
                Select-Object -First 1 -ExpandProperty FullName
        }
        $hargs = @($hook, '--tools', $Tools)
        if ($DxSdkExe) { $hargs += @('--exe', $DxSdkExe) }
        Say "setup: $Python $($hargs -join ' ')"
        & $Python @hargs
        if ($LASTEXITCODE) {
            if ($needDx) { Say "WARNING: the D3DX setup step failed (exit $LASTEXITCODE); Kernel.dll will report the missing files" }
            else { Fail "the D3DX setup step failed (exit $LASTEXITCODE)" }
        }
    }
}

# the third-party libraries (WP1: vs\thirdparty\), into <Out>\obj\thirdparty (vs\Directory.Build.props
# SH3ThirdPartyLibDir): only when the build includes an image that links them (movietex.act: sh3.exe references it)
$tpLibDir = Join-Path $Out 'obj\thirdparty'
$wanted = if ($Project) { @($Project -split ',' | ForEach-Object { $_.Trim().ToLower() }) } else { @('movietex', 'sound') }
# binkw32.dll is 32-bit: its import library is x86's only (x64's movietex links once X3's FFmpeg loader replaces it)
$wantBink = (($wanted -contains 'movietex') -or ($wanted -contains 'sh3')) -and $Arch -eq 'x86'
$wantTp = $wanted -contains 'sound'
if (-not $NoSetup -and $Target -ne 'Clean') {
    $bink = Join-Path $tpLibDir 'binkw32.lib'
    if ($wantBink -and ($Setup -or -not (Test-Path -LiteralPath $bink))) {
        $hargs = @((Join-Path $Repo 'vs\thirdparty\binkw32\make_binkw32_lib.py'), '--out', $bink)
        Say "setup: $Python $($hargs -join ' ')"
        & $Python @hargs
        if ($LASTEXITCODE) { Say "WARNING: binkw32.lib failed (exit $LASTEXITCODE); movietex.act will report it missing" }
    }
    # libvorbis 1.3.7 / libogg 1.3.6 (and dr_mp3's header): built when missing or made from another manifest entry
    # (--if-stale: the script's stamp; -Setup rebuilds them)
    if ($wantTp) {
        $tpRoot = if ($ThirdParty) { $ThirdParty } elseif ($env:SH3_THIRD_PARTY) { $env:SH3_THIRD_PARTY } else { Join-Path $Tools 'third_party' }
        $hargs = @((Join-Path $Repo 'vs\thirdparty\build_third_party.py'), '--out', $tpLibDir, '--root', $tpRoot, '--arch', $Arch)
        if (-not $Setup) { $hargs += '--if-stale' }
        if ($Installers) { $hargs += @('--search', $Installers) }
        if (-not $NoDownload) { $hargs += '--download' }
        Say "setup: $Python $($hargs -join ' ')"
        & $Python @hargs
        if ($LASTEXITCODE) { Say "WARNING: the third-party libraries failed (exit $LASTEXITCODE); Sound.act will report them missing" }
    }
    # our math library's sources (vs\thirdparty\musl\sh3libm.vcxproj, linked into every image): musl 1.2.6 from its
    # verified archive (in <ThirdParty>\_downloads or below -Installers; never downloaded), when not extracted yet
    $tpRoot = if ($ThirdParty) { $ThirdParty } elseif ($env:SH3_THIRD_PARTY) { $env:SH3_THIRD_PARTY } else { Join-Path $Tools 'third_party' }
    if ($Setup -or -not (Test-Path -LiteralPath (Join-Path $tpRoot 'musl-1.2.6\musl-1.2.6\COPYRIGHT'))) {
        $hargs = @((Join-Path $Repo 're\tools\third_party.py'), 'extract', '--root', $tpRoot, '--package', 'musl-1.2.6')
        if ($Installers) { $hargs += @('--search', $Installers) }
        Say "setup: $Python $($hargs -join ' ')"
        & $Python @hargs
        if ($LASTEXITCODE) { Say "WARNING: the musl sources could not be extracted (exit $LASTEXITCODE); sh3libm will report them missing" }
    }
}

# ------------------------------------------------------------------ MSBuild
$t = if ($Target -eq 'Validate') { 'SH3Validate' } elseif ($Target -eq 'Compile') { 'ClCompile' } else { $Target }
# the whole solution, or (-Project) each named project file: its ProjectReferences are built first, as in the
# solution (sh3.sln's own per-project targets carry the solution-folder prefix, so the project files are used)
$inputs = @(Join-Path $Repo 'sh3.sln')
if ($Project) {
    $inputs = @()
    foreach ($n in ($Project -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })) {
        $p = Get-ChildItem -LiteralPath (Join-Path $Repo 'vs') -Recurse -File -Filter "$n.vcxproj" | Select-Object -First 1
        if (-not $p) { Fail "-Project ${n}: no vs\**\$n.vcxproj (the names are sh3.sln's projects)" }
        $inputs += $p.FullName
    }
}
if (-not $Jobs) { $Jobs = [Environment]::ProcessorCount }
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$log = Join-Path $Out 'msbuild.log'
$k = 0
$failed = @()
foreach ($in in $inputs) {
    $flog = if ($k) { Join-Path $Out "msbuild.$k.log" } else { $log }
    $margs = @($in, "/t:$t", '/p:Configuration=Release', "/p:Platform=$Platform", "/m:$Jobs", '/nr:false', '/nologo',
               "/v:$Verbosity", "/flp:LogFile=$flog;Verbosity=normal;Encoding=UTF-8",
               "/p:SH3OutDir=$Out", "/p:SH3ToolsDir=$Tools")
    if ($ThirdParty) { $margs += "/p:SH3ThirdPartyDir=$ThirdParty" }
    if (-not $Pinned) { $margs += @("/p:SH3PinVCToolsVersion=$PinTools", "/p:SH3PinWindowsSdk=$PinSdk", '/p:SH3PinMscFullVer=0') }
    if ($Icon) { $margs += "/p:SH3IconFile=$Icon" }
    if ($ArgLog) { $margs += '/p:SH3ArgLog=true' }
    # -Target Compile: each project's own TUs only; a referenced project is not built and a failure does not stop the
    # other projects (MSBuild still exits non-zero).  Within a project MSBuild stops at the first batch of TUs (TUs with
    # the same options) that fails, so later TUs of that project may not be compiled.
    if ($Target -eq 'Compile') { $margs += '/p:BuildProjectReferences=false' }
    if ($MSBuildArgs) { $margs += $MSBuildArgs }
    Say "MSBuild $(Split-Path -Leaf $in) /t:$t /p:Platform=$Platform -> $Out (log $flog)"
    & $msbuild @margs
    $rc = $LASTEXITCODE
    if ($rc -and $Target -eq 'Compile') { $failed += "$(Split-Path -Leaf $in) ($flog)" }
    elseif ($rc) { Fail "MSBuild failed (exit $rc); see the errors above and $flog" }
    $k++
}
if ($failed) { Fail "compile errors in: $($failed -join ', ')" }
if ($Target -eq 'Build' -or $Target -eq 'Rebuild') {
    $cargs = @('-I', (Join-Path $Repo 're\tools\check_crt_init.py'), $Out)
    Say "check: $Python $($cargs -join ' ')"
    & $Python @cargs
    if ($LASTEXITCODE) { Fail "a [Stability] switch initializer is outside the CRT table (see above): the switch would be ignored" }
}
Say "done: $Target ($Arch)$(if ($Project) { " ($Project)" })$(if ($ArgLog) { ' (instrumented: ArgLog)' }) -> $Out"
exit 0
