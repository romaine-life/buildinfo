// house: os
// buildinfo's calls into the OS, its one file that makes them (kb c-world-platforms, Nelson's
// exception of 2026-12-08: buildinfo keeps its OS calls in one file of its own, as its Rust called
// the OS directly): the image this process mapped, whether a checkout's .git is there, and, for the
// tests, folders and files. Paths are UTF-8; on Windows they go to the OS as UTF-16.
#include "buildinfo_internal.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32

#include <windows.h>

// path as a zero-terminated UTF-16 string, grabbed from the heap; *count is what to drop.
static wchar_t *os_wide(str path, size_t *count) {
    int n = path.len == 0 ? 0 : MultiByteToWideChar(CP_UTF8, 0, path.ptr, (int)path.len, nullptr, 0);
    *count = (size_t)n + 1;
    wchar_t *w = ALLOC(alloc_heap(), wchar_t, *count);
    if (n > 0) {
        MultiByteToWideChar(CP_UTF8, 0, path.ptr, (int)path.len, w, n);
    }
    w[n] = L'\0';
    return w;
}

// UTF-16 text appended to out as UTF-8.
static void os_narrow(const wchar_t *w, int n, struct buf *out) {
    if (n <= 0) {
        return;
    }
    int bytes = WideCharToMultiByte(CP_UTF8, 0, w, n, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) {
        return;
    }
    buf_reserve(out, (size_t)bytes);
    WideCharToMultiByte(CP_UTF8, 0, w, n, &out->ptr[out->len], bytes, nullptr, nullptr);
    out->len += (size_t)bytes;
}

// The system's reason for an error code, without the line break FormatMessage ends it with.
static void os_reason(DWORD code, struct buf *out) {
    wchar_t text[512];
    DWORD n = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, text,
                             sizeof text / sizeof text[0], nullptr);
    while (n > 0 && (text[n - 1] == L'\r' || text[n - 1] == L'\n' || text[n - 1] == L' ')) {
        n--;
    }
    if (n == 0) {
        buf_format(out, "Windows error %lu", (unsigned long)code);
        return;
    }
    os_narrow(text, (int)n, out);
}

bool buildinfo_os_executable(struct buf *out) {
    // QueryFullProcessImageNameW names the image this process mapped. The path it was started by
    // would show home-sync's current junction, which hides the release, and resolving that junction
    // later would name whatever release it has moved on to. 32768 is Windows' longest path.
    DWORD n = 32768;
    wchar_t *image = ALLOC(alloc_heap(), wchar_t, n);
    bool ok = QueryFullProcessImageNameW(GetCurrentProcess(), 0, image, &n) != 0;
    if (ok) {
        os_narrow(image, (int)n, out);
    } else {
        os_reason(GetLastError(), out);
    }
    ALLOC_DROP(alloc_heap(), image, 32768);
    return ok;
}

enum buildinfo_os_found buildinfo_os_stat(str path, struct buf *reason) {
    size_t count;
    wchar_t *w = os_wide(path, &count);
    WIN32_FILE_ATTRIBUTE_DATA data;
    bool ok = GetFileAttributesExW(w, GetFileExInfoStandard, &data) != 0;
    DWORD code = ok ? 0 : GetLastError();
    ALLOC_DROP(alloc_heap(), w, count);
    if (ok) {
        return BUILDINFO_OS_FOUND;
    }
    // Go's ErrNotExist on Windows: a missing file or folder, or a network path that isn't there.
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND || code == ERROR_BAD_NETPATH) {
        return BUILDINFO_OS_MISSING;
    }
    buf_put(reason, STR("GetFileAttributesEx "));
    buf_put(reason, path);
    buf_put(reason, STR(": "));
    os_reason(code, reason);
    return BUILDINFO_OS_FAILED;
}

char buildinfo_os_separator(void) {
    return '\\';
}

bool buildinfo_os_make_dirs(str path) {
    for (size_t i = 1; i <= path.len; i++) {
        if (i < path.len && path.ptr[i] != '\\' && path.ptr[i] != '/') {
            continue;
        }
        size_t count;
        wchar_t *w = os_wide(str_slice(path, 0, i), &count);
        bool ok = CreateDirectoryW(w, nullptr) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
        ALLOC_DROP(alloc_heap(), w, count);
        if (!ok && i == path.len) {
            return false;
        }
    }
    return true;
}

bool buildinfo_os_write(str path, str bytes) {
    size_t count;
    wchar_t *w = os_wide(path, &count);
    HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    ALLOC_DROP(alloc_heap(), w, count);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    bool ok = WriteFile(h, bytes.ptr, (DWORD)bytes.len, &written, nullptr) != 0 && written == bytes.len;
    CloseHandle(h);
    return ok;
}

