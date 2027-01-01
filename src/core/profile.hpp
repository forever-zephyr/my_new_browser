#pragma once
#include "activity.hpp"
#include "desktop.hpp"

namespace mb {
// Desktop backups are independent of the five-field WebDAV document.
struct Profile {
    Config config;
    Desktop desktop;
    bool dark=false;
    bool homeOnStart=false;
    string dump() const;
    static Profile parse(const string& bytes);
    static Profile loadBackup(const fs::path& path);
    size_t mergeBookmarks(const Profile& source);
    // Only local startup preference may change. History and session never come
    // from the backup. Merge mode writes only bookmarks and their folder data.
    void apply(const fs::path& root, const Activity& local, bool mergeOnly) const;
};
}
