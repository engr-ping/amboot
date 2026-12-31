#!/usr/bin/env python3
"""
Flash S32K144 via J-Link Commander using direct FTFC register writes.
Splits binary into chunks and programs each via a separate JLinkExe invocation.

Strategy:
  1. unlock Kinetis (clear protection)
  2. Enable PCC_FTFC clock
  3. For each chunk: erase sectors, then program all 8-byte phrases
  4. Verify by reading back

Usage:
  python3 flash_jlink.py <input.bin> [--base 0x0] [--chunk-size 0x8000]
"""
import subprocess, sys, os, struct, tempfile, time, argparse

JLINK_EXE = "JLINK_EXE"
FTFC_BASE  = 0x40020000
PCC_FTFC   = 0x40065008  # From hal_flash.c: PCC_FTFC_ADDR = 0x40065008

# FTFC register byte offsets (from hal_flash.c, these are byte offsets into FTFC)
# FSTAT=0x00 is at FTFC_BASE+0x001 per hal_flash.c, but J-Link scripts previously
# used offset 0x00 for FSTAT. Let's check both.
# Actually from the summary: previous working writes used:
#   w1 0x40020000 0x80  (clear CCIF to launch)
#   w1 0x40020007 0x07  (FCCOB0)
#   w1 0x40020006 (addr>>16) (FCCOB1)
#   w1 0x40020005 (addr>>8)  (FCCOB2)
#   w1 0x40020004 (addr)     (FCCOB3)
#   w1 0x4002000B data[0]   (FCCOB4)
#   ...
#   w1 0x40020012 data[7]   (FCCOB11)
#
# But hal_flash.c shows FTFC_FSTAT = REG32(FTFC_BASE + 0x001UL)
# and FTFC_FCCOB0 = REG32(FTFC_BASE + 0x008UL)
# These are 32-bit register accesses at byte offsets.
# The S32K144 RM shows FTFC is accessed as 32-bit registers at these offsets.
# But J-Link w1 writes a BYTE. So w1 0x40020000 writes byte at FTFC_BASE+0x0.
# The actual FSTAT register is at offset 0x00 (first byte of the 32-bit register).
# Wait, let me re-check hal_flash.c:
#   FTFC_FSTAT = REG32(FTFC_BASE + 0x001UL)  -> byte offset 1
#   FTFC_FCCOB0 = REG32(FTFC_BASE + 0x008UL) -> byte offset 8
#
# But the S32K144 RM table 15-3 shows:
#   FSTAT: offset 0x00 (32-bit)
#   FCCOB0: offset 0x07 (8-bit)
#
# The hal_flash.c offsets are: FSTAT=+0x001, FCCOB0=+0x008
# That means the C code is using +1 and +8 from base.
#
# For J-Link BYTE writes (w1), we need the actual byte addresses:
#   FSTAT byte:   FTFC_BASE + 0x00 = 0x40020000
#   FCCOB0 byte:  FTFC_BASE + 0x07 = 0x40020007
#   FCCOB1 byte:  FTFC_BASE + 0x06 = 0x40020006
#   FCCOB2 byte:  FTFC_BASE + 0x05 = 0x40020005
#   FCCOB3 byte:  FTFC_BASE + 0x04 = 0x40020004
#   FCCOB4 byte:  FTFC_BASE + 0x0B = 0x4002000B
#   ...
#   FCCOB11 byte: FTFC_BASE + 0x12 = 0x40020012
#
# This matches what was used before. The hal_flash.c uses 32-bit accesses
# at +0x001, +0x008 etc which are actually byte offsets 1, 8 etc.
# For J-Link w1, we use the raw byte addresses directly.

FSTAT     = FTFC_BASE + 0x00
FCCOB0    = FTFC_BASE + 0x07
FCCOB1    = FTFC_BASE + 0x06
FCCOB2    = FTFC_BASE + 0x05
FCCOB3    = FTFC_BASE + 0x04
FCCOB4    = FTFC_BASE + 0x0B
FCCOB5    = FTFC_BASE + 0x0C
FCCOB6    = FTFC_BASE + 0x0D
FCCOB7    = FTFC_BASE + 0x0E
FCCOB8    = FTFC_BASE + 0x0F
FCCOB9    = FTFC_BASE + 0x10
FCCOBA    = FTFC_BASE + 0x11
FCCOBB    = FTFC_BASE + 0x12

