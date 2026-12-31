#requires -Version 7.2
# Tests only scratch builds and independently generated keys. No live releases.
[CmdletBinding()]
param(
    [string]$TestProgram,
    [string]$FixtureBase
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if (!$TestProgram) { $TestProgram = Join-Path $root 'build\tests\UpdateService\x64\Release\UpdateServiceTests.exe' }
if (!$FixtureBase) { $FixtureBase = Join-Path $root 'build\tests' }
$TestProgram = [IO.Path]::GetFullPath($TestProgram)
$FixtureBase = [IO.Path]::GetFullPath($FixtureBase)

function Assert-FixturePath([string]$Path) {
    if (!$Path.StartsWith($root + '\build\', [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Use a test path under the project build folder.'
    }
    $p = $Path
    while ($p) {
        $i = Get-Item -LiteralPath $p -Force
        if (($i.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $i.LinkType) { throw 'Unexpected link.' }
        $p = [IO.Path]::GetDirectoryName($p)
    }
}
Assert-FixturePath $TestProgram
Assert-FixturePath $FixtureBase
if ([IO.Path]::GetFileName($TestProgram) -cne 'UpdateServiceTests.exe') { throw 'Unexpected test program.' }
$test = Join-Path $FixtureBase ('update-test-' + [Guid]::NewGuid().ToString('N'))
if (Test-Path -LiteralPath $test) { throw 'Expected a new test directory.' }
$created = [Collections.Generic.List[string]]::new()
function Make-Folder([string]$At) {
    if (!(Test-Path -LiteralPath $At)) {
        Make-Folder ([IO.Path]::GetDirectoryName($At))
        [void][IO.Directory]::CreateDirectory($At)
        $created.Add($At)
    }
}
function File-InTest([string]$Relative) {
    $path = Join-Path $test $Relative
    $created.Add($path)
    return $path
}
function Must-Reject([scriptblock]$Action) {
    $failed = $false
    try { & $Action | Out-Null } catch { $failed = $true }
    if (!$failed) { throw 'Expected operation to fail.' }
}
# This local prompt is visible only to the isolated scripts copied below.
$testPass = [guid]::NewGuid().ToString('N')
function Read-Host([string]$Prompt, [switch]$AsSecureString) {
    if (!$AsSecureString) { throw 'Transfer must use a hidden prompt.' }
    ConvertTo-SecureString $testPass -AsPlainText -Force
}
try {
    Make-Folder "$test\tools"
    Make-Folder "$test\dist\x64\Release"
    Make-Folder "$test\moved\tools"
    $sign = File-InTest 'tools\New-UpdateSignature.ps1'
    $moved = File-InTest 'moved\tools\New-UpdateSignature.ps1'
    [IO.File]::Copy("$root\tools\New-UpdateSignature.ps1",$sign)
    [IO.File]::Copy($sign,$moved)
    $pack = File-InTest 'tools\New-ReleasePackages.ps1'
    [IO.File]::Copy("$root\tools\New-ReleasePackages.ps1",$pack)
    [IO.File]::Copy("$root\version.h",(File-InTest 'version.h'))
    [IO.File]::Copy($TestProgram,(File-InTest 'dist\x64\Release\ctSpaces.exe'))
    foreach ($prefix in '', 'moved\') {
        [void](File-InTest ($prefix + '.ctspaces-private'))
        [void](File-InTest ($prefix + '.ctspaces-private\update-signing.dpapi'))
        [void](File-InTest ($prefix + 'UpdateTrust.h'))
        [void](File-InTest ($prefix + 'ctSpaces-release-key.p8'))
    }
    & $sign -Initialize | Out-Null
    & $sign -CheckKey | Out-Null
    Must-Reject { & $sign -Initialize }
    & $sign -ExportForMove | Out-Null
    & $sign -VerifyMove | Out-Null
    Must-Reject { & $sign -ExportForMove }
    [IO.File]::Copy("$test\ctSpaces-release-key.p8","$test\moved\ctSpaces-release-key.p8")
    [IO.File]::Copy("$test\UpdateTrust.h","$test\moved\UpdateTrust.h")
    $saved = $testPass
    $testPass = [guid]::NewGuid().ToString('N')
    Must-Reject { & $moved -ImportForMove }
    $testPass = $saved
    if (Test-Path -LiteralPath "$test\moved\.ctspaces-private") { throw 'Invalid password wrote a key.' }
    $originalHeader = [IO.File]::ReadAllText("$test\UpdateTrust.h")
    [IO.File]::WriteAllText("$test\moved\UpdateTrust.h",($originalHeader -creplace '[0-9A-F]{128}',('0' * 128)))
    Must-Reject { & $moved -ImportForMove }
    [IO.File]::WriteAllText("$test\moved\UpdateTrust.h",$originalHeader)
    & $moved -ImportForMove | Out-Null
    & $moved -CheckKey | Out-Null
    Must-Reject { & $moved -ImportForMove }
    'PASS transfer to a second build folder, rejection of wrong password, wrong identity and key overwrite'
    $key = [regex]::Match($originalHeader,'SigningPoint\[\] = "([0-9A-F]{128})";').Groups[1].Value
    [IO.File]::WriteAllText((File-InTest 'test-point.txt'),$key)
    $ver = [Diagnostics.FileVersionInfo]::GetVersionInfo($TestProgram).FileVersion
    [void](File-InTest "dist\x64\Release\ctSpaces$ver.zip")
    $verified = & $pack -SignUpdate
    if (!$verified.Verified -or !$verified.UpdateMarker) { throw 'No release marker.' }
    $asset = Get-Item -LiteralPath $verified.Archive
    [IO.File]::Copy($asset.FullName,(File-InTest 'package.zip'))
    $metadata = [ordered]@{
        draft = $false
        prerelease = $false
        tag_name = "v$ver"
        body = 'Release notes' + [char]10 + $verified.UpdateMarker
        assets = @([ordered]@{
            state = 'uploaded'
            size = $asset.Length
            name = $asset.Name
            digest = 'sha256:' + $verified.ArchiveSHA256.ToLowerInvariant()
            browser_download_url = "https://github.com/madrobdestroyer/ctSpaces/releases/download/v$ver/$($asset.Name)"
        })
    }
    [IO.File]::WriteAllText((File-InTest 'release.json'),($metadata | ConvertTo-Json -Compress -Depth 5))
    & $TestProgram $test
    if ($LASTEXITCODE) { throw 'Update tests failed.' }
} finally {
    # Only files recorded for this run, checked and removed in reverse order.
    $manifest = @(foreach ($path in $created) {
        if (Test-Path -LiteralPath $path) {
            if ($path -ne $test -and !$path.StartsWith($test + '\',[StringComparison]::Ordinal)) { throw 'Unsafe path.' }
            Assert-FixturePath $path
            $entry = Get-Item -LiteralPath $path -Force
            $digest = if (!$entry.PSIsContainer) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash }
            [pscustomobject]@{ Path = $path; Directory = $entry.PSIsContainer; Digest = $digest }
        }
    })
    [Array]::Reverse($manifest)
    foreach ($item in $manifest) {
        Assert-FixturePath $item.Path
        if ($item.Directory) { [IO.Directory]::Delete($item.Path,$false) }
        elseif ($item.Digest -ceq (Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash) {
            [IO.File]::Delete($item.Path)
        } else { throw 'Unexpected change to test file.' }
    }
}
