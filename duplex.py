"""Generate and decode duplex85 transactions. No physical I/O."""
import argparse
from dataclasses import dataclass
from struct import Struct

WIRE = Struct(">64I")
BOOT = 0x50494E31
END = 0x454E4431
ALL = (1 << 85) - 1
MASK = (0xffff, 0xffe5, 0xfffc, 0xfff1, 0x07ff, 0x0f60, 0x03f7, 7)
LANES = [(i, 1 << b) for i, m in enumerate(MASK) for b in range(16) if m >> b & 1]


def split(value):
    if not 0 <= value <= ALL:
        raise ValueError("expected unsigned 85-bit value")
    banks = [0] * 8
    for k, (i, bit) in enumerate(LANES):
        if value >> k & 1:
            banks[i] |= bit
    return banks


def join(banks):
    return sum(1 << k for k, (i, bit) in enumerate(LANES) if banks[i] & bit)


@dataclass(frozen=True)
class State:
    drive: int = 0
    latch: int = 0

    def update(self, mask, drive, latch):
        for v in (mask, drive, latch):
            split(v)
        return State((self.drive & ~mask) | (drive & mask),
                     (self.latch & ~mask) | (latch & mask))


def command(old, new, tag):
    if not 0 < tag < 2**32:
        raise ValueError("nonzero 32-bit next tag required")
    # Keep existing outputs only where they remain outputs. Update all
    # latches before enabling any new driver. Hardware forces reserved bits.
    release = split(ALL ^ (old.drive & new.drive))
    enable = split(ALL ^ new.drive)
    return WIRE.pack(*release, *split(new.latch), *enable, tag, *([0] * 39))


def check(mosi, miso, expected_tag, previous=None):
    if len(mosi) != WIRE.size or len(miso) != WIRE.size:
        raise ValueError("length error, reset")
    sent, reply = WIRE.unpack(mosi), WIRE.unpack(miso)
    if reply[0] != expected_tag or reply[39] != END or sent[24] in (0, expected_tag):
        raise ValueError("tag/alignment error, reset")
    if reply[40:] != sent[:24]:
        raise ValueError("staged data mismatch, reset")
    # After boot, the first frame has no valid pad sample.
    if previous is None:
        return None
    actual = State(ALL ^ join(reply[3:39:5]), join(reply[2:39:5]))
    if actual != previous:
        raise ValueError("prior LAT/TRIS mismatch, reset")
    return join(reply[1:39:5])


class Fixture:
    """Use only immediately after target reset. Supply blocking hardware callbacks.

    transfer(bytes) must return exactly one paced frame, including drain time.
    step() must emit exactly one complete RF7 pulse with both guards.
    On any exception reset the target and construct a fresh Fixture.
    """
    def __init__(self, transfer, step=None):
        self.transfer, self.step = transfer, step
        self.old, self.prior, self.tag = State(), None, BOOT
        self.locked = False

    def _cycle(self, new):
        if self.locked:
            raise RuntimeError("reset fixture and device")
        self.locked = True
        tag = (self.tag + 1) & 0xffffffff or 1
        wire = command(self.old, new, tag)
        pads = check(wire, self.transfer(wire), self.tag, self.prior)
        self.prior = self.old
        self.tag = tag
        self.locked = False
        return pads

    def read(self):
        # Sample at the end of the first frame, retrieve it in the second.
        self._cycle(self.old)
        return self._cycle(self.old)

    def write(self, mask, drive, latch):
        if self.step is None:
            raise RuntimeError("STEP unavailable")
        new = self.old.update(mask, drive, latch)
        if self.prior is None:
            self.read()
        self._cycle(new)
        self.locked = True
        for _ in range(24):
            self.step()
        self.old = new
        self.locked = False
        return self.read()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("old_drive", "old_latch", "mask", "drive", "latch", "tag"):
        p.add_argument(name, type=lambda x: int(x, 0))
    a = p.parse_args()
    old = State(a.old_drive, a.old_latch)
    new = old.update(a.mask, a.drive, a.latch)
    print(command(old, new, a.tag).hex())


if __name__ == "__main__":
    main()
