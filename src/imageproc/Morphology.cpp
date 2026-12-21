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
#include "BinaryImage.h"
#include "GrayImage.h"
#include "RasterOp.h"
#include "Grayscale.h"
#include <QPoint>
#include <QSize>
#include <QRect>
#include <QDebug>
#include <boost/foreach.hpp>
#include <vector>
#include <utility>
#include <stdexcept>
#include <algorithm>
#include <math.h>
#include <assert.h>
#include <string.h>

namespace imageproc
{

Brick::Brick(QSize const& size)
{
    int const x_origin = size.width() >> 1;
    int const y_origin = size.height() >> 1;
    m_minX = -x_origin;
    m_minY = -y_origin;
    m_maxX = (size.width() - 1) - x_origin;
    m_maxY = (size.height() - 1) - y_origin;
}

Brick::Brick(QSize const& size, QPoint const& origin)
{
    int const x_origin = origin.x();
    int const y_origin = origin.y();
    m_minX = -x_origin;
    m_minY = -y_origin;
    m_maxX = (size.width() - 1) - x_origin;
    m_maxY = (size.height() - 1) - y_origin;
}

Brick::Brick(int min_x, int min_y, int max_x, int max_y)
    : m_minX(min_x),
      m_maxX(max_x),
      m_minY(min_y),
      m_maxY(max_y)
{
}

void
Brick::flip()
{
    int const new_min_x = -m_maxX;
    m_maxX = -m_minX;
    m_minX = new_min_x;
    int const new_min_y = -m_maxY;
    m_maxY = -m_minY;
    m_minY = new_min_y;
}

Brick
Brick::flipped() const
{
    Brick brick(*this);
    brick.flip();
    return brick;
}

namespace
{

class ReusableImages
{
public:
    void store(BinaryImage& img);

    BinaryImage retrieveOrCreate(QSize const& size);
private:
    std::vector<BinaryImage> m_images;
};

void
ReusableImages::store(BinaryImage& img)
{
    assert(!img.isNull());

    // Using push_back(null_image) then swap() avoids atomic operations
    // inside BinaryImage.
    m_images.push_back(BinaryImage());
    m_images.back().swap(img);
}

BinaryImage
ReusableImages::retrieveOrCreate(QSize const& size)
{
    if (m_images.empty())
    {
        return BinaryImage(size);
    }
    else
    {
        BinaryImage img;
        m_images.back().swap(img);
        m_images.pop_back();
        return img;
    }
}

class CoordinateSystem
{
public:
    /**
     * \brief Constructs a global coordinate system.
     */
    CoordinateSystem() : m_origin(0, 0) {}

    /**
     * \brief Constructs a coordinate system relative to the global system.
     */
    CoordinateSystem(QPoint const& origin) : m_origin(origin) {}

    QPoint const& origin() const
    {
        return m_origin;
    }

    QRect fromGlobal(QRect const& rect) const
    {
        return rect.translated(-m_origin);
    }

    QRect toGlobal(QRect const& rect) const
    {
        return rect.translated(m_origin);
    }

    QRect mapTo(QRect const& rect, CoordinateSystem const& target_cs) const
    {
        return rect.translated(m_origin).translated(-target_cs.origin());
    }

