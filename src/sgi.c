/*
 * sgi.c - Standalone C99 SGI (IRIS RGB) reader/writer implementation
 * Copyright (c) 2026 Brad Vrabete (MIT License)
 */

#include "sgi.h"
#include "sgi_endian.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

const char *sgi_version(void) {
    return LIBSGI_VERSION_STRING;
}

static int sgi_validate_header(const sgi_header_t *hdr) {
    if (!hdr) return SGI_ERR_INVALID_ARG;
    if (hdr->magic != SGI_MAGIC) return SGI_ERR_BAD_MAGIC;
    if (hdr->storage != SGI_STORAGE_VERBATIM && hdr->storage != SGI_STORAGE_RLE) {
        return SGI_ERR_UNSUPPORTED;
    }
    if (hdr->bpc != 1 && hdr->bpc != 2) return SGI_ERR_UNSUPPORTED;
    if (hdr->xsize == 0 || hdr->ysize == 0 || hdr->zsize == 0) return SGI_ERR_INVALID_ARG;
    if (hdr->colormap != SGI_COLORMAP_NORMAL) return SGI_ERR_UNSUPPORTED;
    return SGI_OK;
}

const char *sgi_strerror(sgi_status_t status) {
    switch (status) {
    case SGI_OK:
        return "Success";
    case SGI_ERR_INVALID_ARG:
        return "Invalid argument";
    case SGI_ERR_IO:
        return "I/O error";
    case SGI_ERR_BAD_MAGIC:
        return "Invalid SGI magic number";
    case SGI_ERR_UNSUPPORTED:
        return "Unsupported SGI format feature";
    case SGI_ERR_CORRUPT:
        return "Corrupt SGI data";
    case SGI_ERR_OOM:
        return "Out of memory";
    case SGI_ERR_BUFFER_TOO_SMALL:
        return "Output buffer too small";
    default:
        return "Unknown error";
    }
}

void sgi_header_init(sgi_header_t *hdr, uint16_t width, uint16_t height, uint16_t channels,
                     uint8_t bpc, sgi_storage_t storage) {
    if (!hdr) return;
    memset(hdr, 0, sizeof(*hdr));
    hdr->magic = SGI_MAGIC;
    hdr->storage = (uint8_t)storage;
    hdr->bpc = bpc;
    hdr->xsize = width;
    hdr->ysize = height;
    hdr->zsize = channels;
    if (channels > 1) {
        hdr->dimension = 3;
    } else if (height > 1) {
        hdr->dimension = 2;
    } else {
        hdr->dimension = 1;
    }
    hdr->pixmin = 0;
    hdr->pixmax = (bpc == 2) ? 65535u : 255u;
    hdr->colormap = SGI_COLORMAP_NORMAL;
}

size_t sgi_pixel_buffer_size(const sgi_header_t *hdr) {
    if (sgi_validate_header(hdr) != SGI_OK) return 0;
    size_t w = hdr->xsize;
    size_t h = hdr->ysize;
    size_t c = hdr->zsize;
    size_t b = hdr->bpc;
    if (w > SIZE_MAX / h) return 0;
    size_t px = w * h;
    if (px > SIZE_MAX / c) return 0;
    size_t samples = px * c;
    if (samples > SIZE_MAX / b) return 0;
    return samples * b;
}

sgi_status_t sgi_header_decode(sgi_header_t *hdr, const uint8_t buf[SGI_HEADER_SIZE]) {
    if (!hdr || !buf) return SGI_ERR_INVALID_ARG;
    memset(hdr, 0, sizeof(*hdr));
    hdr->magic = sgi_read_be16(buf + 0);
    if (hdr->magic != SGI_MAGIC) return SGI_ERR_BAD_MAGIC;
    hdr->storage = buf[2];
    hdr->bpc = buf[3];
    hdr->dimension = sgi_read_be16(buf + 4);
    hdr->xsize = sgi_read_be16(buf + 6);
    hdr->ysize = sgi_read_be16(buf + 8);
    hdr->zsize = sgi_read_be16(buf + 10);
    hdr->pixmin = sgi_read_be32(buf + 12);
    hdr->pixmax = sgi_read_be32(buf + 16);
    memcpy(hdr->name, buf + 24, 79);
    hdr->name[79] = '\0';
    hdr->colormap = sgi_read_be32(buf + 104);
    return (sgi_status_t)sgi_validate_header(hdr);
}

