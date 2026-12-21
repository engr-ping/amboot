# OpenOCD flash driver for S32K144 FTFC
# FTFC base: 0x40020000
# Flash: up to 512KB @ 0x00000000, 4KB sectors

set S32K144_FTFC_BASE 0x40020000
set S32K144_FLASH_BASE 0x00000000
set S32K144_SECTOR_SIZE 4096

# FTFC register offsets
set FSTAT  0x00
set FCNFG  0x01
set FSEC   0x02
set FOPT   0x03
set FCCOB3 0x04
set FCCOB2 0x05
set FCCOB1 0x06
set FCCOB0 0x07
set FCCOB7 0x08
set FCCOB6 0x09
set FCCOB5 0x0A
set FCCOB4 0x0B
set FCCOBB 0x0C
set FCCOBA 0x0D
set FCCOB9 0x0E
set FCCOB8 0x0F

# FSTAT bits
set FSTAT_CCIF     0x80
set FSTAT_RDCOLERR 0x40
set FSTAT_ACCERR   0x20
set FSTAT_FPVIOL   0x10
set FSTAT_MGSTAT0  0x01

# Flash commands
set FCMD_READ1SSECTION  0x01
set FCMD_PROGRAM_CHECK  0x02
set FCMD_READ_RESOURCE  0x03
set FCMD_PROGRAM_LONGWORD 0x06
set FCMD_PROGRAM_PHRASE   0x07
set FCMD_ERASE_SECTOR      0x09
set FCMD_READ1SALLBLOCKS  0x40
set FCMD_READONCE          0x41
set FCMD_PROGRAMONCE       0x43
set FCMD_ERASEALLBLOCKS    0x44
set FCMD_VERIFYKEY         0x45
set FCMD_PROGRAM_PARTITION 0x80
set FCMD_SETFLEXRAM        0x81

proc s32k144_fld_read_reg {offset} {
    set val [ocd_mem2array u8 1 [expr {$::S32K144_FTFC_BASE + $offset}] 1]
    return [lindex $val 0]
}

proc s32k144_fld_write_reg {offset value} {
    ocd array2mem u8 1 [expr {$::S32K144_FTFC_BASE + $offset}] [list [expr {$value & 0xFF}]]

}

proc s32k144_fld_wait_ccif {} {
    set timeout 1000
    while {$timeout > 0} {
        set fstat [s32k144_fld_read_reg $::FSTAT]
        if {$fstat & $::FSTAT_CCIF} {
            return 1
        }
        sleep 1
        incr timeout -1
    }
    return 0
}

proc s32k144_fld_launch_command {} {
    # Clear CCIF to launch
    s32k144_fld_write_reg $::FSTAT $::FSTAT_CCIF
}

proc s32k144_fld_check_errors {} {
    set fstat [s32k144_fld_read_reg $::FSTAT]
    set errors 0
    if {$fstat & $::FSTAT_ACCERR} {
        echo "Error: FTFC ACCERR"
        incr errors
    }
    if {$fstat & $::FSTAT_FPVIOL} {
        echo "Error: FTFC FPVIOL"
        incr errors
    }
    if {$fstat & $::FSTAT_MGSTAT0} {
        echo "Error: FTFC MGSTAT0"
        incr errors
    }
    return $errors
}

proc s32k144_fld_erase_sector {address} {
    echo "Erasing sector at [format 0x%08X $address]"

    # Wait for previous command
    if {![s32k144_fld_wait_ccif]} {
        echo "Error: Timeout waiting for CCIF before erase"
        return -1
    }

    # Clear error flags
    s32k144_fld_write_reg $::FSTAT [expr {$::FSTAT_ACCERR | $::FSTAT_FPVIOL}]

    # Set up FCCOB for Erase Flash Sector (0x09)
    # FCCOB0 = command (0x09)
    # FCCOB1-3 = address (big-endian 24-bit for FTFC)
    set addr_hi [expr {($address >> 16) & 0xFF}]
    set addr_mid [expr {($address >> 8) & 0xFF}]
    set addr_lo [expr {$address & 0xFF}]

    s32k144_fld_write_reg $::FCCOB0 $::FCMD_ERASE_SECTOR
    s32k144_fld_write_reg $::FCCOB1 $addr_hi
    s32k144_fld_write_reg $::FCCOB2 $addr_mid
    s32k144_fld_write_reg $::FCCOB3 $addr_lo

    # Launch command
    s32k144_fld_launch_command

    # Wait for completion
    if {![s32k144_fld_wait_ccif]} {
        echo "Error: Timeout waiting for erase completion"
        return -1
    }

    # Check errors
    set errs [s32k144_fld_check_errors]
    if {$errs > 0} {
        echo "Error: Erase failed at [format 0x%08X $address]"
        return -1
    }

    return 0
}

