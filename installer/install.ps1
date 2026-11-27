# NFS classics: true 16:9 + gamepad - installer.
# Double-click install.bat. For every chosen part it
#   1. finds the original disc (mounted drive, or an .iso / .bin+.cue / .mdf image next to this folder),
#   2. copies the game data from it,
#   3. downloads the third-party patches from their official pages (two of them have to be downloaded by
#      hand in the browser; the installer opens the page and picks the file up from the Downloads folder),
#   4. puts in the exact files they need (every file is checked against its MD5) and my own files,
#   5. makes a desktop shortcut.
param([string]$Part = '', [string]$Source = '', [string]$Image = '', [string]$Target = '', [string]$Cache = '',
      [switch]$NoPause, [switch]$NoShortcut)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path      # ...\installer
$Root = Split-Path -Parent $Here                              # the unpacked release
$M = Get-Content -LiteralPath (Join-Path $Here 'manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if (-not $Cache) { $Cache = Join-Path $Root 'downloads' }
New-Item -ItemType Directory -Force -Path $Cache | Out-Null
$Downloads = Join-Path $env:USERPROFILE 'Downloads'
$script:mounted = $null; $script:tempIso = $null; $script:sevenZip = $null

function Pause-End($code) {
    if (-not $NoPause) { Write-Host ''; Write-Host 'Press Enter to close.'; [void](Read-Host) }
    exit $code
}

Add-Type -Language CSharp @"
using System; using System.IO; using System.IO.Compression; using System.Text;
public static class NfsInst {
    // raw 2352-byte CD sectors -> 2048-byte ISO sectors (mode 1: data at 16, mode 2 form 1: data at 24)
    public static bool RawToIso(string src, string dst) {
        using (var i = new FileStream(src, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20))
        using (var o = new FileStream(dst, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 20)) {
            var sec = new byte[2352]; byte[] sync = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
            if (i.Read(sec, 0, 2352) < 2352) return false;
            for (int k = 0; k < 12; k++) if (sec[k] != sync[k]) return false;
            int data = sec[15] == 2 ? 24 : 16;
            do { o.Write(sec, data, 2048); } while (i.Read(sec, 0, 2352) == 2352);
        }
        return true;
    }
    // zip reader with classic ZipCrypto passwords (System.IO.Compression cannot open encrypted entries)
    static uint[] crc = MakeCrc();
    static uint[] MakeCrc() { var t = new uint[256]; for (uint n = 0; n < 256; n++) { uint c = n; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320 ^ (c >> 1) : c >> 1; t[n] = c; } return t; }
    static void Upd(uint[] k, byte b) {
        k[0] = crc[(k[0] ^ b) & 0xff] ^ (k[0] >> 8);
        k[1] = (k[1] + (k[0] & 0xff)) * 134775813 + 1;
        k[2] = crc[(k[2] ^ (k[1] >> 24)) & 0xff] ^ (k[2] >> 8);
    }
    public static int Unzip(string zip, string dst, string password) {
        byte[] z = File.ReadAllBytes(zip); int e = -1;
        for (int p = z.Length - 22; p >= 0 && p >= z.Length - 65557; p--) if (BitConverter.ToUInt32(z, p) == 0x06054b50) { e = p; break; }
        if (e < 0) throw new Exception("not a zip file");
        int n = BitConverter.ToUInt16(z, e + 10), c = (int)BitConverter.ToUInt32(z, e + 16), count = 0;
        for (int i = 0; i < n; i++) {
            if (BitConverter.ToUInt32(z, c) != 0x02014b50) throw new Exception("bad zip directory");
            int flags = BitConverter.ToUInt16(z, c + 8), method = BitConverter.ToUInt16(z, c + 10);
            int csize = (int)BitConverter.ToUInt32(z, c + 20), nl = BitConverter.ToUInt16(z, c + 28);
            int el = BitConverter.ToUInt16(z, c + 30), cl = BitConverter.ToUInt16(z, c + 32);
            int lo = (int)BitConverter.ToUInt32(z, c + 42);
            string name = Encoding.GetEncoding(437).GetString(z, c + 46, nl).Replace('/', '\\');
            c += 46 + nl + el + cl;
            if (name.EndsWith("\\")) continue;
            int d = lo + 30 + BitConverter.ToUInt16(z, lo + 26) + BitConverter.ToUInt16(z, lo + 28);
            byte[] data = new byte[csize]; Array.Copy(z, d, data, 0, csize);
            if ((flags & 1) != 0) {
                uint[] k = { 0x12345678, 0x23456789, 0x34567890 };
                foreach (byte b in Encoding.ASCII.GetBytes(password ?? "")) Upd(k, b);
                for (int j = 0; j < csize; j++) { uint t = (k[2] | 2) & 0xffff; byte b = (byte)(data[j] ^ ((t * (t ^ 1)) >> 8)); data[j] = b; Upd(k, b); }
                byte[] rest = new byte[csize - 12]; Array.Copy(data, 12, rest, 0, rest.Length); data = rest;
            }
            string outp = Path.Combine(dst, name); Directory.CreateDirectory(Path.GetDirectoryName(outp));
            if (method == 0) File.WriteAllBytes(outp, data);
            else if (method == 8) using (var o = File.Create(outp)) using (var ds = new DeflateStream(new MemoryStream(data), CompressionMode.Decompress)) ds.CopyTo(o);
            else throw new Exception("unsupported zip method " + method + " in " + name);
            count++;
        }
        return count;
    }
}
"@

# ---------- disc ----------
function Mount-Img($img) {
    $ext = [IO.Path]::GetExtension($img).ToLower()
    if ($ext -eq '.cue') { $bin = (Select-String -LiteralPath $img -Pattern 'FILE\s+"([^"]+)"' | Select-Object -First 1).Matches[0].Groups[1].Value; $img = Join-Path (Split-Path $img) $bin; $ext = '.bin' }
    if ($ext -eq '.mds') { $img = [IO.Path]::ChangeExtension($img, '.mdf'); $ext = '.mdf' }
    $iso = $img
    if ($ext -ne '.iso') {
        $script:tempIso = Join-Path $env:TEMP 'nfs_install_disc.iso'
        Write-Host "  converting $([IO.Path]::GetFileName($img)) to a temporary ISO..."
        if (-not [NfsInst]::RawToIso($img, $script:tempIso)) { Copy-Item -LiteralPath $img -Destination $script:tempIso -Force }
        $iso = $script:tempIso
    }
    $script:mounted = Mount-DiskImage -ImagePath $iso -PassThru
    Start-Sleep -Milliseconds 800
    $letter = ($script:mounted | Get-Volume).DriveLetter
    if (-not $letter) { throw "Could not mount $img" }
    return "$($letter):\"
}
function Unmount-Img {
    if ($script:mounted) { try { Dismount-DiskImage -ImagePath $script:mounted.ImagePath | Out-Null } catch {} }
    if ($script:tempIso) { Remove-Item -LiteralPath $script:tempIso -Force -ErrorAction SilentlyContinue }
    $script:mounted = $null; $script:tempIso = $null
}
function Is-Disc($root, $p) { foreach ($t in $p.take) { if (-not (Test-Path -LiteralPath (Join-Path $root $t))) { return $false } }; return $true }
$Hints = @{ NFS1SE = 'nfs ?1|nfs_?se|nfsse|need for speed se'; NFS2SE = 'nfs ?2|nfs ?ii'; NFS3 = 'nfs ?3|hot pursuit|nfs3hp'
            NFS4 = 'nfs ?4|high stakes|nfshs'; NFS5 = 'nfs ?5|nfs ?v\b|porsche' }
function Find-Disc($name, $p) {
    if ($Source) { return $Source }
    if ($Image) { return (Mount-Img $Image) }
    foreach ($d in (Get-PSDrive -PSProvider FileSystem)) { if ($d.Root -and (Is-Disc $d.Root $p)) { return $d.Root } }
    # images next to the release, one folder up, and in their sub-folders; likely names first
    $dirs = @($Root, (Split-Path -Parent $Root)) | Where-Object { $_ }
    $all = @(); foreach ($dir in $dirs) { $all += Get-ChildItem -LiteralPath $dir -File -ErrorAction SilentlyContinue; $all += Get-ChildItem -LiteralPath $dir -Directory -ErrorAction SilentlyContinue | ForEach-Object { Get-ChildItem -LiteralPath $_.FullName -File -ErrorAction SilentlyContinue } }
    $imgs = $all | Where-Object { $_.Extension -match '^\.(iso|cue|mdf)$' } | Sort-Object FullName -Unique
    $likely = @($imgs | Where-Object { $_.FullName -match $Hints[$name] })
    foreach ($c in $likely) { try { $r = Mount-Img $c.FullName; if (Is-Disc $r $p) { return $r }; Unmount-Img } catch { Unmount-Img } }
    if ($NoPause -or $script:all) { return $null }
    Add-Type -AssemblyName System.Windows.Forms
    $dlg = New-Object System.Windows.Forms.OpenFileDialog
    $dlg.Title = "Choose the $($p.title) disc image"
    $dlg.Filter = 'Disc images (*.iso;*.cue;*.bin;*.mdf;*.mds)|*.iso;*.cue;*.bin;*.mdf;*.mds|All files|*.*'
    if ($dlg.ShowDialog() -ne 'OK') { return $null }
    return (Mount-Img $dlg.FileName)
}

# ---------- third-party archives ----------
function Sha256($f) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash.ToLower() }
function Find-Local($s) {
    $pat = $s.file; if ($s.pattern) { $pat = $s.pattern }
    foreach ($dir in @($Cache, $Root, (Split-Path -Parent $Root), $Downloads)) {
        if (-not $dir -or -not (Test-Path -LiteralPath $dir)) { continue }
        $f = Get-ChildItem -LiteralPath $dir -File -Filter $pat -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($f) { return $f.FullName }
    }
    return $null
}
function Get-Archive($key) {
    $s = $M.sources.$key; $dst = Join-Path $Cache $s.file
    $f = Find-Local $s
    if ($f -and $f -ne $dst) { Copy-Item -LiteralPath $f -Destination $dst -Force }
    if ($f) { return $dst }
    if ($s.url) {
        Write-Host "  downloading $($s.name)..."
        Invoke-WebRequest -Uri $s.url -OutFile $dst -UseBasicParsing
        return $dst
    }
    if ($NoPause) { throw "$($s.name) is needed: download $($s.file) from $($s.page) into $Cache" }
    Write-Host ''
    Write-Host "  $($s.name) has to be downloaded by hand. Its page opens in your browser:"
    Write-Host "    $($s.page)"
    Write-Host "  Download $($s.file) there (it goes to your Downloads folder), then press Enter here."
    Start-Process $s.page
    while ($true) {
        [void](Read-Host '  Enter when the download has finished')
        $f = Find-Local $s
        if ($f) { Copy-Item -LiteralPath $f -Destination $dst -Force; return $dst }
        Write-Host "  $($s.file) is not in $Downloads yet (or put it into $Cache)."
    }
}
function Get-7z {
    if ($script:sevenZip) { return $script:sevenZip }
    $c = @("$env:ProgramFiles\7-Zip\7z.exe", "${env:ProgramFiles(x86)}\7-Zip\7z.exe")
    try { $c = @((Get-ItemProperty 'HKLM:\SOFTWARE\7-Zip' -ErrorAction Stop).Path + '7z.exe') + $c } catch {}
    foreach ($x in $c) { if ($x -and (Test-Path -LiteralPath $x)) { $script:sevenZip = $x; return $x } }
    $x = Join-Path $Cache '7zr.exe'
    if (-not (Test-Path -LiteralPath $x)) {
        Write-Host '  downloading the 7-Zip extractor (7zr.exe) from 7-zip.org...'
        Invoke-WebRequest -Uri 'https://www.7-zip.org/a/7zr.exe' -OutFile $x -UseBasicParsing
    }
    $script:sevenZip = $x; return $x
}
$Unpacked = @{}
function Open-Archive($key) {
    if ($Unpacked[$key]) { return $Unpacked[$key] }
    $s = $M.sources.$key; $a = Get-Archive $key
    if ((Sha256 $a) -ne $s.sha256) { Write-Host "  note: $($s.file) differs from the tested one; its files are checked one by one" }
    $d = Join-Path $env:TEMP ('nfs_install_' + $key); Remove-Item -LiteralPath $d -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path $d | Out-Null
    if ($a.ToLower().EndsWith('.zip')) { [void][NfsInst]::Unzip($a, $d, $s.password) }
    else {
        $pw = '-p-'; if ($s.password) { $pw = '-p' + $s.password }
        $o = & (Get-7z) x -y $pw ('-o' + $d) $a 2>&1
        if ($LASTEXITCODE -ne 0) { throw "Could not unpack $($s.file): $o" }
    }
    $Unpacked[$key] = $d; return $d
}
function Md5($f) { (Get-FileHash -LiteralPath $f -Algorithm MD5).Hash.ToLower() }

