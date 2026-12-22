// SPDX-License-Identifier: GPL-2.0-or-later
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>
#include <wchar.h>
#include "pkg_title.h"

#define CAP 32768
static wchar_t root[CAP], game[CAP], file[CAP], path[CAP], runtime[CAP], data[CAP];
static unsigned char meta[1024 * 1024];
static const wchar_t caption[] = L"Gravity Rush | Package launcher";

static int error(const wchar_t *message)
{
    MessageBoxW(NULL, message, caption, MB_ICONERROR);
    return 1;
}

static int join(wchar_t *out, const wchar_t *dir, const wchar_t *leaf)
{
    if (wcslen(dir) + wcslen(leaf) + 2 > CAP)
        return 0;
    wcscpy(out, dir);
    wcscat(out, L"\\");
    wcscat(out, leaf);
    return 1;
}

static int parent(wchar_t *name)
{
    wchar_t *slash = wcsrchr(name, L'\\');
    if (!slash)
        return 0;
    if (slash == name + 2 && name[1] == L':')
        ++slash;
    *slash = 0;
    return 1;
}

static int exists(const wchar_t *name)
{
    DWORD attr = GetFileAttributesW(name);
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

static size_t read_prefix(const wchar_t *name, size_t limit)
{
    FILE *fp = _wfopen(name, L"rb");
    if (!fp)
        return 0;
    size_t n = fread(meta, 1, limit, fp);
    fclose(fp);
    return n;
}

static int pick(const wchar_t *prompt, const wchar_t *filter)
{
    OPENFILENAMEW dlg = {0};
    dlg.lStructSize = sizeof(dlg);
    dlg.lpstrTitle = prompt;
    dlg.lpstrFile = file;
    file[0] = 0;
    dlg.nMaxFile = CAP;
    dlg.lpstrFilter = filter;
    dlg.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&dlg);
}

static int matches(const char *id)
{
    if (!join(path, game, L"eboot.bin") || !exists(path) ||
        !join(path, game, L"sce_sys\\param.sfo"))
        return 0;
    size_t n = read_prefix(path, sizeof(meta));
    return matching_sfo(meta, n, id);
}

static int launch(const wchar_t *id)
{
    if (!join(runtime, root, L"Gravity Rush.exe") || !exists(runtime) ||
        !join(path, root, L"bin\\bb-probe.exe") || !exists(path))
        return error(L"Game found. Place this launcher beside Gravity Rush.exe in the complete "
                     L"Windows runtime package, including bin\\bb-probe.exe and _internal.");
    DWORD len = GetEnvironmentVariableW(L"BB_DATA_DIR", data, CAP);
    if (len >= CAP)
        return error(L"BB_DATA_DIR is too long.");
    if (!len)
        wcscpy(data, root);
    if (!SetCurrentDirectoryW(root) ||
        (!CreateDirectoryW(data, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) ||
        !join(path, data, L"user") || !join(file, path, id) ||
        !SetEnvironmentVariableW(L"BB_GAME_DIR", game) ||
        !SetEnvironmentVariableW(L"BB_USER_DIR", file) ||
        !SetEnvironmentVariableW(L"BB_GPU_USER_DIR", file) ||
        !join(path, data, L"last_run.log"))
        return error(L"Cannot prepare the game paths. Check the data folder and permissions.");

    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, NULL);
    if (log == INVALID_HANDLE_VALUE)
        return error(L"Cannot write last_run.log. Check permissions and close any active game.");
    STARTUPINFOW si = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = log;
    si.hStdInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              &sa, OPEN_EXISTING, 0, NULL);
    PROCESS_INFORMATION pi = {0};
    wchar_t command[] = L"\"Gravity Rush.exe\" --run";
    BOOL ok = si.hStdInput != INVALID_HANDLE_VALUE &&
              CreateProcessW(runtime, command, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                             NULL, root, &si, &pi);
    CloseHandle(log);
    if (si.hStdInput != INVALID_HANDLE_VALUE)
        CloseHandle(si.hStdInput);
    if (!ok)
        return error(L"Windows could not start Gravity Rush.exe. Check the runtime installation.");
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (code)
        MessageBoxW(NULL, path, L"Game stopped with an error. Check this log", MB_ICONERROR);
    return (int)code;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE prev, PWSTR args, int show)
{
    (void)instance; (void)prev; (void)args; (void)show;
    DWORD len = GetModuleFileNameW(NULL, root, CAP);
    if (!len || len >= CAP || !parent(root))
        return error(L"Cannot locate the launcher folder.");
    if (!pick(L"Select a PS4 Gravity Rush game package", L"PS4 packages (*.pkg)\0*.pkg\0"))
        return CommDlgExtendedError() ? error(L"Cannot open the package picker.") : 0;
    char id[10];
    if (!package_title(meta, read_prefix(file, 0x70), id))
        return error(L"Cannot read a PS4 CUSA title ID from this package.");
    wchar_t serial[10], prompt[512];
    for (int i = 0; i < 10; ++i)
        serial[i] = id[i];
    if (!parent(file))
        return error(L"Cannot locate the package folder.");
    if (!(join(game, file, serial) && matches(id))) {
        wcscpy(game, file);
        if (!matches(id) && !(join(game, root, serial) && matches(id))) {
            swprintf(prompt, 512, L"Package %ls needs a matching decrypted game folder. "
                L"This launcher cannot install or decrypt a PKG.\n\nSelect eboot.bin now?", serial);
            if (MessageBoxW(NULL, prompt, caption, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
                return 0;
            if (!pick(L"Select eboot.bin in the decrypted game folder", L"Game executable\0eboot.bin\0"))
                return CommDlgExtendedError() ? error(L"Cannot open the game picker.") : 0;
            if (!parent(file))
                return error(L"Cannot locate the game folder.");
            wcscpy(game, file);
            if (!matches(id))
                return error(L"Missing eboot.bin or sce_sys\\param.sfo, or title IDs differ.");
        }
    }
    swprintf(prompt, 512, L"Start %ls from this game folder?", serial);
    if (MessageBoxW(NULL, game, prompt, MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
        return 0;
    return launch(serial);
}
