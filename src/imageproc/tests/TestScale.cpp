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

#include "Scale.h"
#include "GrayImage.h"
#include "Utils.h"
#include <QImage>
#include <QSize>
#include <boost/test/unit_test.hpp>
#include <algorithm>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>

namespace imageproc
{

namespace tests
{

using namespace utils;

BOOST_AUTO_TEST_SUITE(ScaleTestSuite);

BOOST_AUTO_TEST_CASE(test_null_image)
{
    GrayImage const null_img;
    BOOST_CHECK(scaleToGray(null_img, QSize(1, 1)).isNull());
}

// The reference is the exact area average, because QImage::scaled() changed its filter in Qt 5 and Qt 6.
static GrayImage areaAverage(GrayImage const& src, QSize const& dst_size)
{
    int const sw = src.width();
    int const sh = src.height();
    int const dw = dst_size.width();
    int const dh = dst_size.height();
    GrayImage dst(dst_size);

    for (int dy = 0; dy < dh; ++dy)
    {
        double const y0 = double(dy) * sh / dh;
        double const y1 = double(dy + 1) * sh / dh;
        for (int dx = 0; dx < dw; ++dx)
        {
            double const x0 = double(dx) * sw / dw;
            double const x1 = double(dx + 1) * sw / dw;
            double sum = 0.0;
            double area = 0.0;
            for (int sy = int(y0); sy < sh && sy < y1; ++sy)
            {
                double const wy = std::min(y1, sy + 1.0) - std::max(y0, double(sy));
                for (int sx = int(x0); sx < sw && sx < x1; ++sx)
                {
                    double const wx = std::min(x1, sx + 1.0) - std::max(x0, double(sx));
                    if (wx > 0.0 && wy > 0.0)
                    {
                        sum += wx * wy * src.data()[sy * src.stride() + sx];
                        area += wx * wy;
                    }
                }
            }
            dst.data()[dy * dst.stride() + dx] = static_cast<uint8_t>(sum / area + 0.5);
        }
    }

    return dst;
}

static bool fuzzyCompare(GrayImage const& img1, GrayImage const& img2, int const tolerance)
{
    BOOST_REQUIRE(img1.size() == img2.size());

    int failed_pixels = 0;
    for (int y = 0; y < img1.height(); ++y)
    {
        uint8_t const* line1 = img1.data() + y * img1.stride();
        uint8_t const* line2 = img2.data() + y * img2.stride();
        for (int x = 0; x < img1.width(); ++x)
        {
            if (abs(int(line1[x]) - int(line2[x])) > tolerance)
            {
                ++failed_pixels;
            }
        }
    }

    if (failed_pixels)
    {
        printf("failed pixels %d\n", failed_pixels);
    }

    return failed_pixels == 0;
}

static bool checkScale(GrayImage const& img, QSize const& new_size, int const tolerance)
{
    return fuzzyCompare(scaleToGray(img, new_size), areaAverage(img, new_size), tolerance);
}

BOOST_AUTO_TEST_CASE(test_random_image)
{
    GrayImage img(QSize(100, 100));
    uint8_t* line = img.data();
    for (int y = 0; y < img.height(); ++y)
    {
        for (int x = 0; x < img.width(); ++x)
        {
            line[x] = rand() % 256;
        }
        line += img.stride();
    }

    // A reduction takes the average of an area, so it must be equal to the exact area average.
    BOOST_CHECK(checkScale(img, QSize(50, 50), 0));
    BOOST_CHECK(checkScale(img, QSize(80, 80), 0));
}

BOOST_AUTO_TEST_CASE(test_gradient_image)
{
    GrayImage img(QSize(100, 100));
    uint8_t* line = img.data();
    for (int y = 0; y < img.height(); ++y)
    {
        for (int x = 0; x < img.width(); ++x)
        {
            line[x] = static_cast<uint8_t>(x + (y * 3) / 2);
        }
        line += img.stride();
    }

    // An enlargement interpolates, so the test uses a smooth image, where the result is near to the area average.
    BOOST_CHECK(checkScale(img, QSize(200, 200), 1));
    BOOST_CHECK(checkScale(img, QSize(140, 140), 1));
    BOOST_CHECK(checkScale(img, QSize(55, 145), 1));
    BOOST_CHECK(checkScale(img, QSize(145, 55), 1));
}

BOOST_AUTO_TEST_SUITE_END();

} // namespace tests

} // namespace imageproc
