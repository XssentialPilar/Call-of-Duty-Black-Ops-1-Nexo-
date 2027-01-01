#Requires -Version 5.1
<#
.SYNOPSIS
    Compare an installer or the eight core files of NEXO BO1 1.4.2-s2.
.DESCRIPTION
    Use a trusted copy from XssentialPilar/Call-of-Duty-Black-Ops-1-Nexo-.
    The release commit is 5728f43653a5ce65ec54b372248e4ea39e4722f5.
    This offline check compares bytes. It cannot attest a remote player or verify a publisher signature.
    Never run a verifier supplied by the person sending an untrusted build.
.EXAMPLE
    .\Verify-NexoBO1.ps1 -Installer '.\Nexo-BO1-1.4.2.exe'
.EXAMPLE
    .\Verify-NexoBO1.ps1 -Launcher 'C:\Games\Black Ops\NexoBO1.exe'
#>
[CmdletBinding()]
param(
    [string] $Installer,
    [string] $Launcher
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# These values are pinned outside the game. Never load code, hashes or
# configuration from the directory being checked.
$installerHash = '9DBA59A15AD6DE23B4A73A5797588F41A5AE721798057526FD028CE58DC21CE0'
$earlierHash = 'F0C3CAAEF6D14018195CC48D993D0312DD9E4FCAA2BBC5760EFD97EEF9A59B9B'
$core = [ordered]@{
    'Launcher' = 'D7E865B1416D23913C0379CF2A3C3F945C2DB414DC91BFC6C2F0D727A06268FE'
    'NexoBO1\BO1-Languages.dll' = '07B5FE70DCADE161BEB982BC530135B7602C6287F6490886F63C7E77B25093D0'
    'NexoBO1\BO1-Multiplayer.dll' = '2BCDB2056959C105EB29D76BF53FFBA6DE37D9BF1B78D90B097FB5BAAEB20B64'
    'NexoBO1\BO1-Pads\SDL3.dll' = '2AEE8BC9B9DC4FDB00890013AB872DBDD4F04C2C474F9D6F96C116835D0D6EF8'
    'NexoBO1\BO1-Story.dll' = '693D1D1B72ABF06AE46A9F4A540C6C327A5166C696D8D55774DE8D69D303E37A'
    'NexoBO1\msvcp140.dll' = 'F0CDA2A0CF1FE6FBBF579B9098462329D3AAA7513A207AF2E0F33B01456E388A'
    'NexoBO1\steam_api.dll' = 'FDAFB7C65EC7D4182B42BF92CC8671C68E4DC547CC6E613899D2618A47EB65DA'
    'NexoBO1\vcruntime140.dll' = '2FA6EFC053203460A23D3A25158F227D895D2DADC63ACC1A372DA97C3A4281C3'
}

function Resolve-NexoLocalPath([string] $Value) {
    # Reject device paths, network shares and alternate streams before doing I/O.
    if ([string]::IsNullOrWhiteSpace($Value)) { throw 'Missing file name.' }
    $path = $Value.Replace('/', '\')
    if ($path -notmatch '^[a-z]:\\') {
        if ($path.StartsWith('\') -or $path.Contains(':') -or $PWD.Provider.Name -ne 'FileSystem') {
            throw 'Use a local file path.'
        }
        $path = [IO.Path]::Combine($PWD.ProviderPath, $path)
    }
    if ($path -notmatch '^[a-z]:\\[^:]+$') { throw 'Use a local file path.' }
    $path = [IO.Path]::GetFullPath($path)
    $drive = [IO.DriveInfo]::new([IO.Path]::GetPathRoot($path))
    if ($drive.DriveType -notin @('Fixed','Removable')) { throw 'Use a local drive.' }
    return $path
}

function Get-NexoDigest([string] $Path) {
    # Check ancestors first, including the two private module directories.
    $parent = [IO.Path]::GetPathRoot($Path)
    foreach ($part in $Path.Substring($parent.Length).Split('\')) {
        $parent = [IO.Path]::Combine($parent, $part)
        if ([IO.File]::GetAttributes($parent) -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Use a regular file outside linked folders.'
        }
    }
    $inputFile = [IO.File]::Open($Path, 'Open', 'Read', 'Read')
    try {
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            return [BitConverter]::ToString($sha.ComputeHash($inputFile)).Replace('-', '')
        } finally {
            $sha.Dispose()
        }
    } finally {
        $inputFile.Dispose()
    }
}

if ($PSBoundParameters.ContainsKey('Installer') -eq $PSBoundParameters.ContainsKey('Launcher')) {
    Write-Output 'Specify exactly one local EXE with -Installer or -Launcher.'
    exit 2
}

$label = 'Installer'
try {
    if ($PSBoundParameters.ContainsKey('Installer')) {
        $hash = Get-NexoDigest (Resolve-NexoLocalPath $Installer)
        if ($hash -eq $earlierHash) {
            Write-Output 'OLD - original 1.4.2 installer. Download the updated 1.4.2-s2 build.'
            exit 3
        }
        if ($hash -ne $installerHash) {
            Write-Output 'MISMATCH - installer. Do not run this file.'
            exit 1
        }
        Write-Output 'MATCH - NEXO BO1 1.4.2-s2 installer.'
        exit 0
    }

    $label = 'Launcher'
    $exe = Resolve-NexoLocalPath $Launcher
    $folder = [IO.Path]::GetDirectoryName($exe)
    $failed = $false
    foreach ($label in $core.Keys) {
        $file = if ($label -eq 'Launcher') { $exe } else { [IO.Path]::Combine($folder, $label) }
        if ((Get-NexoDigest $file) -ne $core[$label]) {
            Write-Output "MISMATCH - $label"
            $failed = $true
        }
    }
    if ($failed) { exit 1 }
    Write-Output 'MATCH - NEXO BO1 1.4.2-s2 launcher and seven private DLLs only.'
    exit 0
} catch {
    Write-Output "INCOMPLETE - cannot verify $label. Check the local path, file and permissions."
    exit 2
}
