/* The DOS game's music is XMI: MIDI events where a note carries its own length,
 * timed at a fixed 120 ticks a second (tempo events do not change that). */
#include <stdlib.h>
#include <string.h>

#define TSF_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "../../third_party/tsf.h"
#pragma GCC diagnostic pop

#include "dos.h"

#define RATE 22050
#define TICK 120
#define MAX_NOTES 128
#define DRUMS 9

typedef struct { uint32_t end; uint8_t channel, key; bool on; } Note;

typedef struct {
    tsf *synth;
    FILE *out;
    uint32_t tick, samples;
    Note notes[MAX_NOTES];
} Player;

static bool Render(Player *player, uint32_t until)
{
    short buffer[512];
    const uint32_t end = (uint32_t)((uint64_t)until * RATE / TICK);
    while (player->samples < end) {
        uint32_t count = end - player->samples;
        if (count > 512) count = 512;
        tsf_render_short(player->synth, buffer, (int)count, 0);
        if (fwrite(buffer, 2, count, player->out) != count) return false;
        player->samples += count;
    }
    return true;
}

// Advance to a time, stopping the notes that end on the way.
static bool Advance(Player *player, uint32_t tick)
{
    for (;;) {
        Note *next = NULL;
        for (int i = 0; i < MAX_NOTES; ++i) {
            Note *note = &player->notes[i];
            if (note->on && note->end <= tick && (!next || note->end < next->end)) next = note;
        }
        if (!next) break;
        if (!Render(player, next->end)) return false;
        tsf_channel_note_off(player->synth, next->channel, next->key);
        next->on = false;
    }
    player->tick = tick;
    return Render(player, tick);
}

static uint32_t Length(const uint8_t **p, const uint8_t *end)
{
    uint32_t value = 0;
    while (*p < end) {
        const uint8_t byte = *(*p)++;
        value = value << 7 | (byte & 0x7f);
        if (!(byte & 0x80)) break;
    }
    return value;
}

static bool Play(Player *player, const uint8_t *p, const uint8_t *end)
{
    while (p < end) {
        // Bytes below 0x80 are a delay.
        uint32_t delay = 0;
        while (p < end && *p < 0x80) delay += *p++;
        if (!Advance(player, player->tick + delay)) return false;
        if (p >= end) break;
        const uint8_t status = *p++, channel = status & 0x0f;
        if (status == 0xff) {
            if (p >= end) break;
            const uint8_t type = *p++;
            const uint32_t length = Length(&p, end);
            if (type == 0x2f) break;
            p += length;
        } else if (status >= 0xf0) {
            p += Length(&p, end);
        } else if ((status & 0xf0) == 0xc0) {
            if (p >= end) break;
            tsf_channel_set_presetnumber(player->synth, channel, *p++, channel == DRUMS);
        } else if ((status & 0xf0) == 0xd0) {
            ++p;
        } else {
            if (end - p < 2) break;
            const uint8_t first = p[0] & 0x7f, second = p[1] & 0x7f;
            p += 2;
            if ((status & 0xf0) == 0x90) {
                const uint32_t length = Length(&p, end);
                for (int i = 0; i < MAX_NOTES; ++i) {
                    Note *note = &player->notes[i];
                    if (note->on) continue;
                    *note = (Note){player->tick + length, channel, first, true};
                    tsf_channel_note_on(player->synth, channel, first, second / 127.0f);
                    break;
                }
            } else if ((status & 0xf0) == 0xb0) {
                tsf_channel_midi_control(player->synth, channel, first, second);
            } else if ((status & 0xf0) == 0xe0) {
                tsf_channel_set_pitchwheel(player->synth, channel, first | second << 7);
            }
        }
    }
    // Let the last notes finish.
    uint32_t last = player->tick;
    for (int i = 0; i < MAX_NOTES; ++i)
        if (player->notes[i].on && player->notes[i].end > last) last = player->notes[i].end;
    return Advance(player, last);
}

static void Put(uint8_t *out, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) out[i] = (uint8_t)(value >> (8 * i));
}

static bool WriteHeader(FILE *out, uint32_t samples)
{
    uint8_t header[44];
    memcpy(header, "RIFF....WAVEfmt ", 16);
    Put(header + 4, 36 + samples * 2, 4);
    Put(header + 16, 16, 4);
    Put(header + 20, 1, 2);             // PCM
    Put(header + 22, 1, 2);             // mono
    Put(header + 24, RATE, 4);
    Put(header + 28, RATE * 2, 4);
    Put(header + 32, 2, 2);
    Put(header + 34, 16, 2);
    memcpy(header + 36, "data", 4);
    Put(header + 40, samples * 2, 4);
    return fseek(out, 0, SEEK_SET) == 0 && fwrite(header, 1, sizeof(header), out) == sizeof(header);
}

bool XmiToWav(const uint8_t *xmi, size_t size, const char *soundfont, const char *path)
{
    // The events of the first song are in the first EVNT chunk.
    size_t at = 0;
    while (at + 8 <= size && memcmp(xmi + at, "EVNT", 4) != 0) ++at;
    if (at + 8 > size) return false;
    size_t length = (size_t)xmi[at + 4] << 24 | (size_t)xmi[at + 5] << 16
                    | (size_t)xmi[at + 6] << 8 | xmi[at + 7];
    if (length > size - at - 8) length = size - at - 8;

    Player player = {0};
    player.synth = tsf_load_filename(soundfont);
    if (!player.synth) return false;
    tsf_set_output(player.synth, TSF_MONO, RATE, -6.0f);
    tsf_channel_set_presetnumber(player.synth, DRUMS, 0, 1);
    player.out = fopen(path, "wb");
    bool ok = player.out && WriteHeader(player.out, 0)
              && Play(&player, xmi + at + 8, xmi + at + 8 + length)
              && WriteHeader(player.out, player.samples);
    if (player.out && fclose(player.out) != 0) ok = false;
    tsf_close(player.synth);
    return ok;
}
