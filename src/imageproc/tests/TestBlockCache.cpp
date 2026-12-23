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
#include <QImage>
#include <cstdlib>
#include <cstring>
#include <boost/test/unit_test.hpp>

namespace imageproc
{

namespace tests
{

BOOST_AUTO_TEST_SUITE(BlockCacheTestSuite)

BOOST_AUTO_TEST_CASE(test_reuse_and_limit)
{
    std::size_t const size = 1 << 20;
    block_cache::enable(3 * size);

    void* const first = block_cache::allocate(size);
    BOOST_REQUIRE(first);
    std::memset(first, 1, size);
    block_cache::release(first, size);

    // A small request must not take the big block, but a request of a similar size must.
    void* const small = block_cache::allocate(size / 4);
    BOOST_CHECK(small != first);
    void* const similar = block_cache::allocate(size - 100);
    BOOST_CHECK(similar == first);
    std::free(small);
    std::free(similar);

    // A block that is bigger than the limit goes back to the system.
    void* const big = block_cache::allocate(4 * size);
    block_cache::release(big, 4 * size);
    for (int i = 0; i < 10; ++i) {
        block_cache::release(block_cache::allocate(size + i * 4096), size + i * 4096);
    }
    block_cache::release(nullptr, 0);
}

BOOST_AUTO_TEST_CASE(test_create_image)
{
    block_cache::enable(16 << 20);
    QImage::Format const formats[] = { QImage::Format_Mono, QImage::Format_Indexed8, QImage::Format_RGB32 };
    for (QImage::Format const format : formats) {
        for (int width = 1021; width <= 1024; ++width) {
            QImage const expected(width, 1100, format);
            QImage image(block_cache::createImage(width, 1100, format));
            BOOST_REQUIRE(!image.isNull());
            BOOST_CHECK_EQUAL(image.bytesPerLine(), expected.bytesPerLine());
            BOOST_CHECK(image.format() == format);
            BOOST_CHECK(image.colorTable() == expected.colorTable());
            uchar const* const pixels = image.constBits();
            image.fill(1);
            BOOST_CHECK(image.constBits() == pixels);
            QImage const copy(image);
            image.fill(0);
            BOOST_CHECK(copy.constBits()[0] != image.constBits()[0]);
        }
    }
    BOOST_CHECK(block_cache::createImage(0, 10, QImage::Format_RGB32).isNull());
}

BOOST_AUTO_TEST_CASE(test_disable)
{
    block_cache::enable(16 << 20);
    QImage image(block_cache::createImage(1024, 1100, QImage::Format_RGB32));
    void* const block = block_cache::allocate(1 << 20);
    block_cache::release(block_cache::allocate(2 << 20), 2 << 20);
    BOOST_CHECK(block_cache::cachedBytes() >= (2 << 20));
    block_cache::disable();
    BOOST_CHECK_EQUAL(block_cache::cachedBytes(), 0u);

    // A page can still have blocks from the cache when the batch processing stops.
    image.fill(1);
    image = QImage();
    block_cache::release(block, 1 << 20);
    BOOST_CHECK_EQUAL(block_cache::cachedBytes(), 0u);
    BOOST_CHECK(!block_cache::createImage(1024, 1100, QImage::Format_RGB32).isNull());
}

BOOST_AUTO_TEST_SUITE_END()

} // namespace tests

} // namespace imageproc
