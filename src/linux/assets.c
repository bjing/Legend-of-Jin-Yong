/* The program ships its own scripts in "code"; art, sound, maps and text come
 * from the player's copy of the DOS game, or for Canglong Zhuri from a zip (the
 * asset pack), given on first run. */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <minizip/unzip.h>
#ifdef _WIN32
#include <direct.h>
#define MakeDirectory(path) _mkdir(path)
#else
#define MakeDirectory(path) mkdir(path, 0777)
#endif

#include "assets.h"
#include "diagnostics.h"
#include "dos.h"

#define PACK_MARKER "asset-pack.txt"
#ifdef JY_CLZR
#define PACK_NAME "canglong-zhuri-assets.zip"
#define NEEDED "its asset pack (" PACK_NAME ")"
#define FROM_DOS false
// Raise together with FORMAT in linux/split.py when a pack stops being usable.
#define PACK_MARKER_TEXT "canglong-zhuri 1\n"
#else
#define PACK_NAME "jinyong-legend-dos.zip"
#define NEEDED "the original DOS game: its folder, a zip or a CD image"
#define FROM_DOS true
// Raise when installed data has to be built again.
#define PACK_MARKER_TEXT "jinyong-legend dos 4\n"
#endif

#ifndef ASSET_BASE_URL
#define ASSET_BASE_URL ""
#endif

static bool Join(char *out, const char *directory, const char *name)
{
    const size_t length = strlen(directory);
    const char *separator = length && strchr("/\\", directory[length - 1]) ? "" : "/";
    return snprintf(out, ASSET_PATH, "%s%s%s", directory, separator, name) < ASSET_PATH;
}

static bool Exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0;
}

static bool IsDirectory(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

static bool Installed(const char *data)
{
    char path[ASSET_PATH], text[64] = "";
    if (!Join(path, data, PACK_MARKER)) return false;
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    const size_t length = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    text[length] = '\0';
    return strcmp(text, PACK_MARKER_TEXT) == 0;
}

static void RemoveTree(const char *path)
{
    DIR *directory = opendir(path);
    if (!directory) {
        remove(path);
        return;
    }
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        char child[ASSET_PATH];
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        if (Join(child, path, entry->d_name)) RemoveTree(child);
    }
    closedir(directory);
    rmdir(path);
}

static bool CopyFileTo(const char *source, const char *target)
{
    FILE *in = fopen(source, "rb");
    if (!in) return false;
    FILE *out = fopen(target, "wb");
    bool ok = out != NULL;
    char buffer[65536];
    size_t length;
    while (ok && (length = fread(buffer, 1, sizeof(buffer), in)) > 0)
        ok = fwrite(buffer, 1, length, out) == length;
    ok = ok && !ferror(in);
    fclose(in);
    if (out && fclose(out) != 0) ok = false;
    return ok;
}

// Copy the program's scripts over the installed data, so that updating the
// program updates them without a new asset pack.
static bool CopyTree(const char *source, const char *target, const char *skip)
{
    DIR *directory = opendir(source);
    if (!directory) return false;
    bool ok = true;
    struct dirent *entry;
    while (ok && (entry = readdir(directory)) != NULL) {
        char from[ASSET_PATH], to[ASSET_PATH];
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        if (skip && !strcmp(entry->d_name, skip)) continue;
        ok = Join(from, source, entry->d_name) && Join(to, target, entry->d_name);
        if (!ok) break;
        if (IsDirectory(from)) {
            MakeDirectory(to);
            ok = CopyTree(from, to, NULL);
        } else {
            ok = CopyFileTo(from, to);
        }
    }
    closedir(directory);
    return ok;
}

#ifdef JY_CLZR
// Create the directories that lead to a file.
static void MakeParents(char *path)
{
    for (char *slash = path + 1; (slash = strchr(slash, '/')) != NULL; ++slash) {
        *slash = '\0';
        MakeDirectory(path);
        *slash = '/';
    }
}

// Refuse names that could write outside the target directory.
static bool SafeName(const char *name)
{
    if (name[0] == '\0' || name[0] == '/' || strchr(name, '\\') || strchr(name, ':'))
        return false;
    for (const char *part = name; part; part = strchr(part, '/')) {
        if (*part == '/') ++part;
        if (!strncmp(part, "..", 2) && (part[2] == '/' || part[2] == '\0')) return false;
    }
    return true;
}

