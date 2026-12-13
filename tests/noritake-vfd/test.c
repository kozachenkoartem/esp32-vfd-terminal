#include "noritake_vfd.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    uint8_t bytes[1024];
    size_t count;
    size_t fail_at;
} fake_t;

static bool write_byte(void *context, uint8_t byte)
{
    fake_t *fake = context;
    if (fake->count == fake->fail_at) return false;
    assert(fake->count < sizeof(fake->bytes));
    fake->bytes[fake->count++] = byte;
    return true;
}

static void check_conversion(void)
{
    uint8_t source[NORITAKE_FRAME_BYTES] = {0};
    uint8_t destination[NORITAKE_FRAME_BYTES];
    const unsigned points[][2] = {{0, 0}, {139, 0}, {0, 1}, {139, 1},
                                  {17, 7}, {17, 8}, {139, 31}};
    for (size_t i = 0; i < sizeof(points) / sizeof(points[0]); ++i) {
        const unsigned bit = points[i][1] * NORITAKE_WIDTH + points[i][0];
        source[bit / 8] |= (uint8_t)(0x80u >> (bit % 8));
    }
    assert(!noritake_frame_from_row_major(destination, sizeof(destination) - 1,
                                          source, sizeof(source)));
    assert(!noritake_frame_from_row_major(source, sizeof(source), source, sizeof(source)));
    assert(noritake_frame_from_row_major(destination, sizeof(destination), source, sizeof(source)));
    for (unsigned y = 0; y < NORITAKE_HEIGHT; ++y) {
        for (unsigned x = 0; x < NORITAKE_WIDTH; ++x) {
            bool expected = false;
            for (size_t i = 0; i < sizeof(points) / sizeof(points[0]); ++i) {
                expected |= points[i][0] == x && points[i][1] == y;
            }
            bool actual = (destination[x * NORITAKE_BANDS + y / 8] & (0x80u >> (y % 8))) != 0;
            assert(actual == expected);
        }
    }
}

int main(void)
{
    noritake_vfd_t vfd;
    fake_t fake = {.fail_at = SIZE_MAX};
    assert(noritake_init(&vfd, write_byte, &fake) == NORITAKE_OK);
    assert(noritake_set_brightness(&vfd, 0) == NORITAKE_INVALID_ARGUMENT);
    assert(noritake_set_brightness(&vfd, 9) == NORITAKE_INVALID_ARGUMENT);
    assert(fake.count == 0);
    assert(noritake_set_brightness(&vfd, 8) == NORITAKE_OK);
    assert(noritake_power_save(&vfd) == NORITAKE_OK);
    assert(noritake_power_on(&vfd) == NORITAKE_OK);
    assert(noritake_all_dots_off(&vfd) == NORITAKE_OK);
    const uint8_t expected[] = {0x1f, 0x58, 8, 0x1f, 0x28, 0x61, 0x40, 0,
                                0x1f, 0x28, 0x61, 0x40, 1,
                                0x1f, 0x28, 0x61, 0x40, 2};
    assert(fake.count == sizeof(expected));
    assert(memcmp(fake.bytes, expected, sizeof(expected)) == 0);

    fake.count = 0;
    uint8_t frame[NORITAKE_FRAME_BYTES];
    for (size_t i = 0; i < sizeof(frame); ++i) frame[i] = (uint8_t)i;
    assert(noritake_show_frame(&vfd, frame, sizeof(frame) - 1) == NORITAKE_INVALID_ARGUMENT);
    assert(fake.count == 0);
    assert(noritake_show_frame(&vfd, frame, sizeof(frame)) == NORITAKE_OK);
    const uint8_t header[] = {0x1f, 0x24, 0, 0, 0, 0, 0x1f, 0x28, 0x66,
                              0x11, 140, 0, 4, 0, 1};
    assert(fake.count == sizeof(header) + sizeof(frame));
    assert(memcmp(fake.bytes, header, sizeof(header)) == 0);
    assert(memcmp(fake.bytes + sizeof(header), frame, sizeof(frame)) == 0);

    fake.count = 0;
    assert(noritake_show_columns(&vfd, frame, sizeof(frame), 31, 4) == NORITAKE_OK);
    const uint8_t columns_header[] = {0x1f, 0x24, 31, 0, 0, 0, 0x1f, 0x28, 0x66,
                                      0x11, 4, 0, 4, 0, 1};
    assert(fake.count == sizeof(columns_header) + 4 * NORITAKE_BANDS);
    assert(memcmp(fake.bytes, columns_header, sizeof(columns_header)) == 0);
    assert(memcmp(fake.bytes + sizeof(columns_header), frame + 31 * NORITAKE_BANDS,
                  4 * NORITAKE_BANDS) == 0);
    fake.count = 0;
    assert(noritake_show_columns(&vfd, frame, sizeof(frame), 139, 1) == NORITAKE_OK);
    fake.count = 0;
    assert(noritake_show_columns(&vfd, frame, sizeof(frame), 139, 2) == NORITAKE_INVALID_ARGUMENT);
    assert(noritake_show_columns(&vfd, frame, sizeof(frame), 0, 0) == NORITAKE_INVALID_ARGUMENT);
    assert(noritake_show_columns(&vfd, frame, sizeof(frame) - 1, 0, 1) == NORITAKE_INVALID_ARGUMENT);
    assert(fake.count == 0);

    const size_t failures[] = {0, 5, 14, 15, 100, sizeof(header) + sizeof(frame) - 1};
    for (size_t i = 0; i < sizeof(failures) / sizeof(failures[0]); ++i) {
        fake.count = 0;
        fake.fail_at = failures[i];
        assert(noritake_init(&vfd, write_byte, &fake) == NORITAKE_OK);
        assert(noritake_show_frame(&vfd, frame, sizeof(frame)) == NORITAKE_IO_ERROR);
        assert(fake.count == failures[i]);
        assert(noritake_power_on(&vfd) == NORITAKE_FAULT);
        assert(noritake_power_save(&vfd) == NORITAKE_FAULT);
        assert(noritake_set_brightness(&vfd, 4) == NORITAKE_FAULT);
        assert(noritake_show_frame(&vfd, frame, sizeof(frame)) == NORITAKE_FAULT);
        assert(fake.count == failures[i]);
    }
    fake.count = 0;
    fake.fail_at = sizeof(columns_header) + 2;
    assert(noritake_init(&vfd, write_byte, &fake) == NORITAKE_OK);
    assert(noritake_show_columns(&vfd, frame, sizeof(frame), 31, 4) == NORITAKE_IO_ERROR);
    assert(noritake_show_frame(&vfd, frame, sizeof(frame)) == NORITAKE_FAULT);
    assert(fake.count == sizeof(columns_header) + 2);
    check_conversion();
    return 0;
}
