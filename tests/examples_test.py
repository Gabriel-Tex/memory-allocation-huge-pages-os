"""Confere os roteiros entregues na CLI e no terminal visual."""

import fcntl
import os
import pty
import re
import struct
import subprocess
from pathlib import Path

import termios

from visual_control_test import FrameReader, send


BINARY = "./build/memory_sim"
EXAMPLES = Path("examples")
SCRIPTS = ["primeiro-exemplo.cmd", "nextfit.cmd", "defrag.cmd",
           "compare.cmd", "compare-best.cmd", "compare-worst.cmd",
           "compare-next.cmd"]


def run_script(path, mode=None):
    command = [BINARY]
    if mode is not None:
        command += ["--pages", mode]
    command += ["run", str(path)]
    result = subprocess.run(command, capture_output=True, text=True, check=True)
    return result.stdout


def check_visual(path):
    commands = [line for line in path.read_text(encoding="utf-8").splitlines()
                if line.strip() and not line.lstrip().startswith("#")
                and line.strip() not in ("show", "stats")]
    count = len(commands)
    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 30, 100, 0, 0))
    process = subprocess.Popen([BINARY, "visual", str(path)], stdin=slave,
                               stdout=slave, stderr=slave, close_fds=True)
    os.close(slave)
    reader = FrameReader(master)
    try:
        reader.until(f"Passo 0 de {count}")
        send(master, "p 0.01")
        reader.until(f"Passo {count} de {count}", timeout=10)
        if path.name == "primeiro-exemplo.cmd":
            send(master, "k")
            reader.until("Uso efetivo: 25.00%")
        if path.name == "nextfit.cmd":
            send(master, "k")
            reader.until("Uso efetivo: 81.25%")
        send(master, "q")
        assert process.wait(timeout=5) == 0
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
        os.close(master)


def main():
    reference = (EXAMPLES / "compare.cmd").read_text(encoding="utf-8")
    for fit in ("best", "worst", "next"):
        candidate = (EXAMPLES / f"compare-{fit}.cmd").read_text(encoding="utf-8")
        assert candidate == reference.replace("alloc 4 first\nalloc 10 first",
                                              f"alloc 4 {fit}\nalloc 10 first")

    outputs = {}
    for name in SCRIPTS:
        path = EXAMPLES / name
        output = run_script(path)
        interactive = subprocess.run([BINARY, "cli"], input=path.read_bytes(),
                                     capture_output=True, check=True).stdout.decode()
        assert re.sub(r"(?m)^Linha \d+: ", "", output) == interactive, name
        outputs[name] = output
        check_visual(path)

    first = outputs["primeiro-exemplo.cmd"]
    assert "[id=1] @0 +10B" in first and "[id=3] @10 +6B" in first
    assert "Ocupado: 16 bytes | Livre: 48 bytes" in first
    assert "Uso efetivo: 25.00%" in first
    next_fit = outputs["nextfit.cmd"]
    assert "Bloco id=4 alocado em @24 +4B" in next_fit
    assert "Bloco id=5 alocado em @0 +6B" in next_fit
    assert "Ocupado: 26 bytes | Livre: 6 bytes" in next_fit
    assert "Buracos (fragmentação externa): 2" in next_fit
    assert "Maior buraco livre: 4 bytes" in next_fit
    assert "Uso efetivo: 81.25%" in next_fit
    defrag = outputs["defrag.cmd"]
    assert "Compactação init: 2 blocos movidos, 16 bytes deslocados" in defrag
    assert "Compactação end: 1 blocos movidos, 6 bytes deslocados" in defrag
    assert "Compactação opt: 1 blocos movidos, 6 bytes deslocados" in defrag
    assert "[id=1] @48 +10B" in defrag and "[id=3] @58 +6B" in defrag
    assert "[id=1] @0 +10B" in defrag and "[id=3] @10 +6B" in defrag
    expected = {"compare.cmd": 0, "compare-best.cmd": 36,
                "compare-worst.cmd": 22, "compare-next.cmd": 12}
    for name, address in expected.items():
        assert f"Bloco id=9 alocado em @{address} +4B" in outputs[name]

    huge_first = run_script(EXAMPLES / SCRIPTS[0], "huge")
    if huge_first == outputs[SCRIPTS[0]]:
        for name in SCRIPTS[1:]:
            assert run_script(EXAMPLES / name, "huge") == outputs[name], name
        print("US-24: HugeTLB reproduziu todos os roteiros")
    else:
        assert "HugeTLB de 2 MiB indisponível" in huge_first
        print("US-24: equivalência HugeTLB pendente de pool disponível")
    print("US-24: exemplos, políticas, CLI e terminal visual válidos")


if __name__ == "__main__":
    main()
