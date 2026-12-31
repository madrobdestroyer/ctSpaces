#include "../GuidedWalkthrough.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace fs = std::filesystem;
using guided_walkthrough::Catalog;
using guided_walkthrough::State;

namespace {

void Expect(bool condition, const char *message) {
  if (!condition)
    throw std::runtime_error(message);
}

class TemporaryDirectory {
public:
  TemporaryDirectory() {
    wchar_t tempPath[MAX_PATH]{};
    const DWORD length = GetTempPathW(MAX_PATH, tempPath);
    if (length == 0 || length >= MAX_PATH)
      throw std::runtime_error("GetTempPathW failed");
    for (unsigned attempt = 0; attempt != 64; ++attempt) {
      path_ = fs::path(tempPath) /
              (L"ctSpaces-guide-test-" +
               std::to_wstring(GetCurrentProcessId()) + L"-" +
               std::to_wstring(GetTickCount64()) + L"-" +
               std::to_wstring(attempt));
      if (CreateDirectoryW(path_.c_str(), nullptr))
        return;
      if (GetLastError() != ERROR_ALREADY_EXISTS)
        break;
    }
    throw std::runtime_error("could not create a unique guide fixture");
  }

  ~TemporaryDirectory() {
    std::error_code error;
    fs::remove_all(path_, error);
  }

  const fs::path &path() const { return path_; }

private:
  fs::path path_;
};

void WriteText(const fs::path &path, const std::string &text) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  Expect(static_cast<bool>(output), "could not create guide fixture");
  output << text;
  output.flush();
  Expect(static_cast<bool>(output), "could not write guide fixture");
}

std::wstring ReadIni(const fs::path &path, const wchar_t *section,
                     const wchar_t *key) {
  wchar_t value[64]{};
  GetPrivateProfileStringW(section, key, L"", value,
                           static_cast<DWORD>(std::size(value)),
                           path.c_str());
  return value;
}

void TestCatalogContract() {
  const auto &topics = Catalog();
  Expect(topics.size() == 15, "the walkthrough catalog must contain 15 topics");

  std::set<std::wstring> ids;
  std::set<std::wstring> announced;
  std::map<std::wstring, std::wstring> announcementTitles;
  for (size_t index = 0; index < topics.size(); ++index) {
    const auto &topic = topics[index];
    Expect(topic.id && topic.id[0], "walkthrough topic id is empty");
    Expect(topic.title && topic.title[0], "walkthrough topic title is empty");
    Expect(topic.location && topic.location[0],
           "walkthrough topic location is empty");
    Expect(topic.body && topic.body[0], "walkthrough topic body is empty");
    Expect(topic.revision != 0, "walkthrough topic revision is zero");
    Expect(ids.emplace(topic.id).second,
           "walkthrough topic ids must be stable and unique");
    if (topic.announce) {
      Expect(topic.announcementTitle && topic.announcementTitle[0],
             "announced topic has no dedicated announcement title");
      Expect(topic.announcementBody && topic.announcementBody[0],
             "announced topic has no dedicated announcement body");
      Expect(std::wstring(topic.announcementTitle) != topic.title,
             "announced topic reused its full-guide title");
      Expect(std::wstring(topic.announcementBody) != topic.body,
             "announced topic reused its full-guide body");
      announced.emplace(topic.id);
      announcementTitles.emplace(topic.id, topic.announcementTitle);
    } else {
      Expect(!topic.announcementTitle && !topic.announcementBody,
             "non-announced topic unexpectedly exposes announcement copy");
    }
  }
  const std::set<std::wstring> expectedAnnounced = {
      L"browsers_restore", L"sessions",  L"pins_shortcuts", L"identity",
      L"organize",         L"cleanup",   L"appearance",     L"updates",
      L"client_filter", L"close_all", L"client_notes", L"create_open", L"backup_restore"};
  Expect(announced == expectedAnnounced,
         "announced guide topics do not match the since-5.2.0.14 contract");
  const std::map<std::wstring, std::wstring> expectedAnnouncementTitles = {
      {L"browsers_restore", L"Firefox & browser slots"},
      {L"sessions", L"Reorder open tabs"},
      {L"pins_shortcuts", L"Links, shortcuts & ordering"},
      {L"identity", L"Client-first window titles"},
      {L"organize", L"Rename & archive clients"},
      {L"cleanup", L"Two bulk-delete tools"},
      {L"appearance", L"Improved themed popups"},
      {L"updates", L"Guides & visual tour"},
      {L"create_open", L"Choose what opens with a client"},
      {L"backup_restore", L"Add clients and update links together"},
      {L"client_filter", L"Find clients by part of a name"},
      {L"close_all", L"Close all browser windows"},
      {L"client_notes", L"Client Notes"}};
  Expect(announcementTitles == expectedAnnouncementTitles,
         "dedicated announcement titles do not match the release contract");
}

