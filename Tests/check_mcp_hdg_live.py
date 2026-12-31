"""Check real MCP encoder round trips against Aerowinx on localhost:10747."""

import argparse
from collections import namedtuple
from itertools import groupby
from pathlib import Path
import re
import socket
import struct
import subprocess
import tempfile
import time


Encoder = namedtuple("Encoder", "name control display")
ENCODERS = {item.name: item for item in (
    Encoder("SPD", 1077, 2032),
    Encoder("HDG", 1078, 2033),
    Encoder("VS", 1079, 2034),
    Encoder("ALT", 1080, 2035),
)}
QI_SIOC_BASE = 2000
VS_MODE_SWITCH = 1069
FIVE_DIGIT_BLANK = 0xAAAAA
DISPLAY_TIMEOUT = 12
BURST_CLICKS = 40
MAX_MCP_DELTA = 16


def write_ssi_file(config_file, variables):
    ssi = bytearray()
    for number in sorted(variables):
        record = bytearray(400)
        record[0] = 4
        struct.pack_into("<i", record, 140, -number)
        ssi.extend(record)
    config_file.write_bytes(ssi)


def write_config(directory, port, encoder, controls):
    config_file = directory / "McpEncoder.ssi"
    write_ssi_file(config_file, controls | {encoder.display})
    (directory / "PSXseecon.cfg").write_text(
        f"CONFIG_FILE={config_file}\n"
        "IOCP_HOSTADDRESS=127.0.0.1\n"
        f"IOCP_port={port}\n"
        "PSX_HOSTADDRESS=127.0.0.1\n"
        "MONITOR_SIOC_IN=1\n"
        "MONITOR_SIOC_OUT=1\n"
        "MONITOR_PSX_OUT=1\n"
        "MONITOR_PSX_IN_Qi=1\n"
        f"Qi_VarList={encoder.display - QI_SIOC_BASE}\n",
        encoding="utf-8",
    )


def wait_for_display(messages, encoder):
    field = re.compile(rb"(?:^|:)" + str(encoder.display).encode() + rb"=(\d+):")
    for line in messages:
        if line.startswith(b"Arn.Resp:"):
            match = field.search(line)
            if match:
                return int(match[1])
    raise RuntimeError(f"PSXseecon disconnected before sending the {encoder.name} display")


def decode_display(packed, encoder):
    name = encoder.name
    negative = False
    if name in ("VS", "ALT"):
        if packed & 0xFF:
            raise RuntimeError(f"Unexpected {name} SIOC display pattern: 0x{packed:x}")
        digits = f"{packed >> 8:03x}".lstrip("a")
        if name == "VS" and digits.startswith("b"):
            digits = digits[1:]
            negative = True
    else:
        digits = f"{packed & 0xFFF:03x}"

    if not digits.isdecimal():
        raise RuntimeError(f"Unexpected {name} SIOC display pattern: 0x{packed:x}")
    value = int(digits)
    if name == "SPD" and (value > 950 or packed >> 12 != (value > 400)):
        raise RuntimeError(f"Unexpected SPD SIOC display pattern: 0x{packed:x}")
    if name == "HDG" and (value > 359 or packed >> 12):
        raise RuntimeError(f"Unexpected HDG SIOC display pattern: 0x{packed:x}")
    return -value if negative else value


def format_value(encoder, value):
    if encoder.name == "SPD":
        return f"Mach {value / 1000:.3f}" if value > 400 else f"{value} kt"
    if encoder.name == "HDG":
        return f"{value:03} deg"
    if encoder.name == "VS":
        return f"{value * 100} ft/min"
    return f"{value * 100} ft"


def send_update(connection, number, value):
    connection.sendall(f"Arn.Resp:{number}={value}:\r\n".encode())


def burst_delta(encoder, initial):
    upper_limits = {"SPD": 950 if initial > 400 else 399, "VS": 60, "ALT": 500}
    upper = upper_limits.get(encoder.name)
    return -BURST_CLICKS if upper is not None and initial + BURST_CLICKS > upper else BURST_CLICKS


def expect_display(connection, messages, encoder, expected, burst):
    deadline = time.monotonic() + DISPLAY_TIMEOUT
    value = None
    try:
        while time.monotonic() < deadline:
            connection.settimeout(max(0.001, deadline - time.monotonic()))
            try:
                value = decode_display(wait_for_display(messages, encoder), encoder)
            except socket.timeout:
                break
            if value == expected:
                return
            if not burst:
                break
    finally:
        connection.settimeout(DISPLAY_TIMEOUT)
    actual = format_value(encoder, value) if value is not None else "no display update"
    raise RuntimeError(f"{encoder.name}: expected {format_value(encoder, expected)}, got {actual}")


