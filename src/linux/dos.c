/* Turns the DOS game's files into the data this engine reads, following
 * code/setup/dos-recipe.txt (see tools/make_dos_recipe.py). */
#include <ctype.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <minizip/unzip.h>
#include <zlib.h>
#ifdef _WIN32
#include <direct.h>
#define MakeDirectory(path) _mkdir(path)
#else
#define MakeDirectory(path) mkdir(path, 0777)
#endif

#include "assets.h"
#include "dos.h"
#include "jymain.h"

#define MARKER_FILE "talk.grp"      // a file every copy of the game has
#define FILE_LIMIT (32 * 1024 * 1024)
#define CACHE_SIZE 512
#define NAME_LENGTH 64
#define DISC_FILES 2048

// The CD release pads mmap.idx to hundreds of megabytes, with the real index at
// the end. Only that much of it is read; the recipe's checksum confirms it.
#define PADDED_FILE "mmap.idx"
#define PADDED_SIZE 34924

typedef struct { uint8_t *data; size_t size; } Buffer;
typedef struct { char name[NAME_LENGTH]; uint32_t sector, size; } Entry;

typedef struct {
    char folder[ASSET_PATH];        // the folder holding the game, or
    unzFile zip;                    // the zip,
    char prefix[512];               // and the game's folder inside it,
    FILE *disc;                     // or the CD image,
    long sectorSize, dataOffset;    // its layout
    Entry *entries;                 // and the files of the game's folder on it
    int entryCount;
    struct { char name[NAME_LENGTH]; Buffer file; } cache[CACHE_SIZE];
    int count;
} Source;

static char problem[256];

static uint32_t Get32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static const char *Fail(const char *what, const char *name)
{
    snprintf(problem, sizeof(problem), "%s: %s", what, name);
    return problem;
}

static bool Same(const char *a, const char *b)
{
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) ++a, ++b;
    return !*a && !*b;
}

// DOS names are case-insensitive. Sets path to folder/entry if there is one.
static bool FindEntry(const char *folder, const char *name, char *path)
{
    DIR *directory = opendir(folder);
    if (!directory) return false;
    struct dirent *entry;
    bool found = false;
    while (!found && (entry = readdir(directory)) != NULL)
        found = Same(entry->d_name, name)
                && snprintf(path, ASSET_PATH, "%s/%s", folder, entry->d_name) < ASSET_PATH;
    closedir(directory);
    return found;
}

// The game is in the folder itself or one below, such as LEGEND.
static bool FindGame(const char *folder, char *game)
{
    char path[ASSET_PATH];
    if (FindEntry(folder, MARKER_FILE, path))
        return snprintf(game, ASSET_PATH, "%s", folder) < ASSET_PATH;
    DIR *directory = opendir(folder);
    if (!directory) return false;
    struct dirent *entry;
    bool found = false;
    while (!found && (entry = readdir(directory)) != NULL) {
        char child[ASSET_PATH];
        if (entry->d_name[0] == '.') continue;
        if (snprintf(child, sizeof(child), "%s/%s", folder, entry->d_name) >= ASSET_PATH) continue;
        found = FindEntry(child, MARKER_FILE, path);
        if (found) memcpy(game, child, sizeof(child));
    }
    closedir(directory);
    return found;
}

bool DosFound(const char *folder)
{
    char game[ASSET_PATH];
    return FindGame(folder, game);
}

// CD images hold an ISO 9660 file system, either as plain 2048-byte sectors or
// as raw 2352-byte ones with the data part way into each.
static bool ReadSector(Source *source, uint32_t sector, uint8_t *out)
{
    const long long at = (long long)sector * source->sectorSize + source->dataOffset;
    return at >= 0 && at <= 0x7fffffffLL - 2048
           && fseek(source->disc, (long)at, SEEK_SET) == 0
           && fread(out, 1, 2048, source->disc) == 2048;
}

static bool ReadExtent(Source *source, uint32_t sector, size_t skip, uint8_t *out, size_t size)
{
    uint8_t block[2048];
    sector += (uint32_t)(skip / 2048);
    skip %= 2048;
    while (size) {
        if (!ReadSector(source, sector++, block)) return false;
        const size_t length = size < 2048 - skip ? size : 2048 - skip;
        memcpy(out, block + skip, length);
        out += length;
        size -= length;
        skip = 0;
    }
    return true;
}

