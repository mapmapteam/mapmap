/*
 * MappingManager.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2014 Vasilis Liaskovitis
 * (c) 2016 Dame Diongue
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

#ifndef MAPPINGMANAGER_H_
#define MAPPINGMANAGER_H_

#include <QVector>
#include <QHash>
#include <QMap>
#include <QPair>
#include <functional>
#include <memory>
#include <QRegularExpression>
#include <QJsonArray>
#include <QJsonObject>
#include <QSize>

#include "Source.h"
#include "Group.h"
#include "Layer.h"
#include "Link.h"
#include "MediaCues.h"
#include "Setting.h"

class QTimer;

namespace mmp {

/**
 * This is a container class for all the sources and mappings ie. the main model object that allows
 * CRUD over sources and mappings.
 */
class MappingManager : public QObject, public SettingListener
{
  Q_OBJECT
public:
  /// Constructs an empty project.
  MappingManager();

  /**
   * One place at the top level of the stack of layers: a layer that is in no group, or a
   * group and its layers. The layers of a group follow one another in the stack.
   */
  struct StackEntry {
    /// The group, or a null pointer for a layer in no group.
    Group::ptr group;
    /// The layers, from the top: one when group is null; none or more for a group.
    QVector<Layer::ptr> layers;

    bool operator==(const StackEntry& other) const { return group == other.group && layers == other.layers; }
    bool operator!=(const StackEntry& other) const { return !(*this == other); }
  };

signals:
  /// Reports the old and new rows after a layer changes position in the project.
  void layerMoved(uid id, int from, int to);

  /**
   * Emitted when a group was added or removed, or a layer put in a group or taken out of it:
   * the order of the layers may have changed with it.
   */
  void stackChanged();

  /// The project went into performance mode, or back to edit mode (see isPerformanceMode()).
  void performanceModeChanged(bool performance);

  /// The general volume of the project changed (see volume()).
  void volumeChanged(double volume);

  /// The sound of the whole project was silenced, or given back (see isMuted()).
  void mutedChanged(bool muted);

  /// The general opacity of the output changed (see outputOpacity()).
  void outputOpacityChanged(double opacity);

  /// The whole output was blacked out, or shown again (see isOutputHidden()).
  void outputHiddenChanged(bool hidden);

  /// The general opacity and the general volume were linked, or unlinked (see areLevelsLinked()).
  void levelsLinkedChanged(bool linked);

  /// The opacity the output is drawn at changed, at each step of its fade (see playedOpacity()).
  void playedOpacityChanged(double opacity);

  /// A setting of the project itself changed (see settings()).
  void settingChanged(const QString& path, const QVariant& value);

private:
  // Model elements.
  /// Container for all sources.
  QVector<Source::ptr> sourceVector;

  /// Maps from uids to sources.
  QMap<uid, Source::ptr> sourceMap;

  /// All the layers, from the top of the stack (row 0) to the bottom: _stack, flattened.
  QVector<Layer::ptr> layerVector;

  /// Maps from uids to mappings.
  QMap<uid, Layer::ptr> layerMap;

  /// The top level of the stack, from the top: the order of the layers and of the groups.
  QVector<StackEntry> _stack;

  /// Maps from uids to groups.
  QMap<uid, Group::ptr> groupMap;

  /// Size of the output frame, in output coordinates (invalid if not set).
  QSize _outputResolution;

  /// What the triggers of the project (keys of the computer keyboard) do to its settings.
  QSharedPointer<LinkTable> _links;
  QSharedPointer<MediaCues> _cues;

  /// The keys at the top of the project file that this version does not know, written back
  /// as they are, so that a project saved by a later version keeps what it added.
  QJsonObject _unknownProjectKeys;

  /// The links of the project file that this version cannot use (a trigger, an action or a
  /// target it does not know, or a target the project does not have), written back as they
  /// are, so that a project saved by a later version keeps them.
  QJsonArray _unusableLinks;

  /// The settings of the project itself (see settings()).
  std::unique_ptr<SettingGroup> _settings;

  /// True in performance mode (see isPerformanceMode()).
  bool _performance;

  /// The general volume: the position of its slider, from 0 to 1 (see volume()).
  double _volume;

