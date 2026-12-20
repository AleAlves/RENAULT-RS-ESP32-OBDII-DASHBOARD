#!/usr/bin/env python3
"""Diagnóstico de um adaptador ELM327 Bluetooth: o que o carro responde e em que velocidade.

Só leitura: envia apenas comandos AT (configuração do adaptador) e o modo 01 do OBD-II
(dados em tempo real). Não apaga códigos nem escreve na central.

Uso:
    python3 obd_probe.py                     # acha o adaptador pareado (Raspberry/Windows)
    python obd_probe.py --mac 00:1D:A5:..    # Windows ou Linux, endereço do adaptador
    python obd_probe.py --port /dev/cu.OBDII # macOS, porta criada ao parear

Só a biblioteca padrão do Python: nada para instalar.
"""
import argparse
import datetime
import os
import re
import socket
import subprocess
import sys
import time
from pathlib import Path

RFCOMM_CHANNEL = 1          # canal serial usado pelos clones de ELM327
COMMAND_TIMEOUT_S = 3.0
RESET_TIMEOUT_S = 6.0       # o ATZ reinicia o chip do adaptador
SEARCH_TIMEOUT_S = 20.0     # o primeiro pedido ao carro procura o protocolo
RATE_TEST_S = 10.0          # duração de cada teste de velocidade
PROMPT = b">"               # o ELM327 termina toda resposta com este caractere
ADAPTER_NAME_HINTS = ("OBD", "ELM", "VLINK", "V-LINK", "SCAN")
RATE_PIDS = (0x0C, 0x0D, 0x11)  # RPM, velocidade, borboleta: o mínimo de um painel
REPORT_NAME = "obd_relatorio.txt"

PERCENT = 100 / 255
LAMBDA = 2 / 65536

# pid: (nome, unidade, quantos bytes, conversão segundo a SAE J1979)
PIDS = {
    0x04: ("Carga do motor", "%", 1, lambda d: d[0] * PERCENT),
    0x05: ("Temperatura da água", "°C", 1, lambda d: d[0] - 40),
    0x06: ("Correção de combustível curta", "%", 1, lambda d: (d[0] - 128) * 100 / 128),
    0x07: ("Correção de combustível longa", "%", 1, lambda d: (d[0] - 128) * 100 / 128),
    0x0B: ("Pressão do coletor", "kPa", 1, lambda d: d[0]),
    0x0C: ("Rotação", "rpm", 2, lambda d: (d[0] * 256 + d[1]) / 4),
    0x0D: ("Velocidade", "km/h", 1, lambda d: d[0]),
    0x0E: ("Avanço de ignição", "°", 1, lambda d: d[0] / 2 - 64),
    0x0F: ("Temperatura do ar de admissão", "°C", 1, lambda d: d[0] - 40),
    0x10: ("Fluxo de ar (MAF)", "g/s", 2, lambda d: (d[0] * 256 + d[1]) / 100),
    0x11: ("Borboleta", "%", 1, lambda d: d[0] * PERCENT),
    0x14: ("Sonda lambda 1 (tensão)", "V", 2, lambda d: d[0] / 200),
    0x1F: ("Tempo com motor ligado", "s", 2, lambda d: d[0] * 256 + d[1]),
    0x24: ("Sonda lambda 1 (banda larga)", "λ", 4, lambda d: (d[0] * 256 + d[1]) * LAMBDA),
    0x2F: ("Nível de combustível", "%", 1, lambda d: d[0] * PERCENT),
    0x33: ("Pressão atmosférica", "kPa", 1, lambda d: d[0]),
    0x34: ("Sonda lambda 1 (corrente)", "λ", 4, lambda d: (d[0] * 256 + d[1]) * LAMBDA),
    0x42: ("Tensão da central", "V", 2, lambda d: (d[0] * 256 + d[1]) / 1000),
    0x43: ("Carga absoluta", "%", 2, lambda d: (d[0] * 256 + d[1]) * PERCENT),
    0x44: ("Lambda pedido pela central", "λ", 2, lambda d: (d[0] * 256 + d[1]) * LAMBDA),
    0x45: ("Borboleta relativa", "%", 1, lambda d: d[0] * PERCENT),
    0x46: ("Temperatura ambiente", "°C", 1, lambda d: d[0] - 40),
    0x47: ("Borboleta B", "%", 1, lambda d: d[0] * PERCENT),
    0x49: ("Pedal do acelerador D", "%", 1, lambda d: d[0] * PERCENT),
    0x4A: ("Pedal do acelerador E", "%", 1, lambda d: d[0] * PERCENT),
    0x4C: ("Borboleta pedida", "%", 1, lambda d: d[0] * PERCENT),
    0x52: ("Etanol no combustível", "%", 1, lambda d: d[0] * PERCENT),
    0x5C: ("Temperatura do óleo", "°C", 1, lambda d: d[0] - 40),
    0x5E: ("Consumo", "L/h", 2, lambda d: (d[0] * 256 + d[1]) / 20),
}


class ProbeError(Exception):
    pass