void buildinfo_os_remove_tree(str path) {
    struct buf pattern;
    buf_init(&pattern, alloc_heap());
    buf_put(&pattern, path);
    buf_put(&pattern, STR("\\*"));
    size_t count;
    wchar_t *w = os_wide(buf_str(&pattern), &count);
    WIN32_FIND_DATAW found;
    HANDLE h = FindFirstFileW(w, &found);
    ALLOC_DROP(alloc_heap(), w, count);
    buf_drop(&pattern);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(found.cFileName, L".") == 0 || wcscmp(found.cFileName, L"..") == 0) {
                continue;
            }
            struct buf child;
            buf_init(&child, alloc_heap());
            buf_put(&child, path);
            buf_put_byte(&child, '\\');
            os_narrow(found.cFileName, (int)wcslen(found.cFileName), &child);
            // A junction or a folder link is removed itself, never followed.
            bool folder = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
                          (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
            if (folder) {
                buildinfo_os_remove_tree(buf_str(&child));
            } else {
                wchar_t *c = os_wide(buf_str(&child), &count);
                if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                    RemoveDirectoryW(c);
                } else {
                    DeleteFileW(c);
                }
                ALLOC_DROP(alloc_heap(), c, count);
            }
            buf_drop(&child);
        } while (FindNextFileW(h, &found));
        FindClose(h);
    }
    w = os_wide(path, &count);
    RemoveDirectoryW(w);
    ALLOC_DROP(alloc_heap(), w, count);
}

#else

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <sys/auxv.h>
#include <sys/stat.h>
#include <unistd.h>

// path as a zero-terminated string, grabbed from the heap; *count is what to drop.
static char *os_zero(str path, size_t *count) {
    *count = path.len + 1;
    char *z = ALLOC(alloc_heap(), char, *count);
    if (path.len > 0) {
        memcpy(z, path.ptr, path.len);
    }
    z[path.len] = '\0';
    return z;
}

// The system's reason for an errno, as strerror_r gives it.
static void os_reason(int code, struct buf *out) {
    char text[256];
    if (strerror_r(code, text, sizeof text) != 0) {
        buf_format(out, "errno %d", code);
        return;
    }
    buf_put(out, str_from(text));
}

bool buildinfo_os_executable(struct buf *out) {
    // The file the kernel was asked to run (execve's path), resolved through every link to the file
    // itself, as the Rust's canonicalize(current_exe()) named it.
    // NOLINTNEXTLINE(performance-no-int-to-ptr): getauxval hands every entry back as a number
    const char *ran = (const char *)getauxval(AT_EXECFN);
    if (ran == nullptr) {
        buf_put(out, STR("the kernel gave no executable name"));
        return false;
    }
    char resolved[PATH_MAX];
    if (realpath(ran, resolved) == nullptr) {
        int code = errno;
        buf_format(out, "lstat %s: ", ran);
        os_reason(code, out);
        return false;
    }
    buf_put(out, str_from(resolved));
    return true;
}

enum buildinfo_os_found buildinfo_os_stat(str path, struct buf *reason) {
    size_t count;
    char *z = os_zero(path, &count);
    struct stat st;
    bool ok = stat(z, &st) == 0;
    int code = ok ? 0 : errno;
    ALLOC_DROP(alloc_heap(), z, count);
    if (ok) {
        return BUILDINFO_OS_FOUND;
    }
    if (code == ENOENT) {
        return BUILDINFO_OS_MISSING;
    }
    buf_put(reason, STR("stat "));
    buf_put(reason, path);
    buf_put(reason, STR(": "));
    os_reason(code, reason);
    return BUILDINFO_OS_FAILED;
}

char buildinfo_os_separator(void) {
    return '/';
}

bool buildinfo_os_make_dirs(str path) {
    for (size_t i = 1; i <= path.len; i++) {
        if (i < path.len && path.ptr[i] != '/') {
            continue;
        }
        size_t count;
        char *z = os_zero(str_slice(path, 0, i), &count);
        bool ok = mkdir(z, 0777) == 0 || errno == EEXIST;
        ALLOC_DROP(alloc_heap(), z, count);
        if (!ok && i == path.len) {
            return false;
        }
    }
    return true;
}

bool buildinfo_os_write(str path, str bytes) {
    size_t count;
    char *z = os_zero(path, &count);
    int fd = open(z, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    ALLOC_DROP(alloc_heap(), z, count);
    if (fd < 0) {
        return false;
    }
    bool ok = write(fd, bytes.ptr, bytes.len) == (ssize_t)bytes.len;
    close(fd);
    return ok;
}

void buildinfo_os_remove_tree(str path) {
    size_t count;
    char *z = os_zero(path, &count);
    DIR *dir = opendir(z);
    if (dir != nullptr) {
        for (struct dirent *e = readdir(dir); e != nullptr; e = readdir(dir)) {
            if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
                continue;
            }
            struct buf child;
            buf_init(&child, alloc_heap());
            buf_put(&child, path);
            buf_put_byte(&child, '/');
            buf_put(&child, str_from(e->d_name));
            size_t cc;
            char *c = os_zero(buf_str(&child), &cc);
            struct stat st;
            if (lstat(c, &st) == 0 && S_ISDIR(st.st_mode)) {
                buildinfo_os_remove_tree(buf_str(&child));
            } else {
                unlink(c);
            }
            ALLOC_DROP(alloc_heap(), c, cc);
            buf_drop(&child);
        }
        closedir(dir);
    }
    rmdir(z);
    ALLOC_DROP(alloc_heap(), z, count);
}

#endif
