"""Summarize B024 presentation intervals, keeping loading spikes visible."""
import re
import sys


def windows(lines):
    for number, line in enumerate(lines, 1):
        if not line.startswith("PACING "):
            continue
        data = dict(re.findall(r"(\w+)=(\d+)", line))
        try:
            frames, us, worst, swap, slow, stalls = (
                int(data[k]) for k in
                ("frames", "elapsed_us", "worst_us", "swap_max_us", "over50", "over100")
            )
        except KeyError:
            continue  # Interrupted write.
        if frames and us and stalls <= slow <= frames:
            yield number, frames * 1e6 / us, worst / 1000, swap / 1000, slow, stalls


if __name__ == "__main__":
    with open(sys.argv[1], encoding="utf-8", errors="replace") as log:
        rows = list(windows(log))
    if not rows:
        sys.exit("Nenhuma amostra PACING completa.")
    print("linha     FPS   pior_ms   swap_ms  >50ms  >100ms")
    for row in rows:
        print("%5d %7.2f %9.2f %9.2f %6d %7d" % row)