# ---------- one part ----------
function Install-Part($name) {
    $p = $M.parts.$name
    Write-Host ''; Write-Host "=== $($p.title) ==="
    $src = Find-Disc $name $p
    if (-not $src) { Write-Host "  skipped: no $name disc found."; return $false }
    if (-not (Is-Disc $src $p)) { Unmount-Img; Write-Host "  skipped: $src is not the $name disc."; return $false }
    Write-Host "  disc: $src"
    $dst = $Target
    if (-not $dst) {
        $dst = "C:\Games\NFS\$name"
        if (-not $NoPause) { $ans = Read-Host "  Install to $dst ? (Enter = yes, or type another folder)"; if ($ans) { $dst = $ans.Trim('"') } }
    } elseif ($script:multi) { $dst = Join-Path $Target $name }
    New-Item -ItemType Directory -Force -Path $dst | Out-Null
    Write-Host '  copying the game from the disc...'
    foreach ($t in $p.take) {
        $s = Join-Path $src $t
        if (Test-Path -LiteralPath $s -PathType Container) { robocopy $s (Join-Path $dst $t) /E /NFL /NDL /NJH /NJS /NP | Out-Null }
        else { Copy-Item -LiteralPath $s -Destination $dst -Force }
    }
    Unmount-Img
    attrib -R "$dst\*" /S /D | Out-Null
    Write-Host '  third-party patches:'
    foreach ($key in ($p.files | ForEach-Object { $_[1] } | Select-Object -Unique)) { [void](Open-Archive $key) }
    foreach ($f in $p.files) {
        $from = Join-Path $Unpacked[$f[1]] $f[2]; $to = Join-Path $dst $f[0]
        if (-not (Test-Path -LiteralPath $from)) { throw "$($M.sources.($f[1]).file) has no $($f[2])" }
        if ((Md5 $from) -ne $f[3]) { throw "$($f[2]) in $($M.sources.($f[1]).file) is not the tested version" }
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $to) | Out-Null
        Copy-Item -LiteralPath $from -Destination $to -Force
    }
    Write-Host '  my files...'
    $mine = Join-Path $Root ($p.game -replace '/', '\')
    foreach ($b in $p.mine) { if (-not (Test-Path -LiteralPath (Join-Path $mine $b))) { throw "$b is missing from $mine (use the release zip, or build it with build_all.bat)" } }
    robocopy $mine $dst /E /NFL /NDL /NJH /NJS /NP | Out-Null
    foreach ($d in $p.dirs) { New-Item -ItemType Directory -Force -Path (Join-Path $dst $d) | Out-Null }
    foreach ($r in $p.remove) { Remove-Item -LiteralPath (Join-Path $dst $r) -Force -ErrorAction SilentlyContinue }
    attrib -R "$dst\*" /S /D | Out-Null
    if (-not $NoShortcut) {
        $ws = New-Object -ComObject WScript.Shell
        $lnk = $ws.CreateShortcut((Join-Path ([Environment]::GetFolderPath('Desktop')) "$($p.title -replace ':', '').lnk"))
        $lnk.TargetPath = Join-Path $dst $p.exe; $lnk.WorkingDirectory = $dst; $lnk.Save()
    }
    Write-Host "  done: $(Join-Path $dst $p.exe)"
    Write-Host "  read: $(Join-Path $dst $p.readme)"
    return $true
}

