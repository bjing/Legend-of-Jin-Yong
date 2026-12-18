"""用实录的事件时间轴剪辑飞狐双线。镜头区间相对本期审片样本，重录时按事件校准。"""

import argparse
import json
import re
import subprocess as sp
from functools import lru_cache
from pathlib import Path

import cv2 as cv
import numpy as np
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser()
parser.add_argument("recordings", type=Path)
parser.add_argument("voice", type=Path)
parser.add_argument("out", type=Path)
parser.add_argument("--bv")
parser.add_argument("--index-only", action="store_true")
parser.add_argument("--preview", action="store_true")
args = parser.parse_args()
if args.bv and not re.fullmatch("BV[A-Za-z0-9]{10}", args.bv):
    parser.error("BV 号格式错误")
out = args.out
out.mkdir(exist_ok=True, parents=True)
lines = json.loads(Path(__file__).with_suffix(".json").read_text())
# 页眉、攻略重点、坐标、右栏提示、对应实录片段（秒）。
pages = [
    (
        "飞狐外传 × 雪山飞狐",
        "屋里没人？",
        "飞狐双线",
        "先找胡斐|再去有间客栈|决定正邪路线",
        [(169.25, 169.82), (145, 148), (265, 267), (387.6, 389.08), (460.52, 461.08)],
    ),
    (
        "先请胡斐同行",
        "胡斐居",
        "085 · 093",
        "对话邀请入队|留好闯王军刀|前往有间客栈",
        [(121, 124.55), (128.6, 135.3), (137.8, 140.83)],
    ),
    (
        "有间客栈的正邪选择",
        "有间客栈",
        "078 · 140",
        "先存档再交谈|选否   救苗人凤|选是   结盟对敌",
        [(139, 142.15), (142.45, 145), (152.6, 156.65), (156.81, 156.96)],
    ),
    (
        "拒绝合作，进门解围",
        "苗人凤居",
        "222 · 187",
        "胡斐必须在队|进门触发战斗|打听毒手药王",
        [(166.6, 169.84), (171.1, 173.2), (187.4, 190.2), (202.7, 206.1)],
    ),
    (
        "阎基居的前置对话",
        "药王庄",
        "323 · 317",
        "找到程灵素|问清失窃之事|开启阎基居埋伏",
        [(217.6, 219.84), (220.2, 223.8), (232, 237.8)],
    ),
    (
        "中毒以后连打两场",
        "阎基居",
        "395 · 374",
        "带上胡斐|拿到两页刀法|拿到七心海棠",
        [(245.6, 247.6), (249, 251.8), (265, 267), (289, 291), (294.1, 294.55)],
    ),
    (
        "交花换药，再聊一次",
        "药王庄",
        "323 · 317",
        "使用七心海棠|取得眼毒解药|邀请程灵素",
        [(302, 305.69), (305.85, 306.45), (306.7, 307.24), (308.2, 313.1)],
    ),
    (
        "解毒与主角攻击门槛",
        "苗人凤居",
        "222 · 187",
        "使用眼毒解药|胡斐暂时离队|主角攻击 ≥ 100",
        [(326.8, 329.9), (359, 362.5), (365.7, 366.72), (372.9, 376.1)],
    ),
    (
        "战胜苗人凤，拿书取图",
        "苗人凤居",
        "222 · 187",
        "赢得飞狐外传|再找胡斐对话|刀法与藏宝图",
        [(377.95, 378.92), (381.2, 384.6), (387.75, 389.1)],
    ),
    (
        "答应合作，招募阎基",
        "有间客栈",
        "078 · 140",
        "答应田归农|转去阎基居|395 · 374",
        [(156.99, 157.17), (158.5, 161.9), (189.4, 191.8), (196, 199.1)],
    ),
    (
        "邪线进门要带谁",
        "苗人凤居",
        "222 · 187",
        "田归农和阎基|队满回小村接人|胜后得苗家剑法",
        [(218.3, 220.17), (222.2, 227.5), (243.5, 247), (256.8, 258.57)],
    ),
    (
        "按领图时的银两找洞",
        "闯王宝藏",
        "山洞坐标",
        "< 5000       45,34|5000–9999  24,16|≥ 10000     64,51",
        [(387.8, 388.47), (391.2, 395.5), (399.4, 406.74)],
    ),
    (
        "用闯王军刀开门",
        "雪山飞狐",
        "045 · 034",
        "击败两拨守卫|机关前用军刀|开箱拿到天书",
        [(418, 420), (449, 451), (459.22, 459.32), (459.89, 460.32), (460.52, 461.08)],
    ),
]
ff = ["ffmpeg", "-loglevel", "error", "-nostdin", "-y"]


