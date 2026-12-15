"""将已固定资源嵌入构建产物，可选按固定块或整包做原始DEFLATE压缩。 / Embed pinned assets into build output, optionally with fixed-block or single-stream raw DEFLATE compression."""
import argparse
import hashlib
import pathlib
import struct
import zlib


def slice_pnsd_per_tier(data, per_tier):
    """从已校验的 PNSD 题库按档位截取前 N 题并重算头计数与 CRC32。 / Deterministically slice the first N puzzles per tier from a verified PNSD bank and recompute header count and CRC32."""
    if len(data) < 32 or data[:4] != b"PNSD":
        raise SystemExit("Invalid PNSD header")
    ver, rec_sz, count, reserved, stored_crc = struct.unpack("<HHIII", data[4:20])
    if ver != 1 or rec_sz != 48 or len(data) != 32 + count * rec_sz:
        raise SystemExit("Invalid PNSD layout")
    if (zlib.crc32(data[32:]) & 0xFFFFFFFF) != stored_crc:
        raise SystemExit("Source PNSD CRC mismatch")
    selected = bytearray()
    tier_counts = [0, 0, 0, 0]
    for idx in range(count):
        rec = data[32 + idx * rec_sz : 32 + (idx + 1) * rec_sz]
        tier = rec[41]
        if tier < 4 and tier_counts[tier] < per_tier:
            selected.extend(rec)
            tier_counts[tier] += 1
    if any(c != per_tier for c in tier_counts):
        raise SystemExit(f"Insufficient puzzles per tier: {tier_counts}")
    total = per_tier * 4
    new_crc = zlib.crc32(selected) & 0xFFFFFFFF
    header = struct.pack("<4sHHIII12s", b"PNSD", 1, rec_sz, total, 0, new_crc, b"\x00" * 12)
    return header + bytes(selected)


def emit_raw(data, symbol):
    """输出未压缩字节数组与SHA-256。 / Emit uncompressed byte array and SHA-256."""
    rows = ["#include <stddef.h>", "#include <stdint.h>", f"const uint8_t {symbol}_bytes[] = {{"]
    rows.extend("    " + ",".join(str(x) for x in data[i:i+32]) + "," for i in range(0, len(data), 32))
    rows.extend([
        "};",
        f"const size_t {symbol}_size = {len(data)}u;",
        f"const uint8_t {symbol}_sha256[32] = {{" + ",".join(str(x) for x in hashlib.sha256(data).digest()) + "};",
        "",
    ])
    return "\n".join(rows)


def emit_deflate_stream(data, symbol):
    """整包原始 DEFLATE-9 压缩并回环验真，保留原始长度与 SHA-256。 / Compress as a single raw-DEFLATE level-9 stream with round-trip verification, preserving original size and SHA-256."""
    comp = zlib.compressobj(level=9, method=zlib.DEFLATED, wbits=-15)
    packed = comp.compress(data) + comp.flush()
    if zlib.decompress(packed, -15) != data:
        raise SystemExit("Deflate stream round-trip mismatch")
    digest = hashlib.sha256(data).digest()
    rows = ["#include <stddef.h>", "#include <stdint.h>", f"const uint8_t {symbol}_zbytes[] = {{"]
    rows.extend("    " + ",".join(str(x) for x in packed[i:i+32]) + "," for i in range(0, len(packed), 32))
    rows.extend([
        "};",
        f"const size_t {symbol}_zsize = {len(packed)}u;",
        f"const size_t {symbol}_size = {len(data)}u;",
        f"const uint8_t {symbol}_sha256[32] = {{" + ",".join(str(x) for x in digest) + "};",
        "",
    ])
    return "\n".join(rows)


def emit_deflate_blocks(data, symbol, block_size):
    """按固定块压缩并逐块回环验真，保持原始长度与SHA-256。 / Compress fixed blocks and round-trip verify every block, preserving original size and SHA-256."""
    if block_size <= 0 or (block_size & (block_size - 1)) != 0:
        raise SystemExit("block_size must be a positive power of two")
    packed = bytearray()
    offsets = [0]
    restored = bytearray()
    for at in range(0, len(data), block_size):
        chunk = data[at:at+block_size]
        comp = zlib.compressobj(level=9, method=zlib.DEFLATED, wbits=-15)
        zchunk = comp.compress(chunk) + comp.flush()
        if zlib.decompress(zchunk, -15) != chunk:
            raise SystemExit("Deflate block round-trip mismatch")
        packed.extend(zchunk)
        offsets.append(len(packed))
        restored.extend(chunk)
    digest = hashlib.sha256(data).digest()
    if bytes(restored) != data or hashlib.sha256(restored).digest() != digest:
        raise SystemExit("Deflate full-file SHA-256 mismatch")
    rows = [
        "#include <stddef.h>",
        "#include <stdint.h>",
        f"const uint8_t {symbol}_zbytes[] = {{",
    ]
    rows.extend("    " + ",".join(str(x) for x in packed[i:i+32]) + "," for i in range(0, len(packed), 32))
    rows.extend(["};", f"const uint32_t {symbol}_zoffsets[] = {{"])
    rows.extend("    " + ",".join(f"{x}u" for x in offsets[i:i+16]) + "," for i in range(0, len(offsets), 16))
    rows.extend([
        "};",
        f"const size_t {symbol}_zblocks = {len(offsets) - 1}u;",
        f"const size_t {symbol}_zblock_size = {block_size}u;",
        f"const size_t {symbol}_size = {len(data)}u;",
        f"const uint8_t {symbol}_sha256[32] = {{" + ",".join(str(x) for x in digest) + "};",
        "",
    ])
    return "\n".join(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=pathlib.Path)
    parser.add_argument("output", type=pathlib.Path)
    parser.add_argument("symbol", nargs="?", default="pn_ui_font")
    parser.add_argument("--deflate", action="store_true", help="Compress as a single raw-DEFLATE level-9 stream")
    parser.add_argument("--deflate-blocks", type=int, default=0, help="Compress into fixed raw-DEFLATE blocks of this size")
    parser.add_argument("--pnsd-per-tier", type=int, default=0, help="Slice N puzzles per tier from a PNSD sudoku bank before embedding")
    args = parser.parse_args()
    if not args.symbol.isidentifier() or not args.symbol.isascii():
        raise SystemExit("Invalid C symbol")
    if args.deflate and args.deflate_blocks:
        raise SystemExit("Use either --deflate or --deflate-blocks, not both")
    data = args.input.read_bytes()
    if args.pnsd_per_tier > 0:
        data = slice_pnsd_per_tier(data, args.pnsd_per_tier)
    if args.deflate_blocks:
        text = emit_deflate_blocks(data, args.symbol, args.deflate_blocks)
    elif args.deflate:
        text = emit_deflate_stream(data, args.symbol)
    else:
        text = emit_raw(data, args.symbol)
    args.output.write_text(text, encoding="utf8")


if __name__ == "__main__":
    main()
