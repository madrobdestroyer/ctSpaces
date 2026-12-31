#requires -Version 7.0
param(
    [Parameter(Mandatory)][string]$ArtifactDirectory,
    [ValidateSet('Before','After')][string]$Proof = 'After'
)

$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$output = [IO.Path]::GetFullPath($ArtifactDirectory)
$buildPrefix = (Join-Path $root 'build') + [IO.Path]::DirectorySeparatorChar
if (-not $output.StartsWith($buildPrefix, [StringComparison]::OrdinalIgnoreCase) -or
    (Test-Path -LiteralPath $output)) {
    throw 'The test needs a fresh artifact directory under the workspace build folder.'
}
$parent = Split-Path -LiteralPath $output
while ($parent) {
    $item = Get-Item -LiteralPath $parent -Force
    if (-not $item.PSIsContainer -or $item.LinkType -or
        ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'Linked or non-directory artifact parents are not allowed.'
    }
    $parent = Split-Path -LiteralPath $parent
}
[IO.Directory]::CreateDirectory($output) | Out-Null

function Invoke-Hidden([string]$Exe, [string[]]$Arguments, [string]$Log, [int]$Timeout) {
    $launch = [Diagnostics.ProcessStartInfo]::new($Exe)
    $launch.WorkingDirectory = $root
    $launch.UseShellExecute = $false
    $launch.CreateNoWindow = $true
    $launch.RedirectStandardOutput = $true
    $launch.RedirectStandardError = $true
    foreach ($argument in $Arguments) { $launch.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::Start($launch)
    try {
        try {
            if (-not $process.HasExited) { $process.PriorityClass = 'BelowNormal' }
        } catch [InvalidOperationException] {
            if (-not $process.HasExited) { throw }
        }
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit($Timeout)) {
            $process.Kill($true)
            throw "Background test timed out: $Exe"
        }
        [IO.File]::WriteAllText($Log, $stdout.Result + $stderr.Result)
        $record = [pscustomobject]@{
            Exe = $Exe; ExeSha256 = (Get-FileHash -LiteralPath $Exe).Hash
            Arguments = $Arguments; Pid = $process.Id; ExitCode = $process.ExitCode
            CreateNoWindow = $true; Priority = 'BelowNormal'; Log = $Log
            LogSha256 = (Get-FileHash -LiteralPath $Log).Hash
        }
        $record | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$Log.json"
        if ($process.ExitCode -ne 0) { throw "Background test failed. See $Log" }
        $record
    } finally { $process.Dispose() }
}

$project = Join-Path $PSScriptRoot 'BackupDestinationPermissionsTests.vcxproj'
$inputs = @(
    $project
    (Join-Path $PSScriptRoot 'BackupDestinationPermissionsTests.cpp')
    (Join-Path $PSScriptRoot 'BackupRestoreRoundXCases.inl')
    (Join-Path $PSScriptRoot 'BackupRestoreRoundYCases.inl')
    (Join-Path $PSScriptRoot 'BackupRestoreRoundZCases.inl')
    (Join-Path $PSScriptRoot 'BackupRestoreEdgeCases.inl')
    (Join-Path $PSScriptRoot 'NotebookBackupWorkflows.inl')
    (Join-Path $PSScriptRoot 'PairedClientRestore.inl')
    (Join-Path $PSScriptRoot 'RestoreChainCases.inl')
    (Join-Path $root 'ClientNotes.h')
    (Join-Path $root 'FirefoxPreferences.h')
    (Join-Path $root 'ConfigPersistence.h')
    (Join-Path $root 'NotesMarkdown.h')
    (Join-Path $root 'WebAddress.h')
    (Join-Path $root 'RestoreIoPath.h')
    foreach ($name in 'BackupEngine.cpp', 'BackupEngine.h', 'InProc7z.cpp', 'InProc7z.h', 'version.h', 'dist/x64/Release/7zip.lib') {
        Join-Path $root $name
    }
)
$frozen = @(Get-FileHash -LiteralPath $inputs | Sort-Object Path)
$bin = (Join-Path $output 'bin') + '\'
$obj = (Join-Path $output 'obj') + '\'
$msbuild = 'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\MSBuild\Current\Bin\MSBuild.exe'
$buildArgs = @($project, '/m:1', '/nodeReuse:false', '/p:Configuration=Release',
    '/p:Platform=x64', '/p:BuildProjectReferences=false', "/p:OutDir=$bin", "/p:IntDir=$obj", '/v:minimal')
$build = Invoke-Hidden $msbuild $buildArgs (Join-Path $output 'build.log') 300000
$binary = Join-Path $bin 'BackupDestinationPermissionsTests.exe'
$nativeArgs = @(('--' + $Proof.ToLowerInvariant()), (Join-Path $output 'fixture'))
$native = Invoke-Hidden $binary $nativeArgs (Join-Path $output 'native.log') 90000
foreach ($item in $frozen) {
    if ((Get-FileHash -LiteralPath $item.Path).Hash -ne $item.Hash) {
        throw "Input changed while running the backup permissions check: $($item.Path)"
    }
}
$result = Get-Content -LiteralPath $native.Log -Raw
$expected = if ($Proof -eq 'Before') {1} else {0}
foreach ($scenario in 'folder', 'existing-file') {
    if ($result -notmatch "BACKUP_PERMISSION $scenario preflightAccepted=$expected") {
        throw "The test did not produce its expected outcome: $scenario."
    }
}
$summary = [regex]::Match($result, 'Backup destination permissions: (\d+) checks; 2 private cases; 0 failures\.')
if (-not $summary.Success) { throw 'The native backup permissions checks did not complete.' }
[ordered]@{
    Status = 'Passed'; Proof = $Proof; Checks = [int]$summary.Groups[1].Value; Cases = 2
    Inputs = $frozen; Build = $build; Native = $native
} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $output 'result.json')
$summary.Value
