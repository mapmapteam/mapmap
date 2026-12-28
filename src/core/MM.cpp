/*
 * MM.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2014 Vasilis Liaskovitis
 * (c) 2015-2018 Dame Diongue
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

#include "MM.h"

namespace mmp {

const QString MM::APPLICATION_NAME = "MapMap";
// Single source of truth is MAPMAP_VERSION in mapmap.pro, injected via DEFINES.
// The literal fallback keeps direct compiles working and must match the .pro.
#ifdef MAPMAP_VERSION_STRING
const QString MM::VERSION = MAPMAP_VERSION_STRING;
#else
const QString MM::VERSION = "1.0.0-beta.2";
#endif
const QString MM::COPYRIGHT_OWNERS = "Alexandre Quessy, Sofian Audry, Dame Diongue, Mike Latona, Vasilis Liaskovitis";
const QString MM::ORGANIZATION_NAME = "MapMap";
const QString MM::ORGANIZATION_DOMAIN = "artpluscode.com";
const QString MM::WEBSITE_URL = "https://mapmapteam.github.io";
// Commercial services landing page operated by Art Plus Code, the company that
// sponsors MapMap. This is the high-intent lead-generation entry point for paid
// work (installations, custom development, integration, training, support).
const QString MM::SERVICES_URL = "https://www.artpluscode.com/en/services/video-mapping-projection/";
// Primary, consolidated destination for project donations. GitHub Sponsors is
// the simplest path for the typical donor (already on GitHub); the project's
// Open Collective (opencollective.com/mapmap) remains for organisations that
// need a receipt.
const QString MM::DONATE_URL = "https://github.com/sponsors/mapmapteam";
const QString MM::FILE_EXTENSION = "mmp";
const QString MM::VIDEO_FILES_FILTER = "*.mov *.mp4 *.avi *.ogg *.ogv *.mpeg *.mpeg1 *.mpeg4 *.mpg *.mpg2 *.mp2 *.mjpq *.mjp *.wmv *.webm *sock";
const QString MM::IMAGE_FILES_FILTER = "*.jpg *.jpeg *.gif *.png *.tiff *.tif *.bmp";
const QString MM::NAMESPACE_PREFIX = QString("%1::").arg(TOSTRING(MM_NAMESPACE));
const QString MM::SUPPORTED_LANGUAGES = "ar, de, en, es, fr, hi, pt, ru, zh_CN, zh_TW";
// x.y.z with an optional -prerelease / +build suffix (e.g. 1.0.0-alpha.1), so
// projects saved by pre-release builds remain loadable. Anchored to reject junk.
const QString MM::SUPPORTED_FILE_VERSIONS = "^\\d+\\.\\d+\\.\\d+([-+][0-9A-Za-z.-]+)?$"; // regex

const QColor MM::WHITE("#f6f5f5");
const QColor MM::BLUE_GRAY("#323541");
const QColor MM::DARK_GRAY("#272a36");
const QColor MM::MID_GRAY("#4c4f5b");
const QColor MM::DARK_BLUE("#0C0927");
const QColor MM::LEARNED_KEYS_OFF_COLOR("#F0A030");
const QColor MM::LEARN_COLOR("#3DAEE9");
const QColor MM::PERFORMANCE_COLOR("#B00020");
const QColor MM::SOUND_MUTED_COLOR(MM::MID_GRAY);
const QColor MM::LIGHT_RED("#69020B");
const QColor MM::DARK_RED("#380b19");

const QColor MM::CROSSHAIR_STROKE(QColor(0, 0, 0, 63));
const QColor MM::CONTROL_COLOR(WHITE);
const QColor MM::CONTROL_COLOR_NON_SELECTED(QColor(CONTROL_COLOR.red(), CONTROL_COLOR.green(), CONTROL_COLOR.blue(), 63));
const QColor MM::CONTENT_OUTLINE_COLOR(MID_GRAY);
const QColor MM::CONTENT_LABEL_COLOR(QColor(WHITE.red(), WHITE.green(), WHITE.blue(), 160));
const QColor MM::FOUND_OUTLINE_COLOR(WHITE);
const QColor MM::GUIDE_OUTLINE_COLOR("#FFD84D");
const QColor MM::OUTLINE_SHADOW_COLOR(QColor(0, 2, 14, 200));
const QColor MM::CONTROL_LOCKED_COLOR(LIGHT_RED);
//const QBrush MM::VERTEX_LOCKED_BACKGROUND(QColor(CONTROL_LOCKED_COLOR.red(), CONTROL_LOCKED_COLOR.green(), CONTROL_LOCKED_COLOR.blue(), 63));
const QBrush MM::VERTEX_BACKGROUND(QColor(CROSSHAIR_STROKE.red(), CROSSHAIR_STROKE.green(), CROSSHAIR_STROKE.blue(), 63));
const QBrush MM::VERTEX_SELECTED_BACKGROUND(QColor(CONTROL_COLOR.red(), CONTROL_COLOR.green(), CONTROL_COLOR.blue(), 192));
const QBrush MM::VERTEX_HOVERED_BACKGROUND(QColor(CONTROL_COLOR.red(), CONTROL_COLOR.green(), CONTROL_COLOR.blue(), 96));
const QBrush MM::VERTEX_LOCKED_BACKGROUND(CONTROL_LOCKED_COLOR);

const qreal MM::SHAPE_STROKE_WIDTH = 1.5;
const qreal MM::SHAPE_INNER_STROKE_WIDTH = 0.5;
const QPen MM::SHAPE_STROKE(QBrush(CONTROL_COLOR), SHAPE_STROKE_WIDTH);
const QPen MM::SHAPE_INNER_STROKE(QBrush(CONTROL_COLOR), SHAPE_INNER_STROKE_WIDTH);

const qreal MM::VERTEX_STICK_RADIUS = 20;
const qreal MM::VERTEX_SELECT_RADIUS = 12;
const qreal MM::VERTEX_LINKED_DOT_SCALE = 0.55;
const qreal MM::VERTEX_HOVERED_SCALE = 1.25;
const qreal MM::VERTEX_LOCKED_RADIUS = 6;
const qreal MM::VERTEX_SELECT_STROKE_WIDTH = 1.5;

// As big as the handles of the vertices, and far enough not to touch them.
const qreal MM::HANDLE_DISTANCE = 34;
const qreal MM::HANDLE_RADIUS = VERTEX_SELECT_RADIUS;
const qreal MM::HANDLE_GLYPH_STROKE_WIDTH = 1.5;
const QColor MM::HANDLE_GLYPH_COLOR(DARK_GRAY);

// Time.
const qreal MM::DEFAULT_FRAMES_PER_SECOND = 29.97;
const qreal MM::MIN_FRAMES_PER_SECOND = 1;
const qreal MM::MAX_FRAMES_PER_SECOND = 240;

// Zoom.
const qreal MM::ZOOM_FACTOR = 1.4f;
const qreal MM::ZOOM_MIN    = 0.1f;
const qreal MM::ZOOM_MAX    = 5.0f;

// Default values
const QString MM::DEFAULT_LANGUAGE = "en";
const QString MM::SMOOTH_EDGES_UP_TO_LIMIT = "up_to_limit";
const QString MM::SMOOTH_EDGES_ALWAYS = "always";
const QString MM::SMOOTH_EDGES_NEVER = "never";
const QString MM::DEFAULT_EDGE_SMOOTHING = MM::SMOOTH_EDGES_UP_TO_LIMIT;

}
