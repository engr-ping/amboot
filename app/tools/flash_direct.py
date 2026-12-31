#!/usr/bin/env python3
"""
Flash S32K144 via multiple small J-Link script files.
- Unlock Kinetis first (mass erase whole flash)
- Then program ALL phrases without erase (flash is already 0xFF)
- Correct FCCOB data mapping (each 4-byte group is reversed)
- Progress bar display
"""
import subprocess, sys, os, time, tempfile

JLINK = "JLinkExe"
DEVICE = "S32K144"

FTFC_BASE = 0x40020000
PCC_FTFC  = 0x40065008

FSTAT  = FTFC_BASE + 0x00
FCCOB0 = FTFC_BASE + 0x07
FCCOB1 = FTFC_BASE + 0x06
FCCOB2 = FTFC_BASE + 0x05
FCCOB3 = FTFC_BASE + 0x04
FCCOB4 = FTFC_BASE + 0x0B
FCCOB5 = FTFC_BASE + 0x0A
FCCOB6 = FTFC_BASE + 0x09
FCCOB7 = FTFC_BASE + 0x08
FCCOB8 = FTFC_BASE + 0x0F
FCCOB9 = FTFC_BASE + 0x0E
FCCOBA = FTFC_BASE + 0x0D
FCCOBB = FTFC_BASE + 0x0C

CMD_PROGRAM = 0x07
PHRASE_SIZE = 8
PHRASES_PER_SCRIPT = 250  # 2000 bytes per invocation


def remap_phrase(data8):
    """Remap: flash[0]=FCCOB7 flash[1]=FCCOB6 ... flash[7]=FCCOB8"""
    return [data8[3], data8[2], data8[1], data8[0],
            data8[7], data8[6], data8[5], data8[4]]


def make_write_script(base_addr, phrases_data, need_connect=True):
    """Generate J-Link script for writing phrases (no erase)."""
    lines = [
        f"device {DEVICE}",
        "si SWD",
        "speed 4000",
        "connect",
        "halt",
    ]

    if need_connect:
        lines.append(f"w4 0x{PCC_FTFC:08X} 0xC0000000")
        lines.append("sleep 200")
        lines.append("")

    for offset, phrase in phrases_data:
        addr = base_addr + offset
        r = remap_phrase(phrase)
        lines.append(f"w1 0x{FSTAT:08X} 0x30")
        lines.append(f"w1 0x{FCCOB0:08X} 0x{CMD_PROGRAM:02X}")
        lines.append(f"w1 0x{FCCOB1:08X} 0x{(addr>>16)&0xFF:02X}")
        lines.append(f"w1 0x{FCCOB2:08X} 0x{(addr>>8)&0xFF:02X}")
        lines.append(f"w1 0x{FCCOB3:08X} 0x{addr&0xFF:02X}")
        lines.append(f"w1 0x{FCCOB4:08X} 0x{r[0]:02X}")
        lines.append(f"w1 0x{FCCOB5:08X} 0x{r[1]:02X}")
        lines.append(f"w1 0x{FCCOB6:08X} 0x{r[2]:02X}")
        lines.append(f"w1 0x{FCCOB7:08X} 0x{r[3]:02X}")
        lines.append(f"w1 0x{FCCOB8:08X} 0x{r[4]:02X}")
        lines.append(f"w1 0x{FCCOB9:08X} 0x{r[5]:02X}")
        lines.append(f"w1 0x{FCCOBA:08X} 0x{r[6]:02X}")
        lines.append(f"w1 0x{FCCOBB:08X} 0x{r[7]:02X}")
        lines.append(f"w1 0x{FSTAT:08X} 0x80")
        lines.append("sleep 3")

    lines.append("q")
    return "\n".join(lines) + "\n"


def make_verify_script(addr, size):
    lines = [
        f"device {DEVICE}", "si SWD", "speed 4000",
        "connect", "halt",
        f"savebin /tmp/verify.bin 0x{addr:08X} 0x{size:08X}",
        "q",
    ]
    return "\n".join(lines) + "\n"


