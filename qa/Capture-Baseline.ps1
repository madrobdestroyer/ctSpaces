param([Parameter(Mandatory)][string]$ArtifactDirectory,
      [string]$Manifest='',
      [switch]$RefreshQaInputs)
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'Retention.psm1') -Force
$workspace = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if (!$Manifest) { $Manifest = Get-RetentionManifestPath $workspace }
$retention = Read-Retention ([IO.Path]::GetFullPath($Manifest)) $workspace
New-RetentionBaseline $retention ([IO.Path]::GetFullPath($ArtifactDirectory)) -RefreshQaInputs:$RefreshQaInputs |
    ConvertTo-Json -Depth 8
