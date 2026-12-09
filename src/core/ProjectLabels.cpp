/*
 * ProjectLabels.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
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

#include "ProjectLabels.h"

#include <QStringList>

namespace mmp {

const char* ProjectLabels::FORMAT_VERSION = "1.0.0-beta.2";
const char* ProjectLabels::FIRST_PROJECT_RELATIVE_FORMAT = "1.0.0-beta.2";
const char* ProjectLabels::VERSION     = "version";
const char* ProjectLabels::URI = "uri";
const char* ProjectLabels::PLAYING = "playing";
const char* ProjectLabels::TYPE        = "type";
const char* ProjectLabels::CLASS_NAME  = "className";
const char* ProjectLabels::SOURCES     = "sources";
const char* ProjectLabels::LAYERS      = "layers";
const char* ProjectLabels::GROUPS      = "groups";
const char* ProjectLabels::OUTPUT_RESOLUTION = "output_resolution";
const char* ProjectLabels::FORMER_OUTPUT_RESOLUTION = "outputResolution";
const char* ProjectLabels::LINKS       = "links";
const char* ProjectLabels::MEDIA       = "media";
const char* ProjectLabels::PERFORMANCE = "performance";
const char* ProjectLabels::VOLUME      = "volume";
const char* ProjectLabels::MUTED       = "muted";
const char* ProjectLabels::OUTPUT_OPACITY = "output_opacity";
const char* ProjectLabels::OUTPUT_HIDDEN  = "output_hidden";
const char* ProjectLabels::LEVELS_LINKED  = "levels_linked";
const char* ProjectLabels::CUES        = "cues";
const char* ProjectLabels::NUMBER      = "number";
const char* ProjectLabels::TIME        = "time";
const char* ProjectLabels::COLOR       = "color";
const char* ProjectLabels::EFFECTS     = "effects";
const char* ProjectLabels::EFFECT      = "effect";
const char* ProjectLabels::EFFECT_ENABLED = "enabled";
const char* ProjectLabels::EFFECT_MIX = "mix";
const char* ProjectLabels::WIDTH       = "width";
const char* ProjectLabels::HEIGHT      = "height";
const char* ProjectLabels::ID          = "id";
const char* ProjectLabels::NAME        = "name";
const char* ProjectLabels::SOURCE      = "source";
const char* ProjectLabels::DESTINATION = "destination";

const char* ProjectLabels::GROUP_ID             = "group_id";
const char* ProjectLabels::BLEND                = "blend";
const char* ProjectLabels::VISIBLE              = "visible";
const char* ProjectLabels::SOLO                 = "solo";
const char* ProjectLabels::LOCKED               = "locked";
const char* ProjectLabels::DEPTH                = "depth";
const char* ProjectLabels::COLLAPSED            = "collapsed";
const char* ProjectLabels::SOURCE_ID            = "source_id";
const char* ProjectLabels::FORMER_SOURCE_ID     = "sourceId";
const char* ProjectLabels::N_COLUMNS            = "n_columns";
const char* ProjectLabels::FORMER_N_COLUMNS     = "nColumns";
const char* ProjectLabels::N_ROWS               = "n_rows";
const char* ProjectLabels::FORMER_N_ROWS        = "nRows";
const char* ProjectLabels::SERVER_UUID          = "server_uuid";
const char* ProjectLabels::FORMER_SERVER_UUID   = "serverUUID";
const char* ProjectLabels::SERVER_NAME          = "server_name";
const char* ProjectLabels::FORMER_SERVER_NAME   = "serverName";
const char* ProjectLabels::APP_NAME             = "app_name";
const char* ProjectLabels::FORMER_APP_NAME      = "appName";
const char* ProjectLabels::RESPECT_ALPHA        = "respect_alpha";
const char* ProjectLabels::FORMER_RESPECT_ALPHA = "respectAlpha";

namespace {

/// Compares two parts of a version: numbers as numbers, below any text; texts as texts.
int compareVersionParts(const QString& a, const QString& b)
{
  bool aIsNumber = false;
  bool bIsNumber = false;
  const qulonglong aNumber = a.toULongLong(&aIsNumber);
  const qulonglong bNumber = b.toULongLong(&bIsNumber);
  if (aIsNumber && bIsNumber)
    return aNumber < bNumber ? -1 : (aNumber > bNumber ? 1 : 0);
  if (aIsNumber != bIsNumber)
    return aIsNumber ? -1 : 1;
  return QString::compare(a, b);
}

}

int ProjectLabels::compareFormatVersions(const QString& a, const QString& b)
{
  // "1.0.0-beta.2": the release before the first "-", its pre-release after it.
  const QString aRelease = a.section(QLatin1Char('-'), 0, 0);
  const QString bRelease = b.section(QLatin1Char('-'), 0, 0);
  const QStringList aNumbers = aRelease.split(QLatin1Char('.'));
  const QStringList bNumbers = bRelease.split(QLatin1Char('.'));
  for (int i = 0; i < qMax(aNumbers.size(), bNumbers.size()); i++)
  {
    const int order = compareVersionParts(aNumbers.value(i, QStringLiteral("0")),
                                          bNumbers.value(i, QStringLiteral("0")));
    if (order != 0)
      return order;
  }

  // A pre-release comes before its release.
  const QString aPre = a.section(QLatin1Char('-'), 1);
  const QString bPre = b.section(QLatin1Char('-'), 1);
  if (aPre.isEmpty() || bPre.isEmpty())
    return aPre.isEmpty() == bPre.isEmpty() ? 0 : (aPre.isEmpty() ? 1 : -1);
  const QStringList aParts = aPre.split(QLatin1Char('.'));
  const QStringList bParts = bPre.split(QLatin1Char('.'));
  for (int i = 0; i < qMin(aParts.size(), bParts.size()); i++)
  {
    const int order = compareVersionParts(aParts.at(i), bParts.at(i));
    if (order != 0)
      return order;
  }
  // More parts come after fewer: "beta.2.1" after "beta.2".
  return aParts.size() < bParts.size() ? -1 : (aParts.size() > bParts.size() ? 1 : 0);
}

bool ProjectLabels::isProjectKey(const QString& key)
{
  for (const char* known : { VERSION, OUTPUT_RESOLUTION, FORMER_OUTPUT_RESOLUTION, SOURCES, LAYERS, GROUPS,
                             LINKS, MEDIA, PERFORMANCE, VOLUME, MUTED, OUTPUT_OPACITY, OUTPUT_HIDDEN,
                             LEVELS_LINKED })
  {
    if (key == QLatin1String(known))
      return true;
  }
  return false;
}

}
