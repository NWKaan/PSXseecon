"""Exercise the Production executable in list mode and with local PSX and SIOC servers."""

from collections import deque
from contextlib import contextmanager, ExitStack
import ctypes
from ctypes import wintypes
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import unittest

from check_mcp_hdg_live import ENCODERS, send_update, write_ssi_file


EXECUTABLE = Path(__file__).resolve().parents[1] / "x64" / "Production" / "PSXseecon.exe"
PSX_PORT = 10747
TIMEOUT = 8
CONNECTION_CHECK_TIMEOUT = 18
HDG = ENCODERS["HDG"]


def bind_server(stack, port):
    listener = stack.enter_context(socket.socket())
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
    try:
        listener.bind(("127.0.0.1", port))
    except OSError as error:
        raise RuntimeError(f"Could not bind the test server on 127.0.0.1:{port}: {error}") from error
    listener.settimeout(TIMEOUT)
    return listener


class Peer:
    def __init__(self, stack, name, listener):
        self.name = name
        try:
            connection, _ = listener.accept()
        except socket.timeout as error:
            raise AssertionError(f"PSXseecon did not connect to {name}") from error
        self.connection = stack.enter_context(connection)
        self.connection.settimeout(TIMEOUT)
        self.messages = stack.enter_context(connection.makefile("rb"))

    def send(self, data):
        self.connection.sendall(data)

    def disconnect(self):
        self.messages.close()
        self.connection.close()

    def expect_line(self, expected, timeout=TIMEOUT):
        deadline = time.monotonic() + timeout
        recent = deque(maxlen=8)
        while time.monotonic() < deadline:
            self.connection.settimeout(max(0.001, deadline - time.monotonic()))
            try:
                line = self.messages.readline()
            except socket.timeout:
                break
            finally:
                self.connection.settimeout(TIMEOUT)
            if line == expected:
                return
            if not line:
                break
            recent.append(line)
        raise AssertionError(f"{self.name} did not receive {expected!r}; recent lines: {list(recent)!r}")

    def expect_eof(self):
        line = self.messages.readline()
        if line:
            raise AssertionError(f"{self.name} expected EOF, received {line!r}")

    def expect_sioc_updates(self, expected):
        remaining = deque(expected)
        while remaining:
            line = self.messages.readline()
            if not line.startswith(b"Arn.Resp:"):
                raise AssertionError(f"SIOC expected {remaining[0]!r}, received {line!r}")
            for field in line.rstrip().split(b":")[1:-1]:
                number, _, value = field.partition(b"=")
                actual = (int(number), int(value))
                if not remaining or actual != remaining[0]:
                    wanted = remaining[0] if remaining else None
                    raise AssertionError(f"SIOC expected {wanted!r}, received {actual!r}")
                remaining.popleft()


