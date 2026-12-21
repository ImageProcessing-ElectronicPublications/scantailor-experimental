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

#include "AffineTransform.h"
#include "Grayscale.h"
#include "Utils.h"
#include <QImage>
#include <QSize>
#include <QTransform>
#include <QVector>
#include <boost/test/unit_test.hpp>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>

namespace imageproc
{

namespace tests
{

using namespace utils;

BOOST_AUTO_TEST_SUITE(AffineTransformTestSuite);

BOOST_AUTO_TEST_CASE(test_null_image)
{
    QImage const null_img;
    QTransform const null_xform;
    QRect const unit_rect(0, 0, 1, 1);
    QColor const bgcolor(0xff, 0xff, 0xff);
    OutsidePixels const outside_pixels(OutsidePixels::assumeColor(bgcolor));
    BOOST_CHECK(affineTransformToGray(null_img, null_xform, unit_rect, outside_pixels).isNull());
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

    QColor const bgcolor(0xff, 0xff, 0xff);
    OutsidePixels const outside_pixels(OutsidePixels::assumeColor(bgcolor));

    QTransform const null_xform;
    BOOST_CHECK(affineTransformToGray(img, null_xform, img.rect(), outside_pixels) == img);
}

// Brute force over the 1/32 sub-pixel grid gives an independent result for each pixel that is fully inside.
static int checkInsidePixels(QImage const& src, QTransform const& xform, QRect const& dst_rect, QImage const& dst)
{
    QTransform inv_xform;
    inv_xform.translate(dst_rect.x(), dst_rect.y());
    inv_xform *= xform.inverted();
    inv_xform *= QTransform().scale(32.0, 32.0);
    int const unit = 29;
    int checked = 0;
    for (int dy = 0; dy < dst_rect.height(); ++dy)
    {
        double const f_dy_center = dy + 0.5;
        double const f_sx32_base = f_dy_center * inv_xform.m21() + inv_xform.dx();
        double const f_sy32_base = f_dy_center * inv_xform.m22() + inv_xform.dy();
        for (int dx = 0; dx < dst_rect.width(); ++dx)
        {
            double const f_dx_center = dx + 0.5;
            int const left = (int)(f_sx32_base + f_dx_center * inv_xform.m11()) - (unit >> 1);
            int const top = (int)(f_sy32_base + f_dx_center * inv_xform.m12()) - (unit >> 1);
            if (left < 0 || top < 0 || left + unit > src.width() * 32 || top + unit > src.height() * 32)
            {
                continue;
            }
            unsigned sum[3] = { 0, 0, 0 };
            for (int sy32 = top; sy32 < top + unit; ++sy32)
            {
                for (int sx32 = left; sx32 < left + unit; ++sx32)
                {
                    QRgb const c = src.pixel(sx32 >> 5, sy32 >> 5);
                    sum[0] += qRed(c);
                    sum[1] += qGreen(c);
                    sum[2] += qBlue(c);
                }
            }
            unsigned const area = unit * unit;
            QRgb const expected = qRgb((sum[0] + area / 2) / area, (sum[1] + area / 2) / area, (sum[2] + area / 2) / area);
            BOOST_REQUIRE_EQUAL(dst.pixel(dx, dy), expected);
            ++checked;
        }
    }
    return checked;
}

BOOST_AUTO_TEST_CASE(test_upscale_inside_pixels)
{
    QImage gray(QSize(23, 19), QImage::Format_Indexed8);
    QVector<QRgb> palette(256);
    for (int i = 0; i < 256; ++i)
    {
        palette[i] = qRgb(i, i, i);
    }
    gray.setColorTable(palette);
    QImage rgb(gray.size(), QImage::Format_RGB32);
    for (int y = 0; y < gray.height(); ++y)
    {
        for (int x = 0; x < gray.width(); ++x)
        {
            gray.setPixel(x, y, rand() % 256);
            rgb.setPixel(x, y, qRgb(rand() % 256, rand() % 256, rand() % 256));
        }
    }

    OutsidePixels const outside_pixels(OutsidePixels::assumeColor(Qt::white));
    QTransform scale;
    scale.scale(2.0, 2.0);
    QTransform rotate;
    rotate.rotate(1.7);
    QTransform const xforms[] = { scale, rotate * scale };
    for (QTransform const& xform : xforms)
    {
        QRect const dst_rect(-3, -5, 51, 43);
        QImage const gray_dst(affineTransform(gray, xform, dst_rect, outside_pixels));
        QImage const rgb_dst(affineTransform(rgb, xform, dst_rect, outside_pixels));
        BOOST_CHECK_GT(checkInsidePixels(gray, xform, dst_rect, gray_dst), 1000);
        BOOST_CHECK_GT(checkInsidePixels(rgb, xform, dst_rect, rgb_dst), 1000);
    }
}

BOOST_AUTO_TEST_SUITE_END();

} // namespace tests

} // namespace imageproc
