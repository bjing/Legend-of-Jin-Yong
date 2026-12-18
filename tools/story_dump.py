"""无窗口捕获 Azahar 帧和 PCM，每条路线各用一个进程、私有 HOME 和编码器。"""

import os
import shutil
import subprocess as sp
import sys
import time
from pathlib import Path


def build(run):
    if sys.platform != "darwin":
        raise RuntimeError("录制后端目前只支持 macOS Azahar")
    for tool in ("ffmpeg", "cc"):
        if not shutil.which(tool):
            raise RuntimeError(f"录制需要 {tool}")
    exe = run / "azahar_dump"
    with (run / "compiler.log").open("wb") as log:
        sp.run(
            [
                "cc",
                "-O2",
                str(Path(__file__).with_name("azahar_dump.c")),
                "-o",
                exe,
                "-ldl",
            ],
            check=True,
            stderr=log,
        )
    return exe


def capture(tmp, exe, core, marker, timeout):
    out = tmp.parent
    # 核心会在 HOME 下另建 NAND 和 SD，单改存档路径无法隔离。
    home = tmp / "saves"
    (home / "Library/Application Support").mkdir(parents=True)
    env = dict(
        os.environ,
        HOME=str(home),
        CFFIXED_USER_HOME=str(home),
        XDG_DATA_HOME=str(home),
        XDG_CONFIG_HOME=str(home),
        XDG_CACHE_HOME=str(home),
    )
    ff = ["ffmpeg", "-nostdin", "-v", "error", "-y"]
    # 视频通过专用管道编码，临时 PCM 在该路线结束后合并。
    encoder = ff + [
        "-f",
        "rawvideo",
        "-pix_fmt",
        "bgra",
        "-s",
        "400x480",
        "-r",
        "30",
        "-i",
        "pipe:0",
        "-c:v",
        "libx264",
        "-threads",
        "2",
        "-preset",
        "veryfast",
        "-crf",
        "12",
        "-pix_fmt",
        "yuv420p",
        tmp / "video.mp4",
    ]
    with (
        (out / "dump.log").open("wb") as log,
        sp.Popen(encoder, stdin=sp.PIPE, stderr=log) as enc,
    ):
        try:
            with sp.Popen(
                [exe, Path(core).resolve(), tmp / "probe.cxi"],
                cwd=home,
                env=env,
                stdout=enc.stdin,
                stderr=log,
            ) as proc:
                enc.stdin.close()
                try:
                    deadline = time.monotonic() + timeout
                    while time.monotonic() < deadline:
                        result = next(
                            home.glob(f"**/00198600/data/00000001/{marker}"), None
                        )
                        if result and result.stat().st_size:
                            (home / "stop").touch()
                            if proc.wait(timeout=15):
                                raise RuntimeError("录制退出异常，检查 dump.log")
                            break
                        if proc.poll() is not None or any(home.rglob("crash.log")):
                            raise RuntimeError("录制失败，检查 dump.log")
                        time.sleep(0.2)
                    else:
                        raise TimeoutError("录制超时")
                finally:
                    if proc.poll() is None:
                        proc.kill()
                    if (home / "events.tsv").exists():
                        shutil.copy(home / "events.tsv", out)
            if enc.wait(timeout=30):
                raise RuntimeError("编码失败")
        finally:
            if enc.poll() is None:
                enc.kill()
        sp.run(
            ff
            + [
                "-i",
                tmp / "video.mp4",
                "-f",
                "s16le",
                "-ar",
                "32728",
                "-ac",
                "2",
                "-i",
                home / "audio.pcm",
                "-c:v",
                "copy",
                "-c:a",
                "aac",
                "-ar",
                "48000",
                "-b:a",
                "192k",
                "-movflags",
                "+faststart",
                out / "capture.mp4",
            ],
            check=True,
            stderr=log,
        )
    return result.parent
