#!/usr/bin/env python3
"""Capture the DE10-Nano UART and relay stdin with controlled pacing."""
import argparse
import os
import select
import sys
import termios
import time
import tty

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("log")
parser.add_argument("--device", default="/dev/ttyUSB0")
parser.add_argument("--interrupt-autoboot", action="store_true")
args = parser.parse_args()
port = os.open(args.device, os.O_RDWR | os.O_NOCTTY)
tty.setraw(port)
settings = termios.tcgetattr(port)
settings[4] = settings[5] = termios.B115200
settings[2] |= termios.CLOCAL | termios.CREAD
settings[2] &= ~termios.CRTSCTS
termios.tcsetattr(port, termios.TCSANOW, settings)
with open(args.log, "ab", buffering=0) as log:
    inputs = [port, sys.stdin.fileno()]
    recent = b""
    while True:
        ready, _, _ = select.select(inputs, [], [])
        if port in ready:
            data = os.read(port, 4096)
            log.write(data)
            recent = (recent + data)[-160:]
            if args.interrupt_autoboot and b"Hit any key to stop autoboot:" in recent:
                os.write(port, b" ")
                args.interrupt_autoboot = False
            sys.stdout.buffer.write(data)
            sys.stdout.buffer.flush()
        if sys.stdin.fileno() in ready:
            data = os.read(sys.stdin.fileno(), 4096)
            if not data:
                inputs.remove(sys.stdin.fileno())
            for byte in data:
                os.write(port, bytes((13 if byte == 10 else byte,)))
                time.sleep(0.008)
