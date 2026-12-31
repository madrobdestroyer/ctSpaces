param(
    [string]$ExePath = '',
    [switch]$SourceOnly
)

$ErrorActionPreference = 'Stop'
if (!$SourceOnly) { $ExePath = & (Join-Path $PSScriptRoot '..\qa\Resolve-Executable.ps1') -ExePath $ExePath }
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$archivePath = Join-Path $projectRoot 'Default.7z'
$versionHeaderPath = Join-Path $projectRoot 'version.h'
$sevenZipVersionHeaderPath = Join-Path $projectRoot '3p\7zip\C\7zVersion.h'
$sourcePath = Join-Path $projectRoot 'ctSpaces.cpp'
$browserTitleHeaderPath = Join-Path $projectRoot 'BrowserTitle.h'
$configPersistenceSourcePath = Join-Path $projectRoot 'ConfigPersistence.cpp'
$configPersistenceHeaderPath = Join-Path $projectRoot 'ConfigPersistence.h'
$clientDeletionSafetyPath = Join-Path $projectRoot 'ClientDeletionSafety.h'
$backupEnginePath = Join-Path $projectRoot 'BackupEngine.cpp'
$backupEngineHeaderPath = Join-Path $projectRoot 'BackupEngine.h'
$siblingStageNameHeaderPath = Join-Path $projectRoot 'SiblingStageName.h'
$progressUiPath = Join-Path $projectRoot 'ProgressUI.cpp'
$inProcHeaderPath = Join-Path $projectRoot 'InProc7z.h'
$inProcSourcePath = Join-Path $projectRoot 'InProc7z.cpp'
$resourceHeaderPath = Join-Path $projectRoot 'Resource.h'
$resourcePath = Join-Path $projectRoot 'ctSpaces.rc'
$appProjectPath = Join-Path $projectRoot 'ctSpaces.vcxproj'
$directorySanitizerPath =
    Join-Path $projectRoot 'tools\Sanitize-DefaultProfileDirectory.ps1'
$archiveSanitizerPath = Join-Path $projectRoot 'tools\Sanitize-DefaultProfile.ps1'
$defaultSanitizerQaPath =
    Join-Path $projectRoot 'tests\Test-DefaultProfileSanitizer.ps1'
$archiveSanitizerQaPath =
    Join-Path $projectRoot 'tests\Test-DefaultProfileArchiveSanitizer.ps1'
$sevenZipProjectPath = Join-Path $projectRoot '7zip\Format7z.vcxproj'
$autoFetchQaPath = Join-Path $projectRoot 'tests\Test-AutoFetchDialogLayout.ps1'
$liveIconQaPath = Join-Path $projectRoot 'tests\Test-LiveIconRefresh.ps1'
$workflowFeaturesQaPath =
    Join-Path $projectRoot 'tests\Test-WorkflowFeatures.ps1'
$expectedSevenZipVersion = '26.02'
$failures = [System.Collections.Generic.List[string]]::new()

function Assert-ReleaseCheck {
    param(
        [bool]$Condition,
        [string]$Message
    )

    if (-not $Condition) {
        $failures.Add($Message)
    }
}

$updateHeader = [IO.File]::ReadAllText((Join-Path $projectRoot 'UpdateTrust.h'))
$updatePoint = [regex]::Match($updateHeader,'SigningPoint\[\] = "([0-9A-F]{128})";')
Assert-ReleaseCheck $updatePoint.Success 'No update verification key found.'
if (!$SourceOnly -and $updatePoint.Success) {
    $applicationBytes = [IO.File]::ReadAllBytes($ExePath)
    $imageText = [Text.Encoding]::ASCII.GetString($applicationBytes)
    Assert-ReleaseCheck ($imageText.Contains($updatePoint.Groups[1].Value)) 'The EXE does not contain the release verification key from UpdateTrust.h.'
    Assert-ReleaseCheck ($imageText.Contains('ctspaces-update-v1:') -and $imageText.Contains('BCryptVerifySignature')) 'The EXE is missing update verification support.'
    $symbols = [regex]::Matches($imageText, '(?is)RSDS.{20}(?<file>[^\x00]{1,1024}\.pdb)\x00')
    Assert-ReleaseCheck ($symbols.Count -eq 1 -and $symbols[0].Groups['file'].Value -ieq 'ctSpaces.pdb') 'The EXE must identify only ctSpaces.pdb without a local symbol path.'
    $applicationBytes = $imageText = $null
}

$versionHeader = Get-Content -Raw -LiteralPath $versionHeaderPath
$versionMatch = [regex]::Match(
    $versionHeader,
    '#define\s+CTSPACES_VERSION_TEXT\s+"(?<version>\d+\.\d+\.\d+\.\d+)"'
)
Assert-ReleaseCheck $versionMatch.Success 'version.h does not define CTSPACES_VERSION_TEXT.'
$expectedVersion = if ($versionMatch.Success) { $versionMatch.Groups['version'].Value } else { '' }
$displayVersionMatch = [regex]::Match(
    $versionHeader,
    '#define\s+CTSPACES_DISPLAY_VERSION_TEXT\s+"(?<version>\d+\.\d+)"'
)
Assert-ReleaseCheck $displayVersionMatch.Success 'version.h does not define CTSPACES_DISPLAY_VERSION_TEXT.'
if ($versionMatch.Success -and $displayVersionMatch.Success) {
    $expectedShortVersion = ($expectedVersion -split '\.')[0..1] -join '.'
    Assert-ReleaseCheck ($displayVersionMatch.Groups['version'].Value -eq $expectedShortVersion) 'The display version does not match the Windows major/minor version.'
}

Assert-ReleaseCheck (Test-Path -LiteralPath $sevenZipVersionHeaderPath -PathType Leaf) 'The bundled 7-Zip version header is missing.'
if (Test-Path -LiteralPath $sevenZipVersionHeaderPath -PathType Leaf) {
    $sevenZipVersionHeader = Get-Content -Raw -LiteralPath $sevenZipVersionHeaderPath
    $sevenZipVersionMatch = [regex]::Match(
        $sevenZipVersionHeader,
        '#define\s+MY_VERSION_NUMBERS\s+"(?<version>\d+\.\d+)"'
    )
    Assert-ReleaseCheck $sevenZipVersionMatch.Success 'The bundled 7-Zip version could not be determined.'
    if ($sevenZipVersionMatch.Success) {
        Assert-ReleaseCheck ($sevenZipVersionMatch.Groups['version'].Value -eq $expectedSevenZipVersion) "Bundled 7-Zip is '$($sevenZipVersionMatch.Groups['version'].Value)', expected '$expectedSevenZipVersion'."
    }
}

$source = Get-Content -Raw -LiteralPath $sourcePath
$browserTitleHeader = Get-Content -Raw -LiteralPath $browserTitleHeaderPath
$workflowFeaturesQa = Get-Content -Raw -LiteralPath $workflowFeaturesQaPath
$configPersistenceSource =
    Get-Content -Raw -LiteralPath $configPersistenceSourcePath
$configPersistenceHeader =
    Get-Content -Raw -LiteralPath $configPersistenceHeaderPath
$clientDeletionSafety = Get-Content -Raw -LiteralPath $clientDeletionSafetyPath
$prepareUnicodeIniStageBodyMatch = [regex]::Match(
    $configPersistenceSource,
    'bool\s+PrepareUnicodeIniStage\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nbool\s+IsSafeExistingDirectory'
)
$mutateIniFileBodyMatch = [regex]::Match(
    $configPersistenceSource,
    'static\s+bool\s+MutateFileAtomically\([^;{}]*\bcreationAnchors\s*=\s*\{\}\s*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nbool\s+MutateIniFileAtomically'
)
$backupEngineHeader =
    Get-Content -Raw -LiteralPath $backupEngineHeaderPath
$siblingStageNameHeader =
    Get-Content -Raw -LiteralPath $siblingStageNameHeaderPath