    QPoint offsetTo(CoordinateSystem const& target_cs) const
    {
        return m_origin - target_cs.origin();
    }
private:
    QPoint m_origin;
};

void adjustToFit(QRect const& fit_into, QRect& fit_and_adjust, QRect& adjust_only)
{
    int adj_left = fit_into.left() - fit_and_adjust.left();
    if (adj_left < 0)
    {
        adj_left = 0;
    }

    int adj_right = fit_into.right() - fit_and_adjust.right();
    if (adj_right > 0)
    {
        adj_right = 0;
    }

    int adj_top = fit_into.top() - fit_and_adjust.top();
    if (adj_top < 0)
    {
        adj_top = 0;
    }

    int adj_bottom = fit_into.bottom() - fit_and_adjust.bottom();
    if (adj_bottom > 0)
    {
        adj_bottom = 0;
    }

    fit_and_adjust.adjust(adj_left, adj_top, adj_right, adj_bottom);
    adjust_only.adjust(adj_left, adj_top, adj_right, adj_bottom);
}

inline QRect extendByBrick(QRect const& rect, Brick const& brick)
{
    return rect.adjusted(brick.minX(), brick.minY(), brick.maxX(), brick.maxY());
}

inline QRect shrinkByBrick(QRect const& rect, Brick const& brick)
{
    return rect.adjusted(brick.maxX(), brick.maxY(), brick.minX(), brick.minY());
}

static int const COMPOSITE_THRESHOLD = 8;

void doInitialCopy(
    BinaryImage& dst, CoordinateSystem const& dst_cs,
    QRect const& dst_relevant_rect,
    BinaryImage const& src, CoordinateSystem const& src_cs,
    BWColor const initial_color, int const dx, int const dy)
{
    QRect src_rect(src.rect());
    QRect dst_rect(src_cs.mapTo(src_rect, dst_cs));
    dst_rect.translate(dx, dy);
    adjustToFit(dst_relevant_rect, dst_rect, src_rect);

    rasterOp<RopSrc>(dst, dst_rect, src, src_rect.topLeft());

    dst.fillFrame(dst_relevant_rect, dst_rect, initial_color);
}

void spreadInto(
    BinaryImage& dst, CoordinateSystem const& dst_cs, QRect const& dst_relevant_rect,
    BinaryImage const& src, CoordinateSystem const& src_cs,
    int const dx_min, int const dx_step, int const dy_min, int const dy_step,
    int const num_steps, AbstractRasterOp const& rop)
{
    assert(dx_step == 0 || dy_step == 0);

    int dx = dx_min;
    int dy = dy_min;
    for (int i = 0; i < num_steps; ++i, dx += dx_step, dy += dy_step)
    {
        QRect src_rect(src.rect());
        QRect dst_rect(src_cs.mapTo(src_rect, dst_cs));
        dst_rect.translate(dx, dy);

        adjustToFit(dst_relevant_rect, dst_rect, src_rect);

        rop(dst, dst_rect, src, src_rect.topLeft());
    }
}

void spreadInDirectionLow(
    BinaryImage& dst, CoordinateSystem const& dst_cs,
    QRect const& dst_relevant_rect,
    BinaryImage const& src, CoordinateSystem const& src_cs,
    int const dx_min, int const dx_step,
    int const dy_min, int const dy_step,
    int const num_steps,
    AbstractRasterOp const& rop,
    BWColor const initial_color, bool const dst_composition_allowed)
{
    assert(dx_step == 0 || dy_step == 0);

    if (num_steps == 0)
    {
        return;
    }

    doInitialCopy(
        dst, dst_cs, dst_relevant_rect,
        src, src_cs, initial_color, dx_min, dy_min
    );

    if (num_steps == 1)
    {
        return;
    }

    int remaining_dx_min = dx_min + dx_step;
    int remaining_dy_min = dy_min + dy_step;
    int remaining_steps = num_steps - 1;

    if (dst_composition_allowed)
    {
        int dx = dx_step;
        int dy = dy_step;
        int i = 1;
        for (; (i << 1) <= num_steps; i <<= 1, dx <<= 1, dy <<= 1)
        {
            QRect dst_rect(dst.rect());
            QRect src_rect(dst_rect);
            dst_rect.translate(dx, dy);

            adjustToFit(dst_relevant_rect, dst_rect, src_rect);

            rop(dst, dst_rect, dst, src_rect.topLeft());
        }

        remaining_dx_min = dx_min + dx;
        remaining_dy_min = dy_min + dy;
        remaining_steps = num_steps - i;
    }

    if (remaining_steps > 0)
    {
        spreadInto(
            dst, dst_cs, dst_relevant_rect, src, src_cs,
            remaining_dx_min, dx_step, remaining_dy_min, dy_step,
            remaining_steps, rop
        );
    }
}

void spreadInDirection(
    BinaryImage& dst, CoordinateSystem const& dst_cs,
    QRect const& dst_relevant_rect,
    BinaryImage const& src, CoordinateSystem const& src_cs,
    ReusableImages& tmp_images, CoordinateSystem const& tmp_cs,
    QSize const& tmp_image_size,
    int const dx_min, int const dx_step,
    int const dy_min, int const dy_step,
    int const num_steps,
    AbstractRasterOp const& rop,
    BWColor const initial_color, bool const dst_composition_allowed)
{
    assert(dx_step == 0 || dy_step == 0);

    if (num_steps < COMPOSITE_THRESHOLD)
    {
        spreadInDirectionLow(
            dst, dst_cs, dst_relevant_rect, src, src_cs,
            dx_min, dx_step, dy_min, dy_step, num_steps,
            rop, initial_color, dst_composition_allowed
        );
        return;
    }

    int const first_phase_steps = (int)sqrt((double)num_steps);

    BinaryImage tmp(tmp_images.retrieveOrCreate(tmp_image_size));

    spreadInDirection(
        tmp, tmp_cs, tmp.rect(), src, src_cs,
        tmp_images, tmp_cs, tmp_image_size,
        dx_min, dx_step, dy_min, dy_step,
        first_phase_steps,
        rop, initial_color, true
    );

    int const second_phase_steps = num_steps / first_phase_steps;

    spreadInDirection(
        dst, dst_cs, dst_relevant_rect, tmp, tmp_cs,
        tmp_images, tmp_cs, tmp_image_size,
        0, dx_step * first_phase_steps,
        0, dy_step * first_phase_steps,
        second_phase_steps,
        rop, initial_color, dst_composition_allowed
    );

    int const steps_done = first_phase_steps * second_phase_steps;
    int const steps_remaining = num_steps - steps_done;

    if (steps_remaining <= 0)
    {
        assert(steps_remaining == 0);
    }
    else if (steps_remaining < COMPOSITE_THRESHOLD)
    {
        spreadInto(
            dst, dst_cs, dst_relevant_rect, src, src_cs,
            dx_min + dx_step * steps_done, dx_step,
            dy_min + dy_step * steps_done, dy_step,
            steps_remaining, rop
        );
    }
    else
    {
        spreadInDirection(
            tmp, tmp_cs, tmp.rect(), src, src_cs,
            tmp_images, tmp_cs, tmp_image_size,
            dx_min + dx_step * steps_done, dx_step,
            dy_min + dy_step * steps_done, dy_step,
            steps_remaining,
            rop, initial_color, true
        );

        spreadInto(
            dst, dst_cs, dst_relevant_rect, tmp, tmp_cs,
            0, 0, 0, 0, 1, rop
        );
    }

    tmp_images.store(tmp);
}

// Bricks up to this height take the row buffer path, because its vertical step reads each buffered row once for every dst row.
static int const MAX_ROW_BRICK_HEIGHT = 16;

struct RowOr
{
    static uint32_t apply(uint32_t a, uint32_t b)
    {
        return a | b;
    }
};

struct RowAnd
{
    static uint32_t apply(uint32_t a, uint32_t b)
    {
        return a & b;
    }
};

// Bits outside the word array read as zero, so that callers can read past both ends.
inline uint32_t loadBits(uint32_t const* words, int const num_words, int const bit_pos)
{
    int const widx = (bit_pos >= 0) ? (bit_pos >> 5) : -((31 - bit_pos) >> 5);
    int const shift = bit_pos - widx * 32;
    uint32_t const hi = (widx >= 0 && widx < num_words) ? words[widx] : 0;
    if (shift == 0)
    {
        return hi;
    }
    uint32_t const lo = (widx + 1 >= 0 && widx + 1 < num_words) ? words[widx + 1] : 0;
    return (hi << shift) | (lo >> (32 - shift));
}

inline uint32_t bitRangeMask(int const first_bit, int const end_bit)
{
    int const lo = std::max(first_bit, 0);
    int const hi = std::min(end_bit, 32);
    if (lo >= hi)
    {
        return 0;
    }
    uint32_t const hi_mask = (hi == 32) ? ~uint32_t(0) : ~(~uint32_t(0) >> hi);
    return hi_mask & (~uint32_t(0) >> lo);
}

// The result is the same as the shifted raster passes, but each row goes through small buffers that stay in the CPU cache.
template<typename Op>
void dilateOrErodeBrickByRows(
    BinaryImage& dst, BinaryImage const& src, Brick const& brick,
    QRect const& dst_area, BWColor const src_surroundings)
{
    uint32_t const surr_word = (src_surroundings == BLACK) ? ~uint32_t(0) : 0;
    int const dst_width = dst_area.width();
    int const dst_wpl = dst.wordsPerLine();
    int const src_width = src.width();
    int const src_height = src.height();
    int const src_wpl = src.wordsPerLine();
    uint32_t const* const src_data = src.data();
    int const brick_w = brick.width();
    int const brick_h = brick.height();

    // Bit k of an ext row is the src pixel at x = ext_x0 + k, or the surroundings outside src.
    int const ext_x0 = dst_area.left() - brick.maxX();
    int const ext_bits = dst_width + brick_w - 1;
    int const ext_words = (ext_bits + 31) / 32;
    int const src_k0 = std::max(0, -ext_x0);
    int const src_k1 = std::min(ext_bits, src_width - ext_x0);

    std::vector<uint32_t> ext(ext_words);
    std::vector<uint32_t> ring(brick_h * dst_wpl);

    uint32_t* const ext_data = ext.data();

    // The result goes to out, which can be ext itself, because word i reads only words i and above.
    auto shiftedOp = [ext_data, ext_words](int const shift, int const num_words, uint32_t* const out)
    {
        int const word_shift = shift >> 5;
        int const bit_shift = shift & 31;
        int i = 0;
        if (bit_shift == 0)
        {
            int const end = std::min(num_words, ext_words - word_shift);
            for (; i < end; ++i)
            {
                out[i] = Op::apply(ext_data[i], ext_data[i + word_shift]);
            }
        }
        else
        {
            int const end = std::min(num_words, ext_words - word_shift - 1);
            for (; i < end; ++i)
            {
                uint32_t const bits = (ext_data[i + word_shift] << bit_shift)
                                      | (ext_data[i + word_shift + 1] >> (32 - bit_shift));
                out[i] = Op::apply(ext_data[i], bits);
            }
        }
        for (; i < num_words; ++i)
        {
            out[i] = Op::apply(ext_data[i], loadBits(ext_data, ext_words, i * 32 + shift));
        }
    };

    // Words between these indexes take all their bits from src, so they need no mask.
    int const full_first = (src_k0 + 31) / 32;
    int const full_end = std::max(full_first, src_k1 / 32);
    int const src_word0 = (ext_x0 >= 0) ? (ext_x0 >> 5) : -((31 - ext_x0) >> 5);
    int const src_bit_shift = ext_x0 - src_word0 * 32;

    auto loadExtWord = [&](uint32_t const* const src_line, int const i)
    {
        int const first_bit = i * 32;
        uint32_t const bits = loadBits(src_line, src_wpl, ext_x0 + first_bit);
        uint32_t const mask = bitRangeMask(src_k0 - first_bit, src_k1 - first_bit);
        ext_data[i] = (bits & mask) | (surr_word & ~mask);
    };

    auto makeRow = [&](int const y, uint32_t* const out)
    {
        if (y < 0 || y >= src_height || src_k0 >= src_k1)
        {
            std::fill(out, out + dst_wpl, surr_word);
            return;
        }

        uint32_t const* const src_line = src_data + y * src_wpl;
        for (int i = 0; i < full_first && i < ext_words; ++i)
        {
            loadExtWord(src_line, i);
        }
        uint32_t const* const src_words = src_line + src_word0;
        if (src_bit_shift == 0)
        {
            for (int i = full_first; i < full_end; ++i)
            {
                ext_data[i] = src_words[i];
            }
        }
        else
        {
            for (int i = full_first; i < full_end; ++i)
            {
                ext_data[i] = (src_words[i] << src_bit_shift)
                              | (src_words[i + 1] >> (32 - src_bit_shift));
            }
        }
        for (int i = full_end; i < ext_words; ++i)
        {
            loadExtWord(src_line, i);
        }

        // Windows of the same span overlap, so a span that doubles and one last pass cover the whole brick width.
        int span = 1;
        for (; span * 2 <= brick_w; span *= 2)
        {
            shiftedOp(span, ext_words, ext_data);
        }
        int const rest = brick_w - span;
        if (rest > 0)
        {
            shiftedOp(rest, dst_wpl, out);
        }
        else
        {
            std::copy(ext_data, ext_data + dst_wpl, out);
        }
    };

    // A dst row at global y needs the horizontal rows from y - maxY to y - minY, which the ring keeps.
    int const y0 = dst_area.top();
    for (int y = y0 - brick.maxY(); y < y0 - brick.minY(); ++y)
    {
        int const slot = (y - (y0 - brick.maxY())) % brick_h;
        makeRow(y, &ring[slot * dst_wpl]);
    }

    uint32_t const last_mask = bitRangeMask(0, dst_width - (dst_wpl - 1) * 32);
    uint32_t* dst_line = dst.data();
    for (int r = 0; r < dst_area.height(); ++r, dst_line += dst_wpl)
    {
        int const y = y0 + r - brick.minY();
        int const slot = (y - (y0 - brick.maxY())) % brick_h;
        makeRow(y, &ring[slot * dst_wpl]);

        std::copy(ring.begin(), ring.begin() + dst_wpl, dst_line);
        for (int s = 1; s < brick_h; ++s)
        {
            uint32_t const* const slot_words = &ring[s * dst_wpl];
            for (int i = 0; i < dst_wpl; ++i)
            {
                dst_line[i] = Op::apply(dst_line[i], slot_words[i]);
            }
        }
        dst_line[dst_wpl - 1] &= last_mask;
    }
}

void dilateOrErodeBrick(
    BinaryImage& dst, BinaryImage const& src, Brick const& brick,
    QRect const& dst_area, BWColor const src_surroundings,
    AbstractRasterOp const& rop, BWColor const spreading_color)
{
    assert(!src.isNull());
    assert(!brick.isEmpty());
    assert(!dst_area.isEmpty());

    // When the src is smaller than the brick, the old path keeps its own results for a spread color in the surroundings.
    bool const src_covers_brick = src.width() >= brick.width() && src.height() >= brick.height();
    if (brick.height() <= MAX_ROW_BRICK_HEIGHT && (src_surroundings != spreading_color || src_covers_brick))
    {
        if (spreading_color == BLACK)
        {
            dilateOrErodeBrickByRows<RowOr>(dst, src, brick, dst_area, src_surroundings);
        }
        else
        {
            dilateOrErodeBrickByRows<RowAnd>(dst, src, brick, dst_area, src_surroundings);
        }
        return;
    }

    if (!extendByBrick(src.rect(), brick).intersects(dst_area))
    {
        dst.fill(src_surroundings);
        return;
    }

    CoordinateSystem const src_cs; // global coordinate system
    CoordinateSystem const dst_cs(dst_area.topLeft());
    QRect const dst_image_rect(QPoint(0, 0), dst_area.size());

    // Area in dst coordinates that matters.
    // Everything outside of it will be overwritten.
    QRect dst_relevant_rect(dst_image_rect);

    if (src_surroundings == spreading_color)
    {
        dst_relevant_rect = dst_cs.fromGlobal(src.rect());
        dst_relevant_rect = shrinkByBrick(dst_relevant_rect, brick);
        dst_relevant_rect = dst_relevant_rect.intersected(dst_image_rect);
        if (dst_relevant_rect.isEmpty())
        {
            dst.fill(src_surroundings);
            return;
        }
    }

    QRect const tmp_area(
        dst_cs.toGlobal(dst_relevant_rect).adjusted(
            -(brick.maxX() - brick.minX()),
            -(brick.maxY() - brick.minY()),
            0, 0
        )
    );

    CoordinateSystem tmp_cs(tmp_area.topLeft());
    QRect const tmp_image_rect(QPoint(0, 0), tmp_area.size());

    // Because all temporary images share the same size, it's easy
    // to reuse them.  Reusing an image not only saves us the
    // cost of memory allocation, but also improves chances that
    // image data is already in CPU cache.
    ReusableImages tmp_images;

    if (brick.minY() == brick.maxY())
    {
        spreadInDirection( // horizontal
            dst, dst_cs, dst_relevant_rect, src, src_cs,
            tmp_images, tmp_cs, tmp_image_rect.size(),
            brick.minX(), 1, brick.minY(), 0, brick.width(),
            rop, !spreading_color, false
        );
    }
    else if (brick.minX() == brick.maxX())
    {
        spreadInDirection( // vertical
            dst, dst_cs, dst_relevant_rect, src, src_cs,
            tmp_images, tmp_cs, tmp_image_rect.size(),
            brick.minX(), 0, brick.minY(), 1, brick.height(),
            rop, !spreading_color, false
        );
    }
    else
    {
        BinaryImage tmp(tmp_area.size());
        spreadInDirection( // horizontal
            tmp, tmp_cs, tmp_image_rect, src, src_cs,
            tmp_images, tmp_cs, tmp_image_rect.size(),
            brick.minX(), 1, brick.minY(), 0, brick.width(),
            rop, !spreading_color, true
        );

        spreadInDirection( // vertical
            dst, dst_cs, dst_relevant_rect, tmp, tmp_cs,
            tmp_images, tmp_cs, tmp_image_rect.size(),
            0, 0, 0, 1, brick.height(),
            rop, !spreading_color, false
        );
    }

    if (src_surroundings == spreading_color)
    {
        dst.fillExcept(dst_relevant_rect, src_surroundings);
    }
}

class Darker
{
public:
    static uint8_t select(uint8_t v1, uint8_t v2)
    {
        return std::min(v1, v2);
    }
};

class Lighter
{
public:
    static uint8_t select(uint8_t v1, uint8_t v2)
    {
        return std::max(v1, v2);
    }
};

template<typename MinOrMax>
void fillExtremumArrayLeftHalf(
    uint8_t* dst, uint8_t const* const src_center, int const src_delta,
    int const src_first_offset, int const src_center_offset)
{
    uint8_t const* src = src_center;
    uint8_t extremum = *src;
    *dst = extremum;

    for (int i = src_center_offset - 1; i >= src_first_offset; --i)
    {
        src -= src_delta;
        --dst;
        extremum = MinOrMax::select(extremum, *src);
        *dst = extremum;
    }
}

template<typename MinOrMax>
void fillExtremumArrayRightHalf(
    uint8_t* dst, uint8_t const* const src_center, int const src_delta,
    int const src_center_offset, int const src_last_offset)
{
    uint8_t const* src = src_center;
    uint8_t extremum = *src;
    *dst = extremum;

    for (int i = src_center_offset + 1; i <= src_last_offset; ++i)
    {
        src += src_delta;
        ++dst;
        extremum = MinOrMax::select(extremum, *src);
        *dst = extremum;
    }
}

template<typename MinOrMax>
void spreadGrayHorizontal(
    GrayImage& dst, GrayImage const& src,
    int const dy, int const dx1, int const dx2)
{
    int const src_stride = src.stride();
    int const dst_stride = dst.stride();
    uint8_t const* src_line = src.data() + dy * src_stride;
    uint8_t* dst_line = dst.data();

    int const dst_width = dst.width();
    int const dst_height = dst.height();

    int const se_len = dx2 - dx1 + 1;

    std::vector<uint8_t> min_max_array(se_len * 2 - 1, 0);
    uint8_t* const array_center = &min_max_array[se_len - 1];

    for (int y = 0; y < dst_height; ++y)
    {
        for (int dst_segment_first = 0; dst_segment_first < dst_width;
                dst_segment_first += se_len)
        {
            int const dst_segment_last = std::min(
                                             dst_segment_first + se_len, dst_width
                                         ) - 1; // inclusive
            int const src_segment_first = dst_segment_first + dx1;
            int const src_segment_last = dst_segment_last + dx2;
            int const src_segment_center =
                (src_segment_first + src_segment_last) >> 1;

            fillExtremumArrayLeftHalf<MinOrMax>(
                array_center, src_line + src_segment_center, 1,
                src_segment_first, src_segment_center
            );

            fillExtremumArrayRightHalf<MinOrMax>(
                array_center, src_line + src_segment_center, 1,
                src_segment_center, src_segment_last
            );

            for (int x = dst_segment_first; x <= dst_segment_last; ++x)
            {
                int const src_first = x + dx1;
                int const src_last = x + dx2; // inclusive
                assert(src_segment_center >= src_first);
                assert(src_segment_center <= src_last);
                uint8_t v1 = array_center[src_first - src_segment_center];
                uint8_t v2 = array_center[src_last - src_segment_center];
                dst_line[x] = MinOrMax::select(v1, v2);
            }
        }

        src_line += src_stride;
        dst_line += dst_stride;
    }
}

template<typename MinOrMax>
void spreadGrayHorizontal(
    GrayImage& dst, CoordinateSystem const& dst_cs,
    GrayImage const& src, CoordinateSystem const& src_cs,
    int const dy, int const dx1, int const dx2)
{
    // src_point = dst_point + dst_to_src;
    QPoint const dst_to_src(dst_cs.offsetTo(src_cs));

    spreadGrayHorizontal<MinOrMax>(
        dst, src, dy + dst_to_src.y(),
        dx1 + dst_to_src.x(), dx2 + dst_to_src.x()
    );
}

template<typename MinOrMax>
void spreadGrayVertical(
    GrayImage& dst, GrayImage const& src,
    int const dx, int const dy1, int const dy2)
{
    int const src_stride = src.stride();
    int const dst_stride = dst.stride();
    uint8_t const* const src_data = src.data() + dx;
    uint8_t* const dst_data = dst.data();

    int const dst_width = dst.width();
    int const dst_height = dst.height();

    int const se_len = dy2 - dy1 + 1;

    std::vector<uint8_t> min_max_array(se_len * 2 - 1, 0);
    uint8_t* const array_center = &min_max_array[se_len - 1];

    for (int x = 0; x < dst_width; ++x)
    {
        for (int dst_segment_first = 0; dst_segment_first < dst_height;
                dst_segment_first += se_len)
        {
            int const dst_segment_last = std::min(
                                             dst_segment_first + se_len, dst_height
                                         ) - 1; // inclusive
            int const src_segment_first = dst_segment_first + dy1;
            int const src_segment_last = dst_segment_last + dy2;
            int const src_segment_center =
                (src_segment_first + src_segment_last) >> 1;

            fillExtremumArrayLeftHalf<MinOrMax>(
                array_center, src_data + x + src_segment_center * src_stride,
                src_stride, src_segment_first, src_segment_center
            );

            fillExtremumArrayRightHalf<MinOrMax>(
                array_center, src_data + x + src_segment_center * src_stride,
                src_stride, src_segment_center, src_segment_last
            );

            uint8_t* dst = dst_data + x + dst_segment_first * dst_stride;
            for (int y = dst_segment_first; y <= dst_segment_last; ++y)
            {
                int const src_first = y + dy1;
                int const src_last = y + dy2; // inclusive
                assert(src_segment_center >= src_first);
                assert(src_segment_center <= src_last);
                uint8_t v1 = array_center[src_first - src_segment_center];
                uint8_t v2 = array_center[src_last - src_segment_center];
                *dst = MinOrMax::select(v1, v2);
                dst += dst_stride;
            }
        }
    }
}

template<typename MinOrMax>
void spreadGrayVertical(
    GrayImage& dst, CoordinateSystem const& dst_cs,
    GrayImage const& src, CoordinateSystem const& src_cs,
    int const dx, int const dy1, int const dy2)
{
    // src_point = dst_point + dst_to_src;
    QPoint const dst_to_src(dst_cs.offsetTo(src_cs));

    spreadGrayVertical<MinOrMax>(
        dst, src, dx + dst_to_src.x(),
        dy1 + dst_to_src.y(), dy2 + dst_to_src.y()
    );
}

GrayImage extendGrayImage(
    GrayImage const& src, QRect const& dst_area, uint8_t const background)
{
    GrayImage dst(dst_area.size());

    CoordinateSystem const dst_cs(dst_area.topLeft());
    QRect const src_rect_in_dst_cs(dst_cs.fromGlobal(src.rect()));
    QRect const bound_src_rect_in_dst_cs(src_rect_in_dst_cs.intersected(dst.rect()));

    if (bound_src_rect_in_dst_cs.isEmpty())
    {
        dst.fill(background);
        return dst;
    }

    uint8_t const* src_line = src.data();
    uint8_t* dst_line = dst.data();
    int const src_stride = src.stride();
    int const dst_stride = dst.stride();

    int y = 0;
    for (; y < bound_src_rect_in_dst_cs.top(); ++y, dst_line += dst_stride)
    {
        memset(dst_line, background, dst_stride);
    }

    int const front_span_len = bound_src_rect_in_dst_cs.left();
    int const data_span_len = bound_src_rect_in_dst_cs.width();
    int const back_span_offset = front_span_len + data_span_len;
    int const back_span_len = dst_area.width() - back_span_offset;

    QPoint const src_offset(
        bound_src_rect_in_dst_cs.topLeft() - src_rect_in_dst_cs.topLeft()
    );

    src_line += src_offset.x() + src_offset.y() * src_stride;
    for (; y <= bound_src_rect_in_dst_cs.bottom(); ++y)
    {
        memset(dst_line, background, front_span_len);
        memcpy(dst_line + front_span_len, src_line, data_span_len);
        memset(dst_line + back_span_offset, background, back_span_len);

        src_line += src_stride;
        dst_line += dst_stride;
    }

    int const height = dst_area.height();
    for (; y < height; ++y, dst_line += dst_stride)
    {
        memset(dst_line, background, dst_stride);
    }

    return dst;
}

template<typename MinOrMax>
GrayImage dilateOrErodeGray(
    GrayImage const& src, Brick const& brick,
    QRect const& dst_area, unsigned char const src_surroundings)
{
    assert(!src.isNull());
    assert(!brick.isEmpty());
    assert(!dst_area.isEmpty());

    GrayImage dst(dst_area.size());

    if (!extendByBrick(src.rect(), brick).intersects(dst_area))
    {
        dst.fill(src_surroundings);
        return dst;
    }
    CoordinateSystem const dst_cs(dst_area.topLeft());

    // Each pixel will be a minumum or maximum of a group of pixels
    // in its neighborhood.  The neighborhood is defined by collect_area.
    Brick const collect_area(brick.flipped());

    if (collect_area.minY() != collect_area.maxY()
            && collect_area.minX() != collect_area.maxX())
    {
        // We are going to make two operations:
        // src -> tmp, then tmp -> dst
        // Those operations will use the following collect areas:
        Brick const collect_area1(
            collect_area.minX(), collect_area.minY(),
            collect_area.maxX(), collect_area.minY()
        );
        Brick const collect_area2(
            0, 0, 0, collect_area.maxY() - collect_area.minY()
        );

        QRect const tmp_rect(extendByBrick(dst_area, collect_area2));
        CoordinateSystem tmp_cs(tmp_rect.topLeft());

        GrayImage tmp(tmp_rect.size());

        // First operation.  The scope is there to destroy the
        // effective_src image when it's no longer necessary.
        {
            QRect const effective_src_rect(
                extendByBrick(tmp_rect, collect_area1)
            );
            GrayImage effective_src;
            CoordinateSystem effective_src_cs;
            if (src.rect().contains(effective_src_rect))
            {
                effective_src = src;
            }
            else
            {
                effective_src = extendGrayImage(
                                    src, effective_src_rect, src_surroundings
                                );
                effective_src_cs = CoordinateSystem(
                                       effective_src_rect.topLeft()
                                   );
            }

            spreadGrayHorizontal<MinOrMax>(
                tmp, tmp_cs, effective_src, effective_src_cs,
                collect_area1.minY(),
                collect_area1.minX(), collect_area1.maxX()
            );
        }

        // Second operation.
        spreadGrayVertical<MinOrMax>(
            dst, dst_cs, tmp, tmp_cs,
            collect_area2.minX(),
            collect_area2.minY(), collect_area2.maxY()
        );
    }
    else
    {
        QRect const effective_src_rect(
            extendByBrick(dst_area, collect_area)
        );
        GrayImage effective_src;
        CoordinateSystem effective_src_cs;
        if (src.rect().contains(effective_src_rect))
        {
            effective_src = src;
        }
        else
        {
            effective_src = extendGrayImage(
                                src, effective_src_rect, src_surroundings
                            );
            effective_src_cs = CoordinateSystem(
                                   effective_src_rect.topLeft()
                               );
        }

        if (collect_area.minY() == collect_area.maxY())
        {
            spreadGrayHorizontal<MinOrMax>(
                dst, dst_cs, effective_src, effective_src_cs,
                collect_area.minY(),
                collect_area.minX(), collect_area.maxX()
            );
        }
        else
        {
            assert(collect_area.minX() == collect_area.maxX());
            spreadGrayVertical<MinOrMax>(
                dst, dst_cs, effective_src, effective_src_cs,
                collect_area.minX(),
                collect_area.minY(), collect_area.maxY()
            );
        }
    }

    return dst;
}

} // anonymous namespace


BinaryImage dilateBrick(
    BinaryImage const& src, Brick const& brick,
    QRect const& dst_area, BWColor const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("dilateBrick: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("dilateBrick: brick is empty");
    }
    if (dst_area.isEmpty())
    {
        throw std::invalid_argument("dilateBrick: dst_area is empty");
    }

    TemplateRasterOp<RopOr<RopSrc, RopDst> > rop;
    BinaryImage dst(dst_area.size());
    dilateOrErodeBrick(dst, src, brick, dst_area, src_surroundings, rop, BLACK);

    return dst;
}

GrayImage dilateGray(
    GrayImage const& src, Brick const& brick,
    QRect const& dst_area, unsigned char const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("dilateGray: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("dilateGray: brick is empty");
    }
    if (dst_area.isEmpty())
    {
        throw std::invalid_argument("dilateGray: dst_area is empty");
    }

    return dilateOrErodeGray<Darker>(src, brick, dst_area, src_surroundings);
}

BinaryImage dilateBrick(
    BinaryImage const& src, Brick const& brick, BWColor const src_surroundings)
{
    return dilateBrick(src, brick, src.rect(), src_surroundings);
}

GrayImage dilateGray(
    GrayImage const& src, Brick const& brick, unsigned char const src_surroundings)
{
    return dilateGray(src, brick, src.rect(), src_surroundings);
}

BinaryImage erodeBrick(
    BinaryImage const& src, Brick const& brick,
    QRect const& dst_area, BWColor const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("erodeBrick: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("erodeBrick: brick is empty");
    }
    if (dst_area.isEmpty())
    {
        throw std::invalid_argument("erodeBrick: dst_area is empty");
    }

    TemplateRasterOp<RopAnd<RopSrc, RopDst> > rop;
    BinaryImage dst(dst_area.size());
    dilateOrErodeBrick(dst, src, brick, dst_area, src_surroundings, rop, WHITE);

    return dst;
}

GrayImage erodeGray(
    GrayImage const& src, Brick const& brick,
    QRect const& dst_area, unsigned char const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("erodeGray: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("erodeGray: brick is empty");
    }
    if (dst_area.isEmpty())
    {
        throw std::invalid_argument("erodeGray: dst_area is empty");
    }

    return dilateOrErodeGray<Lighter>(src, brick, dst_area, src_surroundings);
}

BinaryImage erodeBrick(
    BinaryImage const& src, Brick const& brick, BWColor const src_surroundings)
{
    return erodeBrick(src, brick, src.rect(), src_surroundings);
}

GrayImage erodeGray(
    GrayImage const& src, Brick const& brick, unsigned char const src_surroundings)
{
    return erodeGray(src, brick, src.rect(), src_surroundings);
}

BinaryImage openBrick(
    BinaryImage const& src, QSize const& brick,
    QRect const& dst_area, BWColor const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("openBrick: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("openBrick: brick is empty");
    }

    Brick actual_brick(brick);

    QRect tmp_area;

    if (src_surroundings == WHITE)
    {
        tmp_area = shrinkByBrick(src.rect(), actual_brick);
        if (tmp_area.isEmpty())
        {
            return BinaryImage(dst_area.size(), WHITE);
        }
    }
    else
    {
        tmp_area = extendByBrick(src.rect(), actual_brick);
    }

    // At this point we could leave tmp_area as is, but a large
    // tmp_area would be a waste if dst_area is small.

    tmp_area = extendByBrick(dst_area, actual_brick).intersected(tmp_area);

    CoordinateSystem tmp_cs(tmp_area.topLeft());

    BinaryImage const tmp(
        erodeBrick(src, actual_brick, tmp_area, src_surroundings)
    );
    actual_brick.flip();
    return dilateBrick(
               tmp, actual_brick,
               tmp_cs.fromGlobal(dst_area), src_surroundings
           );
}

BinaryImage openBrick(
    BinaryImage const& src, QSize const& brick, BWColor const src_surroundings)
{
    return openBrick(src, brick, src.rect(), src_surroundings);
}

GrayImage openGray(
    GrayImage const& src, QSize const& brick,
    QRect const& dst_area, unsigned char const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("openGray: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("openGray: brick is empty");
    }
    if (dst_area.isEmpty())
    {
        throw std::invalid_argument("openGray: dst_area is empty");
    }

    Brick const brick1(brick);
    Brick const brick2(brick1.flipped());

    // We are going to make two operations:
    // tmp = erodeGray(src, brick1), then dst = dilateGray(tmp, brick2)
    QRect const tmp_rect(extendByBrick(dst_area, brick1));
    CoordinateSystem tmp_cs(tmp_rect.topLeft());

    GrayImage const tmp(
        dilateOrErodeGray<Lighter>(src, brick1, tmp_rect, src_surroundings)
    );
    return dilateOrErodeGray<Darker>(
               tmp, brick2, tmp_cs.fromGlobal(dst_area), src_surroundings
           );
}

GrayImage openGray(
    GrayImage const& src, QSize const& brick,
    unsigned char const src_surroundings)
{
    return openGray(src, brick, src.rect(), src_surroundings);
}

BinaryImage closeBrick(
    BinaryImage const& src, QSize const& brick,
    QRect const& dst_area, BWColor const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("closeBrick: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("closeBrick: brick is empty");
    }

    Brick actual_brick(brick);

    QRect tmp_area;

    if (src_surroundings == BLACK)
    {
        tmp_area = shrinkByBrick(src.rect(), actual_brick);
        if (tmp_area.isEmpty())
        {
            return BinaryImage(dst_area.size(), BLACK);
        }
    }
    else
    {
        tmp_area = extendByBrick(src.rect(), actual_brick);
    }

    // At this point we could leave tmp_area as is, but a large
    // tmp_area would be a waste if dst_area is small.

    tmp_area = extendByBrick(dst_area, actual_brick).intersected(tmp_area);

    CoordinateSystem tmp_cs(tmp_area.topLeft());

    BinaryImage const tmp(
        dilateBrick(src, actual_brick, tmp_area, src_surroundings)
    );
    actual_brick.flip();
    return erodeBrick(
               tmp, actual_brick,
               tmp_cs.fromGlobal(dst_area), src_surroundings
           );
}

BinaryImage closeBrick(
    BinaryImage const& src, QSize const& brick, BWColor const src_surroundings)
{
    return closeBrick(src, brick, src.rect(), src_surroundings);
}

GrayImage closeGray(
    GrayImage const& src, QSize const& brick,
    QRect const& dst_area, unsigned char const src_surroundings)
{
    if (src.isNull())
    {
        throw std::invalid_argument("closeGray: src image is null");
    }
    if (brick.isEmpty())
    {
        throw std::invalid_argument("closeGray: brick is empty");
    }
    if (dst_area.isEmpty())
    {
        throw std::invalid_argument("closeGray: dst_area is empty");
    }

    Brick const brick1(brick);
    Brick const brick2(brick1.flipped());

    // We are going to make two operations:
    // tmp = dilateGray(src, brick1), then dst = erodeGray(tmp, brick2)
    QRect const tmp_rect(extendByBrick(dst_area, brick2));
    CoordinateSystem tmp_cs(tmp_rect.topLeft());

    GrayImage const tmp(
        dilateOrErodeGray<Darker>(src, brick1, tmp_rect, src_surroundings)
    );
    return dilateOrErodeGray<Lighter>(
               tmp, brick2, tmp_cs.fromGlobal(dst_area), src_surroundings
           );
}

GrayImage closeGray(
    GrayImage const& src, QSize const& brick,
    unsigned char const src_surroundings)
{
    return closeGray(src, brick, src.rect(), src_surroundings);
}

BinaryImage hitMissMatch(
    BinaryImage const& src, BWColor const src_surroundings,
    std::vector<QPoint> const& hits, std::vector<QPoint> const& misses)
{
    if (src.isNull())
    {
        return BinaryImage();
    }

    QRect const rect(src.rect()); // same as dst.rect()
    BinaryImage dst(src.size());

    bool first = true;

    BOOST_FOREACH (QPoint const& hit, hits)
    {
        QRect src_rect(rect);
        QRect dst_rect(rect.translated(-hit));
        adjustToFit(rect, dst_rect, src_rect);

        if (first)
        {
            first = false;
            rasterOp<RopSrc>(dst, dst_rect, src, src_rect.topLeft());
            if (src_surroundings == BLACK)
            {
                dst.fillExcept(dst_rect, BLACK);
            }
        }
        else
        {
            rasterOp<RopAnd<RopSrc, RopDst> >(
                dst, dst_rect, src, src_rect.topLeft()
            );
        }

        if (src_surroundings == WHITE)
        {
            // No hits on white surroundings.
            dst.fillExcept(dst_rect, WHITE);
        }
    }

    BOOST_FOREACH (QPoint const& miss, misses)
    {
        QRect src_rect(rect);
        QRect dst_rect(rect.translated(-miss));
        adjustToFit(rect, dst_rect, src_rect);

        if (first)
        {
            first = false;
            rasterOp<RopNot<RopSrc> >(
                dst, dst_rect, src, src_rect.topLeft()
            );
            if (src_surroundings == WHITE)
            {
                dst.fillExcept(dst_rect, BLACK);
            }
        }
        else
        {
            rasterOp<RopAnd<RopNot<RopSrc>, RopDst> >(
                dst, dst_rect, src, src_rect.topLeft()
            );
        }

        if (src_surroundings == BLACK)
        {
            // No misses on black surroundings.
            dst.fillExcept(dst_rect, WHITE);
        }
    }

    if (first)
    {
        dst.fill(WHITE); // No matches.
    }

    return dst;
}

BinaryImage hitMissMatch(
    BinaryImage const& src, BWColor const src_surroundings,
    char const* const pattern,
    int const pattern_width, int const pattern_height,
    QPoint const& pattern_origin)
{
    std::vector<QPoint> hits;
    std::vector<QPoint> misses;

    char const* p = pattern;
    for (int y = 0; y < pattern_height; ++y)
    {
        for (int x = 0; x < pattern_width; ++x, ++p)
        {
            switch (*p)
            {
            case 'X':
                hits.push_back(QPoint(x, y) - pattern_origin);
                break;
            case ' ':
                misses.push_back(QPoint(x, y) - pattern_origin);
                break;
            case '?':
                break;
            default:
                throw std::invalid_argument(
                    "hitMissMatch: invalid character in pattern"
                );
            }
        }
    }

    return hitMissMatch(src, src_surroundings, hits, misses);
}

BinaryImage hitMissReplace(
    BinaryImage const& src, BWColor const src_surroundings,
    char const* const pattern,
    int const pattern_width, int const pattern_height)
{
    BinaryImage dst(src);

    hitMissReplaceInPlace(
        dst, src_surroundings, pattern,
        pattern_width, pattern_height
    );

    return dst;
}


namespace
{

// Pixels outside the image and the padding bits of the last word read as white.
inline uint32_t loadWord(
    uint32_t const* line, int const wpl, int const idx, uint32_t const last_mask)
{
    if (idx < 0 || idx >= wpl)
    {
        return 0;
    }
    return (idx == wpl - 1) ? (line[idx] & last_mask) : line[idx];
}

inline uint32_t loadShiftedWord(
    uint32_t const* line, int const wpl, int const idx, int const dx, uint32_t const last_mask)
{
    int const base = idx + (dx >> 5);
    int const shift = dx & 31;
    uint32_t word = loadWord(line, wpl, base, last_mask) << shift;
    if (shift)
    {
        word |= loadWord(line, wpl, base + 1, last_mask) >> (32 - shift);
    }
    return word;
}

template<typename Combine>
void applyShiftedMatches(
    BinaryImage& img, std::vector<std::pair<int, uint32_t> > const& matches,
    std::vector<QPoint> const& offsets, uint32_t const last_mask, Combine combine)
{
    int const height = img.height();
    int const wpl = img.wordsPerLine();
    uint32_t* const data = img.data();

    BOOST_FOREACH (QPoint const& offset, offsets)
    {
        int const shift = offset.x() & 31;
        for (std::pair<int, uint32_t> const& match : matches)
        {
            int const y = match.first / wpl + offset.y();
            int const base = match.first % wpl + (offset.x() >> 5);
            if (y < 0 || y >= height)
            {
                continue;
            }
            uint32_t* const line = data + y * wpl;
            uint32_t const parts[2] = {
                match.second >> shift, shift ? (match.second << (32 - shift)) : 0
            };
            for (int i = 0; i < 2; ++i)
            {
                int const idx = base + i;
                if (idx >= 0 && idx < wpl && parts[i])
                {
                    combine(
                        line[idx], (idx == wpl - 1) ? (parts[i] & last_mask) : parts[i]
                    );
                }
            }
        }
    }
}

// The caller makes sure that idx - 1 to idx + 1 are inside the line and not its last word.
inline uint32_t loadShiftedWordInside(uint32_t const* line, int const idx, int const dx)
{
    int const base = idx + (dx >> 5);
    int const shift = dx & 31;
    uint32_t word = line[base] << shift;
    if (shift)
    {
        word |= line[base + 1] >> (32 - shift);
    }
    return word;
}

// A row of the pattern origin and the column offset of one pattern pixel.
struct PatternTap
{
    uint32_t const* line;
    int dx;
};

template<bool Inside>
inline uint32_t matchWord(
    std::vector<PatternTap> const& hit_taps, std::vector<PatternTap> const& miss_taps,
    int const idx, int const wpl, uint32_t const last_mask)
{
    uint32_t word = (idx == wpl - 1) ? last_mask : ~uint32_t(0);
    for (PatternTap const& tap : hit_taps)
    {
        if (!word)
        {
            return 0;
        }
        word &= Inside ? loadShiftedWordInside(tap.line, idx, tap.dx)
                : loadShiftedWord(tap.line, wpl, idx, tap.dx, last_mask);
    }
    for (PatternTap const& tap : miss_taps)
    {
        if (!word)
        {
            return 0;
        }
        word &= ~(Inside ? loadShiftedWordInside(tap.line, idx, tap.dx)
                  : loadShiftedWord(tap.line, wpl, idx, tap.dx, last_mask));
    }
    return word;
}

void findBlackRange(
    BinaryImage const& img, int const y, uint32_t const last_mask,
    std::vector<int>& first_black, std::vector<int>& last_black)
{
    int const wpl = img.wordsPerLine();
    uint32_t const* const line = img.data() + y * wpl;
    int first = 0;
    while (first < wpl && !loadWord(line, wpl, first, last_mask))
    {
        ++first;
    }
    int last = wpl - 1;
    while (last > first && !loadWord(line, wpl, last, last_mask))
    {
        --last;
    }
    first_black[y] = (first < wpl) ? first : wpl;
    last_black[y] = (first < wpl) ? last : -1;
}

uint32_t lastWordMask(BinaryImage const& img)
{
    int const width = img.width();
    return (width & 31) ? ~(~uint32_t(0) >> (width & 31)) : ~uint32_t(0);
}

// The first and the last word with black pixels in each row, or an empty range.
void findBlackRanges(
    BinaryImage const& img, std::vector<int>& first_black, std::vector<int>& last_black)
{
    int const height = img.height();
    uint32_t const last_mask = lastWordMask(img);
    first_black.assign(height, img.wordsPerLine());
    last_black.assign(height, -1);
    for (int y = 0; y < height; ++y)
    {
        findBlackRange(img, y, last_mask, first_black, last_black);
    }
}

// Each word stops at its first failed hit, so a white area costs about one read for each pattern.
void hitMissReplaceOnWhite(
    BinaryImage& img,
    std::vector<QPoint> const& hits, std::vector<QPoint> const& misses,
    std::vector<QPoint> const& white_to_black,
    std::vector<QPoint> const& black_to_white,
    std::vector<int>& first_black, std::vector<int>& last_black)
{
    if (img.isNull())
    {
        return;
    }

    int const height = img.height();
    int const wpl = img.wordsPerLine();
    uint32_t const last_mask = lastWordMask(img);
    uint32_t const* const data = static_cast<BinaryImage const&>(img).data();

    // The words from inside_begin to inside_end read no word outside the line and not its last word.
    int min_base = 0;
    int max_base = 0;
    for (QPoint const& pt : hits)
    {
        min_base = std::min(min_base, pt.x() >> 5);
        max_base = std::max(max_base, pt.x() >> 5);
    }
    for (QPoint const& pt : misses)
    {
        min_base = std::min(min_base, pt.x() >> 5);
        max_base = std::max(max_base, pt.x() >> 5);
    }
    int const inside_begin = -min_base;
    int const inside_end = wpl - 2 - max_base;

    std::vector<PatternTap> hit_taps(hits.size());
    std::vector<PatternTap> miss_taps;
    miss_taps.reserve(misses.size());
    std::vector<std::pair<int, uint32_t> > matches;
    for (int y = 0; y < height; ++y)
    {
        // A word can match only if each hit reads a black word of its row.
        int begin = 0;
        int end = wpl;
        for (size_t i = 0; i < hits.size() && begin < end; ++i)
        {
            int const sy = y + hits[i].y();
            if (sy < 0 || sy >= height)
            {
                end = begin;
                break;
            }
            int const base = hits[i].x() >> 5;
            begin = std::max(begin, first_black[sy] - base - 1);
            end = std::min(end, last_black[sy] - base + 1);
        }
        if (begin >= end)
        {
            continue;
        }

        for (size_t i = 0; i < hits.size(); ++i)
        {
            hit_taps[i].line = data + (y + hits[i].y()) * wpl;
            hit_taps[i].dx = hits[i].x();
        }
        miss_taps.clear();
        for (QPoint const& pt : misses)
        {
            int const sy = y + pt.y();
            if (sy >= 0 && sy < height)
            {
                PatternTap const tap = { data + sy * wpl, pt.x() };
                miss_taps.push_back(tap);
            }
        }

        int const mid_begin = std::min(end, std::max(begin, inside_begin));
        int const mid_end = std::max(mid_begin, std::min(end, inside_end));
        for (int idx = begin; idx < mid_begin; ++idx)
        {
            if (uint32_t const word = matchWord<false>(hit_taps, miss_taps, idx, wpl, last_mask))
            {
                matches.push_back(std::make_pair(y * wpl + idx, word));
            }
        }
        for (int idx = mid_begin; idx < mid_end; ++idx)
        {
            if (uint32_t const word = matchWord<true>(hit_taps, miss_taps, idx, wpl, last_mask))
            {
                matches.push_back(std::make_pair(y * wpl + idx, word));
            }
        }
        for (int idx = mid_end; idx < end; ++idx)
        {
            if (uint32_t const word = matchWord<false>(hit_taps, miss_taps, idx, wpl, last_mask))
            {
                matches.push_back(std::make_pair(y * wpl + idx, word));
            }
        }
    }

    if (matches.empty())
    {
        return;
    }

    applyShiftedMatches(
        img, matches, white_to_black, last_mask,
        [](uint32_t& dst, uint32_t const bits) { dst |= bits; }
    );
    applyShiftedMatches(
        img, matches, black_to_white, last_mask,
        [](uint32_t& dst, uint32_t const bits) { dst &= ~bits; }
    );

    // Only rows with a replacement can change, so the next pattern scans only these rows again.
    int min_dy = height;
    int max_dy = -height;
    for (QPoint const& pt : white_to_black)
    {
        min_dy = std::min(min_dy, pt.y());
        max_dy = std::max(max_dy, pt.y());
    }
    for (QPoint const& pt : black_to_white)
    {
        min_dy = std::min(min_dy, pt.y());
        max_dy = std::max(max_dy, pt.y());
    }
    std::vector<char> changed(height, 0);
    for (std::pair<int, uint32_t> const& match : matches)
    {
        int const y = match.first / wpl;
        for (int sy = std::max(0, y + min_dy); sy <= std::min(height - 1, y + max_dy); ++sy)
        {
            changed[sy] = 1;
        }
    }
    for (int y = 0; y < height; ++y)
    {
        if (changed[y])
        {
            findBlackRange(img, y, last_mask, first_black, last_black);
        }
    }
}

// Returns false if the pattern has no pixels to replace.
bool parseHitMissPattern(
    char const* const pattern, int const pattern_width, int const pattern_height,
    std::vector<QPoint>& hits, std::vector<QPoint>& misses,
    std::vector<QPoint>& white_to_black, std::vector<QPoint>& black_to_white)
{
    // It's better to have the origin at one of the replacement positions.
    // Otherwise we may miss a partially outside-of-image match because
    // the origin point was outside of the image as well.
    int const pattern_len = pattern_width * pattern_height;
    char const* const minus_pos = (char const*)memchr(pattern, '-', pattern_len);
    char const* const plus_pos = (char const*)memchr(pattern, '+', pattern_len);
    char const* origin_pos;
    if (minus_pos && plus_pos)
    {
        origin_pos = std::min(minus_pos, plus_pos);
    }
    else if (minus_pos)
    {
        origin_pos = minus_pos;
    }
    else if (plus_pos)
    {
        origin_pos = plus_pos;
    }
    else
    {
        // No replacements requested - nothing to do.
        return false;
    }

    QPoint const origin(
        (origin_pos - pattern) % pattern_width,
        (origin_pos - pattern) / pattern_width
    );

    char const* p = pattern;
    for (int y = 0; y < pattern_height; ++y)
    {
        for (int x = 0; x < pattern_width; ++x, ++p)
        {
            switch (*p)
            {
            case '-':
                black_to_white.push_back(QPoint(x, y) - origin);
            // fall through
            case 'X':
                hits.push_back(QPoint(x, y) - origin);
                break;
            case '+':
                white_to_black.push_back(QPoint(x, y) - origin);
            // fall through
            case ' ':
                misses.push_back(QPoint(x, y) - origin);
                break;
            case '?':
                break;
            default:
                throw std::invalid_argument(
                    "hitMissReplace: invalid character in pattern"
                );
            }
        }
    }

    return true;
}

void hitMissReplaceGeneral(
    BinaryImage& img, BWColor const src_surroundings,
    std::vector<QPoint> const& hits, std::vector<QPoint> const& misses,
    std::vector<QPoint> const& white_to_black,
    std::vector<QPoint> const& black_to_white)
{
    BinaryImage const matches(hitMissMatch(img, src_surroundings, hits, misses));
    QRect const rect(img.rect());

    BOOST_FOREACH (QPoint const& offset, white_to_black)
    {
        QRect src_rect(rect);
        QRect dst_rect(rect.translated(offset));
        adjustToFit(rect, dst_rect, src_rect);

        rasterOp<RopOr<RopSrc, RopDst> >(
            img, dst_rect, matches, src_rect.topLeft()
        );
    }

    BOOST_FOREACH (QPoint const& offset, black_to_white)
    {
        QRect src_rect(rect);
        QRect dst_rect(rect.translated(offset));
        adjustToFit(rect, dst_rect, src_rect);

        rasterOp<RopSubtract<RopDst, RopSrc> >(
            img, dst_rect, matches, src_rect.topLeft()
        );
    }
}

} // anonymous namespace

void hitMissReplaceInPlace(
    BinaryImage& img,
    BWColor const src_surroundings,
    char const* const pattern,
    int const pattern_width,
    int const pattern_height)
{
    std::vector<QPoint> hits;
    std::vector<QPoint> misses;
    std::vector<QPoint> white_to_black;
    std::vector<QPoint> black_to_white;
    if (!parseHitMissPattern(
                pattern, pattern_width, pattern_height,
                hits, misses, white_to_black, black_to_white))
    {
        return;
    }

    if (src_surroundings == WHITE && !hits.empty())
    {
        std::vector<int> first_black;
        std::vector<int> last_black;
        findBlackRanges(img, first_black, last_black);
        hitMissReplaceOnWhite(
            img, hits, misses, white_to_black, black_to_white, first_black, last_black
        );
        return;
    }

    hitMissReplaceGeneral(img, src_surroundings, hits, misses, white_to_black, black_to_white);
}

void hitMissReplaceInPlace(
    BinaryImage& img,
    BWColor const src_surroundings,
    std::vector<Grid<char> > const& patterns)
{
    // Each pattern updates the ranges of its changed rows, so the set reads each white row only once.
    std::vector<int> first_black;
    std::vector<int> last_black;
    bool ranges_valid = false;

    for (Grid<char> const& pattern : patterns)
    {
        if (pattern.stride() != pattern.width())
        {
            throw std::invalid_argument(
                "hitMissReplaceInPlace: patterns with extended stride are not supported"
            );
        }

        std::vector<QPoint> hits;
        std::vector<QPoint> misses;
        std::vector<QPoint> white_to_black;
        std::vector<QPoint> black_to_white;
        if (!parseHitMissPattern(
                    pattern.data(), pattern.width(), pattern.height(),
                    hits, misses, white_to_black, black_to_white))
        {
            continue;
        }

        if (src_surroundings == WHITE && !hits.empty())
        {
            if (!ranges_valid)
            {
                findBlackRanges(img, first_black, last_black);
                ranges_valid = true;
            }
            hitMissReplaceOnWhite(
                img, hits, misses, white_to_black, black_to_white, first_black, last_black
            );
        }
        else
        {
            hitMissReplaceGeneral(
                img, src_surroundings, hits, misses, white_to_black, black_to_white
            );
            ranges_valid = false;
        }
    }
}

} // namespace imageproc
