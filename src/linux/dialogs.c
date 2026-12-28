/* First-run dialogs. They use zenity or kdialog, whichever the desktop has, and
 * curl or wget to download, so the program needs no toolkit or TLS library. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "assets.h"
#include "diagnostics.h"

// Start a program without a shell, so that paths need no quoting.
static pid_t Start(char *const arguments[], int output)
{
    const pid_t child = fork();
    if (child == 0) {
        if (output >= 0) dup2(output, STDOUT_FILENO);
        execvp(arguments[0], arguments);
        _exit(127);
    }
    return child;
}

// Exit status of a program, or 127 if it could not run. text gets its output.
static int Run(char *const arguments[], char *text, size_t size)
{
    int pipes[2] = {-1, -1};
    if (text && pipe(pipes) != 0) return 127;
    const pid_t child = Start(arguments, pipes[1]);
    if (text) {
        close(pipes[1]);
        size_t used = 0;
        ssize_t length;
        while ((length = read(pipes[0], text + used, size - 1 - used)) > 0)
            used += (size_t)length;
        text[used] = '\0';
        text[strcspn(text, "\n")] = '\0';
        close(pipes[0]);
    }
    int status;
    if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status)) return 127;
    return WEXITSTATUS(status);
}

static bool Has(const char *program)
{
    char *arguments[] = {"sh", "-c", "command -v \"$0\" >/dev/null", (char *)program, NULL};
    return Run(arguments, NULL, 0) == 0;
}

AssetChoice UiChooseSource(const char *what, bool canFolder, bool canDownload)
{
    char message[512];
    snprintf(message, sizeof(message), "Before the first start this game needs %s.", what);
    static const struct { const char *label; AssetChoice choice; } all[] = {
        {"Choose folder", ASSET_FOLDER}, {"Choose file", ASSET_FILE}, {"Download", ASSET_DOWNLOAD}};
    int count = 0;
    const char *labels[3];
    AssetChoice choices[3];
    for (int i = 0; i < 3; ++i) {
        if ((all[i].choice == ASSET_FOLDER && !canFolder)
            || (all[i].choice == ASSET_DOWNLOAD && !canDownload)) continue;
        labels[count] = all[i].label;
        choices[count++] = all[i].choice;
    }
    if (Has("zenity")) {
        char text[600], ok[64], extra[2][64], answer[64] = "";
        snprintf(text, sizeof(text), "--text=%s", message);
        snprintf(ok, sizeof(ok), "--ok-label=%s", labels[0]);
        char *arguments[10] = {"zenity", "--question", "--title=Game setup", "--no-wrap",
                               text, ok, "--cancel-label=Quit"};
        for (int i = 1; i < count; ++i) {
            snprintf(extra[i - 1], sizeof(extra[0]), "--extra-button=%s", labels[i]);
            arguments[6 + i] = extra[i - 1];
        }
        // An extra button prints its label and exits with status 1.
        if (Run(arguments, answer, sizeof(answer)) == 0) return choices[0];
        for (int i = 1; i < count; ++i)
            if (!strcmp(answer, labels[i])) return choices[i];
        return ASSET_QUIT;
    }
    if (Has("kdialog")) {
        // A menu prints the chosen key.
        char *arguments[12] = {"kdialog", "--title", "Game setup", "--menu", message};
        char keys[3][2], answer[64] = "";
        for (int i = 0; i < count; ++i) {
            snprintf(keys[i], sizeof(keys[i]), "%d", i);
            arguments[5 + 2 * i] = keys[i];
            arguments[6 + 2 * i] = (char *)labels[i];
        }
        if (Run(arguments, answer, sizeof(answer)) != 0 || !answer[0]) return ASSET_QUIT;
        const int chosen = atoi(answer);
        return chosen >= 0 && chosen < count ? choices[chosen] : ASSET_QUIT;
    }
    fprintf(stderr, "%s\nPut it next to the program and start it again.\n", message);
    return ASSET_QUIT;
}

bool UiPickFile(char *path, size_t size)
{
    char *zenity[] = {"zenity", "--file-selection", "--title=Choose the zip or CD image",
                      "--file-filter=Zip files and CD images | *.zip *.ZIP *.img *.IMG *.iso *.ISO *.cue *.CUE",
                      NULL};
    char *kdialog[] = {"kdialog", "--getopenfilename", ".", "*.zip *.ZIP *.img *.IMG *.iso *.ISO *.cue *.CUE", NULL};
    return Run(Has("zenity") ? zenity : kdialog, path, size) == 0 && path[0];
}

bool UiPickFolder(char *path, size_t size)
{
    char *zenity[] = {"zenity", "--file-selection", "--directory",
                      "--title=Choose the game folder", NULL};
    char *kdialog[] = {"kdialog", "--getexistingdirectory", ".", NULL};
    return Run(Has("zenity") ? zenity : kdialog, path, size) == 0 && path[0];
}

// A pulsing window, up until its process is stopped.
static pid_t busyWindow = -1;
static int busyPipe = -1;

static void Progress(const char *text)
{
    int pipes[2];
    char argument[128];
    if (busyWindow > 0 || !Has("zenity") || pipe(pipes) != 0) return;
    snprintf(argument, sizeof(argument), "--text=%s", text);
    busyWindow = fork();
    if (busyWindow == 0) {
        dup2(pipes[0], STDIN_FILENO);
        close(pipes[1]);
        execlp("zenity", "zenity", "--progress", "--pulsate", "--no-cancel",
               "--title=Game setup", argument, (char *)NULL);
        _exit(127);
    }
    close(pipes[0]);
    busyPipe = pipes[1];
}

static void EndProgress(void)
{
    if (busyWindow <= 0) return;
    close(busyPipe);
    kill(busyWindow, SIGTERM);
    waitpid(busyWindow, NULL, 0);
    busyWindow = -1;
}

void UiBusy(bool busy)
{
    if (busy) Progress("Preparing the game. This takes a minute...");
    else EndProgress();
}

bool UiDownload(const char *url, const char *path)
{
    char *curl[] = {"curl", "-fL", "--retry", "2", "-o", (char *)path, "--", (char *)url, NULL};
    char *wget[] = {"wget", "-O", (char *)path, "--", (char *)url, NULL};
    Progress("Downloading...");
    const bool ok = Run(Has("curl") ? curl : wget, NULL, 0) == 0;
    EndProgress();
    return ok;
}

void UiError(const char *message)
{
    diagnosticsLog("ERROR", message);
    char text[600];
    snprintf(text, sizeof(text), "--text=%s", message);
    char *zenity[] = {"zenity", "--error", "--title=Game setup", "--no-wrap", text, NULL};
    char *kdialog[] = {"kdialog", "--title", "Game setup", "--error", (char *)message, NULL};
    if (Has("zenity")) Run(zenity, NULL, 0);
    else if (Has("kdialog")) Run(kdialog, NULL, 0);
}
