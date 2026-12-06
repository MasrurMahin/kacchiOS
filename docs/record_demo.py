"""Record the demo video: boot kacchiOS in QEMU, type the demo commands in the
order of TEAM.md, and render the session to video/Demo_Video.mp4.

    python3 docs/record_demo.py          # needs qemu, agg, ffmpeg and src/kernel.elf

The session is written as an asciicast (video/demo.cast), rendered to a GIF
with agg, then converted to MP4 with ffmpeg. Commands are typed one key at a
time with uneven delays and a pause before each, like a person at the keyboard.
"""
import json
import os
import random
import subprocess
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KERNEL = os.path.join(ROOT, "src", "kernel.elf")
OUT = os.path.join(ROOT, "video")
COLS, ROWS = 100, 32

# (command, seconds to wait after it), in the demo order of TEAM.md
SCRIPT = [
    # shu-vro: interrupts and context switch
    ("run crash", 2), ("stats", 4),
    # Rafiul-Ovi: process table, states, IPC
    ("ps", 2.5), ("run listener", 1), ("ps", 2.5), ("send 2 42", 2), ("kill 2", 1.5), ("run ipc", 4),
    # MasrurMahin: process creation, termination, stacks
    ("run counter", 1), ("ps", 2), ("kill 2", 1.5), ("ps", 2), ("mem", 4),
    # Sadab-Kibria: heap
    ("run mem", 3), ("mem", 3), ("memtest", 3.5),
    # tanjid303: scheduler
    ("run hog", 0.3), ("run hog", 1.5), ("ps", 6), ("quantum 2", 1.5),
    ("aging off", 1), ("run aging", 9), ("aging on", 1), ("run aging", 10),
    # noushadjaman: shell and tests
    ("help", 3), ("stats", 3), ("shutdown", 1.5),
]

events = []
start = time.time()
lock = threading.Lock()


def emit(text):
    with lock:
        events.append([round(time.time() - start, 3), "o", text])


def type_keys(text, send):
    """Type text one key at a time with human-like timing."""
    time.sleep(random.uniform(0.6, 1.4))          # read the screen, think
    for ch in text:
        send(ch)
        time.sleep(random.uniform(0.05, 0.16) + (0.15 if ch == " " and random.random() < 0.3 else 0))
    time.sleep(random.uniform(0.15, 0.4))         # glance before Enter


def main():
    if not os.path.exists(KERNEL):
        sys.exit("build the kernel first: make -C src")
    os.makedirs(OUT, exist_ok=True)
    random.seed(7)

    emit("$ ")
    type_keys("make run", emit)
    emit("\r\n")
    qemu = subprocess.Popen(
        ["qemu-system-i386", "-kernel", KERNEL, "-m", "64M", "-serial", "stdio",
         "-display", "none", "-no-reboot"],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    seen = []

    def reader():
        for b in iter(lambda: qemu.stdout.read1(256), b""):
            seen.append(b)
            emit(b.decode(errors="replace").replace("\r", "").replace("\n", "\r\n"))
    threading.Thread(target=reader, daemon=True).start()

    def send(ch):
        qemu.stdin.write(ch.encode())
        qemu.stdin.flush()

    deadline = time.time() + 20
    while b"kacchiOS> " not in b"".join(seen):
        if time.time() > deadline:
            qemu.kill()
            sys.exit("no shell prompt within 20 s")
        time.sleep(0.1)
    time.sleep(1.5)

    for cmd, wait in SCRIPT:
        type_keys(cmd, send)
        send("\r")
        time.sleep(wait)
    try:
        qemu.wait(timeout=5)
    except subprocess.TimeoutExpired:
        qemu.kill()

    emit("$ ")
    type_keys("make test", emit)
    emit("\r\n")
    test = subprocess.run(["make", "test"], cwd=os.path.join(ROOT, "src"),
                          capture_output=True, text=True)
    emit((test.stdout + test.stderr).replace("\n", "\r\n"))
    time.sleep(2)
    emit("$ ")
    time.sleep(2)

    cast = os.path.join(OUT, "demo.cast")
    gif = os.path.join(OUT, "demo.gif")
    mp4 = os.path.join(OUT, "Demo_Video.mp4")
    with open(cast, "w") as f:
        f.write(json.dumps({"version": 2, "width": COLS, "height": ROWS}) + "\n")
        for e in events:
            f.write(json.dumps(e) + "\n")
    subprocess.run(["agg", "--font-size", "20", "--idle-time-limit", "10", "--last-frame-duration", "3",
                    cast, gif], check=True)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", gif, "-movflags", "faststart",
                    "-pix_fmt", "yuv420p", "-vf", "scale=trunc(iw/2)*2:trunc(ih/2)*2",
                    "-c:v", "libx264", mp4], check=True)
    os.remove(gif)
    print("wrote", mp4)


if __name__ == "__main__":
    main()
