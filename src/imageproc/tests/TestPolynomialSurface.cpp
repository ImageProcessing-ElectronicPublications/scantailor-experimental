/*
    Scan Tailor - Interactive post-processing tool for scanned pages.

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

#include "PolynomialSurface.h"
#include "GrayImage.h"
#include <QSize>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <boost/test/unit_test.hpp>

namespace imageproc
{

namespace tests
{

BOOST_AUTO_TEST_SUITE(PolynomialSurfaceTestSuite);

namespace
{

int gradientValue(int const x, int const y, QSize const& size)
{
    double const fx = double(x) / std::max(1, size.width() - 1);
    double const fy = double(y) / std::max(1, size.height() - 1);
    return static_cast<int>(20.0 + 100.0 * fx + 60.0 * fy + 50.0 * fx * fy + 0.5);
}

GrayImage gradient(QSize const& size)
{
    GrayImage image(size);
    for (int y = 0; y < size.height(); ++y)
    {
        for (int x = 0; x < size.width(); ++x)
        {
            image.data()[y * image.stride() + x] = static_cast<uint8_t>(gradientValue(x, y, size));
        }
    }
    return image;
}

} // anonymous namespace

BOOST_AUTO_TEST_CASE(test_render_gradient)
{
    PolynomialSurface const low_degree(1, 1, gradient(QSize(100, 100)));
    PolynomialSurface const high_degree(5, 3, gradient(QSize(100, 100)));

    // These widths use the block loop, the loop for the last pixels, and both.
    for (int width = 2; width <= 35; ++width)
    {
        QSize const size(width, 23);
        for (PolynomialSurface const* surface : { &low_degree, &high_degree })
        {
            GrayImage const rendered(surface->render(size));
            BOOST_REQUIRE(rendered.size() == size);
            int max_error = 0;
            for (int y = 0; y < size.height(); ++y)
            {
                for (int x = 0; x < size.width(); ++x)
                {
                    int const value = rendered.data()[y * rendered.stride() + x];
                    max_error = std::max(max_error, std::abs(value - gradientValue(x, y, size)));
                }
            }
            BOOST_CHECK_LE(max_error, 2);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END();

} // namespace tests

} // namespace imageproc
