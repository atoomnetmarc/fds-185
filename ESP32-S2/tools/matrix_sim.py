#!/usr/bin/env python3
"""Compare the bitbang and I2S LCD matrix scan at signal level."""

WIDTH = 48
HEIGHT = 80
ROWS = 16
SHIFT_ROW_SIZE = WIDTH * HEIGHT // ROWS // 8
DATA_WORDS = SHIFT_ROW_SIZE * 8
LATCH_WORDS = 4
DISPLAY_WORDS = 600
WORDS_PER_ROW = DATA_WORDS + LATCH_WORDS + DISPLAY_WORDS
DMA_CLOCK_HZ = 5_000_000


def byte_address(x, y):
    y_invert = HEIGHT - 1 - y
    x_invert = WIDTH - 1 - x
    shift_row = y_invert % ROWS
    byte_offset_y = (y_invert // ROWS) * (WIDTH // 8)
    byte_offset_x = (x_invert // 8) % WIDTH
    return shift_row * SHIFT_ROW_SIZE + byte_offset_x + byte_offset_y


def row_address(row):
    address = 7 - row
    return {
        "RSA": bool(address & 0b0001),
        "RSB": bool(address & 0b0010),
        "RSC": bool(address & 0b0100),
        "RSU6CS": bool(address & 0b1000),
        "RSU3CS": not bool(address & 0b1000),
    }


def address_bits(row):
    bits = 0
    for name, bit in (("RSA", 3), ("RSB", 4), ("RSC", 5), ("RSU3CS", 6), ("RSU6CS", 7)):
        if row_address(row)[name]:
            bits |= 1 << bit
    return bits


def make_buffer(points):
    buffer = bytearray(SHIFT_ROW_SIZE * ROWS)
    for x, y in points:
        buffer[byte_address(x, y)] |= 1 << (7 - (x % 8))
    return buffer


def bitbang_row(row, buffer):
    """One row as the original SPI bitbang scan produces it."""
    address = row_address(row)
    data = [bool(buffer[row * SHIFT_ROW_SIZE + i // 8] & (1 << (i % 8))) for i in range(DATA_WORDS)]
    return {"data": data, "address": address, "strobe": True, "oe": False}


def i2s_row(row, buffer):
    """One row as the I2S LCD word stream produces it."""
    bits = address_bits(row)
    words = []
    for i in range(DATA_WORDS):
        word = bits | (1 << 2)
        if buffer[row * SHIFT_ROW_SIZE + i // 8] & (1 << (i % 8)):
            word |= 1
        words.append(word)
    for _ in range(LATCH_WORDS):
        words.append(bits | (1 << 2) | (1 << 1))
    for _ in range(DISPLAY_WORDS):
        words.append(bits)
    return {
        "data": [bool(word & 1) for word in words[:DATA_WORDS]],
        "address": row_address(row),
        "strobe": bool(words[DATA_WORDS] & (1 << 1)),
        "oe": bool(words[DATA_WORDS + LATCH_WORDS] & (1 << 2)),
    }


def render(rows_signals):
    """Render which LEDs light up given per-row decoded signals."""
    lit = set()
    for row, signals in enumerate(rows_signals):
        if signals["oe"]:
            continue
        for i, on in enumerate(signals["data"]):
            if on:
                x = WIDTH - 1 - (i // 8) % WIDTH
                y = (row % 8) * 8 + (7 - i % 8)
                lit.add((x, y))
    return lit


def main():
    points = [(5, 7)]
    buffer = make_buffer(points)
    row = byte_address(*points[0]) // SHIFT_ROW_SIZE
    print(f"Test pattern: one LED at {points}")
    print(f"Shift row: {row}")
    print()

    bitbang = [bitbang_row(r, buffer) for r in range(ROWS)]
    i2s = [i2s_row(r, buffer) for r in range(ROWS)]

    print("bitbang row", row)
    print("  lit bit positions:", [i for i, on in enumerate(bitbang[row]["data"]) if on])
    print("  address:", bitbang[row]["address"])
    print("  strobe:", bitbang[row]["strobe"], "oe:", bitbang[row]["oe"])
    print()
    print("I2S row", row)
    print("  lit bit positions:", [i for i, on in enumerate(i2s[row]["data"]) if on])
    print("  address:", i2s[row]["address"])
    print("  strobe:", i2s[row]["strobe"], "oe:", i2s[row]["oe"])
    print()
    print("data streams equal:", bitbang[row]["data"] == i2s[row]["data"])
    print("addresses equal:", bitbang[row]["address"] == i2s[row]["address"])
    print()
    print("bitbang lit LEDs:", sorted(render(bitbang)))
    print("I2S lit LEDs:    ", sorted(render(i2s)))
    print()
    print("Timing comparison per row:")
    print(f"  bitbang: 240 bits at 5 MHz = {240 / 5e6 * 1e6:.1f} us shift, 1 ms row period")
    print(f"  I2S:     {WORDS_PER_ROW} words at {DMA_CLOCK_HZ / 1e6:.0f} MHz = {WORDS_PER_ROW / DMA_CLOCK_HZ * 1e6:.1f} us row period")
    print(f"  bitbang OE low: ~{1000 - 48:.0f} us ({(1000 - 48) / 1000 * 100:.1f}% duty)")
    print(f"  I2S OE low:     {DISPLAY_WORDS / DMA_CLOCK_HZ * 1e6:.1f} us ({DISPLAY_WORDS / WORDS_PER_ROW * 100:.1f}% duty)")
    print(f"  bitbang STROBE high: ~1 us")
    print(f"  I2S STROBE high:     {LATCH_WORDS / DMA_CLOCK_HZ * 1e6:.1f} us")


if __name__ == "__main__":
    main()
