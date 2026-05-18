#include "core/flash_engine.h"
#include "hal/hal_flash.h"
#include "core/crc.h"

int flash_engine_erase(uint32_t address, uint32_t size)
{
    return hal_flash_erase(address, size);
}

int flash_engine_write(uint32_t address, const uint8_t *data, uint32_t size)
{
    return hal_flash_write(address, data, size);
}

int flash_engine_verify(uint32_t address, const uint8_t *data, uint32_t size)
{
    uint8_t buf[256];
    uint32_t offset = 0;

    while (offset < size) {
        uint32_t chunk = (size - offset) > sizeof(buf) ? sizeof(buf) : (size - offset);
        if (hal_flash_read(address + offset, buf, chunk) != 0) {
            return -1;
        }
        for (uint32_t i = 0; i < chunk; i++) {
            if (buf[i] != data[offset + i]) {
                return -2;
            }
        }
        offset += chunk;
    }
    return 0;
}
