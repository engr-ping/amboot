/* Produce the .sbl_api section for objcopy from the flat, unsealed SBL. */
#include <stdio.h>
#include "amboot/ambootcfg.h"
#include "amboot/crc32.h"
#include "amboot/sbl_api.h"

int main(int argc, char **argv)
{
    static uint8_t image[AMBOOT_SBL_SIZE + 1U];
    const size_t header = AMBOOT_SBL_API_WORDS * 4U;
    FILE *file;
    size_t len;
    uint32_t crc;
    uint32_t i;

    if ((argc != 3) || ((file = fopen(argv[1], "rb")) == NULL)) {
        fprintf(stderr, "Cannot open raw SBL image\n");
        return 1;
    }
    len = fread(image, 1U, sizeof(image), file);
    if (ferror(file) || (len <= header) || (len > AMBOOT_SBL_SIZE) ||
        (image[8] != (uint8_t)len) || (image[9] != (uint8_t)(len >> 8U)) ||
        (image[10] != 0U) || (image[11] != 0U)) {
        fprintf(stderr, "SBL binary and linked image size disagree (%lu bytes)\n",
                (unsigned long)len);
        fclose(file);
        return 1;
    }
    fclose(file);
    crc = crc32_compute(image, (uint32_t)len);
    for (i = 0U; i < 4U; i++) {
        image[SBL_API_IDX_CRC * 4U + i] = (uint8_t)(crc >> (8U * i));
    }
    file = fopen(argv[2], "wb");
    if ((file == NULL) || (fwrite(image, 1U, header, file) != header) || (fclose(file) != 0)) {
        fprintf(stderr, "Cannot write sealed SBL header\n");
        return 1;
    }
    return 0;
}