sgi_status_t sgi_header_encode(const sgi_header_t *hdr, uint8_t buf[SGI_HEADER_SIZE]) {
    int st = sgi_validate_header(hdr);
    if (st != SGI_OK) return (sgi_status_t)st;
    if (!buf) return SGI_ERR_INVALID_ARG;

    memset(buf, 0, SGI_HEADER_SIZE);
    sgi_write_be16(buf + 0, SGI_MAGIC);
    buf[2] = hdr->storage;
    buf[3] = hdr->bpc;
    sgi_write_be16(buf + 4, hdr->dimension);
    sgi_write_be16(buf + 6, hdr->xsize);
    sgi_write_be16(buf + 8, hdr->ysize);
    sgi_write_be16(buf + 10, hdr->zsize);
    sgi_write_be32(buf + 12, hdr->pixmin);
    sgi_write_be32(buf + 16, hdr->pixmax);
    /* bytes 20..23 dummy1 = 0 */
    size_t name_len = strlen(hdr->name);
    if (name_len > 79) name_len = 79;
    memcpy(buf + 24, hdr->name, name_len);
    sgi_write_be32(buf + 104, hdr->colormap);
    /* bytes 108..511 dummy2 = 0 */
    return SGI_OK;
}

static int sgi_io_read_exact(const sgi_io_t *io, void *dst, size_t size) {
    uint8_t *p = (uint8_t *)dst;
    size_t total = 0;
    while (total < size) {
        size_t n = io->read(io->user, p + total, size - total);
        if (n == 0) return SGI_ERR_IO;
        total += n;
    }
    return SGI_OK;
}

static int sgi_io_write_exact(const sgi_io_t *io, const void *src, size_t size) {
    const uint8_t *p = (const uint8_t *)src;
    size_t total = 0;
    while (total < size) {
        size_t n = io->write(io->user, p + total, size - total);
        if (n == 0) return SGI_ERR_IO;
        total += n;
    }
    return SGI_OK;
}

static void sgi_store_sample(uint8_t *out_planar, size_t idx, uint8_t bpc, uint16_t val) {
    if (bpc == 1) {
        out_planar[idx] = (uint8_t)val;
    } else {
        ((uint16_t *)out_planar)[idx] = val;
    }
}

static uint16_t sgi_load_sample(const uint8_t *in_planar, size_t idx, uint8_t bpc) {
    if (bpc == 1) {
        return in_planar[idx];
    } else {
        return ((const uint16_t *)in_planar)[idx];
    }
}

static void sgi_planar_to_interleaved(const uint8_t *planar, uint8_t *interleaved, uint16_t w,
                                      uint16_t h, uint16_t c, uint8_t bpc) {
    size_t plane_samples = (size_t)w * h;
    if (bpc == 1) {
        for (size_t i = 0; i < plane_samples; ++i) {
            for (uint16_t ch = 0; ch < c; ++ch) {
                interleaved[i * c + ch] = planar[ch * plane_samples + i];
            }
        }
    } else {
        const uint16_t *src = (const uint16_t *)planar;
        uint16_t *dst = (uint16_t *)interleaved;
        for (size_t i = 0; i < plane_samples; ++i) {
            for (uint16_t ch = 0; ch < c; ++ch) {
                dst[i * c + ch] = src[ch * plane_samples + i];
            }
        }
    }
}

static void sgi_interleaved_to_planar(const uint8_t *interleaved, uint8_t *planar, uint16_t w,
                                      uint16_t h, uint16_t c, uint8_t bpc) {
    size_t plane_samples = (size_t)w * h;
    if (bpc == 1) {
        for (size_t i = 0; i < plane_samples; ++i) {
            for (uint16_t ch = 0; ch < c; ++ch) {
                planar[ch * plane_samples + i] = interleaved[i * c + ch];
            }
        }
    } else {
        const uint16_t *src = (const uint16_t *)interleaved;
        uint16_t *dst = (uint16_t *)planar;
        for (size_t i = 0; i < plane_samples; ++i) {
            for (uint16_t ch = 0; ch < c; ++ch) {
                dst[ch * plane_samples + i] = src[i * c + ch];
            }
        }
    }
}