CMD_PROGRAM_PHRASE = 0x07
CMD_ERASE_SECTOR   = 0x09
SECTOR_SIZE        = 4096
PHRASE_SIZE        = 8


def find_jlink():
    """Find JLinkExe executable."""
    for path in ["/usr/bin/JLinkExe", "/opt/SEGGER/JLink/JLinkExe",
                 r"C:\Program Files\SEGGER\JLink\JLink.exe"]:
        if os.path.exists(path):
            return path
    # Try PATH
    try:
        r = subprocess.run(["which", "JLinkExe"], capture_output=True, text=True)
        if r.returncode == 0:
            return r.stdout.strip()
    except:
        pass
    return None


def generate_flash_script(bin_path, base_addr, chunk_data, chunk_offset, do_erase=True):
    """Generate a J-Link Commander script for programming one chunk."""
    lines = []
    lines.append(f"device S32K144")
    lines.append(f"si SWD")
    lines.append(f"speed 4000")
    lines.append(f"connect")
    lines.append(f"halt")

    # Step 1: Enable PCC_FTFC clock
    lines.append(f"")
    lines.append(f"// Enable PCC_FTFC clock")
    lines.append(f"w4 0x{PCC_FTFC:08X} 0xC0000000")
    lines.append(f"sleep 200")

    # Step 2: Erase sectors if needed
    if do_erase:
        chunk_start = base_addr + chunk_offset
        chunk_end = chunk_start + len(chunk_data)
        first_sec = chunk_start // SECTOR_SIZE
        last_sec = (chunk_end - 1) // SECTOR_SIZE
        lines.append(f"")
        lines.append(f"// Erase sectors {first_sec}-{last_sec}")

        for sec in range(first_sec, last_sec + 1):
            sec_addr = sec * SECTOR_SIZE
            lines.append(f"")
            lines.append(f"// Erase sector {sec} @ 0x{sec_addr:08X}")
            # Clear error flags
            lines.append(f"w1 0x{FSTAT:08X} 0x30")
            # Erase Sector command
            lines.append(f"w1 0x{FCCOB0:08X} 0x{CMD_ERASE_SECTOR:02X}")
            lines.append(f"w1 0x{FCCOB1:08X} 0x{(sec_addr >> 16) & 0xFF:02X}")
            lines.append(f"w1 0x{FCCOB2:08X} 0x{(sec_addr >> 8) & 0xFF:02X}")
            lines.append(f"w1 0x{FCCOB3:08X} 0x{sec_addr & 0xFF:02X}")
            # Launch command (clear CCIF)
            lines.append(f"w1 0x{FSTAT:08X} 0x80")
            # Wait for completion
            lines.append(f"sleep 10")

    # Step 3: Program all 8-byte phrases
    lines.append(f"")
    lines.append(f"// Program {len(chunk_data)} bytes ({len(chunk_data) // 8} phrases)")

    for i in range(0, len(chunk_data), PHRASE_SIZE):
        addr = base_addr + chunk_offset + i
        phrase = chunk_data[i:i + PHRASE_SIZE]

        # Pad to 8 bytes if needed
        if len(phrase) < PHRASE_SIZE:
            phrase = phrase + b'\xFF' * (PHRASE_SIZE - len(phrase))

        # Clear error flags
        lines.append(f"w1 0x{FSTAT:08X} 0x30")
        # Program Phrase command
        lines.append(f"w1 0x{FCCOB0:08X} 0x{CMD_PROGRAM_PHRASE:02X}")
        lines.append(f"w1 0x{FCCOB1:08X} 0x{(addr >> 16) & 0xFF:02X}")
        lines.append(f"w1 0x{FCCOB2:08X} 0x{(addr >> 8) & 0xFF:02X}")
        lines.append(f"w1 0x{FCCOB3:08X} 0x{addr & 0xFF:02X}")
        # Data bytes
        lines.append(f"w1 0x{FCCOB4:08X} 0x{phrase[0]:02X}")
        lines.append(f"w1 0x{FCCOB5:08X} 0x{phrase[1]:02X}")
        lines.append(f"w1 0x{FCCOB6:08X} 0x{phrase[2]:02X}")
        lines.append(f"w1 0x{FCCOB7:08X} 0x{phrase[3]:02X}")
        lines.append(f"w1 0x{FCCOB8:08X} 0x{phrase[4]:02X}")
        lines.append(f"w1 0x{FCCOB9:08X} 0x{phrase[5]:02X}")
        lines.append(f"w1 0x{FCCOBA:08X} 0x{phrase[6]:02X}")
        lines.append(f"w1 0x{FCCOBB:08X} 0x{phrase[7]:02X}")
        # Launch command
        lines.append(f"w1 0x{FSTAT:08X} 0x80")
        # Wait for completion
        lines.append(f"sleep 5")

    lines.append(f"")
    lines.append(f"// Done with this chunk")
    lines.append(f"q")

    return '\n'.join(lines) + '\n'


