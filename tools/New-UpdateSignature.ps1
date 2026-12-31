#requires -Version 7.2
[CmdletBinding(DefaultParameterSetName='Sign')]
param(
    [Parameter(Mandatory,ParameterSetName='Initialize')][switch]$Initialize,
    [Parameter(Mandatory,ParameterSetName='Check')][switch]$CheckKey,
    [Parameter(Mandatory,ParameterSetName='Export')][switch]$ExportForMove,
    [Parameter(Mandatory,ParameterSetName='Import')][switch]$ImportForMove,
    [Parameter(Mandatory,ParameterSetName='Verify')][switch]$VerifyMove,
    [Parameter(Mandatory,ParameterSetName='Sign')][string]$Archive
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (!$IsWindows) { throw 'Update signing uses Windows user protection.' }
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$directory = Join-Path $project '.ctspaces-private'
$keyFile = Join-Path $directory 'update-signing.dpapi'
$header = Join-Path $project 'UpdateTrust.h'
$portable = Join-Path $project 'ctSpaces-release-key.p8'
$scope = [Security.Cryptography.DataProtectionScope]::CurrentUser
$context = [Text.Encoding]::ASCII.GetBytes('ctSpaces release signing v1')
$format = [Security.Cryptography.DSASignatureFormat]::IeeeP1363FixedFieldConcatenation
$sha256 = [Security.Cryptography.HashAlgorithmName]::SHA256

function Assert-PlainPath([string]$Path, [bool]$Folder) {
    $p = [IO.Path]::GetFullPath($Path)
    if (!$p.StartsWith($project + '\', [StringComparison]::OrdinalIgnoreCase) -and $p -ne $project) {
        throw 'Signing inputs must stay inside this project.'
    }
    do {
        $item = Get-Item -LiteralPath $p -Force
        if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            [bool]$item.PSIsContainer -ne $Folder -or $item.LinkType) {
            throw 'Expected a plain project path without links.'
        }
        $p = [IO.Path]::GetDirectoryName($p)
        $Folder = $true
    } while ($p)
}
function Write-ExclusiveBytes([string]$Path,[byte[]]$Bytes) {
    $stream = [IO.File]::Open($Path, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try { $stream.Write($Bytes,0,$Bytes.Length); $stream.Flush($true) }
    finally { $stream.Dispose() }
}
function Get-PublicHex([Security.Cryptography.ECDsa]$SigningKey) {
    $point = $SigningKey.ExportParameters($false).Q
    return [Convert]::ToHexString($point.X) + [Convert]::ToHexString($point.Y)
}
function New-PrivateDirectory {
    if (!(Test-Path -LiteralPath $directory)) {
        $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User
        $acl = [Security.AccessControl.DirectorySecurity]::new()
        $acl.SetAccessRuleProtection($true,$false)
        $rule = [Security.AccessControl.FileSystemAccessRule]::new(
            $sid,'FullControl','ContainerInherit, ObjectInherit','None','Allow')
        $acl.AddAccessRule($rule)
        [IO.FileSystemAclExtensions]::Create([IO.DirectoryInfo]::new($directory),$acl)
    }
    Assert-PlainPath $directory $true
    $acl = Get-Acl -LiteralPath $directory
    $current = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
    if (!$acl.AreAccessRulesProtected -or
        @($acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier]) |
            Where-Object { $_.AccessControlType -eq 'Allow' -and $_.IdentityReference.Value -ne $current }).Count) {
        throw 'Use a clean checkout and a private folder accessible only to your Windows account.'
    }
}
function Protect-LocalKey([Security.Cryptography.ECDsa]$SigningKey) {
    $raw = $SigningKey.ExportPkcs8PrivateKey()
    try {
        $sealed = [Security.Cryptography.ProtectedData]::Protect($raw,$context,$scope)
        Write-ExclusiveBytes $keyFile $sealed
    } finally { [Array]::Clear($raw,0,$raw.Length) }
}
function Read-TransferPassword([string]$Prompt) {
    $secure = Read-Host $Prompt -AsSecureString
    if ($null -eq $secure) { throw 'Cancelled.' }
    $pointer = [IntPtr]::Zero
    $chars = $null
    try {
        if ($secure.Length -lt 16) { throw 'Use a unique passphrase of at least 16 characters.' }
        $chars = [char[]]::new($secure.Length)
        $pointer = [Runtime.InteropServices.Marshal]::SecureStringToGlobalAllocUnicode($secure)
        [Runtime.InteropServices.Marshal]::Copy($pointer,$chars,0,$chars.Length)
        return ,([Text.Encoding]::UTF8.GetBytes($chars))
    } finally {
        if ($pointer -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeGlobalAllocUnicode($pointer) }
        if ($null -ne $chars) { [Array]::Clear($chars,0,$chars.Length) }
        $secure.Dispose()
    }
}
function Confirm-Transfer([byte[]]$Data,[byte[]]$Password,[string]$Expected) {
    $probe = [Security.Cryptography.ECDsa]::Create()
    try {
        $used = 0
        $probe.ImportEncryptedPkcs8PrivateKey($Password,$Data,[ref]$used)
        if ($used -ne $Data.Length -or (Get-PublicHex $probe) -cne $Expected) {
            throw 'Key mismatch.'
        }
        $proof = $probe.SignData($context,$sha256,$format)
        if (!$probe.VerifyData($context,$proof,$sha256,$format)) { throw 'Signature mismatch.' }
        return $probe
    } catch {
        $probe.Dispose()
        throw 'Could not verify the transfer. Check the password, key file and UpdateTrust.h.'
    }
}
Assert-PlainPath $project $true
$signer = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve+NamedCurves]::nistP256)
try {
    if ($ImportForMove -or $VerifyMove) {
        Assert-PlainPath $header $false
        Assert-PlainPath $portable $false
        $match = [regex]::Match([IO.File]::ReadAllText($header),'SigningPoint\[\] = "([0-9A-F]{128})";')
        if (!$match.Success -or (Get-Item -LiteralPath $portable -Force).Length -gt 4096) {
            throw 'Invalid verification header or transfer file.'
        }
        if ($ImportForMove -and (Test-Path -LiteralPath $keyFile)) {
            throw 'A local key already exists. Use -CheckKey or import in a clean checkout.'
        }
        $pass = Read-TransferPassword 'Transfer passphrase'
        try {
            $recovered = Confirm-Transfer ([IO.File]::ReadAllBytes($portable)) $pass $match.Groups[1].Value
            try {
                if ($VerifyMove) { 'Verified recovery file and signing identity.'; return }
                New-PrivateDirectory
                Protect-LocalKey $recovered
            } finally { $recovered.Dispose() }
        } finally { [Array]::Clear($pass,0,$pass.Length) }
    }
    if ($Initialize) {
        if ((Test-Path -LiteralPath $keyFile) -or (Test-Path -LiteralPath $header)) {
            throw 'A release identity already exists. Refusing to replace it.'
        }
        New-PrivateDirectory
        Protect-LocalKey $signer
        $keyText = Get-PublicHex $signer
        $lines = @('#pragma once','','// Public verification point for approved ctSpaces releases.',
            'namespace ctspaces_update {',
            ('inline constexpr char SigningPoint[] = "' + $keyText + '";'),
            '} // namespace ctspaces_update','')
        Write-ExclusiveBytes $header ([Text.Encoding]::ASCII.GetBytes(($lines -join [char]10)))
    }
    Assert-PlainPath $header $false
    Assert-PlainPath $keyFile $false
    if ((Get-Item -LiteralPath $keyFile -Force).Length -gt 4096) { throw 'Unexpected release key size.' }
    $sealed = [IO.File]::ReadAllBytes($keyFile)
    $raw = [Security.Cryptography.ProtectedData]::Unprotect($sealed,$context,$scope)
    try {
        $read = 0
        $signer.ImportPkcs8PrivateKey($raw,[ref]$read)
        if ($read -ne $raw.Length) { throw 'Invalid release key.' }
    } finally { [Array]::Clear($raw,0,$raw.Length) }
    $public = Get-PublicHex $signer
    $match = [regex]::Match([IO.File]::ReadAllText($header),'SigningPoint\[\] = "([0-9A-F]{128})";')
    if (!$match.Success -or $match.Groups[1].Value -cne $public) {
        throw 'The local signer does not match this application.'
    }
    $proof = $signer.SignData($context,$sha256,$format)
    if (!$signer.VerifyData($context,$proof,$sha256,$format)) { throw 'Signing self-test failed.' }
    if ($CheckKey -or $Initialize -or $ImportForMove) { 'Release key and public verifier match.'; return }
    if ($ExportForMove) {
        if (Test-Path -LiteralPath $portable) { throw 'The transfer file already exists. Use -VerifyMove to check it.' }
        $parameters = [Security.Cryptography.PbeParameters]::new(
            [Security.Cryptography.PbeEncryptionAlgorithm]::Aes256Cbc,$sha256,600000)
        $pass = Read-TransferPassword 'New transfer passphrase (save it separately)'
        try { $data = $signer.ExportEncryptedPkcs8PrivateKey($pass,$parameters) }
        finally { [Array]::Clear($pass,0,$pass.Length) }
        $second = Read-TransferPassword 'Repeat the passphrase to verify recovery'
        try {
            $probe = Confirm-Transfer $data $second $public
            $probe.Dispose()
        } finally { [Array]::Clear($second,0,$second.Length) }
        Write-ExclusiveBytes $portable $data
        'Verified recovery file created at ' + $portable
        'Move this encrypted file off the build PC. Keep the passphrase separately. Never publish either.'
        return
    }

    $path = [IO.Path]::GetFullPath($Archive)
    $exe = Join-Path $project 'dist\x64\Release\ctSpaces.exe'
    Assert-PlainPath $path $false
    Assert-PlainPath $exe $false
    $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($exe).FileVersion
    if ($version -cnotmatch '^[0-9]+(\.[0-9]+){3}$' -or
        [IO.Path]::GetFileName($path) -cne "ctSpaces$version.zip") {
        throw 'Unexpected package name or version.'
    }
    $zip = [IO.File]::OpenRead($path)
    try {
        if ($zip.Length -le 0 -or $zip.Length -gt 64MB) { throw 'Unexpected update size.' }
        $zipDigest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($zip)).ToLowerInvariant()
        $zip.Position = 0
        $reader = [IO.Compression.ZipArchive]::new($zip,'Read',$true)
        try {
            if ($reader.Entries.Count -ne 1 -or $reader.Entries[0].FullName -cne 'ctSpaces.exe') {
                throw 'Expected exactly one ctSpaces.exe.'
            }
            $entry = $reader.Entries[0]
            if ($entry.Length -le 0 -or $entry.Length -gt 96MB) { throw 'Unexpected executable size.' }
            $content = $entry.Open()
            try {
                $exeDigest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($content)).ToLowerInvariant()
            } finally { $content.Dispose() }
            if ($exeDigest -ne (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash) {
                throw 'The archive does not contain the reviewed executable.'
            }
            $payload = 'ctspaces-update-v1', $version, $zip.Length, $zipDigest, $entry.Length, $exeDigest -join ':'
            $bytes = [Text.Encoding]::ASCII.GetBytes($payload)
            $signature = $signer.SignData($bytes,$sha256,$format)
            if (!$signer.VerifyData($bytes,$signature,$sha256,$format)) { throw 'Release signature verification failed.' }
            '<!-- ' + $payload + ':' + [Convert]::ToHexString($signature).ToLowerInvariant() + ' -->'
        } finally { $reader.Dispose() }
    } finally { $zip.Dispose() }
} finally { $signer.Dispose() }
