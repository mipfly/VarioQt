// Self-contained portable Win32 GUI launcher for OneX Simulator 1.1.0 (x64).
// Extracts appended ZIP payload atomically into %LOCALAPPDATA%\OneXSimulator\bin\1.1.0
// without overwriting user-replaced Qt DLLs unless --repair-payload / --reset-payload is passed.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <zlib.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define APP_VERSION L"1.1.0"
#define MUTEX_NAME L"Local\\OneXSimulator_1_1_0_Extract"

static void showError(const wchar_t *msg) {
    MessageBoxW(NULL, msg, L"OneX Simulator 1.1.0", MB_ICONERROR | MB_OK);
}

static wchar_t *wdup(const wchar_t *s) {
    size_t n = wcslen(s) + 1;
    wchar_t *p = (wchar_t *)malloc(n * sizeof(wchar_t));
    if (p) memcpy(p, s, n * sizeof(wchar_t));
    return p;
}

static wchar_t *wjoin2(const wchar_t *a, const wchar_t *b) {
    size_t la = wcslen(a), lb = wcslen(b);
    wchar_t *p = (wchar_t *)malloc((la + lb + 1) * sizeof(wchar_t));
    if (!p) return NULL;
    memcpy(p, a, la * sizeof(wchar_t));
    memcpy(p + la, b, lb * sizeof(wchar_t));
    p[la + lb] = L'\0';
    return p;
}

static wchar_t *wjoinPath(const wchar_t *a, const wchar_t *b) {
    size_t la = wcslen(a), lb = wcslen(b);
    wchar_t *p = (wchar_t *)malloc((la + 1 + lb + 1) * sizeof(wchar_t));
    if (!p) return NULL;
    memcpy(p, a, la * sizeof(wchar_t));
    p[la] = L'\\';
    memcpy(p + la + 1, b, lb * sizeof(wchar_t));
    p[la + 1 + lb] = L'\0';
    return p;
}

static wchar_t *getEnvW(const wchar_t *name) {
    DWORD len = GetEnvironmentVariableW(name, NULL, 0);
    if (len == 0) return NULL;
    wchar_t *val = (wchar_t *)malloc(len * sizeof(wchar_t));
    if (!val) return NULL;
    DWORD got = GetEnvironmentVariableW(name, val, len);
    if (got == 0 || got >= len) { free(val); return NULL; }
    return val;
}

static bool dirExists(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static bool fileExists(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static bool ensureDirs(const wchar_t *path) {
    if (!path || !*path) return true;
    if (dirExists(path)) return true;
    wchar_t *buf = wdup(path);
    if (!buf) return false;
    for (wchar_t *p = buf; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            if (p > buf && *(p - 1) != L':') {
                wchar_t saved = *p;
                *p = L'\0';
                CreateDirectoryW(buf, NULL);
                *p = saved;
            }
        }
    }
    bool ok = CreateDirectoryW(buf, NULL) || dirExists(buf);
    free(buf);
    return ok;
}

static bool removeTree(const wchar_t *path) {
    wchar_t *pattern = wjoinPath(path, L"*");
    if (!pattern) return false;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE) return RemoveDirectoryW(path) != 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t *child = wjoinPath(path, fd.cFileName);
        if (!child) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            removeTree(child);
        } else {
            SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(child);
        }
        free(child);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return RemoveDirectoryW(path) != 0;
}

static void copyTreeIfMissing(const wchar_t *src, const wchar_t *dst) {
    ensureDirs(dst);
    wchar_t *pattern = wjoinPath(src, L"*");
    if (!pattern) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        wchar_t *s = wjoinPath(src, fd.cFileName);
        wchar_t *d = wjoinPath(dst, fd.cFileName);
        if (s && d) {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                copyTreeIfMissing(s, d);
            } else if (!fileExists(d)) {
                CopyFileW(s, d, TRUE);
            }
        }
        free(s);
        free(d);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static bool isSafeRelPath(const char *name, size_t len) {
    if (len == 0 || name[0] == '/' || name[0] == '\\') return false;
    for (size_t i = 0; i < len; ++i) {
        if (name[i] == ':' || name[i] == '\0') return false;
    }
    size_t i = 0;
    while (i < len) {
        size_t j = i;
        while (j < len && name[j] != '/' && name[j] != '\\') ++j;
        if (j - i == 2 && name[i] == '.' && name[i + 1] == '.') return false;
        i = j + 1;
    }
    return true;
}

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)(p[0]) | ((uint16_t)(p[1]) << 8);
}

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)(p[0]) | ((uint32_t)(p[1]) << 8) | ((uint32_t)(p[2]) << 16) | ((uint32_t)(p[3]) << 24);
}