static bool ExtractEntry(unzFile zip, const char *target)
{
    char name[512], path[ASSET_PATH];
    unz_file_info info;
    if (unzGetCurrentFileInfo(zip, &info, name, sizeof(name), NULL, 0, NULL, 0) != UNZ_OK
        || info.size_filename >= sizeof(name) || !SafeName(name) || !Join(path, target, name))
        return false;
    MakeParents(path);
    if (name[strlen(name) - 1] == '/') return true;
    if (unzOpenCurrentFile(zip) != UNZ_OK) return false;
    FILE *out = fopen(path, "wb");
    bool ok = out != NULL;
    char buffer[65536];
    int length = 0;
    while (ok && (length = unzReadCurrentFile(zip, buffer, sizeof(buffer))) > 0)
        ok = fwrite(buffer, 1, (size_t)length, out) == (size_t)length;
    if (out && fclose(out) != 0) ok = false;
    // Closing reports a checksum mismatch.
    return unzCloseCurrentFile(zip) == UNZ_OK && ok && length == 0;
}

static const char *Unpack(const char *pack, const char *target)
{
    unzFile zip = unzOpen(pack);
    if (!zip) return "That file is not a readable zip.";
    int status = unzGoToFirstFile(zip);
    bool ok = status == UNZ_OK;
    while (ok && status == UNZ_OK) {
        ok = ExtractEntry(zip, target);
        if (ok) status = unzGoToNextFile(zip);
    }
    unzClose(zip);
    if (!ok || status != UNZ_END_OF_LIST_OF_FILE)
        return "Could not unpack the zip. It may be damaged, or the disk full.";
    if (!Installed(target)) return "That zip is not the " PACK_NAME " this version needs.";
    return NULL;
}
#else
static const char *Convert(const char *source, const char *target, const char *code)
{
    const char *error = DosImport(source, target, code);
    if (error) return error;
    char marker[ASSET_PATH];
    FILE *file = Join(marker, target, PACK_MARKER) ? fopen(marker, "wb") : NULL;
    if (!file) return "Could not write the data folder.";
    const bool ok = fputs(PACK_MARKER_TEXT, file) >= 0;
    return fclose(file) == 0 && ok ? NULL : "Could not write the data folder.";
}
#endif

// Build beside the data directory and rename, so that an interrupted or wrong
// source never looks installed.
static const char *Install(const char *source, const char *data, const char *code)
{
    char temporary[ASSET_PATH];
    if (snprintf(temporary, sizeof(temporary), "%s.tmp", data) >= (int)sizeof(temporary))
        return "The data folder path is too long.";
    RemoveTree(temporary);
    MakeDirectory(temporary);
    UiBusy(true);
#ifdef JY_CLZR
    (void)code;
    const char *error = Unpack(source, temporary);
#else
    const char *error = Convert(source, temporary, code);
#endif
    UiBusy(false);
    if (!error) {
        RemoveTree(data);
        if (rename(temporary, data) != 0) error = "Could not save the game data.";
    }
    if (error) RemoveTree(temporary);
    return error;
}

static bool FirstRunSetup(const char *userDir, const char *packDir, const char *data,
                          const char *code)
{
    const char *base = getenv("JY_ASSET_URL");
    if (!base) base = ASSET_BASE_URL;

    // A zip placed next to the program, or a program placed in the game's
    // folder, needs no questions.
    char pack[ASSET_PATH];
    bool found = Join(pack, packDir, PACK_NAME) && Exists(pack);
    if (!found && FROM_DOS && DosFound(packDir))
        found = snprintf(pack, sizeof(pack), "%s", packDir) < (int)sizeof(pack);
    if (found) {
        const char *error = Install(pack, data, code);
        if (!error) return true;
        UiError(error);
    }

    for (;;) {
        const AssetChoice choice = UiChooseSource(NEEDED, FROM_DOS, base[0] != '\0');
        if (choice == ASSET_QUIT) return false;
        const char *error;
        if (choice == ASSET_FILE || choice == ASSET_FOLDER) {
            if (!(choice == ASSET_FILE ? UiPickFile : UiPickFolder)(pack, sizeof(pack))) continue;
            error = Install(pack, data, code);
        } else {
            char url[ASSET_PATH];
            if (Join(url, base, PACK_NAME) && Join(pack, userDir, PACK_NAME ".part")
                && UiDownload(url, pack))
                error = Install(pack, data, code);
            else
                error = "The download failed.";
            remove(pack);
        }
        if (!error) return true;
        diagnosticsLog("ERROR", error);
        UiError(error);
    }
}

bool AssetsEnter(const char *argument, const char *userDir, const char *appDir,
                 const char *packDir)
{
    if (argument) return chdir(argument) == 0;

    // A complete data directory next to the program, as a local build has.
    char bundled[ASSET_PATH], code[ASSET_PATH], data[ASSET_PATH];
    if (!Join(bundled, appDir, "data") || !Join(code, appDir, "code")
        || !Join(data, userDir, "data"))
        return false;
    if (IsDirectory(bundled)) return chdir(bundled) == 0;

    if (!Installed(data) && !FirstRunSetup(userDir, packDir, data, code)) return false;
    // "setup" is only used while installing.
    if (!CopyTree(code, data, "setup")) {
        UiError("Could not copy the game scripts into the data folder.");
        return false;
    }
    return chdir(data) == 0;
}