$closeAllBodyMatch = [regex]::Match(
    $source,
    'void\s+RequestCloseAllProfiles\(\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstd::wstring\s+GetExeVersion'
)
$sessionShutdownBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+RequestSessionShutdown\(DWORD\s+pid\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+CloseSessionTab'
)
$launchProfileBodyMatch = [regex]::Match(
    $source,
    'DWORD\s+LaunchProfile\([^)]*BrowserKind\s+&browser,[^)]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nvoid\s+UpdateClientsComboBox'
)
$startBrowserBodyMatch = [regex]::Match(
    $source,
    'static\s+DWORD\s+StartBrowserProcess\(BrowserKind\s+browser,[\s\S]*?\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+RemoveProfileDirectoryAndVerify'
)
$startupPreferenceBodyMatch = [regex]::Match(
    $source,
    'bool\s+SetBrowserStartupPreference\(const\s+fs::path\s+&profilePath,\s*bool\s+restoreTabs,\s*std::wstring\s*\*errorDetails\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nbool\s+ClearBrowserStartupState'
)
$deleteClientBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+DeleteEntireClient\([\s\S]*?\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nvoid\s+GuiProfDel'
)
$saveRestoreTabsBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+SaveRestoreTabsPreferences\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+SaveRestoreTabsPreference'
)
$saveRestoreTabsPreferenceBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+SaveRestoreTabsPreference\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+PruneRestoreTabsPreferences'
)
$vacuumBodyMatch = [regex]::Match(
    $source,
    'void\s+GuiProfVacuum\(\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+RetireCachedIcons'
)
$exportAllBodyMatch = [regex]::Match(
    $source,
    'void\s+GuiProfExportAll\(\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nvoid\s+GuiProfRestoreAll'
)
$restoreAllBodyMatch = [regex]::Match(
    $source,
    'void\s+GuiProfRestoreAll\(\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nvoid\s+GuiOpenTmp'
)
$browserProcessProbeBodyMatch = [regex]::Match(
    $source,
    'static\s+ProfileUseState\s+ProbeBrowserProcessesAgainstProfiles\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+ProfileUseState\s+ProbeExactBrowserProfileInUse'
)
$exactProfileProbeBodyMatch = [regex]::Match(
    $source,
    'static\s+ProfileUseState\s+ProbeExactBrowserProfileInUse\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+ProfileUseState\s+ProbeClientProfilesInUse'
)
$clientProfilesProbeBodyMatch = [regex]::Match(
    $source,
    'static\s+ProfileUseState\s+ProbeClientProfilesInUse\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+ProfileUseState\s+ProbeAnySitesProfileInUse'
)
$anySitesProbeBodyMatch = [regex]::Match(
    $source,
    'static\s+ProfileUseState\s+ProbeAnySitesProfileInUse\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+IsValidWebUrl'
)
$resolveStandardProfileBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+ResolveStandardBrowserProfile\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nDWORD\s+LaunchProfile'
)
$renameClientBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+RenameClientProfile\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+GuiRenameClient'
)
$shortcutSignatureComparisonBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+SameSafeRegularFileSignature\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}'
)
$siblingStageHelperBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+TryMakeUniqueSiblingStagePath\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+RemoveSafeStagingFile'
)
$stagedDirectoryMoveBodyMatch = [regex]::Match(
    $source,
    'static\s+StagedDirectoryMoveOutcome\s+MoveDirectoryThroughUniqueSibling\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+RenameClientProfile'
)
$archiveClientBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+ArchiveClientProfile\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+GuiArchiveClient'
)
$restoreArchivedClientBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+RestoreArchivedClient\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+ShowArchivedClientsMenu'
)
$clientPreferenceDeltaBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+SaveClientPreferenceDelta\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+std::wstring\s+MakeClientBrowserPreferenceKey'
)
$copyInstalledBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+CopyFileWithRetry\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+CopyCurrentBuildToInstalled'
)
$installedExeValidationBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+ValidateInstalledExecutablePath\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+ValidateInstallCopyPaths'
)
$installCopyPathsBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+ValidateInstallCopyPaths\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+TryMakeUniqueSiblingStagePath'
)
$launchInstalledBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+LaunchInstalledVersion\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+IsManagedApplicationShortcut'
)
$genericShortcutBodyMatch = [regex]::Match(
    $source,
    'bool\s+CreateShortcut\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nenum\s+class\s+AutorunValueState'
)
$managedApplicationShortcutBodyMatch = [regex]::Match(
    $source,
    'static\s+ManagedApplicationShortcutState\s+InspectManagedApplicationShortcut\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+IsManagedApplicationShortcut'
)
$setWindowAppIdBodyMatch = [regex]::Match(
    $source,
    'bool\s+SetWindowAppId\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+ApplyWindowIcons'
)
$queryAutorunBodyMatch = [regex]::Match(
    $source,
    'static\s+AutorunValueState\s+QueryAutorunValue\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+AutorunValueState\s+InspectAutorunValue'
)
$configureAutorunBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+ConfigureAutorun\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nbool\s+doInstall'
)
$clientShortcutBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+CreateClientDesktopShortcut\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstruct\s+ClientLaunchRequest'
)
$managedClientShortcutVerifierBodyMatch = [regex]::Match(
    $source,
    'static\s+bool\s+IsManagedClientDesktopShortcut\([^;{}]*\)\s*noexcept\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+IsManagedClientDesktopShortcutForClient'
)
$settingsShortcutCommandBodyMatch = [regex]::Match(
    $source,
    'else\s+if\s*\(wmId\s*==\s*IDM_CTX_CREATE_SHORTCUT\)\s*\{(?<body>[\s\S]*?)\r?\n\s*\}\s*else\s+if\s*\(wmId\s*==\s*IDM_CTX_EDIT_DEFAULT_PROFILE\)'
)
$sessionTabTextBodyMatch = [regex]::Match(
    $source,
    'static\s+std::wstring\s+GetSessionTabText\(int\s+iTab\)\s*\{(?<body>[\s\S]*?)\r?\n\}'
)
$clientWindowCallbackBodyMatch = [regex]::Match(
    $source,
    'static\s+BOOL\s+CALLBACK\s+EnumClientWindowsCallback\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+std::vector<HWND>\s+FindClientWindows'
)
$openClientFolderBodyMatch = [regex]::Match(
    $source,
    'static\s+void\s+OpenSelectedClientFolder\(\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+UpdateIconPreviewForSelection'
)
$managerSource = Get-Content -Raw -LiteralPath (Join-Path $projectRoot 'ClientManagerUi.inl')
$managerActionMatch = [regex]::Match(
    $managerSource,
    'struct\s+ActionMenu\s*\{(?<menu>[\s\S]+?)static\s+bool\s+SameFolder\((?<ident>[\s\S]+?)static\s+void\s+Actions\((?<actions>[\s\S]+?)\r?\n\}'
)
$clearClientIconCacheBodyMatch = [regex]::Match(
    $source,
    'static\s+void\s+ClearClientIconCache\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+fs::path\s+MakeClientIconWorkPath'
)
$toggleRestoreTabsBodyMatch = [regex]::Match(
    $source,
    'static\s+void\s+ToggleRestoreTabsForSelectedClient\(\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+UpdatePinButtonState'
)
$togglePinBodyMatch = [regex]::Match(
    $source,
    'static\s+void\s+ToggleSelectedClientPin\(\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+bool\s+SelectPinnedClient'
)
$finishPinnedDragBodyMatch = [regex]::Match(
    $source,
    'static\s+void\s+FinishPinnedDragPersistence\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n\r?\nstatic\s+void\s+MovePinnedClientForDrag'
)
$qaReorderPinnedBodyMatch = [regex]::Match(
    $source,
    'case\s+WM_APP_QA_REORDER_PINNED:\s*\{(?<body>[\s\S]*?)\r?\n\s*\}\r?\n\s*case\s+WM_APP_QA_RESTORE_ARCHIVED:'
)
$backupEngine = Get-Content -Raw -LiteralPath $backupEnginePath
$progressUi = Get-Content -Raw -LiteralPath $progressUiPath
$inProcHeader = Get-Content -Raw -LiteralPath $inProcHeaderPath
$inProcSource = Get-Content -Raw -LiteralPath $inProcSourcePath
$resourceHeader = Get-Content -Raw -LiteralPath $resourceHeaderPath
$resources = Get-Content -Raw -LiteralPath $resourcePath
$appProjectText = Get-Content -Raw -LiteralPath $appProjectPath
$appProject = [xml]$appProjectText
$sevenZipProject = [xml](Get-Content -Raw -LiteralPath $sevenZipProjectPath)
$directorySanitizer = Get-Content -Raw -LiteralPath $directorySanitizerPath
$archiveSanitizer = Get-Content -Raw -LiteralPath $archiveSanitizerPath
$defaultSanitizerQa = Get-Content -Raw -LiteralPath $defaultSanitizerQaPath
$archiveSanitizerQa = Get-Content -Raw -LiteralPath $archiveSanitizerQaPath
$appReleaseX64 = @(
    $appProject.Project.ItemDefinitionGroup |
        Where-Object { $_.Condition -match 'Release\|x64' }
) | Select-Object -First 1
$sevenZipReleaseX64 = @(
    $sevenZipProject.Project.ItemDefinitionGroup |
        Where-Object { $_.Condition -match 'Release\|x64' }
) | Select-Object -First 1
$autoFetchQa = Get-Content -Raw -LiteralPath $autoFetchQaPath
$liveIconQa = Get-Content -Raw -LiteralPath $liveIconQaPath
Assert-ReleaseCheck ($source -match 'APP_VERSION\s*=\s*CTSPACES_DISPLAY_VERSION_WTEXT') 'ctSpaces.cpp is not using the shared display-version macro.'
Assert-ReleaseCheck ($resources -match 'FILEVERSION\s+CTSPACES_VERSION_NUMBER') 'ctSpaces.rc FILEVERSION is not using the shared version macro.'
Assert-ReleaseCheck ($resources -match 'PRODUCTVERSION\s+CTSPACES_VERSION_NUMBER') 'ctSpaces.rc PRODUCTVERSION is not using the shared version macro.'
Assert-ReleaseCheck ($resourceHeader -match '#define\s+IDR_DEFAULT_PROFILE_SANITIZER\s+131') 'The embedded Default-profile sanitizer resource ID is missing.'
Assert-ReleaseCheck ($resourceHeader -match '#define\s+_APS_NEXT_RESOURCE_VALUE\s+13[2-9]') 'The next resource ID does not advance past the embedded sanitizer.'
Assert-ReleaseCheck ($resources -match 'IDR_DEFAULT_PROFILE_SANITIZER\s+BINARY\s+"tools\\\\Sanitize-DefaultProfileDirectory\.ps1"') 'ctSpaces.rc does not embed the shared Default-profile sanitizer.'
Assert-ReleaseCheck ($appProjectText -match '<None\s+Include="tools\\Sanitize-DefaultProfileDirectory\.ps1"\s*/>') 'The shared Default-profile sanitizer is missing from the project.'
Assert-ReleaseCheck (Test-Path -LiteralPath $defaultSanitizerQaPath -PathType Leaf) 'The focused Default-profile sanitizer QA script is missing.'
Assert-ReleaseCheck (Test-Path -LiteralPath $archiveSanitizerQaPath -PathType Leaf) 'The focused Default-profile archive-wrapper QA script is missing.'
Assert-ReleaseCheck ($source -match 'DEFAULT_TEMPLATE_REVISION\s*=\s*4') 'The corrected sanitized starter migration revision is not 4.'
Assert-ReleaseCheck ($source -notmatch 'RestoreDefaultFaviconsIfMissing|_FaviconRepair') 'Legacy starter Favicons injection remains reachable.'
Assert-ReleaseCheck ($source -match 'IDR_DEFAULT_PROFILE_SANITIZER[\s\S]*?WindowsPowerShell[\s\S]*?RunHiddenCommandAndWait[\s\S]*?_7zInspect7z[\s\S]*?_7zTest7z') 'Runtime Default saving does not use the embedded bounded sanitizer and archive validation path.'
Assert-ReleaseCheck ($source -match 'ValidateSanitizedDefaultProfileTree\(sanitizedRoot') 'Runtime Default saving does not exact-validate the sanitized filesystem before compression.'
Assert-ReleaseCheck ($source -notmatch 'aKeepDefault|CleanupProfile\s*\(') 'The removed cleanup-in-place Default allowlist remains in source.'
Assert-ReleaseCheck ($source -match 'isTemp\s*\|\|\s*isDefault[\s\S]*?RemoveTransientProfileIfIdleAndVerify\(profilePath') 'Disposable Default editor state is not exact-probed, removed, and verified before extraction.'
Assert-ReleaseCheck ($source -match 'RemoveTransientProfileIfIdleAndVerify\(profilePath,\s*profileCleanupDetails,\s*directory\)[\s\S]*?if\s*\(saved\s*&&\s*profileRemoved\)') 'Raw Default editor data is not removed and verified with its original directory identity after every save outcome.'
Assert-ReleaseCheck ($source -match 'L"-Sanitized-Default"[\s\S]*?L"\.7z"' -and $source -match 'rename->ReplaceIfExists\s*=\s*FALSE' -and $source -match 'CopyDefaultRecoveryArchive\(stagedArchive,\s*backupDir,\s*errorDetails\)') 'Default recovery copies must be labeled as sanitized and published without replacing history.'
Assert-ReleaseCheck ($source -notmatch 'Default-before-template|backupPath\s*=\s*backupDir\s*/\s*\(GetBackupTimestamp\(\)\s*\+\s*L"-Default\.7z"') 'A pre-sanitization Default archive can still be copied into _DefBak.'
Assert-ReleaseCheck ($directorySanitizer -match 'Copy-LockedRegularFile\s+-Source\s+\$sourceBookmarks[\s\S]*?-MaximumBytes\s+\$maximumBookmarksBytes') 'Bookmarks is not required, bounded, and lock-copied.'
Assert-ReleaseCheck ($directorySanitizer -match 'Copy-LockedRegularFile\s+-Source\s+\$sourceFavicons[\s\S]*?Sanitize-FaviconsDatabase') 'Required Favicons is not sanitized from a locked copy.'
Assert-ReleaseCheck ($directorySanitizer -match 'System32\\winsqlite3\.dll[\s\S]*?PRAGMA integrity_check[\s\S]*?DELETE FROM icon_mapping[\s\S]*?VACUUM') 'Favicons is not proof-pruned with native Windows SQLite.'
Assert-ReleaseCheck ($directorySanitizer -notmatch 'python(?:\.exe)?') 'The runtime Default sanitizer must not depend on Python.'
Assert-ReleaseCheck ($directorySanitizer -match 'Assert-NotReparsePoint\s+\$sourceItem[\s\S]*?Assert-NotReparsePoint\s+\$sourceDefaultItem') 'The shared sanitizer does not reject reparse source roots.'
Assert-ReleaseCheck ($directorySanitizer -match 'function\s+Copy-IncludedTreeSafely[\s\S]*?Get-ChildItem[\s\S]*?Copy-LockedRegularFile') 'Extension packages are not copied through the bounded single-pass traversal.'
Assert-ReleaseCheck ($directorySanitizer -match 'Get-ValidatedExtensionRelativePath[\s\S]*?\$segments\[0\]\s+-cne\s+\$ExtensionId[\s\S]*?copied package target') 'Secure Preferences package paths are not bound to exact copied extension targets.'
Assert-ReleaseCheck ($directorySanitizer -notmatch "Add-PropertyIfPresent\s+\$cleanPreferences\s+\$preferences\s+'(?:bookmark_bar|intl|spellcheck|toolbar)'") 'The shared sanitizer copies an entire mutable Preferences section.'
Assert-ReleaseCheck ($directorySanitizer -notmatch '\$cleanSettings\[\$id\]\s*=\s*\$entry\.Value') 'The shared sanitizer copies complete extension runtime settings.'
Assert-ReleaseCheck ($archiveSanitizer -match '&\s+\$sanitizerItem\.FullName\s+`?\s*-SourceProfile\s+\$extractRoot\s+-OutputRoot\s+\$cleanRoot') 'The build-time archive sanitizer does not delegate to the validated shared directory policy.'
Assert-ReleaseCheck ($archiveSanitizer -match 'Unexpected starter-template entry remains') 'The build-time archive sanitizer lacks an exact output allowlist.'
Assert-ReleaseCheck ($archiveSanitizer -match 'Bookmarks\\\.bak\|Favicons-\(journal\|wal\|shm\)') 'The build-time archive sanitizer does not explicitly reject Bookmarks.bak and Favicons sidecars.'
Assert-ReleaseCheck ($archiveSanitizer -match '\[Environment\]::SystemDirectory[\s\S]*?Get-RegularNonReparseFile[\s\S]*?Get-ValidatedArchiveListing') 'The archive sanitizer does not bind and validate System32 tar plus its file inputs.'
Assert-ReleaseCheck ($archiveSanitizer -match 'empty or NUL[\s\S]*?absolute, UNC, or drive[\s\S]*?parent traversal[\s\S]*?case-insensitive duplicate file path') 'The archive sanitizer preflight does not reject unsafe or duplicate paths.'
Assert-ReleaseCheck ($archiveSanitizer -match 'maximumArchiveEntryBytes[\s\S]*?maximumArchiveUncompressedBytes[\s\S]*?unverifiable declared size[\s\S]*?total uncompressed size limit') 'The archive sanitizer does not bound declared uncompressed sizes before extraction.'
Assert-ReleaseCheck ($archiveSanitizer -match 'COM\(\?:\[1-9\]\|\\u00B9\|\\u00B2\|\\u00B3\)[\s\S]*?LPT\(\?:\[1-9\]\|\\u00B9\|\\u00B2\|\\u00B3\)') 'The archive sanitizer does not reject superscript COM/LPT device names.'
Assert-ReleaseCheck ($archiveSanitizer -match 'GetACP\(\)[\s\S]*?DecoderExceptionFallback[\s\S]*?StandardOutput\.BaseStream\.Read[\s\S]*?archive listing exceeds the safe inspection limit' -and $archiveSanitizer -notmatch '\[Console\]::OutputEncoding') 'The archive sanitizer does not capture bounded tar listing bytes in the active Windows code page.'
Assert-ReleaseCheck ($archiveSanitizer -match 'Assert-SafeExtractedTree[\s\S]*?ReparsePoint[\s\S]*?non-file/non-directory') 'The archive sanitizer does not type-check the extracted filesystem before sanitizing.'
Assert-ReleaseCheck ($archiveSanitizer -match '\[IO\.File\]::Replace[\s\S]*?\[IO\.File\]::Move' -and $archiveSanitizer -notmatch 'Move-Item\s+-LiteralPath\s+\$stagedArchive[\s\S]*?-Force') 'The archive sanitizer does not use a same-volume non-destructive atomic commit.'
Assert-ReleaseCheck ($defaultSanitizerQa -match 'existing-client-data[\s\S]*?removed_bytes_survive[\s\S]*?EmptyBookmarksOutput[\s\S]*?corruptRejected[\s\S]*?sidecarRejected[\s\S]*?oversizedRejected') 'The focused sanitizer QA does not cover Sites isolation, favicon pruning, proof failures, and pre-copy size rejection.'
Assert-ReleaseCheck ($archiveSanitizerQa -match 'InPlace[\s\S]*?Traversal[\s\S]*?Duplicate[\s\S]*?SuperscriptDevice[\s\S]*?OversizedDeclared[\s\S]*?LockedOutput[\s\S]*?failed atomic replacement changed') 'The archive-wrapper QA does not cover in-place commit, unsafe paths, devices, declared sizes, duplicates, and old-output preservation.'
Assert-ReleaseCheck ($source -notmatch 'Compress-Archive') 'New backups still invoke PowerShell Compress-Archive.'
Assert-ReleaseCheck ($resources -match 'PUSHBUTTON "Back up selected\.\.\.",IDC_MGR_BACKUP' -and $managerSource -match 'case IDC_MGR_BACKUP:[\s\S]*?if\(s.accepted && !selected.empty\(\)\)ExportChosenClients\(&selected\)') 'Manage clients must only back up explicitly selected clients.'
Assert-ReleaseCheck ($source -match 'add\(g_hConfigMenu,IDM_MANAGE_CLIENTS,' -and $source -match 'add\(g_hConfigMenu,IDM_PREFERENCES,' -and $source -match 'add\(g_hConfigMenu,IDM_HELP_MENU,' -and $resources -notmatch 'IDC_(BTN_)?WORKSPACE\b') 'Manage clients, Preferences or Help is missing, or the old Workspace button is back.'
Assert-ReleaseCheck ($source -match 'Legacy Backup \(\*\.zip\)') 'Legacy ZIP restore compatibility is missing from the file picker.'
Assert-ReleaseCheck ($backupEngine -match 'CreateValidated7zBackup') 'The validated in-process backup engine is missing.'
Assert-ReleaseCheck ($backupEngine -match '_7zCompress7zWithExtraFile\([\s\S]*?&archiveCleanup\.lease\.value,\s*operationOptions\.detailedProgress,operationOptions\.detailedProgressUser,selected\?&\*selected:nullptr\)[\s\S]*?_7zInspectAndTest7zHandle\(archiveCleanup\.lease\.value[\s\S]*?PublishBoundBackupFile\(archiveCleanup\.lease\.value' -and $inProcSource -match 'HRESULT\s+_7zInspectAndTest7zHandle[\s\S]*?ExtractOrTestOpenedArchive7z\(handler,FString\(\),true\)') 'New backups must retain the created output handle and integrity-test that exact object before publishing it, while passing the captured client selection and detailed progress.'
Assert-ReleaseCheck ($inProcSource -match 'if\(outputLease\)[\s\S]*?CBoundBackupOutput[\s\S]*?GENERIC_READ\|GENERIC_WRITE\|DELETE[\s\S]*?FILE_SHARE_READ,nullptr,CREATE_NEW[\s\S]*?DuplicateHandle[\s\S]*?outputLease[\s\S]*?CreateArchiver' -and $backupEngine -match 'Result\s+PublishBoundBackupFile[\s\S]*?FlushFileBuffers\(file\)[\s\S]*?SetFileInformationByHandle\(file,FileRenameInfo') 'Backup output must stay protected from creation through CRC validation and publication through its bound file handle.'
Assert-ReleaseCheck ($backupEngine -match 'manifestCleanup\.Bind\(\)[\s\S]*?VerifyBackupManifestBytes\(manifestCleanup\.lease\.value,expectedManifest\)[\s\S]*?_7zCompress7zWithExtraFile' -and $backupEngine -match 'Result\s+VerifyBackupManifestBytes[\s\S]*?GetFileSizeEx[\s\S]*?ReadFile\(manifest[\s\S]*?current!=expected') 'Backup creation must compare the generated manifest bytes through its protected read handle before compression.'
Assert-ReleaseCheck ($backupEngine -match 'ctSpacesBackup\.manifest') 'New backups do not include the ctSpaces manifest.'
Assert-ReleaseCheck ($inProcHeader -match "kMaxItems\s*=\s*500'000") 'Archive item enumeration is not capped at the reviewed limit.'
Assert-ReleaseCheck ($inProcSource -match 'bool\s+_extractMode=false;[\s\S]*?UInt32\s+Attrib=0;[\s\S]*?_processed\{\};[\s\S]*?_outFileStreamSpec=nullptr;') 'The in-process extraction callback state is not initialized at declaration.'
Assert-ReleaseCheck ($inProcSource -match 'GetStream\(UInt32\s+index[\s\S]*?_outFileStream\.Release\(\);\s*_outFileStreamSpec=nullptr;\s*_processed=\{\};' -and $inProcSource -match '_outFileStream\.Release\(\);\s*_outFileStreamSpec=nullptr;[\s\S]*?if\(_extractMode') 'The in-process extraction callback does not reset per-item state and clear its raw stream pointer.'
Assert-ReleaseCheck ($inProcHeader -match 'kMaxUncompressedBytes') 'Archive expanded bytes are not capped.'
Assert-ReleaseCheck ($inProcHeader -match 'kMaxDirectoryDepth\s*=\s*128') 'Archive recursion depth is not capped.'
Assert-ReleaseCheck ($inProcSource -match 'FILE_ATTRIBUTE_REPARSE_POINT') 'Backup creation does not reject reparse points.'
Assert-ReleaseCheck ($inProcSource -match 'IsUnsafeArchiveAttrib') '7-Zip restore does not reject link/reparse attributes.'
Assert-ReleaseCheck ($inProcSource -match 'itemCount\s*>\s*CtArchiveSafety::kMaxItems') '7-Zip inspection does not reject excessive item counts before enumeration.'
Assert-ReleaseCheck ($inProcSource -match 'BindSourceFile[\s\S]*?props\.VolID==identity\.dwVolumeSerialNumber[\s\S]*?props\.FileID_Low==fileId\s*&&\s*props\.Size==item\.Size[\s\S]*?item\.SourceStream=owned' -and $inProcSource -match 'CArchiveUpdateCallback::GetStream[\s\S]*?it\.SourceStream->Seek\(0,STREAM_SEEK_SET[\s\S]*?\*inStream=it\.SourceStream' -and $inProcSource -match 'PinSourceAncestors\(std::filesystem::path\(folderPath\.Ptr\(\)\),leases\)' -and $inProcSource -match 'PinSourceDirectory[\s\S]*?GENERIC_READ[\s\S]*?FILE_SHARE_READ') 'Backup creation must bind the enumerated file identities and sizes, pin real source ancestors, and archive the retained read-only streams instead of reopening their pathnames.'
Assert-ReleaseCheck ($inProcSource -match 'componentCount\s*>\s*CtArchiveSafety::kMaxDirectoryDepth') 'Archive paths do not enforce the reviewed component-depth cap.'
Assert-ReleaseCheck ($backupEngine -match 'kRestoreMetadataBytesPerItem') 'Restore disk checks do not reserve metadata overhead.'
Assert-ReleaseCheck ($backupEngine -match 'kMinimumFreeSpaceReserve') 'Restore disk checks do not preserve system headroom.'
Assert-ReleaseCheck ($backupEngineHeader -match 'kLegacyMaximumFilePathCharacters\s*=\s*259' -and $backupEngineHeader -match 'kLegacyMaximumDirectoryPathCharacters\s*=\s*247' -and $backupEngineHeader -match 'kNewClientManagedFileTailCharacters\s*=\s*150' -and $backupEngineHeader -match 'kNewClientManagedDirectoryTailCharacters\s*=\s*123') 'The reviewed non-longPathAware file, directory, or managed-client headroom constants changed.'
Assert-ReleaseCheck ($siblingStageHelperBodyMatch.Success -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'maximumComponentLength\s*=\s*\r?\n?\s*destination\.filename\(\)\.native\(\)\.size\(\)' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'singleCharacterBudget[\s\S]*?kSingleCharacterAlphabet\.size\(\)' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'BuildSingleCharacter\(\s*\r?\n?\s*alphabetIndex,\s*retainLinkExtension,\s*maximumComponentLength\)' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'tokenCharacters\s*<=\s*2[\s\S]*?1u\s*<<[\s\S]*?attemptLimit' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'sibling_stage_name::Build\(\s*\r?\n?\s*collisionToken,\s*retainLinkExtension,\s*maximumComponentLength\)' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'CompareStringOrdinal\(stagingPath\.c_str\(\),\s*-1,\s*destination\.c_str\(\)' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'ERROR_FILE_NOT_FOUND\s*\|\|\s*error\s*==\s*ERROR_PATH_NOT_FOUND' -and $siblingStageNameHeader -match 'kFullGuidHexCharacters\s*=\s*32' -and $siblingStageNameHeader -match 'kSingleCharacterAlphabet\s*=\s*\r?\n?\s*L"0123456789abcdefghijklmnopqrstuvwxyz_-~"' -and $siblingStageNameHeader -match 'maximumComponentLength\s*<=\s*extension\.size\(\)' -and $siblingStageNameHeader -match 'result\.push_back\(L''~''\)' -and $siblingStageNameHeader -match 'result\.append\(extension\)') 'Sibling staging is not bounded by the destination component with exhaustive safe one-character rotation/tiny-token retries, full GUID retention when space permits, .lnk retention, ordinal alias skipping, and fail-closed absence checks.'
$slotCreationBodyMatch = [regex]::Match($source, '(?s)static bool EnsureBrowserSlotForClient\((?<body>.*?)(?=\r?\nstatic bool CreateNewV2Client\()')
$clientCreationBodyMatch = [regex]::Match($source, '(?s)static bool CreateNewV2Client\((?<body>.*?)(?=\r?\nstatic bool ResolveStandardBrowserProfile\()')
$creationWorkBodyMatch = [regex]::Match($source, '(?s)static bool CreateUniqueWorkDirectory\((?<body>.*?)(?=\r?\nstatic bool CreateV2ClientSkeleton\()')
$stagedSlotBodyMatch = [regex]::Match($source, '(?s)static bool CreateStagedBrowserSlot\((?<body>.*?)(?=\r?\nstatic bool EnsureBrowserSlotForClient\()')
Assert-ReleaseCheck ($slotCreationBodyMatch.Success -and $slotCreationBodyMatch.Groups['body'].Value -match 'IsNewClientTargetPathWithinLegacyBudget[\s\S]*?IsTreeTargetWithinLegacyPathBudget\(\s*\r?\n?\s*stagedSlot,\s*slotRoot[\s\S]*?stagedNamespace\.MoveRoot\(slotRoot' -and $clientCreationBodyMatch.Success -and $clientCreationBodyMatch.Groups['body'].Value -match 'IsNewClientTargetPathWithinLegacyBudget[\s\S]*?IsTreeTargetWithinLegacyPathBudget\(\s*\r?\n?\s*stagedClient,\s*targetRoot[\s\S]*?stagedNamespace\.MoveRoot\(targetRoot' -and $renameClientBodyMatch.Success -and $renameClientBodyMatch.Groups['body'].Value -match 'IsNewClientTargetPathWithinLegacyBudget[\s\S]*?IsTreeTargetWithinLegacyPathBudget') 'New clients, missing browser slots, and rename targets do not all enforce reserved headroom and complete mapped-tree path budgets before bound mutation.'
Assert-ReleaseCheck ($stagedSlotBodyMatch.Success -and $stagedSlotBodyMatch.Groups['body'].Value -match 'CreateDirectoryW\(slotRoot[\s\S]*?originalNamespace\.CaptureNamespace\(slotRoot[\s\S]*?fs::is_empty\(slotRoot\)[\s\S]*?extDef\(profileRoot[\s\S]*?originalNamespace\.Verify[\s\S]*?WriteDurableMarker' -and $slotCreationBodyMatch.Success -and $slotCreationBodyMatch.Groups['body'].Value -match 'clientNamespace\.CaptureNamespace\(clientRoot[\s\S]*?CreateUniqueWorkDirectory[\s\S]*?CreateStagedBrowserSlot\(stagedSlot,[\s\S]*?&stagedNamespace\)[\s\S]*?stagedNamespace\.Verify[\s\S]*?PinAncestor\(browsersRoot,\s*false[\s\S]*?ProtectEmptyParent\(browsersRoot[\s\S]*?stagedNamespace\.MoveRoot\(slotRoot' -and $slotCreationBodyMatch.Groups['body'].Value -notmatch 'MoveFileExW\(stagedSlot') 'Browser-slot creation must bind an empty original stage before payload generation, retain that binding and protect the client and destination parent through a no-replace handle move.'
Assert-ReleaseCheck ($creationWorkBodyMatch.Success -and $creationWorkBodyMatch.Groups['body'].Value -match 'PinAncestor\(base,\s*false[\s\S]*?ProtectEmptyParent\(base[\s\S]*?CaptureNamespace\(workRoot' -and $creationWorkBodyMatch.Groups['body'].Value -match 'CleanupOwnedProfileWorkRoot[\s\S]*?workNamespace\.Verify[\s\S]*?workNamespace\.UpgradeRoot[\s\S]*?workNamespace\.Remove\(workRoot' -and $creationWorkBodyMatch.Groups['body'].Value -notmatch 'remove_all' -and $slotCreationBodyMatch.Groups['body'].Value -notmatch 'remove_all\(workRoot' -and $clientCreationBodyMatch.Groups['body'].Value -notmatch 'remove_all\(workRoot') 'Profile-stage cleanup must dispose only the exact original empty work directory and retain foreign/nonempty contents instead of recursively deleting a pathname.'
Assert-ReleaseCheck ($stagedDirectoryMoveBodyMatch.Success -and $stagedDirectoryMoveBodyMatch.Groups['body'].Value -match 'originalNamespace\.IsAt\(source\)[\s\S]*?originalNamespace\.Verify\(errorDetails\)' -and $stagedDirectoryMoveBodyMatch.Groups['body'].Value -match 'IsTreeTargetWithinLegacyPathBudget\(\s*\r?\n?\s*source,\s*intermediatePath[\s\S]*?preMoveGuard\(guardDetails\)[\s\S]*?originalNamespace\.MoveRoot\(intermediatePath,\s*errorDetails\)' -and ([regex]::Matches($stagedDirectoryMoveBodyMatch.Groups['body'].Value, 'preMoveGuard\s*\(\s*guardDetails\s*\)').Count) -eq 1 -and $renameClientBodyMatch.Success -and $renameClientBodyMatch.Groups['body'].Value -match 'caseOnlyForwardGuard[\s\S]*?ProbeClientProfilesInUse\(oldName,[\s\S]*?MoveDirectoryThroughUniqueSibling\(\s*\r?\n?\s*oldPath,\s*newPath,\s*L"rename-stage",\s*moveDetails,\s*\r?\n?\s*originalNamespace,\s*caseOnlyForwardGuard\)') 'Case-only rename must retain the original directory binding, map the GUID intermediate tree, and run exactly one oldName-bound process guard before moving that bound directory.'
Assert-ReleaseCheck ($renameClientBodyMatch.Success -and $renameClientBodyMatch.Groups['body'].Value -match 'caseOnlyRollbackGuard[\s\S]*?ProbeClientProfilesInUse\(newName,[\s\S]*?MoveDirectoryThroughUniqueSibling\(\s*\r?\n?\s*newPath,\s*oldPath,\s*L"rename-rollback",\s*rollbackDetails,\s*\r?\n?\s*originalNamespace,\s*caseOnlyRollbackGuard\)' -and $renameClientBodyMatch.Groups['body'].Value -match 'std::wstring\s+rollbackProfileUseError;\s*if\s*\(ProbeClientProfilesInUse\(newName,[\s\S]*?originalNamespace\.MoveRoot\(oldPath,\s*rollbackDetails\)' -and $renameClientBodyMatch.Groups['body'].Value -notmatch 'MoveFileExW\((?:oldPath|newPath)\.c_str\(\)') 'Case-only and normal rename rollback must run a fresh newName-bound process guard and move only the original bound directory.'
Assert-ReleaseCheck ($clientDeletionSafety -match 'CaptureNamespace[\s\S]*?PinAncestor\(parent,false,error\)[\s\S]*?CaptureEntry\(root_,true,error,false\)' -and $clientDeletionSafety -match 'PinAncestor[\s\S]*?FILE_LIST_DIRECTORY[\s\S]*?FILE_SHARE_READ\s*\|\s*FILE_SHARE_WRITE' -and $clientDeletionSafety -match 'UpgradeRoot[\s\S]*?SameObject\(info,root->identity\)' -and $clientDeletionSafety -match 'MoveRoot[\s\S]*?ReplaceIfExists\s*=\s*FALSE[\s\S]*?SetFileInformationByHandle\(root->directory,FileRenameInfo' -and $clientDeletionSafety -match 'ProtectEmptyParent[\s\S]*?FILE_FLAG_DELETE_ON_CLOSE') 'Client namespace guards must acquire genuine directory read access, preserve ancestor and original-root identities through Notes flush/access upgrade, move without replacing a destination, and protect otherwise-empty destination parents.'
Assert-ReleaseCheck ($source -match 'renameCommitted\s*&&\s*!committed[\s\S]*?committed browser-slot path was preserved[\s\S]*?renameCommitted\s*&&\s*!committed[\s\S]*?committed client path was preserved' -and $source -notmatch 'renameCommitted\s*&&\s*!committed\)\s*\{[\s\S]{0,180}?remove_all\((?:slotRoot|targetRoot)') 'A postcommit diagnostic failure can still remove a raced slot/client replacement by pathname instead of preserving it.'
Assert-ReleaseCheck ($source -match 'stagedSlot\s*=\s*workRoot\s*/\s*L"Slot"[\s\S]*?IsNewClientTargetPathWithinLegacyBudget\(\s*\r?\n?\s*workRoot,\s*L"Slot"\)[\s\S]*?CreateStagedBrowserSlot\(stagedSlot' -and $source -match 'stagedClient\s*=\s*workRoot\s*/\s*L"Client"[\s\S]*?IsNewClientTargetPathWithinLegacyBudget\(\s*\r?\n?\s*workRoot,\s*L"Client"\)[\s\S]*?CreateDirectoryW\(stagedClient') 'Temporary browser-slot and client stages do not reserve the same conservative managed path headroom before extraction.'
$restoreCommitStart=$backupEngine.IndexOf('Result CommitStagedRestore(')
$restoreCommitBody=if($restoreCommitStart-ge0){$backupEngine.Substring($restoreCommitStart)}else{''}
$restorePathStart=$backupEngine.IndexOf('Result ValidateStagedRestoreDestination(')
$restorePathBody=if($restorePathStart-ge0 -and $restoreCommitStart-gt$restorePathStart){$backupEngine.Substring($restorePathStart,$restoreCommitStart-$restorePathStart)}else{''}
Assert-ReleaseCheck ($restoreCommitBody -match 'VerifyRestoreSnapshot\(stagedRestore\)[\s\S]*?OpenRestoreDirectory\(live\.parent_path\(\),\s*currentParent[\s\S]*?OpenRestoreDirectory\(recovery\.parent_path\(\),\s*recoveryParent[\s\S]*?ancestry\.push_back[\s\S]*?ValidateStagedRestoreDestination\(stagedRestore,\s*live\)[\s\S]*?IsTreeTargetWithinLegacyPathBudget\(\s*\r?\n?\s*live,\s*recovery[\s\S]*?precommitGuard\(precommitGuardUser,\s*guardFailure\)[\s\S]*?VerifyRestoreSnapshot\(stagedRestore,\s*true\)[\s\S]*?validatePathBudgets\(\)[\s\S]*?RenameRestoreDirectory\(current\.value,\s*recovery\)[\s\S]*?RenameRestoreDirectory\(payload\.value,\s*live\)[\s\S]*?VerifyInstalledRestore\(stagedRestore,\s*live\)' -and $restoreCommitBody -notmatch 'fs::rename\(') 'Restore must recheck sealed identities, content and mapped path budgets after its final guard, pin destination ancestors, move bound directory handles and verify the installed tree.'
Assert-ReleaseCheck ($restorePathBody -match 'for\s*\(const auto &entry : stagedRestore\.validation->entries\)[\s\S]*?ComponentEquals\(\*component,\s*L"Sites"\)[\s\S]*?entry\.information\.dwFileAttributes[\s\S]*?IsNewClientTargetPathWithinLegacyBudget\(live,\s*clientName\)[\s\S]*?fs::path destination = live[\s\S]*?destination /= \*component[\s\S]*?kLegacyMaximumDirectoryPathCharacters[\s\S]*?kLegacyMaximumFilePathCharacters[\s\S]*?destination\.native\(\)\.size\(\) > maximum' -and $restorePathBody -notmatch 'directory_iterator\(stagedRestore\.payloadDir\)' -and $restoreCommitBody -notmatch 'directory_iterator\(stagedRestore\.payloadDir\)') 'Restore final-path budgets must map the verified sealed inventory to ordinary live destinations, without rejecting valid targets solely because the temporary source path is longer.'
Assert-ReleaseCheck ($restoreAllBodyMatch.Success -and $restoreAllBodyMatch.Groups['body'].Value -match 'stageOperation\s*=[\s\S]*?if\s*\(result\.ok\(\)\)\s*incomingPaths\s*=\s*CtBackup::ValidateStagedRestoreDestination\(stagedRestore,\s*sitesDir\);\s*return result;[\s\S]*?if\s*\(!incomingPaths\.ok\(\)\)\s*\{[\s\S]*?The verified staging data was retained here:[\s\S]*?return;[\s\S]*?PrepareNotesForClientChange\(\)') 'Restore must check its incoming path budget on the staging worker and retain the verified stage before saving or closing Notes when the destination is unsupported.'
Assert-ReleaseCheck ($restoreAllBodyMatch.Success -and $restoreAllBodyMatch.Groups['body'].Value -match 'ReviewBackup\(stagedRestore,review\)[\s\S]*?if\s*\(!review\.replaceAll\s*&&\s*\(!incomingPaths\.ok\(\)\s*\|\|\s*std::any_of[\s\S]*?row\.source\s*!=\s*row\.target[\s\S]*?incomingPaths\s*=\s*RunArchiveTaskWithProgress[\s\S]*?CtBackup::ValidateMergeDestinations\(stagedRestore,\s*sitesDir,\s*review\.actions\)[\s\S]*?if\s*\(!incomingPaths\.ok\(\)\)[\s\S]*?return;[\s\S]*?PrepareNotesForClientChange\(\)') 'A selective restore must validate any renamed or previously unsupported incoming paths before closing Notes.'
Assert-ReleaseCheck ($backupEngine -match 'OpenRestoreDirectory[\s\S]*?CreateFileW\(path\.c_str\(\),\s*GENERIC_READ' -and $backupEngine -match 'KeepRestoreParentNonempty[\s\S]*?CREATE_NEW[\s\S]*?FILE_FLAG_DELETE_ON_CLOSE' -and $restoreCommitBody -match 'KeepRestoreParentNonempty\(live\.parent_path\(\),currentParentSentinel\)[\s\S]*?KeepRestoreParentNonempty\(recovery\.parent_path\(\),recoveryParentSentinel\)[\s\S]*?precommitGuard\(') 'Restore destination parents must retain real read leases and owned guard files before the final commit callback, including an initially empty separate recovery parent.'
Assert-ReleaseCheck ($backupEngine -match 'ValidateStagingRoot[\s\S]*?CaptureStagedRestoreIdentity\(stagedRestore,\s*protectedExtraction\)' -and $source -match 'CaptureStagedRestoreIdentity\(stagedRestore\)[\s\S]*?if\s*\(!sealed\.ok\(\)\)' -and $restoreCommitBody -match 'CleanupBoundRestoreStage\(stagedRestore,\s*stage\.value\)') 'Validated and legacy restore inputs must seal their staged tree, reject sealing failures and clean only the bound original stage.'
Assert-ReleaseCheck ($source -match 'finalRestoreCommitGuard[\s\S]*?ProbeAnySitesProfileInUse\(finalProfileUseError\)[\s\S]*?CommitStagedRestore\(\s*\r?\n?\s*stagedRestore,\s*sitesDir,\s*backupDir,\s*finalRestoreCommitGuard[\s\S]*?if\s*\(!commitResult\.ok\(\)\)\s*\{[\s\S]*?Restore staging location:[\s\S]*?tempDir\.wstring\(\)[\s\S]*?Retained recovery location:[\s\S]*?backupDir\.wstring\(\)' -and $restoreAllBodyMatch.Success -and $restoreAllBodyMatch.Groups['body'].Value -notmatch 'fs::remove_all\(tempDir') 'The restore UI must supply a fail-closed final browser-process guard and preserve/report rejected staging and recovery data.'
Assert-ReleaseCheck ($source -match 'PrepareRestoreFolders[\s\S]*?fs::create_directories\(g_sDataDir\)[\s\S]*?IsSafeExistingDirectory\(g_sDataDir\)[\s\S]*?UniqueRecoveryPath\(g_sDataDir,[\s\S]*?attempt\s*<\s*64[\s\S]*?CreateDirectoryW\(candidate\.c_str\(\),\s*nullptr\)[\s\S]*?ERROR_ALREADY_EXISTS' -and $restoreAllBodyMatch.Success -and $restoreAllBodyMatch.Groups['body'].Value -match 'PrepareRestoreFolders\(tempDir,\s*backupDir,\s*stageReservation\)[\s\S]*?if\s*\(!reservation\.ok\(\)\)' -and $backupEngine -match 'StageValidated7zRestore[\s\S]*?fs::create_directory\(stagingRoot\)[\s\S]*?IsRealDirectory\(stagingRoot\)[\s\S]*?fs::is_empty\(stagingRoot\)') 'Restore must ensure the ordinary data folder before looking up recovery and reserve staging without replacing or deleting a name collision.'
Assert-ReleaseCheck ($source -match 'RemoveEmptyRestoreReservation[\s\S]*?GetFileInformationByHandle\(reserved,[\s\S]*?FILE_FLAG_OPEN_REPARSE_POINT[\s\S]*?before\.nFileIndexHigh != after\.nFileIndexHigh[\s\S]*?SetFileInformationByHandle\(current\.get\(\), FileDispositionInfo' -and $restoreAllBodyMatch.Groups['body'].Value -match 'if\s*\(!stageResult\.ok\(\) && stageReservation && \*stageReservation\)[\s\S]*?RemoveEmptyRestoreReservation\(tempDir, stageReservation->get\(\)\)') 'Failed staging may remove only the originally reserved empty ordinary directory by its native handle.'
Assert-ReleaseCheck `
    ($source -match 'GetClientShortcutFileName\([^;{}]*\)\s*\{\s*return\s+clientName\s*\+\s*L"\.lnk";\s*\}' -and
     $source -match 'GetClientShortcutPathInDirectory[\s\S]*?GetClientShortcutFileName\(clientName\)[\s\S]*?fileName\.size\(\)\s*>\s*\*budget[\s\S]*?return\s+std::nullopt' -and
     $source -match 'GetPriorTruncatedClientShortcutFileName\(\s*\r?\n?\s*const\s+std::wstring\s*&clientName,\s*std::optional<BrowserKind>\s+browser\)' -and
     $source -match 'GetClientDesktopShortcutCandidatePaths[\s\S]*?GetClientShortcutPathInDirectory\(\*directory,[\s\S]*?GetHistoricalClientShortcutPathInDirectory[\s\S]*?firstHashedBudget[\s\S]*?for\s*\(size_t\s+budget\s*=\s*firstHashedBudget;[\s\S]*?budget\s*<=\s*client_shortcut_name::kMaxFileNameLength[\s\S]*?client_shortcut_name::Build\(clientName,\s*historicalSuffix,\s*budget\)[\s\S]*?GetHistoricalClientShortcutFileName\(clientName,\s*browser\)[\s\S]*?GetPriorTruncatedClientShortcutFileName\(clientName,\s*browser\)[\s\S]*?clientName\s*\+\s*GetHistoricalClientShortcutSuffix\(browser\)') `
    'Desktop shortcut lookup does not preserve the exact client-only name plus every path-budgeted, fixed-240, prior 32-bit, and untruncated browser-qualified/neutral historical candidate.'