class SocketLink:
    """Bluetooth direto pelo endereço (Windows e Linux), sem porta COM."""

    def __init__(self, mac, channel):
        if not hasattr(socket, "AF_BLUETOOTH"):
            raise ProbeError("Este Python não abre Bluetooth direto. No macOS use --port.")
        self.sock = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM)
        self.sock.settimeout(RESET_TIMEOUT_S)
        self.sock.connect((mac, channel))

    def write(self, data):
        self.sock.sendall(data)

    def read(self, timeout):
        self.sock.settimeout(timeout)
        try:
            return self.sock.recv(1024)
        except socket.timeout:
            return b""

    def close(self):
        self.sock.close()


class PortLink:
    """Porta serial como arquivo (macOS e Linux)."""

    def __init__(self, path):
        if os.name == "nt":
            raise ProbeError("No Windows use --mac (ou nenhum parâmetro), não --port.")
        import termios
        import tty
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        tty.setraw(self.fd, termios.TCSANOW)

    def write(self, data):
        os.write(self.fd, data)

    def read(self, timeout):
        import select
        ready, _, _ = select.select([self.fd], [], [], timeout)
        return os.read(self.fd, 1024) if ready else b""

    def close(self):
        os.close(self.fd)


def parse_bluetoothctl(text):
    """Linhas "Device AA:BB:CC:DD:EE:FF Nome" viram (endereço, nome)."""
    return re.findall(r"^Device ((?:[0-9A-F]{2}:){5}[0-9A-F]{2}) (.+)$", text, re.MULTILINE)


def paired_devices():
    """Lista (endereço, nome) dos aparelhos Bluetooth conhecidos (Windows e Raspberry)."""
    if os.name != "nt":
        try:
            result = subprocess.run(["bluetoothctl", "devices"], capture_output=True,
                                    text=True, timeout=COMMAND_TIMEOUT_S)
        except (OSError, subprocess.TimeoutExpired):
            return []  # macOS não tem bluetoothctl: lá se usa --port
        return parse_bluetoothctl(result.stdout)
    import winreg
    found = []
    path = r"SYSTEM\CurrentControlSet\Services\BTHPORT\Parameters\Devices"
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, path) as root:
            for index in range(winreg.QueryInfoKey(root)[0]):
                address = winreg.EnumKey(root, index)
                try:
                    with winreg.OpenKey(root, address) as device:
                        raw, _ = winreg.QueryValueEx(device, "Name")
                except OSError:
                    continue
                mac = ":".join(address[i:i + 2] for i in range(0, 12, 2)).upper()
                found.append((mac, raw.rstrip(b"\0").decode("utf-8", "replace")))
    except OSError:
        pass
    return found


def pick_adapter():
    devices = paired_devices()
    matches = [d for d in devices if any(h in d[1].upper() for h in ADAPTER_NAME_HINTS)]
    if len(matches) == 1:
        return matches[0][0]
    listing = "\n".join(f"    {mac}  {name}" for mac, name in devices) or "    (nenhum)"
    raise ProbeError(
        "Não sei qual aparelho é o adaptador. Pareie-o (PIN 1234 ou 0000)\n"
        "ou informe o endereço com --mac. Aparelhos pareados:\n" + listing)


class Elm:
    def __init__(self, link, log):
        self.link = link
        self.log = log

    def send(self, command, timeout=COMMAND_TIMEOUT_S):
        """Envia um comando e devolve as linhas da resposta."""
        if not command.startswith(("AT", "01")):
            raise ProbeError(f"Comando recusado, fora do modo de leitura: {command}")
        self.link.write(command.encode("ascii") + b"\r")
        buffer = b""
        deadline = time.monotonic() + timeout
        while PROMPT not in buffer:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise ProbeError(f"O adaptador não respondeu a {command} em {timeout:.0f} s.")
            buffer += self.link.read(remaining)
        text = buffer.split(PROMPT)[0].decode("ascii", "replace")
        lines = [line.strip() for line in text.split("\r") if line.strip()]
        self.log.append(f"{command} -> {lines}")
        return [line for line in lines if line != command]

    def query(self, pids, expected_replies=None, timeout=COMMAND_TIMEOUT_S):
        """Pede um ou mais PIDs do modo 01; devolve {pid: bytes} do que veio."""
        command = "01" + "".join(f"{p:02X}" for p in pids)
        if expected_replies:
            command += str(expected_replies)  # o adaptador para de esperar após N linhas
        return parse_reply(self.send(command, timeout), pids)


def data_length(pid):
    if pid % 0x20 == 0:
        return 4  # mapas de PIDs suportados
    return PIDS[pid][2] if pid in PIDS else None


def payloads(lines):
    """Junta as linhas em mensagens hexadecimais, remontando respostas longas do CAN."""
    messages, frames, total = [], [], None
    for line in lines:
        compact = line.replace(" ", "").upper()
        if re.fullmatch(r"[0-9A-F]{3}", compact):
            total = int(compact, 16) * 2
        elif re.fullmatch(r"[0-9A-F]:[0-9A-F]+", compact):
            frames.append(compact[2:])
        elif re.fullmatch(r"(?:[0-9A-F]{2})+", compact):
            messages.append(compact)
    if frames:
        messages.append("".join(frames)[:total])
    return messages


