"""Generate a synthetic log file for testing and benchmarking.

    python tools/gen_logs.py 1000000 big.generated.log

The output is deterministic (fixed random seed), so the same command gives the
same file everywhere. About 2 % of the lines are deliberately malformed.
"""

import random
import sys
from datetime import datetime, timedelta, timezone

SERVICES = ["gateway", "auth", "db", "payments", "search", "notifications", "cache", "scheduler"]
LEVELS = ["DEBUG", "INFO", "INFO", "INFO", "WARN", "ERROR"]  # INFO is three times as likely
MESSAGES = [
    "Request handled status=200",
    "Login succeeded user=42",
    "Slow query took 1840 ms",
    "Connection pool exhausted",
    "Cache miss key=session:7",
    "Retrying operation attempt=2",
]


def generate(count: int, out) -> None:
    rng = random.Random(1234)
    moment = datetime(2026, 11, 30, 0, 0, 0, tzinfo=timezone.utc)
    for _ in range(count):
        moment += timedelta(seconds=rng.randint(0, 2))
        if rng.random() < 0.02:
            out.write("this line does not follow the format\n")
            continue
        timestamp = moment.strftime("%Y-%m-%dT%H:%M:%SZ")
        out.write(f"{timestamp} {rng.choice(LEVELS)} {rng.choice(SERVICES)} {rng.choice(MESSAGES)}\n")


def main() -> int:
    if len(sys.argv) != 3 or not sys.argv[1].isdigit():
        print("usage: python tools/gen_logs.py <line-count> <output-file>", file=sys.stderr)
        return 2
    with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as out:
        generate(int(sys.argv[1]), out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
