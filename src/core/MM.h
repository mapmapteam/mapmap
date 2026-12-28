/*
 * MM.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2014-2026 Alexandre Quessy
 * (c) 2015-2019 Dame Diongue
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

#ifndef MM_H_
#define MM_H_

#include <QtGlobal>
#include <QColor>
#include <QPen>
#include <QBrush>

#ifndef MM_NAMESPACE
#define MM_NAMESPACE mmp
#endif
#define MM_PREPEND_NAMESPACE(name) MM_NAMESPACE::name
#define MM_USE_NAMESPACE using namespace MM_NAMESPACE;
#define MM_BEGIN_NAMESPACE namespace MM_NAMESPACE {
#define MM_END_NAMESPACE }
#define MM_FORWARD_DECLARE_CLASS(name) \
  MM_BEGIN_NAMESPACE class name; MM_END_NAMESPACE \
  using MM_PREPEND_NAMESPACE(name);

#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)

namespace mmp {

/**
 * This class is a placeholder for predefined static variables that can be used
 * accross the software.
 */
class MM
{
public:
  // General.
  static const QString APPLICATION_NAME;
  static const QString VERSION;
  static const QString COPYRIGHT_OWNERS;
  static const QString ORGANIZATION_NAME;
  static const QString ORGANIZATION_DOMAIN;
  static const QString WEBSITE_URL;
  static const QString SERVICES_URL;
  static const QString DONATE_URL;
  static const QString FILE_EXTENSION;
  static const QString VIDEO_FILES_FILTER;
  static const QString IMAGE_FILES_FILTER;
  static const QString NAMESPACE_PREFIX;
  static const QString SUPPORTED_LANGUAGES;
  static const QString SUPPORTED_FILE_VERSIONS;

  // GUI.
  static const int DEFAULT_WINDOW_WIDTH = 640;
  static const int DEFAULT_WINDOW_HEIGHT = 480;
  static const int TOOLBAR_ICON_SIZE = 48;
  // How long (in ms) the canvases keep being redrawn at every tick after the
  // last user input or remote command, before going idle (see issue #555).
  static const int REDRAW_GRACE_PERIOD_AFTER_ACTIVITY = 1000;
  static const int ZOOM_TOOLBAR_ICON_SIZE = 16;
  static const int ZOOM_TOOLBAR_BUTTON_SIZE = 20;
  static const int MAPPING_LIST_ICON_SIZE = 16;
  static const int MAPPING_LIST_HIDE_COLUMN = 24;
  static const int MAPPING_LIST_NAME_COLUMN = 135;
  static const int MAPPING_LIST_BUTTONS_COLUMN = 222;

  // OSC
  static const int DEFAULT_OSC_PORT = 12345;
  // How often (in ms) the queue of received OSC messages is emptied. Kept well
  // below the duration of a frame, so a command never waits a visible time.
  static const int OSC_POLLING_INTERVAL = 5;

  // MCP (Model Context Protocol) server. Disabled by default (0): the user
  // opts in by setting a port in Preferences > MCP Setup. A good enabled value
  // is one in the IANA dynamic/private range (49152-65535), e.g. 49452.
  static const int DEFAULT_MCP_PORT = 0;

  // Default values
  static const bool DISPLAY_TEST_SIGNAL = false;
  static const bool DISPLAY_OUTPUT_WINDOW = false;
  static const bool DISPLAY_CONTROLS = true;
  static const bool DISPLAY_ALL_CONTROLS = true;
  static const bool DISPLAY_UNDO_HISTORY = false;
  static const bool DISPLAY_ZOOM_TOOLBAR = true;
  static const bool DISPLAY_MENU_BAR = true;
  static const bool STICKY_VERTICES = true;
  static const int DEFAULT_TEST_CARD = 1;
  static const bool SHOW_OUTPUT_RESOLUTION = true;
  static const QString DEFAULT_LANGUAGE;
  static const bool SHOW_OUTPUT_ON_MOUSE_HOVER = true;
  // How the edges of the shapes are smoothed on the output: the values of the setting
  // "outputEdgeSmoothing" (see OutputGLCanvas::applyEdgeSmoothing()).
  static const QString SMOOTH_EDGES_UP_TO_LIMIT;  // up to CanvasWindow::MAX_SMOOTHED_PIXELS
  static const QString SMOOTH_EDGES_ALWAYS;
  static const QString SMOOTH_EDGES_NEVER;
  static const QString DEFAULT_EDGE_SMOOTHING;
  static const bool OSC_SAME_MEDIA_SOURCE = false;
  static const bool PLAY_IN_LOOP = true;
  // Whether removing a source asks first: the setting "askBeforeSourceRemoval", unchecked by
  // the box "Don't ask again" of the question, and checked again in the preferences.
  static const QString ASK_BEFORE_SOURCE_REMOVAL_KEY;
  static const bool ASK_BEFORE_SOURCE_REMOVAL = true;