static sgi_status_t sgi_rle_decompress_row(const uint8_t *src, size_t src_len, uint8_t *dst_row,
                                           uint16_t width, uint8_t bpc) {
    size_t pos = 0;
    uint16_t x = 0;

    while (pos < src_len) {
        uint16_t token;
        if (bpc == 1) {
            token = src[pos++];
        } else {
            if (pos + 2 > src_len) return SGI_ERR_CORRUPT;
            token = sgi_read_be16(src + pos);
            pos += 2;
        }

        uint16_t count = (uint16_t)(token & 0x7Fu);
        if (count == 0) {
            return (x == width) ? SGI_OK : SGI_ERR_CORRUPT;
        }
        if ((size_t)x + count > width) return SGI_ERR_CORRUPT;

        if (token & 0x80u) {
            size_t needed = (size_t)count * bpc;
            if (pos + needed > src_len) return SGI_ERR_CORRUPT;
            for (uint16_t i = 0; i < count; ++i) {
                uint16_t v = (bpc == 1) ? src[pos++] : sgi_read_be16(src + pos);
                if (bpc == 2) pos += 2;
                sgi_store_sample(dst_row, x++, bpc, v);
            }
        } else {
            if (pos + bpc > src_len) return SGI_ERR_CORRUPT;
            uint16_t v = (bpc == 1) ? src[pos++] : sgi_read_be16(src + pos);
            if (bpc == 2) pos += 2;
            for (uint16_t i = 0; i < count; ++i) {
                sgi_store_sample(dst_row, x++, bpc, v);
            }
        }
    }

    return (x == width) ? SGI_OK : SGI_ERR_CORRUPT;
}

static size_t sgi_rle_compress_row(const uint8_t *src_row, uint16_t width, uint8_t bpc,
                                   uint8_t *dst) {
    size_t out = 0;
    uint16_t i = 0;

    while (i < width) {
        uint16_t cur = sgi_load_sample(src_row, i, bpc);
        uint16_t run = 1;
        while (i + run < width && run < 127 && sgi_load_sample(src_row, i + run, bpc) == cur) {
            run++;
        }

        if (run >= 3) {
            if (bpc == 1) {
                dst[out++] = (uint8_t)run;
                dst[out++] = (uint8_t)cur;
            } else {
                sgi_write_be16(dst + out, run);
                out += 2;
                sgi_write_be16(dst + out, cur);
                out += 2;
            }
            i = (uint16_t)(i + run);
        } else {
            uint16_t lit_start = i;
            uint16_t lit_len = 0;
            while (i < width && lit_len < 127) {
                uint16_t v = sgi_load_sample(src_row, i, bpc);
                uint16_t next_run = 1;
                while (i + next_run < width && next_run < 3 &&
                       sgi_load_sample(src_row, i + next_run, bpc) == v) {
                    next_run++;
                }
                if (next_run >= 3 && lit_len > 0) break;
                lit_len++;
                i++;
            }
            if (bpc == 1) {
                dst[out++] = (uint8_t)(0x80u | lit_len);
                for (uint16_t k = 0; k < lit_len; ++k) {
                    dst[out++] = (uint8_t)sgi_load_sample(src_row, lit_start + k, 1);
                }
            } else {
                sgi_write_be16(dst + out, (uint16_t)(0x80u | lit_len));
                out += 2;
                for (uint16_t k = 0; k < lit_len; ++k) {
                    sgi_write_be16(dst + out, sgi_load_sample(src_row, lit_start + k, 2));
                    out += 2;
                }
            }
        }
    }

    /* End-of-scanline marker (0). */
    if (bpc == 1) {
        dst[out++] = 0;
    } else {
        sgi_write_be16(dst + out, 0);
        out += 2;
    }
    return out;
}

