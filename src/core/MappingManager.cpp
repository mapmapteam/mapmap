/*
 * MappingManager.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2014 Vasilis Liaskovitis
 * (c) 2019 Dame Diongue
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

#include "MappingManager.h"

#include <QSet>
#include <iostream>

namespace mmp {

MappingManager::MappingManager()
  : _links(new LinkTable),
    _cues(new MediaCues)
{
  // TODO Auto-generated constructor stub

}

QMap<uid, Layer::ptr> MappingManager::getSourceLayers(const Source::ptr source) const
{
  QMap<uid, Layer::ptr> sourceLayers;
  for (QVector<Layer::ptr>::const_iterator it = layerVector.begin(); it != layerVector.end(); ++it)
  {
    if ((*it)->getSource() == source)
    {
      sourceLayers[(*it)->getId()] = *it;
    }
  }
  return sourceLayers;
}


Source::ptr MappingManager::getSourceByName(QString name)
{
  return _getElementByName(sourceVector, name);
}

QString MappingManager::generateUniqueSourceName(const QString& baseName) const
{
  auto isTaken = [this](const QString& candidate) {
    for (const Source::ptr& source : sourceVector)
      if (source->getName() == candidate)
        return true;
    return false;
  };

  if (!isTaken(baseName))
    return baseName;

  for (int n = 2; ; ++n)
  {
    const QString candidate = QString("%1 %2").arg(baseName).arg(n);
    if (!isTaken(candidate))
      return candidate;
  }
}

QVector<Source::ptr> MappingManager::getSourcesByNameRegExp(QString namePattern)
{
  return _getElementsByNameRegExp(sourceVector, namePattern);
}

QVector<Source::ptr> MappingManager::getSourcesCompatibleWith(Layer::ptr layer)
{
	QVector<Source::ptr> paints;
	for (QVector<Source::ptr>::const_iterator it = sourceVector.constBegin();
	     it != sourceVector.constEnd(); ++it)
		if (layer->sourceIsCompatible(*it))
			paints.append(*it);
	return paints;
}

Layer::ptr MappingManager::getLayerByName(QString name)
{
  return _getElementByName(layerVector, name);
}

QVector<Layer::ptr> MappingManager::getLayersByNameRegExp(QString namePattern)
{
  return _getElementsByNameRegExp(layerVector, namePattern);
}

QMap<uid, Layer::ptr> MappingManager::getSourceLayersById(uid sourceId) const
{
  return getSourceLayers(sourceMap[sourceId]);
}

uid MappingManager::addSource(Source::ptr source)
{
  // A video reads and writes the cues of its file in those of the project.
  if (Video* video = qobject_cast<Video*>(source.data()))
    video->setCueStore(_cues);
  sourceVector.push_back(source);
  sourceMap[source->getId()] = source;
  return source->getId();
}

bool MappingManager::removeSource(uid sourceId)
{
  // Make sure the source to which this source refers to exists in the manager.
  Source::ptr source = getSourceById(sourceId);
  if (source)
  {
    // Remove all mappings associated with source.
    QMap<uid, Layer::ptr> sourceLayers = getSourceLayers(source);
    for (QMap<uid, Layer::ptr>::const_iterator it = sourceLayers.constBegin();
         it != sourceLayers.constEnd(); ++it)
    {
      removeLayer(it.key());
    }

    // Remove source. Its lifetime is managed by QSharedPointer: dropping the
    // manager's references here is enough. The source may still be held by the
    // undo stack (so it can be restored), and is freed once the last shared
    // pointer is released.
    //
    // NOTE: do NOT call source->~Source() explicitly. Because ~Source() is
    // virtual, that runs the full destructor chain on an object the shared
    // pointers still own, so the object is destroyed a second time when the
    // last reference is released — a double-free that crashes on quit/undo
    // (notably with Syphon sources, which carry extra state).
    int idx = sourceVector.lastIndexOf(source);
    Q_ASSERT(idx != -1);
    sourceVector.remove(idx);
    sourceMap.remove(sourceId);

    // Release the source's heavy external resources (e.g. a camera device)
    // immediately, even though the object itself may live on in the undo stack.
    // reacquireResources() restores them if the removal is undone.
    source->releaseResources();
    return true;
  }
  else
  {
    return false;
  }
}

bool MappingManager::replaceSourceLayers(Source::ptr oldSource,
        Source::ptr newSource)
{
  // Make sure the source to which this source refers to exists in the manager.
  if (oldSource && newSource)
  {
    QMap<uid, Layer::ptr> sourceLayers = getSourceLayers(oldSource);
    for (QMap<uid, Layer::ptr>::const_iterator it = sourceLayers.constBegin();
         it != sourceLayers.constEnd(); ++it)
    {
      Layer::ptr layer = it.value();
      layer->setSource(newSource);
    }
    return true;
  }
  else
  {
    return false;
  }
}

uid MappingManager::addLayer(Layer::ptr layer)
{
  // Make sure the source to which this mapping refers to exists in the manager.
  Q_ASSERT ( sourceVector.contains(layer->getSource()) );

  layerVector.insert(0, layer);
  layerMap[layer->getId()] = layer;

  return layer->getId();
}

uid MappingManager::putLayerBack(Layer::ptr layer)
{
  const uid id = addLayer(layer);
  // The depths changed when it was taken away: its own is out of date.
  updateLayerDepths();
  return id;
}

bool MappingManager::removeLayer(uid mappingId)
{
  // Make sure the source to which this mapping refers to exists in the manager.
  Layer::ptr layer = getLayerById(mappingId);
  if (layer)
  {
    int idx = layerVector.lastIndexOf(layer);
    Q_ASSERT( idx != -1 ); // Q_ASSERT(layerVector.contains(layer));
    layerVector.remove(idx);
    layerMap.remove(mappingId);
    updateLayerDepths();

    return true;
  }
  else
  {
    return false;
  }
}

/// Moves a layer to a zero-based row. Returns false for an unknown id or invalid row.
bool MappingManager::moveLayer(uid mappingId, int toIndex)
{
  // Make sure the source to which this mapping refers to exists in the manager.
  int idx = getLayerIndex(mappingId);
  if (idx >= 0 && toIndex >= 0 && toIndex < layerVector.size())
  {
    if (idx == toIndex)
      return true;
    layerVector.move(idx, toIndex);
    updateLayerDepths();
    emit layerMoved(mappingId, idx, toIndex);
    return true;
  }
  else
  {
    return false;
  }
}

QVector<Layer::ptr> MappingManager::getVisibleLayers() const
{
  QVector<Layer::ptr> visible;

  // First pass: check if one of the mappings is in solo mode.
  bool hasSolo = false;
  for (QVector<Layer::ptr>::const_iterator it = layerVector.begin();
          it != layerVector.end(); ++it)
  {
    if ((*it)->isSolo())
    {
      hasSolo = true;
      break;
    }
  }

  // Second pass: fill the visible vector.
  for (QVector<Layer::ptr>::const_iterator it = layerVector.begin();
          it != layerVector.end(); ++it)
  {
    // Solo has priority over invisible (mute)
    if ( (hasSolo && (*it)->isSolo()) ||
         (! hasSolo && (*it)->isVisible()) )
    {
      visible.push_back(*it);
    }
  }

  return visible;
}

/// Returns true iff the mapping is visible.
bool MappingManager::layerIsVisible(Layer::ptr layer) const
{
  // Solo mappings are always visible.
  if (layer->isSolo())
  {
    return true;
  }

  // Non-solo invisible mappings are always invisible.
  else if (! layer->isVisible())
  {
    return false;
  }

  // Mapping is non-solo yet visible: check if another mapping is solo
  // (which would thus make it invisible).
  else
  {
    for (QVector<Layer::ptr>::const_iterator it = layerVector.begin();
            it != layerVector.end(); ++it)
    {
      if ((*it)->isSolo())
      {
        return false;
      }
    }

    // Mapping is non-solo yet visible and there are no solo mappings.
    return true;
  }
}

/// Returns the list of visible paints (ie. paints for which at least one mapping is visible).
QVector<Source::ptr> MappingManager::getVisibleSources() const
{
  QVector<Source::ptr> visibleSources;
  QVector<Layer::ptr> visibleLayers = getVisibleLayers();
  for (QVector<Layer::ptr>::const_iterator it = visibleLayers.begin();
          it != visibleLayers.end(); ++it)
  {
    Source::ptr source((*it)->getSource());
    if (!visibleSources.contains(source))
      visibleSources.push_back(source);
  }
  return visibleSources;
}

bool MappingManager::reorderLayers(const QVector<uid>& layerIds)
{
  if (layerIds.size() != layerVector.size())
    return false;

  QVector<Layer::ptr> ordered;
  ordered.reserve(layerIds.size());
  QSet<uid> seen;
  for (uid id : layerIds) {
    const Layer::ptr layer = layerMap.value(id);
    if (!layer || seen.contains(id))
      return false;
    seen.insert(id);
    ordered.append(layer);
  }
  layerVector.swap(ordered);
  updateLayerDepths();
  return true;
}

void MappingManager::updateLayerDepths()
{
  int depth = 0;
  for (QVector<Layer::ptr>::iterator it = layerVector.begin();
          it != layerVector.end(); ++it)
  {
    (*it)->setDepth(depth);
    depth++;
  }
}

//bool MappingManager::removeLayer(Layer::ptr layer)
//{
//}

void MappingManager::clearAll()
{
  sourceVector.clear();
  layerVector.clear();
  sourceMap.clear();
  layerMap.clear();
  _outputResolution = QSize();
  _links->clear();
  _cues->clear();
  _unknownProjectKeys = QJsonObject();
  _unusableLinks = QJsonArray();
}

Element::ptr MappingManager::linkTargetElement(const LinkTarget& target) const
{
  if (target.element == LinkTarget::SourceElement)
    return sourceMap.value(target.id);
  return layerMap.value(target.id);
}

Setting* MappingManager::linkTargetSetting(const LinkTarget& target) const
{
  const Element::ptr element = linkTargetElement(target);
  return element ? element->settings()->find(target.path) : nullptr;
}

QList<Link> MappingManager::takeEffectLinks(LinkTarget::ElementKind element, uid elementId, uid effectId)
{
  const QString prefix = QStringLiteral("%1/%2/").arg(QLatin1String(ProjectLabels::EFFECT)).arg(effectId);
  QList<Link> taken;
  for (int i = 0; i < _links->count();)
  {
    const LinkTarget& target = _links->links().at(i).target;
    if (target.element == element && target.id == elementId && target.path.startsWith(prefix))
    {
      taken.append(_links->links().at(i));
      _links->removeAt(i);
    }
    else
      i++;
  }
  return taken;
}

void MappingManager::setOutputResolution(const QSize& resolution)
{
  _outputResolution = isValidOutputResolution(resolution) ? resolution : QSize();
}

const QVector<MappingManager::OutputResolutionPreset>& MappingManager::outputResolutionPresets()
{
  // Standard names, not translated. The common ones are the native
  // resolutions of most projectors used for video mapping, and the usual
  // video sizes.
  static const QVector<OutputResolutionPreset> presets = {
    { QSize(1920, 1080), "Full HD 1080p", true },
    { QSize(1920, 1200), "WUXGA",         true },
    { QSize(3840, 2160), "4K UHD",        true },
    { QSize(1280, 800),  "WXGA",          true },
    { QSize(1280, 720),  "HD 720p",       true },
    { QSize(1024, 768),  "XGA",           true },
    { QSize(4096, 2160), "DCI 4K",        false },
    { QSize(2560, 1600), "WQXGA",         false },
    { QSize(2560, 1440), "QHD",           false },
    { QSize(1680, 1050), "WSXGA+",        false },
    { QSize(1600, 1200), "UXGA",          false },
    { QSize(1400, 1050), "SXGA+",         false },
    { QSize(1280, 1024), "SXGA",          false },
    { QSize(854, 480),   "FWVGA 480p",    false },
    { QSize(800, 600),   "SVGA",          false },
  };
  return presets;
}

bool MappingManager::isValidOutputResolution(const QSize& resolution)
{
  return resolution.width()  > 0 && resolution.width()  <= MM::OUTPUT_RESOLUTION_MAX &&
         resolution.height() > 0 && resolution.height() <= MM::OUTPUT_RESOLUTION_MAX;
}

}
