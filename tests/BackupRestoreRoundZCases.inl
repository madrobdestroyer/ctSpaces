constexpr std::array roundZLabels{
    "successive-restores-preserve-two-old-collections",
    "uppercase-backup-suffix-in-dotted-parent",
    "backup-freezes-selection-before-progress",
    "publication-notification-refusal-keeps-exact-prior-backup",
    "supplementary-plane-client-folder-and-file",
    "independent-stages-from-one-archive",
    "missing-source-backup-preserves-prior-until-retry",
    "moved-archive-retry-keeps-an-independent-seal",
    "readonly-directory-metadata-and-payload",
    "leading-periods-in-ordinary-names"};

struct RoundZProgressSelection {
  CtBackup::BackupOptions *options;
  bool changed = false;
};

void ChangeSelectionWhilePreparing(void *user, const _7zProgressInfo &info) {
  auto &proof = *static_cast<RoundZProgressSelection *>(user);
  if (info.phase != _7zProgressPhase::Preparing)
    return;
  proof.options->selectedClientNames = std::vector<std::wstring>{L"Bravo"};
  proof.changed = true;
}

void StopAtPublicationNotification(void *user, const _7zProgressInfo &info) {
  if (info.phase != _7zProgressPhase::Publishing)
    return;
  *static_cast<bool *>(user) = true;
  throw std::runtime_error("independent progress callback stopped publication");
}

