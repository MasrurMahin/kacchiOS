import subprocess
import sys
import threading
import time
KERNEL = sys.argv[1] if len(sys.argv) > 1 else "src/kernel.elf"
STEPS = [
    ("ps", 0.5),
    ("run counter", 3.0),
    ("run ipc", 2.5),
    ("run mem", 0.8),
    ("mem", 0.5),
    ("run crash", 0.8),
    ("aging on", 0.3),
    ("run aging", 7.0),
    ("run listener", 0.5),
    ("send 2 42", 0.5),
    ("kill 2", 0.5),
    ("quantum 3", 0.3),
    ("memtest", 0.5),
    ("ps", 0.5),
    ("stats", 0.3),
    ("shutdown", 0.5),
]
EXPECT = [
    "[mem] selftest passed (0 failures)",
    "1    shell           CURRENT",
    "[counter 2] 5",
    "[consumer 2] got 25 from pid 3",
    "best fit reused b's hole",
    "Heap  : 0 bytes used in 0 blocks",
    "[CPU] exception 0 (Divide by zero) in process 2 'crash'",
    "[CPU] terminating process 2",
    "(round 1)",
    "[hog-hi 2] done",
    "[listener 2] message 42 from pid 1",
    "killed pid 2",
    "quantum = 3 ticks (30 ms)",
    "bye",
]
def main():
    qemu = subprocess.Popen(
        ["qemu-system-i386", "-kernel", KERNEL, "-m", "64M", "-serial", "stdio",
         "-display", "none", "-no-reboot"],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    chunks = []
    threading.Thread(target=lambda: chunks.extend(iter(lambda: qemu.stdout.read(1), b"")),
                     daemon=True).start()
    deadline = time.time() + 20
    while b"kacchiOS> " not in b"".join(chunks):
        if time.time() > deadline:
            qemu.kill()
            sys.exit("FAIL: no shell prompt within 20 s")
        time.sleep(0.1)
    for command, wait in STEPS:
        for ch in command + "\r":
            qemu.stdin.write(ch.encode())
            qemu.stdin.flush()
            time.sleep(0.01)
        time.sleep(wait)

    try:
        qemu.wait(timeout=5)
    except subprocess.TimeoutExpired:
        qemu.kill()
    out = b"".join(chunks).decode(errors="replace").replace("\r", "")
    missing = [e for e in EXPECT if e not in out]
    if "(round 1)" in out and "[hog-hi 2] done" in out and out.index("(round 1)") > out.index("[hog-hi 2] done"):
        missing.append("aging: 'low' ran only after the hog finished")
    if "unreachable" in out:
        missing.append("crash demo continued after the exception")

    if missing:
        print(out)
        print("\nFAIL, missing:\n  " + "\n  ".join(missing))
        sys.exit(1)
    print(f"PASS: {len(EXPECT)} checks")

if __name__ == "__main__":
    main()
