/*
 * OscAction.h
 *
 * (c) 2026 Alexandre Quessy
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

#pragma once

#include <QRect>
#include <QString>
#include <QVariant>
#include <QVariantList>

#include "OutputScreen.h"
#include "PanelsShown.h"

namespace mmp {

/**
 * A parsed OSC command, ready to be applied to the model.
 *
 * Parsing an OSC address + arguments into an OscAction is a pure operation
 * (no access to the MainWindow or the model), which makes it unit-testable
 * without a running GUI. The side effects (resolving the target element and
 * mutating it) live in OscInterface::applyAction().
 */
struct OscAction {
  enum Type {
    Invalid,

    // Global transport.
    Quit,            ///< Quit; value is true to quit without saving the changes.
    PlayAll,
    PauseAll,
    RewindAll,

    // Per-source commands. Target resolved via the selector below.
    SourcePlay,
    SourcePause,
    SourceRewind,
    SourceSeek,      ///< Move a video to a moment, in seconds (value).
    SourceSkip,      ///< Move a video forward, or back, by a number of seconds (value).
    SourceProperty,  ///< Set a property of a source, named after the selector (old form).
    SourceSetting,   ///< Write a setting of a source, addressed by its path.

    // Per-layer commands. Target resolved via the selector below.
    LayerProperty,   ///< Set a property of a layer, named after the selector (old form).
    LayerSetting,    ///< Write a setting of a layer, addressed by its path.
    LayerMove,       ///< Absolute: move the output shape so its center is (x, y).
    LayerTranslate,  ///< Relative: translate the output shape by (x, y).
    LayerVertex,     ///< Set one vertex of the input or output shape.
    LayerFlip,       ///< Flip the output shape, or the image inside it (input shape).
    LayerRotate,     ///< Turn the output shape, or the image inside it (input shape).

    // Per-group commands. Target resolved via the selector below.
    GroupProperty,   ///< Set a property of a group, named after the selector.
    GroupSetting,    ///< Write a setting of a group, addressed by its path.

    // The project itself.
    ProjectSetting,  ///< Write a setting of the project, such as "performance", by its path.

    // The output window.
    OutputSetMode,   ///< Hide the output, show it in a window, or cover a screen.
    OutputSetScreen, ///< Choose the output screen, by name or by number from 1 (selector).
    OutputSetWindow, ///< Place the ordinary output window.

    // The main window.
    ViewSetPanels,   ///< Show the editor, the bottom section, or both.
  };

  /// Direction of a LayerFlip.
  enum FlipDirection { FlipHorizontal, FlipVertical };

  /// Amount of a LayerRotate (clockwise on screen).
  enum Turn { Turn90CW, Turn90CCW, Turn180 };

  /// Which shape of a layer a vertex/move command applies to.
  enum ShapeRole {
    OutputShape, ///< The destination shape (where the content is projected).
    InputShape   ///< The source shape (the picked region of a texture).
  };

  Type type = Invalid;

  // --- Target selection (for Source*/Layer*/Group* commands). ---
  // The target is selected either by integer id, or by a name pattern
  // (wildcard) matching one or several elements.
  bool    selectByName = false;
  int     id = -1;
  QString name;

  // --- Payload for *Property commands, and seconds of SourceSeek / SourceSkip. ---
  QString  property;
  QVariant value;

  // --- Payload for *Setting commands (target selected by id only). ---
  QString      path;     ///< Path of the setting, e.g. "output/vertices/5".
  QVariantList values;   ///< Arguments to write.

  // --- Payload for LayerMove / LayerTranslate / LayerVertex. ---
  ShapeRole shapeRole = OutputShape;
  int       vertexIndex = -1;
  double    x = 0.0;
  double    y = 0.0;

  // --- Payload for LayerFlip / LayerRotate (shapeRole selects the shape). ---
  FlipDirection flipDirection = FlipHorizontal;
  Turn          turn = Turn90CW;

  // --- Payload for OutputSetMode / OutputSetWindow. ---
  OutputMode outputMode = OutputMode::Hidden;
  QRect      windowGeometry; ///< In the coordinates of the desktop.

  // --- Payload for ViewSetPanels. ---
  PanelsShown panelsShown = PanelsShown::Editor;

  // Human-readable reason, set when type == Invalid (for verbose logging / tests).
  QString error;

  bool isValid() const { return type != Invalid; }
};

/**
 * Parses an OSC address and its arguments into an OscAction.
 *
 * Two forms set a value. The old form names a property after the selector:
 * "/mapmap/layer/opacity" <id or name> <value>. The path form names the element
 * by id in the address and follows the path of one of its settings:
 * "/mapmap/layer/3/output/vertices/5" <x> <y>; it is recognized when the
 * segment after "layer", "source" or "group" is made of digits only, and every argument
 * is part of the value. The settings of the project itself have no id:
 * "/mapmap/project/performance" <value>.
 *
 * @param address the full OSC path, e.g. "/mapmap/layer/vertex/source/xy".
 * @param args    the OSC arguments, NOT including the address or the type tags.
 *
 * On failure, returns an OscAction whose type is Invalid and whose `error`
 * field explains why.
 */
OscAction parseOscAction(const QString& address, const QVariantList& args);

} // namespace mmp
