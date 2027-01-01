/*
 * test_sgi.c - Unit and round-trip tests for libsgi
 * Copyright (c) 2026 Brad Vrabete (MIT License)
 */

#include "sgi.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_header_roundtrip(void) {
    sgi_header_t in_hdr;
    sgi_header_init(&in_hdr, 320, 240, 3, 1, SGI_STORAGE_RLE);
    snprintf(in_hdr.name, sizeof(in_hdr.name), "test_sgi_image");

    uint8_t raw[SGI_HEADER_SIZE];
    assert(sgi_header_encode(&in_hdr, raw) == SGI_OK);

    sgi_header_t out_hdr;
    assert(sgi_header_decode(&out_hdr, raw) == SGI_OK);
    assert(out_hdr.magic == SGI_MAGIC);
    assert(out_hdr.storage == SGI_STORAGE_RLE);
    assert(out_hdr.bpc == 1);
    assert(out_hdr.dimension == 3);
    assert(out_hdr.xsize == 320);
    assert(out_hdr.ysize == 240);
    assert(out_hdr.zsize == 3);
    assert(out_hdr.pixmin == 0);
    assert(out_hdr.pixmax == 255);
    assert(strcmp(out_hdr.name, "test_sgi_image") == 0);

    /* Corrupt magic */
    raw[0] = 0;
    assert(sgi_header_decode(&out_hdr, raw) == SGI_ERR_BAD_MAGIC);
}

static void test_8bit_verbatim_and_rle(void) {
    const uint16_t w = 17, h = 9, c = 4;
    size_t px_bytes = (size_t)w * h * c;
    uint8_t *pixels = (uint8_t *)malloc(px_bytes);
    assert(pixels != NULL);

    /* Mix of runs and gradients */
    for (uint16_t y = 0; y < h; ++y) {
        for (uint16_t x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * w + x) * c;
            pixels[idx + 0] = (x < 8) ? 42 : (uint8_t)(x * 13 + y);
            pixels[idx + 1] = (uint8_t)(y * 25);
            pixels[idx + 2] = (x % 3 == 0) ? 200 : (uint8_t)(x + y);
            pixels[idx + 3] = 255;
        }
    }

    sgi_storage_t modes[2] = {SGI_STORAGE_VERBATIM, SGI_STORAGE_RLE};
    for (int m = 0; m < 2; ++m) {
        sgi_header_t hdr;
        sgi_header_init(&hdr, w, h, c, 1, modes[m]);

        uint8_t mem[65536];
        size_t written = 0;
        assert(sgi_write_memory(mem, sizeof(mem), &written, &hdr, SGI_LAYOUT_INTERLEAVED, pixels) ==
               SGI_OK);
        assert(written > SGI_HEADER_SIZE);

        sgi_header_t out_hdr;
        void *decoded = NULL;
        size_t out_size = 0;
        assert(sgi_read_memory(mem, written, &out_hdr, SGI_LAYOUT_INTERLEAVED, &decoded,
                               &out_size) == SGI_OK);
        assert(out_size == px_bytes);
        assert(memcmp(pixels, decoded, px_bytes) == 0);
        sgi_free(decoded);
    }

    free(pixels);
}

static void test_16bit_planar_and_file(void) {
    const uint16_t w = 12, h = 7, c = 3;
    size_t samples = (size_t)w * h * c;
    uint16_t *pixels = (uint16_t *)malloc(samples * sizeof(uint16_t));
    assert(pixels != NULL);

    for (size_t i = 0; i < samples; ++i) {
        pixels[i] = (uint16_t)((i % 5 == 0) ? 0x1234 : (i * 257) & 0xFFFFu);
    }

    const char *tmp_path = "test_sgi_16bit.sgi";
    sgi_header_t hdr;
    sgi_header_init(&hdr, w, h, c, 2, SGI_STORAGE_RLE);
    assert(sgi_write_file(tmp_path, &hdr, SGI_LAYOUT_PLANAR, pixels) == SGI_OK);

    sgi_header_t out_hdr;
    void *decoded = NULL;
    size_t out_size = 0;
    assert(sgi_read_file(tmp_path, &out_hdr, SGI_LAYOUT_PLANAR, &decoded, &out_size) == SGI_OK);
    assert(out_size == samples * sizeof(uint16_t));
    assert(memcmp(pixels, decoded, out_size) == 0);

    sgi_free(decoded);
    free(pixels);
    remove(tmp_path);
}

static void test_grayscale_verbatim(void) {
    const uint16_t w = 8, h = 4, c = 1;
    uint8_t pixels[32];
    for (int i = 0; i < 32; ++i)
        pixels[i] = (uint8_t)(i * 7);

    sgi_header_t hdr;
    sgi_header_init(&hdr, w, h, c, 1, SGI_STORAGE_VERBATIM);

    uint8_t mem[1024];
    size_t written = 0;
    assert(sgi_write_memory(mem, sizeof(mem), &written, &hdr, SGI_LAYOUT_INTERLEAVED, pixels) ==
           SGI_OK);
    assert(written == SGI_HEADER_SIZE + 32);

    sgi_header_t out_hdr;
    void *decoded = NULL;
    size_t out_size = 0;
    assert(sgi_read_memory(mem, written, &out_hdr, SGI_LAYOUT_INTERLEAVED, &decoded, &out_size) ==
           SGI_OK);
    assert(out_size == 32);
    assert(memcmp(pixels, decoded, 32) == 0);
    sgi_free(decoded);
}

int main(void) {
    test_header_roundtrip();
    test_8bit_verbatim_and_rle();
    test_16bit_planar_and_file();
    test_grayscale_verbatim();
    printf("All libsgi tests passed.\n");
    return 0;
}
