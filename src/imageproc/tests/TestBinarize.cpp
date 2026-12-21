/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
    Copyright (C) 2007-2008  Joseph Artsimovich <joseph_a@mail.ru>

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

#include "Binarize.h"
#include "BinaryImage.h"
#include "Utils.h"
#include <QImage>
#include <QRect>
#include <QSize>
#include <algorithm>
#include <stdint.h>
#include <boost/test/unit_test.hpp>

namespace imageproc
{

namespace tests
{

using namespace utils;

BOOST_AUTO_TEST_SUITE(BinarizeTestSuite);

static bool px(BinaryImage const& img, int x, int y)
{
    return (img.data()[y * img.wordsPerLine() + (x >> 5)] >> (31 - (x & 31))) & 1;
}

static void setPx(BinaryImage& img, int x, int y, bool black)
{
    uint32_t& word = img.data()[y * img.wordsPerLine() + (x >> 5)];
    uint32_t const mask = uint32_t(1) << (31 - (x & 31));
    word = black ? (word | mask) : (word & ~mask);
}

// The reference copies keep the pixel code of the first version, so the tests can find a change in the output.
static BinaryImage refScale3x(BinaryImage const& src)
{
    int const w = src.width();
    int const h = src.height();
    BinaryImage dst(w * 3, h * 3, WHITE);
    for (int y = 0; y < h; y++)
    {
        int const ya = (y > 0) ? (y - 1) : 0;
        int const yb = ((y + 1) < h) ? (y + 1) : y;
        for (int x = 0; x < w; x++)
        {
            int const x0 = (x > 0) ? (x - 1) : 0;
            int const x2 = ((x + 1) < w) ? (x + 1) : (w - 1);
            bool const A = px(src, x0, ya), B = px(src, x, ya), C = px(src, x2, ya);
            bool const D = px(src, x0, y), E = px(src, x, y), F = px(src, x2, y);
            bool const G = px(src, x0, yb), H = px(src, x, yb), I = px(src, x2, yb);
            bool r[9];
            if ((B != H) && (D != F))
            {
                r[0] = (D == B) ? D : E;
                r[1] = (((D == B) && (E != C)) || ((F == B) && (E != A))) ? B : E;
                r[2] = (F == B) ? F : E;
                r[3] = (((D == B) && (E != G)) || ((D == H) && (E != A))) ? D : E;
                r[4] = E;
                r[5] = (((F == B) && (E != I)) || ((F == H) && (E != C))) ? F : E;
                r[6] = (D == H) ? D : E;
                r[7] = (((D == H) && (E != I)) || ((F == H) && (E != G))) ? H : E;
                r[8] = (F == H) ? F : E;
            }
            else
            {
                std::fill(r, r + 9, E);
            }
            for (int i = 0; i < 9; i++)
            {
                setPx(dst, x * 3 + i % 3, y * 3 + i / 3, r[i]);
            }
        }
    }
    return dst;
}

static BinaryImage refScale3xReduce(BinaryImage const& src)
{
    int const w = src.width();
    int const h = src.height();
    int const w3 = (w + 2) / 3;
    int const h3 = (h + 2) / 3;
    BinaryImage dst(w3, h3, WHITE);
    for (int y = 0; y < h3; y++)
    {
        int const yy = y * 3;
        int const y1 = ((yy + 1) < h) ? (yy + 1) : yy;
        int const y2 = ((yy + 2) < h) ? (yy + 2) : yy;
        for (int x = 0; x < w3; x++)
        {
            int const xx = x * 3;
            int const x1 = ((xx + 1) < w) ? (xx + 1) : (w - 1);
            int const x2 = ((xx + 2) < w) ? (xx + 2) : (w - 1);
            int sum = 0;
            for (int ry : {yy, y1, y2})
            {
                for (int rx : {xx, x1, x2})
                {
                    sum += px(src, rx, ry);
                }
            }
            setPx(dst, x, y, sum > 4);
        }
    }
    return dst;
}

// The images have black pixels with the given chance in one of 1024, and some rows and blocks in one color.
static BinaryImage randomSparseImage(int const w, int const h, int const black_per_1024, unsigned int seed)
{
    BinaryImage img(w, h, WHITE);
    auto next = [&seed]() { seed = seed * 1103515245u + 12345u; return (seed >> 16) & 1023u; };
    for (int y = 0; y < h; y++)
    {
        for (int x = 0; x < w; x++)
        {
            if (int(next()) < black_per_1024)
            {
                setPx(img, x, y, true);
            }
        }
    }
    if (h > 4 && w > 4)
    {
        img.fill(QRect(w / 4, h / 4, w / 2, h / 4), BLACK);
    }
    return img;
}

static bool sameValidPixels(BinaryImage const& a, BinaryImage const& b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (int y = 0; y < a.height(); y++)
    {
        for (int x = 0; x < a.width(); x++)
        {
            if (px(a, x, y) != px(b, x, y))
            {
                return false;
            }
        }
    }
    return true;
}

BOOST_AUTO_TEST_CASE(test_scale3x_matches_pixel_code)
{
    int const sizes[][2] = {{1, 1}, {1, 7}, {5, 1}, {31, 3}, {32, 4}, {33, 5}, {63, 9}, {64, 2},
                            {65, 11}, {95, 6}, {96, 7}, {97, 8}, {191, 13}, {200, 17}, {257, 21}};
    int const densities[] = {0, 2, 30, 512, 1000, 1024};
    unsigned int seed = 1;
    for (auto const& sz : sizes)
    {
        for (int const density : densities)
        {
            BinaryImage const src(randomSparseImage(sz[0], sz[1], density, seed++));
            BOOST_REQUIRE(sameValidPixels(binarizeScale3x(src), refScale3x(src)));
            BOOST_REQUIRE(sameValidPixels(binarizeScale3xReduce(src), refScale3xReduce(src)));
            BinaryImage const big(binarizeScale3x(src));
            BOOST_REQUIRE(sameValidPixels(binarizeScale3xReduce(big), refScale3xReduce(big)));
        }
    }
}
#if 0
BOOST_AUTO_TEST_CASE(test)
{
    QImage img("test.png");
    binarizeWolf(GrayImage(img)).toQImage().save("out.png");
}
#endif
BOOST_AUTO_TEST_SUITE_END();

} // namespace tests

} // namespace imageproc