  /// True when the sound of the whole project is silenced (see isMuted()).
  bool _muted;

  /// The gain the videos play at now (see playedGain()).
  double _playedGain;

  /// The steps of the fade still to play, and the timer that plays them.
  QVector<double> _fadeSteps;
  QTimer* _fadeTimer;

  // Starts a fade of the gain of the videos towards gain().
  void _applyGain();

  // Gives the next step of the fade to every video.
  void _stepFade();

  /// The general opacity of the output, from 0 to 1 (see outputOpacity()).
  double _outputOpacity;

  /// True when the whole output is blacked out (see isOutputHidden()).
  bool _outputHidden;

  /// The opacity the output is drawn at now (see playedOpacity()).
  double _playedOpacity;

  /// The steps of the fade of the opacity still to play, and the timer that plays them.
  QVector<double> _opacityFadeSteps;
  QTimer* _opacityFadeTimer;

  /// True when the general opacity and the general volume move together (see areLevelsLinked()).
  bool _levelsLinked;

  /// The two levels when the link last took their proportion: when they were linked, or when one
  /// moved alone.
  double _linkedOpacity;
  double _linkedVolume;

  // Takes the two levels as they are now as the proportion the link keeps.
  void _keepLinkedProportion();

  // Sets the general volume, or the general opacity, without moving the other through the link.
  void _setVolume(double volume);
  void _setOutputOpacity(double opacity);

  // Starts a fade of the opacity of the output towards opacity().
  void _applyOpacity();

  // Gives the next step of the fade of the opacity to the output.
  void _stepOpacityFade();

public:
  /**
   * Returns the size of the output frame: the rectangle from (0, 0) to this
   * size, in output coordinates, is what the output window shows. Invalid
   * until a project or the user sets it (see hasOutputResolution()).
   */
  QSize getOutputResolution() const { return _outputResolution; }

  /// Returns true if the project has an output resolution.
  bool hasOutputResolution() const { return isValidOutputResolution(_outputResolution); }

  /// Sets the output resolution. An invalid size unsets it.
  void setOutputResolution(const QSize& resolution);

  /// Returns true if a size is usable as an output resolution.
  static bool isValidOutputResolution(const QSize& resolution);

  /// A usual output resolution and the name it is known by.
  struct OutputResolutionPreset {
    QSize size;
    QString name;
    /// True for the most common ones in video mapping, listed first.
    bool common;
  };

  /// Returns usual resolutions of projectors and screens, most common first.
  static const QVector<OutputResolutionPreset>& outputResolutionPresets();

  /// Returns the links of the project.
  LinkTable& links() { return *_links; }

  /// The cues of the video files of the project, shared by the video sources it holds.
  MediaCues& cues() { return *_cues; }
  const MediaCues& cues() const { return *_cues; }
  const LinkTable& links() const { return *_links; }

  /// Returns the keys at the top of the project file that this version does not know.
  const QJsonObject& unknownProjectKeys() const { return _unknownProjectKeys; }

  /// Keeps the keys at the top of the project file that this version does not know.
  void setUnknownProjectKeys(const QJsonObject& keys) { _unknownProjectKeys = keys; }

  /// Returns the links of the project file that this version cannot use, as they were read.
  const QJsonArray& unusableLinks() const { return _unusableLinks; }

  /// Keeps the links of the project file that this version cannot use, to write them back.
  void setUnusableLinks(const QJsonArray& links) { _unusableLinks = links; }

  /// Returns the element a link target names, or a null pointer when the project has none,
  /// and for a setting of the project itself, which is not an element.
  Element::ptr linkTargetElement(const LinkTarget& target) const;

  /// Returns the setting a link target names, or nullptr when the project has no such
  /// element or the element no such setting.
  Setting* linkTargetSetting(const LinkTarget& target) const;

  /// Finds the source, the layer or the group whose tree of settings is root, to link one of
  /// them; returns false, writing nothing, when the project has none.
  bool findSettingsOwner(const SettingGroup* root, LinkTarget::ElementKind* element, uid* id) const;

  /**
   * Returns the settings of the project itself, such as "performance". Links reach them with
   * the target LinkTarget::ProjectElement, OSC at "/mapmap/project/<path>", and MCP. Those that
   * differ from their default value are written at the top of project files, under their id.
   */
  SettingGroup* settings() const { return _settings.get(); }