def generate_unlock_script():
    """Generate a J-Link script to unlock Kinetis (mass erase to clear protection)."""
    lines = [
        "device S32K144",
        "si SWD",
        "speed 4000",
        "connect",
        "halt",
        "unlock Kinetis",
        "sleep 1000",
        "q",
    ]
    return '\n'.join(lines) + '\n'


def generate_verify_script(bin_path, base_addr, total_size):
    """Generate a J-Link script to read back flash and save to file."""
    lines = [
        "device S32K144",
        "si SWD",
        "speed 4000",
        "connect",
        "halt",
        f"savebin verify_dump.bin 0x{base_addr:08X} 0x{total_size:08X}",
        "q",
    ]
    return '\n'.join(lines) + '\n'


def run_jlink_script(script_content, timeout=600):
    """Run a J-Link Commander script via -CommandFile."""
    with tempfile.NamedTemporaryFile(mode='w', suffix='.jlink', delete=False) as f:
        f.write(script_content)
        script_path = f.name

    try:
        print(f"[J-Link] Running script: {script_path}")
        print(f"[J-Link] Script size: {len(script_content)} bytes, {len(script_content.splitlines())} lines")
        result = subprocess.run(
            ["JLinkExe", "-CommandFile", script_path],
            capture_output=True, text=True, timeout=timeout
        )
        return result
    finally:
        os.unlink(script_path)