def close_main_window(pid):
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.EnumWindows.argtypes = (callback_type, wintypes.LPARAM)
    user32.EnumWindows.restype = wintypes.BOOL
    user32.GetWindowThreadProcessId.argtypes = (wintypes.HWND, ctypes.POINTER(wintypes.DWORD))
    user32.GetWindowThreadProcessId.restype = wintypes.DWORD
    user32.GetClassNameW.argtypes = (wintypes.HWND, wintypes.LPWSTR, ctypes.c_int)
    user32.GetClassNameW.restype = ctypes.c_int
    user32.PostMessageW.argtypes = (wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM)
    user32.PostMessageW.restype = wintypes.BOOL

    windows = []

    @callback_type
    def find_window(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid:
            name = ctypes.create_unicode_buffer(64)
            user32.GetClassNameW(window, name, len(name))
            if name.value == "PSXseecon":
                windows.append(window)
        return True

    if not user32.EnumWindows(find_window, 0):
        raise ctypes.WinError(ctypes.get_last_error())
    if len(windows) != 1:
        raise AssertionError(f"Expected one PSXseecon main window for PID {pid}; found {len(windows)}")
    wm_close = 0x0010
    if not user32.PostMessageW(windows[0], wm_close, 0, 0):
        raise ctypes.WinError(ctypes.get_last_error())


def stop_process(process):
    if process.poll() is None:
        process.kill()
    process.wait(timeout=TIMEOUT)


class ApplicationIntegrationTest(unittest.TestCase):
    def start_application(self, stack, directory):
        self.assertTrue(EXECUTABLE.is_file(), f"Build Production | x64 first: {EXECUTABLE}")
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = subprocess.SW_HIDE
        process = subprocess.Popen([str(EXECUTABLE)], cwd=str(directory), startupinfo=startup)
        stack.callback(stop_process, process)
        return process

    def start_network_application(
        self, stack, sioc_port, controls, displays, *, psx_port=None, monitor_psx_out=False, extra_config="",
    ):
        directory = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix="psxseecon-test-")))
        psx_port_setting = f"PSX_PORT={psx_port}\n" if psx_port is not None else ""
        psx_monitor_setting = "MONITOR_PSX_OUT=1\n" if monitor_psx_out else ""
        write_ssi_file(directory / "Integration.ssi", controls | displays)
        (directory / "PSXseecon.cfg").write_text(
            "CONFIG_FILE=Integration.ssi\n"
            "IOCP_HOSTADDRESS=127.0.0.1\n"
            f"IOCP_port={sioc_port}\n"
            f"PSX_HOSTADDRESS=127.0.0.1\n{psx_port_setting}{psx_monitor_setting}{extra_config}",
            encoding="ascii",
        )
        return self.start_application(stack, directory), directory / "Log.txt"

    @contextmanager
    def running_application(
        self, late_peer=None, extra_controls=(), initial_psx=b"", initial_outputs=(), *,
        custom_psx_port=False, monitor_psx_out=False,
    ):
        with ExitStack() as stack:
            listeners = {"SIOC": bind_server(stack, 0), "PSX": bind_server(stack, 0 if custom_psx_port else PSX_PORT)}
            for name, listener in listeners.items():
                if name != late_peer:
                    listener.listen(1)
            sioc_port = listeners["SIOC"].getsockname()[1]
            psx_port = listeners["PSX"].getsockname()[1] if custom_psx_port else None
            controls = {HDG.control, *extra_controls}
            displays = {HDG.display, *(number for number, _ in initial_outputs)}
            process, log = self.start_network_application(
                stack, sioc_port, controls, displays, psx_port=psx_port, monitor_psx_out=monitor_psx_out,
            )
            try:
                peers = {
                    name: Peer(stack, name, listener)
                    for name, listener in listeners.items() if name != late_peer
                }
                if late_peer:
                    self.wait_for_repeated_refusal(process, log, late_peer)
                    listeners[late_peer].listen(1)
                    peers[late_peer] = Peer(stack, late_peer, listeners[late_peer])
                sioc, psx = peers["SIOC"], peers["PSX"]
                registration = "".join(f"{number}:" for number in sorted(controls))
                sioc.expect_line(f"Arn.Inicio:{registration}\r\n".encode("ascii"))
                send_update(sioc.connection, HDG.control, 0)
                psx.send(initial_psx + b"Qi12=1\r\nQi36=1\r\nQi33=273\r\n")
                if initial_outputs:
                    sioc.expect_sioc_updates([*initial_outputs, (HDG.display, 0x273)])
                else:
                    sioc.expect_line(f"Arn.Resp:{HDG.display}={0x273}:\r\n".encode("ascii"))
                yield process, psx, sioc, log
            except Exception:
                if log.is_file():
                    lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
                    print("\nPSXseecon Log.txt:\n" + "\n".join(lines[-30:]), file=sys.stderr)
                raise

    def wait_for_repeated_refusal(self, process, log, peer):
        deadline = time.monotonic() + TIMEOUT
        message = f"To{peer} not detected (connection refused)"
        while time.monotonic() < deadline:
            if log.read_text(encoding="utf-8", errors="replace").count(message) >= 2:
                return
            self.assertIsNone(process.poll(), f"PSXseecon exited while waiting for {peer}")
            time.sleep(0.05)
        self.fail(f"PSXseecon did not retry connecting to {peer}")

    def assert_exited(self, process, log, reason, *, exit_code=0):
        self.assertEqual(process.wait(timeout=TIMEOUT), exit_code, reason)
        lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
        self.assertTrue(any(line.endswith(f"Exiting: {reason}") for line in lines), reason)

    def test_sioc_list_waits_before_exiting(self):
        with ExitStack() as stack:
            directory = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix="psxseecon-test-")))
            (directory / "PSXseecon.cfg").write_text("LIST_SIOC_VARS=1\n", encoding="ascii")
            process = self.start_application(stack, directory)
            log = directory / "Log.txt"
            deadline = time.monotonic() + TIMEOUT
            while time.monotonic() < deadline:
                if log.is_file() and "SIOC_variables_by_Qcode.txt written, with " in log.read_text(
                    encoding="utf-8", errors="replace"
                ):
                    break
                self.assertIsNone(process.poll(), "PSXseecon exited before reporting list generation")
                time.sleep(0.05)
            else:
                self.fail("PSXseecon did not report list generation")

            with self.assertRaises(subprocess.TimeoutExpired):
                process.wait(timeout=4.5)
            self.assert_exited(process, log, "E_SIOC_LIST_COMPLETE")
            self.assertGreater((directory / "SIOC_variables_by_Qcode.txt").stat().st_size, 0)

    def test_startup_routes_heading_and_window_close_notifies_both_servers(self):
        with self.running_application() as (process, psx, sioc, log):
            send_update(sioc.connection, HDG.control, -1)
            psx.expect_line(b"Qh78=1\r\n")
            psx.send(b"Qi33=274\r\n")
            sioc.expect_line(f"Arn.Resp:{HDG.display}={0x274}:\r\n".encode("ascii"))

            self.close_application(process, psx, sioc, log)

    def test_connects_to_the_configured_psx_port(self):
        with self.running_application(custom_psx_port=True) as (process, psx, sioc, log):
            psx_port = psx.connection.getsockname()[1]
            self.assertNotEqual(psx_port, PSX_PORT)
            self.assertIn(f"PSX_port={psx_port}", log.read_text(encoding="utf-8"))

            send_update(sioc.connection, HDG.control, -1)
            psx.expect_line(b"Qh78=1\r\n")
            self.close_application(process, psx, sioc, log)

    def test_announces_the_configured_client_name_when_psx_connects_before_sioc(self):
        with ExitStack() as stack:
            offline_sioc = bind_server(stack, 0)
            psx_listener = bind_server(stack, 0)
            psx_listener.listen(1)
            process, log = self.start_network_application(
                stack, offline_sioc.getsockname()[1], {HDG.control}, {HDG.display},
                psx_port=psx_listener.getsockname()[1],
                extra_config="PSX_CLIENT_ID=PSC1\nPSX_CLIENT_DESCRIPTION=PSXseecon Captain\n",
            )
            psx = Peer(stack, "PSX", psx_listener)
            self.assertEqual(psx.messages.readline(), b"clientName=PSC1:PSXseecon Captain\r\n")

            close_main_window(process.pid)
            self.assertEqual(psx.messages.readline(), b"exit\r\n")
            self.assert_exited(process, log, "E_USER_CLOSE")
            psx.expect_eof()

    def test_strobe_switch_updates_are_sent_in_separate_psx_batches(self):
        strobe = 1180
        expected_batches = []
        with self.running_application(
            extra_controls=(strobe,), initial_psx=b"Qh180=1\r\n",
            custom_psx_port=True, monitor_psx_out=True,
        ) as (process, psx, sioc, log):
            for value in (0, 1, 0, 1):
                command = f"Qh180={value}"
                send_update(sioc.connection, strobe, value)
                self.assertEqual(psx.messages.readline(), f"{command}\r\n".encode("ascii"))
                expected_batches.append(f"> {command}")

            self.close_application(process, psx, sioc, log)

            # Only the first command in each PSX send batch has the > prefix.
            strobe_commands = [
                line for line in log.read_text(encoding="utf-8").splitlines()
                if line.startswith(("> Qh180=", "Qh180="))
            ]
            self.assertEqual(strobe_commands, expected_batches)

    def test_startup_waits_for_each_valid_sioc_switch_value_before_resending(self):
        storm_light, adf_option = 1006, 5002
        with self.running_application(
            extra_controls=(storm_light, adf_option),
            initial_psx=b"Qh6=1\r\nQi2=1\r\n",
        ) as (process, psx, sioc, log):
            # The first heading output confirms the startup batch was processed.
            sioc.send(b"Arn.Resp:1006=2:5002=bad:5002=2:1078=-1:\r\n")
            self.assertEqual(psx.messages.readline(), b"Qh78=1\r\n")

            psx.send(b"Qh6=1\r\nQi2=1\r\nQi33=274\r\n")
            sioc.expect_line(f"Arn.Resp:{HDG.display}={0x274}:\r\n".encode("ascii"))
            send_update(sioc.connection, storm_light, 1)
            self.assertEqual(psx.messages.readline(), b"Qh6=1\r\n")

            # The Qh switch can take precedence while the Qi switch is still unknown.
            psx.send(b"Qh6=0\r\nQi2=1\r\nQi33=275\r\n")
            sioc.expect_line(f"Arn.Resp:{HDG.display}={0x275}:\r\n".encode("ascii"))
            self.assertEqual(psx.messages.readline(), b"Qh6=1\r\n")
            send_update(sioc.connection, adf_option, 1)
            self.assertEqual(psx.messages.readline(), b"Qi2=1\r\n")

            psx.send(b"Qi2=0\r\n")
            self.assertEqual(psx.messages.readline(), b"Qi2=1\r\n")
            self.close_application(process, psx, sioc, log)

    def test_startup_keeps_psx_axes_and_breakers_until_valid_sioc_values(self):
        elevator, breaker = 3708, 4002
        with self.running_application(
            extra_controls=(elevator, breaker),
            initial_psx=b"Qs120=123;456;789\r\nQs4=NYBNyBnnnnnnn\r\n",
        ) as (process, psx, sioc, log):
            # The encoder response proves both earlier invalid SIOC updates were processed.
            sioc.send(f"Arn.Resp:{elevator}=bad:{breaker}=2:{HDG.control}=-1:\r\n".encode("ascii"))
            self.assertEqual(psx.messages.readline(), b"Qh78=1\r\n")

            send_update(sioc.connection, elevator, 0)
            self.assertEqual(psx.messages.readline(), b"Qs120=0;456;789\r\n")
            send_update(sioc.connection, breaker, 0)
            self.assertEqual(psx.messages.readline(), b"Qs4=NYbNyBnnnnnnn\r\n")

            self.close_application(process, psx, sioc, log)

    def close_application(self, process, psx, sioc, log):
        close_main_window(process.pid)
        psx.expect_line(b"exit\r\n")
        sioc.expect_line(b"Arn.Fin:\r\n")
        self.assert_exited(process, log, "E_USER_CLOSE")
        psx.expect_eof()
        sioc.expect_eof()

    def test_heading_burst_preserves_switch_order_and_encoder_steps(self):
        switch = 1006
        with self.running_application(extra_controls=(switch,)) as (process, psx, sioc, log):
            sioc.send(
                b"Arn.Resp:" + b"1078=-1:" * 40 + b"1006=1:"
                + b"1078=1:" * 35 + b"1006=0:\r\n"
            )
            for expected, switch_command in ((40, b"Qh6=1\r\n"), (-35, b"Qh6=0\r\n")):
                total = 0
                while True:
                    line = psx.messages.readline()
                    if line == switch_command:
                        break
                    self.assertTrue(line.startswith(b"Qh78="), line)
                    step = int(line.partition(b"=")[2])
                    self.assertGreater(step * expected, 0)
                    self.assertLessEqual(abs(step), 16)
                    total += step
                    self.assertLessEqual(abs(total), abs(expected))
                self.assertEqual(total, expected)
            self.close_application(process, psx, sioc, log)

    def test_large_valid_psx_bursts_keep_every_update_in_order(self):
        cabin_temperature, aircraft_height = 4890, 2219
        other_temperatures = "74;78,78;75,75;62,62;62,62;72,38;72,72;77,77;76,76;73,73;73,73;73,73;72,72;75;"

        def burst(height):
            messages = []
            outputs = []
            for i in range(512):
                temperature = 20 + i % 70
                messages.append(f"Qs432={temperature},{other_temperatures}\r\n")
                outputs.append((cabin_temperature, temperature))
                if i % 128 == 127:
                    messages.append(f"Qi219={height + i}\r\n")
                    outputs.append((aircraft_height, height + i))
            return "".join(messages).encode("ascii"), outputs

        initial_psx, initial_outputs = burst(1000)
        with self.running_application(initial_psx=initial_psx, initial_outputs=initial_outputs) as (process, psx, sioc, log):
            messages, outputs = burst(2000)
            psx.send(messages)
            sioc.expect_sioc_updates(outputs)
            self.close_application(process, psx, sioc, log)
            self.assertNotIn("System Error:", log.read_text(encoding="utf-8", errors="replace"))

    def test_invalid_psx_and_sioc_updates_are_logged_and_the_session_continues(self):
        with self.running_application() as (process, psx, sioc, log):
            psx.send(b"Qh78=bad\r\nQi33=bad\r\nQi33=274\r\n")
            sioc.expect_line(f"Arn.Resp:{HDG.display}={0x274}:\r\n".encode("ascii"))

            sioc.send(b"Arn.Resp:1078=:1077=1:1078=Fin:1078=-1:\r\n")
            psx.expect_line(b"Qh78=1\r\n")
            self.close_application(process, psx, sioc, log)

            contents = log.read_text(encoding="utf-8", errors="replace")
            for entry in (
                'Ignoring invalid PSX update "Qh78=bad": invalid numeric field',
                'Ignoring invalid PSX update "Qi33=bad": invalid numeric field',
                'Ignoring invalid SIOC update "1078=": missing value',
                'Ignoring invalid SIOC update "1077=1": variable is not registered',
                'Ignoring invalid SIOC update "1078=Fin": invalid integer value',
            ):
                self.assertIn(entry, contents)
            self.assertNotIn("System Error:", contents)

    def test_psx_server_can_start_late(self):
        with self.running_application(late_peer="PSX") as (process, psx, sioc, log):
            self.close_application(process, psx, sioc, log)

    def test_window_close_during_psx_retries_notifies_sioc(self):
        with ExitStack() as stack:
            sioc_listener = bind_server(stack, 0)
            sioc_listener.listen(1)
            # Reserve the PSX port without listening so every connection attempt is refused.
            offline_psx = bind_server(stack, 0)
            process, log = self.start_network_application(
                stack, sioc_listener.getsockname()[1], {HDG.control}, {HDG.display},
                psx_port=offline_psx.getsockname()[1],
            )
            sioc = Peer(stack, "SIOC", sioc_listener)
            sioc.expect_line(f"Arn.Inicio:{HDG.control}:\r\n".encode("ascii"))
            self.wait_for_repeated_refusal(process, log, "PSX")

            close_main_window(process.pid)
            sioc.expect_line(b"Arn.Fin:\r\n")
            self.assert_exited(process, log, "E_USER_CLOSE")
            sioc.expect_eof()

    def test_sioc_server_can_start_late(self):
        with self.running_application(late_peer="SIOC") as (process, psx, sioc, log):
            self.close_application(process, psx, sioc, log)

    def expect_connection_checks(self, psx, sioc):
        psx.expect_line(b"bang\r\n", timeout=CONNECTION_CHECK_TIMEOUT)
        sioc.expect_line(b"Arn.Inicio:\r\n", timeout=CONNECTION_CHECK_TIMEOUT)

    def test_bang_reply_corrects_only_switches_that_differ(self):
        storm_light, adf_option, breaker = 1006, 5002, 4002
        with self.running_application(
            extra_controls=(storm_light, adf_option, breaker),
            initial_psx=b"Qh6=1\r\nQi2=1\r\nQs4=NYBNyBnnnnnnn\r\n",
        ) as (process, psx, sioc, log):
            sioc.send(f"Arn.Resp:{storm_light}=1:{adf_option}=1:{breaker}=1:\r\n".encode("ascii"))
            for command in (b"Qh6=1\r\n", b"Qi2=1\r\n", b"Qs4=NYBNyBnnnnnnn\r\n"):
                self.assertEqual(psx.messages.readline(), command)

            self.expect_connection_checks(psx, sioc)
            sioc.send(b"Arn.Resp:\r\n")
            psx.send(b"Qh6=1\r\nQs4=NYBNyBnnnnnnn\r\nQi2=0\r\n")
            self.assertEqual(psx.messages.readline(), b"Qi2=1\r\n")

            psx.send(b"Qi2=1\r\nQh6=0\r\n")
            self.assertEqual(psx.messages.readline(), b"Qh6=1\r\n")
            self.close_application(process, psx, sioc, log)

    def test_psx_timeout_notifies_sioc_when_psx_leaves_tcp_open(self):
        with self.running_application() as (process, psx, sioc, log):
            self.expect_connection_checks(psx, sioc)
            # A fragment from PSX does not answer the check.
            psx.send(b"Qi33=")
            sioc.send(b"Arn.Vivo:\r\nArn.Resp:\r\n")
            sioc.expect_line(b"Arn.Vivo:\r\n")
            sioc.expect_line(b"Arn.Fin:\r\n")
            self.assert_exited(process, log, "E_PSX_TIMEOUT", exit_code=1)
            self.assertIn("PSX did not respond to the connection check", log.read_text(encoding="utf-8"))
            psx.expect_eof()
            sioc.expect_eof()

    def test_sioc_timeout_notifies_psx_when_sioc_leaves_tcp_open(self):
        with self.running_application() as (process, psx, sioc, log):
            self.expect_connection_checks(psx, sioc)
            psx.send(b"Qi33=273\r\n")
            psx.expect_line(b"exit\r\n")
            self.assert_exited(process, log, "E_IOCP_TIMEOUT", exit_code=1)
            self.assertIn("SIOC did not respond to the connection check", log.read_text(encoding="utf-8"))
            psx.expect_eof()
            sioc.expect_eof()

    def test_idle_connections_keep_running_when_both_servers_answer_checks(self):
        with self.running_application() as (process, psx, sioc, log):
            for heading in (274, 275):
                self.expect_connection_checks(psx, sioc)
                sioc.send(b"Arn.Vivo:\r\nArn.Resp:\r\n")
                sioc.expect_line(b"Arn.Vivo:\r\n")
                psx.send(f"Qi33={heading}\r\n".encode("ascii"))
                expected_display = int(str(heading), 16)
                sioc.expect_line(f"Arn.Resp:{HDG.display}={expected_display}:\r\n".encode("ascii"))

            send_update(sioc.connection, HDG.control, -1)
            psx.expect_line(b"Qh78=1\r\n")
            self.close_application(process, psx, sioc, log)

    def test_psx_tcp_disconnect_notifies_sioc(self):
        with self.running_application() as (process, psx, sioc, log):
            psx.disconnect()
            sioc.expect_line(b"Arn.Fin:\r\n")
            self.assert_exited(process, log, "E_PSX_CLOSE", exit_code=1)
            sioc.expect_eof()

    def test_sioc_tcp_disconnect_notifies_psx(self):
        with self.running_application() as (process, psx, sioc, log):
            sioc.disconnect()
            psx.expect_line(b"exit\r\n")
            self.assert_exited(process, log, "E_IOCP_CLOSE", exit_code=1)
            psx.expect_eof()

    def test_receive_line_limit_system_error_exits_with_failure(self):
        with self.running_application() as (process, psx, sioc, log):
            # A line that cannot fit within the TCP limit takes the system error path.
            psx.send(b"x" * (256 * 1024))
            psx.expect_line(b"exit\r\n")
            sioc.expect_line(b"Arn.Fin:\r\n")
            self.assert_exited(process, log, "E_SYSTEM_ERROR", exit_code=1)
            self.assertIn("System Error: ToPSX TCP receive line exceeds", log.read_text(encoding="utf-8"))

    def test_psx_exit_notifies_sioc_without_echo(self):
        with self.running_application() as (process, psx, sioc, log):
            psx.send(b"exit\r\n")
            sioc.expect_line(b"Arn.Fin:\r\n")
            self.assert_exited(process, log, "E_PSX_EXIT")
            psx.expect_eof()
            sioc.expect_eof()

    def test_sioc_fin_notifies_psx_without_echo(self):
        with self.running_application() as (process, psx, sioc, log):
            sioc.send(b"Arn.Fin:\r\n")
            psx.expect_line(b"exit\r\n")
            self.assert_exited(process, log, "E_IOCP_FIN")
            psx.expect_eof()
            sioc.expect_eof()


if __name__ == "__main__":
    unittest.main()