sgi_status_t sgi_read_io(const sgi_io_t *io, sgi_header_t *hdr, sgi_layout_t layout,
                         void **out_pixels, size_t *out_size) {
    if (!io || !io->read || !hdr || !out_pixels) return SGI_ERR_INVALID_ARG;
    *out_pixels = NULL;
    if (out_size) *out_size = 0;

    uint8_t hdr_buf[SGI_HEADER_SIZE];
    if (sgi_io_read_exact(io, hdr_buf, SGI_HEADER_SIZE) != SGI_OK) return SGI_ERR_IO;

    sgi_status_t st = sgi_header_decode(hdr, hdr_buf);
    if (st != SGI_OK) return st;

    size_t total_bytes = sgi_pixel_buffer_size(hdr);
    if (total_bytes == 0) return SGI_ERR_INVALID_ARG;

    uint8_t *planar = (uint8_t *)malloc(total_bytes);
    if (!planar) return SGI_ERR_OOM;

    if (hdr->storage == SGI_STORAGE_VERBATIM) {
        if (sgi_io_read_exact(io, planar, total_bytes) != SGI_OK) {
            free(planar);
            return SGI_ERR_IO;
        }
        if (hdr->bpc == 2) {
            size_t count = total_bytes / 2;
            uint16_t *samples = (uint16_t *)planar;
            for (size_t i = 0; i < count; ++i) {
                samples[i] = sgi_read_be16(planar + i * 2);
            }
        }
    } else {
        if (!io->seek) {
            free(planar);
            return SGI_ERR_INVALID_ARG;
        }
        size_t tab_entries = (size_t)hdr->ysize * hdr->zsize;
        size_t tab_bytes = tab_entries * 4;
        uint8_t *tab_raw = (uint8_t *)malloc(tab_bytes * 2);
        if (!tab_raw) {
            free(planar);
            return SGI_ERR_OOM;
        }
        if (sgi_io_read_exact(io, tab_raw, tab_bytes * 2) != SGI_OK) {
            free(tab_raw);
            free(planar);
            return SGI_ERR_IO;
        }

        uint32_t max_rle = 0;
        for (size_t i = 0; i < tab_entries; ++i) {
            uint32_t len = sgi_read_be32(tab_raw + tab_bytes + i * 4);
            if (len > max_rle) max_rle = len;
        }
        uint8_t *rle_buf = (uint8_t *)malloc(max_rle > 0 ? max_rle : 1);
        if (!rle_buf) {
            free(tab_raw);
            free(planar);
            return SGI_ERR_OOM;
        }

        size_t row_bytes = (size_t)hdr->xsize * hdr->bpc;
        for (size_t row = 0; row < tab_entries; ++row) {
            uint32_t off = sgi_read_be32(tab_raw + row * 4);
            uint32_t len = sgi_read_be32(tab_raw + tab_bytes + row * 4);
            if (off < SGI_HEADER_SIZE + tab_bytes * 2 || len == 0) {
                free(rle_buf);
                free(tab_raw);
                free(planar);
                return SGI_ERR_CORRUPT;
            }
            if (io->seek(io->user, (int64_t)off, SEEK_SET) != 0) {
                free(rle_buf);
                free(tab_raw);
                free(planar);
                return SGI_ERR_IO;
            }
            if (sgi_io_read_exact(io, rle_buf, len) != SGI_OK) {
                free(rle_buf);
                free(tab_raw);
                free(planar);
                return SGI_ERR_IO;
            }
            st = sgi_rle_decompress_row(rle_buf, len, planar + row * row_bytes, hdr->xsize,
                                        hdr->bpc);
            if (st != SGI_OK) {
                free(rle_buf);
                free(tab_raw);
                free(planar);
                return st;
            }
        }
        free(rle_buf);
        free(tab_raw);
    }

    if (layout == SGI_LAYOUT_INTERLEAVED && hdr->zsize > 1) {
        uint8_t *interleaved = (uint8_t *)malloc(total_bytes);
        if (!interleaved) {
            free(planar);
            return SGI_ERR_OOM;
        }
        sgi_planar_to_interleaved(planar, interleaved, hdr->xsize, hdr->ysize, hdr->zsize,
                                  hdr->bpc);
        free(planar);
        *out_pixels = interleaved;
    } else {
        *out_pixels = planar;
    }

    if (out_size) *out_size = total_bytes;
    return SGI_OK;
}

