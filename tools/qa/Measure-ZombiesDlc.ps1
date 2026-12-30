#requires -Version 5.1
<#
.SYNOPSIS
Read-only, offline NEXO BO1 Zombies DLC inventory. Use a local, absolute path.
.EXAMPLE
.\Measure-ZombiesDlc.ps1 -GamePath 'D:\Games\Black Ops\BlackOps.exe'
.EXAMPLE
.\Measure-ZombiesDlc.ps1 -GamePath 'D:\Games\Black Ops' -HashDlc
.NOTES
Prefer the exact executable you launch. Directory mode checks the standard
entry points. -HashDlc also reads entire map archives and can take minutes.
No game code is executed. Only fixed labels, numeric versions, file properties
and digests are printed. No output file is created or sent.
#>
param([Parameter(Mandatory = $true)][string]$GamePath, [switch]$HashDlc)
$ErrorActionPreference = 'Stop'

function Get-DlcError($Failure) {
    # Never echo exception messages: they can contain absolute paths.
    $code = $Failure.Exception.GetBaseException().HResult -band 65535
    switch ($code) {
        2 { 'missing' }
        3 { 'missing' }
        5 { 'denied' }
        32 { 'busy' }
        33 { 'locked' }
        206 { 'path-too-long' }
        default { "io-error-$code" }
    }
}

function Get-DlcNode([string]$Path) {
    try {
        $attr = [int][IO.File]::GetAttributes($Path)
        # Skip junctions, symlinks, offline and recall-on-open/data files.
        if ($attr -band 0x400) { return 'link-skipped' }
        if ($attr -band 0x441000) { return 'offline-skipped' }
        if ($attr -band 0x10) { return 'directory' }
        return 'file'
    } catch { return Get-DlcError $_ }
}

function Read-DlcFile([string]$Path, [string]$Kind, [int]$ReferenceBytes = 0) {
    $state = Get-DlcNode $Path
    if ($state -ne 'file') { return $state }
    $stream = $null
    try {
        $stream = [IO.File]::Open($Path, 'Open', 'Read', 'Read')
        $size = $stream.Length
        if ($Kind -eq 'locale') {
            if (!$size -or $size -gt 8191) { return 'invalid-size' }
            $reader = [IO.StreamReader]::new($stream, [Text.Encoding]::UTF8, $true)
            try { $line = $reader.ReadLine() } finally { $reader.Dispose() }
            foreach ($id in $known) {
                if ([string]::Equals($id, $line, [StringComparison]::OrdinalIgnoreCase)) { return $id }
            }
            return 'unknown'
        }

        $info = "bytes=$size"
        if ($Kind -eq 'module') {
            # Static version resource only. Never print free-form version strings.
            $version = 'unavailable'
            try {
                $v = [Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
                $parts = @($v.FileMajorPart, $v.FileMinorPart, $v.FileBuildPart, $v.FilePrivatePart)
                if (($parts -join '.') -ne '0.0.0.0') { $version = $parts -join '.' }
            } catch { $version = Get-DlcError $_ }
            $info += " version=$version"
        } else {
            $bytes = [byte[]]::new(12)
            $n = $stream.Read($bytes, 0, 12)
            $hex = [BitConverter]::ToString($bytes, 0, $n)
            $header = 'other'
            if ($Kind -eq 'ff') {
                if ($n -lt 12) { $header = 'short' }
                elseif ($hex -eq '49-57-66-66-75-31-30-30-D9-01-00-00') { $header = 'IWffu100-v473' }
            } else {
                if ($n -lt 4) { $header = 'short' }
                elseif ($hex.StartsWith('50-4B-03-04')) { $header = 'ZIP' }
            }
            $info += " header=$header"
            if ($ReferenceBytes -and $size -ne $ReferenceBytes) { $info += ' size-variant' }
        }

        if ($Kind -eq 'module' -or $HashDlc) {
            $stream.Position = 0
            $sha = [Security.Cryptography.SHA256]::Create()
            try { $digest = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '') }
            finally { $sha.Dispose() }
            $info += " sha256=$digest"
        }
        return $info
    } catch { return Get-DlcError $_ }
    finally { if ($stream) { $stream.Dispose() } }
}