// Collect the files of the folder that holds the game, looking a few deep.
static bool FindOnDisc(Source *source, uint32_t sector, uint32_t size, int depth)
{
    if (size > 1024 * 1024) return false;
    uint8_t *directory = malloc(size + 1);
    bool found = false;
    if (!directory || !ReadExtent(source, sector, 0, directory, size)) {
        free(directory);
        return false;
    }
    for (int pass = 0; !found && pass < 2; ++pass) {
        // Files first, then the folders below.
        source->entryCount = 0;
        for (size_t at = 0; !found && at < size;) {
            const uint8_t *record = directory + at;
            const size_t length = record[0];
            // A record does not cross a sector; zeros fill the rest.
            if (!length) {
                at = (at / 2048 + 1) * 2048;
                continue;
            }
            if (length < 34 || at + length > size || 33u + record[32] > length) break;
            at += length;
            const uint32_t start = Get32(record + 2), bytes = Get32(record + 10);
            const uint8_t *name = record + 33;
            size_t nameLength = record[32];
            if (nameLength == 1 && name[0] <= 1) continue;     // "." and ".."
            if (record[25] & 2) {
                if (pass == 1 && depth < 3) found = FindOnDisc(source, start, bytes, depth + 1);
                continue;
            }
            if (pass == 1) continue;
            const uint8_t *version = memchr(name, ';', nameLength);
            if (version) nameLength = (size_t)(version - name);
            if (nameLength && name[nameLength - 1] == '.') --nameLength;
            if (nameLength >= NAME_LENGTH || source->entryCount == DISC_FILES) continue;
            Entry *entry = &source->entries[source->entryCount++];
            memcpy(entry->name, name, nameLength);
            entry->name[nameLength] = '\0';
            entry->sector = start;
            entry->size = bytes;
        }
        for (int i = 0; pass == 0 && i < source->entryCount; ++i)
            if (Same(source->entries[i].name, MARKER_FILE)) found = true;
    }
    free(directory);
    return found;
}

// A .cue file names the image next to it.
static bool CueImage(const char *cue, char *image)
{
    FILE *file = fopen(cue, "rb");
    if (!file) return false;
    char line[512], name[256] = "";
    while (!name[0] && fgets(line, sizeof(line), file)) {
        const char *quote = strstr(line, "FILE \"");
        if (quote) sscanf(quote + 6, "%255[^\"]", name);
    }
    fclose(file);
    char folder[ASSET_PATH];
    if (!name[0] || snprintf(folder, sizeof(folder), "%s", cue) >= ASSET_PATH) return false;
    char *slash = strrchr(folder, '/');
#ifdef _WIN32
    char *backslash = strrchr(folder, '\\');
    if (backslash > slash) slash = backslash;
#endif
    if (slash) *slash = '\0';
    return FindEntry(slash ? folder : ".", name, image);
}

// NULL if path was opened as a CD image holding the game, "" if it is not an
// image at all.
static const char *OpenDisc(Source *source, const char *path)
{
    char image[ASSET_PATH];
    const size_t length = strlen(path);
    if (length > 4 && Same(path + length - 4, ".cue")) {
        if (!CueImage(path, image)) return "Cannot find the image that .cue file names.";
        path = image;
    }
    source->disc = fopen(path, "rb");
    if (!source->disc) return "";
    static const long layouts[][2] = {{2048, 0}, {2352, 16}, {2352, 24}};
    for (int i = 0; i < 3; ++i) {
        uint8_t volume[2048];
        source->sectorSize = layouts[i][0];
        source->dataOffset = layouts[i][1];
        if (!ReadSector(source, 16, volume) || memcmp(volume, "\001CD001", 6) != 0) continue;
        source->entries = malloc(DISC_FILES * sizeof(Entry));
        // The record of the root folder is at byte 156.
        return source->entries && FindOnDisc(source, Get32(volume + 158), Get32(volume + 166), 0)
                   ? NULL : "That CD image does not hold the DOS game.";
    }
    fclose(source->disc);
    source->disc = NULL;
    return "";
}

