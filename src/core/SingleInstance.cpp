// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/SingleInstance.h"

#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sf::single_instance {

namespace {

namespace fs = std::filesystem;

fs::path folder(const std::string& dir) { return fs::path(std::u8string(dir.begin(), dir.end())); }
fs::path lockPath(const std::string& dir) { return folder(dir) / "instance.lock"; }
fs::path requestPath(const std::string& dir) { return folder(dir) / "instance-request.txt"; }

#if defined(_WIN32)
HANDLE g_lock = INVALID_HANDLE_VALUE;
#else
int g_lock = -1;
#endif

} // namespace

bool isHeld(const std::string& dir) {
    if (dir.empty()) return false;
#if defined(_WIN32)
    HANDLE h = CreateFileW(lockPath(dir).c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_SHARING_VIOLATION || GetLastError() == ERROR_LOCK_VIOLATION;
    CloseHandle(h);
    return false;
#else
    const int fd = ::open(lockPath(dir).c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return false;
    const bool held = ::flock(fd, LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK;
    ::close(fd); // (closing drops a lock taken just now)
    return held;
#endif
}

bool acquire(const std::string& dir) {
#if defined(_WIN32)
    if (g_lock != INVALID_HANDLE_VALUE) return true;
#else
    if (g_lock >= 0) return true;
#endif
    if (dir.empty()) return true;
    std::error_code ec;
    fs::create_directories(folder(dir), ec);
#if defined(_WIN32)
    // Opened with no sharing: a second open of the file fails while the first copy lives, and the handle closes with the process.
    HANDLE h = CreateFileW(lockPath(dir).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() != ERROR_SHARING_VIOLATION && GetLastError() != ERROR_LOCK_VIOLATION;
    g_lock = h;
#else
    const int fd = ::open(lockPath(dir).c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) return true; // a folder that can't be written: no lock to hold, the app starts as it always did
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        const bool held = errno == EWOULDBLOCK;
        ::close(fd);
        return !held;
    }
    g_lock = fd;
#endif
    fs::remove(requestPath(dir), ec); // (a request nobody took, from before this copy started)
    return true;
}

void release() {
#if defined(_WIN32)
    if (g_lock != INVALID_HANDLE_VALUE) CloseHandle(g_lock);
    g_lock = INVALID_HANDLE_VALUE;
#else
    if (g_lock >= 0) ::close(g_lock);
    g_lock = -1;
#endif
}

bool sendRequest(const std::string& dir, const std::string& path) {
    std::error_code ec;
    std::string line;
    if (!path.empty()) {
        const fs::path abs = fs::absolute(folder(path), ec);
        const std::u8string u = (ec ? folder(path) : abs).u8string();
        line.assign(u.begin(), u.end());
    }
    if (line.size() > kMaxRequestBytes - 2 || line.find('\n') != std::string::npos || line.find('\r') != std::string::npos) line.clear();
    const fs::path tmp = folder(dir) / "instance-request.tmp", dst = requestPath(dir);
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << line << '\n';
        if (!out) return false;
    }
    fs::rename(tmp, dst, ec); // (atomic: the running copy never reads half a line)
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

bool requestPending(const std::string& dir) {
    std::error_code ec;
    return fs::exists(requestPath(dir), ec);
}

bool takeRequest(const std::string& dir, std::string& path) {
    path.clear();
    const fs::path file = requestPath(dir);
    std::error_code ec;
    const fs::file_status st = fs::symlink_status(file, ec); // (a link is never followed)
    if (ec || !fs::is_regular_file(st)) {
        if (!ec && fs::exists(st)) fs::remove(file, ec);
        return false;
    }
#if !defined(_WIN32)
    struct stat sb {};
    if (::lstat(file.c_str(), &sb) != 0 || sb.st_uid != ::geteuid()) { // somebody else's file in our folder: not ours to act on
        fs::remove(file, ec);
        return false;
    }
#endif
    const std::uintmax_t size = fs::file_size(file, ec);
    std::string text;
    if (!ec && size <= kMaxRequestBytes) {
        std::ifstream in(file, std::ios::binary);
        std::getline(in, text);
    }
    fs::remove(file, ec);
    if (!text.empty() && text.back() == '\r') text.pop_back();
    path = text;
    return true;
}

bool pollWithoutLock(const std::string& dir, std::string& queued, bool& raise, bool (*tryLock)(const std::string&)) {
    raise = false;
    std::string path;
    if (requestPending(dir) && takeRequest(dir, path)) {
        raise = true;
        if (!path.empty()) queued = path;
    }
    return tryLock(dir);
}

} // namespace sf::single_instance
