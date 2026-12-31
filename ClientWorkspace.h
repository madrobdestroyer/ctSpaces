#pragma once

#include "ClientLinks.h"
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

// Workspace files select existing actions. They never supply a URL, browser
// executable, client name or profile path. The client folder owns the record.
namespace client_workspace {
inline constexpr wchar_t fileName[] = L"ctSpaces-workspace";
inline constexpr size_t maxItems = client_links::maxLinks * 2;
inline constexpr size_t maxBytes = 24 * 1024;
inline constexpr size_t digestBytes = 32;
using Menu = std::vector<client_links::Item>;

struct Reference {
  std::wstring label;
  bool shared = false;
  std::string addressDigest;
};
struct Settings {
  bool profile = false;
  bool notes = false;
  std::vector<Reference> links;
  bool Empty() const { return !profile && !notes && links.empty(); }
};
struct Record {
  Settings settings;
  std::string original;
  bool needsRepair = false;
};
struct Selection {
  bool profile = false;
  bool notes = false;
  std::vector<size_t> rows;
  bool needsReview = false;
};

inline bool AddressDigest(const std::wstring &url, std::string &result) {
  if (!client_links::ValidUrl(url)) return false;
  // Track the exact address without retaining a second copy of a work URL
  // in every client backup. This is a change detector, not authentication.
  std::string bytes(digestBytes, '\0');
  if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
                 reinterpret_cast<PUCHAR>(const_cast<wchar_t *>(url.data())),
                 static_cast<ULONG>(url.size() * sizeof(wchar_t)),
                 reinterpret_cast<PUCHAR>(bytes.data()), static_cast<ULONG>(bytes.size())) < 0)
    return false;
  result = std::move(bytes);
  return true;
}

inline bool Valid(const Settings &settings) {
  if (settings.Empty() || settings.links.size() > maxItems) return false;
  for (size_t i = 0; i < settings.links.size(); ++i) {
    const auto &ref = settings.links[i];
    if (!client_links::Clean(ref.label, client_links::maxLabel) ||
        ref.addressDigest.size() != digestBytes) return false;
    // The effective menu has one item per name, even across both scopes.
    for (size_t j = 0; j < i; ++j)
      if (client_links::Equal(settings.links[j].label, ref.label)) return false;
  }
  return true;
}

inline bool Encode(const Settings &settings, std::string &bytes) {
  if (!Valid(settings)) return false;
  client_links::Writer out{"CTW1"};
  out.Number((settings.profile ? 1u : 0u) | (settings.notes ? 2u : 0u));
  out.Number(static_cast<unsigned>(settings.links.size()));
  for (const auto &ref : settings.links) {
    out.Text(ref.label);
    out.Number(ref.shared ? 1u : 0u);
    out.Blob(ref.addressDigest);
  }
  if (out.bytes.size() > maxBytes) return false;
  bytes = std::move(out.bytes);
  return true;
}

inline bool Decode(std::string_view bytes, Settings &settings) {
  if (bytes.size() > maxBytes || !bytes.starts_with("CTW1")) return false;
  client_links::Reader in{bytes.substr(4)};
  unsigned flags = 0, count = 0;
  if (!in.Number(flags) || flags > 3 || !in.Number(count) || count > maxItems)
    return false;
  Settings parsed;
  parsed.profile = (flags & 1u) != 0;
  parsed.notes = (flags & 2u) != 0;
  for (unsigned i = 0; i < count; ++i) {
    Reference ref;
    unsigned shared = 0;
    if (!in.Text(ref.label, client_links::maxLabel) ||
        !in.Number(shared) || shared > 1 || !in.Blob(ref.addressDigest, digestBytes))
      return false;
    ref.shared = shared != 0;
    parsed.links.push_back(std::move(ref));
  }
  if (!in.bytes.empty() || !Valid(parsed)) return false;
  settings = std::move(parsed);
  return true;
}

inline bool Bind(const Selection &choice, const Menu &menu, Settings &result) {
  if (choice.rows.size() > maxItems || menu.size() > maxItems) return false;
  Settings next;
  next.profile = choice.profile;
  next.notes = choice.notes;
  for (const size_t row : choice.rows) {
    if (row >= menu.size()) return false;
    const auto &item = menu[row];
    Reference ref{item.link.label, item.shared, {}};
    if (!AddressDigest(item.link.url, ref.addressDigest)) return false;
    next.links.push_back(std::move(ref));
  }
  if (!Valid(next)) return false;
  result = std::move(next);
  return true;
}

// Retain matches across reordering, icon and favorite changes. A local
// override, removed bookmark or edited address must never silently substitute
// a different destination. Review the remaining checkmarks before any action.
inline Selection Resolve(const Record &record, const Menu &menu) {
  Selection selected;
  if (record.needsRepair) {
    selected.needsReview = true;
    return selected;
  }
  if (record.original.empty()) {
    selected.profile = true;
    selected.needsReview = true;
    return selected;
  }
  selected.profile = record.settings.profile;
  selected.notes = record.settings.notes;
  for (size_t i = 0; i < menu.size(); ++i) {
    const auto &item = menu[i];
    for (const auto &ref : record.settings.links) {
      if (ref.shared != item.shared || !client_links::Equal(ref.label, item.link.label)) continue;
      std::string digest;
      if (AddressDigest(item.link.url, digest) && ref.addressDigest == digest)
        selected.rows.push_back(i);
      break;
    }
  }
  selected.needsReview = selected.rows.size() != record.settings.links.size();
  return selected;
}

inline bool Load(const client_links::Snapshot &local, Record &out, std::wstring &why) {
  const auto root = local.path.parent_path();
  client_deletion_safety::BoundTree pin;
  BY_HANDLE_FILE_INFORMATION identity{};
  Record next;
  if (local.shared || !pin.CaptureNamespace(root, why) ||
      !client_links::DirectoryIdentity(root, identity) || !client_links::Same(identity, local.parent) ||
      !client_links::ReadBytes(root / fileName, maxBytes, next.original, true, why) ||
      !pin.Verify(why))
    return client_links::Error(why, L"The startup choices could not be read safely. Check the client folder and try again.");
  next.needsRepair = !next.original.empty() && !Decode(next.original, next.settings);
  out = std::move(next);
  return true;
}

inline bool Save(const client_links::Snapshot &local, const Record &before,
                 const Settings &next, std::wstring &why) {
  std::string bytes;
  if (!Encode(next, bytes)) return client_links::Error(why, L"Select a browser profile, Notes or a saved link.");
  const auto root = local.path.parent_path();
  client_deletion_safety::BoundTree pin;
  BY_HANDLE_FILE_INFORMATION identity{};
  if (local.shared || !pin.CaptureNamespace(root, why) ||
      !client_links::DirectoryIdentity(root, identity) || !client_links::Same(identity, local.parent))
    return client_links::Error(why, L"The client folder changed. Reopen Manage clients.");
  return client_links::Publish(root / fileName, bytes, maxBytes, &before.original, why,
                               client_links::clientAnchors,
                               L"The startup choices changed. Reopen Manage clients before saving.");
}
} // namespace client_workspace