static const char *Open(Source *source, const char *path)
{
    struct stat info;
    if (stat(path, &info) == 0 && S_ISDIR(info.st_mode)) {
        return FindGame(path, source->folder) ? NULL
               : "That folder does not hold the DOS game.";
    }
    const char *disc = OpenDisc(source, path);
    if (!disc || disc[0]) return disc;
    source->zip = unzOpen(path);
    if (!source->zip) return "That file is not a readable zip or CD image.";
    for (int status = unzGoToFirstFile(source->zip); status == UNZ_OK;
         status = unzGoToNextFile(source->zip)) {
        char name[sizeof(source->prefix)];
        // Old minizip releases require somewhere to put the details.
        unz_file_info info;
        if (unzGetCurrentFileInfo(source->zip, &info, name, sizeof(name), NULL, 0, NULL, 0)
            != UNZ_OK) break;
        name[sizeof(name) - 1] = '\0';
        char *base = strrchr(name, '/');
        base = base ? base + 1 : name;
        if (Same(base, MARKER_FILE)) {
            *base = '\0';
            memcpy(source->prefix, name, strlen(name) + 1);
            return NULL;
        }
    }
    return "That zip does not hold the DOS game.";
}

// Bytes to leave out at the start of a file, and how many then remain.
static size_t Padding(const char *name, size_t *size)
{
    if (!name || *size <= PADDED_SIZE || !Same(name, PADDED_FILE)) return 0;
    const size_t skip = *size - PADDED_SIZE;
    *size = PADDED_SIZE;
    return skip;
}

// name is that of a game file, or NULL for one of our own.
static bool ReadWhole(const char *path, const char *name, Buffer *buffer)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    long end = -1;
    if (fseek(file, 0, SEEK_END) == 0) end = ftell(file);
    size_t size = end < 0 ? 0 : (size_t)end;
    const size_t skip = Padding(name, &size);
    bool ok = end >= 0 && size <= FILE_LIMIT && fseek(file, (long)skip, SEEK_SET) == 0;
    if (ok) {
        buffer->data = malloc(size + 1);
        ok = buffer->data && fread(buffer->data, 1, size, file) == size;
        buffer->size = size;
    }
    fclose(file);
    return ok;
}

static bool ReadZipped(Source *source, const char *name, Buffer *buffer)
{
    char full[sizeof(source->prefix) + NAME_LENGTH];
    snprintf(full, sizeof(full), "%s%s", source->prefix, name);
    unz_file_info info;
    // 2: ignore case.
    if (unzLocateFile(source->zip, full, 2) != UNZ_OK
        || unzGetCurrentFileInfo(source->zip, &info, NULL, 0, NULL, 0, NULL, 0) != UNZ_OK)
        return false;
    size_t size = info.uncompressed_size;
    size_t skip = Padding(name, &size);
    if (size > FILE_LIMIT || unzOpenCurrentFile(source->zip) != UNZ_OK) return false;
    buffer->size = size;
    buffer->data = malloc(size + 1);
    bool ok = buffer->data != NULL;
    // A zip can only be read from the start, so read past the padding.
    while (ok && skip) {
        char discard[65536];
        const unsigned length = skip < sizeof(discard) ? (unsigned)skip : sizeof(discard);
        ok = unzReadCurrentFile(source->zip, discard, length) == (int)length;
        skip -= length;
    }
    ok = ok && unzReadCurrentFile(source->zip, buffer->data, (unsigned)size) == (int)size;
    return unzCloseCurrentFile(source->zip) == UNZ_OK && ok;
}

static bool ReadFromDisc(Source *source, const char *name, Buffer *buffer)
{
    for (int i = 0; i < source->entryCount; ++i) {
        const Entry *entry = &source->entries[i];
        if (!Same(entry->name, name)) continue;
        size_t size = entry->size;
        const size_t skip = Padding(name, &size);
        if (size > FILE_LIMIT || !(buffer->data = malloc(size + 1))) return false;
        buffer->size = size;
        return ReadExtent(source, entry->sector, skip, buffer->data, size);
    }
    return false;
}