static wchar_t *utf8ToWide(const char *s, size_t len) {
    if (len == 0) return wdup(L"");
    int n = MultiByteToWideChar(CP_UTF8, 0, s, (int)len, NULL, 0);
    if (n <= 0) return NULL;
    wchar_t *w = (wchar_t *)malloc(((size_t)n + 1) * sizeof(wchar_t));
    if (!w) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, s, (int)len, w, n);
    w[n] = L'\0';
    return w;
}

static bool extractEmbeddedZip(const wchar_t *exePath, const wchar_t *destDir) {
    HANDLE hf = CreateFileW(exePath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER fsz = {0};
    if (!GetFileSizeEx(hf, &fsz) || fsz.QuadPart < 22) { CloseHandle(hf); return false; }

    const int64_t tailLen = (fsz.QuadPart < 65557) ? fsz.QuadPart : 65557;
    uint8_t *tail = (uint8_t *)malloc((size_t)tailLen);
    if (!tail) { CloseHandle(hf); return false; }

    LARGE_INTEGER seekPos = {0};
    seekPos.QuadPart = fsz.QuadPart - tailLen;
    SetFilePointerEx(hf, seekPos, NULL, FILE_BEGIN);
    DWORD got = 0;
    if (!ReadFile(hf, tail, (DWORD)tailLen, &got, NULL) || got != (DWORD)tailLen) {
        free(tail); CloseHandle(hf); return false;
    }

    int64_t eocdIdx = -1;
    for (int64_t i = tailLen - 22; i >= 0; --i) {
        if (tail[i] == 0x50 && tail[i + 1] == 0x4b && tail[i + 2] == 0x05 && tail[i + 3] == 0x06) {
            eocdIdx = i;
            break;
        }
    }
    if (eocdIdx < 0) { free(tail); CloseHandle(hf); return false; }

    const uint16_t totalEntries = rd16(tail + eocdIdx + 10);
    const uint32_t cdSize = rd32(tail + eocdIdx + 12);
    const uint32_t cdOffset = rd32(tail + eocdIdx + 16);
    const int64_t eocdFileOffset = fsz.QuadPart - tailLen + eocdIdx;
    const int64_t zipBase = eocdFileOffset - (int64_t)cdSize - (int64_t)cdOffset;
    free(tail);
    if (zipBase < 0) { CloseHandle(hf); return false; }

    uint8_t *cd = (uint8_t *)malloc(cdSize ? cdSize : 1);
    if (!cd) { CloseHandle(hf); return false; }
    seekPos.QuadPart = zipBase + cdOffset;
    SetFilePointerEx(hf, seekPos, NULL, FILE_BEGIN);
    if (cdSize > 0 && (!ReadFile(hf, cd, cdSize, &got, NULL) || got != cdSize)) {
        free(cd); CloseHandle(hf); return false;
    }

    bool ok = true;
    size_t pos = 0;
    for (uint16_t e = 0; e < totalEntries; ++e) {
        if (pos + 46 > cdSize || rd32(cd + pos) != 0x02014b50u) { ok = false; break; }
        const uint16_t method = rd16(cd + pos + 10);
        const uint32_t crcExp = rd32(cd + pos + 16);
        const uint32_t compSz = rd32(cd + pos + 20);
        const uint32_t uncompSz = rd32(cd + pos + 24);
        const uint16_t fnLen = rd16(cd + pos + 28);
        const uint16_t exLen = rd16(cd + pos + 30);
        const uint16_t cmLen = rd16(cd + pos + 32);
        const uint32_t locOff = rd32(cd + pos + 42);
        if (pos + 46 + fnLen + exLen + cmLen > cdSize) { ok = false; break; }

        const char *fname = (const char *)(cd + pos + 46);
        pos += 46 + fnLen + exLen + cmLen;

        if (!isSafeRelPath(fname, fnLen)) { ok = false; break; }
        wchar_t *relW = utf8ToWide(fname, fnLen);
        if (!relW) { ok = false; break; }
        for (wchar_t *p = relW; *p; ++p) { if (*p == L'/') *p = L'\\'; }
        wchar_t *outPath = wjoinPath(destDir, relW);
        free(relW);
        if (!outPath) { ok = false; break; }

        if (fnLen > 0 && fname[fnLen - 1] == '/') {
            ensureDirs(outPath);
            free(outPath);
            continue;
        }
        wchar_t *lastSlash = wcsrchr(outPath, L'\\');
        if (lastSlash) {
            *lastSlash = L'\0';
            ensureDirs(outPath);
            *lastSlash = L'\\';
        }

        uint8_t lfh[30];
        seekPos.QuadPart = zipBase + locOff;
        SetFilePointerEx(hf, seekPos, NULL, FILE_BEGIN);
        if (!ReadFile(hf, lfh, 30, &got, NULL) || got != 30 || rd32(lfh) != 0x04034b50u) {
            free(outPath); ok = false; break;
        }
        const uint16_t lFn = rd16(lfh + 26);
        const uint16_t lEx = rd16(lfh + 28);
        seekPos.QuadPart = zipBase + locOff + 30 + lFn + lEx;
        SetFilePointerEx(hf, seekPos, NULL, FILE_BEGIN);

        uint8_t *comp = (uint8_t *)malloc(compSz ? compSz : 1);
        uint8_t *out = (uint8_t *)malloc(uncompSz ? uncompSz : 1);
        if (!comp || !out) {
            free(comp); free(out); free(outPath); ok = false; break;
        }
        if (compSz > 0 && (!ReadFile(hf, comp, compSz, &got, NULL) || got != compSz)) {
            free(comp); free(out); free(outPath); ok = false; break;
        }

        if (method == 0) {
            if (compSz != uncompSz) { free(comp); free(out); free(outPath); ok = false; break; }
            if (uncompSz > 0) memcpy(out, comp, uncompSz);
        } else if (method == 8) {
            z_stream zs;
            memset(&zs, 0, sizeof(zs));
            if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) {
                free(comp); free(out); free(outPath); ok = false; break;
            }
            zs.next_in = comp;
            zs.avail_in = compSz;
            zs.next_out = out;
            zs.avail_out = uncompSz;
            int rc = inflate(&zs, Z_FINISH);
            inflateEnd(&zs);
            if (rc != Z_STREAM_END || zs.total_out != uncompSz) {
                free(comp); free(out); free(outPath); ok = false; break;
            }
        } else {
            free(comp); free(out); free(outPath); ok = false; break;
        }
        free(comp);

        const uint32_t crcActual = (uint32_t)crc32(0L, out, uncompSz);
        if (crcActual != crcExp) {
            free(out); free(outPath); ok = false; break;
        }

        HANDLE of = CreateFileW(outPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        free(outPath);
        if (of == INVALID_HANDLE_VALUE) { free(out); ok = false; break; }
        DWORD written = 0;
        if (uncompSz > 0 && (!WriteFile(of, out, uncompSz, &written, NULL) || written != uncompSz)) {
            CloseHandle(of); free(out); ok = false; break;
        }
        CloseHandle(of);
        free(out);
    }

    free(cd);
    CloseHandle(hf);
    return ok;
}

static size_t appendQuotedArg(wchar_t *dst, size_t cap, size_t len, const wchar_t *a) {
    bool needQuote = (wcspbrk(a, L" \t\"") != NULL) || (*a == L'\0');
    if (len > 0 && len < cap) dst[len++] = L' ';
    if (!needQuote) {
        size_t al = wcslen(a);
        if (len + al < cap) memcpy(dst + len, a, al * sizeof(wchar_t));
        return len + al;
    }
    if (len < cap) dst[len++] = L'\"';
    for (const wchar_t *p = a; *p; ++p) {
        if (*p == L'\"') {
            if (len + 1 < cap) dst[len++] = L'\\';
        }
        if (len < cap) dst[len++] = *p;
    }
    if (len < cap) dst[len++] = L'\"';
    return len;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR pCmd, int nShow) {
    (void)hInst; (void)hPrev; (void)pCmd; (void)nShow;
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    wchar_t exePath[32768];
    DWORD exeLen = GetModuleFileNameW(NULL, exePath, 32768);
    if (exeLen == 0 || exeLen >= 32768) {
        if (argv) LocalFree(argv);
        showError(L"Failed to resolve launcher path.");
        return 2;
    }

    bool repairPayload = false;
    bool hasSimFlag = false;
    bool expectPath = false;
    wchar_t **forwarded = (wchar_t **)calloc((size_t)argc + 2, sizeof(wchar_t *));
    int fwdCount = 0;

    for (int i = 1; i < argc; ++i) {
        const wchar_t *a = argv[i];
        if (wcscmp(a, L"--repair-payload") == 0 || wcscmp(a, L"--reset-payload") == 0) {
            repairPayload = true;
            continue;
        }
        if (expectPath) {
            wchar_t absBuf[32768];
            DWORD n = GetFullPathNameW(a, 32768, absBuf, NULL);
            forwarded[fwdCount++] = wdup((n > 0 && n < 32768) ? absBuf : a);
            expectPath = false;
            continue;
        }
        if (wcscmp(a, L"--desktop-sim") == 0) hasSimFlag = true;
        if (wcscmp(a, L"--desktop-session") == 0 || wcscmp(a, L"--desktop-raw") == 0 || wcscmp(a, L"--desktop-igc") == 0) {
            expectPath = true;
        }
        forwarded[fwdCount++] = wdup(a);
    }
    if (argv) LocalFree(argv);

    wchar_t *localAppData = getEnvW(L"LOCALAPPDATA");
    if (!localAppData || !*localAppData) {
        free(localAppData);
        wchar_t appBuf[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, appBuf))) {
            localAppData = wdup(appBuf);
        } else {
            localAppData = NULL;
        }
    }
    if (!localAppData || !*localAppData) {
        free(localAppData);
        showError(L"LOCALAPPDATA directory is unavailable.");
        return 2;
    }

    wchar_t *baseDir = wjoinPath(localAppData, L"OneXSimulator");
    wchar_t *binRoot = wjoinPath(baseDir, L"bin");
    wchar_t *binDir = wjoinPath(binRoot, APP_VERSION);
    wchar_t *readyMarker = wjoinPath(binDir, L".payload-ready");
    wchar_t *runtimeDir = wjoinPath(baseDir, L"runtime");
    free(localAppData);
    ensureDirs(binRoot);
    ensureDirs(runtimeDir);

    HANDLE mtx = CreateMutexW(NULL, FALSE, MUTEX_NAME);
    if (mtx) WaitForSingleObject(mtx, INFINITE);

    if (repairPayload && dirExists(binDir)) {
        DeleteFileW(readyMarker);
        removeTree(binDir);
    }

    if (!fileExists(readyMarker)) {
        wchar_t stageSuffix[64];
        swprintf(stageSuffix, 64, L"%ls.staging.%lu", APP_VERSION, (unsigned long)GetCurrentProcessId());
        wchar_t *stageDir = wjoinPath(binRoot, stageSuffix);
        removeTree(stageDir);
        ensureDirs(stageDir);
        if (!extractEmbeddedZip(exePath, stageDir)) {
            removeTree(stageDir);
            free(stageDir);
            if (mtx) { ReleaseMutex(mtx); CloseHandle(mtx); }
            showError(L"Failed to extract embedded OneX Simulator payload.");
            return 3;
        }
        wchar_t *stageReady = wjoinPath(stageDir, L".payload-ready");
        HANDLE mf = CreateFileW(stageReady, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (mf != INVALID_HANDLE_VALUE) CloseHandle(mf);
        free(stageReady);

        if (dirExists(binDir)) removeTree(binDir);
        if (!MoveFileExW(stageDir, binDir, MOVEFILE_REPLACE_EXISTING)) {
            removeTree(stageDir);
            free(stageDir);
            if (mtx) { ReleaseMutex(mtx); CloseHandle(mtx); }
            showError(L"Failed to finalize OneX Simulator payload directory.");
            return 3;
        }
        free(stageDir);
    }
    if (mtx) { ReleaseMutex(mtx); CloseHandle(mtx); }

    wchar_t *bundledRes = wjoinPath(binDir, L"rescpy");
    const wchar_t *subs[] = {L"flights", L"waypointFiles", L"taskFiles", L"temp", L"temp\\hgt", L"crash", L"maps", L"airspace", L"ui"};
    for (size_t i = 0; i < sizeof(subs) / sizeof(subs[0]); ++i) {
        wchar_t *d = wjoinPath(runtimeDir, subs[i]);
        ensureDirs(d);
        free(d);
    }
    const wchar_t *assets[] = {L"resources", L"soundm", L"languages", L"ui"};
    for (size_t i = 0; i < sizeof(assets) / sizeof(assets[0]); ++i) {
        wchar_t *s = wjoinPath(bundledRes, assets[i]);
        wchar_t *d = wjoinPath(runtimeDir, assets[i]);
        copyTreeIfMissing(s, d);
        free(s);
        free(d);
    }
    const wchar_t *files[] = {L"changelog.txt", L"defaultTask.mtk"};
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        wchar_t *s = wjoinPath(bundledRes, files[i]);
        wchar_t *d = wjoinPath(runtimeDir, files[i]);
        if (!fileExists(d) && fileExists(s)) CopyFileW(s, d, TRUE);
        free(s);
        free(d);
    }
    wchar_t *wpt = wjoinPath(runtimeDir, L"waypointFiles\\default.wpt");
    if (!fileExists(wpt)) {
        HANDLE wf = CreateFileW(wpt, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (wf != INVALID_HANDLE_VALUE) CloseHandle(wf);
    }
    free(wpt);

    wchar_t *rtMarker = wjoinPath(runtimeDir, L".varioqt-desktop-runtime");
    HANDLE rf = CreateFileW(rtMarker, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (rf != INVALID_HANDLE_VALUE) CloseHandle(rf);
    free(rtMarker);
    free(bundledRes);

    wchar_t *pluginsDir = wjoinPath(binDir, L"plugins");
    wchar_t *platDir = wjoinPath(pluginsDir, L"platforms");
    wchar_t *fontDir = wjoinPath(runtimeDir, L"resources\\fonts");
    SetEnvironmentVariableW(L"ONEX_SIM_PORTABLE", L"1");
    SetEnvironmentVariableW(L"VARIOQT_DESKTOP_RUNTIME", runtimeDir);
    SetEnvironmentVariableW(L"QT_PLUGIN_PATH", pluginsDir);
    SetEnvironmentVariableW(L"QT_QPA_PLATFORM_PLUGIN_PATH", platDir);
    SetEnvironmentVariableW(L"QT_QPA_FONTDIR", fontDir);
    SetEnvironmentVariableW(L"QT_SCALE_FACTOR", L"1");
    SetEnvironmentVariableW(L"QT_AUTO_SCREEN_SCALE_FACTOR", L"0");
    SetEnvironmentVariableW(L"QT_ENABLE_HIGHDPI_SCALING", L"0");
    SetEnvironmentVariableW(L"QT_FONT_DPI", L"96");
    free(pluginsDir);
    free(platDir);
    free(fontDir);

    wchar_t *oldPath = getEnvW(L"PATH");
    wchar_t *binSemi = wjoin2(binDir, L";");
    wchar_t *newPath = oldPath ? wjoin2(binSemi, oldPath) : wdup(binDir);
    SetEnvironmentVariableW(L"PATH", newPath);
    free(oldPath);
    free(binSemi);
    free(newPath);

    wchar_t *targetExe = wjoinPath(binDir, L"VarioQtDesktop.exe");
    const size_t cmdCap = 32768;
    wchar_t *cmdLine = (wchar_t *)calloc(cmdCap, sizeof(wchar_t));
    size_t cmdLen = appendQuotedArg(cmdLine, cmdCap, 0, targetExe);
    if (!hasSimFlag) cmdLen = appendQuotedArg(cmdLine, cmdCap, cmdLen, L"--desktop-sim");
    for (int i = 0; i < fwdCount; ++i) {
        cmdLen = appendQuotedArg(cmdLine, cmdCap, cmdLen, forwarded[i]);
        free(forwarded[i]);
    }
    free(forwarded);
    if (cmdLen < cmdCap) cmdLine[cmdLen] = L'\0';

    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    if (!CreateProcessW(targetExe, cmdLine, NULL, NULL, FALSE, 0, NULL, runtimeDir, &si, &pi)) {
        free(cmdLine); free(targetExe); free(baseDir); free(binRoot); free(binDir); free(readyMarker); free(runtimeDir);
        showError(L"Failed to launch VarioQtDesktop.exe.");
        return 4;
    }
    free(cmdLine);
    free(targetExe);
    free(baseDir);
    free(binRoot);
    free(binDir);
    free(readyMarker);
    free(runtimeDir);

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)exitCode;
}
