/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

// Give Qt a real expose event without showing or focusing a window on the user's desktop.
#include <Windows.h>
#include <TlHelp32.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

// A previous probe can leave its OLE object on a noninteractive station
// that Windows subsequently keeps alive. Never touch arbitrary contents.
static bool IsPreviousFixture()
{
    const auto mime = RegisterClipboardFormatW(L"application/x-crossengineditor-nodes");
    const auto ole = RegisterClipboardFormatW(L"Ole Private Data");
    const auto object = RegisterClipboardFormatW(L"DataObject");
    if (GetClipboardOwner() || CountClipboardFormats() != 3 || !IsClipboardFormatAvailable(ole) ||
        !IsClipboardFormatAvailable(object) || !IsClipboardFormatAvailable(mime))
    {
        return false;
    }
    constexpr char fixture[] = R"({"LubanSubtreeV1":[[-1,"Node",false,1,2,-3,0,0,0,1,2]]})";
    const auto handle = GetClipboardData(mime);
    const auto size = handle ? GlobalSize(handle) : 0;
    const auto* bytes = size ? static_cast<const char*>(GlobalLock(handle)) : nullptr;
    if (!bytes)
    {
        return false;
    }
    const bool same = (size == sizeof(fixture) - 1 || (size == sizeof(fixture) && !bytes[size - 1])) &&
        memcmp(bytes, fixture, sizeof(fixture) - 1) == 0;
    GlobalUnlock(handle);
    return same;
}

struct EditorWindow
{
    DWORD m_pid;
    HWND m_handle{};
};

static BOOL CALLBACK FindEditor(HWND window, LPARAM param)
{
    auto& editor = *reinterpret_cast<EditorWindow*>(param);
    DWORD pid{};
    GetWindowThreadProcessId(window, &pid);
    if (pid == editor.m_pid && IsWindowVisible(window) && !GetWindow(window, GW_OWNER))
    {
        wchar_t title[512]{};
        GetWindowTextW(window, title, 512);
        std::wprintf(L"Window: %ls\n", title);
        if (wcsstr(title, L"Cross"))
        {
            editor.m_handle = window;
            return FALSE;
        }
    }
    return TRUE;
}

static bool CheckModules(DWORD pid, const std::wstring& engine, const std::wstring& bin)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (snapshot == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    unsigned localFrameworks = 0;
    bool qtCore = false;
    bool qtWindows = false;
    unsigned luban = 0;
    unsigned godot = 0;
    MODULEENTRY32W entry{ sizeof(entry) };
    bool valid = Module32FirstW(snapshot, &entry) != FALSE;
    while (valid)
    {
        const wchar_t* name = entry.szModule;
        if (!_wcsnicmp(name, L"Qt6", 3) || !_wcsicmp(name, L"qwindows.dll") || !_wcsicmp(name, L"qwindowsd.dll") ||
            !_wcsicmp(name, L"qsvgicon.dll") || !_wcsicmp(name, L"qico.dll") || !_wcsicmp(name, L"qsvg.dll"))
        {
            const auto prefix = bin + L"\\";
            if (_wcsnicmp(entry.szExePath, prefix.c_str(), prefix.size()) != 0)
            {
                std::fwprintf(stderr, L"External Qt library: %ls\n", entry.szExePath);
                valid = false;
                break;
            }
            qtCore |= !_wcsicmp(name, L"Qt6Core.dll") || !_wcsicmp(name, L"Qt6Cored.dll");
            qtWindows |= !_wcsicmp(name, L"qwindows.dll") || !_wcsicmp(name, L"qwindowsd.dll");
        }
        for (const auto* dll : { L"AzCore.dll", L"AzFramework.dll", L"AzFramework.NativeUI.dll",
                 L"AzQtComponents.dll", L"AzToolsFramework.dll" })
        {
            if (_wcsicmp(name, dll) == 0)
            {
                if (_wcsicmp(entry.szExePath, (bin + L"\\" + dll).c_str()) != 0)
                {
                    std::fwprintf(stderr, L"External framework: %ls\n", entry.szExePath);
                    valid = false;
                }
                ++localFrameworks;
            }
        }
        if (!valid)
        {
            break;
        }
#ifdef CEE_EMBEDDED_EXECUTABLE
        if (!_wcsicmp(name, L"CeeLubanRuntime.dll") || !_wcsicmp(name, L"Luban.dll"))
        {
            valid = false;
            break;
        }
#else
        if (!_wcsicmp(name, L"CeeLubanRuntime.dll"))
        {
            if (_wcsicmp(entry.szExePath, (bin + L"\\CeeLubanRuntime.dll").c_str()) != 0)
            {
                std::fwprintf(stderr, L"External Luban runtime: %ls\n", entry.szExePath);
                valid = false;
                break;
            }
            ++luban;
        }
#endif
        godot += !_wcsnicmp(name, L"libgodot", 8) || !_wcsnicmp(name, L"godot.", 6);
        if (!_wcsnicmp(name, L"Atom_", 5) || !_wcsnicmp(name, L"CommonFeaturesAtom", 18) ||
            !_wcsnicmp(name, L"LmbrCentral", 11) || !_wcsnicmp(name, L"CrySystem", 9) ||
            !_wcsnicmp(name, L"EditorLib", 9))
        {
            std::fwprintf(stderr, L"Unexpected module: %ls\n", name);
            valid = false;
            break;
        }
        if (!Module32NextW(snapshot, &entry))
        {
            valid = GetLastError() == ERROR_NO_MORE_FILES;
            break;
        }
    }
    CloseHandle(snapshot);
    return valid && qtCore && qtWindows && localFrameworks == 5 &&
#ifndef CEE_EMBEDDED_EXECUTABLE
        luban == (engine == L"luban" ? 1u : 0u) &&
#endif
        godot == (engine == L"godot" ? 1u : 0u);
}