// A file of the DOS game, kept until the import ends. NULL if unreadable.
static const Buffer *Load(Source *source, const char *name)
{
    for (int i = 0; i < source->count; ++i)
        if (!strcmp(source->cache[i].name, name)) return &source->cache[i].file;
    if (source->count == CACHE_SIZE || strlen(name) >= NAME_LENGTH) return NULL;
    Buffer *file = &source->cache[source->count].file;
    char path[ASSET_PATH];
    const bool ok = source->disc ? ReadFromDisc(source, name, file)
                    : source->zip ? ReadZipped(source, name, file)
                    : FindEntry(source->folder, name, path) && ReadWhole(path, name, file);
    if (!ok) {
        free(file->data);
        file->data = NULL;
        return NULL;
    }
    strcpy(source->cache[source->count++].name, name);
    return file;
}

// Record number of a .grp file, located by its .idx of end offsets. The DOS
// game calls the index of smp007 sdx007, and of wmp000 wdx000.
static bool Record(Source *source, const char *name, unsigned number, Buffer *record)
{
    char index[NAME_LENGTH];
    if (strlen(name) >= NAME_LENGTH) return false;
    strcpy(index, name);
    char *dot = strstr(index, ".grp");
    if (dot) strcpy(dot, ".idx");
    else if (strlen(index) > 2) memcpy(index + 1, "dx", 2);
    const Buffer *ends = Load(source, index), *data = Load(source, name);
    if (!ends || !data || number >= ends->size / 4) return false;
    const size_t start = number ? Get32(ends->data + 4 * (number - 1)) : 0;
    size_t end = Get32(ends->data + 4 * number);
    // The DOS game writes 0 for the end of a bank's last record.
    if (!end && number + 1 == ends->size / 4) end = data->size;
    if (start > end || end > data->size) return false;
    record->data = data->data + start;
    record->size = end - start;
    return true;
}

static bool Save(const char *target, const char *name, const void *data, size_t size)
{
    char path[ASSET_PATH];
    if (snprintf(path, sizeof(path), "%s/%s", target, name) >= ASSET_PATH) return false;
    FILE *file = fopen(path, "wb");
    if (!file) return false;
    bool ok = fwrite(data, 1, size, file) == size;
    return fclose(file) == 0 && ok;
}

