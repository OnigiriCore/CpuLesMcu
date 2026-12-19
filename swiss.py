"""Encode one complete Wire16 transaction. Never split it across CS pulses."""
import struct


def encode(gpio, *duty):
    """Integer duty in units of 1/65536. Omitted channels go to zero."""
    if type(gpio) is not int or not 0 <= gpio <= 65535 or len(duty) > 6:
        raise ValueError("GPIO or channel count")
    if any(type(x) is not int or not 0 <= x <= 0xfff0 or x % 16 for x in duty):
        raise ValueError("use multiples of 16 from 0 through 65520")
    a, b, c, d, e, f = duty + (0,) * (6-len(duty))
    return struct.pack(">8H", f, a, b, c, d, e, gpio, (a & 0xff00) | (b >> 8))


def validate(frame):
    if len(frame) != 16:
        raise ValueError("expected 16 bytes")
    f, a, b, c, d, e, g, _ = struct.unpack(">8H", frame)
    if encode(g, a, b, c, d, e, f) != frame:
        raise ValueError("inconsistent duty or echo")
    return g, (a, b, c, d, e, f)


if __name__ == "__main__":
    import sys
    data = encode(*(int(x, 0) for x in sys.argv[1:]))
    print(data.hex(" ", 2))