def run_jlink(script_content, timeout=120):
    with tempfile.NamedTemporaryFile(mode='w', suffix='.jlink', delete=False) as f:
        f.write(script_content)
        path = f.name
    try:
        result = subprocess.run(
            [JLINK, "-CommandFile", path],
            capture_output=True, text=True, timeout=timeout
        )
        return result
    finally:
        os.unlink(path)


def progress_bar(current, total, width=40):
    pct = current / total
    filled = int(width * pct)
    bar = "█" * filled + "░" * (width - filled)
    return f"[{bar}] {current}/{total} ({pct*100:.1f}%)"


def main():
    bin_path = "/home/clipping/workspace/500-work/nonar/build/output.bin"
    base_addr = 0x0

    with open(bin_path, "rb") as f:
        data = f.read()

    orig_size = len(data)
    if orig_size % PHRASE_SIZE:
        data += b'\xFF' * (PHRASE_SIZE - orig_size % PHRASE_SIZE)

    total_phrases = len(data) // PHRASE_SIZE
    total_scripts = (total_phrases + PHRASES_PER_SCRIPT - 1) // PHRASES_PER_SCRIPT

    print(f"Binary: {orig_size} bytes ({total_phrases} phrases)")
    print(f"Batches: {total_scripts} x ~{PHRASES_PER_SCRIPT} phrases")

    # Step 1: Unlock Kinetis (mass erase)
    print(f"\n[1/3] Unlocking Kinetis (mass erase)...")
    unlock_script = "\n".join([
        f"device {DEVICE}", "si SWD", "speed 4000",
        "connect", "halt",
        "unlock Kinetis", "sleep 1000", "q"
    ]) + "\n"
    r = run_jlink(unlock_script, timeout=60)
    if "O.K." in r.stdout:
        print("  Unlock OK ✓")
    else:
        print(f"  Output: {r.stdout[-200:]}")

    # Step 2: Flash all phrases (no erase needed)
    print(f"\n[2/3] Flashing {orig_size} bytes (no erase, flash is 0xFF)...")
    for script_idx in range(total_scripts):
        start_phrase = script_idx * PHRASES_PER_SCRIPT
        end_phrase = min(start_phrase + PHRASES_PER_SCRIPT, total_phrases)

        phrases_data = []
        for pi in range(start_phrase, end_phrase):
            offset = pi * PHRASE_SIZE
            phrase = list(data[offset:offset + PHRASE_SIZE])
            phrases_data.append((offset, phrase))

        script = make_write_script(base_addr, phrases_data, need_connect=(script_idx == 0))
        r = run_jlink(script, timeout=120)

        if r.returncode != 0 or "ERROR" in r.stdout.upper():
            print(f"\n  Batch {script_idx+1} ERROR!")
            print(f"  {r.stdout[-300:]}")
            sys.exit(1)

        done = end_phrase * PHRASE_SIZE
        bar = progress_bar(min(done, orig_size), orig_size)
        print(f"\r  {bar}", end="", flush=True)

    print()

    # Step 3: Verify
    print(f"\n[3/3] Verifying {orig_size} bytes...")
    verify_script = make_verify_script(base_addr, orig_size)
    r = run_jlink(verify_script, timeout=60)

    if os.path.exists("/tmp/verify.bin"):
        with open("/tmp/verify.bin", "rb") as f:
            readback = f.read()

        errors = 0
        check_len = min(len(readback), orig_size)
        for i in range(check_len):
            if readback[i] != data[i]:
                if errors < 10:
                    print(f"  MISMATCH @ 0x{base_addr+i:08X}: expected 0x{data[i]:02X}, got 0x{readback[i]:02X}")
                errors += 1

        if errors == 0:
            print(f"  [PASS] All {check_len} bytes verified! ✓")
        else:
            print(f"  [FAIL] {errors} mismatches!")
            sys.exit(1)
    else:
        print("  [WARN] Could not read back flash")

    print(f"\n[DONE] {orig_size} bytes flashed to 0x{base_addr:08X} ✓")


if __name__ == "__main__":
    main()