$clientShortcutNameHeader = Get-Content -Raw -LiteralPath (Join-Path $projectRoot 'ClientShortcutName.h')
Assert-ReleaseCheck ($clientShortcutNameHeader -match 'hashToken\.size\(\)\s*>\s*availableBaseLength\)\s*\r?\n?\s*return\s+L"";' -and $clientShortcutNameHeader -notmatch 'hashToken\.substr') 'A tight Desktop budget can truncate the shortcut collision hash instead of failing safely.'
$firstPartyProductionSources = @(
    Get-ChildItem -LiteralPath $projectRoot -File |
        Where-Object { $_.Extension -in @('.cpp', '.h', '.rc', '.inl') }
)
$nonAsciiProductionSources = @(
    $firstPartyProductionSources | Where-Object {
        (Get-Content -Raw -LiteralPath $_.FullName) -match '[^\x00-\x7F]'
    }
)
Assert-ReleaseCheck `
    ($nonAsciiProductionSources.Count -eq 0) `
    ('First-party production source contains raw non-ASCII text that can be miscompiled without an explicit source charset: ' +
        (($nonAsciiProductionSources.Name | Sort-Object) -join ', '))
$progressPayloadPostHelper = [regex]::Match(
    $progressUi,
    'static\s+void\s+PostProgressPayload\s*\([\s\S]*?std::unique_ptr\s*<\s*CtProgressPayload\s*>\s+payload\s*\)\s*\{\s*if\s*\(\s*mainWnd\s*&&\s*IsWindow\s*\(\s*mainWnd\s*\)\s*&&\s*PostMessageW\s*\([\s\S]*?payload\.get\s*\(\s*\)[\s\S]*?\)\s*\)\s*\{\s*payload\.release\s*\(\s*\)\s*;\s*\}'
)
$progressPayloadAllocations = [regex]::Matches(
    $progressUi,
    'std::make_unique\s*<\s*CtProgressPayload\s*>'
)
$progressPayloadSafePosts = [regex]::Matches(
    $progressUi,
    'PostProgressPayload\s*\([^;]*?std::make_unique\s*<\s*CtProgressPayload\s*>',
    [Text.RegularExpressions.RegexOptions]::Singleline
)
Assert-ReleaseCheck $progressPayloadPostHelper.Success 'Progress payload ownership is released without a valid target window and a successful PostMessageW call.'
Assert-ReleaseCheck ($progressUi -notmatch 'new\s+CtProgressPayload' -and $progressPayloadAllocations.Count -gt 0 -and $progressPayloadAllocations.Count -eq $progressPayloadSafePosts.Count) 'A progress payload allocation bypasses the ownership-safe posting helper.'
Assert-ReleaseCheck ($source -match 'JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE') 'Legacy ZIP extraction can leave a hidden child process behind.'
Assert-ReleaseCheck ($source -match 'kLegacyZipTimeoutMilliseconds') 'Legacy ZIP extraction has no bounded timeout.'
Assert-ReleaseCheck ($source -notmatch 'WaitForSingleObject\(pi\.hProcess,\s*INFINITE\)') 'A launched child process still uses an infinite wait.'
Assert-ReleaseCheck ($source -match 'ZIP reparse points and links are not allowed') 'Legacy ZIP preflight does not reject links.'
$legacyZipReader = [regex]::Match($source, 'static\s+CtBackup::Result\s+ExtractLegacyZip\([^;{}]*\)\s*\{(?<body>[\s\S]*?)\r?\n\}\r?\n')
$legacyZipBody = $legacyZipReader.Groups['body'].Value -replace '"\s*L"', ''
Assert-ReleaseCheck ($legacyZipReader.Success -and
    $legacyZipBody.Contains('[IO.Compression.ZipFileExtensions]::ExtractToDirectory($zip,$destination)') -and
    $legacyZipBody -notmatch 'Expand-Archive\s+-') 'Legacy ZIP restore must extract the validated open archive without relying on shell module discovery.'