  /// Returns true in performance mode: the show is played, and the shapes of the layers cannot
  /// change from the interface, the keys, MIDI or a game controller.
  bool isPerformanceMode() const { return _performance; }

  /// Goes into performance mode, or back to edit mode; notifies when it changes.
  void setPerformanceMode(bool performance);

  /**
   * Returns the general volume of the project: the position of its slider, from 0 to 1, on the
   * scale of a mixing desk, where equal steps sound alike. It is not the gain: see gain().
   */
  double volume() const { return _volume; }

  /// Sets the general volume, kept within 0 and 1; notifies when it changes.
  void setVolume(double volume);

  /// Returns true when the sound of the whole project is silenced.
  bool isMuted() const { return _muted; }

  /**
   * Silences the sound of the whole project, or gives it back at the general volume. The
   * volume and the mute of each video do not change, nor does the general volume.
   */
  void setMuted(bool muted);

  /**
   * Returns what the volume of every video is multiplied by when it is played: 0 when the
   * project is silenced, or blacked out while the levels are linked, otherwise gainForVolume()
   * of the general volume.
   */
  double gain() const;

  /**
   * Returns the gain of a position of the general volume, from 0 for 0 to 1 for 1: the
   * logarithmic scale of Qt, close to the fader of a mixing desk, where the middle is about
   * 16 decibels under the top.
   */
  static double gainForVolume(double volume);

  /// Returns a gain in decibels: 0 for a gain of 1, negative under it.
  static double gainInDecibels(double gain);

  /**
   * Returns the gain the videos play at now. It follows gain() with a short fade, so that
   * muting and giving the sound back do not click in the loudspeakers.
   */
  double playedGain() const { return _playedGain; }

  /// Returns the gains of a fade from one gain to another, one per step, the last one the target.
  static QVector<double> fadeSteps(double from, double to);

  /**
   * Returns the general opacity of the output, from 0, black, to 1, the image as it is. It
   * darkens the output window only: the canvases of the editor keep the whole image.
   */
  double outputOpacity() const { return _outputOpacity; }

  /// Sets the general opacity, kept within 0 and 1, and moves the general volume with it when
  /// the two are linked; notifies when it changes.
  void setOutputOpacity(double opacity);

  /**
   * Sets the general opacity without moving the general volume, even when they are linked:
   * the image then leads the sound from the new proportion of the two.
   */
  void setOutputOpacityAlone(double opacity);

  /// Returns true when the whole output is blacked out.
  bool isOutputHidden() const { return _outputHidden; }

  /**
   * Blacks out the whole output, or shows it again at the general opacity, which does not
   * change. The editor keeps showing the image.
   */
  void setOutputHidden(bool hidden);

  /// Returns what the output is darkened to: 0 when it is blacked out, otherwise the general opacity.
  double opacity() const;

  /**
   * Returns the opacity the output is drawn at now. It follows opacity() with the fade of the
   * sound, so that a blackout is quick but not a cut.
   */
  double playedOpacity() const { return _playedOpacity; }

  /// Returns true when the general opacity and the general volume move together.
  bool areLevelsLinked() const { return _levelsLinked; }

  /**
   * Links the general opacity and the general volume, or unlinks them. Once linked, the image
   * leads: moving the general opacity moves the general volume in the same proportion, so that
   * the two reach 0 together and each comes back to its own level; the general volume still
   * moves alone. Blacking out the output then silences the sound too, and gives it back to its
   * own state; the mute stays the sound's own.
   */
  void setLevelsLinked(bool linked);

  /**
   * Returns the level of the other of two linked levels when one moves to @a moved: @a
   * otherReference times @a moved divided by @a movedReference, the levels when they were
   * linked, kept within 0 and 1. When @a movedReference is 0, the other takes @a moved.
   */
  static double linkedLevel(double moved, double movedReference, double otherReference);

  /// Where a change to a project comes from, for canChangeGeometry().
  enum class ChangeOrigin {
    /// The interface: the mouse, the arrow keys, the inspector, the menus.
    Interface,
    /// A link: a key, a MIDI control or a game controller.
    Link,
    /// An OSC message.
    Osc,
    /// A tool of the MCP server.
    Mcp
  };