proc s32k144_fld_program_phrase {address data_bytes} {
    # Program 8 bytes (1 phrase)
    # data_bytes must be exactly 8 bytes

    # Wait for previous command
    if {![s32k144_fld_wait_ccif]} {
        echo "Error: Timeout waiting for CCIF before program"
        return -1
    }

    # Clear error flags
    s32k144_fld_write_reg $::FSTAT [expr {$::FSTAT_ACCERR | $::FSTAT_FPVIOL}]

    # Set up FCCOB for Program Phrase (0x07)
    # FCCOB0 = command
    # FCCOB1-3 = address
    # FCCOB4-11 = 8 bytes of data (FCCOB4 = MSB first byte, FCCOB11 = LSB last byte)
    set addr_hi [expr {($address >> 16) & 0xFF}]
    set addr_mid [expr {($address >> 8) & 0xFF}]
    set addr_lo [expr {$address & 0xFF}]

    s32k144_fld_write_reg $::FCCOB0 $::FCMD_PROGRAM_PHRASE
    s32k144_fld_write_reg $::FCCOB1 $addr_hi
    s32k144_fld_write_reg $::FCCOB2 $addr_mid
    s32k144_fld_write_reg $::FCCOB3 $addr_lo

    # Data bytes: FCCOB4 = first byte (MSB), FCCOB11 = last byte (LSB)
    s32k144_fld_write_reg $::FCCOB4 [lindex $data_bytes 0]
    s32k144_fld_write_reg $::FCCOB5 [lindex $data_bytes 1]
    s32k144_fld_write_reg $::FCCOB6 [lindex $data_bytes 2]
    s32k144_fld_write_reg $::FCCOB7 [lindex $data_bytes 3]
    s32k144_fld_write_reg $::FCCOB8 [lindex $data_bytes 4]
    s32k144_fld_write_reg $::FCCOB9 [lindex $data_bytes 5]
    s32k144_fld_write_reg $::FCCOBA [lindex $data_bytes 6]
    s32k144_fld_write_reg $::FCCOBB [lindex $data_bytes 7]

    # Launch command
    s32k144_fld_launch_command

    # Wait for completion
    if {![s32k144_fld_wait_ccif]} {
        echo "Error: Timeout waiting for program completion"
        return -1
    }

    # Check errors
    set errs [s32k144_fld_check_errors]
    if {$errs > 0} {
        echo "Error: Program failed at [format 0x%08X $address]"
        return -1
    }

    return 0
}

# ============================================================
# OpenOCD flash driver interface
# ============================================================

proc flash_bank_s32k144_init {} {
    echo "S32K144 FTFC flash driver init"
    # Check FSTAT CCIF to make sure FTFC is ready
    set fstat [s32k144_fld_read_reg $::FSTAT]
    if {($fstat & $::FSTAT_CCIF) == 0} {
        echo "Warning: FTFC not ready (FSTAT=0x[format %02X $fstat])"
    } else {
        echo "FTFC ready (FSTAT=0x[format %02X $fstat])"
    }
}

proc flash_bank_s32k144_erase {first last} {
    echo "S32K144 erase sectors $first to $last"
    for {set i $first} {$i <= $last} {incr i} {
        set addr [expr {$::S32K144_FLASH_BASE + $i * $::S32K144_SECTOR_SIZE}]
        set result [s32k144_fld_erase_sector $addr]
        if {$result != 0} {
            return -1
        }
    }
    echo "S32K144 erase complete"
    return 0
}

proc flash_bank_s32k144_write {bank filename offset length} {
    echo "S32K144 write: file=$filename offset=0x[format %X $offset] len=$length"

    # Read the binary file
    set fp [open $filename rb]
    fconfigure $fp -translation binary
    set data [read $fp $length]
    close $fp

    set data_len [string length $data]
    if {$data_len == 0} {
        echo "Error: No data to write"
        return -1
    }

    echo "Writing $data_len bytes to flash..."

    # Pad to 8-byte boundary
    set remainder [expr {$data_len % 8}]
    if {$remainder != 0} {
        set pad [expr {8 - $remainder}]
        for {set i 0} {$i < $pad} {incr i} {
            append data "\xFF"
        }
        set data_len [string string length $data]
    }

    # Write 8 bytes (1 phrase) at a time
    set addr [expr {$::S32K144_FLASH_BASE + $offset}]
    set written 0
    while {$written < $data_len} {
        set phrase [string range $data $written [expr {$written + 7}]]
        binary scan $phrase c8 bytes
        set byte_list [list]
        for {set i 0} {$i < 8} {incr i} {
            lappend byte_list [expr {[lindex $bytes $i] & 0xFF}]
        }

        set result [s32k144_fld_program_phrase $addr $byte_list]
        if {$result != 0} {
            echo "Error: Write failed at addr 0x[format %08X $addr]"
            return -1
        }

        incr written 8
        incr addr 8

        # Progress indicator
        if {($written % 1024) == 0} {
            echo "  Written $written / $data_len bytes"
        }
    }

    echo "S32K144 write complete: $written bytes"
    return 0
}

proc flash_bank_s32k144_probe {} {
    # Read FSTAT to verify FTFC is accessible
    set fstat [s32k144_fld_read_reg $::FSTAT]
    echo "S32K144 FTFC probe: FSTAT=0x[format %02X $fstat]"
    if {($fstat & $::FSTAT_CCIF) != 0} {
        return 0
    }
    return -1
}

proc flash_bank_s32k144_info {} {
    set fstat [s32k144_fld_read_reg $::FSTAT]
    set fcfg [s32k144_fld_read_reg $::FCNFG]
    set fsec [s32k144_fld_read_reg $::FSEC]
    echo "S32K144 FTFC:"
    echo "  FSTAT = 0x[format %02X $fstat]"
    echo "  FCNFG = 0x[format %02X $fcfg]"
    echo "  FSEC  = 0x[format %02X $fsec]"
}

echo "S32K144 FTFC flash driver loaded"