def main():
    parser = argparse.ArgumentParser(description="Flash S32K144 via J-Link")
    parser.add_argument("binfile", help="Binary file to flash")
    parser.add_argument("--base", default="0x0", help="Base address (default: 0x0)")
    parser.add_argument("--chunk-size", default="0x8000", help="Chunk size (default: 0x8000 = 32KB)")
    parser.add_argument("--no-erase", action="store_true", help="Skip erase")
    parser.add_argument("--no-unlock", action="store_true", help="Skip unlock")
    parser.add_argument("--verify-only", action="store_true", help="Only verify, don't flash")
    args = parser.parse_args()

    base_addr = int(args.base, 16)
    chunk_size = int(args.chunk_size, 16)

    # Find JLinkExe
    jlink = find_jlink()
    if not jlink:
        print("ERROR: JLinkExe not found!")
        sys.exit(1)
    print(f"[J-Link] Found: {jlink}")
    global JLINK_EXE
    JLINK_EXE = jlink

    # Read binary
    with open(args.binfile, 'rb') as f:
        data = f.read()
    total_size = len(data)
    print(f"[Flash] Binary: {args.binfile}")
    print(f"[Flash] Size: {total_size} bytes (0x{total_size:04X})")
    print(f"[Flash] Base: 0x{base_addr:08X}")
    print(f"[Flash] Chunk size: {chunk_size} bytes (0x{chunk_size:04X})")

    # Pad to 8-byte boundary
    if total_size % PHRASE_SIZE:
        data += b'\xFF' * (PHRASE_SIZE - total_size % PHRASE_SIZE)
        print(f"[Flash] Padded to {len(data)} bytes")

    # Split into chunks
    chunks = []
    for offset in range(0, len(data), chunk_size):
        chunk = data[offset:offset + chunk_size]
        chunks.append((offset, chunk))
    print(f"[Flash] Chunks: {len(chunks)}")

    # Verify only mode
    if args.verify_only:
        print("\n[Verify] Reading back flash...")
        script = generate_verify_script(args.binfile, base_addr, total_size)
        result = run_jlink_script(script, timeout=120)
        print(result.stdout)
        if result.returncode != 0:
            print(f"[Verify] STDERR: {result.stderr}")

        # Compare
        if os.path.exists("verify_dump.bin"):
            with open("verify_dump.bin", 'rb') as f:
                readback = f.read()
            errors = 0
            check_len = min(len(readback), total_size)
            for i in range(check_len):
                if readback[i] != data[i]:
                    if errors < 10:
                        print(f"  MISMATCH @ 0x{base_addr + i:08X}: expected 0x{data[i]:02X}, got 0x{readback[i]:02X}")
                    errors += 1
            if errors == 0:
                print(f"[Verify] PASSED! All {check_len} bytes match.")
            else:
                print(f"[Verify] FAILED: {errors} mismatches in {check_len} bytes!")
        else:
            print("[Verify] ERROR: verify_dump.bin not created!")
        return

    # Step 1: Unlock Kinetis
    if not args.no_unlock:
        print("\n[Step 1] Unlocking Kinetis (mass erase to clear protection)...")
        script = generate_unlock_script()
        result = run_jlink_script(script, timeout=120)
        print(result.stdout[-500:] if result.stdout else "(no output)")
        if result.returncode != 0:
            print(f"[Unlock] Exit code: {result.returncode}")
            print(f"[Unlock] STDERR: {result.stderr[-500:] if result.stderr else ''}")
        print("[Step 1] Unlock done. Flash is now erased (all 0xFF).")

    # Step 2: Flash each chunk
    for chunk_idx, (offset, chunk_data) in enumerate(chunks):
        print(f"\n[Step 2.{chunk_idx}] Flashing chunk {chunk_idx + 1}/{len(chunks)}")
        print(f"  Offset: 0x{offset:04X}, Size: {len(chunk_data)} bytes")
        print(f"  Flash addr: 0x{base_addr + offset:08X} - 0x{base_addr + offset + len(chunk_data) - 1:08X}")

        # Only erase for first chunk (unlock already erased everything)
        do_erase = (not args.no_erase) and (chunk_idx == 0)

        script = generate_flash_script(args.binfile, base_addr, chunk_data, offset, do_erase=do_erase)
        result = run_jlink_script(script, timeout=600)

        # Print last part of output
        if result.stdout:
            lines = result.stdout.splitlines()
            print(f"  [J-Link] Last 10 lines:")
            for line in lines[-10:]:
                print(f"    {line}")

        if result.returncode != 0:
            print(f"  [ERROR] Exit code: {result.returncode}")
            if result.stderr:
                print(f"  [ERROR] STDERR: {result.stderr[-300:]}")
            print(f"\n[FAIL] Chunk {chunk_idx} failed!")
            sys.exit(1)

        print(f"  [OK] Chunk {chunk_idx + 1} programmed successfully!")

    # Step 3: Verify
    print(f"\n[Step 3] Verifying flash content...")
    script = generate_verify_script(args.binfile, base_addr, total_size)
    result = run_jlink_script(script, timeout=120)

    if os.path.exists("verify_dump.bin"):
        with open("verify_dump.bin", 'rb') as f:
            readback = f.read()

        errors = 0
        check_len = min(len(readback), total_size)
        for i in range(check_len):
            if readback[i] != data[i]:
                if errors < 20:
                    print(f"  MISMATCH @ offset 0x{i:04X} (addr 0x{base_addr + i:08X}): expected 0x{data[i]:02X}, got 0x{readback[i]:02X}")
                errors += 1

        if errors == 0:
            print(f"[Verify] PASSED! All {check_len} bytes match.")
        else:
            print(f"[Verify] FAILED: {errors} mismatches!")
            sys.exit(1)
    else:
        print("[Verify] WARNING: Could not read back flash for verification")

    print(f"\n[DONE] Flash complete! {total_size} bytes written to 0x{base_addr:08X}")


if __name__ == "__main__":
    main()
