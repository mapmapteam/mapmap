/*
 * ProjectLabels.h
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

#ifndef PROJECTLABELS_H_
#define PROJECTLABELS_H_

#include "MM.h"

namespace mmp {

class ProjectLabels {
public:
  /// File format identifier, independent of the application release.
  static const char* FORMAT_VERSION;
  /// The first format whose media paths are relative to the project file.
  static const char* FIRST_PROJECT_RELATIVE_FORMAT;

  /**
   * Compares two format identifiers, such as "1.0.0-beta.2" and "1.0.0": returns a negative
   * number when a is older than b, 0 when they are the same, a positive number when a is
   * newer. Three numbers, then a pre-release such as "-beta.2", older than the release
   * itself; pre-releases compare part by part, numbers as numbers (as semantic versioning).
   */
  static int compareFormatVersions(const QString& a, const QString& b);
  /// The key of the format identifier in project files.
  static const char* VERSION;

  /// Returns true for a key this version writes or reads at the top of a project file.
  static bool isProjectKey(const QString& key);
  /// Image or video path, or a camera device identifier.
  static const char* URI;
  /// Setting of a video that plays it or pauses it alone (not written in project files).
  static const char* PLAYING;
  /// The key of the type of an element: "<provider>:<name>" (see ProjectTypes).
  static const char* TYPE;
  /// The key of the type in the project files of MapMap 1.0.0-beta.1, and of the
  /// development versions of 1.0.0-beta.2 before "type": read when "type" is absent, never
  /// written.
  static const char* CLASS_NAME;
  static const char* SOURCES;
  static const char* LAYERS;
  /// The groups of layers of the project, written only when there is one.
  static const char* GROUPS;
  /// The resolution of the output of the project.
  static const char* OUTPUT_RESOLUTION;
  /// Its key in the project files of 1.0.0-beta.1 and of the development versions of
  /// 1.0.0-beta.2 before it: read when OUTPUT_RESOLUTION is absent, never written.
  static const char* FORMER_OUTPUT_RESOLUTION;
  /// The links of the project: what its triggers, such as keys, do to its settings.
  static const char* LINKS;
  /// The media files of the project that have something of their own, such as cues.
  static const char* MEDIA;
  /// The setting of the project that puts it in performance mode, at the top of project files
  /// when it is on.
  static const char* PERFORMANCE;
  /// The setting of the project that turns the sound of all its videos down: the position of
  /// the general volume, at the top of project files when it is not at the top of its course.
  static const char* VOLUME;
  /// The setting of the project that silences all its videos. Never written in project files:
  /// a project always opens with its sound.
  static const char* MUTED;
  /// The setting of the project that turns its whole output down, from 0, black, to 1: at the
  /// top of project files when it is not 1.
  static const char* OUTPUT_OPACITY;
  /// The setting of the project that blacks out its whole output. Never written in project
  /// files: a project always opens with its image.
  static const char* OUTPUT_HIDDEN;
  /// The setting of the project that links the general opacity and the general volume, so that
  /// moving one moves the other.
  static const char* LEVELS_LINKED;
  /// The cues of a video file in project files, and the group of their settings in a video
  /// source: "cues/<number>/<setting>".
  static const char* CUES;
  /// The number of a cue, from 1.
  static const char* NUMBER;
  /// The moment of a cue, in seconds.
  static const char* TIME;
  /// The colour of a cue.
  static const char* COLOR;
  /// Key of the array of the effects of a source or of a layer, in project files and MCP.
  static const char* EFFECTS;
  /// Id of the group of the settings of the effects of a source or of a layer: their path
  /// is "effect/<id of the effect>/<setting>", singular like "source" and "layer" in OSC.
  static const char* EFFECT;
  /// The setting that turns an effect on and off: "effect/<id>/enabled".
  static const char* EFFECT_ENABLED;
  /// The setting that doses an effect, from the image as it is to the effect alone:
  /// "effect/<id>/mix".
  static const char* EFFECT_MIX;
  static const char* WIDTH;
  static const char* HEIGHT;

  static const char* ID;
  static const char* NAME;

  static const char* DESTINATION;
  static const char* SOURCE;

  // Ids of the settings that several files name. The id of a setting is its key in project
  // files and its name in OSC addresses and in MCP. A FORMER_ constant is the key of the
  // same setting in the project files of MapMap 1.0.0-beta.1 and earlier: it is declared
  // with SettingInfo::formerId(), read when the id is absent, and never written.

  /// The group of a layer, written only when the layer is in a group.
  static const char* GROUP_ID;
  /// How a layer mixes with what is under it, written only when it is not "normal".
  static const char* BLEND;
  /// Whether a layer, or a group, is shown.
  static const char* VISIBLE;
  /// Whether an element is protected from changes made with the mouse, the keyboard and controllers.
  static const char* LOCKED;
  /// Whether a layer, or a group, is in solo.
  static const char* SOLO;
  /// The place of a layer, or of a group, in the stack: the number of layers above it.
  static const char* DEPTH;
  /// Whether a group is folded in the list of layers, its layers out of sight.
  static const char* COLLAPSED;

  /// The source shown by a layer.
  static const char* SOURCE_ID;
  static const char* FORMER_SOURCE_ID;

  /// The number of columns of vertices of a mesh.
  static const char* N_COLUMNS;
  static const char* FORMER_N_COLUMNS;
  /// The number of rows of vertices of a mesh.
  static const char* N_ROWS;
  static const char* FORMER_N_ROWS;

  /// The system-wide identifier of the server of a Syphon source.
  static const char* SERVER_UUID;
  static const char* FORMER_SERVER_UUID;
  /// The name of the server of a Syphon source.
  static const char* SERVER_NAME;
  static const char* FORMER_SERVER_NAME;
  /// The name of the application publishing the server of a Syphon source.
  static const char* APP_NAME;
  static const char* FORMER_APP_NAME;
  /// Whether a Syphon source keeps the transparency sent by its server.
  static const char* RESPECT_ALPHA;
  static const char* FORMER_RESPECT_ALPHA;
};

}

#endif /* PROJECTLABELS_H_ */
