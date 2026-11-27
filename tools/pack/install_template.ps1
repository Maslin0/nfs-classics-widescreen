# @@TITLE@@: installs the game from the original disc image and applies the 16:9 + gamepad patch.
# Double-click install.bat. The disc image (.iso, .bin/.cue, .mdf/.mds) is looked for next to this folder,
# one folder up, and on already mounted drives; otherwise a file dialog asks for it. BIN and MDF images are
# converted to a temporary ISO (Windows only mounts ISO), mounted, copied and unmounted again.
param([string]$Source = '', [string]$Target = '', [string]$Image = '', [switch]$NoPause, [switch]$NoShortcut)
$ErrorActionPreference = 'Stop'
$Part = '@@PART@@'; $Exe = '@@EXE@@'; $Readme = '@@README@@'
$Take = @(@@TAKE@@)                 # what the install needs from the disc
$Dirs = @(@@DIRS@@)                 # empty folders the game expects
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$mounted = $null; $tempIso = $null

function Done($msg, $code) {
    Write-Host ''; Write-Host $msg
    if (-not $NoPause) { Write-Host 'Press Enter to close.'; [void](Read-Host) }
    exit $code
}
function IsDisc($root) { foreach ($t in $Take) { if (-not (Test-Path -LiteralPath (Join-Path $root $t))) { return $false } }; return $true }

Add-Type -Language CSharp @"
using System; using System.IO;
public static class RawToIso {
    // raw 2352-byte CD sectors -> 2048-byte ISO sectors (mode 1: data at 16, mode 2 form 1: data at 24)
    public static bool Convert(string src, string dst, long offset) {
        using (var i = new FileStream(src, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20))
        using (var o = new FileStream(dst, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 20)) {
            i.Position = offset;
            var sec = new byte[2352]; byte[] sync = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
            int n = i.Read(sec, 0, 2352); if (n < 2352) return false;
            for (int k = 0; k < 12; k++) if (sec[k] != sync[k]) return false;
            int data = sec[15] == 2 ? 24 : 16;
            do { o.Write(sec, data, 2048); } while (i.Read(sec, 0, 2352) == 2352);
        }
        return true;
    }
}
"@

function MountImage($img) {
    $ext = [IO.Path]::GetExtension($img).ToLower()
    if ($ext -eq '.cue') { $bin = (Select-String -LiteralPath $img -Pattern 'FILE\s+"([^"]+)"' | Select-Object -First 1).Matches[0].Groups[1].Value; $img = Join-Path (Split-Path $img) $bin; $ext = '.bin' }
    if ($ext -eq '.mds') { $img = [IO.Path]::ChangeExtension($img, '.mdf'); $ext = '.mdf' }
    $iso = $img
    if ($ext -ne '.iso') {
        $script:tempIso = Join-Path $env:TEMP ("nfs_install_" + $Part + ".iso")
        Write-Host "Converting $([IO.Path]::GetFileName($img)) to a temporary ISO..."
        if (-not [RawToIso]::Convert($img, $script:tempIso, 0)) {
            # already 2048-byte sectors (cooked image): use it as it is
            Remove-Item -LiteralPath $script:tempIso -ErrorAction SilentlyContinue
            $script:tempIso = Join-Path $env:TEMP ("nfs_install_" + $Part + ".iso")
            Copy-Item -LiteralPath $img -Destination $script:tempIso
        }
        $iso = $script:tempIso
    }
    $script:mounted = Mount-DiskImage -ImagePath $iso -PassThru
    Start-Sleep -Milliseconds 800
    $letter = ($script:mounted | Get-Volume).DriveLetter
    if (-not $letter) { throw "Could not mount $img" }
    return "$($letter):\"
}
function Cleanup {
    if ($script:mounted) { try { Dismount-DiskImage -ImagePath $script:mounted.ImagePath | Out-Null } catch {} }
    if ($script:tempIso) { Remove-Item -LiteralPath $script:tempIso -ErrorAction SilentlyContinue }
}

try {
    Write-Host "$Part - 16:9 + gamepad patch"; Write-Host ''
    # 1. the disc
    if (-not $Source) {
        if ($Image) { $Source = MountImage $Image }
        else {
            foreach ($d in (Get-PSDrive -PSProvider FileSystem)) { if ($d.Root -and (IsDisc $d.Root)) { $Source = $d.Root; break } }
        }
    }
    if (-not $Source) {
        $cand = @()
        foreach ($dir in @($Here, (Split-Path -Parent $Here))) {
            if (-not $dir) { continue }
            $cand += Get-ChildItem -LiteralPath $dir -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -match '^\.(iso|cue|mdf)$' }
        }
        foreach ($c in $cand) {
            try { $root = MountImage $c.FullName; if (IsDisc $root) { $Source = $root; break }; Cleanup; $script:mounted = $null; $script:tempIso = $null } catch { Cleanup }
        }
    }
    if (-not $Source) {
        Add-Type -AssemblyName System.Windows.Forms
        $dlg = New-Object System.Windows.Forms.OpenFileDialog
        $dlg.Title = "Choose the $Part disc image (.iso, .cue, .mdf)"
        $dlg.Filter = 'Disc images (*.iso;*.cue;*.bin;*.mdf;*.mds)|*.iso;*.cue;*.bin;*.mdf;*.mds|All files|*.*'
        if ($dlg.ShowDialog() -ne 'OK') { Done 'Cancelled.' 1 }
        $Source = MountImage $dlg.FileName
    }
    if (-not (IsDisc $Source)) { Done "This is not the $Part disc (missing $($Take -join ', '))." 1 }
    Write-Host "Disc: $Source"

    # 2. where to
    if (-not $Target) {
        $Target = "C:\Games\NFS\$Part"
        if (-not $NoPause) {
            $ans = Read-Host "Install to $Target ? (Enter = yes, or type another folder)"
            if ($ans) { $Target = $ans.Trim('"') }
        }
    }
    New-Item -ItemType Directory -Force -Path $Target | Out-Null

    # 3. copy
    Write-Host 'Copying the game from the disc...'
    foreach ($t in $Take) {
        $s = Join-Path $Source $t
        if (Test-Path -LiteralPath $s -PathType Container) { robocopy $s (Join-Path $Target $t) /E /NFL /NDL /NJH /NJS /NP | Out-Null }
        else { Copy-Item -LiteralPath $s -Destination $Target -Force }
    }
    Write-Host 'Applying the patch...'
    robocopy (Join-Path $Here 'patch') $Target /E /NFL /NDL /NJH /NJS /NP | Out-Null
    attrib -R "$Target\*" /S /D | Out-Null
    foreach ($d in $Dirs) { New-Item -ItemType Directory -Force -Path (Join-Path $Target $d) | Out-Null }
@@EXTRA@@
    # 4. shortcut
    if (-not $NoShortcut) {
        $ws = New-Object -ComObject WScript.Shell
        $lnk = $ws.CreateShortcut((Join-Path ([Environment]::GetFolderPath('Desktop')) "$Part.lnk"))
        $lnk.TargetPath = Join-Path $Target $Exe; $lnk.WorkingDirectory = $Target; $lnk.Save()
    }
    Cleanup
    $sc = ''; if (-not $NoShortcut) { $sc = "   (desktop shortcut: $Part)" }
    Done "Done. Start: $(Join-Path $Target $Exe)$sc`nRead: $(Join-Path $Target $Readme)" 0
} catch {
    Cleanup
    Done "Error: $($_.Exception.Message)" 1
}
