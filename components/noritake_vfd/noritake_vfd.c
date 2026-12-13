#include "noritake_vfd.h"

#include <string.h>

static noritake_result_t send(noritake_vfd_t *vfd, const uint8_t *bytes, size_t count)
{
    if (vfd == NULL || vfd->write_byte == NULL) return NORITAKE_INVALID_ARGUMENT;
    if (vfd->fault) return NORITAKE_FAULT;
    for (size_t i = 0; i < count; ++i) {
        if (!vfd->write_byte(vfd->context, bytes[i])) {
            vfd->fault = true;
            return NORITAKE_IO_ERROR;
        }
    }
    return NORITAKE_OK;
}

noritake_result_t noritake_init(noritake_vfd_t *vfd, noritake_write_byte_t write_byte,
                                void *context)
{
    if (vfd == NULL || write_byte == NULL) return NORITAKE_INVALID_ARGUMENT;
    *vfd = (noritake_vfd_t){.write_byte = write_byte, .context = context, .fault = false};
    return NORITAKE_OK;
}

noritake_result_t noritake_show_frame(noritake_vfd_t *vfd, const uint8_t *frame,
                                      size_t size)
{
    static const uint8_t header[] = {
        0x1f, 0x24, 0, 0, 0, 0,
        0x1f, 0x28, 0x66, 0x11, NORITAKE_WIDTH, 0, NORITAKE_BANDS, 0, 1,
    };
    if (frame == NULL || size != NORITAKE_FRAME_BYTES) return NORITAKE_INVALID_ARGUMENT;
    noritake_result_t result = send(vfd, header, sizeof(header));
    return result == NORITAKE_OK ? send(vfd, frame, size) : result;
}

noritake_result_t noritake_show_columns(noritake_vfd_t *vfd, const uint8_t *frame,
                                        size_t size, unsigned x, unsigned width)
{
    if (frame == NULL || size != NORITAKE_FRAME_BYTES || x >= NORITAKE_WIDTH ||
        width == 0 || width > NORITAKE_WIDTH - x) return NORITAKE_INVALID_ARGUMENT;
    const uint8_t header[] = {
        0x1f, 0x24, (uint8_t)x, 0, 0, 0,
        0x1f, 0x28, 0x66, 0x11, (uint8_t)width, 0, NORITAKE_BANDS, 0, 1,
    };
    noritake_result_t result = send(vfd, header, sizeof(header));
    return result == NORITAKE_OK ? send(vfd, frame + x * NORITAKE_BANDS,
                                        width * NORITAKE_BANDS) : result;
}

noritake_result_t noritake_set_brightness(noritake_vfd_t *vfd, unsigned level)
{
    if (level < 1 || level > 8) return NORITAKE_INVALID_ARGUMENT;
    const uint8_t command[] = {0x1f, 0x58, (uint8_t)level};
    return send(vfd, command, sizeof(command));
}

static noritake_result_t screen_mode(noritake_vfd_t *vfd, uint8_t mode)
{
    const uint8_t command[] = {0x1f, 0x28, 0x61, 0x40, mode};
    return send(vfd, command, sizeof(command));
}

noritake_result_t noritake_power_save(noritake_vfd_t *vfd) { return screen_mode(vfd, 0); }
noritake_result_t noritake_power_on(noritake_vfd_t *vfd) { return screen_mode(vfd, 1); }
noritake_result_t noritake_all_dots_off(noritake_vfd_t *vfd) { return screen_mode(vfd, 2); }

bool noritake_frame_from_row_major(uint8_t *destination, size_t destination_size,
                                   const uint8_t *source, size_t source_size)
{
    if (destination == NULL || source == NULL || destination == source ||
        destination_size != NORITAKE_FRAME_BYTES || source_size != NORITAKE_FRAME_BYTES) {
        return false;
    }
    memset(destination, 0, destination_size);
    for (size_t y = 0; y < NORITAKE_HEIGHT; ++y) {
        for (size_t x = 0; x < NORITAKE_WIDTH; ++x) {
            const size_t bit = y * NORITAKE_WIDTH + x;
            if (source[bit / 8] & (0x80u >> (bit % 8))) {
                destination[x * NORITAKE_BANDS + y / 8] |= (uint8_t)(0x80u >> (y % 8));
            }
        }
    }
    return true;
}