  /**
   * Returns true when the shape of a layer may change: its vertices, its place, its turn.
   * The interface and the links may not change it in performance mode or while the layer is
   * locked; OSC and MCP always may, so that a control desk, a script or the automatic mapping
   * keep their hand during a show. A null shape or layer has no lock of its own.
   */
  bool canChangeGeometry(const MShape* shape, ChangeOrigin origin) const;
  bool canChangeGeometry(const Layer* layer, ChangeOrigin origin) const;

  /**
   * Returns the setting a link may write: the one linkTargetSetting() returns, or nullptr when
   * it changes the shape of a layer (see SettingInfo::geometry()) that canChangeGeometry()
   * keeps from links.
   */
  Setting* linkWritableSetting(const LinkTarget& target) const;

  /// Puts every setting of the project back to its default value, as in a new project.
  void resetSettings();

  /// Called by the settings of the project when one of them changed.
  void settingValueChanged(const QString& path, const QVariant& value) override;

  /// Called by the settings of the project when their structure changed: nothing to do.
  void settingStructureChanged() override {}

  /**
   * Removes the links whose target is a setting of an effect of an element, and returns
   * them, in their order, so that they can be added back (see LinkTable::add()).
   *
   * @param element the kind of the element that has the effect
   * @param elementId the id of that element
   * @param effectId the id of the effect
   */
  QList<Link> takeEffectLinks(LinkTarget::ElementKind element, uid elementId, uid effectId);

  /**
   * Moves an effect from a source or a layer to index in the effects of another one, or of
   * the same one. It keeps its id and its settings, and the links to its settings follow it.
   * Whether the effect can be drawn at its new place is not checked: it is kept there, and
   * passed over, when it cannot (see Element::activeEffects()).
   *
   * @param from the kind of the element that has the effect
   * @param fromId the id of that element
   * @param effectId the id of the effect
   * @param to the kind of the element that receives it
   * @param toId the id of that element
   * @param index its rank there, kept within the list
   * @param fromIndex receives its rank in the element it left, when not null
   * @return false, changing nothing, when an element or the effect does not exist, or when
   *         the effect is already there
   */
  bool moveEffectTo(LinkTarget::ElementKind from, uid fromId, uid effectId,
                    LinkTarget::ElementKind to, uid toId, int index, int* fromIndex = nullptr);

  /// Returns the list of mappings associated with given source.
  QMap<uid, Layer::ptr> getSourceLayers(const Source::ptr source) const;

  /// Returns the list of mappings associated with given source uid.
  QMap<uid, Layer::ptr> getSourceLayersById(uid sourceId) const;

  /// Adds a source and returns its uid.
  uid addSource(Source::ptr source);

  /// Returns the uid of a source.
  uid getSourceId(Source::ptr source) const { return sourceMap.key(source); }

  /// Returns indices of source or (-1) if not found.
  int getSourceIndex(Source::ptr source) const { return sourceVector.lastIndexOf(source); }
  int getSourceIndex(uint sourceId) const { return getSourceIndex(sourceMap[sourceId]); }

  /// Removes a source of given uid.
  bool removeSource(uid sourceId);

  /// DEPRECATED.
  bool replaceSourceLayers(Source::ptr oldSource, Source::ptr newSource);

  /// Returns the number of sources.
  int nSources() const { return sourceVector.size(); }

  /// Returns the i-th source in the vector. Good for iterating over all sources.
  Source::ptr getSource(int i) { return sourceVector[i]; }

  /// Returns source with given uid.
  Source::ptr getSourceById(uid id) const { return sourceMap.value(id); }

  /// Returns mapping with given name (first match).
  Source::ptr getSourceByName(QString name);

  /**
   * Returns a source name based on baseName that is not already used by any
   * source, appending " 2", " 3", ... when needed (e.g. "Syphon", "Syphon 2").
   */
  QString generateUniqueSourceName(const QString& baseName) const;

  /// Returns all mappings with given regexp.
  QVector<Source::ptr> getSourcesByNameRegExp(QString namePattern);

