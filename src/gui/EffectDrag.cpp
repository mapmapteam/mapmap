/*
 * EffectDrag.cpp
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "EffectDrag.h"

#include <QDataStream>
#include <QIODevice>

namespace mmp {

const QString EffectDrag::MIME_TYPE = QStringLiteral("application/x-mapmap-effect");

QMimeData* EffectDrag::toMimeData() const
{
  QByteArray bytes;
  QDataStream stream(&bytes, QIODevice::WriteOnly);
  stream << qint32(element) << qint32(elementId) << qint32(effectId);
  QMimeData* data = new QMimeData;
  data->setData(MIME_TYPE, bytes);
  return data;
}

bool EffectDrag::fromMimeData(const QMimeData* data, EffectDrag* drag)
{
  if (!data || !data->hasFormat(MIME_TYPE))
    return false;
  QByteArray bytes = data->data(MIME_TYPE);
  QDataStream stream(&bytes, QIODevice::ReadOnly);
  qint32 element, elementId, effectId;
  stream >> element >> elementId >> effectId;
  if (stream.status() != QDataStream::Ok
      || (element != LinkTarget::SourceElement && element != LinkTarget::LayerElement
          && element != LinkTarget::GroupElement)
      || elementId == NULL_UID || effectId == NULL_UID)
    return false;
  drag->element = LinkTarget::ElementKind(element);
  drag->elementId = elementId;
  drag->effectId = effectId;
  return true;
}

}
