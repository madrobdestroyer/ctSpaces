// Only synthetic client folders and an offscreen DIB are used. Never modify
// the icon in an installed or running application.
static void TestPinnedIconEdge(unsigned index) {
  static constexpr const char *labels[] = {
      "cold-reader-retry-100", "cold-reader-retry-150", "cold-reader-retry-200",
      "second-size-reader-retry", "locked-client-independent-sibling",
      "corrupt-icon-replaced", "missing-icon-created",
      "transient-client-draw", "transient-fallback-draw", "transient-overflow-size-draw"};
  std::cout << "PINNED_ICON_EDGE " << labels[index - 1] << std::endl;
  const auto root = fs::temp_directory_path() /
      std::format(L"pin-{}-{}", GetCurrentProcessId(), GetTickCount64());
  ChromeCheck(fs::create_directory(root), "Use a new private icon fixture");
  g_sDataDir = root;
  const std::wstring first = L"Private A", other = L"Private B";
  const auto path = root / L"Sites" / first / L"client.ico";
  const auto sibling = root / L"Sites" / other / L"client.ico";
  fs::create_directories(path.parent_path());
  fs::create_directories(sibling.parent_path());
  auto *shared = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_CTSPACES));
  ChromeCheck(shared != nullptr, "Load a valid in-process icon resource");
  const auto save = [&](const fs::path &where) {
    std::vector<HICON> source{shared};
    ChromeCheck(SaveIconsToFile(where, source, false, 0), "Write a private icon");
  };
  const UINT dpi = index == 1 ? 96 : (index == 2 || index == 10 ? 144 : 192);
  const auto scale = [dpi](int x) { return ScaleByDpi(x, dpi); };
  const int px = scale(20);
  ChromeStressClearIcons();
  if (index <= 5) {
    save(path);
    if (index == 5) save(sibling);
    const auto previous = index == 4 ? GetClientIconForUi(first, 20) : nullptr;
    ChromeCheck(index != 4 || previous, "Cache an independent existing size");
    const auto modified = fs::last_write_time(path);
    const auto size = fs::file_size(path);
    const auto handle = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    ChromeCheck(handle != INVALID_HANDLE_VALUE, "Open the fixture exclusively on another handle");
    const auto denied = GetClientIconForUi(first, px);
    const auto independent = index == 5 ? GetClientIconForUi(other, px) : nullptr;
    bool retryBoth = false;
    if (index == 4) {
      // The watcher needs both sizes. A hit in the second lookup must not
      // cancel an outstanding retry for a locked first size.
      std::lock_guard<std::mutex> lock(g_iconCacheMutex);
      auto &cache = g_iconCache.at(first);
      const auto big = GetCachedClientIconLocked(cache, path, px, &retryBoth);
      const auto smallHandle = GetCachedClientIconLocked(cache, path, 20, &retryBoth);
      retryBoth = retryBoth && !big && smallHandle == previous && !cache.byPx.contains(px);
    }
    CloseHandle(handle);
    ChromeCheck(index != 4 || retryBoth, "A cached size preserves the watcher's pending retry");
    ChromeCheck(!denied, "A blocked icon read yields no new handle");
    ChromeCheck(index != 5 || independent, "The other client's icon remains available");
    const auto retry = GetClientIconForUi(first, px);
    std::cout << "ICON_READ_RETRY recovered=" << bool(retry) << " size=" << px
              << " revision_unchanged=" << (fs::last_write_time(path) == modified && fs::file_size(path) == size)
              << std::endl;
    ChromeCheck(retry && GetClientIconForUi(first, px) == retry && fs::last_write_time(path) == modified &&
                fs::file_size(path) == size, "A released icon loads and stays cached without rewriting the file");
    ChromeCheck(index != 4 || GetClientIconForUi(first, 20) == previous, "Other cached sizes retain ownership");
    ChromeCheck(index != 5 || (retry != independent && GetClientIconForUi(other, px) == independent),
                "The retry never borrows or replaces a sibling's cached handle");
  } else if (index <= 7) {
    if (index == 6) {
      std::ofstream bad(path, std::ios::binary);
      bad << "missing contents";
    }
    ChromeCheck(!GetClientIconForUi(first, px), "A missing or malformed icon has no usable handle");
    if (index == 6) {
      std::lock_guard<std::mutex> lock(g_iconCacheMutex);
      const auto &cache = g_iconCache.at(first).byPx;
      ChromeCheck(cache.contains(px) && !cache.at(px), "An inspected malformed icon remains negatively cached");
    }
    save(path);
    ChromeCheck(GetClientIconForUi(first, px) != nullptr, "A later valid icon is picked up");
  } else {
    save(path);
    g_uiDpi = dpi;
    g_themeColors = g_aCustomThemes.front().colors;
    g_bThemeIsDark = g_aCustomThemes.front().dark;
    UpdateThemeBrushes();
    g_rcSessionTabs = {}; g_rcUtilityBar = {}; g_rcBrowserSelector = {};
    g_rcPinnedArea = {scale(14), scale(38), scale(586), scale(77)};
    g_pinnedClients = {first, other};
    if (index == 10)
      for (unsigned i = 0; i < 4; ++i)
        g_pinnedClients.push_back(L"Extra " + std::to_wstring(i));
    g_iHotPinnedClient = -1;
    g_bUiEnabled = true;
    BuildPinnedClientRects();
    ChromeDib image(g_hGui);
    PaintMainClient(g_hGui, image.dc);
    const auto expected = image.Snapshot();
    const auto rect = g_pinnedClientRects.at(index == 9 ? 1 : 0);
    chromeIconX = rect.left + scale(6);
    chromeIconSize = px;
    chromeIconAttempts = 0;
    chromeRefuseIconCalls = 1;
    image.Clear(0xab0934);
    PaintMainClient(g_hGui, image.dc);
    const auto retry = image.Snapshot();
    std::cout << "ICON_DRAW_RETRY attempts=" << chromeIconAttempts << " equal=" << (expected == retry) << std::endl;
    ChromeCheck(chromeIconAttempts == 2 && expected == retry,
                "A transient icon drawing refusal recovers the complete same-frame pinned image");
    chromeIconAttempts = 0;
    chromeRefuseIconCalls = 3;
    PaintMainClient(g_hGui, image.dc);
    ChromeCheck(chromeIconAttempts == 2, "A persistent drawing failure is retried only once per paint");
    chromeIconSize = 0;
    PaintMainClient(g_hGui, image.dc);
    ChromeCheck(image.Snapshot() == expected, "The next paint can recover without changing the cached icon");
  }
  ChromeStressClearIcons();
}
