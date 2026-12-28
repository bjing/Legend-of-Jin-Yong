/* Windows entry point. The 3DS one is main() in ../jymain.c. Logging and the
 * window code are shared with Linux (../linux/platform.c and video.c), so the
 * functions jymain.c and sdlfun.c call keep their Linux names. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "../linux/assets.h"
#include "jymain.h"
#include "diagnostics.h"

#ifdef JY_CLZR
#define SAVE_NAME L"canglong-zhuri"
#else
#define SAVE_NAME L"jinyong-legend"
#endif

#define PATH_LENGTH 1024

static char savePath[PATH_LENGTH];    // ends with '/'

const char *LinuxSavePath(void)
{
    return savePath;
}

// list.h declares this but list.c never defines it. Only unused functions call
// it, which the other builds discard at link time; the Windows linker does not.
int list_empty(struct list_head *head)
{
    return head->next == head;
}

// The program's directory holds its scripts, and may hold an asset pack.
static bool EnterDataDirectory(const char *argument)
{
    wchar_t path[PATH_LENGTH];
    DWORD length = GetModuleFileNameW(NULL, path, PATH_LENGTH);
    if (length == 0 || length >= PATH_LENGTH) return false;
    wchar_t *slash = wcsrchr(path, L'\\');
    if (!slash) return false;
    slash[1] = L'\0';
    char app[PATH_LENGTH];
    if (!WideCharToMultiByte(CP_ACP, 0, path, -1, app, PATH_LENGTH, NULL, NULL))
        return false;
    return AssetsEnter(argument, savePath, app, app);
}

// Saves go in %APPDATA%. The C and Lua file functions take narrow strings in
// the active code page, which app.manifest sets to UTF-8.
static bool InitSavePath(void)
{
    wchar_t path[PATH_LENGTH];
    DWORD baseLength = GetEnvironmentVariableW(L"APPDATA", path, PATH_LENGTH);
    if (baseLength == 0 || baseLength >= PATH_LENGTH - 32) return false;
    wcscat(path, L"\\" SAVE_NAME);
    if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;

    // Older Windows ignores the manifest; refuse a path its code page would
    // garble. The UTF-8 code page rejects that check and never needs it.
    BOOL lossy = FALSE;
    int size = WideCharToMultiByte(CP_ACP, 0, path, -1, savePath, PATH_LENGTH - 1,
                                   NULL, GetACP() == CP_UTF8 ? NULL : &lossy);
    if (size == 0 || lossy) return false;
    strcat(savePath, "/");
    return true;
}

// A windowed program has no console, so keep the log with the saves.
static void OpenLog(void)
{
    char path[PATH_LENGTH + 16];
    snprintf(path, sizeof(path), "%slog.txt", savePath);
    if (freopen(path, "w", stderr)) setvbuf(stderr, NULL, _IONBF, 0);
}

static int Fail(const char *message)
{
    diagnosticsLog("ERROR", message);
    MessageBoxA(NULL, message, "Cannot start the game", MB_OK | MB_ICONERROR);
    return 1;
}

int main(int argc, char *argv[])
{
    if (!InitSavePath()) return Fail("Cannot create the save folder.");
    OpenLog();
    if (!EnterDataDirectory(argc > 1 ? argv[1] : NULL))
        return 1;    // setup was cancelled, or has already said what failed
    diagnosticsLog("BOOT", savePath);

    lua_State *L = lua_open();
    if (!L) return Fail("Cannot start Lua.");
    luaL_openlibs(L);
    Lua_Config(L, CONFIG_FILE);

    InitSDL();
    if (InitGame() != 0) {
        JY_Error("Cannot create game screen: %s", SDL_GetError());
        lua_close(L);
        ExitSDL();
        return Fail("Cannot create the game window. See log.txt in the save folder.");
    }
    LoadMB(HZMB_FILE);

    Lua_Main(L);

    lua_close(L);
    ExitGame();
    ExitSDL();
    return 0;
}
