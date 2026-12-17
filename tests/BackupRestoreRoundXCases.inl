constexpr std::array roundXLabels{
    "backup-source-byte-range-retry", "excluded-client-open-byte-range",
    "restore-header-byte-range-retry", "restore-declined-consent-retry",
    "restore-existing-empty-stage-identity", "select-case-alias-preserves-spelling",
    "retained-client-icon-and-notebook", "metadata-distinct-source-file-times",
    "replace-archive-with-expanded-selection", "restore-preexisting-recovery-file-retry"};

void LockPrivateFile(Handle &lock, const fs::path &path, DWORD bytes) {
  lock.value = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
  Require(lock.value != INVALID_HANDLE_VALUE, "Open the exact private file for a compatible read");
  OVERLAPPED first{};
  Require(LockFileEx(lock.value, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY,
                     0, bytes, 0, &first),
          "Lock a bounded leading byte range of the ordinary file");
  Handle probe{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
  Require(probe.value != INVALID_HANDLE_VALUE, "Independent readers can still open the file");
  std::array<char, 32> data{};
  DWORD read = 0;
  const bool readable = ReadFile(probe.value, data.data(), static_cast<DWORD>(data.size()), &read, nullptr);
  const DWORD error = GetLastError();
  Require(!readable && error == ERROR_LOCK_VIOLATION,
          "Windows refuses an independent read with a byte-range violation");
}

BY_HANDLE_FILE_INFORMATION XFileInformation(const fs::path &path) {
  Handle file{CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                          nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr)};
  BY_HANDLE_FILE_INFORMATION info{};
  Require(file.value != INVALID_HANDLE_VALUE && GetFileInformationByHandle(file.value, &info),
          "Read the exact private object's identity and times");
  return info;
}

bool XSameIdentity(const BY_HANDLE_FILE_INFORMATION &left,
                   const BY_HANDLE_FILE_INFORMATION &right) {
  return left.dwVolumeSerialNumber == right.dwVolumeSerialNumber &&
         left.nFileIndexHigh == right.nFileIndexHigh && left.nFileIndexLow == right.nFileIndexLow;
}