Assert-ReleaseCheck ($source -match 'kMaxImportedImageFileBytes') 'Imported image files have no encoded-size cap.'
Assert-ReleaseCheck ($source -match 'kMaxImportedImagePixels') 'Decoded imported images have no pixel cap.'
Assert-ReleaseCheck ($source -match 'IsSafeIcoPayload') 'ICO payload dimensions are not prevalidated.'
Assert-ReleaseCheck ($source -match 'ResizeBitmap_StretchSquare\(src\.get\(\),\s*s,\s*s\)') 'Icon conversion is not resizing directly from the bounded source.'
Assert-ReleaseCheck ($source -notmatch 'ResizeBitmap_StretchSquare\(scaled\.get') 'Icon conversion restored the source-sized square intermediate.'
$sourceOutsideBackup = if ($exportAllBodyMatch.Success) {
    $source.Remove($exportAllBodyMatch.Index, $exportAllBodyMatch.Length)
} else { $source }
# Backup briefly freezes Notes-owned modal windows. Theme changes must still
# avoid enumerating thread/pop-up windows or reintroducing their repaint loop.
Assert-ReleaseCheck ($sourceOutsideBackup -notmatch 'EnumThreadWindows') 'Theme switching or another non-backup path enumerates popup/thread windows.'
Assert-ReleaseCheck ($source -match 'THEME_PREVIEW_DELAY_MS\s*=\s*100') 'Theme previews are not debounced.'
Assert-ReleaseCheck ($source -match 'InvalidateThemeWindows\(!bPreview\)') 'Theme previews still update DWM window chrome.'
Assert-ReleaseCheck ($source -match '--qa-data-dir') 'QA instances cannot isolate automated tests from live user data.'
Assert-ReleaseCheck ($source -match 'IsStrictChildPath\s*\(') 'The QA data-folder override is not constrained to its disposable QA folder.'
Assert-ReleaseCheck ($source -match 'A QA instance requires an explicit isolated') 'QA instances can still start without an isolated data folder.'
Assert-ReleaseCheck ($autoFetchQa -match '--qa-data-dir=') 'The auto-fetch dialog QA launcher does not pass an isolated data folder.'
Assert-ReleaseCheck ($liveIconQa -match '--qa-data-dir=') 'The live-icon QA launcher does not pass an isolated data folder.'
Assert-ReleaseCheck ($autoFetchQa -notmatch 'InfinitySys[\\/]ctSpaces') 'The auto-fetch dialog QA launcher still targets live ctSpaces data.'
Assert-ReleaseCheck ($liveIconQa -notmatch 'InfinitySys[\\/]ctSpaces') 'The live-icon QA launcher still targets live ctSpaces data.'
Assert-ReleaseCheck ($source -match 'TryGetSafeClientProfilePath') 'Client profile operations lack a direct-child/reparse safety check.'
Assert-ReleaseCheck ($source -match 'EM_SETLIMITTEXT') 'Client-name input is not length bounded.'
Assert-ReleaseCheck ($source -match 'COM\(\?:\[1-9\]\|\\u00B9\|\\u00B2\|\\u00B3\)[\s\S]*?LPT\(\?:\[1-9\]\|\\u00B9\|\\u00B2\|\\u00B3\)') 'Client names do not reject Windows superscript COM/LPT device aliases.'
Assert-ReleaseCheck ($source -match 'enum\s+class\s+ProfileUseState\s*\{\s*NotInUse,\s*InUse,\s*Indeterminate\s*\}') 'External browser-profile use does not have a fail-closed tri-state result.'
Assert-ReleaseCheck ($source -match 'TryGetProcessCommandLine\([^;{}]*\)\s*\{[\s\S]*?GetProcAddress\(ntdll,\s*"NtQueryInformationProcess"\)[\s\S]*?queryProcess\(process,\s*60,[\s\S]*?nextSize\s*>\s*256\s*\*\s*1024') 'Relevant browser command lines are not read through a bounded Windows process query.'
Assert-ReleaseCheck ($source -match 'BrowserKindFromProcessName\([^;{}]*\)\s*\{[\s\S]*?L"msedge\.exe"[\s\S]*?L"chrome\.exe"[\s\S]*?L"brave\.exe"[\s\S]*?L"firefox\.exe"') 'External profile-use inspection does not restrict itself to the four supported browser executables.'
Assert-ReleaseCheck ($source -match 'ExtractBrowserProfileArgument\([^;{}]*\)\s*\{[\s\S]*?L"--profile"[\s\S]*?L"--user-data-dir"[\s\S]*?L"-profile"[\s\S]*?argument\[longOptionLength\]\s*==\s*L''=''[\s\S]*?!result\.path\.is_absolute\(\)') 'External profile-use inspection does not safely parse Chromium and Firefox profile switches in both supported forms.'
Assert-ReleaseCheck $browserProcessProbeBodyMatch.Success 'The external browser-process profile probe could not be inspected.'
if ($browserProcessProbeBodyMatch.Success) {
    $browserProcessProbeBody = $browserProcessProbeBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($browserProcessProbeBody -match 'CreateToolhelp32Snapshot\(TH32CS_SNAPPROCESS,\s*0\)' -and $browserProcessProbeBody -match 'TryGetProcessCommandLine' -and $browserProcessProbeBody -match 'if\s*\(processExited\)' -and $browserProcessProbeBody -match 'return\s+ProfileUseState::Indeterminate') 'Unreadable live browser processes do not fail destructive operations closed.'
    Assert-ReleaseCheck ($source -match 'PROCESS_QUERY_LIMITED_INFORMATION\s*\|\s*SYNCHRONIZE' -and $source -match 'ConfirmExitAfterQueryFailure\(process,\s*finalStatus\)' -and $browserProcessProbeBody -notmatch 'IsProcessStillRunning') 'Browser exit checks do not retain the queried process handle through termination or may reopen a reused PID.'
    Assert-ReleaseCheck ($browserProcessProbeBody -match '!profileArgument\.valid[\s\S]*?return\s+ProfileUseState::Indeterminate' -and $browserProcessProbeBody -match 'IsStrictChildPath\(profileArgument\.path,\s*\*sitesScope\)' -and $browserProcessProbeBody -match 'SameExecutablePath\(profileArgument\.path,\s*profile\)' -and $browserProcessProbeBody -match 'return\s+ProfileUseState::InUse') 'Browser profile arguments are not validated and matched to exact client profiles or the bounded Sites scope.'
    Assert-ReleaseCheck ($browserProcessProbeBody -match 'enumerationEnd\s*!=\s*ERROR_NO_MORE_FILES\s*\|\|\s*!closed[\s\S]*?ProfileUseState::Indeterminate') 'An incomplete process enumeration can be mistaken for proof that profiles are unused.'
}
Assert-ReleaseCheck $clientProfilesProbeBodyMatch.Success 'The per-client browser-use probe could not be inspected.'
if ($clientProfilesProbeBodyMatch.Success) {
    $clientProfilesProbeBody = $clientProfilesProbeBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($clientProfilesProbeBody -match 'g_activeProfiles[\s\S]*?ProfileUseState::InUse' -and $clientProfilesProbeBody -match 'CollectClientBrowserProfileLocations' -and $clientProfilesProbeBody -match 'ProbeBrowserProcessesAgainstProfiles\(profiles,\s*std::nullopt') 'Per-client use checks do not combine tracked sessions with OS-level exact-profile inspection.'
}
Assert-ReleaseCheck $exactProfileProbeBodyMatch.Success 'The exact browser-profile use probe could not be inspected.'
if ($exactProfileProbeBodyMatch.Success) {
    $exactProfileProbeBody = $exactProfileProbeBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($exactProfileProbeBody -match 'profilePath\.empty\(\)\s*\|\|\s*!profilePath\.is_absolute\(\)' -and $exactProfileProbeBody -match 'g_activeProfiles[\s\S]*?SameExecutablePath\(active\.second\.profilePath,\s*profilePath\)[\s\S]*?ProfileUseState::InUse' -and $exactProfileProbeBody -match 'ProbeBrowserProcessesAgainstProfiles\(\{profilePath\},\s*std::nullopt') 'Exact-profile use checks do not combine tracked path identity with fail-closed OS process inspection.'
}
Assert-ReleaseCheck $anySitesProbeBodyMatch.Success 'The whole-Sites browser-use probe could not be inspected.'
if ($anySitesProbeBodyMatch.Success) {
    $anySitesProbeBody = $anySitesProbeBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck (
        $anySitesProbeBody -match 'std::ranges::any_of\(\s*g_activeProfiles\s*,[\s\S]*?return\s+\w+\.second\.type\s*==\s*ProfileType::Standard\s*;[\s\S]*?ProfileUseState::InUse' -and
        $anySitesProbeBody -notmatch '!g_activeProfiles\.empty\(\)' -and
        $anySitesProbeBody -match 'IsSafeExistingDirectory\(sitesRoot\)' -and
        $anySitesProbeBody -match 'ProbeBrowserProcessesAgainstProfiles\(\{\},\s*sitesRoot'
    ) 'Whole-Sites use checks must combine tracked standard-client sessions with a safe OS-level Sites-scope inspection.'
}
Assert-ReleaseCheck ($source -match 'ValidateNoReparsePointsInTree[\s\S]*?recursive_directory_iterator[\s\S]*?FILE_ATTRIBUTE_REPARSE_POINT') 'Whole-client deletion does not inspect the complete target tree for reparse points.'
Assert-ReleaseCheck ($source -match 'ValidateWholeClientDeleteTarget[\s\S]*?IsDirectChildPath[\s\S]*?IsV2ClientContainer[\s\S]*?IsSafeHybridClientRoot[\s\S]*?ValidateNoReparsePointsInTree') 'Whole-client deletion does not exact-validate v2 and hybrid profile layouts.'
Assert-ReleaseCheck $deleteClientBodyMatch.Success 'The whole-client deletion function could not be inspected.'
if ($deleteClientBodyMatch.Success) {
    $deleteClientBody = $deleteClientBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ([regex]::Matches($deleteClientBody, 'ValidateWholeClientDeleteTarget\(').Count -ge 2) 'Whole-client deletion is not freshly revalidated after confirmation.'
    Assert-ReleaseCheck ([regex]::Matches($deleteClientBody, 'ProbeClientProfilesInUse\(').Count -ge 2) 'Whole-client deletion lacks both pre-confirmation and immediate pre-delete OS-level browser-use checks.'
    Assert-ReleaseCheck ($deleteClientBody -match 'all legacy profile data[\s\S]*?Edge, Chrome,[\s\S]*?Brave, and Firefox[\s\S]*?logins,[\s\S]*?cookies,[\s\S]*?history,[\s\S]*?bookmarks,[\s\S]*?extensions,[\s\S]*?sessions[\s\S]*?cannot[\s\S]*?be undone') 'Whole-client deletion does not explicitly warn about permanent all-browser data loss.'
    $usesAuthorityPreservingCommit =
        $deleteClientBody -match 'boundTree\.CaptureNamespace\(initialRoot,[\s\S]*?PrepareNotesForClientChange\(clientName\)[\s\S]*?boundTree\.CaptureContents\(' -and
        $deleteClientBody -match 'RemoveClientPayloadPreservingDeleteAuthority\(' -and
        $deleteClientBody -match 'ClientTreeContainsOnlyDeleteAuthority\(\s*deleteRoot' -and
        $deleteClientBody -match 'boundTree\.PinAncestor\(quarantineBase,[\s\S]*?boundTree\.ProtectEmptyParent\(quarantineBase,\s*deleteDetails\)[\s\S]*?RemoveClientPayloadPreservingDeleteAuthority\([\s\S]*?boundTree\.MoveRoot\(quarantineRoot,\s*deleteDetails\)' -and
        $deleteClientBody -match 'GetFileAttributesW\(deleteRoot\.c_str\(\)\)[\s\S]*?liveRootVerifiedAbsent[\s\S]*?ERROR_FILE_NOT_FOUND[\s\S]*?ERROR_PATH_NOT_FOUND' -and
        $deleteClientBody -match 'GetFileAttributesW\(quarantineRoot\.c_str\(\)\)[\s\S]*?quarantineVerifiedAbsent[\s\S]*?ERROR_FILE_NOT_FOUND[\s\S]*?ERROR_PATH_NOT_FOUND' -and
        $deleteClientBody -match 'ClientTreeContainsOnlyDeleteAuthority\(\s*quarantineRoot,\s*deleteAuthority,\s*remainingDetails,\s*false,\s*&boundTree\)' -and
        $deleteClientBody -match 'boundTree\.RemoveRemaining\(' -and
        $deleteClientBody -notmatch 'MoveFileExW\(deleteRoot\.c_str\(\)|remove_all\(quarantineRoot'
    Assert-ReleaseCheck $usesAuthorityPreservingCommit 'Whole-client deletion does not preserve retry authority, atomically quarantine the exact validated root, and prove live/quarantine absence or metadata-only residue before reporting success.'
    Assert-ReleaseCheck ($deleteClientBody -match 'IsManagedClientDesktopShortcut' -and $deleteClientBody -match 'BrowserKind::Edge[\s\S]*?BrowserKind::Chrome[\s\S]*?BrowserKind::Brave[\s\S]*?BrowserKind::Firefox' -and $deleteClientBody -match 'GetClientDesktopShortcutCandidatePaths\(clientName,\s*browser\)' -and $deleteClientBody -match 'GetClientDesktopShortcutCandidatePaths\(clientName,\s*std::nullopt\)' -and $deleteClientBody -match 'DeleteOwnedShortcutSafely') 'Whole-client deletion does not remove only identity-bound verified current and all historical browser-qualified/neutral shortcut candidates, including the prior 32-bit neutral form.'
}
Assert-ReleaseCheck $vacuumBodyMatch.Success 'The cache-vacuum function could not be inspected.'
if ($vacuumBodyMatch.Success) {
    Assert-ReleaseCheck ([regex]::Matches($vacuumBodyMatch.Groups['body'].Value, 'ProbeClientProfilesInUse\(').Count -ge 2) 'Cache vacuum lacks both pre-confirmation and immediate pre-removal OS-level browser-use checks.'
}
Assert-ReleaseCheck $restoreAllBodyMatch.Success 'The whole-Sites restore function could not be inspected.'
if ($restoreAllBodyMatch.Success) {
    $restoreAllBody = $restoreAllBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ([regex]::Matches($restoreAllBody, 'ProbeAnySitesProfileInUse\(').Count -ge 3) 'Whole-Sites restore lacks initial, post-confirmation, and immediate pre-commit OS-level browser-use checks.'
    Assert-ReleaseCheck ($restoreAllBody -match 'if\s*\(!stageResult\.ok\(\)\)[\s\S]*?ProbeAnySitesProfileInUse\(profileUseError\)[\s\S]*?CommitStagedRestore') 'Whole-Sites restore can commit staged data without a final browser-use check.'
}
Assert-ReleaseCheck $exportAllBodyMatch.Success 'The whole-Sites backup function could not be inspected.'
if ($exportAllBodyMatch.Success) {
    $exportAllBody = $exportAllBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ([regex]::Matches($exportAllBody, 'ProbeBackupSelectionClosed\(\*selectedClients,\s*profileUseError\)').Count -eq 2 -and $exportAllBody -notmatch 'ProbeAnySitesProfileInUse\(' -and $exportAllBody -match 'ProbeBackupSelectionClosed\(\*selectedClients,\s*profileUseError\)[\s\S]*?GetSaveFileNameW[\s\S]*?recheckSelectedBrowsers\s*=\s*\[&\][\s\S]*?ProbeBackupSelectionClosed\(\*selectedClients,\s*profileUseError\)[\s\S]*?FindSelectedClientNotesForBackup\(\*selectedClients\)\s*&&\s*!recheckSelectedBrowsers\(\)[\s\S]*?flushNotes\(\)[\s\S]*?if\s*\(!recheckSelectedBrowsers\(\)\)[\s\S]*?RunArchiveTaskWithProgress') 'Backup must check only the captured clients before the picker, before flushing a selected notebook, and before compression.'
    Assert-ReleaseCheck ($exportAllBody -match 'ChooseBackupClients\(sourceDir\)[\s\S]*?if\s*\(!selectedClients\s*\|\|\s*selectedClients->empty\(\)\)\s*return;[\s\S]*?backupOptions\.selectedClientNames\s*=\s*\*selectedClients[\s\S]*?GetSaveFileNameW[\s\S]*?FreezeNotes\(\)[\s\S]*?flushNotes\(\)[\s\S]*?operationOptions\s*=\s*backupOptions[\s\S]*?CreateValidated7zBackup\([\s\S]*?operationOptions\)') 'Backup must preserve its explicit client selection, cancel without fallback, and flush/freeze Notes before archiving.'
}
Assert-ReleaseCheck $renameClientBodyMatch.Success 'The client rename function could not be inspected.'
if ($renameClientBodyMatch.Success) {
    Assert-ReleaseCheck ([regex]::Matches($renameClientBodyMatch.Groups['body'].Value, 'ProbeClientProfilesInUse\(').Count -ge 2) 'Client rename lacks both initial and immediate pre-rename OS-level browser-use checks.'
}
Assert-ReleaseCheck $archiveClientBodyMatch.Success 'The client archive function could not be inspected.'
if ($archiveClientBodyMatch.Success) {
    Assert-ReleaseCheck ($archiveClientBodyMatch.Groups['body'].Value -match 'ProbeClientProfilesInUse\([^;]*?ProfileUseState::NotInUse') 'Client archive does not fail closed when the underlying profile may be open in an external browser.'
}
Assert-ReleaseCheck $resolveStandardProfileBodyMatch.Success 'The legacy browser-binding function could not be inspected.'
if ($resolveStandardProfileBodyMatch.Success) {
    $resolveStandardProfileBody = $resolveStandardProfileBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($resolveStandardProfileBody -match 'ProbeExactBrowserProfileInUse\(clientRoot,\s*profileUseError\)[^;]*?ProfileUseState::NotInUse[\s\S]*?WriteDurableMarkerAtomically') 'A legacy Chromium binding marker can be written without a fresh exact-root OS browser-use check.'
    Assert-ReleaseCheck ($resolveStandardProfileBody -notmatch 'ProbeClientProfilesInUse\(clientName') 'Legacy-root binding incorrectly blocks an independent browser slot already open for the same client.'
}
Assert-ReleaseCheck ($source -match 'NormalizeLegacyZipStaging[\s\S]*?FILE_ATTRIBUTE_REPARSE_POINT[\s\S]*?FILE_ATTRIBUTE_DIRECTORY[\s\S]*?CtBackup::Detail::IsValidClientDirectoryName') 'Legacy ZIP restore does not require every direct Sites item to be a safe, valid client directory.'
Assert-ReleaseCheck ($source -match 'COM\(\?:\[1-9\]\|\\\\u00B9\|\\\\u00B2\|\\\\u00B3\)[\s\S]*?LPT\(\?:\[1-9\]\|\\\\u00B9\|\\\\u00B2\|\\\\u00B3\)') 'Legacy ZIP entry validation does not reject Windows superscript COM/LPT device aliases.'
Assert-ReleaseCheck ($inProcSource -match 'suffix==L''\\x00B9''[\s\S]*?suffix==L''\\x00B2''[\s\S]*?suffix==L''\\x00B3''') 'In-process 7z path validation does not reject Windows superscript COM/LPT device aliases.'
Assert-ReleaseCheck ($source -match 'labelLength\s*>\s*63') 'Favicon domain labels are not strictly validated.'
Assert-ReleaseCheck ($source -match 'GetCurrentExecutablePath') 'Executable-path discovery can silently truncate long paths.'
Assert-ReleaseCheck ($source -match 'CreateProcessW\(exePath\.c_str\(\)') 'Browser launch does not supply an explicit application path.'
Assert-ReleaseCheck ($source -match 'EnumClientWindowsCallback[\s\S]*?GetWindow\(hWnd,\s*GW_OWNER\)[\s\S]*?WS_EX_TOOLWINDOW\s*\|\s*WS_EX_NOACTIVATE') 'Browser-owned autofill and suggestion popups can be mistaken for client windows.'
Assert-ReleaseCheck $clientWindowCallbackBodyMatch.Success 'The client-window enumeration callback could not be inspected.'
if ($clientWindowCallbackBodyMatch.Success) {
    $clientWindowCallbackBody = $clientWindowCallbackBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($clientWindowCallbackBody -match 'GetWindowThreadProcessId\(hWnd,\s*&processId\)' -and $clientWindowCallbackBody -match 'search->pid\s*!=\s*0\s*&&\s*processId\s*==\s*search->pid' -and $clientWindowCallbackBody -notmatch 'clientName|GetWindowTextW|_wcsicmp') 'Browser-window discovery can fall back from the retained process ID to a title or client-name guess.'
}
Assert-ReleaseCheck ($source -match 'FindClientWindows\(DWORD\s+pid,[^;{}]*\)\s*\{[\s\S]*?\(void\)clientName;[\s\S]*?\(void\)browser;[\s\S]*?ClientWindowSearch\s+search\{pid,\s*\{\}\};[\s\S]*?EnumWindows\(EnumClientWindowsCallback') 'Client-window discovery is not driven solely by the retained browser process ID.'
Assert-ReleaseCheck $openClientFolderBodyMatch.Success 'The client-folder shell action could not be inspected.'
if ($openClientFolderBodyMatch.Success) {
    $openClientFolderBody = $openClientFolderBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($openClientFolderBody -match 'const\s+fs::path\s+target\s*=\s*GetProfileDirFromName\(name\)' -and $openClientFolderBody -match 'target\.empty\(\)\s*\|\|\s*!IsSafeExistingDirectory\(target\)[\s\S]*?return;' -and $openClientFolderBody -notmatch 'Sites') 'Opening a client folder can silently fall back from an invalid selection to another directory.'
    Assert-ReleaseCheck ($openClientFolderBody -match 'if\s*\(\s*!ShellExecuteExW\(&executeInfo\)\s*\|\|[\s\S]*?executeInfo\.hInstApp\)\s*<=\s*32\s*\)[\s\S]*?MessageBoxW') 'Opening a client folder can report success without checking the shell launch result.'
}
Assert-ReleaseCheck $managerActionMatch.Success 'The Manage clients menu and its target guards could not be inspected.'
if ($managerActionMatch.Success) {
    $menu = $managerActionMatch.Groups['menu'].Value
    $identity = $managerActionMatch.Groups['ident'].Value
    $actions = $managerActionMatch.Groups['actions'].Value
    Assert-ReleaseCheck ($identity -match '!s.focus.empty\(\) && !IsClientArchived\(s.focus\) && TryGetSafeClientProfilePath\(s.focus,path\)' -and $identity -match 'client_links::DirectoryIdentity\(path,id\) && client_links::Same\(id,s.panel->identity\)') 'Client actions need an existing visible folder with the same identity as the selected row.'
    Assert-ReleaseCheck ($actions -match '!SameFolder\(s\)[\s\S]*?!guard.CaptureNamespace\(folder,why\)[\s\S]*?return;[\s\S]*?menu.Build\(' -and $actions -match 'TrackPopupMenuEx[\s\S]*?!client_links::Equal\(s.focus,name\)[\s\S]*?!guard.Verify\(why\) \|\| !SameFolder\(s\)[\s\S]*?return;[\s\S]*?EndDialog\(dlg,command\)') 'The selected client must be checked both before and after tracking its menu.'
    Assert-ReleaseCheck ($menu -match 'const bool closed\s*=\s*!IsClientActiveAnyBrowser\(name\)' -and $actions -match 'IsClientActiveAnyBrowser\(name\)[\s\S]*?return;') 'Recheck that the client is closed after choosing a maintenance command.'
    foreach ($commandId in @('IDM_CTX_RENAME_PROFILE', 'IDM_CTX_ARCHIVE_PROFILE', 'IDM_CTX_VACUUM_PROFILE', 'IDM_CTX_DELETE_PROFILE')) {
        Assert-ReleaseCheck ($menu -match ('Add\(root,' + $commandId + ',L"[^"]+",closed,') -and $actions -match ('command==' + $commandId + '\b')) "The $commandId menu action must be disabled for open clients."
    }
    Assert-ReleaseCheck ($menu -match 'Add\(root,IDM_CTX_RESET_PROFILE,L"[^"]+",false,' -and $actions -match 'if\(command==IDM_CTX_RESET_PROFILE\)return;') 'The unavailable reset action must stay disabled.'
    Assert-ReleaseCheck ($menu -match 'Add\(icons,IDM_CTX_SET_PROFILE_ICON,' -and $menu -match 'Add\(root,IDM_CTX_CREATE_SHORTCUT,' -and $menu -match 'Add\(icons,IDM_CTX_FETCH_ICON,' -and $menu -match 'Add\(icons,IDM_CTX_REMOVE_ICON,[^\r\n]*IsSafeExistingRegularFile\(folder/L"client.ico"\)') 'The guarded icon and shortcut commands must only offer icon removal for a safe existing file.'
}
Assert-ReleaseCheck ($source -match 'ApplyWindowIcons[\s\S]*?if\s*\(!forceNotify\s*&&\s*!iconChanged\)\s*\r?\n\s*return\s+iconsApplied;') 'Unchanged browser icons can still force repeated frame redraws.'
Assert-ReleaseCheck ($source -match 'WatcherThread[\s\S]*?assigned->second\.signature\s*!=\s*identitySignature[\s\S]*?const\s+bool\s+iconsApplied\s*=\s*ApplyWindowIcons\(ew,\s*hSmall,\s*hBig\)[\s\S]*?const\s+bool\s+identityApplied\s*=[\s\S]*?if\s*\(iconsApplied\s*&&\s*identityApplied\)\s*\r?\n\s*assignedWindowIdentities\[ew\]\s*=\s*expectedIdentity') 'The watcher can cache a browser identity that was not fully applied, preventing transient failures from being retried.'
Assert-ReleaseCheck ($source -match 'sleep_for\(std::chrono::milliseconds\(500\)\)') 'The browser watcher polling interval has returned to the disruptive 200 ms loop.'
Assert-ReleaseCheck ($source -match 'IDC_BTN_RESTORE_TABS') 'The Restore tabs footer control is missing.'
Assert-ReleaseCheck ($source -match 'DrawRestoreTabsToggle') 'The Restore tabs control no longer follows the themed owner-draw path.'
Assert-ReleaseCheck ($source -match '#include\s+"ConfigPersistence\.h"' -and $appProjectText -match '<ClCompile\s+Include="ConfigPersistence\.cpp"\s*/>' -and $appProjectText -match '<ClInclude\s+Include="ConfigPersistence\.h"\s*/>') 'The atomic configuration persistence module is not integrated into the application build.'
Assert-ReleaseCheck ($source -match 'static\s+bool\s+SaveConfigMutations\([^;{}]*\)\s*\{[\s\S]*?config_persistence::ApplyIniMutationsAtomically\(\s*g_sConfigPath,\s*mutations,\s*&details\)') 'Saved settings do not route through the atomic configuration mutation helper.'
Assert-ReleaseCheck $saveRestoreTabsBodyMatch.Success 'The Restore tabs persistence function could not be inspected.'
if ($saveRestoreTabsBodyMatch.Success) {
    $saveRestoreTabsBody = $saveRestoreTabsBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($saveRestoreTabsBody -match 'if\s*\(expectedOriginal\)[\s\S]*?SaveClientListSnapshot\(L"restore_tabs",\s*L"disabled_count",\s*L"disabled_client"[\s\S]*?\*expectedOriginal,\s*disabledClients,\s*observedChanged\)' -and $saveRestoreTabsBody -match 'SaveConfigMutations\(L"Restore tabs preference",\s*mutations\)') 'Restore-tabs maintenance must use an expected original snapshot; the no-snapshot compatibility path must remain inside an atomic transaction.'
    Assert-ReleaseCheck ($saveRestoreTabsBody -notmatch 'WritePrivateProfileStringW') 'Restore tabs persistence bypasses the shared atomic configuration transaction.'
}
Assert-ReleaseCheck ($configPersistenceHeader -match 'ApplyIniMutationsAtomically') 'The configuration persistence interface does not expose atomic multi-key mutation.'
Assert-ReleaseCheck $prepareUnicodeIniStageBodyMatch.Success 'The staged-configuration Unicode preparation helper could not be inspected.'
if ($prepareUnicodeIniStageBodyMatch.Success) {
    $prepareUnicodeIniStageBody =
        $prepareUnicodeIniStageBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck `
        ($prepareUnicodeIniStageBody -match '0xFF\s*&&\s*original\[1\]\s*==\s*0xFE[\s\S]*?0x00\s*&&\s*original\[3\]\s*==\s*0x00' -and
         $prepareUnicodeIniStageBody -match '0x00\s*&&\s*original\[1\]\s*==\s*0x00[\s\S]*?0xFE\s*&&\s*original\[3\]\s*==\s*0xFF' -and
         $prepareUnicodeIniStageBody -match 'unsupported UTF-32' -and
         $prepareUnicodeIniStageBody -match '\(original\.size\(\)\s*-\s*2\)\s*%\s*sizeof\(wchar_t\)\s*!=\s*0' -and
         $prepareUnicodeIniStageBody -match 'if\s*\(codeUnit\s*==\s*0\)' -and
         $prepareUnicodeIniStageBody -match 'unpaired surrogate[\s\S]*?ERROR_NO_UNICODE_TRANSLATION' -and
         $prepareUnicodeIniStageBody -match 'sourceCodePage\s*=\s*CP_ACP' -and
         $prepareUnicodeIniStageBody -match '0xEF[\s\S]*?0xBB[\s\S]*?0xBF[\s\S]*?sourceCodePage\s*=\s*CP_UTF8' -and
         ([regex]::Matches($prepareUnicodeIniStageBody, 'MultiByteToWideChar\(\s*\r?\n?\s*sourceCodePage,\s*MB_ERR_INVALID_CHARS').Count -ge 2) -and
         $prepareUnicodeIniStageBody -match 'converted\.find\(L''\\0''\)\s*!=\s*std::wstring::npos' -and
         $prepareUnicodeIniStageBody -match 'unicodeBom\[\]\s*=\s*\{0xFF,\s*0xFE\}[\s\S]*?WriteAll\(file,\s*unicodeBom') `
        'Staged configuration migration must reject UTF-32, odd UTF-16, embedded NULs, unpaired surrogates, and invalid byte sequences while normalizing ANSI/UTF-8 BOM input to UTF-16LE BOM.'
}
Assert-ReleaseCheck ($configPersistenceSource -match 'PinConfigAncestors\(configPath,\s*ancestry,\s*original,\s*errorDetails,\s*allowCreate\s*\?\s*creationAnchors\s*:\s*std::span<const std::wstring_view>\{\}\)') 'An existing-only write must never enable sibling fallback for a missing target.'
Assert-ReleaseCheck $mutateIniFileBodyMatch.Success 'The atomic INI mutation helper could not be inspected for Unicode preparation ordering.'
Assert-ReleaseCheck ($configPersistenceSource -match 'bool\s+MutateIniFileAtomically\([^;{}]*\)\s*\{\s*return\s+MutateFileAtomically\(configPath,\s*mutation,\s*true,\s*kMaximumIniMigrationBytes,\s*true,\s*errorDetails\);' -and $configPersistenceSource -match 'bool\s+MutateRawFileAtomically\([^;{}]*\)\s*\{\s*return\s+MutateFileAtomically\(path,\s*mutation,\s*false,\s*maximumBytes,\s*allowCreate,\s*errorDetails,\s*creationAnchors\);') 'INI and raw file updates must share the atomic publisher while preserving their distinct encoding, size, and creation policies.'
if ($mutateIniFileBodyMatch.Success) {
    $mutateIniFileBody = $mutateIniFileBodyMatch.Groups['body'].Value
    $prepareUnicodeStageOffset = $mutateIniFileBody.IndexOf(
        'PrepareUnicodeIniStage(stagedPath, errorDetails)',
        [StringComparison]::Ordinal
    )
    $invokeIniMutationOffset = $mutateIniFileBody.IndexOf(
        'mutated = mutation(stagedPath, mutationError)',
        [StringComparison]::Ordinal
    )
    Assert-ReleaseCheck `
        ($mutateIniFileBody -match 'if\s*\(normalizeIni\s*&&\s*!PrepareUnicodeIniStage' -and
         $prepareUnicodeStageOffset -ge 0 -and
         $invokeIniMutationOffset -gt $prepareUnicodeStageOffset) `
        'The staged INI can be mutated before its encoding is safely normalized to UTF-16LE.'
}
Assert-ReleaseCheck ($configPersistenceSource -match 'budget\s*=\s*configPath\.filename\(\)\.native\(\)\.size\(\)' -and $configPersistenceSource -match 'sibling_stage_name::Build' -and $configPersistenceSource -match 'NewConfigStageName\(configPath,\s*attempt,\s*stagedPath' -and $configPersistenceSource -match 'CreateFileW\([\s\S]*?stagedPath\.c_str\(\)[\s\S]*?CREATE_NEW' -and $configPersistenceSource -match 'mutation\(stagedPath,\s*mutationError\)' -and $configPersistenceSource -match 'FlushRegularFile\(stagedPath,\s*errorDetails\)' -and $configPersistenceSource -match 'if\(expected\.missing\)[\s\S]*?MoveFileExW\(stagedPath\.c_str\(\),configPath\.c_str\(\),MOVEFILE_WRITE_THROUGH\)[\s\S]*?SameConfigSnapshot\(staged,installed\)' -and $configPersistenceSource -notmatch 'MOVEFILE_REPLACE_EXISTING') 'Configuration updates must use an exclusively reserved, length-bounded sibling, flush it, use a no-replace commit for an initially missing destination, and verify the installed file is still the captured stage.'
Assert-ReleaseCheck ($mutateIniFileBodyMatch.Success -and $mutateIniFileBodyMatch.Groups['body'].Value -match 'CaptureConfigSnapshot\(configPath,\s*expected[\s\S]*?mutation\(stagedPath,\s*mutationError\)[\s\S]*?CaptureConfigSnapshot\(configPath,\s*current[\s\S]*?SameConfigSnapshot\(expected,\s*current\)[\s\S]*?PublishConfigReplacement\(configPath,stagedPath,displaced,current\)' -and $configPersistenceSource -match 'ReplaceFileW\(config\.c_str\(\),staged\.c_str\(\),backup\.c_str\(\)' -and $mutateIniFileBodyMatch.Groups['body'].Value -match 'CaptureConfigSnapshot\(displaced,previous[\s\S]*?CaptureConfigSnapshot\(configPath,installed[\s\S]*?SameConfigSnapshot\(expected,previous\)[\s\S]*?SameConfigSnapshot\(staged,installed\)' -and $mutateIniFileBodyMatch.Groups['body'].Value -match 'SameConfigSnapshot\(staged,installed\)[\s\S]*?ReplaceFileW\(configPath\.c_str\(\),displaced\.c_str\(\),rollbackDisplaced\.c_str\(\)' -and $configPersistenceSource -match 'DeleteMatchingConfigSnapshot[\s\S]*?FileDispositionInfo') 'Configuration commits must compare identities and bytes, retain the displaced object during native replacement, validate both installed and displaced data, and restrict rollback/cleanup to their captured objects.'
Assert-ReleaseCheck ($configPersistenceSource -match 'WritePrivateProfileStringW\(mutation\.section\.c_str\(\),\s*key,\s*value,\s*\r?\n?\s*stagedPath\.c_str\(\)\)' -and $configPersistenceSource -notmatch 'WritePrivateProfileStringW\([^;]*configPath\.c_str\(\)') 'INI mutations are not confined to the staged configuration file.'
Assert-ReleaseCheck $clearClientIconCacheBodyMatch.Success 'The client icon-cache invalidation function could not be inspected.'
if ($clearClientIconCacheBodyMatch.Success) {
    $clearClientIconCacheBody = $clearClientIconCacheBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($clearClientIconCacheBody -match 'lock_guard<std::mutex>\s+lifecycleLock\(g_watcherLifecycleMutex\)[\s\S]*?watcherQuiescent\s*=\s*!g_isWatcherRunning\.load\(\)[\s\S]*?RetireCachedIcons\([^;]*\)[\s\S]*?if\s*\(watcherQuiescent\)\s*\r?\n?\s*DestroyRetiredIconsForClientLocked' -and $clearClientIconCacheBody -notmatch 'IsClientActiveAnyBrowser') 'Client icon-cache invalidation can destroy HICONs while the watcher may still hold a raw handle from a stale active-profile snapshot.'
}
Assert-ReleaseCheck $toggleRestoreTabsBodyMatch.Success 'The Restore-tabs toggle function could not be inspected.'
if ($toggleRestoreTabsBodyMatch.Success) {
    $toggleRestoreTabsBody = $toggleRestoreTabsBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($toggleRestoreTabsBody -match 'const\s+std::wstring\s+clientName\s*=\s*GetSelectedClientNameSanitized[\s\S]*?const\s+BrowserKind\s+browser\s*=\s*GetBrowserForCurrentSelection[\s\S]*?MakeClientBrowserPreferenceKey\(clientName,\s*browser\)[\s\S]*?SaveRestoreTabsPreference\(preferenceKey,\s*disabled\)' -and $toggleRestoreTabsBody -notmatch 'g_clientsWithoutTabRestore\s*=|g_clientsWithoutTabRestore\.(?:push_back|erase|clear)') 'The Restore-tabs toggle must capture the selected client/browser and commit its delta without speculative live collection changes.'
}
Assert-ReleaseCheck ($saveRestoreTabsPreferenceBodyMatch.Success -and $saveRestoreTabsPreferenceBodyMatch.Groups['body'].Value -match 'MutateIniFileAtomically\([\s\S]*?GetPrivateProfileStringW\([\s\S]*?stagedPath\.c_str\(\)[\s\S]*?EqualIgnoringCase\(value,\s*preferenceKey\)[\s\S]*?WritePrivateProfileStringW\([\s\S]*?stagedPath\.c_str\(\)' -and $saveRestoreTabsPreferenceBodyMatch.Groups['body'].Value -match 'if\s*\(saved\)\s*\{[\s\S]*?g_clientsWithoutTabRestore\s*=\s*std::move\(committed\)') 'Restore-tabs retry must merge only its captured key into current staged settings and publish the resulting live collection only after a successful commit.'
Assert-ReleaseCheck $togglePinBodyMatch.Success 'The client pin toggle function could not be inspected.'
if ($togglePinBodyMatch.Success) {
    $togglePinBody = $togglePinBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($togglePinBody -match 'const\s+std::wstring\s+clientName\s*=\s*GetSelectedClientNameSanitized[\s\S]*?const\s+bool\s+pin\s*=\s*!IsClientPinned\(clientName\)[\s\S]*?SaveClientPreferenceDelta\(clientName,\s*pin,\s*std::nullopt\)' -and $togglePinBody -notmatch 'g_pinnedClients\s*=|g_pinnedClients\.(?:push_back|erase|clear)') 'Pin/unpin must capture its client and desired state without replacing or speculatively mutating the live pinned collection.'
}
Assert-ReleaseCheck ($clientPreferenceDeltaBodyMatch.Success -and $clientPreferenceDeltaBodyMatch.Groups['body'].Value -match 'MutateIniFileAtomically\([\s\S]*?MutateStagedClientList\([\s\S]*?L"archived"[\s\S]*?MutateStagedClientList\([\s\S]*?L"pinned"' -and $clientPreferenceDeltaBodyMatch.Groups['body'].Value -match 'if\s*\(saved\)\s*\{[\s\S]*?g_pinnedClients\s*=\s*std::move\(committedPinned\)[\s\S]*?g_archivedClients\s*=\s*std::move\(committedArchived\)') 'Client preference deltas must update current staged pinned/archived lists together and publish memory only after atomic success.'
Assert-ReleaseCheck $finishPinnedDragBodyMatch.Success 'The pinned-client drag persistence helper could not be inspected.'
if ($finishPinnedDragBodyMatch.Success) {
    $finishPinnedDragBody = $finishPinnedDragBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($finishPinnedDragBody -match 'snapshotValid\s*=\s*g_bPinnedDragSnapshotValid[\s\S]*?if\s*\(!snapshotValid\)[\s\S]*?if\s*\(SavePinnedClients\(&originalPinnedClients,\s*&observedChanged\)\)[\s\S]*?g_pinnedClients\s*=\s*observedChanged\s*\?\s*std::move\(\*observedChanged\)[\s\S]*?std::move\(originalPinnedClients\)') 'Pinned drag must compare the pre-drag saved snapshot, refuse stale replacement, and retain a validated newer list or restore the original live order on failure.'
}
Assert-ReleaseCheck ($source -match 'kind\s*==\s*MainDragKind::PinnedClient[\s\S]*?g_pinnedClientsBeforeDrag\s*=\s*g_pinnedClients[\s\S]*?g_bPinnedDragSnapshotValid\s*=\s*true' -and $source -match 'case\s+WM_CAPTURECHANGED:[\s\S]*?FinishPinnedDragPersistence\(savePinnedOrder\)' -and $source -match 'static\s+bool\s+FinishMainDrag\([^;{}]*\)\s*\{[\s\S]*?FinishPinnedDragPersistence\(savePinnedOrder\)') 'Pinned drag setup, normal completion, and capture-loss completion are not all routed through rollback-capable persistence.'
Assert-ReleaseCheck $qaReorderPinnedBodyMatch.Success 'The QA pinned-client reorder handler could not be inspected.'
if ($qaReorderPinnedBodyMatch.Success) {
    $qaReorderPinnedBody = $qaReorderPinnedBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($qaReorderPinnedBody -match 'originalPinnedClients\s*=\s*g_pinnedClients[\s\S]*?if\s*\(!SavePinnedClients\(&originalPinnedClients,\s*&observedChanged\)\)[\s\S]*?g_pinnedClients\s*=\s*observedChanged\s*\?\s*std::move\(\*observedChanged\)[\s\S]*?originalPinnedClients[\s\S]*?return\s+FALSE') 'QA pinned reorder must compare its original snapshot and leave a validated newer list or original live state on refusal.'
}
Assert-ReleaseCheck ($source -match 'ShowPinnedClientOptionsMenu[\s\S]*?L"Select client"[\s\S]*?L"Restore tabs"') 'Pinned clients have no route for selecting or changing Restore tabs before launch.'
Assert-ReleaseCheck ($source -match 'MovePinnedClientForDrag[\s\S]*?SavePinnedClients\(&originalPinnedClients,\s*&observedChanged\)') 'Pinned clients cannot be reordered and safely persisted by dragging.'
Assert-ReleaseCheck ($source -match 'SaveClientListSnapshot\([^;{}]*\)\s*\{[\s\S]*?ReadStagedClientList\([\s\S]*?current\s*!=\s*expectedOriginal[\s\S]*?\*observedChanged\s*=\s*current[\s\S]*?return\s+false' -and $source -match 'ownsUnsavedDragOrder[\s\S]*?g_pinnedClients\s*==\s*g_pinnedClientsExpectedDuringDrag[\s\S]*?std::is_permutation[\s\S]*?expectedClients\s*=\s*ownsUnsavedDragOrder\s*\?\s*g_pinnedClientsBeforeDrag\s*:\s*originalClients[\s\S]*?SavePinnedClients\(&expectedClients,\s*&observedChanged\)' -and $source -match 'SaveArchivedClients\(&originalClients,\s*&observedChanged\)' -and $source -match 'SaveRestoreTabsPreferences\(&storedClients,\s*&observedChanged\)') 'Pruning and whole-list reordering must compare their captured saved snapshot before replacing membership; only a known unsaved drag permutation may use its pre-drag baseline.'
Assert-ReleaseCheck ($source -match 'MoveSessionTabForDrag[\s\S]*?g_sessions\.erase[\s\S]*?g_sessions\.insert') 'Open client tabs cannot be reordered by dragging.'
Assert-ReleaseCheck ($source -match 'GetClipboardWebUrl[\s\S]*?IsValidWebUrl[\s\S]*?Open copied link') 'Pinned clients cannot safely open a copied website link.'
Assert-ReleaseCheck ($source -match 'CoCreateInstance\(CLSID_ShellLink[\s\S]*?SetIconLocation[\s\S]*?--client') 'Customer-icon desktop shortcuts are not created as client launchers.'
Assert-ReleaseCheck ($source -match 'IsManagedClientDesktopShortcut[\s\S]*?SameExecutablePath[\s\S]*?expectedArguments\s*==\s*argumentText') 'Safe rename can no longer distinguish a ctSpaces-created shortcut from an unrelated Desktop file.'
Assert-ReleaseCheck $managedClientShortcutVerifierBodyMatch.Success 'The managed client-shortcut verifier is not declared noexcept.'
if ($managedClientShortcutVerifierBodyMatch.Success) {
    $managedClientShortcutVerifierBody =
        $managedClientShortcutVerifierBodyMatch.Groups['body'].Value
    $managedTargetBufferOffset = $managedClientShortcutVerifierBody.IndexOf(
        'std::vector<wchar_t> targetText(32768', [StringComparison]::Ordinal
    )
    $managedArgumentBufferOffset = $managedClientShortcutVerifierBody.IndexOf(
        'std::vector<wchar_t> argumentText(32768', [StringComparison]::Ordinal
    )
    $managedShellLinkOffset = $managedClientShortcutVerifierBody.IndexOf(
        'IShellLinkW *link = nullptr', [StringComparison]::Ordinal
    )
    Assert-ReleaseCheck `
        ($managedClientShortcutVerifierBody -match 'try\s*\{[\s\S]*?catch\s*\(\.\.\.\)\s*\{[\s\S]*?return\s+false\s*;' -and
         $managedTargetBufferOffset -ge 0 -and
         $managedArgumentBufferOffset -ge 0 -and
         $managedShellLinkOffset -gt $managedTargetBufferOffset -and
         $managedShellLinkOffset -gt $managedArgumentBufferOffset -and
         $source -match 'IsManagedClientDesktopShortcutForClient\([^;{}]*\)\s*noexcept\s*\{') `
        'Managed shortcut verification can throw through recovery or allocate its 32K buffers after acquiring COM pointers.'
}
Assert-ReleaseCheck ($source -match 'IsDesktopDropPoint[\s\S]*?CreateClientDesktopShortcut\(desktopShortcutClient,\s*g_selectedBrowser\)') 'Dropping a pinned client on the Desktop no longer creates its one client-only shortcut for the selected browser.'
Assert-ReleaseCheck ($settingsShortcutCommandBodyMatch.Success -and $settingsShortcutCommandBodyMatch.Groups['body'].Value -match 'CreateClientDesktopShortcut\(clientName,\s*GetBrowserForCurrentSelection\(\)\)' -and $source -match 'GetShortBrowserName\(GetBrowserForCurrentSelection\(\)\)' -and $managerSource -match 'case IDM_CTX_CREATE_SHORTCUT:\s*CreateClientDesktopShortcut\(s.focus,s.browser\)' -and $managerSource -match 'ShortName\(s.browser\)') 'The desktop shortcut must use the client and browser shown in its originating window.'
Assert-ReleaseCheck ($source -match 'CreateClientDesktopShortcut\(const\s+std::wstring\s*&clientName,\s*\r?\n?\s*std::optional<BrowserKind>\s+browser') 'Client shortcuts cannot retain a strict selected-browser identity while recognizing historical browser-neutral launchers.'
Assert-ReleaseCheck $clientShortcutBodyMatch.Success 'The client Desktop shortcut function could not be inspected.'
if ($clientShortcutBodyMatch.Success) {
    $clientShortcutBody = $clientShortcutBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($clientShortcutBody -match '!IsExistingClientProfile\(clientName\)\s*\|\|\s*IsClientArchived\(clientName\)' -and $clientShortcutBody -match 'GetClientDesktopShortcutPath\(clientName\)' -and $clientShortcutBody -notmatch 'GetClientDesktopShortcutPath\(clientName,') 'Client shortcut creation is not confined to a visible existing client and the exact <Client>.lnk path.'
    Assert-ReleaseCheck ($clientShortcutBody -match 'if\s*\(browser\)\s*\{[\s\S]*?arguments\s*\+=\s*L" --browser "[\s\S]*?GetBrowserId\(\*browser\)' -and $clientShortcutBody -match 'if\s*\(SUCCEEDED\(result\)\s*&&\s*browser\)[\s\S]*?GetClientAppUserModelId\(clientName,\s*\*browser\)') 'The one client-only shortcut does not preserve the exact selected-browser argument and AppUserModelID.'
    Assert-ReleaseCheck ($clientShortcutBody -match 'shortcutAttributes\s*!=\s*INVALID_FILE_ATTRIBUTES\s*&&\s*!IsManagedClientDesktopShortcutForClient\(\*shortcutPath,\s*clientName\)[\s\S]*?left it unchanged' -and $clientShortcutBody -match 'TryMakeUniqueSiblingStagePath\(\*shortcutPath,\s*L"stage\.lnk"' -and $clientShortcutBody -match 'IsManagedClientDesktopShortcut\(stagingPath,\s*clientName,\s*browser\)' -and $clientShortcutBody -match 'ownsClient[\s\S]*?IsManagedClientDesktopShortcutForClient' -and $clientShortcutBody -match 'ownsSelectedBrowser[\s\S]*?IsManagedClientDesktopShortcut\(candidate,\s*clientName,[\s\S]*?browser\)' -and $clientShortcutBody -match 'CommitStagedOwnedShortcut\(stagingPath,\s*\*shortcutPath,\s*ownsClient,[\s\S]*?&ownsSelectedBrowser\)' -and $clientShortcutBody -match 'retireHistoricalShortcut[\s\S]*?GetClientDesktopShortcutCandidatePaths\([\s\S]*?candidateBrowser[\s\S]*?GetClientDesktopShortcutCandidatePaths\(clientName,\s*std::nullopt\)' -and $clientShortcutBody -match 'RemoveSafeStagingFile\(stagingPath\)' -and $clientShortcutBody -notmatch 'MOVEFILE_REPLACE_EXISTING') 'Client shortcuts are not safely retargeted at one same-client path, strictly reverified for the selected browser, cleaned of verified historical links, and protected from unrelated same-named files.'
}
Assert-ReleaseCheck `
    ($renameClientBodyMatch.Success -and
     $renameClientBodyMatch.Groups['body'].Value -match 'appendShortcutToRename[\s\S]*?GetClientDesktopShortcutCandidatePaths\(oldName,\s*std::nullopt\)' -and
     $renameClientBodyMatch.Groups['body'].Value -match 'oldCanonicalPath\s*=\s*GetClientDesktopShortcutPath\(oldName\)[\s\S]*?if\s*\(!preferredChosen\)[\s\S]*?browser\s*==\s*g_selectedBrowser' -and
     $renameClientBodyMatch.Groups['body'].Value -match 'newShortcutPath\s*=\s*GetClientDesktopShortcutPath\(newName\)[\s\S]*?QuarantineOwnedShortcut[\s\S]*?CreateClientDesktopShortcut\(\s*\r?\n?\s*newName,\s*browserToRecord[\s\S]*?if\s*\(readyToCreate\)[\s\S]*?for\s*\(size_t\s+index\s*=\s*0;\s*index\s*<\s*shortcutsToRename\.size\(\)') `
    'Rename does not deterministically collapse verified canonical and historical links to exactly one <NewClient>.lnk after a successful commit, including case-only rename.'