def parse_reply(lines, pids):
    wanted = set(pids)
    values = {}
    for message in payloads(lines):
        if not message.startswith("41"):
            continue
        rest = message[2:]
        while len(rest) >= 2:
            pid = int(rest[:2], 16)
            size = data_length(pid)
            if pid not in wanted or size is None or len(rest) < 2 + size * 2:
                break
            data = bytes.fromhex(rest[2:2 + size * 2])
            if pid % 0x20 == 0:  # mapa de suportados: soma o de todas as centrais
                values[pid] = bytes(a | b for a, b in zip(values.get(pid, data), data))
            else:
                values.setdefault(pid, data)
            rest = rest[2 + size * 2:]
    return values


def supported_pids(elm):
    supported = []
    base = 0x00
    while True:
        reply = elm.query([base], timeout=SEARCH_TIMEOUT_S)
        if base not in reply:
            break
        bits = int.from_bytes(reply[base], "big")
        supported += [base + i for i in range(1, 33) if bits & (1 << (32 - i))]
        base += 0x20
        if base not in supported:  # o último bit do mapa diz se existe o próximo
            break
    return [p for p in supported if p % 0x20]


def measure(ask, seconds):
    """Repete ask() pelo tempo dado; devolve (leituras completas por segundo, falhas)."""
    start = time.monotonic()
    good = bad = 0
    while time.monotonic() - start < seconds:
        if ask():
            good += 1
        else:
            bad += 1
    return good / (time.monotonic() - start), bad


def rate_tests(elm, supported, seconds, say):
    pids = [p for p in RATE_PIDS if p in supported]
    if not pids:
        say("Sem PIDs básicos para medir a velocidade.")
        return

    def one_by_one(suffix):
        return lambda: all([p in elm.query([p], suffix) for p in pids])

    def together():
        return len(elm.query(pids)) == len(pids)

    say(f"\nVelocidade, lendo {', '.join(PIDS[p][0] for p in pids)} ({seconds:.0f} s cada):")
    for label, ask in (("um pedido por dado", one_by_one(None)),
                       ("um pedido por dado, sem espera extra", one_by_one(1)),
                       ("tudo em um pedido (só CAN)", together)):
        try:
            rate, failures = measure(ask, seconds)
        except ProbeError as error:
            say(f"  {label}: falhou ({error})")
            continue
        say(f"  {label}: {rate:.1f} atualizações completas/s, {failures} falhas")


def probe(elm, seconds, say):
    elm.send("ATZ", RESET_TIMEOUT_S)
    for command in ("ATE0", "ATL0", "ATS0", "ATH0", "ATSP0"):
        elm.send(command)
    say(f"Adaptador: {' '.join(elm.send('ATI'))}")
    say(f"Tensão na tomada OBD: {' '.join(elm.send('ATRV'))}")
    supported = supported_pids(elm)
    if not supported:
        raise ProbeError("O carro não respondeu. A ignição está ligada?")
    say(f"Protocolo: {' '.join(elm.send('ATDP'))}")
    say(f"\nO carro informa {len(supported)} dados em tempo real. Leitura de agora:")
    unknown = []
    for pid in supported:
        if pid not in PIDS:
            unknown.append(f"{pid:02X}")
            continue
        name, unit, _, convert = PIDS[pid]
        reply = elm.query([pid])
        value = f"{convert(reply[pid]):.1f} {unit}" if pid in reply else "sem resposta"
        say(f"  {pid:02X}  {name}: {value}")
    if unknown:
        say(f"  Outros suportados que este programa não traduz: {', '.join(unknown)}")
    rate_tests(elm, supported, seconds, say)


def main():
    parser = argparse.ArgumentParser(description="Diagnóstico ELM327 (somente leitura).")
    target = parser.add_mutually_exclusive_group()
    target.add_argument("--mac", help="endereço Bluetooth do adaptador (Windows/Linux)")
    target.add_argument("--port", help="porta serial do adaptador (macOS/Linux)")
    parser.add_argument("--channel", type=int, default=RFCOMM_CHANNEL)
    parser.add_argument("--seconds", type=float, default=RATE_TEST_S)
    args = parser.parse_args()
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")

    report, raw = [], []

    def say(text):
        print(text, flush=True)
        report.append(text)

    link = None
    status = 0
    try:
        if args.port:
            link = PortLink(args.port)
        else:
            link = SocketLink(args.mac or pick_adapter(), args.channel)
        probe(Elm(link, raw), args.seconds, say)
    except (ProbeError, OSError) as error:
        say(f"\nERRO: {error}")
        status = 1
    finally:
        if link:
            link.close()
        stamp = datetime.datetime.now().isoformat(timespec="seconds")
        path = Path(__file__).with_name(REPORT_NAME)
        # As respostas cruas vão junto para depurar; o arquivo para de crescer no teste de velocidade.
        path.write_text("\n".join([stamp, *report, "", "--- respostas cruas ---", *raw[:200]]),
                        encoding="utf-8")
        print(f"\nRelatório salvo em {path}")
    return status


if __name__ == "__main__":
    sys.exit(main())
