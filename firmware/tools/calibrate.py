#!/usr/bin/env python3
"""Калибровка внутреннего RC-генератора кубика rev 1.2 по UART.

Открытие порта сбрасывает МК через DTR; первые 2 с после старта прошивка слушает RX.
Скрипт 3 с шлёт поток 0x55 на 9600 бод, затем ждёт ответ "OSCCAL=<n>".

Использование: python3 tools/calibrate.py /dev/cu.usbserial-XXXX
"""

import sys
import time

try:
    import serial
except ImportError:
    sys.exit("нужен pyserial: pip3 install pyserial")

BAUD = 9600
SEND_S = 3.0
REPLY_TIMEOUT_S = 3.0


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__.strip().splitlines()[-1], file=sys.stderr)
        return 2

    with serial.Serial(sys.argv[1], BAUD, timeout=0.1) as port:
        port.reset_input_buffer()
        chunk = b"\x55" * 64
        end = time.monotonic() + SEND_S
        while time.monotonic() < end:
            port.write(chunk)
        port.flush()
        port.reset_input_buffer()

        end = time.monotonic() + REPLY_TIMEOUT_S
        buf = b""
        while time.monotonic() < end:
            buf += port.read(64)
            for line in buf.split(b"\n"):
                text = line.strip().decode("ascii", errors="replace")
                if text.startswith("OSCCAL="):
                    print(text)
                    return 0

    print("ответа нет: проверьте адаптер, порт и что прошивка rev 1.2 загружена", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
