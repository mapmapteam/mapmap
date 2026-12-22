/*
 * WheelNavigation.cpp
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

#include "WheelNavigation.h"

#include <QGuiApplication>
#include <QString>

namespace mmp {

bool WheelNavigation::zooms(Qt::KeyboardModifiers modifiers)
{
  // On macOS, Qt reports the Command key as ControlModifier and the physical
  // Control key as MetaModifier: accept both, so Cmd+scroll and Ctrl+scroll
  // both zoom. Elsewhere MetaModifier is the Windows/Super key, which the
  // window manager usually keeps for itself.
#ifdef Q_OS_MAC
  return modifiers & (Qt::ControlModifier | Qt::MetaModifier);
#else
  return modifiers & Qt::ControlModifier;
#endif
}

bool WheelNavigation::systemGivesPixels()
{
  const QString platform = QGuiApplication::platformName();
  return platform == QLatin1String("cocoa") || platform.startsWith(QLatin1String("wayland"));
}

bool WheelNavigation::_isTouchpad(const QPoint& angleDelta, const QPoint& pixelDelta, quint64 timestamp)
{
  if (_device != Device::Automatic)
    return _device == Device::Touchpad;
  if (_givesPixels)
    return !pixelDelta.isNull();

  // A wheel turns by whole notches, up and down. Some events of a touchpad look the same: they
  // are known by those just before.
  const bool partOfNotch = angleDelta.x() != 0 || angleDelta.y() % ANGLE_UNITS_PER_NOTCH != 0;
  const bool goesOn = _lastTouchpadTime && timestamp - *_lastTouchpadTime < TOUCHPAD_HOLD_MS;
  if (partOfNotch || goesOn)
    _lastTouchpadTime = timestamp;
  return partOfNotch || goesOn;
}

WheelAction WheelNavigation::handle(const QPoint& angleDelta, const QPoint& pixelDelta,
                                    Qt::KeyboardModifiers modifiers, quint64 timestamp)
{
  WheelAction action;
  // The end of a gesture, which moves nothing.
  if (angleDelta.isNull() && pixelDelta.isNull())
    return action;

  const bool touchpad = _isTouchpad(angleDelta, pixelDelta, timestamp);
  if (zooms(modifiers) || !touchpad)
  {
    // Some systems turn the wheel sideways when Shift or Alt is held too.
    _zoomRemainder += (angleDelta.y() != 0 ? angleDelta.y() : angleDelta.x());
    action.zoomSteps = _zoomRemainder / ANGLE_UNITS_PER_NOTCH;
    _zoomRemainder -= action.zoomSteps * ANGLE_UNITS_PER_NOTCH;
    _scrollRemainder = QPoint();
    return action;
  }
  _zoomRemainder = 0;

  QPoint move;
  if (_givesPixels && !pixelDelta.isNull())
  {
    // The view follows the fingers.
    move = pixelDelta;
    _scrollRemainder = QPoint();
  }
  else
  {
    _scrollRemainder += angleDelta * SCROLL_STEP;
    // Towards zero, as for the zoom (dividing a QPoint rounds).
    move = QPoint(_scrollRemainder.x() / ANGLE_UNITS_PER_NOTCH, _scrollRemainder.y() / ANGLE_UNITS_PER_NOTCH);
    _scrollRemainder -= move * ANGLE_UNITS_PER_NOTCH;
  }

  // The scroll bars go the other way than what they show.
  action.scroll = -move;
  return action;
}

}
