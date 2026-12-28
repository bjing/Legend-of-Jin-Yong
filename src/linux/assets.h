/* First-run installation of the game data, shared by Linux and Windows. The
 * original edition builds it from the DOS game (dos.c); Canglong Zhuri, which
 * the DOS game does not contain, unpacks an asset pack. */
#ifndef JY_ASSETS_H
#define JY_ASSETS_H

#include <stdbool.h>
#include <stddef.h>

#define ASSET_PATH 1024

/* Change the working directory to the game data, installing it first if needed.
 * argument: data directory from the command line, or NULL.
 * userDir: where the data is installed. appDir: the program's own directory.
 * packDir: where to look for a game or pack next to the program.
 * The directories end with a separator. */
bool AssetsEnter(const char *argument, const char *userDir, const char *appDir,
                 const char *packDir);

/* Implemented per platform. */
typedef enum { ASSET_QUIT, ASSET_DOWNLOAD, ASSET_FILE, ASSET_FOLDER } AssetChoice;
// what names the thing needed; canFolder also offers choosing a folder.
AssetChoice UiChooseSource(const char *what, bool canFolder, bool canDownload);
bool UiPickFile(char *path, size_t size);    // false if cancelled
bool UiPickFolder(char *path, size_t size);  // false if cancelled
void UiBusy(bool busy);                      // shown while installing
bool UiDownload(const char *url, const char *path);
void UiError(const char *message);

#endif
