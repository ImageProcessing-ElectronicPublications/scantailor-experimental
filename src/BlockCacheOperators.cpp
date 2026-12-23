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

#include "imageproc/BlockCache.h"
#include <cstdlib>
#ifdef _WIN32
#include <malloc.h>
#endif
#include <new>

// The big vectors of the filters use these operators, thus they also get their memory from the block cache.

void* operator new(std::size_t size)
{
    if (size == 0) {
        size = 1;
    }
    for (;;) {
        if (void* const ptr = imageproc::block_cache::allocate(size)) {
            return ptr;
        }
        std::new_handler const handler = std::get_new_handler();
        if (!handler) {
            throw std::bad_alloc();
        }
        handler();
    }
}

void operator delete(void* ptr) noexcept
{
    std::free(ptr);
}

void operator delete(void* ptr, std::size_t size) noexcept
{
    imageproc::block_cache::release(ptr, size);
}

#ifdef _WIN32
// The compiler does not give the size of an array of plain numbers, thus the heap gives it.
void operator delete[](void* ptr) noexcept
{
    imageproc::block_cache::release(ptr, ptr && imageproc::block_cache::isEnabled() ? _msize(ptr) : 0);
}
#endif