void TestRevisionProgressContract() {
  const auto &topics = Catalog();
  const std::map<std::wstring, unsigned> expectedRevisions = {
      {L"welcome", 1},          {L"create_open", 4},
      {L"browsers_restore", 3}, {L"sessions", 4},
      {L"pins_shortcuts", 4},   {L"temporary_default", 2},
      {L"identity", 4},         {L"organize", 3},
      {L"cleanup", 3},          {L"backup_restore", 5},
      {L"appearance", 3},       {L"updates", 4},
      {L"client_filter", 1}, {L"close_all", 1}, {L"client_notes", 4}};
  Expect(expectedRevisions.size() == topics.size(),
          "revision contract does not cover the catalog");
  for (const auto &topic : topics) {
    const std::wstring id = topic.id;
    const std::wstring_view body(topic.body);
    Expect(body.find(L"Workspace")==body.npos && body.find(L"Options >")==body.npos &&
           std::wstring_view(topic.location).find(L"Options >")==body.npos,
           "guides cannot point to the retired workspace or former flat menu");
    if(id==L"create_open" || id==L"backup_restore")
      Expect(body.find(L"regular browser")!=body.npos && body.find(L"Manage clients")!=body.npos,
             "guide should explain the regular browser destination in Manage clients");
    if(id==L"backup_restore")
      Expect(body.find(L".ctsetup")!=body.npos && body.find(L"favorites and bookmarks")!=body.npos &&
             body.find(L"fresh sign-in")!=body.npos && body.find(L".7z")!=body.npos &&
             body.find(L"Open with client is off by default")!=body.npos && body.find(L"Use checked links")!=body.npos &&
             body.find(L"Links only")!=body.npos && body.find(L"Update links")!=body.npos &&
             body.find(L"Add + update")!=body.npos && body.find(L"Only new clients get bookmarks")!=body.npos &&
             body.find(L"Import setup")!=body.npos && body.find(L"Restore backup")!=body.npos,
             "guide distinguishes onboarding from full profile restore");
    if(id==L"create_open")
      Expect(body.find(L"When I open this client")!=body.npos && body.find(L"Save changes")!=body.npos,
             "guide locates startup settings and explains saving them");
    if (id == L"client_notes")
      Expect(body.find(L"More > Link browser") != std::wstring_view::npos &&
                 body.find(L"regular browser") != std::wstring_view::npos,
             "Notes must explain where to set the browser shared with saved links");
    const auto expected = expectedRevisions.find(id);
    Expect(expected != expectedRevisions.end(),
           "revision contract contains an unknown topic");
    Expect(topic.revision == expected->second,
           "topic revision does not match the guide progress contract");
  }

  const std::map<std::wstring, unsigned> prior602Revisions = {
      {L"welcome", 1},          {L"create_open", 2},
      {L"browsers_restore", 2}, {L"sessions", 3},
      {L"pins_shortcuts", 3},   {L"temporary_default", 2},
      {L"identity", 3},         {L"organize", 2},
      {L"cleanup", 2},          {L"backup_restore", 1},
      {L"appearance", 2},       {L"updates", 3},
      {L"client_filter", 0}, {L"close_all", 0}, {L"client_notes", 0}};
  Expect(prior602Revisions.size() == topics.size(),
         "6.0.2 progress contract does not cover the catalog");
  State oldRead;
  oldRead.readRevisions.reserve(topics.size());
  for (size_t index = 0; index < topics.size(); ++index) {
    const std::wstring id = topics[index].id;
    oldRead.readRevisions.push_back(prior602Revisions.at(id));
  }
  for (size_t index = 0; index < topics.size(); ++index) {
    const std::wstring id = topics[index].id;
    const bool shouldBeUnread = expectedRevisions.at(id) >
                                prior602Revisions.at(id);
    Expect(guided_walkthrough::IsUnread(oldRead, index) == shouldBeUnread,
           "6.0.2 progress did not expose exactly the changed topics");
  }
  Expect(guided_walkthrough::HasUnreadAnnouncement(oldRead),
         "6.0.2 progress did not expose the announced update");
  const std::set<std::wstring> expectedAnnounced = {
      L"browsers_restore", L"sessions",  L"pins_shortcuts", L"identity",
      L"organize",         L"cleanup",   L"appearance",     L"updates",
      L"client_filter", L"close_all", L"client_notes", L"create_open", L"backup_restore"};
  const auto unread = guided_walkthrough::UnreadAnnouncementIndices(oldRead);
  Expect(unread.size() == expectedAnnounced.size(),
         "6.0.2 progress exposed the wrong What's new topic count");
  std::set<std::wstring> unreadIds;
  for (const size_t index : unread)
    unreadIds.emplace(topics[index].id);
  Expect(unreadIds == expectedAnnounced,
         "6.0.2 progress exposed the wrong What's new topics");

  State priorReleaseRead;
  priorReleaseRead.readRevisions.resize(topics.size(), 0);
  for (size_t index = 0; index < topics.size(); ++index) {
    const std::wstring id = topics[index].id;
    if (id != L"client_filter" && id != L"close_all" &&
        id != L"client_notes")
      priorReleaseRead.readRevisions[index] = topics[index].revision;
  }
  const auto newAnnouncements =
      guided_walkthrough::UnreadAnnouncementIndices(priorReleaseRead);
  std::set<std::wstring> newIds;
  for (size_t index : newAnnouncements)
    newIds.emplace(topics[index].id);
  Expect(newIds == std::set<std::wstring>{L"client_filter", L"close_all",
                                           L"client_notes"},
         "previous release progress must announce only the three new workflows");

  State futureRead;
  State priorPreview;
  for(const auto &topic:topics) {
    std::wstring_view id(topic.id);
    priorPreview.readRevisions.push_back(id==L"create_open"?3u:id==L"backup_restore"?2u:topic.revision);
  }
  const auto revised=guided_walkthrough::UnreadAnnouncementIndices(priorPreview);
  Expect(revised.size()==2 && std::wstring_view(topics[revised[0]].id)==L"create_open" &&
         std::wstring_view(topics[revised[1]].id)==L"backup_restore",
         "a fully read prior preview announces only client opening choices and bookmark sharing");
  State priorLinkImport;
  for(const auto &topic:topics)
    priorLinkImport.readRevisions.push_back(std::wstring_view(topic.id)==L"backup_restore"?3u:topic.revision);
  const auto linksOnly=guided_walkthrough::UnreadAnnouncementIndices(priorLinkImport);
  Expect(linksOnly.size()==1 && std::wstring_view(topics[linksOnly[0]].id)==L"backup_restore",
         "a fully read bookmark preview announces only links for existing clients");
  State priorSeparateImports;
  for(const auto &topic:topics)
    priorSeparateImports.readRevisions.push_back(std::wstring_view(topic.id)==L"backup_restore"?4u:topic.revision);
  const auto combined=guided_walkthrough::UnreadAnnouncementIndices(priorSeparateImports);
  Expect(combined.size()==1 && std::wstring_view(topics[combined[0]].id)==L"backup_restore",
         "the links-only preview announces just the combined import");
  State previousNotesRead;
  for (const auto &topic : topics)
    previousNotesRead.readRevisions.push_back(
        std::wstring_view(topic.id) == L"client_notes" ? 1 : topic.revision);
  const auto revisedNotes = guided_walkthrough::UnreadAnnouncementIndices(previousNotesRead);
  Expect(revisedNotes.size() == 1 &&
         std::wstring_view(topics[revisedNotes.front()].id) == L"client_notes",
         "6.1 progress announces only the updated notes editor");
  futureRead.readRevisions.assign(topics.size(), 999);
  for (size_t index = 0; index < topics.size(); ++index)
    Expect(!guided_walkthrough::IsUnread(futureRead, index),
           "a future revision was treated as unread");
  Expect(!guided_walkthrough::HasUnreadAnnouncement(futureRead),
         "a future revision left What's new announced");
  for (size_t index = 0; index < topics.size(); ++index) {
    Expect(guided_walkthrough::ReadTopicMutations(futureRead, index, false)
                   .empty(),
           "a future revision generated a redundant read mutation");
    const unsigned before = futureRead.readRevisions[index];
    guided_walkthrough::ApplyTopicRead(futureRead, index);
    Expect(futureRead.readRevisions[index] == before,
           "applying a current topic downgraded a future revision");
  }
}

