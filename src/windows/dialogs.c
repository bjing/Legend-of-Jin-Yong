/* First-run dialogs. Narrow strings are UTF-8, as app.manifest sets. */
#include <process.h>
#include <stdio.h>
#include <windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <shlobj.h>

#include "../linux/assets.h"
#include "diagnostics.h"

#define TITLE "Game setup"

AssetChoice UiChooseSource(const char *what, bool canFolder, bool canDownload)
{
    char message[512];
    if (canDownload) {
        snprintf(message, sizeof(message),
                 "Before the first start this game needs %s.\n\nDownload it now?", what);
        const int answer = MessageBoxA(NULL, message, TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
        if (answer != IDNO) return answer == IDYES ? ASSET_DOWNLOAD : ASSET_QUIT;
    }
    if (canFolder) {
        snprintf(message, sizeof(message),
                 "Before the first start this game needs %s.\n\n"
                 "Yes: choose the folder\nNo: choose a zip or CD image\nCancel: quit", what);
        const int answer = MessageBoxA(NULL, message, TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
        return answer == IDYES ? ASSET_FOLDER : answer == IDNO ? ASSET_FILE : ASSET_QUIT;
    }
    snprintf(message, sizeof(message),
             "Before the first start this game needs %s.\n\nPress OK to choose it.", what);
    return MessageBoxA(NULL, message, TITLE, MB_OKCANCEL | MB_ICONQUESTION) == IDOK
               ? ASSET_FILE : ASSET_QUIT;
}

bool UiPickFile(char *path, size_t size)
{
    OPENFILENAMEA dialog = {0};
    path[0] = '\0';
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFilter = "Zip files and CD images\0*.zip;*.img;*.iso;*.cue\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = (DWORD)size;
    // Keep the working directory.
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameA(&dialog) != 0;
}

bool UiPickFolder(char *path, size_t size)
{
    BROWSEINFOA browse = {0};
    browse.lpszTitle = "Choose the game folder";
    browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    CoInitialize(NULL);
    PIDLIST_ABSOLUTE item = SHBrowseForFolderA(&browse);
    char chosen[MAX_PATH];
    const bool ok = item && SHGetPathFromIDListA(item, chosen)
                    && snprintf(path, size, "%s", chosen) < (int)size;
    CoTaskMemFree(item);
    CoUninitialize();
    return ok;
}

// A plain notice. It is drawn once, as installing does not process messages.
void UiBusy(bool busy)
{
    static HWND window;
    if (busy && !window) {
        window = CreateWindowExA(WS_EX_TOPMOST, "STATIC",
                                 "\nPreparing the game. This takes a minute...",
                                 WS_POPUP | WS_BORDER | WS_VISIBLE | SS_CENTER,
                                 (GetSystemMetrics(SM_CXSCREEN) - 360) / 2,
                                 (GetSystemMetrics(SM_CYSCREEN) - 70) / 2, 360, 70,
                                 NULL, NULL, NULL, NULL);
        if (window) UpdateWindow(window);
    } else if (!busy && window) {
        DestroyWindow(window);
        window = NULL;
    }
}

// curl.exe is part of Windows 10 1803 and later; its window shows the progress.
bool UiDownload(const char *url, const char *path)
{
    char quotedUrl[ASSET_PATH + 2], quotedPath[ASSET_PATH + 2];
    snprintf(quotedUrl, sizeof(quotedUrl), "\"%s\"", url);
    snprintf(quotedPath, sizeof(quotedPath), "\"%s\"", path);
    return _spawnlp(_P_WAIT, "curl.exe", "curl.exe", "-fL", "--retry", "2",
                    "-o", quotedPath, quotedUrl, NULL) == 0;
}

void UiError(const char *message)
{
    diagnosticsLog("ERROR", message);
    MessageBoxA(NULL, message, TITLE, MB_OK | MB_ICONERROR);
}