@lru_cache(None)
def font(size, kind):
    path = {
        "title": "Supplemental/Songti.ttc",
        "sans": "STHeiti Medium.ttc",
        "num": "Supplemental/DIN Alternate Bold.ttf",
    }[kind]
    return ImageFont.truetype("/System/Library/Fonts/" + path, size)


ink = "#0b1d25"
gold = "#ffcf82"
white = "#fff4dc"
sea = "#8ad3ca"


def label(d, x, y, s, size, c=white, k="sans", a="lm"):
    d.text((x, y), s, fill=c, font=font(size, k), anchor=a)


def plate(i):
    title, place, coord, hints, _ = pages[i]
    im = Image.new("RGB", (1920, 1080), ink)
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(17)
    # 水墨远山，朱日和细金线。攻略栏保持在原始游戏画面外。
    d.ellipse((1650, 715, 1800, 865), "#c95938")
    for j, col in enumerate(["#346066", "#244952", "#17363e"]):
        x = np.arange(1920)
        y = (
            820
            + 56 * j
            + np.interp(x, np.arange(0, 2100, 100), rng.normal(0, 51, 21))
            + np.interp(x, np.arange(0, 1950, 20), rng.normal(0, 9, 98))
            + rng.normal(0, 2, 1920)
        )
        d.polygon(
            list(zip(x.tolist(), y.tolist())) + [(1920, 1000), (0, 1000)], fill=col
        )
    for x, y in [(1560, 755), (1584, 737), (1595, 762)]:
        d.line([(x - 9, y - 5), (x, y), (x + 8, y - 7)], white, 2)
    d.rectangle((0, 958, 1920, 1080), "#07141b")
    d.rectangle((50, 29, 110, 89), "#b44734")
    label(d, 80, 57, "飞", 44, white, "title", "mm")
    label(d, 134, 59, "苍龙逐日", 49, gold, "title")
    d.line((360, 34, 360, 85), "#50747a", 2)
    label(d, 396, 57, title, 55, white, "title")
    label(d, 1870, 60, "3DS   /   实录攻略     01", 33, sea, "sans", "rm")
    d.rectangle((46, 118, 1410, 938), "#ad966c", width=2)
    section = (
        ["双线导览", "共同前置", "分歧选择"]
        + ["飞狐正线"] * 6
        + ["飞狐邪线"] * 2
        + ["雪山飞狐"] * 2
    )
    label(d, 1462, 170, f"{i + 1:02}", 72, gold, "num")
    label(d, 1555, 178, section[i], 37, sea)
    d.line((1462, 235, 1870, 235), "#627679", 2)
    label(d, 1460, 310, place, 64, white, "title")
    label(d, 1464, 398, coord, 44, gold, "sans" if coord[0].isdigit() else "title")
    for n, t in enumerate(hints.split("|")):
        y = 510 + 74 * n
        d.polygon([(1463, y), (1472, y - 9), (1481, y), (1472, y + 9)], fill=gold)
        label(d, 1504, y, t, 39)
    label(d, 1660, 905, "测试角色已强化", 29, "#c2d4cd", "sans", "mm")
    return im


def audio(path, rate=48000, ch=1):
    return np.frombuffer(
        sp.check_output(
            ff + ["-i", path, "-ac", str(ch), "-ar", str(rate), "-f", "f32le", "-"]
        ),
        "<f4",
    ).reshape(-1, ch)


def stamp(t):
    sec = int(t)
    return f"{sec // 60:02d}:{sec % 60:02d}"


def srt(t):
    ms = round(t * 1000)
    return f"00:{stamp(ms / 1000)},{ms % 1000:03d}"