try {
    Write-Host 'NFS classics: true 16:9 + gamepad'
    $names = @($M.parts.PSObject.Properties.Name)
    if ($Part) { $chosen = @($Part -split ',') }
    else {
        Write-Host ''
        for ($i = 0; $i -lt $names.Count; $i++) { Write-Host ("  {0}  {1}" -f ($i + 1), $M.parts.($names[$i]).title) }
        Write-Host '  A  all parts whose disc is found'
        $ans = (Read-Host 'Which part? (1-5, several like 1,3, or A)').Trim()
        if ($ans -match '^[aA]') { $chosen = $names; $script:all = $true }
        else { $chosen = @($ans -split '[ ,;]+' | Where-Object { $_ -match '^[1-5]$' } | ForEach-Object { $names[[int]$_ - 1] }) }
    }
    if (-not $chosen) { Write-Host 'Nothing chosen.'; Pause-End 1 }
    $script:multi = $chosen.Count -gt 1
    $ok = 0
    foreach ($n in $chosen) { if (Install-Part $n) { $ok++ } }
    foreach ($d in $Unpacked.Values) { Remove-Item -LiteralPath $d -Recurse -Force -ErrorAction SilentlyContinue }
    Write-Host ''
    Write-Host "Installed: $ok of $($chosen.Count). Downloaded patches are kept in $Cache."
    if ($ok -gt 0 -and -not $NoShortcut) { Write-Host 'Start the games from the desktop shortcuts.' }
    Pause-End ([int]($ok -ne $chosen.Count))
} catch {
    Unmount-Img
    foreach ($d in $Unpacked.Values) { Remove-Item -LiteralPath $d -Recurse -Force -ErrorAction SilentlyContinue }
    Write-Host ''; Write-Host "Error: $($_.Exception.Message)"
    Pause-End 1
}
