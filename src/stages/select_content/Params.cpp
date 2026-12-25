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

#include "Params.h"
#include "XmlMarshaller.h"
#include "XmlUnmarshaller.h"
#include "imageproc/AbstractImageTransform.h"
#include <QDomDocument>
#include <QDomElement>
#include <QPolygonF>
#include <QRectF>

namespace select_content
{

Params::Params(
    ContentBox const& content_box, QSizeF const& content_size_px,
    Dependencies const& deps, AutoManualMode const mode)
    : m_contentBox(content_box),
      m_contentSizePx(content_size_px),
      m_deps(deps),
      m_mode(mode),
      m_wholePage(false)
{
}

Params::Params(Dependencies const& deps)
    : m_deps(deps),
      m_mode(MODE_AUTO),
      m_wholePage(false)
{
}

Params::Params(QDomElement const& filter_el)
    : m_contentBox(filter_el.namedItem("content-box").toElement())
    ,    m_contentSizePx(
          XmlUnmarshaller::sizeF(
              filter_el.namedItem("content-size-px").toElement()
          )
      )
    ,    m_deps(filter_el.namedItem("dependencies").toElement())
    ,    m_mode(filter_el.attribute("mode") == "manual" ? MODE_MANUAL : MODE_AUTO)
    ,    m_wholePage(m_mode == MODE_MANUAL && filter_el.attribute("whole-page") == "true")
{
}

Params::~Params()
{
}

void
Params::setWholePage(imageproc::AbstractImageTransform const& transform, Dependencies const& deps)
{
    QRectF const page_rect(transform.transformedCropArea().boundingRect());
    m_contentBox = ContentBox(transform, page_rect);
    m_contentSizePx = page_rect.size();
    m_deps = deps;
    m_mode = MODE_MANUAL;
    m_wholePage = true;
}

void
Params::requestWholePage()
{
    m_deps = Dependencies();
    m_mode = MODE_MANUAL;
    m_wholePage = true;
}

QDomElement
Params::toXml(QDomDocument& doc, QString const& name) const
{
    XmlMarshaller marshaller(doc);

    QDomElement el(doc.createElement(name));
    el.setAttribute("mode", m_mode == MODE_AUTO ? "auto" : "manual");
    if (m_wholePage)
    {
        // An older version ignores this attribute and opens the box as a manual box.
        el.setAttribute("whole-page", "true");
    }
    el.appendChild(m_contentBox.toXml(doc, "content-box"));
    el.appendChild(marshaller.sizeF(m_contentSizePx, "content-size-px"));
    el.appendChild(m_deps.toXml(doc, "dependencies"));
    return el;
}

} // namespace content_rect
