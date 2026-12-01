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


class FrameReader:
    """Lê quadros completos e preserva os bytes recebidos após o prompt."""

    marker = b"\x1b[2J\x1b[H"
    prompt = b"\r\n> "

    def __init__(self, master):
        self.master = master
        self.pending = bytearray()

    def next_frame(self, timeout=5):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            start = self.pending.find(self.marker)
            if start >= 0:
                if start:
                    del self.pending[:start]
                end = self.pending.find(self.prompt, len(self.marker))
                if end >= 0:
                    frame = bytes(self.pending[len(self.marker):end])
                    del self.pending[:end + len(self.prompt)]
                    return frame.decode("utf-8", errors="replace")
            elif len(self.pending) > len(self.marker):
                del self.pending[:-len(self.marker)]
            ready, _, _ = select.select([self.master], [], [], 0.1)
            if ready:
                try:
                    self.pending.extend(os.read(self.master, 65536))
                except OSError as error:
                    raise AssertionError("pseudoterminal fechou antes do quadro completo") from error
        raise AssertionError(f"quadro incompleto; saída: {self.pending[-600:]!r}")

    def until(self, needle, timeout=5):
        deadline = time.monotonic() + timeout
        last_frame = ""
        while time.monotonic() < deadline:
            last_frame = self.next_frame(deadline - time.monotonic())
            if needle in last_frame:
                return last_frame
        raise AssertionError(f"quadro sem {needle!r}; último: {last_frame[-600:]!r}")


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
        reader = FrameReader(master)
        try:
            reader.until("Passo 0 de 3")
            send(master, "p 0")
            reader.until("intervalo deve ser decimal positivo")
            send(master, "p 0,05")
            reader.until("Passo 3 de 3")
            send(master, "b")
            reader.until("Passo 2 de 3")
            send(master, f"o {directory}/missing.cmd")
            output = reader.until("não foi possível ler o roteiro")
            assert "Passo 2 de 3" in output
            send(master, "o")
            reader.until("Seleção de roteiro cancelada")
            send(master, "r")
            reader.until("Passo 0 de 3")
            send(master, "p 0.5")
            reader.until("Reproduzindo")
            send(master, "s")
            reader.until("Reprodução pausada")
            time.sleep(0.6)
            send(master, "k")
            output = reader.until("Passo 0 de 3")
            assert "Passo 1 de 3" not in output
            send(master, "p 0.5")
            reader.until("Reproduzindo")
            send(master, "n")
            reader.until("Passo 1 de 3")
            time.sleep(0.6)
            send(master, "k")
            output = reader.until("Passo 1 de 3")
            assert "Passo 2 de 3" not in output
            fcntl.ioctl(master, termios.TIOCSWINSZ, struct.pack("HHHH", 10, 20, 0, 0))
            os.kill(process.pid, signal.SIGWINCH)
            output = reader.until("Terminal pequeno")
            assert "Atual: 20x10" in output
            fcntl.ioctl(master, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
            os.kill(process.pid, signal.SIGWINCH)
            output = reader.until("Passo 1 de 3")
            assert "Escala: @0 .. @7" in output
            send(master, f"o {bad}")
            output = reader.until("erro de sintaxe ou codificação")
            assert "Passo 1 de 3" in output
            send(master, f"o {second}")
            reader.until("Roteiro carregado: 1 passos")
            send(master, "n")
            reader.until("Passo 1 de 1")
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
        reader = FrameReader(master)
        try:
            reader.until("Passo 0 de 31")
            send(master, "p 0.01")
            reader.until("Passo 31 de 31", timeout=10)
            for index in range(5, 11):
                send(master, "d")
                reader.until(f"Evento {index}/10 (u/d)")
            send(master, "b")
            reader.until("Passo 30 de 31")
            send(master, "n")
            reader.until("Evento 1/10 (u/d)")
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
