/* Linux entry point. The 3DS one is main() in ../jymain.c. */
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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

// Game files are addressed relative to the data directory. It is the first
// argument, or "data" next to the executable.
static bool EnterDataDirectory(const char *argument)
{
    if (argument) return chdir(argument) == 0;

    char path[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (length < 0) return false;
    path[length] = '\0';
    char *slash = strrchr(path, '/');
    if (!slash) return false;
    *slash = '\0';
    return chdir(path) == 0 && chdir("data") == 0;
}

int main(int argc, char *argv[])
{
    if (!EnterDataDirectory(argc > 1 ? argv[1] : NULL)) {
        JY_Error("Cannot open the game data directory: %s", strerror(errno));
        return 1;
    }
    if (!InitSavePath()) {
        JY_Error("Cannot create the save directory");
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
