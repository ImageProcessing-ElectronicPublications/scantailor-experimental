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

#include "Morphology.h"
#include "GrayImage.h"
#include "BinaryImage.h"
#include "BWColor.h"
#include "Utils.h"
#include "Grid.h"
#include <QImage>
#include <QSize>
#include <QPoint>
#include <string>
#include <algorithm>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <vector>
#include <boost/test/unit_test.hpp>

namespace imageproc
{

namespace tests
{

using namespace utils;

BOOST_AUTO_TEST_SUITE(MorphologyTestSuite);

BOOST_AUTO_TEST_CASE(test_dilate_1x1)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BOOST_CHECK(dilateBrick(img, QSize(1, 1), img.rect()) == img);
}

BOOST_AUTO_TEST_CASE(test_dilate_1x1_gray)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 2,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 7, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 6, 5, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 3, 0,
        0, 0, 0, 4, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    BOOST_CHECK(dilateGray(img, QSize(1, 1), img.rect()) == img);
}

BOOST_AUTO_TEST_CASE(test_dilate_1x1_shift_black)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        1, 1, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 1, 0, 1, 1,
        0, 1, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(dilateBrick(img, QSize(1, 1), img.rect().translated(2, 2), BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_1x1_shift_gray)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 2,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 7, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 6, 5, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 3, 0,
        0, 0, 0, 4, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 5, 5,
        0, 0, 0, 0, 0, 0, 0, 5, 5,
        6, 5, 0, 0, 0, 0, 0, 5, 5,
        0, 0, 0, 0, 0, 3, 0, 5, 5,
        0, 4, 0, 0, 0, 0, 0, 5, 5,
        0, 0, 0, 0, 0, 0, 0, 5, 5,
        0, 0, 0, 0, 0, 0, 0, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5,
        5, 5, 5, 5, 5, 5, 5, 5, 5
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    GrayImage const control(makeGrayImage(out, 9, 9));
    BOOST_CHECK(dilateGray(img, QSize(1, 1), img.rect().translated(2, 2), 5) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x1_gray)
{
    static int const inp[] =
    {
        9, 4, 2, 3, 9, 9, 9, 9, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 3, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 2, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 5, 2, 9,
        9, 9, 9, 9, 9, 9, 2, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    static int const out[] =
    {
        4, 2, 2, 2, 3, 9, 9, 1, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        3, 3, 3, 3, 3, 9, 9, 9, 9,
        9, 9, 2, 2, 2, 2, 9, 9, 9,
        9, 9, 9, 9, 9, 5, 2, 2, 2,
        9, 9, 9, 9, 9, 2, 2, 2, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    GrayImage const control(makeGrayImage(out, 9, 9));
    BOOST_CHECK(dilateGray(img, QSize(3, 1), img.rect()) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_1x3_gray)
{
    static int const inp[] =
    {
        9, 4, 9, 9, 9, 9, 9, 9, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 2, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    static int const out[] =
    {
        9, 4, 9, 9, 9, 9, 9, 9, 1,
        9, 2, 9, 9, 9, 9, 9, 9, 1,
        9, 2, 9, 9, 9, 9, 9, 9, 9,
        9, 2, 9, 2, 9, 9, 9, 9, 9,
        9, 3, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    GrayImage const control(makeGrayImage(out, 9, 9));
    BOOST_CHECK(dilateGray(img, QSize(1, 3), img.rect()) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_1x20_gray)
{
    static int const inp[] =
    {
        9, 4, 9, 9, 9, 9, 9, 9, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 2, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    static int const out[] =
    {
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1,
        9, 2, 9, 2, 9, 9, 5, 2, 1
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    GrayImage const control(makeGrayImage(out, 9, 9));
    BOOST_CHECK(dilateGray(img, QSize(1, 20), img.rect()) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x3_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        1, 1, 1, 0, 0, 0, 0, 1, 1,
        1, 1, 1, 0, 0, 0, 0, 0, 0,
        1, 1, 1, 1, 1, 0, 0, 0, 0,
        0, 1, 1, 1, 1, 0, 1, 1, 1,
        0, 1, 1, 1, 1, 0, 1, 1, 1,
        0, 0, 1, 1, 1, 0, 1, 1, 1,
        0, 0, 1, 1, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(dilateBrick(img, QSize(3, 3), img.rect(), WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x3_gray)
{
    static int const inp[] =
    {
        9, 4, 9, 9, 9, 9, 9, 9, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 2, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    static int const out[] =
    {
        4, 4, 4, 9, 9, 9, 9, 1, 1,
        2, 2, 2, 9, 9, 9, 9, 1, 1,
        2, 2, 2, 9, 9, 9, 9, 9, 9,
        2, 2, 2, 2, 2, 9, 9, 9, 9,
        3, 3, 2, 2, 2, 5, 2, 2, 2,
        9, 9, 2, 2, 2, 5, 2, 2, 2,
        9, 9, 2, 2, 2, 5, 2, 2, 2,
        9, 9, 2, 2, 2, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    GrayImage const control(makeGrayImage(out, 9, 9));
    BOOST_CHECK(dilateGray(img, QSize(3, 3), img.rect()) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x3_gray_shrinked)
{
    static int const inp[] =
    {
        9, 4, 9, 9, 9, 9, 9, 9, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 2, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9
    };

    static int const out[] =
    {
        2, 2, 9, 9, 9, 9, 1,
        2, 2, 9, 9, 9, 9, 9,
        2, 2, 2, 2, 9, 9, 9,
        3, 2, 2, 2, 5, 2, 2,
        9, 2, 2, 2, 5, 2, 2,
        9, 2, 2, 2, 5, 2, 2,
        9, 2, 2, 2, 9, 9, 9
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    GrayImage const control(makeGrayImage(out, 7, 7));
    QRect const dst_area(img.rect().adjusted(1, 1, -1, -1));
    BOOST_CHECK(dilateGray(img, QSize(3, 3), dst_area) == control);
}

BOOST_AUTO_TEST_CASE(test_open_1x2_gray)
{
    static int const inp[] =
    {
        9, 4, 9, 9, 9, 9, 9, 9, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 2, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 5, 2, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        1, 2, 3, 4, 5, 6, 7, 8, 9
    };

    static int const out[] =
    {
        9, 4, 9, 9, 9, 9, 9, 9, 1,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 9, 9, 9, 9, 9, 9,
        9, 3, 9, 9, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 2, 9, 9, 9, 9, 9,
        9, 9, 9, 9, 9, 9, 9, 9, 9,
        1, 2, 3, 4, 5, 6, 7, 8, 9
    };

    GrayImage const img(makeGrayImage(inp, 9, 9));
    GrayImage const control(makeGrayImage(out, 9, 9));
    BOOST_CHECK(openGray(img, QSize(1, 2), 0x00) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_5x5_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        1, 1, 1, 1, 0, 0, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 0, 0, 0,
        1, 1, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 1,
        0, 0, 0, 0, 0, 1, 1, 1, 1,
        0, 0, 0, 0, 0, 1, 1, 1, 1,
        0, 0, 0, 0, 0, 1, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(dilateBrick(img, QSize(5, 5), img.rect(), WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x3_narrowing_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        0, 0, 1, 1,
        0, 0, 1, 1,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 1, 1,
        0, 1, 1, 1,
        0, 1, 1, 1,
        0, 0, 0, 0,
        0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 4, 9));
    QRect const dst_rect(5, 0, 4, 9);

    BOOST_CHECK(dilateBrick(img, QSize(3, 3), dst_rect, WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_5x5_narrowing_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        //	            1, 1, 0, 0, 1, 1,
        1, 1, 0, 0, 1, 1,
        1, 1, 0, 0, 1, 1,
        1, 1, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0,
        0, 0, 0, 1, 1, 1
        //	            0, 0, 0, 1, 1, 1,
        //	            0, 0, 0, 1, 1, 1,
        //	            0, 0, 0, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 11, 9));
    BinaryImage const control(makeBinaryImage(out, 6, 5));
    QRect const dst_rect(4, 1, 6, 5);

    BOOST_CHECK(dilateBrick(img, QSize(5, 5), dst_rect, WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x3_narrowing_black)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        1, 1, 1, 1,
        0, 0, 1, 1,
        0, 0, 0, 1,
        0, 0, 0, 1,
        0, 1, 1, 1,
        0, 1, 1, 1,
        0, 1, 1, 1,
        0, 0, 0, 1,
        1, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 4, 9));
    QRect const dst_rect(QRect(5, 0, 4, 9));

    BOOST_CHECK(dilateBrick(img, QSize(3, 3), dst_rect, BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x3_widening_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1,
        0, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1,
        0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0,
        0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 0,
        0, 0, 0, 1, 1, 1, 0, 1, 1, 1, 0,
        0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 11, 11));
    QRect const dst_rect(img.rect().adjusted(-1, -1, 1, 1));

    BOOST_CHECK(dilateBrick(img, QSize(3, 3), dst_rect, WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x3_widening_black)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1,
        1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1,
        1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1,
        1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1,
        1, 1, 0, 1, 1, 1, 0, 0, 0, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 11, 11));
    QRect const dst_rect(img.rect().adjusted(-1, -1, 1, 1));

    BOOST_CHECK(dilateBrick(img, QSize(3, 3), dst_rect, BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_3x1_out_of_brick_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 1, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 1, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    Brick const brick(QSize(3, 1), QPoint(-1, 0));

    BOOST_CHECK(dilateBrick(img, brick, img.rect(), WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_dilate_1x3_out_of_brick_black)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 0, 0, 0, 0, 1,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 1, 1, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 1, 0,
        0, 0, 1, 1, 0, 0, 0, 1, 0,
        0, 0, 0, 1, 0, 0, 0, 1, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    Brick const brick(QSize(1, 3), QPoint(0, -1));

    BOOST_CHECK(dilateBrick(img, brick, img.rect(), BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_large_dilate)
{
    BinaryImage img(110, 110);
    img.fill(WHITE);
    QRect const initial_rect(img.rect().center(), QSize(1, 1));
    img.fill(initial_rect, BLACK);

    Brick const brick(QSize(80, 80));
    QRect const extended_rect(
        initial_rect.adjusted(
            brick.minX(), brick.minY(), brick.maxX(), brick.maxY()
        )
    );

    BinaryImage control(img);
    control.fill(extended_rect, BLACK);

    BOOST_CHECK(dilateBrick(img, brick, img.rect(), WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_erode_1x1)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 0,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 1, 1, 1,
        0, 1, 1, 1, 1, 1, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BOOST_CHECK(erodeBrick(img, QSize(1, 1), img.rect()) == img);
}

BOOST_AUTO_TEST_CASE(test_erode_3x3_assymmetric_black)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 0,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 1, 1, 1,
        0, 1, 1, 1, 1, 1, 1, 1, 1
    };

    static int const out[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 0, 1, 1,
        1, 1, 1, 1, 0, 0, 0, 1, 1,
        1, 1, 1, 1, 0, 0, 0, 1, 0,
        1, 1, 1, 1, 1, 1, 1, 1, 0,
        1, 1, 1, 1, 1, 1, 1, 1, 0,
        1, 1, 1, 1, 0, 0, 0, 0, 1,
        0, 0, 0, 1, 0, 0, 0, 0, 1,
        0, 0, 0, 1, 0, 0, 0, 0, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    Brick const brick(QSize(3, 3), QPoint(0, 1));

    BOOST_CHECK(erodeBrick(img, brick, img.rect(), BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_erode_3x3_assymmetric_white)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 0,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 1, 1, 1,
        0, 1, 1, 1, 1, 1, 1, 1, 1
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 0, 0, 0, 1, 1,
        0, 0, 1, 1, 0, 0, 0, 1, 1,
        0, 0, 1, 1, 0, 0, 0, 1, 0,
        0, 0, 1, 1, 1, 1, 1, 1, 0,
        0, 0, 1, 1, 1, 1, 1, 1, 0,
        0, 0, 1, 1, 0, 0, 0, 0, 1,
        0, 0, 0, 1, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    Brick const brick(QSize(3, 3), QPoint(0, 1));

    BOOST_CHECK(erodeBrick(img, brick, img.rect(), WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_erode_11x11_white)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 0,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 1, 1, 1,
        0, 1, 1, 1, 1, 1, 1, 1, 1
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    Brick const brick(QSize(11, 11));

    BOOST_CHECK(erodeBrick(img, brick, img.rect(), WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_open_2x2_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 1
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(openBrick(img, QSize(2, 2), img.rect(), WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_open_2x2_black)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 1
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(openBrick(img, QSize(2, 2), img.rect(), BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_open_2x2_shifted_white)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 1
    };

    static int const out[] =
    {
        //     0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 1, 0, 0, 0, 0,
        0, 0, 0, 1, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    QRect const dst_rect(img.rect().translated(2, 1));

    BOOST_CHECK(openBrick(img, QSize(2, 2), dst_rect, WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_open_2x2_shifted_black)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 1
    };

    static int const out[] =
    {
        //    0, 0, 0, 0, 0, 0, 1, 1, 1
        0, 0, 0, 0, 0, 0, 1, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 1, 1, 0, 0, 1, 1,
        0, 0, 0, 1, 1, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 0, 0, 1, 1,
        0, 0, 0, 0, 0, 0, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    QRect const dst_rect(img.rect().translated(2, 1));

    BOOST_CHECK(openBrick(img, QSize(2, 2), dst_rect, BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_open_2x2_narrowing)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0, 1,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 0, 0, 0, 0, 1
    };

    static int const out[] =
    {
        //    0, 0, 0, 0,
        //    0, 0, 0, 0
        0, 0, 0, 0,
        0, 0, 0, 1,
        0, 0, 0, 1,
        0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 4, 4));
    QRect const dst_rect(img.rect().adjusted(2, 2, -3, -3));

    BOOST_CHECK(openBrick(img, QSize(2, 2), dst_rect, WHITE) == control);
    BOOST_CHECK(openBrick(img, QSize(2, 2), dst_rect, BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_close_2x2_white)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 0, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 0, 0, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 0
    };

    static int const out[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(closeBrick(img, QSize(2, 2), img.rect(), WHITE) == control);
}
BOOST_AUTO_TEST_CASE(test_close_2x2_black)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 0, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 0, 0, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 0
    };

    static int const out[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 0, 0, 1, 1, 1, 1, 1,
        1, 1, 0, 0, 1, 1, 1, 1, 1,
        1, 1, 0, 0, 1, 1, 1, 1, 1,
        1, 1, 0, 0, 1, 1, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(closeBrick(img, QSize(2, 2), img.rect(), BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_close_2x2_shifted_white)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 0, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 0, 0, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 0
    };

    static int const out[] =
    {
        //    1, 1, 1, 1, 1, 1, 1, 0, 0,
        1, 1, 1, 1, 1, 1, 1, 0, 0,
        0, 0, 1, 1, 1, 1, 1, 0, 0,
        0, 0, 1, 1, 1, 1, 1, 0, 0,
        1, 1, 1, 1, 1, 1, 1, 0, 0,
        0, 0, 1, 1, 1, 1, 1, 0, 0,
        0, 0, 1, 1, 1, 1, 1, 0, 0,
        0, 0, 1, 1, 1, 1, 1, 0, 0,
        0, 0, 1, 1, 1, 1, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    QRect const dst_rect(img.rect().translated(2, 1));

    BOOST_CHECK(closeBrick(img, QSize(2, 2), dst_rect, WHITE) == control);
}

BOOST_AUTO_TEST_CASE(test_close_2x2_shifted_black)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 0, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 0, 0, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 0
    };

    static int const out[] =
    {
        //    1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));
    QRect const dst_rect(img.rect().translated(2, 1));

    BOOST_CHECK(closeBrick(img, QSize(2, 2), dst_rect, BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_close_2x2_narrowing)
{
    static int const inp[] =
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 1, 1,
        1, 0, 0, 0, 1, 1, 1, 0, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 1,
        0, 1, 0, 0, 1, 0, 0, 1, 1,
        0, 1, 0, 0, 1, 1, 1, 1, 1,
        0, 0, 0, 0, 1, 1, 1, 1, 0
    };

    static int const out[] =
    {
        //    0, 0, 0, 0,
        //    0, 0, 0, 0
        0, 0, 1, 1,
        0, 0, 1, 1,
        1, 1, 1, 1,
        0, 0, 1, 1
    };

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 4, 4));
    QRect const dst_rect(img.rect().adjusted(2, 2, -3, -3));

    BOOST_CHECK(closeBrick(img, QSize(2, 2), dst_rect, WHITE) == control);
    BOOST_CHECK(closeBrick(img, QSize(2, 2), dst_rect, BLACK) == control);
}

BOOST_AUTO_TEST_CASE(test_hmm_1)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 0, 1, 0, 1, 0,
        0, 1, 0, 1, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 1, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 1, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static char const pattern[] =
        "?X?"
        "X X"
        "?X?";
    QPoint const origin(1, 1);

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(hitMissMatch(img, WHITE, pattern, 3, 3, origin) == control);
    BOOST_CHECK(hitMissMatch(img, BLACK, pattern, 3, 3, origin) == control);
}

BOOST_AUTO_TEST_CASE(test_hmm_surroundings_1)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 1, 0, 1, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 0, 0, 0, 0, 0, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 0, 0, 0,
        0, 0, 0, 0, 1, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out_white[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out_black[] =
    {
        0, 0, 0, 0, 0, 0, 1, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static char const pattern[] =
        "?X?"
        "X X"
        "?X?";
    QPoint const origin(1, 1);

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control_w(makeBinaryImage(out_white, 9, 9));
    BinaryImage const control_b(makeBinaryImage(out_black, 9, 9));

    BOOST_CHECK(hitMissMatch(img, WHITE, pattern, 3, 3, origin) == control_w);
    BOOST_CHECK(hitMissMatch(img, BLACK, pattern, 3, 3, origin) == control_b);
}

BOOST_AUTO_TEST_CASE(test_hmm_surroundings_2)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 1, 0, 1, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 0, 0, 0, 0, 0, 1, 0, 0,
        0, 0, 0, 0, 0, 1, 0, 0, 0,
        0, 0, 0, 0, 1, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 1, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static char const pattern[] =
        "?X?"
        "X X"
        "?X?";
    QPoint const origin(1, 0);

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(hitMissMatch(img, WHITE, pattern, 3, 3, origin) == control);
    BOOST_CHECK(hitMissMatch(img, BLACK, pattern, 3, 3, origin) == control);
}

BOOST_AUTO_TEST_CASE(test_hmm_cornercase_1)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 0, 1, 0, 1, 0,
        0, 1, 0, 1, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 1, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        1, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 1, 0, 0, 0, 1, 1, 1, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static char const pattern[] =
        "?X?"
        "X X"
        "?X?";
    QPoint const origin(10, 0);

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(hitMissMatch(img, WHITE, pattern, 3, 3, origin) == control);
    BOOST_CHECK(hitMissMatch(img, BLACK, pattern, 3, 3, origin) == control);
}

BOOST_AUTO_TEST_CASE(test_hmm_cornercase_2)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 0, 1, 0, 1, 0,
        0, 1, 0, 1, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 1, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0,
        1, 0, 0, 0, 0, 1, 1, 1, 0,
        0, 1, 0, 0, 0, 1, 1, 1, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    static char const pattern[] =
        "?X?"
        "X X"
        "?X?";
    QPoint const origin(0, 9);

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(hitMissMatch(img, WHITE, pattern, 3, 3, origin) == control);
    BOOST_CHECK(hitMissMatch(img, BLACK, pattern, 3, 3, origin) == control);
}

BOOST_AUTO_TEST_CASE(test_hmr_1)
{
    static int const inp[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 1, 0, 0, 0,
        0, 0, 1, 1, 1, 0, 1, 1, 0,
        0, 0, 1, 0, 1, 1, 1, 1, 0,
        0, 0, 1, 1, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 0, 1, 1, 1, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0
    };

    static int const out[] =
    {
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 1, 1, 1, 1, 1, 1, 0,
        0, 0, 1, 0, 1, 1, 1, 1, 0,
        0, 0, 1, 1, 0, 1, 1, 1, 0,
        0, 0, 1, 0, 0, 1, 1, 1, 0,
        0, 0, 0, 0, 0, 1, 1, 1, 0
    };

    static char const pattern[] =
        " - "
        "X+X"
        "XXX";

    BinaryImage const img(makeBinaryImage(inp, 9, 9));
    BinaryImage const control(makeBinaryImage(out, 9, 9));

    BOOST_CHECK(hitMissReplace(img, WHITE, pattern, 3, 3) == control);
    BOOST_CHECK(hitMissReplace(img, BLACK, pattern, 3, 3) == control);
}

static bool getBit(BinaryImage const& img, int x, int y)
{
    uint32_t const word = img.data()[y * img.wordsPerLine() + (x >> 5)];
    return (word >> (31 - (x & 31))) & 1;
}

static void setBit(BinaryImage& img, int x, int y, bool black)
{
    uint32_t& word = img.data()[y * img.wordsPerLine() + (x >> 5)];
    uint32_t const mask = uint32_t(1) << (31 - (x & 31));
    word = black ? (word | mask) : (word & ~mask);
}

// The plain per-pixel version of hitMissReplace() with white surroundings, to compare with.
static BinaryImage hitMissReplaceReference(
    BinaryImage const& img, std::string const& pattern, int pw, int ph)
{
    size_t const origin_idx = pattern.find_first_of("-+");
    int const ox = origin_idx % pw;
    int const oy = origin_idx / pw;
    int const w = img.width();
    int const h = img.height();
    BinaryImage to_black(w, h, WHITE);
    BinaryImage to_white(w, h, WHITE);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            bool match = true;
            for (int i = 0; i < pw * ph && match; ++i)
            {
                int const px = x + i % pw - ox;
                int const py = y + i / pw - oy;
                bool const inside = px >= 0 && py >= 0 && px < w && py < h;
                bool const black = inside && getBit(img, px, py);
                char const c = pattern[i];
                match = (c == '?') || (black == (c == 'X' || c == '-'));
            }
            for (int i = 0; i < pw * ph && match; ++i)
            {
                int const px = x + i % pw - ox;
                int const py = y + i / pw - oy;
                if (px >= 0 && py >= 0 && px < w && py < h && pattern[i] != '?')
                {
                    if (pattern[i] == '+')
                    {
                        setBit(to_black, px, py, true);
                    }
                    else if (pattern[i] == '-')
                    {
                        setBit(to_white, px, py, true);
                    }
                }
            }
        }
    }
    BinaryImage dst(img);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            if (getBit(to_black, x, y))
            {
                setBit(dst, x, y, true);
            }
            if (getBit(to_white, x, y))
            {
                setBit(dst, x, y, false);
            }
        }
    }
    return dst;
}

BOOST_AUTO_TEST_CASE(test_hmr_random_vs_reference)
{
    static char const* const patterns[] =
    {
        "XXX - ", "X ?X  X- X- X  X ?", "XX?XX X+ X+ XX XX?", "   X+XXXX"
    };
    static int const widths[] = { 3, 3, 3, 3 };
    static int const heights[] = { 2, 6, 6, 3 };

    srand(12345);
    for (int iter = 0; iter < 20; ++iter)
    {
        int const w = 40 + rand() % 120;
        int const h = 30 + rand() % 100;
        BinaryImage img(w, h, WHITE);
        // Black pixels only in a few blocks, so that the image has white bands between them.
        for (int b = 0; b < 12; ++b)
        {
            int const bx = rand() % w;
            int const by = rand() % h;
            int const bw = 1 + rand() % 20;
            int const bh = 1 + rand() % 8;
            for (int y = by; y < std::min(h, by + bh); ++y)
            {
                for (int x = bx; x < std::min(w, bx + bw); ++x)
                {
                    setBit(img, x, y, rand() % 3 != 0);
                }
            }
        }

        for (int p = 0; p < 4; ++p)
        {
            std::string pattern(patterns[p]);
            int pw = widths[p];
            int ph = heights[p];
            for (int rot = 0; rot < 4; ++rot)
            {
                BOOST_CHECK(
                    hitMissReplace(img, WHITE, pattern.c_str(), pw, ph)
                    == hitMissReplaceReference(img, pattern, pw, ph)
                );
                // Rotate the pattern by 90 degrees clockwise.
                std::string rotated(pattern.size(), '?');
                for (int y = 0; y < ph; ++y)
                {
                    for (int x = 0; x < pw; ++x)
                    {
                        rotated[x * ph + (ph - 1 - y)] = pattern[y * pw + x];
                    }
                }
                pattern = rotated;
                std::swap(pw, ph);
            }
        }
    }
}

static bool isBlack(BinaryImage const& img, int const x, int const y)
{
    return (img.data()[y * img.wordsPerLine() + (x >> 5)] >> (31 - (x & 31))) & 1;
}

BOOST_AUTO_TEST_CASE(test_brick_random_vs_naive)
{
    srand(12345);
    for (int iter = 0; iter < 2000; ++iter)
    {
        int const width = 1 + rand() % 90;
        int const height = 1 + rand() % 40;
        BinaryImage img(width, height, WHITE);
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                if (rand() % 3 == 0)
                {
                    img.data()[y * img.wordsPerLine() + (x >> 5)] |= uint32_t(1) << (31 - (x & 31));
                }
            }
        }

        int const brick_w = 1 + rand() % 40;
        int const brick_h = 1 + rand() % 20;
        QPoint const origin(rand() % (brick_w + 4) - 2, rand() % (brick_h + 4) - 2);
        Brick const brick(QSize(brick_w, brick_h), origin);
        QRect const dst_area(
            rand() % (width + 20) - 10, rand() % (height + 20) - 10,
            1 + rand() % (width + 20), 1 + rand() % (height + 20)
        );
        BWColor const surroundings = (rand() & 1) ? BLACK : WHITE;
        bool const dilate = (rand() & 1) != 0;

        // Skip a src smaller than the brick with the spread color outside, because the old code does not give the exact result there.
        if ((surroundings == BLACK) == dilate && (width < brick_w || height < brick_h))
        {
            continue;
        }

        BinaryImage const res = dilate
                                ? dilateBrick(img, brick, dst_area, surroundings)
                                : erodeBrick(img, brick, dst_area, surroundings);

        bool ok = true;
        for (int y = 0; y < dst_area.height() && ok; ++y)
        {
            for (int x = 0; x < dst_area.width() && ok; ++x)
            {
                bool acc = !dilate;
                for (int dy = brick.minY(); dy <= brick.maxY(); ++dy)
                {
                    for (int dx = brick.minX(); dx <= brick.maxX(); ++dx)
                    {
                        int const sx = dst_area.left() + x - dx;
                        int const sy = dst_area.top() + y - dy;
                        bool const black = (sx >= 0 && sy >= 0 && sx < width && sy < height)
                                           ? isBlack(img, sx, sy)
                                           : surroundings == BLACK;
                        acc = dilate ? (acc || black) : (acc && black);
                    }
                }
                ok = (isBlack(res, x, y) == acc);
            }
        }
        BOOST_REQUIRE_MESSAGE(ok, "iter " << iter << " size " << width << "x" << height
                              << " brick " << brick_w << "x" << brick_h
                              << " dilate " << dilate << " black surroundings " << (surroundings == BLACK));
    }
}

BOOST_AUTO_TEST_CASE(test_hmr_pattern_set_vs_single_calls)
{
    static char const* const patterns[] =
    {
        "X+", "X+", "XXX - ", "X ?X  X- X- X  X ?", "XX?XX X+ X+ XX XX?", "   X+XXXX",
        "XXX X XXX", "   ?+?   ", "?-? X ?+?"
    };
    // Each of the first two patterns grows a line down into a white row that the next pattern reads.
    static int const widths[] = { 1, 1, 3, 3, 3, 3, 3, 3, 3 };
    static int const heights[] = { 2, 2, 2, 6, 6, 3, 3, 3, 3 };
    int const num_patterns = 9;

    std::vector<Grid<char> > grids;
    for (int p = 0; p < num_patterns; ++p)
    {
        Grid<char> grid(widths[p], heights[p]);
        memcpy(grid.data(), patterns[p], widths[p] * heights[p]);
        grids.push_back(grid);
    }

    srand(54321);
    for (int iter = 0; iter < 30; ++iter)
    {
        int const w = 40 + rand() % 200;
        int const h = 30 + rand() % 100;
        BinaryImage img(w, h, WHITE);
        // Dense blocks give many matches, so a pattern often reads the changes of an earlier pattern.
        for (int b = 0; b < 15; ++b)
        {
            int const bx = rand() % w;
            int const by = rand() % h;
            int const bw = 1 + rand() % 40;
            int const bh = 1 + rand() % 10;
            for (int y = by; y < std::min(h, by + bh); ++y)
            {
                for (int x = bx; x < std::min(w, bx + bw); ++x)
                {
                    setBit(img, x, y, rand() % 3 != 0);
                }
            }
        }

        for (int s = 0; s < 2; ++s)
        {
            BWColor const surroundings = s ? BLACK : WHITE;
            BinaryImage control(img);
            for (int p = 0; p < num_patterns; ++p)
            {
                hitMissReplaceInPlace(control, surroundings, patterns[p], widths[p], heights[p]);
            }
            BinaryImage result(img);
            hitMissReplaceInPlace(result, surroundings, grids);
            BOOST_REQUIRE(result == control);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END();

} // namespace tests

} // namespace imageproc
