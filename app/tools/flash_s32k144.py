#!/usr/bin/env python3
"""
Flash S32K144 via OpenOCD telnet interface.
Drives the FTFC controller directly using mwb/mdw commands.
Key: uses byte-level writes (mww caused issues with 32-bit writes to 8-bit registers)
"""
import socket, sys, struct, time, argparse

FTFC_BASE  = 0x40020000
PCC_BASE   = 0x40065000
PCC_FTFC   = PCC_BASE + 0x110  # PCC index 68 for FTFC

# FTFC register offsets
FSTAT=0x00; FCNFG=0x01; FSEC=0x02; FOPT=0x03
FCCOB3=0x04; FCCOB2=0x05; FCCOB1=0x06; FCCOB0=0x07
FCCOB7=0x08; FCCOB6=0x09; FCCOB5=0x0A; FCCOB4=0x0B
FCCOBB=0x0C; FCCOBA=0x0D; FCCOB9=0x0E; FCCOB8=0x0F

FSTAT_CCIF=0x80; FSTAT_ACCERR=0x20; FSTAT_FPVIOL=0x10; FSTAT_MGSTAT0=0x01
CMD_ERASE_SECTOR=0x09; CMD_PROGRAM_PHRASE=0x07
SECTOR_SIZE = 4096

class OCD:
    def __init__(self, port=4444):
        self.s = socket.socket()
        self.s.connect(('localhost', port))
        self.s.settimeout(5)
        self._read_prompt()

    def _read_prompt(self, timeout=5):
        data = b""
        self.s.settimeout(timeout)
        while True:
            try:
                chunk = self.s.recv(4096)
                if not chunk: break
                data += chunk
                if b"\r\n\r> " in data: break
            except socket.timeout: break
        return data

    def cmd(self, c, timeout=5):
        self.s.sendall((c + "\n").encode())
        raw = self._read_prompt(timeout)
        t = raw.decode("ascii", errors="replace")
        p = t.find("\x00")
        if p >= 0: t = t[p+1:]
        t = t.replace("\r\n\r> ", "")
        return [l.strip() for l in t.split("\r\n") if l.strip()]

    def mwb(self, addr, val):
        """Write byte"""
        self.cmd(f"mwb 0x{addr:08X} 0x{val & 0xFF:02X}")

    def mdw(self, addr, n=1):
        """Read 32-bit words, return list of values"""
        resp = self.cmd(f"mdw 0x{addr:08X} {n}")
        vals = []
        for line in resp:
            if ":" in line:
                vals.append(int(line.split(":")[1].strip(), 16))
        return vals

    def mww32(self, addr, val):
        """Write 32-bit word (for RAM, PCC, etc.)"""
        self.cmd(f"mww 0x{addr:08X} 0x{val:08X}")

    def close(self):
        self.s.close()


def read_fstat(ocd):
    """Read FSTAT byte"""
    return ocd.mdw(FTFC_BASE, 1)[0] & 0xFF

def wait_ccif(ocd, timeout=5000):
    """Wait for CCIF bit, polling every 1ms"""
    for i in range(timeout):
        f = read_fstat(ocd)
        if f & FSTAT_CCIF: return True
        time.sleep(0.001)
    print(f"Timeout waiting for CCIF, FSTAT=0x{read_fstat(ocd):02X}")
    return False

def launch_cmd(ocd):
    """Launch FTFC command by clearing CCIF"""
    ocd.mwb(FTFC_BASE + FSTAT, FSTAT_CCIF)

def erase_sector(ocd, addr):
    """Erase one 4KB flash sector"""
    if not wait_ccif(ocd):
        raise RuntimeError(f"CCIF timeout before erase @ 0x{addr:08X}")

    # Clear error flags (write 1 to clear)
    ocd.mwb(FTFC_BASE + FSTAT, FSTAT_ACCERR | FSTAT_FPVIOL)

    # FCCOB0-3: Erase Sector command + address
    ocd.mwb(FTFC_BASE + FCCOB0, CMD_ERASE_SECTOR)
    ocd.mwb(FTFC_BASE + FCCOB1, (addr >> 16) & 0xFF)
    ocd.mwb(FTFC_BASE + FCCOB2, (addr >> 8) & 0xFF)
    ocd.mwb(FTFC_BASE + FCCOB3, addr & 0xFF)

    launch_cmd(ocd)

    if not wait_ccif(ocd, 5000):
        raise RuntimeError(f"Erase timeout @ 0x{addr:08X}")

    f = read_fstat(ocd)
    if f & (FSTAT_ACCERR | FSTAT_FPVIOL | FSTAT_MGSTAT0):
        raise RuntimeError(f"Erase error @ 0x{addr:08X}, FSTAT=0x{f:02X}")