void RoundZCase(const fs::path &root, unsigned round) {
  const auto sites = root / L"data/Sites";
  const auto output = root / (round == 2 ? L"snapshot.2026" : L"out");
  const auto archive = output / (round == 2 ? L"archive.7Z" : L"backup.7z");
  const auto stage = root / L"stage";
  const auto live = root / L"live/Sites";
  const auto recovery = live.parent_path() / L"keep0";
  const auto note = sites / L"Alpha/state.txt";
  const auto alpha = std::vector<std::wstring>{L"Alpha"};
  const std::string content = "private replacement state";
  std::cout << "BACKUP_ROUND_Z_CASE " << roundZLabels[round - 1] << '\n';
  fs::create_directory(output);

  switch (round) {
  case 1: {
    Put(note, "first backup state");
    RoundBackup(sites, archive, alpha);
    const auto first = RoundStage(archive, stage, 1);
    const auto firstBytes = Read(archive);

    Put(live / L"Old/state.txt", "original collection");
    const auto original = XFileInformation(live);
    Require(CtBackup::CommitStagedRestore(first, live, recovery).ok(),
            "Commit the first verified restore");
    const auto firstInstallation = XFileInformation(live);

    const auto nextArchive = root / L"next/next.7z";
    fs::create_directory(nextArchive.parent_path());
    Put(note, content);
    RoundBackup(sites, nextArchive, alpha);
    const auto second = RoundStage(nextArchive, root / L"next-stage", 1);
    const auto nextRecovery = live.parent_path() / L"keep1";
    Require(CtBackup::CommitStagedRestore(second, live, nextRecovery).ok() &&
                Read(live / L"Alpha/state.txt") == content &&
                XSameIdentity(original, XFileInformation(recovery)) &&
                Read(recovery / L"Old/state.txt") == "original collection" &&
                XSameIdentity(firstInstallation, XFileInformation(nextRecovery)) &&
                Read(nextRecovery / L"Alpha/state.txt") == "first backup state" &&
                Read(archive) == firstBytes,
            "Two successive restores retain each immediately previous collection by exact identity");
    break;
  }
  case 2: {
    Put(note, content);
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    Require(Read(sealed.payloadDir / L"Alpha/state.txt") == content &&
                archive.extension() == L".7Z" && output.extension() == L".2026",
            "The exact uppercase backup suffix and dotted parent are ordinary selectable paths");
    break;
  }
  case 3: {
    Put(note, content);
    Put(sites / L"Bravo/state.txt", "different unselected data");
    CtBackup::BackupOptions options;
    options.selectedClientNames = alpha;
    RoundZProgressSelection change{&options};
    options.detailedProgress = ChangeSelectionWhilePreparing;
    options.detailedProgressUser = &change;
    const auto made = CtBackup::CreateValidated7zBackup(
        sites, archive, CTSPACES_VERSION_TEXT, nullptr, nullptr, options);
    Require(change.changed && options.selectedClientNames->front() == L"Bravo" && made.ok() &&
                made.details.empty() && Entries(output) == 1,
            "The caller changed its selection during preparation while the original backup completed");
    const auto sealed = RoundStage(archive, stage, 1);
    Require(Read(sealed.payloadDir / L"Alpha/state.txt") == content &&
                !fs::exists(sealed.payloadDir / L"Bravo"),
            "The operation stages only the selection copied before progress ran");
    break;
  }
  case 4: {
    Put(note, "earlier archive data");
    RoundBackup(sites, archive, alpha);
    const auto priorArchive = Read(archive);
    const auto priorArchiveId = XFileInformation(archive);
    Put(note, content);
    bool publicationReached = false;
    CtBackup::BackupOptions options;
    options.selectedClientNames = alpha;
    options.detailedProgress = StopAtPublicationNotification;
    options.detailedProgressUser = &publicationReached;
    const auto stopped = CtBackup::CreateValidated7zBackup(
        sites, archive, CTSPACES_VERSION_TEXT, nullptr, nullptr, options);
    Require(publicationReached && stopped.code == E_ABORT &&
                stopped.details.find(L"interrupted before publication") != std::wstring::npos &&
                Read(archive) == priorArchive && XSameIdentity(priorArchiveId, XFileInformation(archive)) &&
                Entries(output) == 1,
            "A refused publication notification keeps the earlier verified archive and clears its private work files");
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    Require(Read(sealed.payloadDir / L"Alpha/state.txt") == content,
            "The original destination accepts new exact data on retry");
    break;
  }
  case 5: {
    const std::wstring client = L"Client \U0001F4C1";
    const auto leaf = fs::path(client) / L"Folder \U0001F5C2" / L"Notes \U0001F4DD.txt";
    Put(sites / leaf, content);
    Put(sites / L"Client/state.txt", "unselected client's data");
    RoundBackup(sites, archive, std::vector<std::wstring>{client});
    const auto sealed = RoundStage(archive, stage, 1);
    Put(live / L"Old/state.txt", "previous client");
    Require(CtBackup::CommitStagedRestore(sealed, live, recovery).ok() &&
                Read(live / leaf) == content && !fs::exists(live / L"Client") &&
                Read(recovery / L"Old/state.txt") == "previous client",
            "Supplementary-plane UTF-16 name pairs survive a selected backup and live restore");
    break;
  }
  case 6: {
    Put(note, content);
    RoundBackup(sites, archive, alpha);
    const auto first = RoundStage(archive, stage, 1);
    const auto second = RoundStage(archive, root / L"stage2", 1);
    const auto firstIdentity = XFileInformation(first.payloadDir);
    const auto secondIdentity = XFileInformation(second.payloadDir);
    Require(!XSameIdentity(firstIdentity, secondIdentity), "The two staging trees own different native objects");
    const auto otherLive = root / L"other/Sites";
    const auto otherRecovery = otherLive.parent_path() / L"keep0";
    fs::create_directory(otherLive.parent_path());
    fs::create_directory(live.parent_path());
    Require(CtBackup::CommitStagedRestore(second, otherLive, otherRecovery).ok() &&
                XSameIdentity(secondIdentity, XFileInformation(otherLive)) &&
                XSameIdentity(firstIdentity, XFileInformation(first.payloadDir)),
            "Installing the second seal leaves the first staged collection available");
    Require(CtBackup::CommitStagedRestore(first, live, recovery).ok() &&
                XSameIdentity(firstIdentity, XFileInformation(live)) &&
                Read(live / L"Alpha/state.txt") == content && Read(otherLive / L"Alpha/state.txt") == content &&
                !fs::exists(recovery) && !fs::exists(otherRecovery),
            "Both independent seals install with no recovery when their destinations were empty");
    break;
  }
  case 7: {
    const auto otherSites = root / L"older/Sites";
    Put(otherSites / L"Old/state.txt", "earlier archive data");
    RoundBackup(otherSites, archive, std::nullopt);
    const auto prior = Read(archive);
    const auto priorIdentity = XFileInformation(archive);
    const auto refused = CtBackup::CreateValidated7zBackup(
        sites, archive, CTSPACES_VERSION_TEXT, nullptr, nullptr);
    Require(!refused.ok() && Read(archive) == prior &&
                XSameIdentity(priorIdentity, XFileInformation(archive)) && Entries(output) == 1,
            "Missing source profiles cannot consume the earlier archive");
    Put(note, content);
    RoundBackup(sites, archive, std::nullopt);
    const auto sealed = RoundStage(archive, stage, 1);
    Require(Read(sealed.payloadDir / L"Alpha/state.txt") == content &&
                !fs::exists(sealed.payloadDir / L"Old"),
            "The original destination can be retried when the source folder becomes ready");
    break;
  }
  case 8: {
    Put(note, content);
    RoundBackup(sites, archive, alpha);
    const auto earlier = RoundStage(archive, stage, 1);
    const auto earlierId = XFileInformation(earlier.payloadDir);
    const auto newArchive = root / L"relocated.7z";
    const auto archiveId = XFileInformation(archive);
    const auto moved = MoveFileW(archive.c_str(), newArchive.c_str());
    Require(moved && XSameIdentity(archiveId, XFileInformation(newArchive)),
            "Move the private verified archive to a new ordinary filename");
    CtBackup::StagedRestore refused;
    const auto retryStage = root / L"retry";
    const auto missing = CtBackup::StageValidated7zRestore(archive, retryStage, nullptr, nullptr, refused);
    Require(missing.code == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) &&
                !refused.validation && !fs::exists(retryStage) &&
                XSameIdentity(earlierId, XFileInformation(earlier.payloadDir)),
            "Choosing the stale archive name refuses cleanly and keeps an independent stage usable");
    const auto retried = RoundStage(newArchive, retryStage, 1);
    Require(Read(retried.payloadDir / L"Alpha/state.txt") == content &&
                Read(earlier.payloadDir / L"Alpha/state.txt") == content,
            "Selecting the relocated archive produces a separate exact stage");
    Require(_7zTest7z(newArchive.c_str(), nullptr, nullptr) == S_OK,
            "The relocated archive remains independently CRC-valid");
    return;
  }
  case 9: {
    const auto dir = sites / L"Alpha/Read-only folder";
    Put(dir / L"settings.bin", content);
    const auto original = GetFileAttributesW(dir.c_str());
    Require(original != INVALID_FILE_ATTRIBUTES &&
                SetFileAttributesW(dir.c_str(), original | FILE_ATTRIBUTE_READONLY) &&
                (GetFileAttributesW(dir.c_str()) & FILE_ATTRIBUTE_READONLY),
            "Windows set and reports the read-only flag on the exact ordinary source directory");
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    const auto restored = sealed.payloadDir / L"Alpha/Read-only folder";
    Require(Read(restored / L"settings.bin") == content &&
                (GetFileAttributesW(restored.c_str()) & FILE_ATTRIBUTE_READONLY) &&
                (GetFileAttributesW(dir.c_str()) & FILE_ATTRIBUTE_READONLY),
            "The staged directory keeps its stored read-only flag and exact contents");
    break;
  }
  case 10: {
    const auto leaf = fs::path(L"Alpha/.ordinary/.settings");
    Put(sites / leaf, content);
    Put(sites / L"Alpha/.ordinary/settings", "same name without the leading period");
    RoundBackup(sites, archive, alpha);
    const auto sealed = RoundStage(archive, stage, 1);
    fs::create_directory(live.parent_path());
    Require(CtBackup::CommitStagedRestore(sealed, live, recovery).ok() &&
                Read(live / leaf) == content &&
                Read(live / L"Alpha/.ordinary/settings") == "same name without the leading period",
            "Leading periods survive as literal path content without conflating ordinary sibling files");
    break;
  }
  }
  Require(_7zTest7z(archive.c_str(), nullptr, nullptr) == S_OK,
          "The primary archive remains independently CRC-valid");
}
