// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/FileReplace.h"

#include <chrono>
#include <map>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace sf {

bool claimNewFile(const std::filesystem::path& path) {
#ifdef _WIN32
    int fd = -1;
    if (_wsopen_s(&fd, path.c_str(), _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY, _SH_DENYNO, _S_IREAD | _S_IWRITE) != 0 || fd < 0)
        return false;
    _close(fd);
#else
    const int fd = ::open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (fd < 0) return false;
    ::close(fd);
#endif
    return true;
}


namespace {
std::string utf8Name(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

// The target's read-only flag: cleared for the rename and left so (replaceFile copies over it next), put back if the target stays, or
// not touched.
enum class ReadOnly { Clear, ClearAndPutBack, Leave };

// The rename, tried for about a second. The error is empty once `target` is the new file.
std::error_code renameOver(const fs::path& temp, const fs::path& target, ReadOnly flag) {
    std::error_code ec;
    fs::rename(temp, target, ec);
    fs::perms before = fs::perms::unknown;
    // A target that something holds for a moment (scanner, sync client) or that is flagged read-only.
    for (int attempt = 0; ec && attempt < 6; ++attempt) {
        if (attempt == 2 && flag != ReadOnly::Leave) {
            std::error_code perm;
            before = fs::status(target, perm).permissions();
            if (perm) before = fs::perms::unknown;
            fs::permissions(target, fs::perms::owner_write, fs::perm_options::add, perm);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20 << attempt)); // 20 ms ... 1.3 s in all
        ec.clear();
        fs::rename(temp, target, ec);
    }
    if (ec && flag == ReadOnly::ClearAndPutBack && before != fs::perms::unknown) {
        std::error_code perm;
        fs::permissions(target, before, fs::perm_options::replace, perm);
    }
    return ec;
}

std::mutex oursMutex;
struct Copy {
    fs::path path;
    fs::file_time_type written;
    uintmax_t size = 0;
};
std::map<fs::path, Copy> ours; // target -> the copy this session put beside it

bool unchanged(const Copy& c) { // as we left it: not opened and saved again by its owner since
    std::error_code a, b;
    return fs::last_write_time(c.path, a) == c.written && fs::file_size(c.path, b) == c.size && !a && !b;
}
} // namespace

fs::path freeTemp(const fs::path& target) {
    for (int n = 1; n < 1000; ++n) {
        fs::path temp = target;
        temp += n == 1 ? std::string(".tmp") : "." + std::to_string(n) + ".tmp";
        std::error_code ec;
        if (fs::symlink_status(temp, ec).type() == fs::file_type::not_found) return temp;
    }
    return {};
}

fs::path keptBeside(const fs::path& target) {
    const std::lock_guard<std::mutex> lock(oursMutex);
    const auto it = ours.find(target);
    return it == ours.end() ? fs::path() : it->second.path;
}

bool replaceFileOrKeepBoth(const fs::path& temp, const fs::path& target, std::string& error) {
    const std::error_code ec = renameOver(temp, target, ReadOnly::ClearAndPutBack);
    if (!ec) return true;
    const std::lock_guard<std::mutex> lock(oursMutex);
    fs::path beside;
    if (const auto it = ours.find(target); it != ours.end() && unchanged(it->second)) beside = it->second.path;
    for (int n = 1; beside.empty() && n < 1000; ++n) {
        fs::path free = target;
        free.replace_filename(fs::path(target.stem()).concat("-unsaved-" + std::to_string(n)).concat(target.extension().native()));
        std::error_code unknown;
        if (!fs::exists(free, unknown) && !unknown) beside = free;
    }
    std::error_code moved;
    if (!beside.empty()) moved = renameOver(temp, beside, ReadOnly::Leave); // (as patient: a scanner may hold the new file itself for a moment)
    if (beside.empty() || moved) beside = temp; // (it stays under its working name, which no save writes to again: freeTemp)
    std::error_code a, b;
    ours[target] = {beside, fs::last_write_time(beside, a), fs::file_size(beside, b)};
    error = "Not saved over " + utf8Name(target.filename()) + " (" + ec.message() +
            "): another program may have it open, or it is read-only. Your work is in " + utf8Name(beside);
    return false;
}

bool replaceFileOrKeepOld(const fs::path& temp, const fs::path& target, std::string& error) {
    const std::error_code ec = renameOver(temp, target, ReadOnly::ClearAndPutBack);
    if (!ec) return true;
    std::error_code ignored;
    fs::remove(temp, ignored);
    error = "Cannot write " + utf8Name(target) + ": " + ec.message() + " (another program may have it open, or it is read-only)";
    return false;
}

bool replaceFile(const fs::path& temp, const fs::path& target, std::string& error) {
    std::error_code ec = renameOver(temp, target, ReadOnly::Clear);
    if (!ec) return true;
    const std::string renameError = ec.message();
    // Not atomic, but it opens the target for writing (share-delete is not needed): better than losing the save.
    fs::copy_file(temp, target, fs::copy_options::overwrite_existing, ec);
    std::error_code ignored;
    fs::remove(temp, ignored);
    if (!ec) return true;
    const std::u8string name = target.u8string();
    error = "Cannot write " + std::string(name.begin(), name.end()) + ": " + renameError +
            " (another program may have it open, or it is read-only)";
    return false;
}

} // namespace sf
