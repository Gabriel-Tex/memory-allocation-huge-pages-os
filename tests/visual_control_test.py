"""Verifica os controles reais do terminal sem depender de entrada manual."""

import fcntl
import os
import pty
import select
import signal
import struct
import subprocess
import tempfile
import time
from pathlib import Path
import termios


def wait_text(master, needle, timeout=5):
    deadline = time.monotonic() + timeout
    output = bytearray()
    while time.monotonic() < deadline:
        ready, _, _ = select.select([master], [], [], 0.1)
        if ready:
            try:
                chunk = os.read(master, 65536)
            except OSError:
                break
            output.extend(chunk)
            if needle.encode() in output:
                return output.decode("utf-8", errors="replace")
    raise AssertionError(f"texto ausente: {needle!r}; saída: {output[-600:]!r}")


def send(master, command):
    os.write(master, (command + "\n").encode())


def main():
    binary = "./build/memory_sim"
    without_tty = subprocess.run([binary, "visual"], input=b"", capture_output=True)
    assert without_tty.returncode == 1
    assert b"terminal interativo" in without_tty.stderr
    with tempfile.TemporaryDirectory() as directory:
        first = Path(directory) / "first.cmd"
        second = Path(directory) / "second.cmd"
        bad = Path(directory) / "bad.cmd"
        dense = Path(directory) / "dense.cmd"
        first.write_text("init 8\nalloc 4 first\nalloc 4 first\n", encoding="utf-8")
        second.write_text("init 12\n", encoding="utf-8")
        bad.write_text("init 8\nalloc 1 nope\n", encoding="utf-8")
        dense.write_text("init 100\n" + "alloc 1 first\n" * 20 +
                         "".join(f"freeid {id}\n" for id in range(2, 20, 2)) +
                         "defrag end\n", encoding="utf-8")
        master, slave = pty.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
        process = subprocess.Popen([binary, "visual", str(first)], stdin=slave,
                                   stdout=slave, stderr=slave, close_fds=True)
        os.close(slave)
        try:
            wait_text(master, "Passo 0 de 3")
            send(master, "p 0")
            wait_text(master, "intervalo deve ser decimal positivo")
            send(master, "p 0,05")
            wait_text(master, "Passo 3 de 3")
            send(master, "b")
            wait_text(master, "Passo 2 de 3")
            send(master, f"o {directory}/missing.cmd")
            output = wait_text(master, "não foi possível ler o roteiro")
            assert "Passo 2 de 3" in output
            send(master, "o")
            wait_text(master, "Seleção de roteiro cancelada")
            send(master, "r")
            wait_text(master, "Passo 0 de 3")
            send(master, "p 0.5")
            wait_text(master, "Reproduzindo")
            send(master, "s")
            wait_text(master, "Reprodução pausada")
            time.sleep(0.6)
            send(master, "k")
            output = wait_text(master, "Passo 0 de 3")
            assert "Passo 1 de 3" not in output
            send(master, "p 0.5")
            wait_text(master, "Reproduzindo")
            send(master, "n")
            wait_text(master, "Passo 1 de 3")
            time.sleep(0.6)
            send(master, "k")
            output = wait_text(master, "Passo 1 de 3")
            assert "Passo 2 de 3" not in output
            fcntl.ioctl(master, termios.TIOCSWINSZ, struct.pack("HHHH", 10, 20, 0, 0))
            os.kill(process.pid, signal.SIGWINCH)
            wait_text(master, "Terminal pequeno")
            fcntl.ioctl(master, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
            os.kill(process.pid, signal.SIGWINCH)
            wait_text(master, "Passo 1 de 3")
            send(master, f"o {bad}")
            output = wait_text(master, "erro de sintaxe ou codificação")
            assert "Passo 1 de 3" in output
            send(master, f"o {second}")
            wait_text(master, "Roteiro carregado: 1 passos")
            send(master, "n")
            wait_text(master, "Passo 1 de 1")
            send(master, "q")
            assert process.wait(timeout=5) == 0
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
            os.close(master)

        master, slave = pty.openpty()
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
        process = subprocess.Popen([binary, "visual", str(dense)], stdin=slave,
                                   stdout=slave, stderr=slave, close_fds=True)
        os.close(slave)
        try:
            wait_text(master, "Passo 0 de 31")
            send(master, "p 0.01")
            wait_text(master, "Passo 31 de 31", timeout=10)
            for index in range(5, 11):
                send(master, "d")
                wait_text(master, f"Evento {index}/10 (u/d)")
            send(master, "b")
            wait_text(master, "Passo 30 de 31")
            send(master, "n")
            wait_text(master, "Evento 1/10 (u/d)")
            send(master, "q")
            assert process.wait(timeout=5) == 0
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
            os.close(master)
    print("US-21: controles, reprodução e troca de roteiro válidos")


if __name__ == "__main__":
    main()
