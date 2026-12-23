/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
    Copyright (C) 2026 Scan Tailor Experimental contributors

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "BlockCache.h"
#include <QVector>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <mutex>
#if defined(_WIN32) || defined(__GLIBC__)
#include <malloc.h>
#endif

namespace imageproc
{

namespace block_cache
{

namespace
{

struct Block {
    void* ptr;
    std::size_t size;
};

std::size_t const MAX_BLOCKS = 128;

std::atomic<bool> g_enabled(false);
std::mutex g_mutex;
std::size_t g_maxBytes = 0;
std::size_t g_bytes = 0;
Block g_blocks[MAX_BLOCKS];
std::size_t g_count = 0;

void removeBlock(std::size_t const idx)
{
    g_bytes -= g_blocks[idx].size;
    --g_count;
    for (std::size_t i = idx; i < g_count; ++i) {
        g_blocks[i] = g_blocks[i + 1];
    }
}

// A request can get a bigger block, thus only the heap knows how much memory the cache keeps.
std::size_t blockCapacity(void* const block, std::size_t const size)
{
#if defined(_WIN32)
    (void)size;
    return _msize(block);
#elif defined(__GLIBC__)
    (void)size;
    return malloc_usable_size(block);
#else
    (void)block;
    return size;
#endif
}

bool freeAllBlocks()
{
    void* old_blocks[MAX_BLOCKS];
    std::size_t num_old = 0;
    {
        std::lock_guard<std::mutex> const lock(g_mutex);
        for (; num_old < g_count; ++num_old) {
            old_blocks[num_old] = g_blocks[num_old].ptr;
        }
        g_count = 0;
        g_bytes = 0;
    }
    for (std::size_t i = 0; i < num_old; ++i) {
        std::free(old_blocks[i]);
    }
    return num_old != 0;
}

struct ImageBlock {
    void* ptr;
    std::size_t size;
};

void releaseImageBlock(void* const info)
{
    ImageBlock* const block = static_cast<ImageBlock*>(info);
    release(block->ptr, block->size);
    delete block;
}

} // anonymous namespace

void enable(std::size_t const max_bytes)
{
    std::lock_guard<std::mutex> const lock(g_mutex);
    g_maxBytes = max_bytes;
    g_enabled = true;
}

void disable()
{
    {
        std::lock_guard<std::mutex> const lock(g_mutex);
        g_enabled = false;
        // A release that saw the old value of g_enabled must not put its block into the cache.
        g_maxBytes = 0;
    }
    freeAllBlocks();
}

bool isEnabled()
{
    return g_enabled;
}

std::size_t cachedBytes()
{
    std::lock_guard<std::mutex> const lock(g_mutex);
    return g_bytes;
}

void* allocate(std::size_t const size)
{
    if (size >= MIN_BLOCK_SIZE && g_enabled) {
        std::lock_guard<std::mutex> const lock(g_mutex);
        std::size_t best = MAX_BLOCKS;
        for (std::size_t i = 0; i < g_count; ++i) {
            // A small request must not use a big block, because a later page needs it.
            if (g_blocks[i].size >= size && g_blocks[i].size / 2 <= size
                    && (best == MAX_BLOCKS || g_blocks[i].size <= g_blocks[best].size)) {
                best = i;
            }
        }
        if (best != MAX_BLOCKS) {
            void* const ptr = g_blocks[best].ptr;
            removeBlock(best);
            return ptr;
        }
    }
    void* ptr = std::malloc(size);
    if (!ptr && g_enabled && freeAllBlocks()) {
        ptr = std::malloc(size);
    }
    return ptr;
}

void release(void* const block, std::size_t const requested_size)
{
    if (!block || requested_size < MIN_BLOCK_SIZE || !g_enabled) {
        std::free(block);
        return;
    }
    std::size_t const size = blockCapacity(block, requested_size);

    void* old_blocks[MAX_BLOCKS + 1];
    std::size_t num_old = 0;
    {
        std::lock_guard<std::mutex> const lock(g_mutex);
        if (size > g_maxBytes) {
            old_blocks[num_old++] = block;
        } else {
            // The oldest blocks go first, because the sizes of the current page are the most useful ones.
            while (g_count == MAX_BLOCKS || g_bytes + size > g_maxBytes) {
                old_blocks[num_old++] = g_blocks[0].ptr;
                removeBlock(0);
            }
            g_blocks[g_count].ptr = block;
            g_blocks[g_count].size = size;
            ++g_count;
            g_bytes += size;
        }
    }
    for (std::size_t i = 0; i < num_old; ++i) {
        std::free(old_blocks[i]);
    }
}

QImage createImage(int const width, int const height, QImage::Format const format)
{
    if (!g_enabled || width <= 0 || height <= 0) {
        return QImage(width, height, format);
    }
    int const depth = QImage::toPixelFormat(format).bitsPerPixel();
    std::size_t const stride = (std::size_t(width) * depth + 31) / 32 * 4;
    std::size_t const size = stride * height;
    if (size < MIN_BLOCK_SIZE || size / height != stride || stride > 0x7fffffff) {
        return QImage(width, height, format);
    }
    std::unique_ptr<ImageBlock> info(new ImageBlock);
    info->ptr = allocate(size);
    info->size = size;
    if (!info->ptr) {
        return QImage();
    }
    QImage image(static_cast<uchar*>(info->ptr), width, height, int(stride), format, &releaseImageBlock, info.get());
    info.release();
    if (depth == 1) {
        // The other constructor of QImage also gives a black and white color table.
        image.setColorTable(QVector<QRgb>() << 0xff000000 << 0xffffffff);
    }
    return image;
}

} // namespace block_cache

} // namespace imageproc