	/// Get paints compatible with given mapping.
	QVector<Source::ptr> getSourcesCompatibleWith(Layer::ptr mapping);

  /// Adds a mapping and returns its uid.
  uid addLayer(Layer::ptr mapping);

  /// Adds again a layer taken away (by Undo or Redo), with the depths of all layers updated, and returns its uid.
  uid putLayerBack(Layer::ptr layer);

  /// Removes a mapping of given uid.
  bool removeLayer(uid mappingId);

  /// Moves a layer to a zero-based row. Returns false for an unknown id or invalid row.
  bool moveLayer(uid mappingId, int toIndex);

  /// Returns the number of mappings.
  int nLayers() const { return layerVector.size(); }

  /**
   * Returns the i-th mapping in the vector. Good for iterating over all mappings. Vector is
   * ordered from the top of the stack (row 0) to the bottom.
   */
  Layer::ptr getLayer(int i) const { return layerVector[i]; }

  /// Returns mapping with given uid.
  Layer::ptr getLayerById(uid id) const { return layerMap[id]; }

  /// Returns mapping with given name (first match).
  Layer::ptr getLayerByName(QString name);

  /// Returns all mappings with given regexp.
  QVector<Layer::ptr> getLayersByNameRegExp(QString namePattern);

  /// Returns indices of mapping or (-1) if not found.
  int getLayerIndex(Layer::ptr mapping) const { return layerVector.lastIndexOf(mapping); }
  int getLayerIndex(uint mappingId) const { return getLayerIndex(getLayerById(mappingId)); }

  int getLayerDepth(Layer::ptr mapping) const { return -getLayerIndex(mapping); }

  /// Applies a complete permutation of layer ids. An invalid order leaves the project intact.
  bool reorderLayers(const QVector<uid>& layerIds);

  /// Update mapping depths after a move.
  void updateLayerDepths();

  /**
   * Returns the layers shown, from the top. While a layer, or the group of a layer, is in
   * solo, only those layers are shown; otherwise the layers whose eye and the eye of whose
   * group are open.
   */
  QVector<Layer::ptr> getVisibleLayers() const;

  /// Returns true iff the layer is shown (see getVisibleLayers()).
  bool layerIsVisible(Layer::ptr mapping) const;

  /// Returns true when the layer is in solo, or its group.
  static bool layerIsSolo(const Layer::ptr& layer);

  /// Returns true when the eye of the layer and that of its group are open.
  static bool layerEyeIsOpen(const Layer::ptr& layer);

  // ---- Groups ----

  /// Returns the number of places at the top level of the stack.
  int nStackEntries() const { return _stack.size(); }

  /// Returns the i-th place at the top level of the stack, from the top.
  const StackEntry& stackEntry(int i) const { return _stack.at(i); }

  /// Returns the number of groups.
  int nGroups() const { return groupMap.size(); }

  /// Returns the groups, from the top of the stack.
  QVector<Group::ptr> getGroups() const;

  /// Returns the group with this id, or a null pointer.
  Group::ptr getGroupById(uid id) const { return groupMap.value(id); }

  /// Returns the first group, from the top, with this name, or a null pointer.
  Group::ptr getGroupByName(const QString& name) const;

  /// Returns the groups whose name matches a wildcard pattern, from the top.
  QVector<Group::ptr> getGroupsByNameRegExp(const QString& namePattern) const;

  /// Returns the layers of a group, from the top; none for an unknown group.
  QVector<Layer::ptr> getGroupLayers(uid groupId) const;

  /// Returns the number of layers above a group in the stack, or -1 for an unknown group.
  int getGroupDepth(uid groupId) const;

  /**
   * Adds a group, without layers, at a place of the top level of the stack (0 is the top),
   * kept within the stack. Returns its id, or NULL_UID when it is null or already there.
   */
  uid addGroup(Group::ptr group, int stackIndex = 0);

  /// Removes a group: its layers stay where they are, out of any group. Returns false for
  /// an unknown group.
  bool removeGroup(uid groupId);

  /**
   * Puts a layer in a group, at index among its layers (0 is the top, -1 the bottom), or
   * takes it out of its group when groupId is NULL_UID: it then goes just above the group.
   * The layer moves next to the other layers of the group. Returns false, with a warning,
   * for an unknown layer or group; true without change when the layer is already there.
   */
  bool setLayerGroup(uid layerId, uid groupId, int index = 0);