Assert-ReleaseCheck ($source -match 'WM_COPYDATA[\s\S]*?ProcessClientLaunchRequest') 'Client shortcuts cannot hand off to an already-running launcher.'
Assert-ReleaseCheck ($renameClientBodyMatch.Success -and $renameClientBodyMatch.Groups['body'].Value -match 'originalNamespace\.CaptureNamespace\(oldPath,[\s\S]*?PrepareNotesForClientChange\(oldName\)[\s\S]*?originalNamespace\.MoveRoot\(newPath,[\s\S]*?MutateIniFileAtomically\([\s\S]*?ReadStagedClientList\([\s\S]*?ReplaceClientName\(replacement,\s*oldName,\s*newName\)[\s\S]*?WriteStagedClientListSnapshot\([\s\S]*?renameSavedList\(L"pinned"[\s\S]*?renameSavedList\(L"archived"[\s\S]*?renameSavedList\(L"restore_tabs"[\s\S]*?if\s*\(settingsSaved\)\s*\{[\s\S]*?g_pinnedClients\s*=\s*std::move\(committedPinned\)[\s\S]*?g_clientsWithoutTabRestore\s*=\s*std::move\(committedRestore\)') 'Safe client rename must bind its profile before flushing notes, migrate only its captured name in current staged lists, and publish the prepared memory lists only after one atomic commit.'
Assert-ReleaseCheck ($archiveClientBodyMatch.Success -and $archiveClientBodyMatch.Groups['body'].Value -match 'SaveClientPreferenceDelta\(clientName,\s*false,\s*true\)') 'Archiving must atomically add its captured client to the current archived list and remove only that client from pins.'
Assert-ReleaseCheck ($source -match 'UpdateClientsComboBox[\s\S]*?!IsClientArchived\(clientName\)') 'Archived clients are not hidden from the normal client list.'
Assert-ReleaseCheck ($restoreArchivedClientBodyMatch.Success -and $restoreArchivedClientBodyMatch.Groups['body'].Value -match 'const\s+std::wstring\s+restoredClientName\s*=\s*restoredName[\s\S]*?SaveClientPreferenceDelta\(restoredClientName,\s*std::nullopt,\s*false\)[\s\S]*?UpdateClientsComboBox\(\)') 'Restore must remove only its captured client from current archived settings before refreshing the normal client list.'
Assert-ReleaseCheck ($source -match 'client_title_first[\s\S]*?g_bClientTitleFirst[\s\S]*?GetBrowserPageTitle') 'The optional client-first browser title setting is missing.'
Assert-ReleaseCheck ($source -match 'constexpr\s+wchar_t\s+LAUNCHER_APP_USER_MODEL_ID\[\]\s*=\s*L"ctSpaces\.launcher"' -and $source.IndexOf('SetCurrentProcessExplicitAppUserModelID(LAUNCHER_APP_USER_MODEL_ID)') -ge 0 -and $source.IndexOf('SetCurrentProcessExplicitAppUserModelID(LAUNCHER_APP_USER_MODEL_ID)') -lt $source.IndexOf('if (!InitInstance(hInstance, nCmdShow))')) 'The launcher does not establish its stable explicit AppUserModelID before creating the main window.'
Assert-ReleaseCheck ($source -match 'SetWindowAppId\(\s*g_hGui,\s*LAUNCHER_APP_USER_MODEL_ID,\s*fs::path\(\),\s*\r?\n?\s*fs::path\(\),\s*false\)') 'The main launcher HWND AppUserModelID is not explicitly set and verified without a premature taskbar refresh.'
Assert-ReleaseCheck ($source -match 'const\s+bool\s+previousValue\s*=\s*g_bClientTitleFirst\.load\(\)[\s\S]*?if\s*\(!SaveClientTitlePreference\(\)\)\s*\{[\s\S]*?g_bClientTitleFirst\s*=\s*previousValue[\s\S]*?\}\s*else\s*\{[\s\S]*?EnsureWatcherIsRunning\(\)') 'The live title toggle does not rollback failed persistence and restart the watcher only after a successful save.'
Assert-ReleaseCheck ($browserTitleHeader -match 'edgeBrandSuffixes' -and $browserTitleHeader.Contains('L" - Microsoft Edge"') -and $browserTitleHeader.Contains('L" - Microsoft\u200BEdge"') -and $browserTitleHeader.Contains('L" \u2014 Mozilla Firefox"') -and $browserTitleHeader -match 'profileMarker\s*=\s*L" - Profile "' -and $browserTitleHeader -notmatch '[^\x00-\x7F]') 'Browser-title normalization does not use exact, encoding-independent Edge/Firefox suffixes while preserving numbered-profile stripping.'
Assert-ReleaseCheck ($sessionTabTextBodyMatch.Success -and $sessionTabTextBodyMatch.Groups['body'].Value -match 'const\s+Session\s*&session\s*=\s*g_sessions\[iSession\][\s\S]*?return\s+session\.clientName\s*;' -and $sessionTabTextBodyMatch.Groups['body'].Value -notmatch 'browser|GetBrowserDisplayName|\\u00B7') 'Session tabs do not return only the client name.'
Assert-ReleaseCheck ($source -match 'case\s+WM_APP_QA_REORDER_PINNED:[\s\S]*?if\s*\(!g_bQaInstance\)[\s\S]*?case\s+WM_APP_QA_ARCHIVE_CLIENT:') 'Workflow-only commands are not restricted to isolated QA instances.'
Assert-ReleaseCheck $launchProfileBodyMatch.Success 'The client launch function could not be inspected.'
if ($launchProfileBodyMatch.Success) {
    $launchProfileBody = $launchProfileBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($launchProfileBody -match 'ShouldRestoreTabsForClient\(clientName,\s*browser\)') 'Client launch ignores the browser-specific Restore tabs preference.'
    Assert-ReleaseCheck ($launchProfileBody -match 'SetBrowserStartupPreference\(profilePath,\s*restoreLastSession,\s*&preferenceError\)') 'Client launch does not persist browser restore/new-tab modes with publication diagnostics.'
    Assert-ReleaseCheck ($launchProfileBody -match 'StartBrowserProcess\(browser,\s*profilePath,[\s\S]*?processHandle,\s*executablePath,\s*\r?\n?\s*launchError\)') 'Client launch does not bind the browser kind, exact executable, profile, retained process handle, and launch error result.'
    Assert-ReleaseCheck ($launchProfileBody -match 'RemoveTransientProfileIfIdleAndVerify\(profilePath' -and [regex]::Matches($launchProfileBody, 'profileUseBlocksAction\(').Count -ge 2 -and $launchProfileBody -match 'profileUseBlocksAction\([\s\S]*?SetBrowserStartupPreference[\s\S]*?profileUseBlocksAction\([\s\S]*?StartBrowserProcess') 'Profile launch does not exact-probe before transient reset, preference mutation, and final process creation.'
}
Assert-ReleaseCheck $startBrowserBodyMatch.Success 'The browser process command builder could not be inspected.'
if ($startBrowserBodyMatch.Success) {
    $startBrowserBody = $startBrowserBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($startBrowserBody -match 'if\s*\(restoreLastSession\)[\s\S]*?--restore-last-session') 'Restore tabs On no longer supplies the browser restore switch.'
    Assert-ReleaseCheck ($startBrowserBody -match '--disable-background-mode') 'Closing the last browser window can leave the client profile running in background mode.'
    Assert-ReleaseCheck ($startBrowserBody -match '--new-tab[\s\S]*?QuoteCommandLineArgument\(startupUrl\)') 'Copied URLs are not safely quoted for browser launch.'
    Assert-ReleaseCheck ($startBrowserBody -match '--profile[\s\S]*?--no-remote\s+--new-instance[\s\S]*?--new-window') 'Firefox does not use its official isolated-profile launch switches.'
    Assert-ReleaseCheck ($startBrowserBody -notmatch '--allow-downgrade') 'Firefox launch enables unsafe profile downgrade compatibility.'
}
Assert-ReleaseCheck $startupPreferenceBodyMatch.Success 'The non-destructive browser startup preference function could not be inspected.'
if ($startupPreferenceBodyMatch.Success) {
    $startupPreferenceBody = $startupPreferenceBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($startupPreferenceBody -notmatch 'remove_all|Current Session|Last Session|Sessions') 'Restore tabs Off deletes saved session files.'
    Assert-ReleaseCheck ($startupPreferenceBody -match 'browser_preferences::UpdateStartupPreferencesFile\([\s\S]*?restoreTabs,\s*true,\s*errorDetails\)') 'Browser startup preferences do not use the validated JSON utility with required session preference insertion and publication diagnostics.'
}
Assert-ReleaseCheck $closeAllBodyMatch.Success 'The coordinated close-all function could not be inspected.'
if ($closeAllBodyMatch.Success) {
    Assert-ReleaseCheck ($closeAllBodyMatch.Groups['body'].Value -match 'RequestSessionShutdown\(target\.pid\)' -and $closeAllBodyMatch.Groups['body'].Value -match 'active\.process' -and $closeAllBodyMatch.Groups['body'].Value -notmatch 'OpenProcess\(') 'Main-window exit does not use original launch-bound process snapshots for clean browser shutdown.'
    Assert-ReleaseCheck ($closeAllBodyMatch.Groups['body'].Value -notmatch 'RequestSessionClose\(pid\)') 'Main-window exit routes clients through ordinary browser close prompts.'
}
Assert-ReleaseCheck $sessionShutdownBodyMatch.Success 'The clean browser shutdown function could not be inspected.'
if ($sessionShutdownBodyMatch.Success) {
    Assert-ReleaseCheck ($sessionShutdownBodyMatch.Groups['body'].Value -match 'WM_QUERYENDSESSION[\s\S]*?WM_ENDSESSION') 'Confirmed app exit does not use the Chromium clean no-prompt session-ending path.'
}
Assert-ReleaseCheck ($source -match 'kBrowserShutdownGraceMs\s*=\s*8000') 'Confirmed app exit has no bounded fallback for a hung browser.'
Assert-ReleaseCheck ($source -match 'std::jthread\s+g_launchThread[\s\S]*?std::atomic<bool>\s+g_isLaunchInFlight') 'Profile launch work is not explicitly tracked by a managed worker.'
Assert-ReleaseCheck ($source -match 'case\s+WM_CLOSE:[\s\S]*?g_isLaunchInFlight\.load\(\)[\s\S]*?g_bClosePendingDuringLaunch\s*=\s*true[\s\S]*?case\s+WM_DESTROY:') 'The main window can close while a profile launch is still in flight.'
Assert-ReleaseCheck ($source -match 'case\s+WM_APP_TASK_COMPLETE:[\s\S]*?StopLaunchWorker\(\)[\s\S]*?g_bClosePendingDuringLaunch[\s\S]*?g_bExplicitExitPendingDuringLaunch\s*\?\s*WM_APP_EXIT_CTSPACES\s*:\s*WM_CLOSE[\s\S]*?PostMessageW\(hWnd,\s*closeMessage' -and $source -match 'g_bExplicitExitPendingDuringLaunch\s*=\s*g_bExplicitExitPendingDuringLaunch\s*\|\|\s*message\s*==\s*WM_APP_EXIT_CTSPACES') 'Deferred close must preserve explicit Exit intent and replay it after launch completion.'
Assert-ReleaseCheck ($source -match 'static\s+bool\s+PostOwnedStringMessage\([^;{}]*\)\s*\{[\s\S]*?std::make_unique<std::wstring>[\s\S]*?catch\s*\(\.\.\.\)[\s\S]*?for\s*\(;;\)[\s\S]*?const\s+HWND\s+notifyWindow\s*=\s*g_hGui[\s\S]*?!notifyWindow\s*\|\|\s*!IsWindow\(notifyWindow\)[\s\S]*?PostMessageW\([^;]*?payload\.get\(\)[\s\S]*?payload\.release\(\);[\s\S]*?return\s+true;[\s\S]*?!retryWhileWindowExists[\s\S]*?return\s+false;') 'The lifecycle payload helper does not retain ownership through allocation, target-window, and PostMessage failure/retry.'
Assert-ReleaseCheck ($source -match 'sessionAnnounced\s*=\s*PostOwnedStringMessage\(\s*WM_APP_SESSION_STARTED[\s\S]*?if\s*\(\s*!sessionAnnounced\s*\)[\s\S]*?launchFailed\s*=\s*true' -and $source -match 'PostOwnedStringMessage\(WM_APP_LAUNCH_FAILED,\s*0,\s*failureMessage,\s*\r?\n?\s*true\)' -and $source -match 'static\s+bool\s+DeliverTaskComplete\([^;{}]*\)\s*\{[\s\S]*?PostTaskComplete\(name\)[\s\S]*?SendMessageTimeoutW\([^;]*?WM_APP_TASK_COMPLETE[\s\S]*?for\s*\(;;\)[\s\S]*?PostTaskComplete\(name\)' -and $source -match 'g_isLaunchInFlight\s*=\s*false;\s*\r?\n\s*DeliverTaskComplete\(name\)') 'Launch start, failure, and completion messages do not use checked ownership-safe delivery with a UI recovery fallback.'
Assert-ReleaseCheck ($source -match 'ReaperThread\(DWORD\s+pid,[\s\S]*?HANDLE\s+processHandle\)[\s\S]*?WaitForSingleObject\(processHandle,\s*INFINITE\)[\s\S]*?waitResult\s*==\s*WAIT_OBJECT_0[\s\S]*?FinalizeProfileExit') 'The browser reaper does not require confirmed exit from the retained process handle.'
Assert-ReleaseCheck ($source -notmatch 'ReaperThread\(DWORD\s+pid,[\s\S]{0,500}?OpenProcess\(SYNCHRONIZE') 'The browser reaper still treats a failed PID reopen as process exit.'
Assert-ReleaseCheck ($source -match 'std::vector<ManagedReaperWorker>\s+g_reaperThreads[\s\S]*?StartReaperThread[\s\S]*?std::jthread[\s\S]*?StopReaperThreads') 'Browser reapers are not owned as managed jthreads.'
Assert-ReleaseCheck ($source -match 'StopLaunchWorker\(\);\s*StopShutdownWorker\(\);\s*StopReaperThreads\(\);\s*StopWatcher\(\);') 'Browser reapers are not joined before global GUI/watcher teardown.'
Assert-ReleaseCheck ($source -notmatch '\.detach\s*\(') 'A detached worker can still outlive application globals.'
Assert-ReleaseCheck ($source -match 'StartReaperThread\(pid,\s*name,\s*browser,\s*profileType,[\s\S]*?else\s*\{[\s\S]*?launchFailed\s*=\s*true' -and $source -match 'if\s*\(launchFailed\)[\s\S]*?TryTerminateProcessHandle\(processHandle\)[\s\S]*?CloseHandle\(processHandle\)[\s\S]*?activeRegistered\s*&&\s*processStopped[\s\S]*?PostProfileExitMessage\(\s*pid,\s*name,\s*browser,\s*profileType,\s*true,\s*sessionAnnounced\)[\s\S]*?if\s*\(!profileExitHandedOff\)[\s\S]*?remains marked open') 'Reaper construction failure does not terminate the browser and hand lifecycle ownership back to the UI without prematurely unmarking the profile.'
Assert-ReleaseCheck ($source -match 'TryTerminateProcessHandle\(HANDLE\s+processHandle\)[\s\S]*?TerminateProcess\(processHandle,\s*0\)[\s\S]*?WaitForSingleObject\([\s\S]*?terminationRequested\s*\?[\s\S]*?kTerminationFailureRaceWaitMs[\s\S]*?finalWait\s*==\s*WAIT_OBJECT_0') 'Process termination does not re-wait the retained handle across the exit race.'
Assert-ReleaseCheck (($source -match 'retryProcessIds[\s\S]*?PostMessageW\([^;]*WM_APP_PROFILE_SHUTDOWN_FAILED') -and ($source -match 'case\s+WM_APP_PROFILE_SHUTDOWN_FAILED:[\s\S]*?g_bExitWhenProfilesClose\s*=\s*false[\s\S]*?SetUiState\(true\)')) 'Coordinated shutdown cannot recover the UI when browser process handles remain unavailable.'
Assert-ReleaseCheck ($source -match 'RetainLaunchedProcess\(processHandle,\s*pid\)[\s\S]*?if\s*\(!processLifetime\)[\s\S]*?throw[\s\S]*?g_activeProfiles\[ClientBrowserKey\{name,\s*browser\}\][\s\S]*?std::move\(processLifetime\)' -and $source -match 'GetTrackedProfileProcess\(DWORD\s+pid\)[\s\S]*?active\.process[\s\S]*?GetProcessId\(process\.get\(\)\)\s*!=\s*pid') 'Browser lifecycle tracking does not retain and validate the original created process before registration.'
Assert-ReleaseCheck ($source -match 'enum\s+class\s+BrowserKind[\s\S]*?Edge[\s\S]*?Chrome[\s\S]*?Brave[\s\S]*?Firefox') 'The four supported browser identities are not explicit.'
Assert-ReleaseCheck ($source -match 'struct\s+ClientBrowserKey[\s\S]*?std::map<ClientBrowserKey,\s*ActiveProfileInfo') 'Active profiles are not keyed by client and browser.'
Assert-ReleaseCheck ($source -match 'ctSpaces-client-schema=2[\s\S]*?ctSpaces-browser-schema=2[\s\S]*?Browsers') 'Durable v2 client and browser-slot schema markers are missing.'
Assert-ReleaseCheck ($source -match 'static\s+const\s+char\s*\*GetBrowserIdAscii[\s\S]*?"edge"[\s\S]*?"chrome"[\s\S]*?"brave"[\s\S]*?"firefox"' -and $source -match 'GetBrowserMarkerText\(BrowserKind\s+browser\)[\s\S]*?GetBrowserIdAscii\(browser\)' -and $source -match 'GetLegacyBrowserBindingText\(BrowserKind\s+browser\)[\s\S]*?GetBrowserIdAscii\(browser\)') 'Durable browser markers do not use the explicit narrow browser-ID mapping.'
Assert-ReleaseCheck ($source -match 'value\.size\(\)\s*==\s*1[\s\S]*?value\[0\]\s*>=\s*L''0''[\s\S]*?value\[0\]\s*<=\s*L''3''[\s\S]*?static_cast<BrowserKind>\(value\[0\]\s*-\s*L''0''\)') 'Legacy numeric browser IDs are narrowed without explicit validated conversion.'
Assert-ReleaseCheck ($source -match 'ResolveStandardBrowserProfile[\s\S]*?kLegacyBrowserBindingMarkerName[\s\S]*?GetLegacyBrowserBindingText[\s\S]*?profileRoot\s*=\s*clientRoot') 'Legacy Chromium roots are not bound in place without moving their profile data.'
Assert-ReleaseCheck ($clientCreationBodyMatch.Success -and $clientCreationBodyMatch.Groups['body'].Value -match 'targetNamespace\.CaptureNamespace\(sitesRoot[\s\S]*?ProtectEmptyParent\(sitesRoot[\s\S]*?_ProfileCreate[\s\S]*?CreateDirectoryW\(stagedClient[\s\S]*?stagedNamespace\.CaptureNamespace\(stagedClient[\s\S]*?fs::is_empty\(stagedClient\)[\s\S]*?CreateV2ClientSkeleton\(stagedClient\)[\s\S]*?stagedNamespace\.Verify[\s\S]*?PinAncestor\(sitesRoot,\s*false[\s\S]*?stagedNamespace\.MoveRoot\(targetRoot' -and $clientCreationBodyMatch.Groups['body'].Value -notmatch 'MoveFileExW\(stagedClient') 'New v2 clients must bind an empty original client stage before generating markers and profiles, protect the original Sites parent and commit through the retained handle.'
Assert-ReleaseCheck ($source -match 'CreateStagedBrowserSlot[\s\S]*?IsChromiumBrowser\(browser\)[\s\S]*?extDef\(profileRoot[\s\S]*?SetFirefoxStartupPreference\(profileRoot,\s*false\)') 'Firefox slots are not cleanly separated from Chromium starter extraction.'
Assert-ReleaseCheck ($source -match 'browser\s*==\s*BrowserKind::Firefox[\s\S]*?did not start a second process') 'Active Firefox profiles can receive an unsafe second process.'
Assert-ReleaseCheck ($source -match 'GetClientAppUserModelId[\s\S]*?kMaximumSlugLength[\s\S]*?case-insensitive[\s\S]*?GetBrowserId\(browser\)') 'Browser-specific AppUserModelIDs are not bounded, normalized, and hashed.'
Assert-ReleaseCheck ($source -match 'GetBoundedFileContentHash[\s\S]*?ctSpaces-taskbar-\{:\s*016X\}[\s\S]*?CleanupObsoleteTaskbarIconResources') 'Taskbar icon resources are not content-keyed and boundedly cleaned.'
Assert-ReleaseCheck ($source -match 'std::map<std::wstring,\s*std::vector<HICON>>\s+g_retiredIconHandles' -and $source -match 'observedWindowIdentities\[ew\]\s*=\s*expectedIdentity' -and $source -match 'observed\s*==\s*observedWindowIdentities\.end\(\)[\s\S]*?clientIconAssignmentsCurrent\[it->second\.clientName\]\s*=\s*false' -and $source -match 'readiness->second[\s\S]*?DestroyRetiredIconsForClientLocked') 'Retired client icons can be destroyed before a watcher pass proves every live assigned window has the current identity.'
Assert-ReleaseCheck ($source -match 'IsManagedClientDesktopShortcutForClient[\s\S]*?IsSafeExistingRegularFile\(shortcutPath\)[\s\S]*?A different or unsafe shortcut already uses this name') 'Shortcut creation can overwrite an unrelated or reparse Desktop item.'
Assert-ReleaseCheck ($source -notmatch 'const\s+fs::path\s+resetRoot\s*=\s*g_sDataDir\s*/\s*L"_ResetWork"') 'The unreachable legacy whole-client reset implementation remains in source.'
$mutexOffset = $source.IndexOf('CreateMutexW(NULL, TRUE, mutexName.c_str())', [StringComparison]::Ordinal)
$configOffset = $source.IndexOf('g_sConfigPath = g_sDataDir / L"config.ini"', [StringComparison]::Ordinal)
Assert-ReleaseCheck ($mutexOffset -ge 0 -and $configOffset -gt $mutexOffset) 'The single-instance mutex is not acquired before configuration/profile inspection.'
Assert-ReleaseCheck ($source -match 'CreateMutexW\(NULL,\s*TRUE,\s*mutexName\.c_str\(\)\)[\s\S]*?if\s*\(!hMutex\)[\s\S]*?single-instance guard') 'CreateMutex failure does not fail closed with a useful startup error.'
Assert-ReleaseCheck ($source -match 'isQaInstance\s*&&\s*mutexAlreadyExists[\s\S]*?unique --qa-instance') 'QA single-instance isolation is not explicit.'
Assert-ReleaseCheck ($source -match 'GetExistingInstanceExitCode[\s\S]*?GetProcessImagePath[\s\S]*?SameExecutablePath[\s\S]*?SendMessageTimeoutW[\s\S]*?if\s*\(!delivered\)') 'Existing-instance routing can exit without verified process identity and acknowledged IPC delivery.'
Assert-ReleaseCheck ($source -match 'GetProcessImagePath[\s\S]*?std::vector<wchar_t>[\s\S]*?ERROR_INSUFFICIENT_BUFFER[\s\S]*?32768') 'Existing-process image paths are still truncated to MAX_PATH.'
Assert-ReleaseCheck ($source -notmatch 'GetModuleFileNameW\(NULL,\s*[^,]+,\s*MAX_PATH\)') 'Install/update still uses an unchecked MAX_PATH executable lookup.'
Assert-ReleaseCheck ($source -match 'bool\s+chkUpdate\(\)[\s\S]*?GetCurrentExecutablePath\(\)[\s\S]*?fs::equivalent\(currentExePath,\s*installedExePath,\s*equivalentError\)') 'Update comparison does not use the dynamic executable path and guarded equivalence check.'
Assert-ReleaseCheck $installedExeValidationBodyMatch.Success 'The installed-executable path validator could not be inspected.'
if ($installedExeValidationBodyMatch.Success) {
    $installedExeValidationBody = $installedExeValidationBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($installedExeValidationBody -match 'IsSafeExistingDirectory\(g_sDataDir\)' -and $installedExeValidationBody -match 'NormalizePathForScope\(installedPath\.parent_path\(\)\)' -and $installedExeValidationBody -match 'IsDirectChildPath\(installedPath,\s*g_sDataDir\)' -and $installedExeValidationBody -match 'installedPath\.filename\(\)\.c_str\(\),\s*L"ctSpaces\.exe"' -and $installedExeValidationBody -match 'FILE_ATTRIBUTE_DIRECTORY\s*\|\s*FILE_ATTRIBUTE_REPARSE_POINT') 'Install/update does not constrain the destination to the exact regular ctSpaces.exe child of the safe application-data folder.'
}
Assert-ReleaseCheck $installCopyPathsBodyMatch.Success 'The install/update source-and-destination validator could not be inspected.'
if ($installCopyPathsBodyMatch.Success) {
    $installCopyPathsBody = $installCopyPathsBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($installCopyPathsBody -match 'GetCurrentExecutablePath\(\)' -and $installCopyPathsBody -match '!IsSafeExistingRegularFile\(sourcePath\)' -and $installCopyPathsBody -match '!SameExecutablePath\(sourcePath,\s*currentExecutable\)' -and $installCopyPathsBody -match 'ValidateInstalledExecutablePath\(destPath,\s*true' -and $installCopyPathsBody -match 'SameExecutablePath\(sourcePath,\s*destPath\)') 'Install/update does not bind the source to the current regular executable and reject an unsafe or identical destination.'
}
Assert-ReleaseCheck ($siblingStageHelperBodyMatch.Success -and $source -match 'FormatStageCollisionToken\([^;{}]*\)\s*\{[\s\S]*?guid\.Data1[\s\S]*?guid\.Data4\[7\]' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'CoCreateGuid\(&seedGuid\)' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'destination\.parent_path\(\)\s*/\s*component' -and $siblingStageHelperBodyMatch.Groups['body'].Value -match 'GetFileAttributesW\(stagingPath\.c_str\(\)\)[\s\S]*?ERROR_FILE_NOT_FOUND') 'Installer and shortcut staging paths are not bounded random siblings proven absent before use.'
Assert-ReleaseCheck ($shortcutSignatureComparisonBodyMatch.Success -and $shortcutSignatureComparisonBodyMatch.Groups['body'].Value -match 'volumeSerialNumber' -and $shortcutSignatureComparisonBodyMatch.Groups['body'].Value -match 'fileIndexHigh' -and $shortcutSignatureComparisonBodyMatch.Groups['body'].Value -match 'fileIndexLow' -and $shortcutSignatureComparisonBodyMatch.Groups['body'].Value -match 'fileSizeHigh' -and $shortcutSignatureComparisonBodyMatch.Groups['body'].Value -match 'fileSizeLow' -and $shortcutSignatureComparisonBodyMatch.Groups['body'].Value -match 'lastWriteTime' -and $shortcutSignatureComparisonBodyMatch.Groups['body'].Value -notmatch 'creationTime') 'Shortcut identity either treats tunneled creation time as immutable or no longer retains volume/file ID, size, and last-write race checks.'
Assert-ReleaseCheck (([regex]::Matches($workflowFeaturesQa, '\(0x8000 \+ 12\)').Count) -ge 3 -and $workflowFeaturesQa -match '\$alphaName\s*\+\s*''\.lnk''' -and $workflowFeaturesQa -match 'Microsoft Edge - ctSpaces\.lnk' -and $workflowFeaturesQa -match '\$alphaName\s*\+\s*'' - ctSpaces\.lnk''' -and $workflowFeaturesQa -match 'SetCreationTimeUtc\(\s*\r?\n?\s*\$alphaShortcutPath' -and $workflowFeaturesQa -match 'Invoke-AppCommand\s+42002' -and $workflowFeaturesQa -match '"--client \$alphaName --browser edge"' -and $workflowFeaturesQa -match '"--client \$alphaName --browser chrome"' -and $workflowFeaturesQa -match 'GetExpectedAppUserModelId\(\$alphaName,\s*''edge''\)' -and $workflowFeaturesQa -match 'GetExpectedAppUserModelId\(\$alphaName,\s*''chrome''\)' -and ([regex]::Matches($workflowFeaturesQa, 'GetShortcutAppId\(\$alphaShortcutPath\)').Count) -ge 2 -and $workflowFeaturesQa -match 'expectedTunneledCreationTime' -and $workflowFeaturesQa -match '\$unrelatedReplacementResult\s*-ne\s*\[UIntPtr\]::Zero' -and $workflowFeaturesQa -match 'Get-FileHash\s+-LiteralPath\s+\$betaShortcutPath' -and $workflowFeaturesQa -match '\$caseOnlyName\s*\+\s*''\.lnk''' -and $workflowFeaturesQa -match 'Archiving removed the client shortcut' -and $workflowFeaturesQa -match "-like '~\*\.lnk'") 'The workflow no longer proves exact client-only naming, verified legacy cleanup, exact selected-browser arguments/AppIDs, same-path Edge-to-Chrome retargeting, no-overwrite refusal, deterministic case-only/normal rename, archive retention, creation-time tunneling, and clean transaction residue.'
Assert-ReleaseCheck ($source -match 'MoveKnownRegularFileWithoutReplacement\([^;{}]*\)\s*\{[\s\S]*?OpenLockedMatchingRegularFile\(source,\s*expected[\s\S]*?renameInfo->ReplaceIfExists\s*=\s*FALSE[\s\S]*?SetFileInformationByHandle\(fileHandle,\s*FileRenameInfo[\s\S]*?ReadSafeRegularFileSignature\(fileHandle,\s*committedHandle[\s\S]*?SameSafeRegularFileSignature\(committedHandle,\s*expected\)[\s\S]*?CloseHandle\(fileHandle\)[\s\S]*?TryGetSafeRegularFileSignature\(destination,\s*committedPath[\s\S]*?SameSafeRegularFileSignature\(committedPath,\s*expected\)' -and $source -notmatch 'MoveFileExW\(source\.c_str\(\),\s*destination\.c_str\(\)') 'Shortcut quarantine/commit is not a handle-bound no-replace rename with handle verification before close and destination-path verification after close.'
Assert-ReleaseCheck ($source -match 'CopyExecutableToNewStage\(HANDLE\s+source,[^;{}]*\)\s*\{[\s\S]*?ownedStage\.file\s*=\s*CreateFileW\([\s\S]*?GENERIC_READ\s*\|\s*GENERIC_WRITE\s*\|\s*DELETE[\s\S]*?FILE_SHARE_READ,[\s\S]*?CREATE_NEW[\s\S]*?FILE_FLAG_OPEN_REPARSE_POINT[\s\S]*?FlushFileBuffers\(staging\)' -and $source -match 'FilesMatchExactly\(HANDLE\s+left,\s*HANDLE\s+right,[^;{}]*\)\s*\{[\s\S]*?rightInfo\.nNumberOfLinks\s*!=\s*1[\s\S]*?SetFilePointerEx\(left,[\s\S]*?SetFilePointerEx\(right,[\s\S]*?GetFileSizeEx\(left,[\s\S]*?leftSize\.QuadPart\s*==\s*rightSize\.QuadPart[\s\S]*?std::memcmp') 'The executable copy is not exclusively created under a continuous read/write/delete lease, flushed, and compared byte-for-byte through bound handles.'
Assert-ReleaseCheck ($source -match 'class\s+InstallerStageLease[\s\S]*?if\s*\(!published\)[\s\S]*?SetFileInformationByHandle\(file,\s*FileDispositionInfo' -and $source -match 'void\s+Discard\(std::wstring\s*&errorDetails\)[\s\S]*?file\s*==\s*INVALID_HANDLE_VALUE\s*\|\|\s*published[\s\S]*?FileDispositionInfo[\s\S]*?owned update staging file was retained') 'Installer stage cleanup does not require its created object handle, preserve published files, and report retained owned output after cleanup failure.'
Assert-ReleaseCheck $copyInstalledBodyMatch.Success 'The atomic installed-copy replacement function could not be inspected.'
if ($copyInstalledBodyMatch.Success) {
    $copyInstalledBody = $copyInstalledBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($copyInstalledBody -match 'ValidateInstallCopyPaths\(sourcePath,\s*destPath' -and $copyInstalledBody -match 'ScopedKernelHandle\s+source\(CreateFileW\([\s\S]*?GENERIC_READ,\s*FILE_SHARE_READ,' -and $copyInstalledBody -match 'TryMakeUniqueSiblingStagePath\(destPath,\s*L"stage"' -and $copyInstalledBody -match 'CopyExecutableToNewStage\(source\.get\(\),\s*stagingPath,\s*stage' -and [regex]::Matches($copyInstalledBody, 'FilesMatchExactly\(source\.get\(\),\s*stage\.file,').Count -ge 3 -and $copyInstalledBody -match 'stage\.Discard\(lastError\)' -and $copyInstalledBody -notmatch 'RemoveSafeStagingFile') 'Install/update does not retain the immutable source and created staging handles through copy, repeated verification, commit and owned-only cleanup.'
    Assert-ReleaseCheck ($copyInstalledBody -match 'PublishOwnedInstallerStage\(stage,\s*destPath,\s*moveError\)' -and $source -match 'PublishOwnedInstallerStage\([^;{}]*\)\s*\{[\s\S]*?rename->ReplaceIfExists\s*=\s*TRUE[\s\S]*?SetFileInformationByHandle\(\s*stage\.file,\s*FileRenameInfo[\s\S]*?stage\.published\s*=\s*true' -and $copyInstalledBody -match 'ValidateInstalledExecutablePath\(destPath,\s*false' -and $copyInstalledBody -match 'VerifyPublishedInstallerStage\(stage,\s*destPath' -and $source -match 'VerifyPublishedInstallerStage\([^;{}]*\)\s*\{[\s\S]*?ReadSafeRegularFileSignature\(stage\.file,\s*owned[\s\S]*?ReadSafeRegularFileSignature\(observer\.get\(\),\s*installed[\s\S]*?SameSafeRegularFileSignature\(owned,\s*installed\)' -and $copyInstalledBody -notmatch 'CopyFile(?:Ex)?W?\(|MoveFileExW\(') 'Install/update can bypass handle-bound same-volume atomic replacement or final installed-object identity verification.'
}
Assert-ReleaseCheck $launchInstalledBodyMatch.Success 'The installed-copy relaunch function could not be inspected.'
if ($launchInstalledBodyMatch.Success) {
    $launchInstalledBody = $launchInstalledBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($launchInstalledBody -match 'ValidateInstalledExecutablePath\(installedExePath,\s*false' -and $launchInstalledBody -match 'SEE_MASK_NOCLOSEPROCESS' -and $launchInstalledBody -match '!ShellExecuteExW\(&executeInfo\)\s*\|\|\s*!executeInfo\.hProcess' -and $launchInstalledBody -match 'WaitForSingleObject\(executeInfo\.hProcess,\s*0\)' -and $launchInstalledBody -match 'immediateState\s*!=\s*WAIT_TIMEOUT[\s\S]*?return\s+false;' -and $launchInstalledBody -match 'CloseHandle\(executeInfo\.hProcess\);\s*\r?\n\s*return\s+true;') 'Installed-copy relaunch can report success without a checked shell process handle and immediate-alive proof.'
}
Assert-ReleaseCheck $managedApplicationShortcutBodyMatch.Success 'The generic ctSpaces shortcut ownership check could not be inspected.'
if ($managedApplicationShortcutBodyMatch.Success) {
    $managedApplicationShortcutBody = $managedApplicationShortcutBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($managedApplicationShortcutBody -match 'IsSafeExistingRegularFile\(shortcutPath\)' -and $managedApplicationShortcutBody -match 'IsSafeExistingRegularFile\(targetPath\)' -and $managedApplicationShortcutBody -match 'GetPath' -and $managedApplicationShortcutBody -match 'GetArguments' -and $managedApplicationShortcutBody -match 'argumentText\[0\]\s*!=\s*L''\\0''' -and $managedApplicationShortcutBody -match 'SameExecutablePath\(targetText(?:\.data\(\))?,\s*targetPath\)' -and $managedApplicationShortcutBody -match 'GetValue\(PKEY_AppUserModel_ID' -and $managedApplicationShortcutBody -match 'appIdValue\.vt\s*==\s*VT_EMPTY[\s\S]*?LegacyWithoutAppId' -and $managedApplicationShortcutBody -match 'wcscmp\(currentAppId,\s*LAUNCHER_APP_USER_MODEL_ID\)\s*==\s*0[\s\S]*?ManagedApplicationShortcutState::Current') 'Generic shortcut ownership is not proven by a safe link, exact target, empty arguments, and either a missing legacy or exact launcher AppID.'
}
Assert-ReleaseCheck $genericShortcutBodyMatch.Success 'The generic ctSpaces shortcut creation function could not be inspected.'
if ($genericShortcutBodyMatch.Success) {
    $genericShortcutBody = $genericShortcutBodyMatch.Groups['body'].Value
    $setLauncherShortcutAppIdOffset = $genericShortcutBody.IndexOf('SetValue(PKEY_AppUserModel_ID', [StringComparison]::Ordinal)
    $saveLauncherShortcutOffset = $genericShortcutBody.IndexOf('persist->Save(stagingPath.c_str(), TRUE)', [StringComparison]::Ordinal)
    Assert-ReleaseCheck ($genericShortcutBody -match 'IsManagedApplicationShortcut\(shortcutPath,\s*targetPath,\s*true\)' -and $genericShortcutBody -match 'TryMakeUniqueSiblingStagePath\(shortcutPath,\s*L"stage\.lnk"' -and $setLauncherShortcutAppIdOffset -ge 0 -and $saveLauncherShortcutOffset -gt $setLauncherShortcutAppIdOffset -and $genericShortcutBody -match 'InitPropVariantFromString\(LAUNCHER_APP_USER_MODEL_ID' -and $genericShortcutBody -match 'IsManagedApplicationShortcut\(stagingPath,\s*targetPath,\s*false\)' -and $genericShortcutBody -match 'IsManagedApplicationShortcut\(candidate,\s*targetPath,\s*true\)' -and $genericShortcutBody -match 'IsManagedApplicationShortcut\(candidate,\s*targetPath,\s*false\)' -and $genericShortcutBody -match 'CommitStagedOwnedShortcut\(stagingPath,\s*shortcutPath,\s*isOwned,[\s\S]*?&isCommittedOwned\)' -and $genericShortcutBody -notmatch 'MOVEFILE_REPLACE_EXISTING') 'Generic setup shortcuts do not safely migrate only legacy links, persist the launcher AppID before staging, and require it on staged/final no-replace commits.'
}
Assert-ReleaseCheck ($source -match 'EvaluateShortcutOwnershipNoThrow\([^;{}]*\)\s*noexcept\s*\{[\s\S]*?try\s*\{[\s\S]*?return\s+check\(path\)\s*;[\s\S]*?catch\s*\(\.\.\.\)\s*\{[\s\S]*?return\s+false\s*;' -and $source -match 'CommitStagedOwnedShortcut\([^;{}]*committedOwnership[\s\S]*?EvaluateShortcutOwnershipNoThrow\(isCommittedOwned,\s*stagingPath\)[\s\S]*?EvaluateShortcutOwnershipNoThrow\(isCommittedOwned,\s*destination\)' -and $source -notmatch '(?:isOwned|isCommittedOwned)\s*\(') 'The shared shortcut transaction can throw through an ownership callback or cannot require a stricter staged/final identity than legacy rollback ownership.'
Assert-ReleaseCheck $setWindowAppIdBodyMatch.Success 'The window AppUserModelID writer could not be inspected.'
if ($setWindowAppIdBodyMatch.Success) {
    $setWindowAppIdBody = $setWindowAppIdBodyMatch.Groups['body'].Value
    $setRelaunchIconOffset = $setWindowAppIdBody.IndexOf('SetValue(PKEY_AppUserModel_RelaunchIconResource', [StringComparison]::Ordinal)
    $setWindowIdentityOffset = $setWindowAppIdBody.IndexOf('SetValue(PKEY_AppUserModel_ID', [StringComparison]::Ordinal)
    $commitWindowIdentityOffset = $setWindowAppIdBody.IndexOf('propertyStore->Commit()', [StringComparison]::Ordinal)
    $readWindowIdentityOffset = $setWindowAppIdBody.IndexOf('GetValue(PKEY_AppUserModel_ID', [StringComparison]::Ordinal)
    $readRelaunchIconOffset = $setWindowAppIdBody.IndexOf('GetValue(', $readWindowIdentityOffset + 1, [StringComparison]::Ordinal)
    Assert-ReleaseCheck ($setRelaunchIconOffset -ge 0 -and $setWindowIdentityOffset -gt $setRelaunchIconOffset -and $commitWindowIdentityOffset -gt $setWindowIdentityOffset -and $readWindowIdentityOffset -gt $commitWindowIdentityOffset -and $readRelaunchIconOffset -gt $readWindowIdentityOffset) 'Window relaunch/icon properties are not written before AppID notification and both properties are not read back after Commit.'
}
Assert-ReleaseCheck ($source -match 'enum\s+class\s+AutorunValueState\s*\{\s*Missing,\s*Managed,\s*Unrelated,\s*Indeterminate\s*\}') 'The autorun value does not use a fail-closed ownership state.'
Assert-ReleaseCheck $queryAutorunBodyMatch.Success 'The autorun ownership query could not be inspected.'
if ($queryAutorunBodyMatch.Success) {
    $queryAutorunBody = $queryAutorunBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($queryAutorunBody -match 'type\s*!=\s*REG_SZ' -and $queryAutorunBody -match 'byteCount\s*>\s*64\s*\*\s*1024' -and [regex]::Matches($queryAutorunBody, 'RegQueryValueExW\(').Count -ge 2 -and $queryAutorunBody -match 'actualValue\s*==\s*expectedValue\s*\?\s*AutorunValueState::Managed\s*\r?\n?\s*:\s*AutorunValueState::Unrelated') 'Autorun ownership is not based on a bounded, stable, exact REG_SZ value.'
}
Assert-ReleaseCheck $configureAutorunBodyMatch.Success 'The autorun configuration function could not be inspected.'
if ($configureAutorunBodyMatch.Success) {
    $configureAutorunBody = $configureAutorunBodyMatch.Groups['body'].Value
    Assert-ReleaseCheck ($configureAutorunBody -match 'L"\\\""\s*\+\s*installedExePath\.wstring\(\)\s*\+\s*L"\\\""' -and $configureAutorunBody -match 'enabled\s*&&\s*state\s*==\s*AutorunValueState::Unrelated[\s\S]*?return\s+false;' -and [regex]::Matches($configureAutorunBody, 'QueryAutorunValue\(').Count -ge 3) 'Autorun does not preserve unrelated same-name values or revalidate ownership at commit and verification time.'
    Assert-ReleaseCheck ($configureAutorunBody -match 'if\s*\(state\s*==\s*AutorunValueState::Missing\)[\s\S]*?RegSetValueExW' -and $configureAutorunBody -match 'if\s*\(state\s*==\s*AutorunValueState::Managed\)[\s\S]*?RegDeleteValueW' -and $configureAutorunBody -match 'state\s*!=\s*AutorunValueState::Missing[\s\S]*?return\s+finish\(false\)') 'Autorun can overwrite or delete an unrelated value, or report removal without verifying absence.'
    Assert-ReleaseCheck ($configureAutorunBody -match 'const\s+auto\s+finish[\s\S]*?RegCloseKey\(key\)[\s\S]*?return\s+false;') 'Autorun updates do not check that the registry key closes cleanly.'
}
Assert-ReleaseCheck ($source -match 'doInstall\(\)[\s\S]*?if\s*\(!LaunchInstalledVersion\(installedExePath,\s*&launchError\)\)[\s\S]*?This copy will continue running[\s\S]*?return\s+true;[\s\S]*?return\s+false;' -and $source -match 'chkUpdate\(\)[\s\S]*?if\s*\(LaunchInstalledVersion\(installedExePath,\s*&launchError\)\)\s*\r?\n\s*return\s+false;[\s\S]*?This copy will continue running[\s\S]*?return\s+true;') 'Setup/update can exit the current copy before proving the installed replacement is alive.'
Assert-ReleaseCheck ($source -match 'InputBoxWindow[\s\S]*?MSG\s+msg\{\}[\s\S]*?GetMessageW[\s\S]*?messageResult\s*==\s*0[\s\S]*?PostQuitMessage[\s\S]*?messageResult\s*==\s*-1') 'The nested InputBox message loop does not preserve WM_QUIT and distinguish GetMessageW errors.'
Assert-ReleaseCheck ($source -match 'wWinMain[\s\S]*?MSG\s+msg\{\}[\s\S]*?GetMessageW[\s\S]*?messageResult\s*==\s*0[\s\S]*?messageResult\s*==\s*-1[\s\S]*?messageLoopFailed[\s\S]*?return\s+exitCode') 'The main message loop does not distinguish clean quit from GetMessageW failure.'
Assert-ReleaseCheck ($source -match 'FAILED\(comResult\)[\s\S]*?ComApartmentCleanup[\s\S]*?gdiplusResult\s*!=\s*Gdiplus::Ok[\s\S]*?GdiplusCleanup[\s\S]*?!InitCommonControlsEx[\s\S]*?!windowClass[\s\S]*?!InitInstance') 'Startup subsystem failures are not checked and RAII-cleaned consistently.'
Assert-ReleaseCheck ($null -ne $appReleaseX64) 'The app Release|x64 build settings are missing.'
if ($null -ne $appReleaseX64) {
    Assert-ReleaseCheck ($appReleaseX64.ClCompile.ControlFlowGuard -eq 'Guard') 'The app Release|x64 compiler does not enable Control Flow Guard.'
    Assert-ReleaseCheck ($appReleaseX64.Link.AdditionalOptions -match '/GUARD:CF') 'The app Release|x64 linker does not enable Control Flow Guard.'
    Assert-ReleaseCheck ($appReleaseX64.Link.AdditionalOptions -match '/CETCOMPAT') 'The app Release|x64 linker does not mark CET compatibility.'
}
Assert-ReleaseCheck ($null -ne $sevenZipReleaseX64) 'The 7-Zip Release|x64 build settings are missing.'
if ($null -ne $sevenZipReleaseX64) {
    Assert-ReleaseCheck ($sevenZipReleaseX64.ClCompile.ControlFlowGuard -eq 'Guard') 'The 7-Zip Release|x64 compiler does not enable Control Flow Guard.'
}
Assert-ReleaseCheck ($source -match 'MAX_VISIBLE_PINNED_CLIENTS\s*=\s*4') 'The compact pinned-client row no longer exposes four clients.'
Assert-ReleaseCheck ($source -match 'GetPinnedClientRowRect\s*\(') 'The pinned label and client shortcuts no longer have separate rows.'
Assert-ReleaseCheck ($source -notmatch 'const\s+int\s+labelW\s*=\s*ScaleByDpi\(54') 'The Pinned label is taking horizontal space away from client shortcuts.'
Assert-ReleaseCheck ($source -match 'MAIN_GUI_HEIGHT_DIP\s*=\s*190') 'The compact launcher no longer leaves enough vertical space between its rows.'
Assert-ReleaseCheck ($source -match 'MAIN_GUI_EMPTY_PIN_HEIGHT_DIP\s*=\s*148') 'The empty pinned-client row is reserving vertical whitespace again.'
Assert-ReleaseCheck ($source -match 'GetMainGuiHeightDip[\s\S]*?g_pinnedClients\.empty\(\)') 'The launcher no longer switches between empty-pin and pinned heights.'
Assert-ReleaseCheck ($source -match 'GetClientComboIconRect\s*\(') 'The customer logo is no longer integrated with the editable client selector.'
Assert-ReleaseCheck ($source -match 'LayoutClientComboChildren\s*\(') 'The client name edit no longer receives a DPI-safe lane between the logo and chevron.'
Assert-ReleaseCheck ($source -match 'EM_SETMARGINS') 'The editable client name no longer reserves text space for the logo and chevron.'
Assert-ReleaseCheck ($source -notmatch 'g_hClientEdit\s*=\s*comboInfo\.hwndItem') 'The visible client editor is using the combo box internal edit again, which causes white repaint artifacts.'
Assert-ReleaseCheck ($source -match 'IDC_CLIENT_EDIT_SURFACE') 'The themed surface behind the borderless client editor is missing.'
Assert-ReleaseCheck ($source -match 'RECT\s+surfaceRect\s*=\s*comboRect') 'The themed selector surface no longer covers the complete client field.'
Assert-ReleaseCheck ($source -match 'HideClientComboChrome[\s\S]*?CreateRectRgn\(0,\s*0,\s*0,\s*0\)[\s\S]*?SetWindowRgn\(hCombo,\s*hiddenRegion') 'The native combo face can repaint over the custom client selector.'
Assert-ReleaseCheck ($source -match 'if\s*\(hWnd\s*!=\s*g_hComboClient\)\s*\r?\n\s*DrawThemedComboFrame') 'The hidden client combo can draw a second frame over the selector.'
Assert-ReleaseCheck ($source -match 'case\s+CB_SHOWDROPDOWN:[\s\S]*?HideClientComboChrome\(hWnd\)[\s\S]*?StackClientSelectorWindows\(\)') 'Opening the client list can raise the native combo face over the custom selector.'
Assert-ReleaseCheck ($source -match 'WM_APP_RESTACK_CLIENT_SELECTOR') 'The selector is no longer restacked after the native dropdown transition finishes.'
Assert-ReleaseCheck ($source -match 'CBN_DROPDOWN[\s\S]*?QueueClientSelectorRestack\(\)') 'Opening the client list no longer queues the post-transition selector restack.'
Assert-ReleaseCheck ($source -match 'CBN_CLOSEUP[\s\S]*?QueueClientSelectorRestack\(\)') 'Closing the client list no longer queues the post-transition selector restack.'
Assert-ReleaseCheck ($source -match 'CLIENT_SELECTOR_DROP_LANE_DIP\s*=\s*28') 'The dropdown chevron lane has regained excess whitespace.'
Assert-ReleaseCheck ($source -notmatch 'RECT\s+hotRect\s*=\s*dropZone') 'The client-list open state has restored the stray pill beside the chevron.'
Assert-ReleaseCheck ($source -notmatch 'SetFocus\(g_hComboClient\)') 'Keyboard focus can return to the hidden native combo face.'
Assert-ReleaseCheck ($source -match 'textHeight\s*=\s*max\(textHeight') 'The client editor is no longer vertically centered from its measured font height.'
Assert-ReleaseCheck ($source -notmatch 'DrawClientEditIcon\s*\(') 'The customer logo is being painted inside the native edit control again.'
Assert-ReleaseCheck ($source -match 'CreateClientFont\s*\([\s\S]*?pointSize\s*=\s*11') 'The client name has fallen back to the undersized general UI font.'
Assert-ReleaseCheck ($source -notmatch 'editStyle\s*&\s*~WS_BORDER') 'Legacy native combo-edit border surgery has returned.'
Assert-ReleaseCheck ($source -notmatch 'editExStyle\s*&\s*~WS_EX_CLIENTEDGE') 'Legacy native combo-edit edge surgery has returned.'
Assert-ReleaseCheck ($source -match 'ClientEditSubclassProc[\s\S]*?case\s+WM_NCPAINT:\s*return\s+0;') 'The native edit frame can repaint over the themed selector.'
Assert-ReleaseCheck ($source -match 'selectionH\s*=\s*ScaleByDpi\(32') 'The client selector can collapse below the adjacent action controls.'
Assert-ReleaseCheck ($source -match 'CBS_DROPDOWN[\s\S]*?CBS_AUTOHSCROLL[\s\S]*?CBS_OWNERDRAWFIXED') 'The client selector owner-draw style is applied too late for its requested height.'
Assert-ReleaseCheck ($source -match 'g_hComboClient\s*=\s*CreateWindowW\([\s\S]*?WS_CLIPSIBLINGS[\s\S]*?CBS_DROPDOWN') 'The native combo can paint through the higher selector layers.'
Assert-ReleaseCheck ($source -match 'g_hClientEditSurface\s*=\s*CreateWindowW\([\s\S]*?WS_CLIPSIBLINGS[\s\S]*?SS_OWNERDRAW') 'The themed selector surface is not clipped against its overlapping siblings.'
Assert-ReleaseCheck ($source -match 'g_hClientEdit\s*=\s*CreateWindowExW\([\s\S]*?WS_CLIPSIBLINGS[\s\S]*?ES_AUTOHSCROLL') 'The client editor is not clipped against its overlapping siblings.'
Assert-ReleaseCheck ($source -match 'WM_APP_RESTACK_CLIENT_SELECTOR[\s\S]*?RedrawWindow\(g_hClientEdit[\s\S]*?RDW_ERASE') 'The client editor is not erased and repainted after the native selector restack.'
Assert-ReleaseCheck ($source -match 'if\s*\(hCombo\s*==\s*g_hComboClient\)') 'Integrated-logo behavior is leaking into non-client combo boxes.'
Assert-ReleaseCheck ($source -match 'DrawClientIconTile\(ds\.hwndItem,\s*ds\.hDC\)') 'The customer logo is no longer drawn on the unified selector surface.'
Assert-ReleaseCheck ($source -match 'DrawModernComboChevron\s*\(') 'The client selector has lost its modern chevron.'
Assert-ReleaseCheck ($source -notmatch 'DrawIconPreviewBox\s*\(') 'The separate client-icon box has returned.'
Assert-ReleaseCheck ($source -match 'DrawPushpinGlyph\s*\(') 'The pin control is no longer using the angled pushpin glyph.'
Assert-ReleaseCheck ($source -notmatch 'DrawBookmarkGlyph\s*\(') 'The old bookmark-ribbon glyph has returned.'