def divide(line):
    if len(line) <= 20:
        return [line]
    mid = min(
        (m.end() for m in re.finditer("[，。？]", line) if m.end() < len(line)),
        key=lambda m: abs(len(line) / 2 - m),
        default=len(line) // 2,
    )
    return divide(line[:mid]) + divide(line[mid:])


tracks = []
subs = []
chapters = []
total = 0
for i, row in enumerate(lines):
    chapters.append((total, pages[i][0]))
    n = 0
    for j, line in enumerate(row):
        v = audio(args.voice / f"{i}-{j}.wav").flatten()
        active = np.flatnonzero(abs(v) > 0.009)
        v = v[max(0, active[0] - 3300) : active[-1] + 6500]
        v = v * min(0.84 / abs(v).max(), 0.147 / np.sqrt(np.mean(v * v)))
        start = total + n + 0.22
        tracks.append((start, v))
        for chunk in divide(line):
            dur = len(v) / 48000 * len(chunk) / len(line)
            subs.append((start, start + dur, chunk.rstrip("。，")))
            start += dur
        n += len(v) / 48000 + 0.36
    total += int(np.ceil(n + 0.18))
chapters.append((total, ""))
(out / "字幕.srt").write_text(
    "".join(
        f"{i}\n{srt(a)} --> {srt(b)}\n{s}\n\n" for i, (a, b, s) in enumerate(subs, 1)
    )
)
intro = "苗人凤居、阎基居没人？从有间客栈的选择走到闯王宝藏，一次讲清《飞狐外传》正邪双线和《雪山飞狐》。3DS 版模拟器实录，主角数值已强化，AI 配音。\n\n"
(out / "B站简介.txt").write_text(
    intro
    + "\n".join(
        f"{stamp(t)} {s}"
        + (f" https://www.bilibili.com/video/{args.bv}/?t={t}" if args.bv else "")
        for t, s in chapters[:-1]
    )
)
(out / "章节.txt").write_text(
    ";FFMETADATA1\n"
    + "".join(
        f"[CHAPTER]\nTIMEBASE=1/1000\nSTART={t * 1000}\nEND={chapters[i + 1][0] * 1000}\ntitle={s}\n"
        for i, (t, s) in enumerate(chapters[:-1])
    )
)
index = Path(__file__).with_name("index.html").read_text()
data = dict(intro=intro, chapters=[[t, s, stamp(t)] for t, s in chapters[:-1]])
(out / "章节导航.html").write_text(
    index.replace("__GUIDE__", json.dumps(data, ensure_ascii=False))
)
if args.index_only:
    raise SystemExit(0)
print(chapters, flush=True)
# 本期的剪辑点以两次试录为基准，用最近一条游戏事件重新对时。
mix = np.zeros((total * 48000, 2), np.float32)
for a, v in tracks:
    mix[round(a * 48000) : round(a * 48000) + len(v)] += v[:, None]
if not args.preview:
    encoder = sp.Popen(
        ff
        + [
            "-f",
            "rawvideo",
            "-s",
            "1920x1080",
            "-r",
            "30",
            "-pix_fmt",
            "bgr24",
            "-i",
            "-",
            "-c:v",
            "libx264",
            "-preset",
            "veryfast",
            "-threads",
            "8",
            "-crf",
            "16",
            "-pix_fmt",
            "yuv420p",
            "-an",
            out / "video.mp4",
        ],
        stdin=sp.PIPE,
    )