void TestFreshFolderDetection() {
  TemporaryDirectory temporary;
  const fs::path absent = temporary.path() / L"absent";
  Expect(guided_walkthrough::IsFreshDataFolder(absent),
         "an absent data folder is not recognized as fresh");

  const fs::path empty = temporary.path() / L"empty";
  Expect(fs::create_directory(empty), "could not create empty fixture");
  Expect(guided_walkthrough::IsFreshDataFolder(empty),
         "an empty data folder is not recognized as fresh");

  for (const wchar_t *name : {L"config.ini", L"Sites", L"Default", L"Temp"}) {
    const fs::path knownPath = empty / name;
    if (std::wstring(name) == L"config.ini")
      WriteText(knownPath, "[guide]\r\nwelcome_pending=0\r\n");
    else
      fs::create_directory(knownPath);
    Expect(!guided_walkthrough::IsFreshDataFolder(empty),
           "known config/profile data was treated as a fresh folder");
    if (std::wstring(name) == L"config.ini")
      fs::remove(knownPath);
    else
      fs::remove_all(knownPath);
  }

  const fs::path regularFile = temporary.path() / L"file";
  WriteText(regularFile, "not a data directory");
  Expect(!guided_walkthrough::IsFreshDataFolder(regularFile),
         "a regular file was treated as a fresh data folder");
}

