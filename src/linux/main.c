/* Linux entry point. The 3DS one is main() in ../jymain.c. */
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "assets.h"
#include "jymain.h"
#include "diagnostics.h"

#ifdef JY_CLZR
#define SAVE_NAME "canglong-zhuri"
#else
#define SAVE_NAME "jinyong-legend"
#endif

static char savePath[PATH_MAX];    // ends with '/'

const char *LinuxSavePath(void)
{
    return savePath;
}

// Create a directory and any missing parents.
static bool MakeDirectories(const char *path)
{
    char partial[PATH_MAX];
    snprintf(partial, sizeof(partial), "%s", path);
    for (char *slash = partial + 1; (slash = strchr(slash, '/')) != NULL; ++slash) {
        *slash = '\0';
        if (mkdir(partial, 0777) < 0 && errno != EEXIST) return false;
        *slash = '/';
    }
    return true;
}

static bool InitSavePath(void)
{
    const char *base = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int length;
    if (base && base[0] == '/')
        length = snprintf(savePath, sizeof(savePath), "%s/" SAVE_NAME "/", base);
    else if (home && home[0] == '/')
        length = snprintf(savePath, sizeof(savePath), "%s/.local/share/" SAVE_NAME "/", home);
    else
        return false;
    return length < (int)sizeof(savePath) && MakeDirectories(savePath);
}

// Where the program is, and where to look for an asset pack beside it: next to
// the AppImage file, which is not where the running program is mounted.
static bool EnterDataDirectory(const char *argument)
{
    char app[PATH_MAX], packs[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", app, sizeof(app) - 1);
    if (length < 0) return false;
    app[length] = '\0';
    char *slash = strrchr(app, '/');
    if (!slash) return false;
    slash[1] = '\0';

    // An AppImage keeps the scripts in share, next to the usr/bin directory.
    char shared[PATH_MAX + 32];
    snprintf(shared, sizeof(shared), "%s../share/jinyong/", app);
    const char *image = getenv("APPIMAGE");
    snprintf(packs, sizeof(packs), "%s", image ? image : app);
    slash = strrchr(packs, '/');
    if (slash) slash[1] = '\0';
    return AssetsEnter(argument, savePath, access(shared, F_OK) == 0 ? shared : app, packs);
}

int main(int argc, char *argv[])
{
    if (!InitSavePath()) {
        JY_Error("Cannot create the save directory");
        return 1;
    }
    if (!EnterDataDirectory(argc > 1 ? argv[1] : NULL)) {
        diagnosticsLog("BOOT", "No game data; setup was cancelled or failed");
        return 1;
    }
    diagnosticsLog("BOOT", savePath);

    lua_State *L = lua_open();
    if (!L) return 1;
    luaL_openlibs(L);
    Lua_Config(L, CONFIG_FILE);

    InitSDL();
    if (InitGame() != 0) {
        JY_Error("Cannot create game screen: %s", SDL_GetError());
        lua_close(L);
        ExitSDL();
        return 1;
    }
    LoadMB(HZMB_FILE);

    Lua_Main(L);

    lua_close(L);
    ExitGame();
    ExitSDL();
    return 0;
}
