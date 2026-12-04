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
#include <QMap>
#include <QRegularExpression>
#include <QJsonArray>
#include <QJsonObject>
#include <QSize>

#include "Source.h"
#include "Layer.h"
#include "Link.h"
#include "MediaCues.h"

namespace mmp {

/**
 * This is a container class for all the sources and mappings ie. the main model object that allows
 * CRUD over sources and mappings.
 */
class MappingManager : public QObject
{
  Q_OBJECT
public:
  /// Constructs an empty project.
  MappingManager();

signals:
  /// Reports the old and new rows after a layer changes position in the project.
  void layerMoved(uid id, int from, int to);

private:
  // Model elements.
  /// Container for all sources.
  QVector<Source::ptr> sourceVector;

  /// Maps from uids to sources.
  QMap<uid, Source::ptr> sourceMap;

  /// Container for all mappings (ordered from bottom layer to top layer).
  QVector<Layer::ptr> layerVector;

  /// Maps from uids to mappings.
  QMap<uid, Layer::ptr> layerMap;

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

  /// Returns the element a link target names, or a null pointer when the project has none.
  Element::ptr linkTargetElement(const LinkTarget& target) const;

  /// Returns the setting a link target names, or nullptr when the project has no such
  /// element or the element no such setting.
  Setting* linkTargetSetting(const LinkTarget& target) const;

  /**
   * Removes the links whose target is a setting of an effect of an element, and returns
   * them, in their order, so that they can be added back (see LinkTable::add()).
   *
   * @param element the kind of the element that has the effect
   * @param elementId the id of that element
   * @param effectId the id of the effect
   */
  QList<Link> takeEffectLinks(LinkTarget::ElementKind element, uid elementId, uid effectId);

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
   * ordered from bottom (deepest) to top (shallowest) layer.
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

  /// Returns the ordered list of visible mappings, using both the "visible" and "solo" properties.
  QVector<Layer::ptr> getVisibleLayers() const;

  /// Returns true iff the mapping is visible.
  bool layerIsVisible(Layer::ptr mapping) const;

  /// Returns the list of visible sources (ie. paints for which at least one mapping is visible).
  QVector<Source::ptr> getVisibleSources() const;

  void clearAll();

private:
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
