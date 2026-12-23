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

#ifndef IMAGEPROC_BLOCKCACHE_H_
#define IMAGEPROC_BLOCKCACHE_H_

#include <QImage>
#include <cstddef>

namespace imageproc
{

// The blocks are always plain malloc blocks, so that code that does not know the cache can free them.
namespace block_cache
{

std::size_t const MIN_BLOCK_SIZE = 64 * 1024;

std::size_t const DEFAULT_MAX_BYTES = 192 * 1024 * 1024;

// The cache is off until this call, because a GUI must not keep memory that it does not use.
void enable(std::size_t max_bytes = DEFAULT_MAX_BYTES);

// A page that still runs can release its blocks later, and they then go back to the system.
void disable();

bool isEnabled();

std::size_t cachedBytes();

void* allocate(std::size_t size);

void release(void* block, std::size_t size);

// The same as the QImage constructor, but the pixels come from the cache when it is on.
QImage createImage(int width, int height, QImage::Format format);

inline QImage createImage(QSize const& size, QImage::Format format)
{
    return createImage(size.width(), size.height(), format);
}

} // namespace block_cache

} // namespace imageproc

#endif