int wmain(int argc, wchar_t** argv)
{
    if (argc != 6 && argc != 7)
    {
        return 1;
    }
#ifdef CEE_EMBEDDED_EXECUTABLE
    const std::wstring exe = std::wstring(argv[1]) + L"\\" + CEE_EMBEDDED_EXECUTABLE;
#else
    const std::wstring exe = std::wstring(argv[1]) + L"\\CrossEngineEditor.exe";
#endif
    std::wstring command = L"\"" + exe + L"\" " + argv[2];
    std::wstring desktopName = L"CeeTest-" + std::to_wstring(GetCurrentProcessId());
    // A desktop alone shares the interactive window station's clipboard.
    // Keep destructive clipboard tests on their own noninteractive station.
    const bool clipboard = GetEnvironmentVariableW(L"CEE_TEST_PRIVATE_CLIPBOARD", nullptr, 0) > 0;
    bool occupied = false;
    std::wstring stationName;
    if (clipboard)
    {
        HWINSTA station = CreateWindowStationW(nullptr, 0, WINSTA_ALL_ACCESS, nullptr);
        wchar_t name[256]{};
        DWORD length{};
        USEROBJECTFLAGS flags{};
        if (!station || !GetUserObjectInformationW(station, UOI_NAME, name, sizeof(name), &length) ||
            !_wcsicmp(name, L"WinSta0") || !GetUserObjectInformationW(station, UOI_FLAGS, &flags, sizeof(flags), &length) ||
            (flags.dwFlags & WSF_VISIBLE) ||
            !EnumDesktopsW(station, [](LPWSTR, LPARAM state) -> BOOL
            {
                *reinterpret_cast<bool*>(state) = true;
                return TRUE;
            }, reinterpret_cast<LPARAM>(&occupied)) ||
            (occupied && !GetEnvironmentVariableW(L"CEE_REUSE_CLIPBOARD_FIXTURE", nullptr, 0)) ||
            !SetProcessWindowStation(station))
        {
            std::fprintf(stderr, "No exclusive noninteractive window station for clipboard test.\n");
            return 77;
        }
        stationName = name;
    }
    HDESK desktop = CreateDesktopW(desktopName.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (clipboard)
    {
        if (!desktop || !SetThreadDesktop(desktop))
        {
            std::fprintf(stderr, "Cannot enter test desktop (%lu)\n", GetLastError());
            return 77;
        }
        DWORD error = ERROR_SUCCESS;
        for (int attempt = 0; !OpenClipboard(nullptr); ++attempt)
        {
            error = GetLastError();
            if (attempt == 9 || error != ERROR_ACCESS_DENIED)
            {
                std::fprintf(stderr, "Noninteractive OpenClipboard failed (%lu) after %d attempts, busy window=%d\n",
                    error, attempt + 1, GetOpenClipboardWindow() != nullptr);
                return 77;
            }
            Sleep(50);
        }
        const bool reuse = occupied && IsPreviousFixture();
        const bool empty = !GetClipboardOwner() && CountClipboardFormats() == 0;
        const auto sequence = GetClipboardSequenceNumber();
        CloseClipboard();
        if (!empty && !reuse)
        {
            std::fprintf(stderr, "Refusing clipboard without the exact orphaned CEE fixture.\n");
            return 77;
        }
        std::printf("Noninteractive Windows clipboard: %s\n", reuse ? "verified prior CEE fixture" : "empty");
        SetEnvironmentVariableW(L"CEE_CLIPBOARD_SEQUENCE", std::to_wstring(sequence).c_str());
    }
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE log = CreateFileW(argv[3], GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW startup{ sizeof(startup) };
    if (clipboard)
    {
        desktopName = stationName + L"\\" + desktopName;
    }
    startup.lpDesktop = desktopName.data();
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = startup.hStdError = log;
    startup.hStdInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ, &sa, OPEN_EXISTING, 0, nullptr);
    PROCESS_INFORMATION child{};
    if (!desktop || log == INVALID_HANDLE_VALUE || startup.hStdInput == INVALID_HANDLE_VALUE ||
        !CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, 0, nullptr, argc == 7 ? argv[6] : argv[1], &startup, &child))
    {
        std::fprintf(stderr, "Cannot start isolated editor (%lu)\n", GetLastError());
        if (startup.hStdInput != INVALID_HANDLE_VALUE) { CloseHandle(startup.hStdInput); }
        if (log != INVALID_HANDLE_VALUE) { CloseHandle(log); }
        if (desktop) { CloseDesktop(desktop); }
        return 2;
    }
    CloseHandle(child.hThread);
    CloseHandle(log);
    CloseHandle(startup.hStdInput);
    EditorWindow editor{ child.dwProcessId };
    const std::wstring wideMarker = argv[4];
    std::string marker;
    for (wchar_t c : wideMarker)
    {
        marker.push_back(static_cast<char>(c)); // ASCII test markers
    }
    const bool stress = GetEnvironmentVariableW(L"CEE_MIXED_DPI", nullptr, 0) ||
        GetEnvironmentVariableW(L"CEE_LUBAN_STRESS", nullptr, 0);
    const bool benchmark = GetEnvironmentVariableW(L"CEE_BENCHMARK_NODES", nullptr, 0) > 0;
    auto deadline = GetTickCount64() + (benchmark ? 180000 : stress ? 90000 : 40000);
    size_t benchmarkProgress = 0;
    bool ok = false;
    while (GetTickCount64() < deadline && WaitForSingleObject(child.hProcess, 300) == WAIT_TIMEOUT)
    {
        if (benchmark)
        {
            MEMORYSTATUSEX available{sizeof(available)};
            if (!GlobalMemoryStatusEx(&available) || available.ullAvailPageFile < (1536ull << 20))
            {
                std::fprintf(stderr, "Benchmark stopped with less than 1.5 GiB system commit available.\n");
                break;
            }
        }
        std::ifstream file(argv[3], std::ios::binary);
        std::string output(std::istreambuf_iterator<char>{file}, {});
        if (benchmark)
        {
            // Apply the timeout per measured phase. A complete replay can
            // take much longer than any one capture or mirror rebuild.
            const auto position = output.rfind("Benchmark ");
            if (position != std::string::npos && position > benchmarkProgress)
            {
                benchmarkProgress = position;
                deadline = GetTickCount64() + 180000;
            }
        }
        if (output.find(marker) == std::string::npos)
        {
            continue;
        }
        if (clipboard)
        {
            // The station has no display or foreground window. The editor
            // schedules a normal close after publishing its result.
            ok = CheckModules(child.dwProcessId, argv[5], argv[1]) &&
                WaitForSingleObject(child.hProcess, 20000) == WAIT_OBJECT_0;
            break;
        }
        EnumDesktopWindows(desktop, FindEditor, reinterpret_cast<LPARAM>(&editor));
        if (editor.m_handle)
        {
            const std::wstring engine = argv[5];
            Sleep(engine == L"luban" || engine == L"null" ? 800 : 10000);
            ok = CheckModules(child.dwProcessId, engine, argv[1]) &&
                PostMessageW(editor.m_handle, WM_CLOSE, 0, 0) && WaitForSingleObject(child.hProcess, benchmark ? 90000 : 20000) == WAIT_OBJECT_0;
            break;
        }
    }
    DWORD code{};
    GetExitCodeProcess(child.hProcess, &code);
    if (code == STILL_ACTIVE)
    {
        TerminateProcess(child.hProcess, 1);
        WaitForSingleObject(child.hProcess, 5000);
    }
    CloseHandle(child.hProcess);
    if (clipboard && ok && code == 0)
    {
        // Read through Win32 after the editor and its QMimeData have gone.
        // A cached Qt object alone must not satisfy the system clipboard test.
        ok = OpenClipboard(nullptr) != FALSE;
        if (ok)
        {
            ok = IsPreviousFixture();
            CloseClipboard();
        }
        std::printf("Independent clipboard read after editor exit: %s\n", ok ? "exact CEE subtree" : "failed");
    }
    CloseDesktop(desktop);
    if (!ok || code != 0)
    {
        std::fwprintf(stderr, L"Editor test failed (pid %lu, window %p, exit %lu), see %ls\n",
            child.dwProcessId, editor.m_handle, code, argv[3]);
        return 3;
    }
    return 0;
}
