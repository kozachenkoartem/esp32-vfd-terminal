#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    NORITAKE_WIDTH = 140,
    NORITAKE_HEIGHT = 32,
    NORITAKE_BANDS = 4,
    NORITAKE_FRAME_BYTES = NORITAKE_WIDTH * NORITAKE_BANDS,
};

typedef enum {
    NORITAKE_OK,
    NORITAKE_INVALID_ARGUMENT,
    NORITAKE_IO_ERROR,
    NORITAKE_FAULT,
} noritake_result_t;

/* Передаёт один байт с проверкой готовности; false означает неопределённое состояние. */
typedef bool (*noritake_write_byte_t)(void *context, uint8_t byte);

typedef struct {
    noritake_write_byte_t write_byte;
    void *context;
    bool fault;
} noritake_vfd_t;

/* Инициализировать только при известном состоянии парсера дисплея. */
noritake_result_t noritake_init(noritake_vfd_t *vfd, noritake_write_byte_t write_byte,
                                void *context);
/* Вызовы одного экземпляра должны быть сериализованы владельцем. */
noritake_result_t noritake_show_frame(noritake_vfd_t *vfd, const uint8_t *frame,
                                      size_t size);
/* Экспериментально: обновить столбцы полной высоты из буфера дисплея. */
noritake_result_t noritake_show_columns(noritake_vfd_t *vfd, const uint8_t *frame,
                                        size_t size, unsigned x, unsigned width);
noritake_result_t noritake_set_brightness(noritake_vfd_t *vfd, unsigned level);
noritake_result_t noritake_power_save(noritake_vfd_t *vfd);
noritake_result_t noritake_power_on(noritake_vfd_t *vfd);
noritake_result_t noritake_all_dots_off(noritake_vfd_t *vfd);

/* Вход и выход — разные неперекрывающиеся буферы по 560 байт. */
bool noritake_frame_from_row_major(uint8_t *destination, size_t destination_size,
                                   const uint8_t *source, size_t source_size);

#ifdef __cplusplus
}
#endif