try {
    if ($GamePath -notmatch '^[A-Za-z]:[\\/][^:]*$') { 'Use an absolute local drive path.'; return }
    $full = [IO.Path]::GetFullPath($GamePath)
    $drive = [IO.Path]::GetPathRoot($full)
    if ([IO.DriveInfo]::new($drive).DriveType -notin 'Fixed','Removable','Ram','CDRom') {
        'Unsupported or network drive. Skipped.'; return
    }
    # Check each ancestor before opening children, even for explicit EXEs.
    $current = $drive
    $state = 'directory'
    foreach ($part in $full.Substring($drive.Length).Split('\')) {
        if (!$part) { continue }
        $current = [IO.Path]::Combine($current, $part)
        $state = Get-DlcNode $current
        if ($state -ne 'directory') { break }
    }
    if ($state -eq 'file' -and $current -eq $full -and [IO.Path]::GetExtension($full) -eq '.exe') {
        $root = [IO.Path]::GetDirectoryName($full)
        $hosts = @{ selected = $full }
    } elseif ($state -eq 'directory') {
        $root = $current
        $hosts = [ordered]@{ nexo = "$root\NexoBO1.exe"; game = "$root\BlackOps.exe" }
    } else { "Cannot inspect the selected game ($state)."; return }

    'NEXO BO1 | Zombies inventory v1 | file observations only'
    'A matching size or header does not verify compatibility. Size variants can be valid.'
    if ($PSVersionTable.PSEdition -eq 'Desktop') {
        $encoding = [Text.Encoding]::Default
        $encoded = $encoding.GetBytes($root)
        "Path ACP=$($encoding.CodePage) bytes=$($encoded.Length) roundtrip=$($encoding.GetString($encoded) -ceq $root)"
    }
    foreach ($key in $hosts.Keys) { "launcher-$key $(Read-DlcFile $hosts[$key] module)" }
    $modules = Get-DlcNode "$root\NexoBO1"
    if ($modules -eq 'directory') {
        foreach ($name in 'BO1-Story','BO1-Multiplayer','BO1-Languages') {
            "$name $(Read-DlcFile "$root\NexoBO1\$name.dll" module)"
        }
    } else { "modules $modules" }

    $languages = [ordered]@{
        english='en'; french='fr'; frenchcan='fc'; german='ge'; austrian='ge'
        italian='it'; spanish='sp'; british='br'; russian='ru'; polish='po'
        korean='ko'; japanese='ja'; czech='cz'; fulljap='fj'
    }
    $known = @($languages.Keys) + @('pt-BR','tr','nl','uk','zh-CN','spanish-419')
    "requested-text $(Read-DlcFile "$root\localization.txt" locale) (mounted language may differ)"
    $zone = Get-DlcNode "$root\zone"
    $folders = @()
    if ($zone -eq 'directory') {
        foreach ($folder in @('common') + @($languages.Keys)) {
            $state = Get-DlcNode "$root\zone\$folder"
            if ($state -eq 'directory') {
                $folders += $folder
                if ($folder -ne 'common') {
                    $prefix = $languages[$folder]
                    foreach ($boot in 'code_post_gfx','code_post_gfx_mp','common_zombie') {
                        "boot $folder $boot $(Read-DlcFile "$root\zone\$folder\${prefix}_$boot.ff" ff)"
                    }
                }
            } elseif ($state -ne 'missing' -or $folder -eq 'common') { "zone $folder $state" }
        }
    } else { "zone $zone" }

    # Compressed byte counts from engine/overlay/src/win32/bo1_addons.h.
    $maps = [ordered]@{
        zombie_cosmodrome     = @(53103328,392032,'26-28')
        zombie_coast          = @(53530144,321504,'29-32')
        zombie_temple         = @(56924128,315136,'33-35')
        zombie_moon           = @(51560800,89248,'36-37')
        zombie_cod5_prototype = @(34409632,344672,'38-41')
        zombie_cod5_asylum    = @(38953888,349504,'38-41')
        zombie_cod5_sumpf     = @(53923680,354112,'38-41')
        zombie_cod5_factory   = @(49017408,344864,'38-41')
    }
    $prefixes = @($languages.Values | Select-Object -Unique)
    "Inspected zones: $($folders -join ', ')"
    foreach ($map in $maps.Keys) {
        $ref = $maps[$map]
        "[$map | iw $($ref[2])]"
        $seen = $false
        $baseSeen = $false
        $patchSeen = $false
        foreach ($folder in $folders) {
            $dir = "$root\zone\$folder"
            $baseFile = Read-DlcFile "$dir\$map.ff" ff $ref[0]
            $patchFile = Read-DlcFile "$dir\${map}_patch.ff" ff $ref[1]
            if ($baseFile -ne 'missing') { "  $folder base $baseFile"; $baseSeen = $true }
            if ($patchFile -ne 'missing') { "  $folder patch $patchFile"; $patchSeen = $true }
            # Report mismatched prefix/folder combinations without assuming the
            # game will mount them, or disclosing arbitrary file names.
            foreach ($prefix in $prefixes) {
                $result = Read-DlcFile "$dir\${prefix}_$map.ff" ff
                if ($result -ne 'missing') {
                    "  $folder localized $prefix $result"
                    $seen = $true
                }
            }
        }
        if (!$baseSeen) { '  base: none observed in inspected folders' }
        if (!$patchSeen) { '  patch: none observed in inspected folders' }
        if (!$seen) { '  localized: none observed in inspected folders' }
    }

    $sizes = @(167689623,34236681,49246556,167585117,167512358,37617162,86400454,
               167573964,105148803,74960944,76551675,101718840,167648499,3133855,164454536,47956606)
    foreach ($source in 'main','main_shared') {
        $state = Get-DlcNode "$root\$source"
        "[$source | $state]"
        if ($state -ne 'directory') { continue }
        $missing = @()
        foreach ($i in 26..41) {
            $result = Read-DlcFile "$root\$source\iw_$i.iwd" iwd $sizes[$i-26]
            if ($result -eq 'missing') { $missing += $i }
            else { "  iw_$i $result" }
        }
        if ($missing.Count) { "  absent here: iw $($missing -join ',')" }
    }
} catch {
    "Inventory incomplete ($(Get-DlcError $_))."
}