sgi_status_t sgi_write_io(const sgi_io_t *io, const sgi_header_t *hdr, sgi_layout_t layout,
                          const void *pixels) {
    if (!io || !io->write || !hdr || !pixels) return SGI_ERR_INVALID_ARG;

    uint8_t hdr_buf[SGI_HEADER_SIZE];
    sgi_status_t st = sgi_header_encode(hdr, hdr_buf);
    if (st != SGI_OK) return st;

    size_t total_bytes = sgi_pixel_buffer_size(hdr);
    if (total_bytes == 0) return SGI_ERR_INVALID_ARG;

    const uint8_t *planar = (const uint8_t *)pixels;
    uint8_t *tmp_planar = NULL;
    if (layout == SGI_LAYOUT_INTERLEAVED && hdr->zsize > 1) {
        tmp_planar = (uint8_t *)malloc(total_bytes);
        if (!tmp_planar) return SGI_ERR_OOM;
        sgi_interleaved_to_planar((const uint8_t *)pixels, tmp_planar, hdr->xsize, hdr->ysize,
                                  hdr->zsize, hdr->bpc);
        planar = tmp_planar;
    }

    if (sgi_io_write_exact(io, hdr_buf, SGI_HEADER_SIZE) != SGI_OK) {
        free(tmp_planar);
        return SGI_ERR_IO;
    }

    if (hdr->storage == SGI_STORAGE_VERBATIM) {
        if (hdr->bpc == 1) {
            if (sgi_io_write_exact(io, planar, total_bytes) != SGI_OK) {
                free(tmp_planar);
                return SGI_ERR_IO;
            }
        } else {
            size_t row_bytes = (size_t)hdr->xsize * 2;
            uint8_t *be_row = (uint8_t *)malloc(row_bytes);
            if (!be_row) {
                free(tmp_planar);
                return SGI_ERR_OOM;
            }
            size_t rows = (size_t)hdr->ysize * hdr->zsize;
            const uint16_t *src16 = (const uint16_t *)planar;
            for (size_t r = 0; r < rows; ++r) {
                for (uint16_t x = 0; x < hdr->xsize; ++x) {
                    sgi_write_be16(be_row + x * 2, src16[r * hdr->xsize + x]);
                }
                if (sgi_io_write_exact(io, be_row, row_bytes) != SGI_OK) {
                    free(be_row);
                    free(tmp_planar);
                    return SGI_ERR_IO;
                }
            }
            free(be_row);
        }
    } else {
        if (!io->seek) {
            free(tmp_planar);
            return SGI_ERR_INVALID_ARG;
        }
        size_t tab_entries = (size_t)hdr->ysize * hdr->zsize;
        size_t tab_bytes = tab_entries * 4;
        uint8_t *tab_raw = (uint8_t *)calloc(tab_bytes * 2, 1);
        if (!tab_raw) {
            free(tmp_planar);
            return SGI_ERR_OOM;
        }
        /* Write placeholder offset/length tables. */
        if (sgi_io_write_exact(io, tab_raw, tab_bytes * 2) != SGI_OK) {
            free(tab_raw);
            free(tmp_planar);
            return SGI_ERR_IO;
        }

        size_t max_row_out = ((size_t)hdr->xsize * 2 + 4) * hdr->bpc;
        uint8_t *rle_row = (uint8_t *)malloc(max_row_out);
        if (!rle_row) {
            free(tab_raw);
            free(tmp_planar);
            return SGI_ERR_OOM;
        }

        size_t row_bytes = (size_t)hdr->xsize * hdr->bpc;
        uint64_t cur_offset = (uint64_t)SGI_HEADER_SIZE + (uint64_t)tab_bytes * 2;
        for (size_t row = 0; row < tab_entries; ++row) {
            size_t rle_len =
                sgi_rle_compress_row(planar + row * row_bytes, hdr->xsize, hdr->bpc, rle_row);
            if (cur_offset > UINT32_MAX || rle_len > UINT32_MAX) {
                free(rle_row);
                free(tab_raw);
                free(tmp_planar);
                return SGI_ERR_UNSUPPORTED;
            }
            sgi_write_be32(tab_raw + row * 4, (uint32_t)cur_offset);
            sgi_write_be32(tab_raw + tab_bytes + row * 4, (uint32_t)rle_len);
            if (sgi_io_write_exact(io, rle_row, rle_len) != SGI_OK) {
                free(rle_row);
                free(tab_raw);
                free(tmp_planar);
                return SGI_ERR_IO;
            }
            cur_offset += rle_len;
        }
        free(rle_row);

        if (io->seek(io->user, SGI_HEADER_SIZE, SEEK_SET) != 0 ||
            sgi_io_write_exact(io, tab_raw, tab_bytes * 2) != SGI_OK) {
            free(tab_raw);
            free(tmp_planar);
            return SGI_ERR_IO;
        }
        free(tab_raw);
    }

    free(tmp_planar);
    return SGI_OK;
}

/* FILE* adapters */
static size_t sgi_fp_read(void *user, void *dst, size_t size) {
    return fread(dst, 1, size, (FILE *)user);
}
static size_t sgi_fp_write(void *user, const void *src, size_t size) {
    return fwrite(src, 1, size, (FILE *)user);
}
static int sgi_fp_seek(void *user, int64_t offset, int whence) {
#if defined(_WIN32)
    return _fseeki64((FILE *)user, offset, whence);
#else
    return fseeko((FILE *)user, (off_t)offset, whence);
#endif
}