void TestStateAndRevisionSemantics() {
  TemporaryDirectory temporary;
  const fs::path config = temporary.path() / L"config.ini";
  WriteText(config,
            "[guide]\r\n"
            "welcome_handled=1\r\n"
            "welcome_pending=1\r\n"
            "read_welcome=999\r\n"
            "read_updates=0\r\n");

  State state = guided_walkthrough::LoadState(config);
  Expect(state.welcomeHandled && state.welcomePending,
         "welcome pending/handled state did not round-trip");
  Expect(!guided_walkthrough::IsUnread(state, 0),
         "a future topic revision was considered unread");
  Expect(guided_walkthrough::HasUnreadAnnouncement(state),
         "an unread announced revision was not detected");

  const auto unread = guided_walkthrough::UnreadAnnouncementIndices(state);
  const std::set<std::wstring> expectedUnread = {
      L"browsers_restore", L"sessions",  L"pins_shortcuts", L"identity",
      L"organize",         L"cleanup",   L"appearance",     L"updates",
      L"client_filter", L"close_all", L"client_notes", L"create_open", L"backup_restore"};
  std::set<std::wstring> unreadIds;
  size_t updatesIndex = Catalog().size();
  for (const size_t index : unread) {
    unreadIds.emplace(Catalog()[index].id);
    if (std::wstring(Catalog()[index].id) == L"updates")
      updatesIndex = index;
  }
  Expect(unreadIds == expectedUnread && updatesIndex < Catalog().size(),
         "What's new returned the wrong announced topics");
  const auto mutations = guided_walkthrough::ReadTopicMutations(
      state, updatesIndex, false);
  Expect(mutations.size() == 1 && mutations.front().key.has_value() &&
             mutations.front().value.has_value(),
         "reading one What's new topic did not produce one revision mutation");

  // Applying a read marker must never downgrade a value written by a newer
  // build, even when a stale state object is used after an update.
  state.readRevisions.resize(Catalog().size(), 0);
  state.readRevisions.back() = Catalog().back().revision + 99;
  guided_walkthrough::ApplyTopicRead(state, state.readRevisions.size() - 1);
  Expect(state.readRevisions.back() == Catalog().back().revision + 99,
         "a future guide revision was downgraded");

  const auto pending = guided_walkthrough::WelcomePendingMutations();
  const auto handled = guided_walkthrough::WelcomeHandledMutations();
  Expect(pending.size() == 1 && handled.size() == 2,
         "welcome state mutation shape changed unexpectedly");
  Expect(pending.front().key == std::wstring(L"welcome_pending") &&
             pending.front().value == std::wstring(L"1"),
         "pending welcome mutation is not durable");
  Expect(ReadIni(config, L"guide", L"welcome_pending") == L"1",
         "state fixture was not readable through Windows INI APIs");
}

