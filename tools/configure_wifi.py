#!/usr/bin/env python3
"""Set or erase the StopWatch Wi-Fi settings over its USB serial port."""

import argparse
import getpass
import json
import os
import string
import subprocess
import sys
import time
import warnings


def load_serial():
    try:
        import serial
    except ModuleNotFoundError:
        env = {**os.environ, "PLATFORMIO_SETTING_ENABLE_TELEMETRY": "no"}
        info = subprocess.check_output(["pio", "system", "info", "--json-output"], text=True, env=env)
        python = json.loads(info)["python_exe"]["value"]
        if os.path.abspath(python) == os.path.abspath(sys.executable):
            raise RuntimeError("PlatformIO's Python has no pyserial package.") from None
        os.execv(python, [python, __file__, *sys.argv[1:]])
    return serial


def read_wifi_command():
    if not sys.stdin.isatty():
        raise ValueError("Enter the Wi-Fi settings in an interactive terminal.")
    ssid = input("Wi-Fi SSID: ").encode("utf-8")
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        password = getpass.getpass("Wi-Fi password (blank for open networks): ").encode("utf-8")
    if not 1 <= len(ssid) <= 32 or b"\x00" in ssid or b"\x00" in password:
        raise ValueError("Enter a 1–32 byte SSID.")
    if password and not 8 <= len(password) <= 63:
        if len(password) != 64 or not all(chr(byte) in string.hexdigits for byte in password):
            raise ValueError("Enter an 8–63 byte password or a 64-character hexadecimal key.")
    return f"CW WIFI {ssid.hex()} {password.hex()}\n".encode("ascii")


def detect_port():
    from serial.tools import list_ports

    candidates = [port.device for port in list_ports.comports() if (port.vid, port.pid) == (0x303A, 0x1001)]
    if len(candidates) != 1:
        raise ValueError("Connect one StopWatch by USB, or specify its serial port explicitly.")
    return candidates[0]


def send_command(port, command, expected_reply):
    port.write(b"\n" + command)
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        line = port.readline().strip()
        if line == expected_reply:
            return
        if line == b"CW WIFI ERROR":
            raise RuntimeError("StopWatch rejected the settings or needs the updated v0.05 firmware.")
    raise RuntimeError("StopWatch did not reply. Check the USB cable and close any serial monitor.")


def configure(serial, port_name, clear):
    with serial.Serial(baudrate=115200, timeout=0.25, write_timeout=2, exclusive=True) as port:
        port.port = port_name
        port.dtr = False
        port.rts = False
        port.open()
        port.reset_input_buffer()
        if clear:
            send_command(port, b"CW WIFI CLEAR\n", b"CW WIFI OK")
            return

        send_command(port, b"CW WIFI SETUP\n", b"CW WIFI READY")
        print("StopWatch is ready. Enter the settings for a 2.4 GHz Wi-Fi network below.")
        try:
            send_command(port, read_wifi_command(), b"CW WIFI OK")
        except (ValueError, RuntimeError, KeyboardInterrupt, EOFError, getpass.GetPassWarning):
            try:
                port.write(b"\nCW WIFI CANCEL\n")
            except OSError:
                pass
            raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", nargs="?", help="StopWatch serial port (automatically detected if omitted)")
    parser.add_argument("--clear", action="store_true", help="Erase the saved settings and return to DEMO")
    args = parser.parse_args()
    try:
        serial = load_serial()
        if not args.clear and not sys.stdin.isatty():
            raise ValueError("Enter the Wi-Fi settings in an interactive terminal.")
        configure(serial, args.port or detect_port(), args.clear)
    except (KeyboardInterrupt, EOFError):
        parser.exit(1, "Wi-Fi setup cancelled.\n")
    except (OSError, ValueError, RuntimeError, getpass.GetPassWarning, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
    print("Wi-Fi settings cleared." if args.clear else "Wi-Fi settings saved. StopWatch is connecting.")


if __name__ == "__main__":
    main()
