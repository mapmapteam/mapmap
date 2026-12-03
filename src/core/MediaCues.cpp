/*
 * MediaCues.cpp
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

#include "MediaCues.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QtGlobal>

#include "ProjectLabels.h"

namespace mmp {

namespace {

/// The colours of the cues that have none of their own, from cue 1 to cue 8.
const QColor DEFAULT_COLORS[MediaCues::CUE_COUNT] = {
  QColor(0xe5, 0x39, 0x35), // red
  QColor(0xfb, 0x8c, 0x00), // orange
  QColor(0xfd, 0xd8, 0x35), // yellow
  QColor(0x43, 0xa0, 0x47), // green
  QColor(0x00, 0xac, 0xc1), // cyan
  QColor(0x1e, 0x88, 0xe5), // blue
  QColor(0x8e, 0x24, 0xaa), // violet
  QColor(0xd8, 0x1b, 0x60), // pink
};

/// The keys of a cue that this version reads.
const char* const CUE_KEYS[] = { ProjectLabels::NUMBER, ProjectLabels::TIME, ProjectLabels::NAME,
                                 ProjectLabels::COLOR };

/// The keys of an entry of "media" that this version reads.
const char* const MEDIA_KEYS[] = { ProjectLabels::URI, ProjectLabels::CUES };

/// Returns the keys of object that are not among known.
template <size_t N>
QJsonObject unknownKeysOf(const QJsonObject& object, const char* const (&known)[N])
{
  QJsonObject unknown;
  for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
    bool isKnown = false;
    for (const char* key : known)
      isKnown |= it.key() == QLatin1String(key);
    if (!isKnown)
      unknown.insert(it.key(), it.value());
  }
  return unknown;
}

/// Returns true for a time a cue can have.
bool isValidTime(double time)
{
  return qIsFinite(time) && time >= 0.0;
}

} // namespace

MediaCues::MediaCues(QObject* parent)
  : QObject(parent)
{
}

bool MediaCues::isValidNumber(int number)
{
  return number >= 1 && number <= CUE_COUNT;
}

QColor MediaCues::defaultColor(int number)
{
  return isValidNumber(number) ? DEFAULT_COLORS[number - 1] : QColor(Qt::white);
}

QString MediaCues::displayName(const Cue& cue, int number)
{
  return cue.name.isEmpty() ? tr("Cue %1").arg(number) : cue.name;
}

QString MediaCues::fileKey(const QString& uri)
{
  if (uri.isEmpty())
    return QString();
  return QDir::cleanPath(QFileInfo(uri).absoluteFilePath());
}

bool MediaCues::hasCue(const QString& uri, int number) const
{
  return _media.value(fileKey(uri)).cues.contains(number);
}

Cue MediaCues::cue(const QString& uri, int number) const
{
  return _media.value(fileKey(uri)).cues.value(number);
}

bool MediaCues::setCue(const QString& uri, int number, const Cue& cue)
{
  const QString key = fileKey(uri);
  if (key.isEmpty() || !isValidNumber(number) || !isValidTime(cue.time))
    return false;
  _media[key].cues.insert(number, cue);
  emit changed(key);
  return true;
}

bool MediaCues::placeCue(const QString& uri, int number, double time)
{
  Cue placed = this->cue(uri, number);
  placed.time = time;
  if (!setCue(uri, number, placed))
    return false;
  emit this->placed(fileKey(uri), number);
  return true;
}

bool MediaCues::setName(const QString& uri, int number, const QString& name)
{
  if (!hasCue(uri, number))
    return false;
  Cue renamed = cue(uri, number);
  if (renamed.name == name)
    return true;
  renamed.name = name;
  return setCue(uri, number, renamed);
}

bool MediaCues::setColor(const QString& uri, int number, const QColor& color)
{
  if (!hasCue(uri, number) || !color.isValid())
    return false;
  Cue coloured = cue(uri, number);
  if (coloured.color == color)
    return true;
  coloured.color = color;
  return setCue(uri, number, coloured);
}

bool MediaCues::clearCue(const QString& uri, int number)
{
  const QString key = fileKey(uri);
  auto media = _media.find(key);
  if (media == _media.end() || !media->cues.remove(number))
    return false;
  _dropIfEmpty(key);
  emit changed(key);
  return true;
}

void MediaCues::noteJump(const QString& uri, int number)
{
  emit jumped(fileKey(uri), number);
}

QStringList MediaCues::files() const
{
  QStringList withCues;
  for (auto it = _media.constBegin(); it != _media.constEnd(); ++it) {
    if (!it->cues.isEmpty())
      withCues << it.key();
  }
  return withCues;
}

bool MediaCues::isEmpty() const
{
  return files().isEmpty();
}

void MediaCues::clear()
{
  const QStringList cleared = _media.keys();
  _media.clear();
  for (const QString& key : cleared)
    emit changed(key);
}

QJsonArray MediaCues::toJson(std::function<QString(const QString&, bool)> pathForFile) const
{
  QJsonArray entries;
  for (auto it = _media.constBegin(); it != _media.constEnd(); ++it) {
    if (it->cues.isEmpty())
      continue;
    QJsonArray cues;
    for (auto cue = it->cues.constBegin(); cue != it->cues.constEnd(); ++cue) {
      QJsonObject written = cue->unknownKeys;
      written[ProjectLabels::NUMBER] = cue.key();
      written[ProjectLabels::TIME] = cue->time;
      if (!cue->name.isEmpty())
        written[ProjectLabels::NAME] = cue->name;
      if (cue->color.isValid())
        written[ProjectLabels::COLOR] = cue->color.name(cue->color.alpha() == 255 ? QColor::HexRgb
                                                                                 : QColor::HexArgb);
      cues.append(written);
    }
    QJsonObject entry = it->unknownKeys;
    entry[ProjectLabels::URI] = pathForFile ? pathForFile(it.key(), it->relativePath) : it.key();
    entry[ProjectLabels::CUES] = cues;
    entries.append(entry);
  }
  return entries;
}

void MediaCues::fromJson(const QJsonArray& media, std::function<QString(const QString&)> fileForPath,
                         QStringList* skipped)
{
  clear();
  for (qsizetype i = 0; i < media.size(); ++i) {
    const QString entryName = QStringLiteral("media[%1]").arg(i);
    const QJsonObject entry = media.at(i).toObject();
    const QString path = entry.value(ProjectLabels::URI).toString();
    if (path.isEmpty()) {
      if (skipped)
        *skipped << entryName;
      continue;
    }
    const QString key = fileKey(fileForPath ? fileForPath(path) : path);
    Media& read = _media[key];
    read.unknownKeys = unknownKeysOf(entry, MEDIA_KEYS);
    read.relativePath = QDir::isRelativePath(path);

    const QJsonArray cues = entry.value(ProjectLabels::CUES).toArray();
    for (qsizetype j = 0; j < cues.size(); ++j) {
      const QString cueName = QStringLiteral("%1.cues[%2]").arg(entryName).arg(j);
      const QJsonObject object = cues.at(j).toObject();
      const QJsonValue numberValue = object.value(ProjectLabels::NUMBER);
      const QJsonValue timeValue = object.value(ProjectLabels::TIME);
      const int number = numberValue.toInt(0);
      const double time = timeValue.toDouble(-1.0);
      if (!numberValue.isDouble() || !isValidNumber(number) || read.cues.contains(number)
          || !timeValue.isDouble() || !isValidTime(time)) {
        if (skipped)
          *skipped << cueName;
        continue;
      }
      Cue cue;
      cue.time = time;
      cue.name = object.value(ProjectLabels::NAME).toString();
      const QColor color(object.value(ProjectLabels::COLOR).toString());
      if (color.isValid())
        cue.color = color;
      cue.unknownKeys = unknownKeysOf(object, CUE_KEYS);
      read.cues.insert(number, cue);
    }
    _dropIfEmpty(key);
  }
  for (const QString& key : _media.keys())
    emit changed(key);
}

void MediaCues::_dropIfEmpty(const QString& key)
{
  auto media = _media.find(key);
  if (media != _media.end() && media->cues.isEmpty())
    _media.erase(media);
}

} // namespace mmp
