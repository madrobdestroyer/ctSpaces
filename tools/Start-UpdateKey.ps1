#requires -Version 5.1
# Start the maintenance tool from Explorer without using a copy of pwsh.exe
# found in the project or a writable current directory.
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidateSet('ExportForMove','VerifyMove','ImportForMove','CheckKey')]
    [string]$Mode
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$programs = [Environment]::GetFolderPath('ProgramFiles')
$candidates = @((Join-Path $programs 'PowerShell\7\pwsh.exe'))
if (Get-Command Get-AppxPackage -ErrorAction SilentlyContinue) {
    # A managed workstation can have PowerShell only in a registered package.
    foreach ($pattern in 'Microsoft.PowerShell*','*PrimaryRuntime.*') {
        $packages = @(Get-AppxPackage -Name $pattern -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending)
        foreach ($package in $packages) {
            if (!$package.InstallLocation) { continue }
            foreach ($relative in 'pwsh.exe','dependencies\native\powershell\pwsh.exe') {
                $candidates += Join-Path $package.InstallLocation $relative
            }
        }
    }
}
foreach ($file in $candidates) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { continue }
    $info = [Diagnostics.FileVersionInfo]::GetVersionInfo($file)
    if ($info.FileMajorPart -lt 7 -or ($info.FileMajorPart -eq 7 -and $info.FileMinorPart -lt 2)) { continue }
    $signed = Get-AuthenticodeSignature -LiteralPath $file
    if ($signed.Status -ne 'Valid' -or !$signed.SignerCertificate -or
        $signed.SignerCertificate.GetNameInfo('SimpleName',$false) -cne 'Microsoft Corporation') { continue }
    & $file -NoLogo -NoProfile -File (Join-Path $PSScriptRoot 'New-UpdateSignature.ps1') ('-' + $Mode)
    exit $LASTEXITCODE
}
throw 'Install Microsoft PowerShell 7.2 or newer, then open UpdateKey.cmd again.'