  /**
   * Gives the layers read from a project file their groups (see ProjectReader): each group
   * takes the place of its topmost layer, and its layers follow it in the order they were
   * read. A group without layers goes where depth says: the number of layers above it.
   * Groups and layers already in groups are dropped first.
   *
   * @param groups the groups, from the top, each with its depth
   * @param layerGroups the id of the group of each layer in one, by id of the layer
   */
  void arrangeGroups(const QVector<QPair<Group::ptr, int>>& groups, const QHash<uid, uid>& layerGroups);

  /// Returns the places of the top level of the stack, from the top: what undo keeps.
  QVector<StackEntry> stack() const { return _stack; }

  /**
   * Puts back places got from stack(): their groups come back, other groups go, and the
   * layers take their groups and their order. Returns false, changing nothing, when the
   * layers are not those of the project.
   */
  bool restoreStack(const QVector<StackEntry>& stack);

  /**
   * Puts layers, in this order, in a group, from index among its layers (0 is the top, -1
   * the bottom); or, when groupId is NULL_UID, out of any group, from index among the places
   * of the top level of the stack. index counts the places before the layers leave theirs.
   * Returns false, changing nothing, for an unknown layer or group.
   */
  bool placeLayers(const QVector<uid>& layerIds, uid groupId, int index);

  /**
   * Moves a group and its layers to a place of the top level of the stack, counted before
   * it leaves its own (0 is the top). Returns false for an unknown group.
   */
  bool moveGroup(uid groupId, int index);

  /// Returns the list of visible sources (ie. paints for which at least one mapping is visible).
  QVector<Source::ptr> getVisibleSources() const;

  void clearAll();

private:
  /// Returns the top level of a stack of these layers, from the top: each group, as groupOf
  /// gives it, takes the place of its topmost layer, and its layers follow, in their order.
  static QVector<StackEntry> _gatherGroups(const QVector<Layer::ptr>& layers,
                                           const std::function<Group::ptr(const Layer::ptr&)>& groupOf);

  /**
   * Fills layerVector from _stack. With renumberDepths, gives each layer its row as depth:
   * after a move. Adding a layer, as reading a project does, keeps the depths, so that a
   * project opened and saved keeps its bytes.
   */
  void _flattenStack(bool renumberDepths);

  /// Returns the place in _stack of the entry of a layer, or -1.
  int _stackIndexOfLayer(const Layer::ptr& layer) const;

  /// Returns the place in _stack of the entry of a group, or -1.
  int _stackIndexOfGroup(uid groupId) const;

  /// Gives each layer the group of its entry, after the entries changed.
  void _assignGroups();

  /// Returns the place in _stack of the entry holding the layer at this row of the stack.
  int _stackIndexOfRow(int row) const;

  /// Returns the number of layers above the entry at this place of _stack.
  int _layersAbove(int stackIndex) const;

  /// Takes a layer out of the stack: its entry, or its place in its group. Returns the place
  /// of its entry in _stack, or -1.
  int _takeFromStack(const Layer::ptr& layer);

  /// Gives a layer the function that puts it in a group, through this manager.
  void _attachLayer(const Layer::ptr& layer);

  template<class T>
  QSharedPointer<T> _getElementByName(const QVector<QSharedPointer<T> >& vector, QString name)
  {
    for (QSharedPointer<T> it: vector)
    {
      if (it->getName() == name)
      {
        return it;
      }
    }
    // Nothing found.
    return QSharedPointer<T>();
  }

  template<class T>
  QVector<QSharedPointer<T> > _getElementsByNameRegExp(const QVector<QSharedPointer<T> >& vector, QString namePattern)
  {
    QVector<QSharedPointer<T> > matchedElems;
    QRegularExpression regExp(QRegularExpression::wildcardToRegularExpression(namePattern));
    for (QSharedPointer<T> it: vector)
    {
      if (regExp.match(it->getName()).hasMatch())
      {
        matchedElems.push_back(it);
      }
    }
    return matchedElems;
  }
};

}

#endif /* MAPPINGMANAGER_H_ */