void TestRevisionRound(unsigned round) {
  constexpr auto maximum = (std::numeric_limits<unsigned>::max)();
  struct Case {
    const char *label;
    std::string value;
    unsigned expected;
  };
  const Case cases[] = {
      {"quoted-negative-revision", "\" -1\"", 0},
      {"truncated-revision-prefix", std::string(30, '0') + "4extra", 0},
      {"maximum-future-revision", std::to_string(maximum), maximum},
      {"overflowing-revision", std::to_string(1ULL + maximum), 0},
      {"canonical-unread-revision", "0", 0},
      {"legacy-leading-zero-revision", "000004", 4},
      {"decimal-revision-with-suffix", "4read", 0},
      {"hexadecimal-guide-revision", "0x10", 0},
      {"empty-revision-keeps-neighboring-progress", "", 0},
      {"plus-signed-guide-revision", "+4", 0},
  };
  const auto &test = cases[round - 1];
  const auto &topics = Catalog();
  size_t updates = 0;
  while (updates < topics.size() && std::wstring_view(topics[updates].id) != L"updates")
    ++updates;
  Expect(updates < topics.size(), "fixture needs the Updates topic");
  TemporaryDirectory temporary;
  const auto config = temporary.path() / L"config.ini";
  WriteText(config, "[guide]\r\nwelcome_handled=1\r\nread_welcome=1\r\nread_updates=" + test.value + "\r\n");
  const auto state = guided_walkthrough::LoadState(config);
  const auto revisions = guided_walkthrough::ReadTopicMutations(state, updates, false);
  std::cout << "APP_GUIDE_ROUND round=" << round << " case=" << test.label
            << " observed=" << state.readRevisions.at(updates) << '\n';
  Expect(state.readRevisions[updates] == test.expected, "stored guide revision was parsed incorrectly");
  const bool unread = test.expected < topics[updates].revision;
  Expect(guided_walkthrough::IsUnread(state, updates) == unread && revisions.size() == (unread ? 1 : 0),
         "the guide reads and updates precisely the expected topic");
  Expect(state.welcomeHandled && !guided_walkthrough::IsUnread(state, 0),
         "unrelated welcome state remains readable");
  std::cout << "Guide revision case: 3 checks, 0 failures.\n";
}