for i, (t, title) in enumerate(chapters[:-1]):
    r = "fox-evil" if i in [9, 10] else "snow"
    if i in [0, 9, 11]:
        src = args.recordings / r / "capture.mp4"
        cap = cv.VideoCapture(str(src))
        sound = audio(src, ch=2)

        def times(p):
            return [
                (float(x), s)
                for x, s in (line.split("\t", 1) for line in p.read_text().splitlines())
                if s.startswith(("step ", "event ", "entered "))
            ]

        ref = times(Path(__file__).parent / (r + ".tsv"))
        now = times(src.with_name("events.tsv"))
        assert [s for a, s in ref] == [s for b, s in now]

        def adjust(a):
            k = min(range(len(ref)), key=lambda k: abs(ref[k][0] - a))
            return a + now[k][0] - ref[k][0]

    length = chapters[i + 1][0] - t
    framebase = plate(i)
    shots = pages[i][-1]
    # 留足时间读分支、道具和通关提示，避免短暂弹窗一闪而过。
    weights = np.array(
        [
            [3.8, 4.8, 2.4, 2.8, 3.2],
            [3, 8, 3],
            [3, 3.8, 5.3, 3.9],
            [3.2, 2.6, 3.2, 4],
            [2.7, 4, 6.3],
            [2, 2.6, 2.4, 2.5, 3.5],
            [3, 1.4, 2.3, 7.3],
            [3.7, 4, 4.2, 4.1],
            [3.6, 4.5, 4.9],
            [3.4, 3.8, 2.6, 3.2],
            [3, 4.4, 5.3, 6.3],
            [3, 4.4, 9.6],
            [1.7, 1.8, 3, 2.7, 4.8],
        ][i]
    )
    ends = np.rint(weights.cumsum() / weights.sum() * length * 30).astype(int)
    prev = 0
    for k, (a, b) in enumerate(shots):
        a, b = adjust(a), adjust(b)
        start = round(a * 30)
        stop = round(b * 30)
        cap.set(1, start)
        buf = []
        for _ in range(start, stop):
            ok, im = cap.read()
            assert ok, (r, a, b)
            # 切场景会有黑色加载帧。只在成片中裁掉，原始双屏录像保持完整。
            if im[:240].max() >= 50:
                buf.append(im[:240].copy())
        if not buf:
            raise ValueError(f"镜头没有有效画面 {r} {a}-{b}")
        count = ends[k] - prev
        # 保留本段原声，背景音低于解说，切点短淡入淡出。
        q = (t * 30 + prev) * 1600
        snd = sound[round(a * 48000) : round(a * 48000) + count * 1600].copy()
        fade = min(8000, len(snd) // 2)
        snd[:fade] *= np.linspace(0, 1, fade)[:, None]
        snd[-fade:] *= np.linspace(1, 0, fade)[:, None]
        mix[q : q + len(snd)] += snd * min(
            0.48, 0.019 / max(0.0001, np.sqrt(np.mean(snd * snd)))
        )
        last = None
        for f in range(count):
            tc = t + (prev + f) / 30
            sub = next((s for a0, b0, s in subs if a0 <= tc < b0), "")
            if sub != last:
                plateimg = framebase.copy()
                label(
                    ImageDraw.Draw(plateimg), 960, 1011, sub, 55, "white", "sans", "mm"
                )
                frame = cv.cvtColor(np.array(plateimg), cv.COLOR_RGB2BGR)
                last = sub
            im = buf[f * len(buf) // count]
            # 先整倍放大像素画，再做小幅滤波，保留点阵文字的笔画。
            frame[120:936, 48:1408] = cv.resize(
                cv.resize(im, (1600, 960), interpolation=cv.INTER_NEAREST),
                (1360, 816),
                interpolation=cv.INTER_LINEAR,
            )
            frame[1072:, 0 : round(1920 * tc / total)] = (130, 207, 255)
            if args.preview:
                if k == 1 and f == count // 2:
                    cv.imwrite(str(out / f"shot{i}.jpg"), frame)
            else:
                encoder.stdin.write(frame.tobytes())
        prev = ends[k]
    print(i, title, flush=True)
if args.preview:
    quit()
encoder.stdin.close()
assert encoder.wait() == 0
sp.run(
    ff
    + [
        "-i",
        out / "video.mp4",
        "-f",
        "f32le",
        "-ar",
        "48000",
        "-ac",
        "2",
        "-i",
        "pipe:0",
        "-i",
        out / "章节.txt",
        "-map",
        "0:v",
        "-map",
        "1:a",
        "-map_chapters",
        "2",
        "-c:v",
        "copy",
        "-af",
        "loudnorm=I=-16:LRA=9:TP=-1.5",
        "-ar",
        "48000",
        "-c:a",
        "aac",
        "-b:a",
        "192k",
        "-movflags",
        "+faststart",
        out / "飞狐双线与闯王宝藏.mp4",
    ],
    input=mix.tobytes(),
    check=True,
)
