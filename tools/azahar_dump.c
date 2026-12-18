// Minimal libretro frontend. No windowing, input, or audio device backend.
#include <dlfcn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *dir;
static int frame, format, written;
static FILE *audio;
static long samples;
static bool sound_seen, frame_seen;
// Environment commands from the libretro v1 ABI. No GPU context is offered.
enum {
  GET_CAN_DUPE = 3,
  GET_SYSTEM_DIRECTORY = 9,
  SET_PIXEL_FORMAT = 10,
  GET_VARIABLE = 15,
  GET_VARIABLE_UPDATE = 17,
  GET_LOG_INTERFACE = 27,
  GET_SAVE_DIRECTORY = 31
};
static void logger(int level, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
}
struct var {
  const char *key, *value;
};
static bool env(unsigned cmd, void *data) {
  struct var *v = data;
  switch (cmd) {
  case GET_CAN_DUPE:
    *(bool *)data = true;
    return true;
  case GET_SYSTEM_DIRECTORY:
  case GET_SAVE_DIRECTORY:
    *(char **)data = dir;
    return true;
  case SET_PIXEL_FORMAT:
    format = *(int *)data;
    return format == 1;
  case GET_VARIABLE:
    if (!strcmp(v->key, "citra_graphics_api"))
      v->value = "Software";
    else if (!strcmp(v->key, "citra_use_libretro_save_path"))
      v->value = "enabled";
    else if (!strcmp(v->key, "citra_use_virtual_sd"))
      v->value = "enabled";
    else if (!strcmp(v->key, "citra_use_cpu_jit"))
      v->value = "enabled";
    else
      return false;
    return true;
  case GET_VARIABLE_UPDATE:
    *(bool *)data = false;
    return true;
  case GET_LOG_INTERFACE:
    *(void (**)(int, const char *, ...))data = logger;
    return true;
  default:
    return false;
  }
}
static void video(const void *data, unsigned w, unsigned h, size_t pitch) {
  // 60 Hz core, 30 fps recording. A null buffer repeats the previous frame.
  static uint32_t pixels[480][400];
  if (format != 1 || w != 400 || h != 480 || data == (void *)-1)
    _Exit(4);
  if (data) {
    if (pitch < 1600)
      _Exit(4);
    if (pitch == 1600)
      memcpy(pixels, data, sizeof pixels);
    else
      for (int y = 0; y < 480; y++)
        memcpy(pixels[y], (const char *)data + y * pitch, 1600);
  }
  if (!frame_seen) {
    for (int y = 0; y < 240; y += 5)
      if (pixels[y][200] & 0xffffff) {
        frame_seen = true;
        break;
      }
  }
  // The core advertises 60 Hz but the 3DS clock differs slightly. Anchor
  // the recording to the audio sample counter, even on very long routes.
  while ((int64_t)written * 32728 < (int64_t)samples * 30) {
    if (fwrite(pixels, sizeof pixels, 1, stdout) != 1)
      _Exit(5);
    written++;
  }
  frame++;
}
static size_t batch(const int16_t *s, size_t n) {
  if (!sound_seen)
    for (size_t i = 0; i < n * 2; i++)
      if (abs(s[i]) > 8) {
        sound_seen = true;
        break;
      }
  if (fwrite(s, 4, n, audio) != n)
    _Exit(8);
  samples += n;
  return n;
}
static void sample(int16_t l, int16_t r) {
  int16_t buf[] = {l, r};
  batch(buf, 1);
}
static void poll(void) {}
static int16_t input(unsigned a, unsigned b, unsigned c, unsigned d) {
  return 0;
}
struct game {
  const char *path;
  void *data;
  size_t size;
  const char *meta;
};
struct av {
  unsigned w, h, mw, mh;
  float ratio;
  double fps, rate;
};
static void *symbol(void *core, const char *name) {
  void *fn = dlsym(core, name);
  if (!fn) {
    fprintf(stderr, "Missing libretro symbol %s\n", name);
    _Exit(2);
  }
  return fn;
}
#define SET(name, fn)                                                          \
  ((void (*)(__typeof__(&fn)))symbol(core, "retro_set_" #name))(fn)
int main(int argc, char **argv) {
  if (argc != 3)
    return 1;
  dir = getcwd(NULL, 0);
  audio = fopen("audio.pcm", "wb");
  if (!dir || !audio)
    return 1;
  void *core = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
  if (!core) {
    fprintf(stderr, "%s\n", dlerror());
    return 2;
  }
  SET(environment, env);
  SET(video_refresh, video);
  SET(audio_sample, sample);
  SET(audio_sample_batch, batch);
  SET(input_poll, poll);
  SET(input_state, input);
  ((void (*)(void))symbol(core, "retro_init"))();
  struct game g = {argv[2]};
  if (!((bool (*)(struct game *))symbol(core, "retro_load_game"))(&g))
    return 3;
  struct av av;
  ((void (*)(struct av *))symbol(core, "retro_get_system_av_info"))(&av);
  fprintf(stderr, "av %u %u %f %f\n", av.w, av.h, av.fps, av.rate);
  void (*run)(void) = symbol(core, "retro_run");
  if (av.fps != 60 || av.rate != 32728)
    _Exit(6);
  // Use the producing frame number, independent of wall time and CPU
  // contention.
  FILE *game = NULL, *events = fopen("events.tsv", "w");
  if (!events)
    _Exit(7);
  char line[2048];
  while (access("stop", F_OK) != 0) {
    run();
    if (!game && frame % 30 == 0)
      game = fopen("Library/Application "
                   "Support/Azahar/sdmc/3ds/jinyong-legend/logs/game.log",
                   "r");
    if (game) {
      clearerr(game);
      while (fgets(line, sizeof line, game)) {
        char *p = strstr(line, "[DEBUG] walk ");
        if (p)
          fprintf(events, "%.3f\t%s", written / 30., p + 13);
      }
      if (frame % 60 == 0)
        fflush(events);
    }
  }
  fprintf(stderr, "frames=%d samples=%ld\n", frame, samples);
  int failed = fclose(events) | fclose(audio) | fclose(stdout);
  if (!written || !sound_seen || !frame_seen) {
    fprintf(stderr, "No usable audio or video received\n");
    failed = 1;
  }
  ((void (*)(void))symbol(core, "retro_unload_game"))();
  ((void (*)(void))symbol(core, "retro_deinit"))();
  _Exit(failed ? 8 : 0);
}