$themeSelectionHandler = [regex]::Match(
    $source,
    'if\s*\(iId\s*==\s*IDC_THEME_COMBO\s*&&\s*iEvent\s*==\s*CBN_SELCHANGE\)(?<body>[\s\S]*?)if\s*\(iId\s*==\s*IDC_THEME_APPLY\)'
)
Assert-ReleaseCheck $themeSelectionHandler.Success 'The theme selection handler could not be inspected.'
if ($themeSelectionHandler.Success) {
    $selectionBody = $themeSelectionHandler.Groups['body'].Value
    Assert-ReleaseCheck ($selectionBody -match 'vSchedulePreview\(\)') 'Theme selection does not schedule a debounced preview.'
    Assert-ReleaseCheck ($selectionBody -notmatch 'ApplyTheme\s*\(') 'Theme selection still applies themes synchronously.'
}

if ($SourceOnly) {
    if ($failures.Count -gt 0) {
        throw "Source checks failed:`n - $($failures -join "`n - ")"
    }
    Write-Host "Source checks passed for ctSpaces $expectedVersion."
    return
}

$resolvedExe = [IO.Path]::GetFullPath($ExePath)
Assert-ReleaseCheck (Test-Path -LiteralPath $resolvedExe -PathType Leaf) "Release executable is missing: $resolvedExe"
if (Test-Path -LiteralPath $resolvedExe -PathType Leaf) {
    $exe = Get-Item -LiteralPath $resolvedExe
    Assert-ReleaseCheck ($exe.VersionInfo.FileVersion -eq $expectedVersion) "Executable file version is '$($exe.VersionInfo.FileVersion)', expected '$expectedVersion'."
    Assert-ReleaseCheck ($exe.VersionInfo.ProductVersion -eq $expectedVersion) "Executable product version is '$($exe.VersionInfo.ProductVersion)', expected '$expectedVersion'."
}

$releaseDir = Split-Path -Parent $resolvedExe
Assert-ReleaseCheck (-not (Test-Path -LiteralPath (Join-Path $releaseDir 'ctSpaces-preview.exe'))) 'QA preview executable remains in the release folder.'
Assert-ReleaseCheck (-not (Test-Path -LiteralPath (Join-Path $releaseDir 'ctSpaces-updater-test.exe'))) 'Updater QA executable remains in the release folder.'
Assert-ReleaseCheck (-not (Test-Path -LiteralPath (Join-Path $releaseDir 'ctSpaces.portable'))) 'Portable QA marker remains in the release folder.'

Assert-ReleaseCheck (Test-Path -LiteralPath $archivePath -PathType Leaf) 'Default.7z is missing.'
$entries = @()
if (Test-Path -LiteralPath $archivePath -PathType Leaf) {
    $entries = @(
        & tar.exe -tf $archivePath |
            ForEach-Object { (($_ -replace '\\', '/') -replace '^\./', '') }
    )
    Assert-ReleaseCheck ($LASTEXITCODE -eq 0) 'Default.7z could not be listed.'
}

if ($entries.Count -gt 0) {
    $normalizedArchiveEntries = @(
        $entries | ForEach-Object { ($_ -replace '/', '\').TrimEnd('\') }
    )
    $maximumStarterFileLength = (
        $entries |
            Where-Object { -not $_.EndsWith('/') } |
            ForEach-Object { ($_ -replace '/', '\').Length } |
            Measure-Object -Maximum
    ).Maximum
    $maximumStarterDirectoryLength = (
        $entries |
            ForEach-Object {
                $normalized = ($_ -replace '/', '\').TrimEnd('\')
                if ($_.EndsWith('/')) {
                    $normalized.Length
                } else {
                    [IO.Path]::GetDirectoryName($normalized).Length
                }
            } |
            Measure-Object -Maximum
    ).Maximum
    $chromiumProfilePrefixLength = 1 + 'Browsers\chrome\Profile\'.Length
    Assert-ReleaseCheck (($chromiumProfilePrefixLength + $maximumStarterFileLength) -le 150) 'Default.7z now exceeds the reserved managed-client legacy file-path tail.'
    Assert-ReleaseCheck (($chromiumProfilePrefixLength + $maximumStarterDirectoryLength) -le 123) 'Default.7z now exceeds the reserved managed-client legacy directory-path tail.'
}

foreach ($entry in $entries) {
    $normalizedEntry = $entry.TrimEnd('/')
    if ([string]::IsNullOrWhiteSpace($normalizedEntry)) {
        continue
    }
    if ($normalizedEntry -match '^Default/(Bookmarks\.bak|Favicons-(journal|wal|shm))($|/)') {
        $failures.Add("Derived or backup browser data remains in Default.7z: $entry")
    }
    $allowedEntry =
        $normalizedEntry -eq 'Default' -or
        $normalizedEntry -match '^Default/(Bookmarks|Favicons|Preferences|Secure Preferences)$' -or
        $normalizedEntry -eq 'Default/Extensions' -or
        $normalizedEntry -match '^Default/Extensions/[a-p]{32}(/.*)?$'
    if (-not $allowedEntry) {
        $failures.Add("Unexpected starter-profile entry: $entry")
    }
}

foreach ($requiredEntry in @(
    'Default/Bookmarks',
    'Default/Favicons',
    'Default/Preferences',
    'Default/Secure Preferences'
)) {
    Assert-ReleaseCheck ($requiredEntry -in $entries) "Default.7z is missing $requiredEntry."
}

$expectedExtensionIds = @(
    'efnbkdcfmcmnhlkaijjjmhjjgladedno',
    'jmjflgjpcpepeafmmgdpfkogkghcpiha',
    'mgijmajocgfcbeboacabfgobmjgjcoja',
    'ncppfjladdkdaemaghochfikpmghbcpc'
)
$actualExtensionIds = @(
    $entries |
        ForEach-Object {
            if ($_ -match '^Default/Extensions/(?<id>[a-p]{32})/') {
                $Matches['id']
            }
        } |
        Sort-Object -Unique
)
$extensionDifference = @(Compare-Object $expectedExtensionIds $actualExtensionIds)
Assert-ReleaseCheck ($extensionDifference.Count -eq 0) "Default.7z extension IDs do not match the expected starter set: $($extensionDifference | Out-String)"
Assert-ReleaseCheck (-not ($entries -match '^Default/Extensions/Temp(/|$)')) 'Default.7z contains the Chromium Extensions\Temp scratch folder.'

$verifyRoot = Join-Path ([IO.Path]::GetTempPath()) ('ctSpaces-release-' + [guid]::NewGuid().ToString('N'))
try {
    New-Item -ItemType Directory -Path $verifyRoot | Out-Null
    & tar.exe -xf $archivePath -C $verifyRoot
    Assert-ReleaseCheck ($LASTEXITCODE -eq 0) 'Default.7z could not be extracted.'

    $defaultDir = Join-Path $verifyRoot 'Default'
    $preferences = Get-Content -Raw -LiteralPath (Join-Path $defaultDir 'Preferences') | ConvertFrom-Json
    foreach ($privateKey in @('account_info', 'signin', 'sync', 'gaia_cookie', 'password_manager', 'autofill')) {
        Assert-ReleaseCheck (-not $preferences.PSObject.Properties[$privateKey]) "Starter Preferences contains private key '$privateKey'."
    }
    $allowedPreferenceKeys = @(
        'bookmark_bar', 'browser', 'distribution', 'extensions', 'intl',
        'profile', 'spellcheck', 'toolbar'
    )
    foreach ($preferenceKey in $preferences.PSObject.Properties.Name) {
        Assert-ReleaseCheck ($preferenceKey -in $allowedPreferenceKeys) "Starter Preferences contains an unexpected top-level key '$preferenceKey'."
    }

    $securePreferences = Get-Content -Raw -LiteralPath (Join-Path $defaultDir 'Secure Preferences') | ConvertFrom-Json
    $secureExtensionIds = @($securePreferences.extensions.settings.PSObject.Properties.Name | Sort-Object)
    Assert-ReleaseCheck (@(Compare-Object $expectedExtensionIds $secureExtensionIds).Count -eq 0) 'Secure Preferences does not match the packaged extension set.'
    $runtimeExtensionKeys = @(
        'content_settings', 'incognito_content_settings',
        'incognito_preferences', 'preferences', 'regular_only_preferences',
        'events', 'serviceworkerevents', 'service_worker_registration_info',
        'first_install_time', 'last_update_time', 'lastpingday',
        'edge_last_update_check_time'
    )
    foreach ($extensionId in $secureExtensionIds) {
        $extensionEntry = $securePreferences.extensions.settings.$extensionId
        foreach ($runtimeKey in $runtimeExtensionKeys) {
            Assert-ReleaseCheck (-not $extensionEntry.PSObject.Properties[$runtimeKey]) "Secure Preferences extension '$extensionId' contains runtime field '$runtimeKey'."
        }
        $extensionPath = [string]$extensionEntry.path
        Assert-ReleaseCheck `
            (-not [IO.Path]::IsPathRooted($extensionPath) -and
             $extensionPath.StartsWith($extensionId + '\', [StringComparison]::Ordinal) -and
             $extensionPath -notmatch '(^|[\\/])\.\.([\\/]|$)' -and
             (Test-Path -LiteralPath (Join-Path (Join-Path $defaultDir 'Extensions') $extensionPath) -PathType Container)) `
            "Secure Preferences extension '$extensionId' does not resolve under its exact packaged target."
    }

    Assert-ReleaseCheck ((Get-Item -LiteralPath (Join-Path $defaultDir 'Bookmarks')).Length -gt 0) 'Starter Bookmarks is empty.'
    $faviconsPath = Join-Path $defaultDir 'Favicons'
    $faviconsItem = Get-Item -LiteralPath $faviconsPath -Force
    Assert-ReleaseCheck `
        (-not $faviconsItem.PSIsContainer -and $faviconsItem.Length -gt 0 -and
         ($faviconsItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) `
        'Starter Favicons is not a bounded regular main database.'
    foreach ($suffix in @('-journal', '-wal', '-shm')) {
        Assert-ReleaseCheck (-not (Test-Path -LiteralPath ($faviconsPath + $suffix))) `
            "Default.7z contains a Favicons$suffix sidecar."
    }
}
finally {
    $resolvedVerifyRoot = [IO.Path]::GetFullPath($verifyRoot)
    $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    if ($resolvedVerifyRoot.StartsWith($tempRoot, [StringComparison]::OrdinalIgnoreCase) -and
        (Test-Path -LiteralPath $resolvedVerifyRoot)) {
        Remove-Item -LiteralPath $resolvedVerifyRoot -Recurse -Force
    }
}

if ($failures.Count -gt 0) {
    throw "Release checks failed:`n - $($failures -join "`n - ")"
}

$archiveHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $archivePath).Hash
Write-Host "Release checks passed for ctSpaces $expectedVersion."
Write-Host "Bundled 7-Zip: $expectedSevenZipVersion."
Write-Host "Default.7z SHA256: $archiveHash"