sgi_status_t sgi_read_fp(FILE *fp, sgi_header_t *hdr, sgi_layout_t layout, void **out_pixels,
                         size_t *out_size) {
    if (!fp) return SGI_ERR_INVALID_ARG;
    sgi_io_t io = {fp, sgi_fp_read, NULL, sgi_fp_seek};
    return sgi_read_io(&io, hdr, layout, out_pixels, out_size);
}

sgi_status_t sgi_write_fp(FILE *fp, const sgi_header_t *hdr, sgi_layout_t layout,
                          const void *pixels) {
    if (!fp) return SGI_ERR_INVALID_ARG;
    sgi_io_t io = {fp, NULL, sgi_fp_write, sgi_fp_seek};
    return sgi_write_io(&io, hdr, layout, pixels);
}

sgi_status_t sgi_read_file(const char *path, sgi_header_t *hdr, sgi_layout_t layout,
                           void **out_pixels, size_t *out_size) {
    if (!path) return SGI_ERR_INVALID_ARG;
    FILE *fp = fopen(path, "rb");
    if (!fp) return SGI_ERR_IO;
    sgi_status_t st = sgi_read_fp(fp, hdr, layout, out_pixels, out_size);
    fclose(fp);
    return st;
}

sgi_status_t sgi_write_file(const char *path, const sgi_header_t *hdr, sgi_layout_t layout,
                            const void *pixels) {
    if (!path) return SGI_ERR_INVALID_ARG;
    FILE *fp = fopen(path, "wb");
    if (!fp) return SGI_ERR_IO;
    sgi_status_t st = sgi_write_fp(fp, hdr, layout, pixels);
    if (fclose(fp) != 0 && st == SGI_OK) st = SGI_ERR_IO;
    return st;
}

/* Memory adapters */
typedef struct sgi_mem_stream {
    uint8_t *buf;
    size_t size;
    size_t pos;
    size_t max_written;
} sgi_mem_stream_t;

static size_t sgi_mem_read(void *user, void *dst, size_t size) {
    sgi_mem_stream_t *m = (sgi_mem_stream_t *)user;
    if (m->pos >= m->size) return 0;
    size_t avail = m->size - m->pos;
    size_t n = (size < avail) ? size : avail;
    memcpy(dst, m->buf + m->pos, n);
    m->pos += n;
    return n;
}

static size_t sgi_mem_write(void *user, const void *src, size_t size) {
    sgi_mem_stream_t *m = (sgi_mem_stream_t *)user;
    if (m->pos >= m->size || size > m->size - m->pos) return 0;
    memcpy(m->buf + m->pos, src, size);
    m->pos += size;
    if (m->pos > m->max_written) m->max_written = m->pos;
    return size;
}

static int sgi_mem_seek(void *user, int64_t offset, int whence) {
    sgi_mem_stream_t *m = (sgi_mem_stream_t *)user;
    int64_t target = 0;
    if (whence == SEEK_SET)
        target = offset;
    else if (whence == SEEK_CUR)
        target = (int64_t)m->pos + offset;
    else if (whence == SEEK_END)
        target = (int64_t)m->size + offset;
    else
        return -1;
    if (target < 0 || (uint64_t)target > m->size) return -1;
    m->pos = (size_t)target;
    return 0;
}

sgi_status_t sgi_read_memory(const void *data, size_t size, sgi_header_t *hdr, sgi_layout_t layout,
                             void **out_pixels, size_t *out_size) {
    if (!data || size < SGI_HEADER_SIZE) return SGI_ERR_INVALID_ARG;
    sgi_mem_stream_t m = {(uint8_t *)data, size, 0, 0};
    sgi_io_t io = {&m, sgi_mem_read, NULL, sgi_mem_seek};
    return sgi_read_io(&io, hdr, layout, out_pixels, out_size);
}

sgi_status_t sgi_write_memory(void *data, size_t capacity, size_t *out_written,
                              const sgi_header_t *hdr, sgi_layout_t layout, const void *pixels) {
    if (!data || capacity < SGI_HEADER_SIZE) return SGI_ERR_BUFFER_TOO_SMALL;
    sgi_mem_stream_t m = {(uint8_t *)data, capacity, 0, 0};
    sgi_io_t io = {&m, NULL, sgi_mem_write, sgi_mem_seek};
    sgi_status_t st = sgi_write_io(&io, hdr, layout, pixels);
    if (out_written) *out_written = m.max_written;
    return st;
}

void sgi_free(void *ptr) {
    free(ptr);
}
