/*
    Scan Tailor - Interactive post-processing tool for scanned pages.
    Copyright (C) 2007-2015  Joseph Artsimovich <joseph.artsimovich@gmail.com>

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

#include <stdexcept>
#include <algorithm>
#include <cstdint>
#include <QImage>
#include <QSize>
#include <QPoint>
#include <QtGlobal>
#include "SavGolFilter.h"
#include "SavGolKernel.h"
#include "GrayImage.h"
#include "AlignedArray.h"

namespace imageproc
{

namespace
{

int calcNumTerms(int const hor_degree, int const vert_degree)
{
    return (hor_degree + 1) * (vert_degree + 1);
}

// Two fixed blocks of 8 let GCC at -O2 keep the sums in four registers.
int const kHalfBlock = 8;

// Each output adds its terms in the same order as a serial loop, so the result does not change.
template<typename T>
void weightedSums(
    float* out, int n, T const* src, ptrdiff_t step,
    float const* k, int nk, float init)
{
    int i = 0;
    for (; i + 2 * kHalfBlock <= n; i += 2 * kHalfBlock)
    {
        float lo[kHalfBlock];
        float hi[kHalfBlock];
        for (int b = 0; b < kHalfBlock; ++b)
        {
            lo[b] = init;
            hi[b] = init;
        }
        T const* p = src + i;
        for (int j = 0; j < nk; ++j, p += step)
        {
            float const kj = k[j];
            for (int b = 0; b < kHalfBlock; ++b)
            {
                lo[b] += p[b] * kj;
            }
            for (int b = 0; b < kHalfBlock; ++b)
            {
                hi[b] += p[kHalfBlock + b] * kj;
            }
        }
        for (int b = 0; b < kHalfBlock; ++b)
        {
            out[i + b] = lo[b];
            out[i + kHalfBlock + b] = hi[b];
        }
    }
    for (; i < n; ++i)
    {
        float sum = init;
        T const* p = src + i;
        for (int j = 0; j < nk; ++j, p += step)
        {
            sum += p[0] * k[j];
        }
        out[i] = sum;
    }
}

} // anonymous namespace

GrayImage savGolFilter(
    GrayImage const& src,
    QSize const& window_size,
    int const hor_degree,
    int const vert_degree)
{
    if (hor_degree < 0 || vert_degree < 0)
    {
        throw std::invalid_argument("savGolFilter: invalid polynomial degree");
    }
    if (window_size.isEmpty())
    {
        throw std::invalid_argument("savGolFilter: invalid window size");
    }

    if (calcNumTerms(hor_degree, vert_degree)
            > window_size.width() * window_size.height())
    {
        throw std::invalid_argument(
            "savGolFilter: order is too big for that window");
    }

    int const width = src.width();
    int const height = src.height();

    // Kernel width and height.
    int const kw = window_size.width();
    int const kh = window_size.height();

    if (kw > width || kh > height)
    {
        return src;
    }

    /*
     * Consider a 5x5 kernel:
     * |x|x|T|x|x|
     * |x|x|T|x|x|
     * |L|L|C|R|R|
     * |x|x|B|x|x|
     * |x|x|B|x|x|
     */

    // Co-ordinates of the central point (C) of the kernel.
    QPoint const k_center(kw / 2, kh / 2);

    // Length of the top segment (T) of the kernel.
    int const k_top = k_center.y();

    // Length of the bottom segment (B) of the kernel.
    int const k_bottom = kh - k_top - 1;

    // Length of the left segment (L) of the kernel.
    int const k_left = k_center.x();

    // Length of the right segment (R) of the kernel.
    int const k_right = kw - k_left - 1;

    uint8_t const* const src_data = src.data();
    int const src_stride = src.stride();

    GrayImage dst(QSize(width, height));
    uint8_t* const dst_data = dst.data();
    int const dst_stride = dst.stride();

    // Take advantage of Savitzky-Golay filter being separable.
    SavGolKernel const hor_kernel(
        QSize(window_size.width(), 1),
        QPoint(k_center.x(), 0), hor_degree, 0
    );
    SavGolKernel const vert_kernel(
        QSize(1, window_size.height()),
        QPoint(0, k_center.y()), 0, vert_degree
    );

    // Allocate a 16-byte aligned temporary storage.
    // That may help the compiler to emit efficient SSE code.
    int const temp_stride = (width + 3) & ~3;
    AlignedArray<float, 4> temp_array(static_cast<size_t>(temp_stride) * (height + kh - 1));
    AlignedArray<float, 4> line_buffer(width + kw - 1);

    // Horizontal pass.
    uint8_t const* src_line = src_data;
    float* temp_line = temp_array.data() + k_top * temp_stride;
    for (int y = 0; y < height; ++y)
    {
        // Fill the line buffer.
        for (int x = 0; x < width; ++x)
        {
            line_buffer[x + k_left] = static_cast<float>(src_line[x]);
        }

        // Mirror the edge pixels.
        std::reverse_copy(
            line_buffer.data() + k_left + 1,
            line_buffer.data() + k_left + 1 + k_left,
            line_buffer.data()
        );
        std::reverse_copy(
            line_buffer.data() + k_left + width - 1 - k_right,
            line_buffer.data() + k_left + width - 1,
            line_buffer.data() + k_left + width
        );

        weightedSums(temp_line, width, line_buffer.data(), 1, hor_kernel.data(), kw, 0.0f);

        temp_line += temp_stride;
        src_line += src_stride;
    }

    // Mirror the top and bottom areas in temp_array.
    for (int x = 0; x < width; ++x)
    {
        float* temp_src = temp_array.data() + x + (k_top + 1) * temp_stride;
        float* temp_dst = temp_src - temp_stride * 2;
        for (int i = 0; i < k_top; ++i)
        {
            *temp_dst = *temp_src;
            temp_dst -= temp_stride;
            temp_src += temp_stride;
        }

        temp_dst = temp_array.data() + x + (k_top + height) * temp_stride;
        temp_src = temp_dst - temp_stride * 2;
        for (int i = 0; i < k_bottom; ++i)
        {
            *temp_dst = *temp_src;
            temp_dst += temp_stride;
            temp_src -= temp_stride;
        }
    }

    // Do the vertical pass one row at a time, so that the loop reads memory in sequence.
    AlignedArray<float, 4> sum_line(width);
    float const* p_tmp = temp_array.data();
    uint8_t* p_dst = dst_data;
    for (int y = 0; y < height; ++y)
    {
        // The 0.5 makes the cast round to the nearest value.
        weightedSums(sum_line.data(), width, p_tmp, temp_stride, vert_kernel.data(), kh, 0.5f);

        for (int x = 0; x < width; ++x)
        {
            int const val = static_cast<int>(sum_line[x]);
            p_dst[x] = static_cast<uint8_t>(qBound(0, val, 255));
        }

        p_dst += dst_stride;
        p_tmp += temp_stride;
    }

    return dst;
}

} // namespace imageproc