void XSetHistoricalTimes(const fs::path &path, FILETIME created, FILETIME written) {
  Handle file{CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ,
                         nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
  Require(file.value != INVALID_HANDLE_VALUE && SetFileTime(file.value, &created, nullptr, &written),
          "Assign ordinary creation and write timestamps");
}

void BackupLockedSourceRound(const fs::path &root, const fs::path &sites,
                             const fs::path &archive, const std::string &incoming,
                             bool expectOldDiagnostic) {
  const auto note = sites / L"Alpha/state.txt";
  const auto previousArchive = Read(archive);
  const auto archiveBefore = XFileInformation(archive);
  const auto originalNote = XFileInformation(note);
  const std::string changed = "updated selected notebook is part of the next backup";
  Put(note, changed);
  {
    Handle lock;
    LockPrivateFile(lock, note, 12);
    const auto result = BackUp(sites, archive);
    const bool generic = result.details.find(L"7-Zip could not create a complete backup") != std::wstring::npos;
    const bool actionable = result.details.find(L"in use") != std::wstring::npos &&
                            result.details.find(L"Close") != std::wstring::npos;
    std::cout << "BACKUP_SOURCE_LOCK code=0x" << std::hex
              << static_cast<unsigned long>(result.code) << std::dec
              << " generic=" << generic << " actionable=" << actionable << '\n';
    Require(result.code == HRESULT_FROM_WIN32(ERROR_LOCK_VIOLATION),
            "Backup preserves the actual Windows byte-range read failure");
    Require(expectOldDiagnostic ? (generic && !actionable) : (!generic && actionable),
            expectOldDiagnostic ? "Reproduce the generic message for a locked source"
                                : "Backup tells the user how to retry after closing the program holding data");
    Require(Read(archive) == previousArchive && XSameIdentity(XFileInformation(archive), archiveBefore) &&
                Entries(archive.parent_path()) == 1,
            "A refused backup preserves the prior archive identity, bytes, and output directory");
    const auto retained = RoundStage(archive, root / L"prior", 1);
    Require(Read(retained.payloadDir / L"Alpha/state.txt") == incoming,
            "The prior archive stages independently while the selected notebook is locked");
  }
  Require(Read(note) == changed && XSameIdentity(XFileInformation(note), originalNote),
          "The refused backup leaves the current source object and newer bytes intact");
  RoundBackup(sites, archive, std::vector<std::wstring>{L"Alpha"});
  const auto retry = RoundStage(archive, root / L"retry", 1);
  Require(Read(retry.payloadDir / L"Alpha/state.txt") == changed && Read(archive) != previousArchive,
          "Retry publishes and stages the changed bytes once the lock is released");
}

bool DeclineXCommit(void *user, std::wstring &details) {
  ++*static_cast<unsigned *>(user);
  details = L"The operator deferred this private restore.";
  return false;
}

void RoundXCase(const fs::path &root, unsigned round, bool expectOldDiagnostic) {
  const auto sites = root / L"data/Sites";
  const auto archive = root / L"out/backup.7z";
  const auto stage = root / L"stage";
  const auto live = root / L"live/Sites";
  const auto recovery = root / L"live/previous";
  const auto note = sites / L"Alpha/state.txt";
  const auto alpha = std::vector<std::wstring>{L"Alpha"};
  const std::string incoming = "initial q16 client state";
  std::cout << "BACKUP_ROUND_X_CASE " << roundXLabels[round - 1] << '\n';
  fs::create_directory(archive.parent_path());
  Put(note, incoming);

  switch (round) {
  case 1:
    RoundBackup(sites, archive, alpha);
    BackupLockedSourceRound(root, sites, archive, incoming, expectOldDiagnostic);
    break;
  case 2: {
    const auto excluded = sites / L"Bravo/state.txt";
    Put(excluded, "excluded client has a locked notebook");
    {
      Handle lock;
      LockPrivateFile(lock, excluded, 12);
      RoundBackup(sites, archive, alpha);
      const auto staged = RoundStage(archive, stage, 1);
      Require(Read(staged.payloadDir / L"Alpha/state.txt") == incoming &&
                  !fs::exists(staged.payloadDir / L"Bravo"),
              "An excluded client's locked file does not prevent a selected-client backup");
    }
    Require(Read(excluded) == "excluded client has a locked notebook", "The excluded client data stays exact");
    break;
  }
  case 3: {
    RoundBackup(sites, archive, alpha);
    const auto bytes = Read(archive);
    {
      Handle lock;
      LockPrivateFile(lock, archive, 32);
      CtBackup::StagedRestore staged;
      const auto result = CtBackup::StageValidated7zRestore(archive, stage, nullptr, nullptr, staged);
      std::cout << "RESTORE_HEADER_LOCK code=0x" << std::hex
                << static_cast<unsigned long>(result.code) << std::dec << '\n';
      Require(result.code == HRESULT_FROM_WIN32(ERROR_LOCK_VIOLATION) && !staged.validation &&
                  result.details.find(L"in use") != std::wstring::npos && !fs::exists(stage),
              "A header read lock is reported before restoring or keeping temporary output");
    }
    const auto retried = RoundStage(archive, stage, 1);
    Require(Read(retried.payloadDir / L"Alpha/state.txt") == incoming && Read(archive) == bytes,
            "Retry reopens the exact archive and stages its original content");
    break;
  }
  case 4: {
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Put(live / L"Old/state.txt", "previous client");
    unsigned calls = 0;
    bool moved = true;
    const auto refused = CtBackup::CommitStagedRestore(staged, live, recovery, DeclineXCommit, &calls, &moved);
    Require(calls == 1 && !moved && refused.code == HRESULT_FROM_WIN32(ERROR_BUSY) &&
                refused.details == L"The operator deferred this private restore." && !fs::exists(recovery) &&
                Read(live / L"Old/state.txt") == "previous client" &&
                Read(staged.payloadDir / L"Alpha/state.txt") == incoming,
            "Withheld consent preserves the current collection and the original verified stage");
    const auto retried = CtBackup::CommitStagedRestore(staged, live, recovery, nullptr, nullptr, &moved);
    Require(retried.ok() && moved && Read(live / L"Alpha/state.txt") == incoming &&
                Read(recovery / L"Old/state.txt") == "previous client",
            "A later retry installs the same seal and retains the old data");
    break;
  }
  case 5: {
    RoundBackup(sites, archive, alpha);
    fs::create_directory(stage);
    const auto original = XFileInformation(stage);
    const auto staged = RoundStage(archive, stage, 1);
    Require(XSameIdentity(original, XFileInformation(staged.stagingRoot)) &&
                Read(staged.payloadDir / L"Alpha/state.txt") == incoming,
            "Restore writes into the exact pre-reserved empty staging folder");
    break;
  }
  case 6: {
    RoundBackup(sites, archive, std::vector<std::wstring>{L"aLPHA"});
    const auto staged = RoundStage(archive, stage, 1);
    Require(fs::directory_iterator(staged.payloadDir)->path().filename() == L"Alpha" &&
                Read(staged.payloadDir / L"Alpha/state.txt") == incoming,
            "A case-insensitive selection preserves the actual client folder spelling");
    break;
  }
  case 7: {
    const std::string icon = "private icon fixture";
    const std::string notebook = "private notebook fixture";
    Put(sites / L"Alpha/client.ico", icon);
    Put(sites / L"Alpha/ctSpaces-client-notes.ctn", notebook);
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Put(live / L"Alpha/client.ico", "previous icon");
    Put(live / L"Alpha/ctSpaces-client-notes.ctn", "previous notebook");
    const auto committed = CtBackup::CommitStagedRestore(staged, live, recovery);
    Require(committed.ok() && Read(live / L"Alpha/client.ico") == icon &&
                Read(live / L"Alpha/ctSpaces-client-notes.ctn") == notebook &&
                Read(recovery / L"Alpha/client.ico") == "previous icon" &&
                Read(recovery / L"Alpha/ctSpaces-client-notes.ctn") == "previous notebook",
            "The client's icon and notebook restore together and the previous pair remains in recovery");
    break;
  }
  case 8: {
    const auto other = sites / L"Alpha/other.txt";
    Put(other, "second timestamped file");
    XSetHistoricalTimes(note, FILETIME{100000001, 30900000}, FILETIME{110000007, 30900000});
    XSetHistoricalTimes(other, FILETIME{120000011, 30900000}, FILETIME{130000019, 30900000});
    const auto first = XFileInformation(note);
    const auto second = XFileInformation(other);
    Require(CompareFileTime(&first.ftCreationTime, &second.ftCreationTime) != 0 &&
                CompareFileTime(&first.ftLastWriteTime, &second.ftLastWriteTime) != 0,
            "The two source files have distinct precise timestamps");
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    const auto restoredFirst = XFileInformation(staged.payloadDir / L"Alpha/state.txt");
    const auto restoredSecond = XFileInformation(staged.payloadDir / L"Alpha/other.txt");
    Require(CompareFileTime(&first.ftCreationTime, &restoredFirst.ftCreationTime) == 0 &&
                CompareFileTime(&first.ftLastWriteTime, &restoredFirst.ftLastWriteTime) == 0 &&
                CompareFileTime(&second.ftCreationTime, &restoredSecond.ftCreationTime) == 0 &&
                CompareFileTime(&second.ftLastWriteTime, &restoredSecond.ftLastWriteTime) == 0,
            "Archive and staging preserve the precise times on both files");
    break;
  }
  case 9: {
    RoundBackup(sites, archive, alpha);
    const auto before = RoundStage(archive, root / L"first", 1);
    Put(sites / L"Bravo/state.txt", "new selection member");
    Put(note, "new previous-member snapshot");
    RoundBackup(sites, archive, std::vector<std::wstring>{L"Alpha", L"Bravo"});
    const auto expanded = RoundStage(archive, stage, 2);
    Require(Read(before.payloadDir / L"Alpha/state.txt") == incoming &&
                Read(expanded.payloadDir / L"Alpha/state.txt") == "new previous-member snapshot" &&
                Read(expanded.payloadDir / L"Bravo/state.txt") == "new selection member",
            "Replacing a backup with additional selected clients stages the expanded roster");
    break;
  }
  case 10: {
    RoundBackup(sites, archive, alpha);
    const auto staged = RoundStage(archive, stage, 1);
    Put(live / L"Old/state.txt", "old live contents");
    Put(recovery, "independent file occupies the selected recovery name");
    const auto original = XFileInformation(recovery);
    bool moved = true;
    const auto refused = CtBackup::CommitStagedRestore(staged, live, recovery, nullptr, nullptr, &moved);
    Require(refused.code == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS) && !moved &&
                Read(live / L"Old/state.txt") == "old live contents",
            "An ordinary file at the recovery name refuses commit without moving the live client");
    const auto alternate = live.parent_path() / L"alternate";
    const auto retried = CtBackup::CommitStagedRestore(staged, live, alternate, nullptr, nullptr, &moved);
    Require(retried.ok() && moved && Read(live / L"Alpha/state.txt") == incoming &&
                Read(alternate / L"Old/state.txt") == "old live contents" &&
                XSameIdentity(original, XFileInformation(recovery)) &&
                Read(recovery) == "independent file occupies the selected recovery name",
            "A fresh recovery name preserves the occupying file and commits the same seal");
    break;
  }
  }
  Require(_7zTest7z(archive.c_str(), nullptr, nullptr) == S_OK,
          "The round leaves its primary private archive CRC-valid");
}