static int Hex(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

// Write hex digits into out; returns the number of bytes, or -1 if they do not fit.
static long Decode(const char *hex, uint8_t *out, size_t room)
{
    size_t count = 0;
    for (; Hex(hex[0]) >= 0 && Hex(hex[1]) >= 0; hex += 2) {
        if (count == room) return -1;
        out[count++] = (uint8_t)(Hex(hex[0]) << 4 | Hex(hex[1]));
    }
    return (long)count;
}

// Apply " offset hex offset hex ..." to a block.
static bool Patch(const char *text, uint8_t *data, size_t size)
{
    char *end;
    for (;;) {
        const unsigned long offset = strtoul(text, &end, 10);
        if (end == text) return true;
        if (*end != ' ' || offset > size || Decode(end + 1, data + offset, size - offset) < 0)
            return false;
        text = end + 1 + strspn(end + 1, "0123456789abcdef");
    }
}

static char *NextLine(char **cursor)
{
    char *line = *cursor;
    if (!*line) return NULL;
    char *newline = strchr(line, '\n');
    if (newline) *newline = '\0';
    *cursor = newline ? newline + 1 : line + strlen(line);
    line[strcspn(line, "\r")] = '\0';
    return line;
}

// "F output source crc", followed by "b offset hex" changes.
static const char *CopyFile(Source *source, const char *target, const char *line, char **cursor)
{
    char output[NAME_LENGTH], input[NAME_LENGTH];
    unsigned long checksum;
    if (sscanf(line, "F %63s %63s %lx", output, input, &checksum) != 3)
        return "The setup recipe is damaged.";
    const Buffer *file = Load(source, input);
    if (!file) return Fail("A game file is missing or damaged", input);
    uint8_t *data = malloc(file->size + 1);
    if (!data) return "Out of memory.";
    memcpy(data, file->data, file->size);
    bool ok = true;
    while (ok && **cursor == 'b') ok = Patch(NextLine(cursor) + 2, data, file->size);
    const char *error = NULL;
    if (!ok || crc32(0, data, (uInt)file->size) != checksum)
        error = Fail("This version of the game is not supported; this file differs", input);
    else if (!Save(target, output, data, file->size))
        error = Fail("Could not write", output);
    free(data);
    return error;
}

// "G output crc count", followed by one line for each record of the new bank.
static const char *BuildBank(Source *source, const char *target, const char *line, char **cursor)
{
    char output[NAME_LENGTH], name[NAME_LENGTH + 8];
    unsigned long checksum;
    unsigned count;
    if (sscanf(line, "G %63s %lx %u", output, &checksum, &count) != 3 || count > 100000)
        return "The setup recipe is damaged.";
    uint8_t *data = NULL, *index = malloc(count * 4 + 1);
    size_t size = 0, room = 0;
    // Of the bank as the DOS game alone builds it.
    uLong built = crc32(0, NULL, 0);
    const char *error = index ? NULL : "Out of memory.";
    for (unsigned i = 0; !error && i < count; ++i) {
        const char *entry = NextLine(cursor);
        Buffer record = {NULL, 0};
        char file[NAME_LENGTH];
        unsigned number;
        int used = 0;
        if (!entry) {
            error = "The setup recipe is damaged.";
            break;
        }
        if (entry[0] == 'r' || entry[0] == 'p') {
            if (sscanf(entry + 1, " %63s %u%n", file, &number, &used) != 2
                || !Record(source, file, number, &record)) {
                error = Fail("A game picture is missing from", output);
                break;
            }
        }
        // "o name file number": a picture only our asset zip has, with a DOS
        // picture (or nothing, "-") to use without it.
        const Buffer *extra = NULL;
        if (entry[0] == 'o') {
            char own[NAME_LENGTH];
            if (sscanf(entry + 1, " %63s %63s %u", own, file, &number) != 3
                || (strcmp(file, "-") && !Record(source, file, number, &record))) {
                error = Fail("A game picture is missing from", output);
                break;
            }
            extra = Load(source, own);
        }
        const size_t length = extra ? extra->size : record.size;
        if (size + length > room) {
            room = (size + length) * 2 + 65536;
            uint8_t *larger = realloc(data, room);
            if (!larger) {
                error = "Out of memory.";
                break;
            }
            data = larger;
        }
        if (extra) {
            memcpy(data + size, extra->data, length);
        } else if (length) {
            memcpy(data + size, record.data, length);
            if (entry[0] == 'p' && !Patch(entry + 1 + used, data + size, length))
                error = "The setup recipe is damaged.";
        }
        const uint8_t *plain = extra ? record.data : data + size;
        const size_t plainLength = extra ? record.size : length;
        // zlib takes a null pointer to mean "start again".
        if (plainLength) built = crc32(built, plain, (uInt)plainLength);
        size += length;
        for (int byte = 0; byte < 4; ++byte)
            index[i * 4 + byte] = (uint8_t)(size >> (8 * byte));
    }
    if (!error && built != checksum)
        error = Fail("This version of the game is not supported; pictures differ in", output);
    if (!error) {
        snprintf(name, sizeof(name), "%s.grp", output);
        if (!Save(target, name, data, size)) error = Fail("Could not write", name);
        snprintf(name, sizeof(name), "%s.idx", output);
        if (!error && !Save(target, name, index, count * 4)) error = Fail("Could not write", name);
    }
    free(data);
    free(index);
    return error;
}

// Dialogue is Big5 with every bit flipped, one record a line, rows ending in
// zero bytes. The engine reads GBK lines with '*' between rows.
static const char *Dialogue(Source *source, const char *target, const char *code)
{
    char table[ASSET_PATH];
    snprintf(table, sizeof(table), "%s/hzmb.dat", code);
    if (LoadMB(table) != 0) return "Cannot read the character table.";
    const Buffer *ends = Load(source, "talk.idx");
    if (!ends) return Fail("A game file is missing", "talk.idx");
    const unsigned count = (unsigned)(ends->size / 4);
    uint8_t *text = NULL, *index = malloc(count * 4 + 1);
    size_t size = 0, room = 0;
    const char *error = index ? NULL : "Out of memory.";
    for (unsigned i = 0; !error && i < count; ++i) {
        Buffer record;
        char big5[2048], gbk[2048];
        if (!Record(source, "talk.grp", i, &record) || record.size >= sizeof(big5)) {
            error = Fail("Cannot read", "talk.grp");
            break;
        }
        size_t length = 0;
        for (size_t at = 0; at < record.size; ++at) {
            const uint8_t c = record.data[at] ^ 0xff;
            // 0xff flips to zero, which ends a row.
            if (c && c != 0xff) big5[length++] = (char)c;
        }
        big5[length] = '\0';
        JY_CharSet(big5, gbk, 0);
        length = strlen(gbk);
        if (size + length + 2 > room) {
            room = (size + length) * 2 + 65536;
            uint8_t *larger = realloc(text, room);
            if (!larger) {
                error = "Out of memory.";
                break;
            }
            text = larger;
        }
        memcpy(text + size, gbk, length);
        memcpy(text + size + length, "\r\n", 2);
        size += length + 2;
        for (int byte = 0; byte < 4; ++byte)
            index[i * 4 + byte] = (uint8_t)(size >> (8 * byte));
    }
    if (!error && (!Save(target, "script/oldtalk.grp", text, size)
                   || !Save(target, "script/oldtalk.idx", index, count * 4)))
        error = "Could not write the dialogue.";
    free(text);
    free(index);
    return error;
}

static void Put32(uint8_t *out, uint32_t value)
{
    for (int i = 0; i < 4; ++i) out[i] = (uint8_t)(value >> (8 * i));
}

// Place 320x200 pictures on a black 640x480 screen. The engine recognises the
// format by its contents, so the BMP keeps the .png name the scripts use.
static const char *Screen(const char *target, const char *name, const Buffer *palette,
                          const uint8_t *const pictures[], int count, int x, int y)
{
    enum { WIDTH = 640, HEIGHT = 480, HEADER = 54, SIZE = HEADER + WIDTH * HEIGHT * 3 };
    uint8_t *bmp = calloc(SIZE, 1);
    if (!bmp) return "Out of memory.";
    memcpy(bmp, "BM", 2);
    Put32(bmp + 2, SIZE);
    Put32(bmp + 10, HEADER);
    Put32(bmp + 14, 40);
    Put32(bmp + 18, WIDTH);
    Put32(bmp + 22, HEIGHT);
    bmp[26] = 1;
    bmp[28] = 24;
    for (int p = 0; p < count; ++p) {
        for (int row = 0; row < 200; ++row) {
            // BMP rows run from the bottom up, and pixels are blue first.
            uint8_t *out = bmp + HEADER + ((HEIGHT - 1 - (y + p * 200 + row)) * WIDTH + x) * 3;
            for (int column = 0; column < 320; ++column, out += 3) {
                const uint8_t *color = palette->data + pictures[p][row * 320 + column] * 3;
                for (int i = 0; i < 3; ++i) out[i] = (uint8_t)(color[2 - i] * 4);
            }
        }
    }
    const bool ok = Save(target, name, bmp, SIZE);
    free(bmp);
    return ok ? NULL : Fail("Could not write", name);
}

static const char *Screens(Source *source, const char *target, const char *line)
{
    unsigned top, bottom;
    if (sscanf(line, "E %u %u", &top, &bottom) != 2) return "The setup recipe is damaged.";
    const Buffer *title = Load(source, "title.big"), *dead = Load(source, "dead.big");
    const Buffer *colors = Load(source, "mmap.col"), *endColors = Load(source, "endcol.col");
    const Buffer *frames = Load(source, "kend.grp");
    if (!title || !dead || !colors || !endColors || !frames || title->size < 64000
        || dead->size < 64000 || colors->size < 768 || endColors->size < 768
        || top >= frames->size / 64000 || bottom >= frames->size / 64000)
        return "The title or ending pictures are missing.";
    const uint8_t *one[1] = {title->data};
    const char *error = Screen(target, "pic/title.png", colors, one, 1, 160, 140);
    one[0] = dead->data;
    if (!error) error = Screen(target, "pic/dead.png", colors, one, 1, 160, 140);
    const uint8_t *two[2] = {frames->data + top * 64000, frames->data + bottom * 64000};
    if (!error) error = Screen(target, "pic/end.png", endColors, two, 2, 160, 40);
    return error;
}

// Our asset zip brings SimSun. The DOS game itself only has bitmap fonts, which
// dosfont.c draws when they are installed.
static const char *Fonts(Source *source, const char *target)
{
    const Buffer *simsun = Load(source, "simsun.ttf");
    if (simsun)
        return Save(target, "font/simsun.ttf", simsun->data, simsun->size)
                   ? NULL : "Could not write the font.";
    static const char *const names[][2] = {
        {"font.c16", "font/dos.c16"}, {"font3.e16", "font/dos.e16"}};
    for (int i = 0; i < 2; ++i) {
        const Buffer *font = Load(source, names[i][0]);
        if (!font) return Fail("A game file is missing or damaged", names[i][0]);
        if (!Save(target, names[i][1], font->data, font->size)) return "Could not write the font.";
    }
    return NULL;
}

// Song n of the DOS game is gameNN.xmi, and the scripts play gameNN.wav.
static const char *Music(Source *source, const char *target, const char *code)
{
    char soundfont[ASSET_PATH];
    snprintf(soundfont, sizeof(soundfont), "%s/setup/soundfont.sf2", code);
    for (int song = 1; song <= 25; ++song) {
        char name[NAME_LENGTH], path[ASSET_PATH];
        snprintf(name, sizeof(name), "game%02d.xmi", song);
        // The scripts also play a 25th song, at the ending, which the DOS game
        // does not have. Our asset zip adds it as a WAV; without that the title
        // theme (17th) stands in.
        if (song == 25) {
            const Buffer *wav = Load(source, "game25.wav");
            if (wav) {
                if (!Save(target, "sound/game25.wav", wav->data, wav->size))
                    return "Could not write the music.";
                continue;
            }
        }
        const Buffer *xmi = Load(source, name);
        if (!xmi && song == 25) xmi = Load(source, "game17.xmi");
        if (!xmi) return Fail("A game file is missing or damaged", name);
        if (snprintf(path, sizeof(path), "%s/sound/game%02d.wav", target, song) >= ASSET_PATH
            || !XmiToWav(xmi->data, xmi->size, soundfont, path))
            return Fail("Could not convert the music", name);
    }
    return NULL;
}

const char *DosImport(const char *path, const char *target, const char *code)
{
    Source *source = calloc(1, sizeof(*source));
    if (!source) return "Out of memory.";
    char recipePath[ASSET_PATH];
    snprintf(recipePath, sizeof(recipePath), "%s/setup/dos-recipe.txt", code);
    Buffer recipe = {NULL, 0};
    const char *error = Open(source, path);
    if (!error && !ReadWhole(recipePath, NULL, &recipe)) error = "Cannot read the setup recipe.";

    static const char *const folders[] = {"data", "sound", "script", "pic", "font"};
    for (size_t i = 0; !error && i < sizeof(folders) / sizeof(folders[0]); ++i) {
        char folder[ASSET_PATH];
        snprintf(folder, sizeof(folder), "%s/%s", target, folders[i]);
        MakeDirectory(folder);
    }
    if (!error) {
        recipe.data[recipe.size] = '\0';
        char *cursor = (char *)recipe.data, *line;
        while (!error && (line = NextLine(&cursor)) != NULL) {
            if (line[0] == 'F') error = CopyFile(source, target, line, &cursor);
            else if (line[0] == 'G') error = BuildBank(source, target, line, &cursor);
            else if (line[0] == 'E') error = Screens(source, target, line);
            else error = "The setup recipe is damaged.";
        }
    }
    if (!error) error = Dialogue(source, target, code);
    if (!error) error = Music(source, target, code);
    if (!error) error = Fonts(source, target);

    for (int i = 0; i < source->count; ++i) free(source->cache[i].file.data);
    if (source->zip) unzClose(source->zip);
    if (source->disc) fclose(source->disc);
    free(source->entries);
    free(source);
    free(recipe.data);
    return error;
}
