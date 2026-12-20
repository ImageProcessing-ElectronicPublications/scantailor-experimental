/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
	Copyright (C)  Joseph Artsimovich <joseph.artsimovich@gmail.com>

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

#include "SeedFill.h"
#include "Connectivity.h"
#include "BinaryImage.h"
#include "BWColor.h"
#include "Grayscale.h"
#include "SeedFillGeneric.h"
#include "Utils.h"
#include <QImage>
#include <QSize>
#include <QPoint>
#include <boost/test/unit_test.hpp>
#include <algorithm>
#include <random>
#include <stdint.h>
#include <vector>

namespace imageproc
{

namespace tests
{

using namespace utils;

BOOST_AUTO_TEST_SUITE(SeedFillTestSuite);

BOOST_AUTO_TEST_CASE(test_regression_1)
{
    int seed_data[70*2] = { 0 };
    int mask_data[70*2] = { 0 };

    seed_data[32] = 1;
    seed_data[64] = 1;

    mask_data[32] = 1;
    mask_data[64] = 1;
    mask_data[70 + 31] = 1;
    mask_data[70 + 63] = 1;

    BinaryImage const seed(makeBinaryImage(seed_data, 70, 2));
    BinaryImage const mask(makeBinaryImage(mask_data, 70, 2));
    BOOST_CHECK(seedFill(seed, mask, CONN8) == mask);
}

BOOST_AUTO_TEST_CASE(test_regression_2)
{
    int seed_data[70*2] = { 0 };
    int mask_data[70*2] = { 0 };

    seed_data[32] = 1;
    seed_data[64] = 1;

    mask_data[31] = 1;
    mask_data[63] = 1;
    mask_data[70 + 31] = 1;
    mask_data[70 + 63] = 1;

    BinaryImage const seed(makeBinaryImage(seed_data, 70, 2));
    BinaryImage const mask(makeBinaryImage(mask_data, 70, 2));
    BOOST_CHECK(seedFill(seed, mask, CONN8) == BinaryImage(70, 2, WHITE));
}

BOOST_AUTO_TEST_CASE(test_regression_3)
{
    static int const seed_data[] =
    {
        1, 1, 0, 1, 0,
        0, 1, 0, 0, 0,
        0, 1, 1, 0, 1,
        1, 0, 0, 0, 0,
        1, 1, 1, 0, 0
    };

    static int const mask_data[] =
    {
        0, 1, 0, 0, 1,
        0, 1, 0, 0, 0,
        1, 0, 0, 1, 1,
        1, 0, 0, 0, 0,
        0, 1, 0, 0, 1
    };

    static int const fill_data[] =
    {
        0, 1, 0, 0, 0,
        0, 1, 0, 0, 0,
        1, 0, 0, 1, 1,
        1, 0, 0, 0, 0,
        0, 1, 0, 0, 0
    };

    BinaryImage const seed(makeBinaryImage(seed_data, 5, 5));
    BinaryImage const mask(makeBinaryImage(mask_data, 5, 5));
    BinaryImage const fill(makeBinaryImage(fill_data, 5, 5));

    BOOST_REQUIRE(seedFill(seed, mask, CONN8) == fill);
}

BOOST_AUTO_TEST_CASE(test_regression_4)
{
    static int const seed_data[] =
    {
        0, 1, 1, 0, 0,
        1, 0, 0, 1, 0,
        1, 1, 0, 0, 0,
        1, 0, 1, 1, 0,
        0, 0, 1, 1, 1
    };

    static int const mask_data[] =
    {
        1, 1, 1, 0, 1,
        1, 1, 0, 1, 0,
        0, 1, 0, 1, 1,
        1, 1, 1, 1, 0,
        1, 0, 1, 0, 1
    };

    static int const fill_data[] =
    {
        1, 1, 1, 0, 0,
        1, 1, 0, 1, 0,
        0, 1, 0, 1, 1,
        1, 1, 1, 1, 0,
        1, 0, 1, 0, 1
    };

    BinaryImage const seed(makeBinaryImage(seed_data, 5, 5));
    BinaryImage const mask(makeBinaryImage(mask_data, 5, 5));
    BinaryImage const fill(makeBinaryImage(fill_data, 5, 5));
    BOOST_REQUIRE(seedFill(seed, mask, CONN4) == fill);
}

BOOST_AUTO_TEST_CASE(test_gray4_regression)
{
    // A pixel can get a lower value after it leaves the queue, so the fill must queue it again.
    static int const seed_data[] =
    {
        7, 9, 8, 9, 8,
        1, 5, 8, 7, 3,
        2, 3, 3, 9, 7,
        7, 1, 0, 7, 7,
        9, 4, 9, 2, 3
    };

    static int const mask_data[] =
    {
        0, 2, 3, 1, 5,
        9, 0, 6, 9, 9,
        6, 2, 7, 5, 0,
        0, 9, 3, 5, 9,
        2, 2, 2, 4, 1
    };

    GrayImage const seed(makeGrayImage(seed_data, 5, 5));
    GrayImage const mask(makeGrayImage(mask_data, 5, 5));
    BOOST_CHECK(seedFillGray(seed, mask, CONN4) == seedFillGraySlow(seed, mask, CONN4));
}

BOOST_AUTO_TEST_CASE(test_gray8_regression)
{
    // A pixel can get a lower value after it leaves the queue, so the fill must queue it again.
    static int const seed_data[] =
    {
        8, 2, 0, 7, 6,
        7, 5, 9, 1, 2,
        8, 5, 9, 2, 5,
        6, 2, 4, 4, 3,
        9, 4, 3, 8, 8
    };

    static int const mask_data[] =
    {
        5, 7, 7, 0, 8,
        1, 3, 0, 3, 9,
        1, 1, 4, 0, 3,
        0, 5, 4, 0, 7,
        3, 6, 7, 4, 3
    };

    GrayImage const seed(makeGrayImage(seed_data, 5, 5));
    GrayImage const mask(makeGrayImage(mask_data, 5, 5));
    BOOST_CHECK(seedFillGray(seed, mask, CONN8) == seedFillGraySlow(seed, mask, CONN8));
}

BOOST_AUTO_TEST_CASE(test_gray4_random)
{
    for (int i = 0; i < 200; ++i)
    {
        GrayImage const seed(randomGrayImage(5, 5));
        GrayImage const mask(randomGrayImage(5, 5));
        GrayImage const fill_new(seedFillGray(seed, mask, CONN4));
        GrayImage const fill_old(seedFillGraySlow(seed, mask, CONN4));
        if (fill_new != fill_old)
        {
            BOOST_ERROR("fill_new != fill_old at iteration " << i);
            dumpGrayImage(seed, "seed");
            dumpGrayImage(mask, "mask");
            dumpGrayImage(fill_old, "fill_old");
            dumpGrayImage(fill_new, "fill_new");
            break;
        }
    }
}

BOOST_AUTO_TEST_CASE(test_gray8_random)
{
    for (int i = 0; i < 200; ++i)
    {
        GrayImage const seed(randomGrayImage(5, 5));
        GrayImage const mask(randomGrayImage(5, 5));
        GrayImage const fill_new(seedFillGray(seed, mask, CONN8));
        GrayImage const fill_old(seedFillGraySlow(seed, mask, CONN8));
        if (fill_new != fill_old)
        {
            BOOST_ERROR("fill_new != fill_old at iteration " << i);
            dumpGrayImage(seed, "seed");
            dumpGrayImage(mask, "mask");
            dumpGrayImage(fill_old, "fill_old");
            dumpGrayImage(fill_new, "fill_new");
            break;
        }
    }
}

BOOST_AUTO_TEST_CASE(test_generic_mask_stride)
{
    // The result must not depend on the row padding of the mask buffer.
    auto const darkest = [](uint8_t a, uint8_t b) { return std::min(a, b); };
    auto const lightest = [](uint8_t a, uint8_t b) { return std::max(a, b); };
    int const width = 5;
    int const height = 5;
    int const padded_stride = width + 3;
    std::mt19937 rng(1);
    for (Connectivity const conn : {CONN4, CONN8})
    {
        for (int i = 0; i < 200; ++i)
        {
            std::vector<uint8_t> seed(width * height);
            std::vector<uint8_t> mask(width * height);
            std::vector<uint8_t> padded_mask(padded_stride * height, 0);
            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    seed[y * width + x] = static_cast<uint8_t>(rng() % 10);
                    mask[y * width + x] = static_cast<uint8_t>(rng() % 10);
                    padded_mask[y * padded_stride + x] = mask[y * width + x];
                }
            }
            std::vector<uint8_t> fill(seed);
            std::vector<uint8_t> padded_fill(seed);
            seedFillGenericInPlace(darkest, lightest, conn, fill.data(), width, QSize(width, height), mask.data(), width);
            seedFillGenericInPlace(
                darkest, lightest, conn, padded_fill.data(), width, QSize(width, height),
                padded_mask.data(), padded_stride
            );
            if (fill != padded_fill)
            {
                BOOST_ERROR("padded mask gives a different result at iteration " << i << ", connectivity " << conn);
                break;
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(test_gray_vs_binary)
{
    for (int i = 0; i < 200; ++i)
    {
        BinaryImage const bin_seed(randomBinaryImage(5, 5));
        BinaryImage const bin_mask(randomBinaryImage(5, 5));
        GrayImage const gray_seed(toGrayscale(bin_seed.toQImage()));
        GrayImage const gray_mask(toGrayscale(bin_mask.toQImage()));
        BinaryImage const fill_bin4(seedFill(bin_seed, bin_mask, CONN4));
        BinaryImage const fill_bin8(seedFill(bin_seed, bin_mask, CONN8));
        GrayImage const fill_gray4(seedFillGray(gray_seed, gray_mask, CONN4));
        GrayImage const fill_gray8(seedFillGray(gray_seed, gray_mask, CONN8));

        if (fill_gray4 != GrayImage(fill_bin4.toQImage()))
        {
            BOOST_ERROR("grayscale 4-fill != binary 4-fill at index " << i);
            dumpBinaryImage(bin_seed, "seed");
            dumpBinaryImage(bin_mask, "mask");
            dumpBinaryImage(fill_bin4, "bin_fill");
            dumpBinaryImage(BinaryImage(fill_gray4), "gray_fill");
            break;
        }

        if (fill_gray8 != GrayImage(fill_bin8.toQImage()))
        {
            BOOST_ERROR("grayscale 8-fill != binary 8-fill at index " << i);
            dumpBinaryImage(bin_seed, "seed");
            dumpBinaryImage(bin_mask, "mask");
            dumpBinaryImage(fill_bin8, "bin_fill");
            dumpBinaryImage(BinaryImage(fill_gray8), "gray_fill");
            break;
        }
    }
}

BOOST_AUTO_TEST_SUITE_END();

} // namespace tests

} // namespace imageproc