def program_phrase(ocd, addr, data8):
    """Program 8 bytes (1 phrase)"""
    if not wait_ccif(ocd):
        raise RuntimeError(f"CCIF timeout before program @ 0x{addr:08X}")

    # Clear error flags
    ocd.mwb(FTFC_BASE + FSTAT, FSTAT_ACCERR | FSTAT_FPVIOL)

    # FCCOB0-3: Program Phrase command + address
    ocd.mwb(FTFC_BASE + FCCOB0, CMD_PROGRAM_PHRASE)
    ocd.mwb(FTFC_BASE + FCCOB1, (addr >> 16) & 0xFF)
    ocd.mwb(FTFC_BASE + FCCOB2, (addr >> 8) & 0xFF)
    ocd.mwb(FTFC_BASE + FCCOB3, addr & 0xFF)

    # FCCOB4-11: 8 bytes of data
    for i in range(8):
        ocd.mwb(FTFC_BASE + FCCOB4 + i, data8[i])

    launch_cmd(ocd)

    if not wait_ccif(ocd, 5000):
        raise RuntimeError(f"Program timeout @ 0x{addr:08X}")

    f = read_fstat(ocd)
    if f & (FSTAT_ACCERR | FSTAT_FPVIOL | FSTAT_MGSTAT0):
        raise RuntimeError(f"Program error @ 0x{addr:08X}, FSTAT=0x{f:02X}")

def flash_file(ocd, filepath, base_addr, erase_first=True):
    """Flash a binary file"""
    with open(filepath, "rb") as f:
        data = f.read()

    # Pad to 8-byte boundary
    if len(data) % 8:
        data += b'\xFF' * (8 - len(data) % 8)

    print(f"File: {filepath}")
    print(f"Size: {len(data)} bytes")
    print(f"Base: 0x{base_addr:08X}")

    # Erase
    if erase_first:
        first_sec = base_addr // SECTOR_SIZE
        last_sec = (base_addr + len(data) - 1) // SECTOR_SIZE
        print(f"Erasing sectors {first_sec}-{last_sec}...")
        for sec in range(first_sec, last_sec + 1):
            sa = sec * SECTOR_SIZE
            print(f"  Erase sector {sec} @ 0x{sa:08X}")
            erase_sector(ocd, sa)
        print("Erase done!")

    # Program
    print(f"Programming {len(data)} bytes...")
    total = len(data)
    for offset in range(0, total, 8):
        addr = base_addr + offset
        phrase = list(data[offset:offset+8])
        program_phrase(ocd, addr, phrase)
        if (offset % 1024) == 0 or offset + 8 >= total:
            pct = min(100, (offset + 8) * 100 // total)
            print(f"  {min(offset+8, total)}/{total} ({pct}%)", flush=True)

    # Verify
    print("Verifying...")
    errors = 0
    for offset in range(0, total, 4):
        addr = base_addr + offset
        actual = ocd.mdw(addr, 1)[0]
        expected = struct.unpack_from("<I", data, offset)[0]
        if actual != expected:
            print(f"  MISMATCH @ 0x{addr:08X}: expected 0x{expected:08X}, got 0x{actual:08X}")
            errors += 1
            if errors >= 10:
                print("  ... (stopping after 10 errors)")
                break
    if errors == 0:
        print("Verification PASSED!")
    else:
        print(f"Verification FAILED with {errors} errors!")
        sys.exit(1)


def main():
    parser = argparse.ArgumentParser(description="Flash S32K144 via OpenOCD")
    parser.add_argument("files", nargs="+", help="Binary files (format: file.bin@address)")
    parser.add_argument("--no-erase", action="store_true", help="Skip erase")
    args = parser.parse_args()

    print("Connecting to OpenOCD...")
    ocd = OCD()

    # Halt target
    print("Halting target...")
    ocd.cmd("halt")
    ocd.cmd("wait_halt 2000")

    # Step 1: Enable FTFC clock via PCC_FTFC
    print("Enabling FTFC clock (PCC_FTFC)...")
    pcc_val = ocd.mdw(PCC_FTFC, 1)[0]
    print(f"  PCC_FTFC before: 0x{pcc_val:08X}")
    if not (pcc_val & 0x80000000):
        ocd.mww32(PCC_FTFC, pcc_val | 0x80000000)
        time.sleep(0.1)
    pcc_val = ocd.mdw(PCC_FTFC, 1)[0]
    print(f"  PCC_FTFC after:  0x{pcc_val:08X}")
    if not (pcc_val & 0x80000000):
        print("ERROR: Failed to enable FTFC clock!")
        sys.exit(1)
    print("  FTFC clock enabled!")

    # Step 2: Check FSEC
    fsec = ocd.mdw(FTFC_BASE + FSEC, 1)[0] & 0xFF
    print(f"FSEC = 0x{fsec:02X} (SEC={fsec & 0x03:02b}b)")
    if (fsec & 0x03) != 0x02:
        print("WARNING: Chip may be secured!")

    # Step 3: Flash each file
    for fspec in args.files:
        if "@" in fspec:
            filepath, addr_str = fspec.rsplit("@", 1)
            addr = int(addr_str, 16)
        else:
            filepath = fspec
            addr = 0x0
        flash_file(ocd, filepath, addr, erase_first=not args.no_erase)
        print()

    # Done
    print("All done! Resetting target...")
    ocd.cmd("reset run")
    ocd.close()

if __name__ == "__main__":
    main()
