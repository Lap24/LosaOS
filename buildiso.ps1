<#
.SYNOPSIS
  Builds Losa OS into a bootable ISO on Windows - no WSL, no MSYS, no GCC cross-compiler needed.

.DESCRIPTION
  Needs only: Windows 10/11 + PowerShell 5.1+ + LLVM (clang + ld.lld). If LLVM is missing the script
  installs it with winget. The Limine bootloader files are downloaded once into tools\limine.

  .\buildiso.ps1                       build dist\LosaOS-dev.iso
  .\buildiso.ps1 -Run                  build, then start it in QEMU (if installed)
  .\buildiso.ps1 -NoSync               build without contacting GitHub (uses the bundled starter apps only)
  .\buildiso.ps1 -Clean                delete build\ and dist\
  .\buildiso.ps1 -OwnerInit            (online/ owner, once) create signing key + seal online/
  .\buildiso.ps1 -SealOnline           (online/ owner) re-seal after editing files in online\
  .\buildiso.ps1 -Final -OwnerFingerprint <sha256>   release build; refuses unsealed/tampered online\
#>
[CmdletBinding()]
param(
    [switch]$Run, [switch]$Clean, [switch]$Final,
    [switch]$OwnerInit, [switch]$SealOnline,
    [string]$OwnerFingerprint = "",
    [switch]$NoSync,                                   # skip downloading the GitHub app repo / OS releases
    [string]$AppsRepo = 'Lap24/losa-os-apps',          # App Store source  (every *.las file in it becomes an app)
    [string]$OsRepo   = 'Lap24/LosaOS'                 # OS updates source (release assets named losa-update-<version>.tar)
)
$ErrorActionPreference = 'Stop'
try { [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12 } catch {}

$Root      = $PSScriptRoot
$BuildDir  = Join-Path $Root 'build'
$DistDir   = Join-Path $Root 'dist'
$LimineDir = Join-Path $Root 'tools\limine'
$OnlineDir = Join-Path $Root 'online'
$PubKey    = Join-Path $OnlineDir 'owner.pub.xml'
$LockFile  = Join-Path $OnlineDir 'online.lock'
$SigFile   = Join-Path $OnlineDir 'online.sig'
$PrivKey   = Join-Path $Root 'online.owner.key.xml'
$LimineBase = 'https://raw.githubusercontent.com/limine-bootloader/limine/v8.x-binary'

function Step($m)  { Write-Host "==> $m" -ForegroundColor Cyan }
function Warn($m)  { Write-Host "!!  $m" -ForegroundColor Yellow }
function Fail($m)  { Write-Host "ERROR: $m" -ForegroundColor Red; exit 1 }
function RelPath($base, $full) { return $full.Substring($base.Length).TrimStart('\','/').Replace('\','/') }

if ($Clean) {
    foreach ($d in @($BuildDir, $DistDir)) { if (Test-Path $d) { Remove-Item $d -Recurse -Force } }
    Write-Host "Cleaned build\ and dist\"; exit 0
}

# ------------------------------------------------------------------ online/ seal (owner-only changes)
function Get-OnlineManifest {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $skip = @('online.lock','online.sig','owner.pub.xml')
    $lines = New-Object System.Collections.Generic.List[string]
    Get-ChildItem $OnlineDir -Recurse -File | Where-Object { $skip -notcontains $_.Name } | ForEach-Object {
        $bytes = [IO.File]::ReadAllBytes($_.FullName)
        $norm  = New-Object System.Collections.Generic.List[byte]      # ignore CR so git autocrlf cannot break the seal
        foreach ($b in $bytes) { if ($b -ne 13) { $norm.Add($b) } }
        $hex = ([BitConverter]::ToString($sha.ComputeHash($norm.ToArray()))).Replace('-','').ToLower()
        $lines.Add("$hex  $(RelPath $OnlineDir $_.FullName)")
    }
    $arr = $lines.ToArray(); [Array]::Sort($arr, [StringComparer]::Ordinal)
    return (($arr -join "`n") + "`n")
}
function Get-KeyFingerprint {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    return ([BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($PubKey)))).Replace('-','').ToLower()
}
function Save-Seal {
    if (-not (Test-Path $PrivKey)) { Fail "Owner private key not found ($PrivKey). Only the owner has it. Run -OwnerInit first if you are the owner." }
    $rsa = [System.Security.Cryptography.RSA]::Create(); $rsa.FromXmlString((Get-Content $PrivKey -Raw))
    $manifest = Get-OnlineManifest
    $data = [Text.Encoding]::UTF8.GetBytes($manifest)
    $sig = $rsa.SignData($data, [System.Security.Cryptography.HashAlgorithmName]::SHA256, [System.Security.Cryptography.RSASignaturePadding]::Pkcs1)
    [IO.File]::WriteAllText($LockFile, $manifest, (New-Object Text.UTF8Encoding($false)))
    [IO.File]::WriteAllText($SigFile, [Convert]::ToBase64String($sig))
    Write-Host "online/ sealed. Key fingerprint: $(Get-KeyFingerprint)" -ForegroundColor Green
}
function Test-OnlineSeal {   # returns 'ok', 'unsealed' or 'tampered'
    if (-not (Test-Path $PubKey) -or -not (Test-Path $SigFile) -or -not (Test-Path $LockFile)) { return 'unsealed' }
    $rsa = [System.Security.Cryptography.RSA]::Create(); $rsa.FromXmlString((Get-Content $PubKey -Raw))
    $manifest = Get-OnlineManifest
    $locked = (Get-Content $LockFile -Raw) -replace "`r",""
    if ($locked -ne $manifest) { return 'tampered' }
    $sig = [Convert]::FromBase64String(((Get-Content $SigFile -Raw).Trim()))
    $ok = $rsa.VerifyData([Text.Encoding]::UTF8.GetBytes($manifest), $sig, [System.Security.Cryptography.HashAlgorithmName]::SHA256, [System.Security.Cryptography.RSASignaturePadding]::Pkcs1)
    if ($ok) { return 'ok' } else { return 'tampered' }
}

if ($OwnerInit) {
    if ((Test-Path $PrivKey) -or (Test-Path $PubKey)) { Fail "A key already exists. Delete online\owner.pub.xml and online.owner.key.xml first if you really want a new one." }
    Step "Creating owner key pair (3072-bit RSA)"
    $rsa = [System.Security.Cryptography.RSA]::Create(); $rsa.KeySize = 3072
    [IO.File]::WriteAllText($PrivKey, $rsa.ToXmlString($true))
    [IO.File]::WriteAllText($PubKey,  $rsa.ToXmlString($false))
    Save-Seal
    Warn "Keep $PrivKey SECRET and backed up. It is git-ignored. Never share it."
    Write-Host "Give release builders this fingerprint for -Final builds:  $(Get-KeyFingerprint)"
    exit 0
}
if ($SealOnline) { Save-Seal; exit 0 }

# ------------------------------------------------------------------ toolchain
function Find-Tool([string[]]$names) {
    foreach ($n in $names) { $c = Get-Command $n -ErrorAction SilentlyContinue | Select-Object -First 1; if ($c) { return $c.Source } }
    $dirs = @()
    foreach ($b in @($env:ProgramFiles, ${env:ProgramFiles(x86)}, $env:LOCALAPPDATA)) { if ($b) { $dirs += (Join-Path $b 'LLVM\bin'); $dirs += (Join-Path $b 'Programs\LLVM\bin') } }
    $dirs += 'C:\LLVM\bin'
    foreach ($d in $dirs) { foreach ($n in $names) { foreach ($e in @('', '.exe')) { $p = Join-Path $d ($n + $e); if (Test-Path $p) { return $p } } } }
    return $null
}
Step "Looking for LLVM (clang + ld.lld)"
$clang = Find-Tool @('clang'); $lld = Find-Tool @('ld.lld')
if (-not $clang -or -not $lld) {
    if (Get-Command winget -ErrorAction SilentlyContinue) {
        Warn "LLVM not found - installing it with winget (one time, ~400 MB)..."
        winget install -e --id LLVM.LLVM --accept-package-agreements --accept-source-agreements
        $clang = Find-Tool @('clang'); $lld = Find-Tool @('ld.lld')
    }
}
if (-not $clang -or -not $lld) { Fail "clang / ld.lld not found. Install LLVM from https://releases.llvm.org (tick 'Add to PATH'), then run this script again." }
Write-Host "    clang : $clang`n    ld.lld: $lld"

Step "Checking Limine bootloader files"
New-Item -ItemType Directory -Force $LimineDir | Out-Null
foreach ($f in @('limine-bios-cd.bin','limine-bios.sys')) {
    $dest = Join-Path $LimineDir $f
    if (-not (Test-Path $dest) -or (Get-Item $dest).Length -lt 1000) {
        Write-Host "    downloading $f"
        Invoke-WebRequest -UseBasicParsing -Uri "$LimineBase/$f" -OutFile $dest
    }
}

# ------------------------------------------------------------------ online/ check
Step "Verifying online/ seal"
$seal = Test-OnlineSeal
switch ($seal) {
    'ok'       { Write-Host "    online/ is sealed and untouched (key $(Get-KeyFingerprint))" -ForegroundColor Green }
    'unsealed' { if ($Final) { Fail "online/ is not sealed. The owner must run:  .\buildiso.ps1 -OwnerInit" } else { Warn "online/ is UNSEALED (development build). The owner should run -OwnerInit before the final ISO." } }
    'tampered' { Fail "online/ was modified after it was sealed. Only the owner may change it (then run -SealOnline). Restore the files with git or ask the owner." }
}
if ($Final) {
    if ($OwnerFingerprint -eq "") { Fail "-Final needs -OwnerFingerprint <sha256> (ask the online/ owner)." }
    if ((Get-KeyFingerprint) -ne $OwnerFingerprint.ToLower().Replace(' ','')) { Fail "online/owner.pub.xml does not match the owner's fingerprint - someone swapped the key." }
}

# ------------------------------------------------------------------ compile + link
$version = '0.0.0'
$m = [regex]::Match((Get-Content (Join-Path $Root 'os\include\losa.h') -Raw), '#define\s+LOSA_VERSION\s+"([^"]+)"'); if ($m.Success) { $version = $m.Groups[1].Value }
$objDir = Join-Path $BuildDir 'obj'
if (Test-Path $BuildDir) { Remove-Item $BuildDir -Recurse -Force }
New-Item -ItemType Directory -Force $objDir, $DistDir | Out-Null

$cflags = @('-target','x86_64-unknown-none-elf','-std=gnu11','-ffreestanding','-fno-stack-protector','-fno-pic','-fno-pie',
            '-mno-red-zone','-mcmodel=kernel','-mgeneral-regs-only','-O2','-Wall','-Wno-unused-parameter',
            '-I',(Join-Path $Root 'os\include'),'-I',(Join-Path $Root 'desktop'),'-I',(Join-Path $Root 'drivers'),'-I',(Join-Path $Root 'online'))
$sources = @()
foreach ($d in @('os','drivers','desktop','apps','online','installer')) {
    $p = Join-Path $Root $d; if (Test-Path $p) { $sources += Get-ChildItem $p -Recurse -Filter *.c | Sort-Object FullName }
}
Step "Compiling $($sources.Count) source files"
$objs = @()
foreach ($s in $sources) {
    $o = Join-Path $objDir ((RelPath $Root $s.FullName).Replace('/','_') + '.o')
    $fl = $cflags
    if ($s.Name -eq 'ttf.c') { $fl = @($cflags | Where-Object { $_ -ne '-mgeneral-regs-only' }) + @('-msse2','-fno-math-errno') }   # the font renderer needs SSE
    & $clang @fl -c $s.FullName -o $o
    if ($LASTEXITCODE -ne 0) { Fail "compile failed: $($s.Name)" }
    $objs += $o
}
Step "Linking kernel"
$elf = Join-Path $BuildDir 'losa-kernel.elf'
& $lld -nostdlib -static -z max-page-size=0x1000 -T (Join-Path $Root 'os\kernel\linker.ld') -o $elf @objs
if ($LASTEXITCODE -ne 0) { Fail "link failed" }

# ------------------------------------------------------------------ initrd + ISO
Add-Type -Path (Join-Path $Root 'tools\LosaIso.cs') -ErrorAction Stop

function Read-Packed([string]$path) {            # text files: normalise CRLF -> LF so Limine / parsers never see \r
    $b = [IO.File]::ReadAllBytes($path)
    $ext = [IO.Path]::GetExtension($path).ToLower()
    if (@('.conf','.idk','.txt','.md','.xml','.las','').Contains($ext) -or [IO.Path]::GetFileName($path) -eq 'os-release') {
        $l = New-Object System.Collections.Generic.List[byte]; foreach ($x in $b) { if ($x -ne 13) { $l.Add($x) } }; return ,$l.ToArray()
    }
    return ,$b
}

# ------------------------------------------------------------------ app repo + OS updates bundled into the ISO
function Get-LasMeta([string]$text, [string]$file) {
    $m = @{}
    foreach ($line in (($text -replace "`r","") -split "`n" | Select-Object -First 30)) {
        if ($line -match '^\s*#\s*([A-Za-z_]+)\s*:\s*(.*?)\s*$') { $m[$matches[1].ToLower()] = $matches[2] }
        elseif ($line.Trim() -ne '' -and -not $line.TrimStart().StartsWith('#')) { break }
    }
    $base = [IO.Path]::GetFileNameWithoutExtension($file)
    if (-not $m['id'])       { $m['id'] = ($base.ToLower() -replace '[^a-z0-9_-]','') }
    if (-not $m['name'])     { $m['name'] = $base }
    if (-not $m['version'])  { $m['version'] = '1.0' }
    if (-not $m['category']) { $m['category'] = 'apps' }
    if (-not $m['description']) { $m['description'] = '' }
    foreach ($k in @('id','name','version','category','description')) { $m[$k] = ($m[$k] -replace '\|','/') }
    return $m
}
function Invoke-GitHub([string]$url, [string]$outFile) {
    $h = @{ 'User-Agent' = 'LosaOS-buildiso' }
    if ($env:GITHUB_TOKEN) { $h['Authorization'] = "Bearer $($env:GITHUB_TOKEN)" }
    if ($outFile) { Invoke-WebRequest -UseBasicParsing -Headers $h -Uri $url -OutFile $outFile } else { Invoke-RestMethod -Headers $h -Uri $url }
}
function Add-RepoBundle($tarFiles) {
    $apps = @{}
    $note = 'Repository: built-in starter apps (offline build)'
    $samples = Join-Path $Root 'apps\repo-samples'
    if (Test-Path $samples) { Get-ChildItem $samples -Filter *.las | ForEach-Object {
        $t = [Text.Encoding]::UTF8.GetString([IO.File]::ReadAllBytes($_.FullName)); $mt = Get-LasMeta $t $_.Name
        $apps[$mt['id']] = @{ meta = $mt; bytes = (Read-Packed $_.FullName) } } }
    $updates = @()
    if (-not $NoSync) {
        $tmp = Join-Path $BuildDir 'repo-sync'; New-Item -ItemType Directory -Force $tmp | Out-Null
        try {
            $got = $false
            foreach ($br in @('main','master')) {
                try { Invoke-GitHub "https://codeload.github.com/$AppsRepo/zip/refs/heads/$br" (Join-Path $tmp 'apps.zip'); $got = $true; break } catch {}
            }
            if (-not $got) { throw "cannot download $AppsRepo" }
            Expand-Archive -Path (Join-Path $tmp 'apps.zip') -DestinationPath (Join-Path $tmp 'apps') -Force
            $n = 0
            Get-ChildItem (Join-Path $tmp 'apps') -Recurse -Filter *.las | ForEach-Object {
                $t = [Text.Encoding]::UTF8.GetString([IO.File]::ReadAllBytes($_.FullName)); $mt = Get-LasMeta $t $_.Name
                $apps[$mt['id']] = @{ meta = $mt; bytes = (Read-Packed $_.FullName) }; $n++ }
            $stamp2 = (Get-Date).ToUniversalTime().ToString('yyyy-MM-dd HH:mm')
            if ($n -eq 0) { $note = "github.com/$AppsRepo has no .las apps yet - showing starter apps (synced $stamp2 UTC)" }
            else { $note = "Repository: github.com/$AppsRepo (synced $stamp2 UTC)" }
            Write-Host "    app repo   : $AppsRepo -> $n .las file(s)"
        } catch { Warn "Could not sync $AppsRepo ($($_.Exception.Message)) - using bundled starter apps." }
        try {
            $rel = Invoke-GitHub "https://api.github.com/repos/$OsRepo/releases/latest" $null
            foreach ($a in $rel.assets) { if ($a.name -match '^losa-update-[0-9A-Za-z._-]+\.tar$') {
                $f = Join-Path $tmp $a.name; Invoke-GitHub $a.browser_download_url $f
                $updates += @{ name = $a.name; bytes = [IO.File]::ReadAllBytes($f) }; Write-Host "    os update  : $($a.name) ($($rel.tag_name))" } }
            if (-not $updates.Count) { Write-Host "    os update  : latest release of $OsRepo has no losa-update-*.tar asset" }
        } catch { Write-Host "    os update  : none ($OsRepo has no published release yet)" }
    }
    $idx = New-Object System.Text.StringBuilder
    [void]$idx.AppendLine('# id | name | version | category | file | description  (generated by buildiso.ps1)')
    foreach ($id in ($apps.Keys | Sort-Object)) {
        $mt = $apps[$id].meta
        [void]$idx.AppendLine("$id | $($mt['name']) | $($mt['version']) | $($mt['category']) | apps/$id.las | $($mt['description'])")
        $tarFiles.Add([Losa.BuildFile]::new("var/lib/losa/repo/apps/$id.las", $apps[$id].bytes))
    }
    $tarFiles.Add([Losa.BuildFile]::new('var/lib/losa/repo/index.idk', [Text.Encoding]::UTF8.GetBytes($idx.ToString())))
    $tarFiles.Add([Losa.BuildFile]::new('var/lib/losa/repo/SOURCE', [Text.Encoding]::UTF8.GetBytes($note + "`n")))
    foreach ($u in $updates) { $tarFiles.Add([Losa.BuildFile]::new("var/lib/losa/updates/$($u.name)", $u.bytes)) }
    Write-Host "    bundled    : $($apps.Count) app(s), $($updates.Count) update file(s)"
}

Step "Building initrd (live root file system)"
$rootfs = Join-Path $Root 'os\rootfs'
$tarFiles = New-Object 'System.Collections.Generic.List[Losa.BuildFile]'
Get-ChildItem $rootfs -Recurse -File | ForEach-Object { $tarFiles.Add([Losa.BuildFile]::new((RelPath $rootfs $_.FullName), (Read-Packed $_.FullName))) }
$tarFiles.Add([Losa.BuildFile]::new('etc/packages.idk', (Read-Packed (Join-Path $Root 'installer\packages.idk'))))
$tarFiles.Add([Losa.BuildFile]::new('etc/online/servers.conf', (Read-Packed (Join-Path $OnlineDir 'servers.conf'))))
$stamp = "Losa OS $version built $((Get-Date).ToUniversalTime().ToString('yyyy-MM-dd HH:mm')) UTC`n"
$tarFiles.Add([Losa.BuildFile]::new('etc/losa-build', [Text.Encoding]::ASCII.GetBytes($stamp)))
Step "Bundling app repository + OS updates"
Add-RepoBundle $tarFiles
$initrd = [Losa.TarWriter]::Build($tarFiles)

Step "Writing ISO"
$iso = New-Object 'System.Collections.Generic.List[Losa.BuildFile]'
$iso.Add([Losa.BuildFile]::new('boot/limine/limine-bios-cd.bin', [IO.File]::ReadAllBytes((Join-Path $LimineDir 'limine-bios-cd.bin'))))
$iso.Add([Losa.BuildFile]::new('boot/limine/limine-bios.sys',    [IO.File]::ReadAllBytes((Join-Path $LimineDir 'limine-bios.sys'))))
$iso.Add([Losa.BuildFile]::new('boot/limine/limine.conf',        (Read-Packed (Join-Path $Root 'os\boot\limine.conf'))))
$iso.Add([Losa.BuildFile]::new('boot/losa-kernel.elf',           [IO.File]::ReadAllBytes($elf)))
$iso.Add([Losa.BuildFile]::new('boot/initrd.tar',                $initrd))
$name = if ($Final) { "LosaOS-$version.iso" } else { 'LosaOS-dev.iso' }
$isoPath = Join-Path $DistDir $name
[Losa.IsoWriter]::Build($isoPath, 'LOSA_OS', $iso, 'boot/limine/limine-bios-cd.bin')
Write-Host ("`nDone: {0}  ({1:N1} MB)" -f $isoPath, ((Get-Item $isoPath).Length / 1MB)) -ForegroundColor Green
Write-Host "Boot it in VMware / VirtualBox / QEMU (BIOS mode, not UEFI). For the installer, attach a blank IDE virtual disk."

if ($Run) {
    $qemu = Get-Command qemu-system-x86_64 -ErrorAction SilentlyContinue | Select-Object -First 1
    $q = if ($qemu) { $qemu.Source } elseif ($env:ProgramFiles -and (Test-Path (Join-Path $env:ProgramFiles 'qemu\qemu-system-x86_64.exe'))) { Join-Path $env:ProgramFiles 'qemu\qemu-system-x86_64.exe' } else { $null }
    if (-not $q) { Warn "QEMU not found (winget install SoftwareFreedomConservancy.QEMU). Boot the ISO in VMware/VirtualBox instead." }
    else {
        $disk = Join-Path $DistDir 'test-disk.img'
        if (-not (Test-Path $disk)) { $fs = [IO.File]::Create($disk); $fs.SetLength(256MB); $fs.Close() }
        Step "Starting QEMU"
        & $q -cdrom $isoPath -hda $disk -m 512 -vga std
    }
}