void TestGuideTransition(unsigned round) {
  constexpr const char *labels[] = {
      "queue-welcome-keeps-existing-reading-progress", "handle-queued-welcome-keeps-unrelated-settings",
      "read-one-announcement-without-answering-welcome", "already-read-topic-produces-no-update",
      "absent-topic-leaves-guide-progress-intact", "handle-welcome-preserves-future-revision",
      "read-unannounced-topic-keeps-announcement-queue", "locked-guide-transaction-retries-both-fields",
      "first-guide-save-creates-canonical-config", "guide-update-keeps-legacy-theme-and-browser",
  };
  TemporaryDirectory temporary;
  const auto config = temporary.path() / L"config.ini";
  const auto find = [](std::wstring_view id) {
    for (size_t index = 0; index < Catalog().size(); ++index)
      if (id == Catalog()[index].id) return index;
    throw std::runtime_error("Could not find the expected guide topic");
  };
  const auto updates = find(L"updates");
  const auto welcome = find(L"welcome");
  const auto readUpdated = [&] { return !guided_walkthrough::IsUnread(guided_walkthrough::LoadState(config), updates); };
  const auto save = [&](const auto &mutations) {
    Expect(config_persistence::ApplyIniMutationsAtomically(config, mutations), "Guide transaction must save");
  };
  const auto bytes = [&] {
    std::ifstream input(config, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input), {});
  };
  if (round != 9) {
    std::string seed = "[guide]\r\nwelcome_pending=1\r\nwelcome_handled=0\r\nread_welcome=1\r\n";
    if (round == 1) seed = "[guide]\r\nread_updates=4\r\n";
    if (round == 4) seed += "read_updates=4\r\n";
    if (round == 6) seed += "read_updates=25\r\n";
    if (round == 7) seed = "[guide]\r\nwelcome_pending=1\r\n";
    WriteText(config, seed + "[user]\r\ntheme=2\r\nbrowser=firefox\r\n");
  }
  const auto initial = guided_walkthrough::LoadState(config);
  switch (round) {
  case 1:
    save(guided_walkthrough::WelcomePendingMutations());
    Expect(guided_walkthrough::LoadState(config).welcomePending && readUpdated(), "Queueing welcome preserves saved topic progress");
    break;
  case 2: {
    save(guided_walkthrough::WelcomeHandledMutations());
    const auto state = guided_walkthrough::LoadState(config);
    Expect(state.welcomeHandled && !state.welcomePending, "Handling welcome clears its queue record");
    break;
  }
  case 3:
    save(guided_walkthrough::ReadTopicMutations(initial, updates, false));
    Expect(readUpdated() && guided_walkthrough::LoadState(config).welcomePending, "Reading Updates leaves the queued welcome alone");
    break;
  case 4:
  case 5: {
    const auto original = bytes();
    const auto selection = round == 4 ? updates : Catalog().size();
    Expect(guided_walkthrough::ReadTopicMutations(initial, selection, false).empty() && bytes() == original,
           "A current or missing topic generates no configuration change");
    break;
  }
  case 6: {
    save(guided_walkthrough::ReadTopicMutations(initial, updates, true));
    const auto state = guided_walkthrough::LoadState(config);
    Expect(state.welcomeHandled && state.readRevisions.at(updates) == 25, "Handling welcome preserves a revision from a newer guide");
    break;
  }
  case 7: {
    const auto queue = guided_walkthrough::UnreadAnnouncementIndices(initial);
    save(guided_walkthrough::ReadTopicMutations(initial, welcome, false));
    const auto state = guided_walkthrough::LoadState(config);
    Expect(!guided_walkthrough::IsUnread(state, welcome) && guided_walkthrough::UnreadAnnouncementIndices(state) == queue,
           "Reading a non-announced topic keeps the announcement queue exact");
    break;
  }
  case 8: {
    const auto original = bytes();
    const auto mutations = guided_walkthrough::ReadTopicMutations(initial, updates, true);
    const HANDLE reader = CreateFileW(config.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    Expect(reader != INVALID_HANDLE_VALUE, "Could not open the private guide fixture with a sharing lock");
    const bool applied = config_persistence::ApplyIniMutationsAtomically(config, mutations);
    CloseHandle(reader);
    Expect(!applied && bytes() == original, "A blocked guide transaction keeps the welcome and reading state intact");
    save(mutations);
    Expect(guided_walkthrough::LoadState(config).welcomeHandled && readUpdated(), "Retry saves both intended guide changes");
    break;
  }
  case 9:
    Expect(!fs::exists(config), "Fresh guide has no configuration file");
    save(guided_walkthrough::WelcomePendingMutations());
    Expect(guided_walkthrough::LoadState(config).welcomePending, "First guide save persists the pending welcome");
    break;
  case 10:
    save(guided_walkthrough::ReadTopicMutations(initial, updates, true));
    Expect(readUpdated(), "Reading Updates and completing welcome saves the selected progress");
    break;
  }
  Expect(round == 9 || (ReadIni(config, L"user", L"theme") == L"2" && ReadIni(config, L"user", L"browser") == L"firefox"),
         "Guide actions preserve separate browser and theme settings");
  std::cout << "APP_GUIDE_TRANSITION round=" << round << " case=" << labels[round - 1] << '\n';
  std::cout << "Guide transition case: passed; file-only fixture.\n";
}

} // namespace

int wmain(int argc, wchar_t **argv) {
  try {
    if (argc == 3) {
      const std::wstring_view mode(argv[1]);
      const std::wstring_view value(argv[2]);
      unsigned round = 0;
      if (value == L"10") round = 10;
      else if (value.size() == 1 && value.front() >= L'1' && value.front() <= L'9')
        round = static_cast<unsigned>(value.front() - L'0');
      Expect(round != 0, "Guide round argument must be from 1 through 10");
      if (mode == L"--guide-round-w") TestRevisionRound(round);
      else if (mode == L"--guide-transition-round") TestGuideTransition(round);
      else throw std::runtime_error("Unknown guide round mode");
      return 0;
    }
    Expect(argc == 1, "unknown guide test argument");
    TestCatalogContract();
    TestRevisionProgressContract();
    TestFreshFolderDetection();
    TestStateAndRevisionSemantics();
    std::wcout << L"Guided walkthrough unit tests passed: catalog, fresh-data "
                   L"detection, pending state, announced revisions, and "
                   L"non-downgrade semantics.\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "Guided walkthrough unit test failed: " << error.what()
              << '\n';
    return 1;
  }
}