  // Output resolution of new projects (see MappingManager::getOutputResolution()).
  static const int DEFAULT_OUTPUT_WIDTH  = 1920;
  static const int DEFAULT_OUTPUT_HEIGHT = 1080;
  // Largest output width or height accepted (a common OpenGL texture limit).
  static const int OUTPUT_RESOLUTION_MAX = 16384;

  // Style.
  static const QColor WHITE;
  static const QColor BLUE_GRAY;
  static const QColor DARK_GRAY;
  static const QColor MID_GRAY;
  static const QColor DARK_BLUE;
  static const QColor LIGHT_RED;
  static const QColor DARK_RED;
  /// Colour of learning: the outlines of the controls one can link, and the banner.
  static const QColor LEARN_COLOR;
  /// Colour of the performance mode: its button, its banner and its label, with white text
  /// that reads on it in light and dark themes alike.
  static const QColor PERFORMANCE_COLOR;
  /// Colour of the labels of the status bar that say the sound or the output of the project is
  /// cut off, with white text: grey, as the buttons of the control zone, without red.
  static const QColor SOUND_MUTED_COLOR;
  /// Text of the status bar when the learned keys are turned off.
  static const QColor LEARNED_KEYS_OFF_COLOR;

  static const QColor CROSSHAIR_STROKE;
  static const QColor CONTROL_COLOR;
  static const QColor CONTROL_COLOR_NON_SELECTED;
  /// Editors: outline of the source image or the output frame, and its caption.
  static const QColor CONTENT_OUTLINE_COLOR;
  static const QColor CONTENT_LABEL_COLOR;
  /// Output editor, after an automatic mapping: a face found, a face to place by hand, and the line under them.
  static const QColor FOUND_OUTLINE_COLOR;
  static const QColor GUIDE_OUTLINE_COLOR;
  static const QColor OUTLINE_SHADOW_COLOR;
  static const QColor CONTROL_LOCKED_COLOR;
  static const QBrush VERTEX_BACKGROUND;
  static const QBrush VERTEX_SELECTED_BACKGROUND;
  static const QBrush VERTEX_LOCKED_BACKGROUND;

  static const qreal SHAPE_STROKE_WIDTH;
  static const qreal SHAPE_INNER_STROKE_WIDTH;
  static const QPen  SHAPE_STROKE;
  static const QPen  SHAPE_INNER_STROKE;

  // Control.
  static const qreal VERTEX_STICK_RADIUS;
  static const qreal VERTEX_SELECT_RADIUS;
  /// Radius of the dot in the vertex that goes with the one selected in the
  /// other editor, as a part of the radius of the vertex.
  static const qreal VERTEX_LINKED_DOT_SCALE;
  static const qreal VERTEX_LOCKED_RADIUS;
  static const qreal VERTEX_SELECT_STROKE_WIDTH;

  // Scale and rotation handles of the current shape (in pixels of the view).
  static const qreal HANDLE_DISTANCE;
  static const qreal HANDLE_RADIUS;
  static const qreal HANDLE_GLYPH_STROKE_WIDTH;
  static const QColor HANDLE_GLYPH_COLOR;

  // Time.
  static const qreal DEFAULT_FRAMES_PER_SECOND;
  static const qreal MIN_FRAMES_PER_SECOND;
  static const qreal MAX_FRAMES_PER_SECOND;
  static const int MILLISECONDS_PER_SECOND = 1000;
  static constexpr qint64 NANOSECONDS_PER_SECOND = 1000000000;
  static constexpr qint64 NANOSECONDS_PER_MILLISECOND = 1000000;

  // Zoom.
  static const qreal ZOOM_FACTOR;
  static const qreal ZOOM_MIN;
  static const qreal ZOOM_MAX;

  // Misc.
  static const int MESH_SUBDIVISION_MIN_AREA = 400;
  static const int MESH_SUBDIVISION_MAX_DEPTH_EDITING = 4;
  static const int MESH_SUBDIVISION_MAX_DEPTH         = (-1);
  static const int ELLIPSE_N_TRIANGLES = 100; // n triangles used to draw an ellipse

  // Enumerations
  enum ItemColumn {
    HideColumn,
    IconAndNameColum,
    GroupButtonColum
  };

  enum TestCard {
    Classic,
    PAL,
    NTSC
  };

  // Enumaration of vertex's differents moving step
  enum VertexMoveStep {
    SmallStep = 1,
    MediumStep = 2,
    BigStep = 20
  };

  enum MoveElement {
    Raise,
    Lower,
    Top,
    Bottom,
  };
};

}

#endif
