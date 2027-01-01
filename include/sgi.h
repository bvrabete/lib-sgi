/*
 * sgi.h - Public C99 API for libsgi (Silicon Graphics / IRIS RGB image format)
 * Copyright (c) 2026 Brad Vrabete (MIT License)
 */

#ifndef SGI_H
#define SGI_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LIBSGI_VERSION_MAJOR 1
#define LIBSGI_VERSION_MINOR 1
#define LIBSGI_VERSION_PATCH 1
#define LIBSGI_VERSION_STRING "1.1.1"

#define SGI_MAGIC 474
#define SGI_HEADER_SIZE 512

typedef enum sgi_status {
  SGI_OK = 0,
  SGI_ERR_INVALID_ARG = -1,
  SGI_ERR_IO = -2,
  SGI_ERR_BAD_MAGIC = -3,
  SGI_ERR_UNSUPPORTED = -4,
  SGI_ERR_CORRUPT = -5,
  SGI_ERR_OOM = -6,
  SGI_ERR_BUFFER_TOO_SMALL = -7
} sgi_status_t;

typedef enum sgi_storage {
  SGI_STORAGE_VERBATIM = 0,
  SGI_STORAGE_RLE = 1
} sgi_storage_t;

typedef enum sgi_colormap {
  SGI_COLORMAP_NORMAL = 0,
  SGI_COLORMAP_DITHERED = 1,
  SGI_COLORMAP_SCREEN = 2,
  SGI_COLORMAP_COLORMAP = 3
} sgi_colormap_t;

typedef enum sgi_layout {
  SGI_LAYOUT_INTERLEAVED = 0, /* RGBRGB... (host endianness for 16-bit) */
  SGI_LAYOUT_PLANAR = 1 /* RRR...GGG...BBB... (host endianness for 16-bit) */
} sgi_layout_t;

typedef struct sgi_header {
  uint16_t magic;     /* 474 */
  uint8_t storage;    /* sgi_storage_t: 0 = verbatim, 1 = RLE */
  uint8_t bpc;        /* Bytes per channel: 1 or 2 */
  uint16_t dimension; /* 1, 2, or 3 */
  uint16_t xsize;     /* Width in pixels */
  uint16_t ysize;     /* Height in pixels */
  uint16_t zsize;     /* Number of channels (1=BW, 3=RGB, 4=RGBA) */
  uint32_t pixmin;    /* Minimum pixel value */
  uint32_t pixmax;    /* Maximum pixel value */
  char name[80];      /* Null-terminated image name */
  uint32_t colormap;  /* sgi_colormap_t */
} sgi_header_t;

/* Custom I/O stream callbacks (like libjpeg/libpng). */
typedef size_t (*sgi_read_fn)(void *user, void *dst, size_t size);
typedef size_t (*sgi_write_fn)(void *user, const void *src, size_t size);
typedef int (*sgi_seek_fn)(void *user, int64_t offset, int whence);

typedef struct sgi_io {
  void *user;
  sgi_read_fn read;
  sgi_write_fn write;
  sgi_seek_fn seek; /* Required for RLE reading/writing */
} sgi_io_t;

/* Return library version string (e.g. "1.0.0"). */
const char *sgi_version(void);

/* Return human-readable error message for a status code. */
const char *sgi_strerror(sgi_status_t status);

/* Initialize a header with sensible defaults for the given dimensions. */
void sgi_header_init(sgi_header_t *hdr, uint16_t width, uint16_t height,
                     uint16_t channels, uint8_t bpc, sgi_storage_t storage);

/* Compute required pixel buffer size in bytes (returns 0 on overflow/invalid).
 */
size_t sgi_pixel_buffer_size(const sgi_header_t *hdr);

/* Low-level header serialization (exactly 512 bytes). */
sgi_status_t sgi_header_decode(sgi_header_t *hdr,
                               const uint8_t buf[SGI_HEADER_SIZE]);
sgi_status_t sgi_header_encode(const sgi_header_t *hdr,
                               uint8_t buf[SGI_HEADER_SIZE]);

/* Read/write via custom I/O callbacks.
 * On read: *out_pixels is allocated with malloc() and must be freed with
 * sgi_free().
 */
sgi_status_t sgi_read_io(const sgi_io_t *io, sgi_header_t *hdr,
                         sgi_layout_t layout, void **out_pixels,
                         size_t *out_size);
sgi_status_t sgi_write_io(const sgi_io_t *io, const sgi_header_t *hdr,
                          sgi_layout_t layout, const void *pixels);

/* Convenience wrappers for FILE*, file paths, and memory buffers. */
sgi_status_t sgi_read_file(const char *path, sgi_header_t *hdr,
                           sgi_layout_t layout, void **out_pixels,
                           size_t *out_size);
sgi_status_t sgi_write_file(const char *path, const sgi_header_t *hdr,
                            sgi_layout_t layout, const void *pixels);

sgi_status_t sgi_read_fp(FILE *fp, sgi_header_t *hdr, sgi_layout_t layout,
                         void **out_pixels, size_t *out_size);
sgi_status_t sgi_write_fp(FILE *fp, const sgi_header_t *hdr,
                          sgi_layout_t layout, const void *pixels);

sgi_status_t sgi_read_memory(const void *data, size_t size, sgi_header_t *hdr,
                             sgi_layout_t layout, void **out_pixels,
                             size_t *out_size);
sgi_status_t sgi_write_memory(void *data, size_t capacity, size_t *out_written,
                              const sgi_header_t *hdr, sgi_layout_t layout,
                              const void *pixels);

/* Free pixel buffer allocated by sgi_read_*. */
void sgi_free(void *ptr);

#ifdef __cplusplus
}
#endif

#endif /* SGI_H */
