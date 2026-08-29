#!/usr/bin/env python3
"""Boot nanoOS under QEMU and drive its shell through a scripted tour.

Interactive `make run` is the real experience; this exists so the whole system
can be exercised without a human at the keyboard -- useful in CI, and useful
for checking that a change did not break anything four layers down.

The delays matter: the guest shell has to finish printing one command's output
before the next line is typed, exactly as a person would wait.
"""

import subprocess
import sys
import time

KERNEL = "build/kernel.elf"

QEMU = [
    "qemu-system-riscv64",
    "-machine", "virt",
    "-bios", "default",
    "-kernel", KERNEL,
    "-m", "128M",
    "-smp", "1",
    "-nographic",
]

# (command, seconds to wait for its output)
SCRIPT = [
    ("help",    1.0),
    ("hello",   1.5),
    ("race",    14.0),   # two counters, preempted by the timer
    ("crash",   2.0),    # killed by the MMU; the kernel survives
    ("ps",      1.0),
    ("mem",     1.0),
    ("uptime",  1.0),
    ("halt",    2.0),
]


def main() -> int:
    qemu = subprocess.Popen(QEMU, stdin=subprocess.PIPE)

    time.sleep(2.0)   # let the kernel boot and init reach its prompt

    try:
        for command, pause in SCRIPT:
            qemu.stdin.write((command + "\n").encode())
            qemu.stdin.flush()
            time.sleep(pause)
    except BrokenPipeError:
        pass   # the guest powered off, which is how the script ends

    try:
        return qemu.wait(timeout=10)
    except subprocess.TimeoutExpired:
        qemu.kill()
        print("\n[demo] guest did not shut down; killed it", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
