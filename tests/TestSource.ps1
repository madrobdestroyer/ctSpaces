# Read the version of the tree actually built, including frozen test trees.
function Get-TestSourceVersion {
    param([Parameter(Mandatory)][string]$SourceRoot)
    $header = [IO.File]::ReadAllText((Join-Path $SourceRoot 'version.h'))
    $versions = foreach ($name in 'NUMBER', 'TEXT', 'WTEXT') {
        $lines = [regex]::Matches($header, "(?m)^[ \t]*#define[ \t]+CTSPACES_VERSION_$name[ \t]+([^\r\n]+)")
        if ($lines.Count -ne 1) { throw "Expected one CTSPACES_VERSION_$name definition." }
        $literal = $lines[0].Groups[1].Value.Trim()
        if ($name -eq 'NUMBER') {
            if ($literal -cnotmatch '^[0-9]+(?:\s*,\s*[0-9]+){3}$') { throw 'Invalid numeric version.' }
            $literal -replace '\s*,\s*', '.'
        } else {
            $prefix = if ($name -eq 'WTEXT') { 'L' } else { '' }
            if ($literal -cnotmatch ('^' + $prefix + '"([0-9]+(?:\.[0-9]+){3})"$')) { throw 'Invalid version string.' }
            $Matches[1]
        }
    }
    if (@($versions | Sort-Object -Unique).Count -ne 1) { throw 'Inconsistent version.h definitions.' }
    foreach ($part in $versions[0].Split('.')) {
        if ($part.Length -gt 5 -or [int]$part -gt 65535) { throw 'Version component out of range.' }
    }
    return $versions[0]
}

# Choose up to two logical processors from the mask inherited by this process.
function Get-TestProcessorMask {
    param([Parameter(Mandatory)][long]$AllowedMask)
    $selected = 0L
    $count = 0
    for ($bit = [IntPtr]::Size * 8 - 1; $bit -ge 0 -and $count -lt 2; --$bit) {
        $flag = 1L -shl $bit
        if ($AllowedMask -band $flag) {
            $selected = $selected -bor $flag
            ++$count
        }
    }
    if (!$count) { throw 'No permitted logical processor is available.' }
    return $selected
}
