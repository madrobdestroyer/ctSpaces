constexpr std::array roundYLabels{
    "incoming-client-reserve-refusal", "incoming-file-one-over-final-budget",
    "incoming-file-at-final-budget", "compressed-source-restores-logical-bytes",
    "sparse-source-restores-logical-bytes", "literal-punctuation-payload-roundtrip",
    "released-archive-handle-after-stage", "live-directory-lease-retry",
    "reuse-refused-stage-with-independent-archive", "omitted-client-appears-during-scan"};

void MakeCompressedFixture(const fs::path &file) {
  const Handle handle{CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                                    nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
  USHORT format = COMPRESSION_FORMAT_DEFAULT;
  DWORD returned{};
  Require(handle.value != INVALID_HANDLE_VALUE &&
              DeviceIoControl(handle.value, FSCTL_SET_COMPRESSION, &format, sizeof(format),
                              nullptr, 0, &returned, nullptr),
          "Enable ordinary NTFS compression on the exact private file");
}

std::string MakeSparseFixture(const fs::path &file) {
  const std::string prefix = "private leading extent";
  const std::string suffix = "private trailing extent";
  Put(file, prefix);
  const Handle handle{CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
  DWORD returned{};
  Require(handle.value != INVALID_HANDLE_VALUE &&
              DeviceIoControl(handle.value, FSCTL_SET_SPARSE, nullptr, 0,
                              nullptr, 0, &returned, nullptr),
          "Make the exact private file sparse with the native filesystem API");
  LARGE_INTEGER offset{};
  offset.QuadPart = 128 * 1024;
  DWORD written{};
  Require(SetFilePointerEx(handle.value, offset, nullptr, FILE_BEGIN) &&
              WriteFile(handle.value, suffix.data(), static_cast<DWORD>(suffix.size()),
                        &written, nullptr) && written == suffix.size(),
          "Write a real trailing extent past the sparse hole");
  return prefix + std::string(static_cast<size_t>(offset.QuadPart) - prefix.size(), '\0') + suffix;
}

struct OmittedClientChange {
  fs::path incoming;
  bool created = false;
};

void AddOmittedClientDuringSourceCheck(void *context, const _7zProgressInfo &progress) {
  auto &change = *static_cast<OmittedClientChange *>(context);
  if (!change.created && progress.phase == _7zProgressPhase::CheckingSource) {
    Put(change.incoming, "new independent unselected client");
    change.created = true;
  }
}

void RoundYCase(const fs::path &root, unsigned round) {
  const auto sites = root / L"s/Sites";
  const auto archive = root / L"out/backup.7z";
  const auto stage = root / L"stage";
  const auto live = root / L"live/Sites";
  const auto recovery = root / L"live/keep0";
  const auto note = sites / L"Alpha/state.txt";
  const auto alpha = std::vector<std::wstring>{L"Alpha"};
  const std::string payload = "private current backup data";
  std::cout << "BACKUP_ROUND_Y_CASE " << roundYLabels[round - 1] << '\n';
  fs::create_directory(archive.parent_path());
  constexpr auto fileLimit = CtBackup::Detail::kLegacyMaximumFilePathCharacters;
  constexpr auto browserTail = CtBackup::Detail::kNewClientManagedFileTailCharacters;

  switch (round) {
  case 1: {
    const auto prefix = live.native().size() + 1;
    Require(prefix + browserTail < fileLimit, "The private live prefix leaves room for an ordinary client");
    const std::wstring client(fileLimit - prefix - browserTail + 1, L'P');
    Require(CtBackup::Detail::IsValidClientDirectoryName(client) &&
                !CtBackup::Detail::IsNewClientTargetPathWithinLegacyBudget(live, client),
            "The ordinary client label exceeds the destination's managed path reserve by one unit");
    Put(sites / client / L"state.txt", payload);
    RoundBackup(sites, archive, std::vector<std::wstring>{client});
    const auto sealed = RoundStage(archive, stage, 1);
    Put(live / L"Old/state.txt", "original live");
    const auto pathCheck = CtBackup::ValidateStagedRestoreDestination(sealed, live);
    const auto refused = CtBackup::CommitStagedRestore(sealed, live, recovery);
    Require(pathCheck.code == HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE) &&
                refused.code == pathCheck.code && !fs::exists(recovery) &&
                Read(live / L"Old/state.txt") == "original live" &&
                Read(sealed.payloadDir / client / L"state.txt") == payload,
            "The known client path mismatch preserves the original Sites and exact stage");
    break;
  }
  case 2:
  case 3: {
    const auto wanted = fileLimit + (round == 2 ? 1 : 0);
    const auto prefix = (live / L"Alpha").native().size() + 1;
    Require(prefix < wanted, "The private destination has a positive leaf-name budget");
    const std::wstring name(wanted - prefix, L'n');
    const auto leaf = fs::path(L"Alpha") / name;
    Require((live / leaf).native().size() == wanted && (sites / leaf).native().size() <= fileLimit,
            "The same ordinary leaf fits its source and reaches the exact destination boundary");
    Put(sites / leaf, payload);
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    const auto stagedLeaf = CtRestoreIo::Path(sealed.payloadDir / leaf);
    Require(Read(stagedLeaf) == payload, "Independent extended I/O reads the exact stored leaf");
    Put(live / L"Old/state.txt", "original live");
    const auto pathCheck = CtBackup::ValidateStagedRestoreDestination(sealed, live);
    const auto result = CtBackup::CommitStagedRestore(sealed, live, recovery);
    if (round == 2) {
      Require(pathCheck.code == HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE) &&
                  result.code == pathCheck.code && !fs::exists(recovery) &&
                  Read(stagedLeaf) == payload && Read(live / L"Old/state.txt") == "original live",
              "One extra destination path unit refuses install without changing current or staged data");
    } else {
      Require(pathCheck.ok() && result.ok() && !fs::exists(stage) &&
                  Read(CtRestoreIo::Path(live / leaf)) == payload &&
                  Read(recovery / L"Old/state.txt") == "original live",
              "Restore installs the exact final file at the advertised 259-unit boundary");
    }
    break;
  }
  case 4: {
    const std::string bytes = std::string(48 * 1024, 'p') + "ordinary compressed file tail";
    Put(note, bytes);
    MakeCompressedFixture(note);
    Require((GetFileAttributesW(note.c_str()) & FILE_ATTRIBUTE_COMPRESSED) && Read(note) == bytes,
            "The source really is compressed and presents the expected logical data");
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    Require(Read(sealed.payloadDir / L"Alpha/state.txt") == bytes &&
                (GetFileAttributesW(note.c_str()) & FILE_ATTRIBUTE_COMPRESSED),
            "The backup restores all logical bytes while leaving original NTFS compression in place");
    break;
  }
  case 5: {
    const auto bytes = MakeSparseFixture(note);
    Require((GetFileAttributesW(note.c_str()) & FILE_ATTRIBUTE_SPARSE_FILE) && Read(note) == bytes,
            "The source has a real sparse hole with intact surrounding extents");
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    Require(Read(sealed.payloadDir / L"Alpha/state.txt") == bytes &&
                (GetFileAttributesW(note.c_str()) & FILE_ATTRIBUTE_SPARSE_FILE),
            "The restored logical data preserves both extents and every zero in the source hole");
    break;
  }
  case 6: {
    const fs::path leaf = L"Alpha/Customer's [closed]/[Content] & review.txt";
    Put(sites / leaf, payload);
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    Put(live / L"Old/state.txt", "original live");
    Require(CtBackup::CommitStagedRestore(sealed, live, recovery).ok() &&
                Read(live / leaf) == payload && Read(recovery / L"Old/state.txt") == "original live",
            "Windows-legal punctuation remains literal through an ordinary backup and committed restore");
    break;
  }
  case 7: {
    Put(note, payload);
    RoundBackup(sites, archive, alpha);
    const auto exactArchive = Read(archive);
    const auto sealed = RoundStage(archive, stage, 1);
    {
      const Handle exclusive{CreateFileW(archive.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                                     nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
      Require(exclusive.value != INVALID_HANDLE_VALUE, "Staging releases all archive handles for a separate owner");
      Put(live / L"Old/state.txt", "original live");
      Require(CtBackup::CommitStagedRestore(sealed, live, recovery).ok() &&
                  Read(live / L"Alpha/state.txt") == payload && Read(recovery / L"Old/state.txt") == "original live",
              "Commit consumes the authenticated stage without needing to reopen the archive");
    }
    Require(Read(archive) == exactArchive, "Independent handle ownership does not change the original archive");
    break;
  }
  case 8: {
    Put(note, payload);
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    Put(live / L"Old/state.txt", "original live");
    const auto identity = XFileInformation(live);
    {
      const Handle reader{CreateFileW(live.c_str(), FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
      Require(reader.value != INVALID_HANDLE_VALUE, "Hold the original live directory without sharing delete");
      const auto refused = CtBackup::CommitStagedRestore(sealed, live, recovery);
      Require(refused.code == HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION) && !fs::exists(recovery) &&
                  XSameIdentity(identity, XFileInformation(live)) &&
                  Read(live / L"Old/state.txt") == "original live" && Read(sealed.payloadDir / L"Alpha/state.txt") == payload,
              "A held original live directory refuses commit without consuming the seal");
    }
    Require(CtBackup::CommitStagedRestore(sealed, live, recovery).ok() &&
                XSameIdentity(identity, XFileInformation(recovery)) && Read(live / L"Alpha/state.txt") == payload,
            "The same seal succeeds once the original owner's lease closes");
    break;
  }
  case 9: {
    Put(note, "first independent archive");
    RoundBackup(sites, archive, alpha);
    const auto second = root / L"second/backup.7z";
    fs::create_directory(second.parent_path());
    Put(note, payload);
    RoundBackup(sites, second, alpha);
    {
      Handle lock;
      LockPrivateFile(lock, archive, 32);
      CtBackup::StagedRestore refused;
      const auto result = CtBackup::StageValidated7zRestore(archive, stage, nullptr, nullptr, refused);
      Require(result.code == HRESULT_FROM_WIN32(ERROR_LOCK_VIOLATION) && !refused.validation && !fs::exists(stage),
              "The first valid input's read refusal leaves the private staging path reusable");
      const auto sealed = RoundStage(second, stage, 1);
      Require(Read(sealed.payloadDir / L"Alpha/state.txt") == payload,
              "A different valid archive stages exact bytes at the same path while the first remains locked");
    }
    break;
  }
  case 10: {
    Put(note, payload);
    OmittedClientChange unavailable{sites / L"Bravo/state.txt"};
    CtBackup::BackupOptions options;
    options.selectedClientNames = alpha;
    options.detailedProgress = AddOmittedClientDuringSourceCheck;
    options.detailedProgressUser = &unavailable;
    const auto made = CtBackup::CreateValidated7zBackup(sites, archive, CTSPACES_VERSION_TEXT, nullptr, nullptr, options);
    Require(unavailable.created && made.ok() && made.details.empty() && Entries(archive.parent_path()) == 1,
            "An unselected ordinary client introduced during the source check leaves publication valid");
    const auto sealed = RoundStage(archive, stage, 1);
    Require(Read(sealed.payloadDir / L"Alpha/state.txt") == payload &&
                !fs::exists(sealed.payloadDir / L"Bravo") &&
                Read(unavailable.incoming) == "new independent unselected client",
            "The original explicit selection stays isolated from the new independent client");
    break;
  }
  }
  Require(_7zTest7z(archive.c_str(), nullptr, nullptr) == S_OK,
          "The primary independently valid archive remains CRC-clean");
}
