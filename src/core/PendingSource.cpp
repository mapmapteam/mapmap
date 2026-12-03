/*
 * PendingSource.cpp
 *
 * (c) 2026 MapMap contributors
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

#include "PendingSource.h"

#include <QPainter>
#include <QPixmap>

namespace mmp {

namespace {

/// Keys that may give the size of the source's image.
const char* const WIDTH_KEY = "width";
const char* const HEIGHT_KEY = "height";

/// Largest side of the "missing" image, in pixels, whatever the file says.
const int MAX_SIDE = 4096;

/// Colours of the "missing" image: dark stripes and a magenta, unusual in a projection.
const QColor BACKGROUND_COLOR(40, 40, 40);
const QColor STRIPE_COLOR(200, 0, 200);

/// Width of a stripe, and of the gap between two stripes, as a fraction of the shorter side.
const double STRIPE_FRACTION = 0.05;

/// Height of the text, as a fraction of the shorter side.
const double TEXT_FRACTION = 0.06;

/// Returns the side read at key, within 1 and MAX_SIDE, or fallback when there is none.
int sideOf(const QJsonObject& saved, const char* key, int fallback)
{
  const int side = saved.value(QLatin1String(key)).toInt(0);
  return side > 0 ? qMin(side, MAX_SIDE) : fallback;
}

} // namespace

PendingSource::PendingSource(const QJsonObject& saved, uid id)
  : Texture(id),
    _typeName(ProjectTypes::typeOf(saved)),
    _saved(saved)
{
  _drawMissingImage(sideOf(saved, WIDTH_KEY, DEFAULT_WIDTH), sideOf(saved, HEIGHT_KEY, DEFAULT_HEIGHT));
}

void PendingSource::read(const QJsonObject& obj)
{
  _saved = obj;
  Texture::read(obj);
}

void PendingSource::write(QJsonObject& obj)
{
  // What this version writes for the settings of every source, kept only where the file
  // had the key or the value was changed: the rest is written as it was read.
  QJsonObject current;
  Texture::write(current);

  obj = _saved;
  for (SettingNode* node : settings()->children())
  {
    if (node->kind() != SettingNode::SettingKind)
      continue;
    const Setting* setting = static_cast<const Setting*>(node);
    const QString key = setting->id();
    if (!setting->info().isStored() || !current.contains(key))
      continue;
    if (_saved.contains(key) || setting->value() != setting->info().defaultValue())
      obj[key] = current.value(key);
  }
  obj.remove(ProjectLabels::CLASS_NAME);
  obj[ProjectLabels::TYPE] = _typeName;

  // Its effects as they are now: they can be added and removed.
  if (current.contains(ProjectLabels::EFFECTS))
    obj[ProjectLabels::EFFECTS] = current.value(ProjectLabels::EFFECTS);
  else
    obj.remove(ProjectLabels::EFFECTS);
}

const uchar* PendingSource::getBits()
{
  bitsChanged = false;
  return _image.constBits();
}

QIcon PendingSource::getIcon() const
{
  return QIcon(QPixmap::fromImage(_image.scaled(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE,
                                                Qt::KeepAspectRatioByExpanding)));
}

void PendingSource::_drawMissingImage(int width, int height)
{
  QImage image(width, height, QImage::Format_RGBA8888);
  image.fill(BACKGROUND_COLOR);

  QPainter painter(&image);
  painter.setRenderHint(QPainter::Antialiasing);
  const double shorter = qMin(width, height);
  const double stripe = qMax(1.0, shorter * STRIPE_FRACTION);
  painter.setPen(QPen(STRIPE_COLOR, stripe));
  // Diagonal stripes, from the bottom left to the top right, over the whole image.
  for (double offset = -height; offset < width; offset += 2 * stripe)
    painter.drawLine(QPointF(offset, height), QPointF(offset + height, 0));

  // The type, on a band across the middle.
  QFont font = painter.font();
  font.setPixelSize(qMax(1, int(shorter * TEXT_FRACTION)));
  painter.setFont(font);
  const QString text = tr("Missing: %1").arg(_typeName);
  const QRectF band(0, (height - 2 * font.pixelSize()) / 2.0, width, 2 * font.pixelSize());
  painter.fillRect(band, BACKGROUND_COLOR);
  painter.setPen(Qt::white);
  painter.drawText(band, Qt::AlignCenter, text);
  painter.end();

  _image = image;
  bitsChanged = true;
}

} // namespace mmp
