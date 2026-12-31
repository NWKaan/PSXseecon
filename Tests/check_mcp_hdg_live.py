"""Check real MCP encoder round trips against Aerowinx on localhost:10747."""

import argparse
from collections import namedtuple
from pathlib import Path
import re
import socket
import struct
import subprocess
import tempfile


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


def simulate_encoder(listener, encoder, controls):
    connection, _ = listener.accept()
    with connection:
        connection.settimeout(12)
        with connection.makefile("rb") as messages:
            for line in messages:
                if line.startswith(b"Arn.Inicio:"):
                    registered = {int(number) for number in line.strip().split(b":")[1:-1]}
                    if registered != controls:
                        raise RuntimeError(f"Unexpected SIOC registration: {line!r}")
                    break
            else:
                raise RuntimeError("PSXseecon disconnected before registering SIOC variables")

            for control in sorted(controls):
                send_update(connection, control, 0)
            packed = wait_for_display(messages, encoder)
            if encoder.name == "VS" and packed == FIVE_DIGIT_BLANK:
                print("Engaging V/S through the simulated SIOC button", flush=True)
                send_update(connection, VS_MODE_SWITCH, 1)
                packed = wait_for_display(messages, encoder)

            initial = decode_display(packed, encoder)
            expected = (initial + 1) % 360 if encoder.name == "HDG" else initial + 1
            previous = initial
            for update, expected_value in ((-1, expected), (1, initial)):
                send_update(connection, encoder.control, update)
                value = decode_display(wait_for_display(messages, encoder), encoder)
                if value != expected_value:
                    actual = format_value(encoder, value)
                    expected_text = format_value(encoder, expected_value)
                    raise RuntimeError(f"{encoder.name}: expected {expected_text}, got {actual}")
                print(
                    f"SIOC {encoder.control}={update}: {encoder.name} "
                    f"{format_value(encoder, previous)} -> {format_value(encoder, value)}",
                    flush=True,
                )
                previous = value
            connection.sendall(b"Arn.Fin:\r\n")


def check_encoder(executable, builds, encoder):
    directory = Path(tempfile.mkdtemp(prefix=f"{encoder.name.lower()}-round-trip-", dir=builds))
    print(f"{encoder.name} PSXseecon log: {directory / 'Log.txt'}", flush=True)

    controls = {encoder.control}
    if encoder.name == "VS":
        controls.add(VS_MODE_SWITCH)

    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(12)
        write_config(directory, listener.getsockname()[1], encoder, controls)
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        process = subprocess.Popen([str(executable)], cwd=str(directory), startupinfo=startup)
        try:
            simulate_encoder(listener, encoder, controls)
        finally:
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait(timeout=5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    executable = Path(__file__).resolve().parents[1] / "x64" / "Production" / "PSXseecon.exe"
    parser.add_argument("--psxseecon", type=Path, default=executable)
    parser.add_argument(
        "--encoders", choices=tuple(ENCODERS), nargs="+", default=("HDG",),
        help="encoders to check (default: HDG). VS may engage V/S in the running simulator.",
    )
    args = parser.parse_args()
    executable = args.psxseecon.resolve(strict=True)

    builds = Path(__file__).resolve().parent / "build"
    builds.mkdir(exist_ok=True)
    for name in args.encoders:
        check_encoder(executable, builds, ENCODERS[name])


if __name__ == "__main__":
    main()