def simulate_encoder(listener, encoder, controls, burst=False):
    connection, _ = listener.accept()
    with connection:
        connection.settimeout(DISPLAY_TIMEOUT)
        with connection.makefile("rb") as messages:
            for line in messages:
                if line.startswith(b"Arn.Inicio:"):
                    registered = {int(number) for number in line.strip().split(b":")[1:-1]}
                    if registered != controls:
                        raise RuntimeError(f"Unexpected SIOC registration: {line!r}")
                    break
            else:
                raise RuntimeError("PSXseecon disconnected before registering SIOC variables")

            send_update(connection, encoder.control, 0)
            packed = wait_for_display(messages, encoder)
            if encoder.name == "VS" and packed == FIVE_DIGIT_BLANK:
                print("Engaging V/S through the simulated SIOC button", flush=True)
                send_update(connection, VS_MODE_SWITCH, 1)
                packed = wait_for_display(messages, encoder)

            initial = decode_display(packed, encoder)
            delta = burst_delta(encoder, initial) if burst else 1
            previous = initial
            for clicks in (delta, -delta):
                update = -1 if clicks > 0 else 1
                field = f"{encoder.control}={update}:"
                connection.sendall(f"Arn.Resp:{field * abs(clicks)}\r\n".encode("ascii"))
                expected = previous + clicks
                if encoder.name == "HDG":
                    expected %= 360
                expect_display(connection, messages, encoder, expected, burst)
                unit = "click" if abs(clicks) == 1 else "clicks"
                print(
                    f"{encoder.name} {clicks:+d} {unit}: "
                    f"{format_value(encoder, previous)} -> {format_value(encoder, expected)}",
                    flush=True,
                )
                previous = expected
            connection.sendall(b"Arn.Fin:\r\n")
            return delta


def check_burst_log(log, encoder, delta):
    qh = f"Qh{encoder.control - 1000}"
    text = log.read_text(encoding="utf-8", errors="replace")
    commands = [int(value) for value in re.findall(rf"^(?:> )?{qh}=(-?\d+)$", text, re.MULTILINE)]
    groups = [list(values) for _, values in groupby(commands, lambda value: value > 0)]
    if len(groups) != 2:
        raise RuntimeError(f"{encoder.name}: expected two directions on {qh}, got {commands}")
    for wanted, values in zip((delta, -delta), groups):
        if (sum(values) != wanted or any(value * wanted <= 0 or abs(value) > MAX_MCP_DELTA for value in values)
                or len(values) >= abs(wanted)):
            raise RuntimeError(f"{encoder.name}: expected {wanted:+d} clicks on {qh} in merged commands, got {values}")
        print(f"{qh} {wanted:+d} clicks sent as {values}", flush=True)


def check_encoder(executable, builds, encoder, burst=False):
    directory = Path(tempfile.mkdtemp(prefix=f"{encoder.name.lower()}-round-trip-", dir=builds))
    log = directory / "Log.txt"
    print(f"{encoder.name} PSXseecon log: {log}", flush=True)

    controls = {encoder.control}
    if encoder.name == "VS":
        controls.add(VS_MODE_SWITCH)

    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(DISPLAY_TIMEOUT)
        write_config(directory, listener.getsockname()[1], encoder, controls)
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        process = subprocess.Popen([str(executable)], cwd=str(directory), startupinfo=startup)
        try:
            delta = simulate_encoder(listener, encoder, controls, burst)
        finally:
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait(timeout=5)
        if process.returncode != 0:
            raise RuntimeError(f"PSXseecon exited with code {process.returncode}; see {log}")
        if burst:
            check_burst_log(log, encoder, delta)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    executable = Path(__file__).resolve().parents[1] / "x64" / "Production" / "PSXseecon.exe"
    parser.add_argument("--psxseecon", type=Path, default=executable)
    parser.add_argument(
        "--burst", action="store_true",
        help=f"send {BURST_CLICKS} fast clicks in each direction and check coalescing",
    )
    parser.add_argument(
        "--encoders", choices=tuple(ENCODERS), nargs="+", default=("HDG",),
        help="encoders to check (default: HDG). VS may engage V/S in the running simulator.",
    )
    args = parser.parse_args()
    executable = args.psxseecon.resolve(strict=True)

    builds = Path(__file__).resolve().parent / "build"
    builds.mkdir(exist_ok=True)
    for name in args.encoders:
        check_encoder(executable, builds, ENCODERS[name], args.burst)


if __name__ == "__main__":
    main()
