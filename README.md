# libsgi

A standalone, zero-dependency C99 library for reading and writing Silicon Graphics (SGI / IRIS RGB) image files (`.sgi`, `.rgb`, `.rgba`, `.bw`).

> **Background:** Derived from header serialization code originally written (2003–2005) for processing Dalsa Origin digital cinema camera output and stereoscopic 3D post-production pipelines.

## Features

- Pure C99 public ABI (`sgi.h`) with `extern "C"` guards for C++ compatibility
- Verbatim (uncompressed) and RLE-compressed (`Storage == 1`) reading and writing
- 8-bit (`bpc = 1`) and 16-bit (`bpc = 2`) per channel, big-endian safe
- Both interleaved (`RGBRGB...`) and planar (`RRR...GGG...BBB...`) pixel layouts
- Stream-agnostic I/O: `FILE*`, file paths, memory buffers, or custom `sgi_io_t` callbacks
- CMake build system with `pkg-config` (`libsgi.pc`) support

## Building & Testing

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Quick Example

```c
#include <sgi.h>

sgi_header_t hdr;
void *pixels = NULL;
size_t size = 0;

if (sgi_read_file("image.sgi", &hdr, SGI_LAYOUT_INTERLEAVED, &pixels, &size) == SGI_OK) {
    /* Use pixels (hdr.xsize * hdr.ysize * hdr.zsize * hdr.bpc bytes) */
    sgi_free(pixels);
}
```
