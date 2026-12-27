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

#include "Effect.h"

#include <QAudio>
#include <QSet>
#include <QTimer>
#include <iostream>

namespace mmp {

/// The general volume goes from silence to the volume of each video as it is.
static const double MIN_PROJECT_VOLUME = 0.0;
static const double MAX_PROJECT_VOLUME = 1.0;
/// A value from 0 to 1 is shown in percent.
static const double PERCENT_DISPLAY_SCALE = 100.0;
/// The gain of a silenced project.
static const double SILENT_GAIN = 0.0;

/**
 * The gain of the project goes to a new value by small steps instead of jumping, so that muting
 * does not click in the loudspeakers. Qt applies a volume once per block of sound, about 43 ms
 * on GNU/Linux: a fade shorter than a few blocks is a jump. Measured on 9 December 2026, a cut
 * at once makes the waveform jump 7 times its normal step between two samples; a fade of
 * 160 ms, 2 times.
 */
static const int GAIN_FADE_MS = 160;
/// The time between two steps of the fade: shorter than a block, so that each block takes the
/// value of its moment.
static const int GAIN_FADE_STEP_MS = 10;
static const int GAIN_FADE_STEPS = GAIN_FADE_MS / GAIN_FADE_STEP_MS;

/// The general opacity goes from black to the output as it is.
static const double MIN_OUTPUT_OPACITY = 0.0;
static const double MAX_OUTPUT_OPACITY = 1.0;
/// The opacity of a blacked-out output.
static const double HIDDEN_OPACITY = 0.0;

MappingManager::MappingManager()
  : _links(new LinkTable),
    _cues(new MediaCues),
    _settings(new SettingGroup),
    _performance(false),
    _volume(MAX_PROJECT_VOLUME),
    _muted(false),
    _playedGain(MAX_PROJECT_VOLUME),
    _fadeTimer(new QTimer(this)),
    _outputOpacity(MAX_OUTPUT_OPACITY),
    _outputHidden(false),
    _playedOpacity(MAX_OUTPUT_OPACITY),
    _opacityFadeTimer(new QTimer(this)),
    _levelsLinked(false),
    _linkedOpacity(MAX_OUTPUT_OPACITY),
    _linkedVolume(MAX_PROJECT_VOLUME)
{
  _fadeTimer->setInterval(GAIN_FADE_STEP_MS);
  connect(_fadeTimer, &QTimer::timeout, this, &MappingManager::_stepFade);
  _opacityFadeTimer->setInterval(GAIN_FADE_STEP_MS);
  connect(_opacityFadeTimer, &QTimer::timeout, this, &MappingManager::_stepOpacityFade);
  _settings->setListener(this);
  _settings->addSetting(SettingInfo::boolean(ProjectLabels::PERFORMANCE, tr("Performance Mode"))
                        .description(tr("Whether the show is played: the shapes of the layers are locked against "
                                        "the mouse, the keyboard and controllers, and nothing can be added or deleted.")))
      ->bind([this]() { return QVariant(_performance); },
             [this](const QVariant& value) { setPerformanceMode(value.toBool()); return true; });

  _settings->addSetting(SettingInfo::number(ProjectLabels::VOLUME, tr("General Volume"))
                        .bounds(MIN_PROJECT_VOLUME, MAX_PROJECT_VOLUME)
                        .defaultValue(MAX_PROJECT_VOLUME)
                        .unit(SettingInfo::Percent)
                        .displayScale(PERCENT_DISPLAY_SCALE)
                        .description(tr("How loud the sound of all the videos plays, on the scale of a mixing "
                                        "desk. The volume of each video does not change.")))
      ->bind([this]() { return QVariant(_volume); },
             [this](const QVariant& value) { setVolume(value.toDouble()); return true; });

  // Never written: a project always opens with its sound.
  _settings->addSetting(SettingInfo::boolean(ProjectLabels::MUTED, tr("Mute All Sound"))
                        .defaultValue(false)
                        .notStored()
                        .description(tr("Silences the sound of all the videos; it comes back at the general "
                                        "volume.")))
      ->bind([this]() { return QVariant(_muted); },
             [this](const QVariant& value) { setMuted(value.toBool()); return true; });

  _settings->addSetting(SettingInfo::number(ProjectLabels::OUTPUT_OPACITY, tr("General Opacity"))
                        .bounds(MIN_OUTPUT_OPACITY, MAX_OUTPUT_OPACITY)
                        .defaultValue(MAX_OUTPUT_OPACITY)
                        .unit(SettingInfo::Percent)
                        .displayScale(PERCENT_DISPLAY_SCALE)
                        .description(tr("How bright the whole output is, from black to the image as it is. The "
                                        "editor keeps showing the whole image.")))
      ->bind([this]() { return QVariant(_outputOpacity); },
             [this](const QVariant& value) { setOutputOpacity(value.toDouble()); return true; });

  // Never written: a project always opens with its image.
  _settings->addSetting(SettingInfo::boolean(ProjectLabels::OUTPUT_HIDDEN, tr("Black Out the Output"))
                        .defaultValue(false)
                        .notStored()
                        .description(tr("Blacks out the whole output; it comes back at the general opacity. The "
                                        "editor keeps showing the image.")))
      ->bind([this]() { return QVariant(_outputHidden); },
             [this](const QVariant& value) { setOutputHidden(value.toBool()); return true; });

  // Declared after the two levels, so that reading a project sets them before linking them:
  // the levels read are those the link keeps the proportion of.
  _settings->addSetting(SettingInfo::boolean(ProjectLabels::LEVELS_LINKED, tr("Link Opacity and Volume"))
                        .defaultValue(false)
                        .description(tr("Moves the general opacity and the general volume together, for a fade "
                                        "to black of the image and of the sound at once.")))
      ->bind([this]() { return QVariant(_levelsLinked); },
             [this](const QVariant& value) { setLevelsLinked(value.toBool()); return true; });
}

void MappingManager::setVolume(double volume)
{
  // The sound moves alone, linked or not: linked, the image keeps leading it from its new level.
  _setVolume(volume);
  _keepLinkedProportion();
}

void MappingManager::_setVolume(double volume)
{
  volume = qBound(MIN_PROJECT_VOLUME, volume, MAX_PROJECT_VOLUME);
  if (volume == _volume)
    return;
  _volume = volume;
  _applyGain();
  _settings->find(ProjectLabels::VOLUME)->notifyChanged();
  emit volumeChanged(volume);
}

void MappingManager::setMuted(bool muted)
{
  if (muted == _muted)
    return;
  _muted = muted;
  _applyGain();
  _settings->find(ProjectLabels::MUTED)->notifyChanged();
  emit mutedChanged(muted);
}

double MappingManager::gain() const
{
  // Linked, the eye of the image cuts the sound too; the mute of the sound stays its own.
  return (_muted || (_levelsLinked && _outputHidden)) ? SILENT_GAIN : gainForVolume(_volume);
}

double MappingManager::gainForVolume(double volume)
{
  volume = qBound(MIN_PROJECT_VOLUME, volume, MAX_PROJECT_VOLUME);
  // The two ends are exact, whatever the rounding of the conversion.
  if (volume == MIN_PROJECT_VOLUME || volume == MAX_PROJECT_VOLUME)
    return volume;
  return QAudio::convertVolume(volume, QAudio::LogarithmicVolumeScale, QAudio::LinearVolumeScale);
}

double MappingManager::gainInDecibels(double gain)
{
  return QAudio::convertVolume(gain, QAudio::LinearVolumeScale, QAudio::DecibelVolumeScale);
}

QVector<double> MappingManager::fadeSteps(double from, double to)
{
  // Equal steps, the last one exactly on the target.
  QVector<double> steps;
  steps.reserve(GAIN_FADE_STEPS);
  for (int i = 1; i < GAIN_FADE_STEPS; i++)
    steps << from + (to - from) * i / GAIN_FADE_STEPS;
  steps << to;
  return steps;
}

void MappingManager::_applyGain()
{
  // A change during a fade starts a new one from where the sound is now: a fader that moves
  // is followed smoothly.
  _fadeSteps = fadeSteps(_playedGain, gain());
  _fadeTimer->start();
}

void MappingManager::_stepFade()
{
  if (_fadeSteps.isEmpty())
  {
    _fadeTimer->stop();
    return;
  }
  _playedGain = _fadeSteps.takeFirst();
  for (const Source::ptr& source : sourceVector)
    if (Video* video = qobject_cast<Video*>(source.data()))
      video->setProjectGain(_playedGain);
  if (_fadeSteps.isEmpty())
    _fadeTimer->stop();
}

void MappingManager::setOutputOpacity(double opacity)
{
  opacity = qBound(MIN_OUTPUT_OPACITY, opacity, MAX_OUTPUT_OPACITY);
  if (_levelsLinked)
    _setVolume(linkedLevel(opacity, _linkedOpacity, _linkedVolume));
  _setOutputOpacity(opacity);
}

void MappingManager::setOutputOpacityAlone(double opacity)
{
  _setOutputOpacity(opacity);
  _keepLinkedProportion();
}

void MappingManager::_keepLinkedProportion()
{
  _linkedOpacity = _outputOpacity;
  _linkedVolume = _volume;
}

void MappingManager::_setOutputOpacity(double opacity)
{
  opacity = qBound(MIN_OUTPUT_OPACITY, opacity, MAX_OUTPUT_OPACITY);
  if (opacity == _outputOpacity)
    return;
  _outputOpacity = opacity;
  _applyOpacity();
  _settings->find(ProjectLabels::OUTPUT_OPACITY)->notifyChanged();
  emit outputOpacityChanged(opacity);
}

void MappingManager::setOutputHidden(bool hidden)
{
  if (hidden == _outputHidden)
    return;
  _outputHidden = hidden;
  _applyOpacity();
  if (_levelsLinked)
    _applyGain();
  _settings->find(ProjectLabels::OUTPUT_HIDDEN)->notifyChanged();
  emit outputHiddenChanged(hidden);
}

double MappingManager::opacity() const
{
  return _outputHidden ? HIDDEN_OPACITY : _outputOpacity;
}

void MappingManager::setLevelsLinked(bool linked)
{
  if (linked == _levelsLinked)
    return;
  _levelsLinked = linked;
  _keepLinkedProportion();
  // A blackout already on cuts the sound once linked, and gives it back once unlinked.
  if (_outputHidden)
    _applyGain();
  _settings->find(ProjectLabels::LEVELS_LINKED)->notifyChanged();
  emit levelsLinkedChanged(linked);
}

double MappingManager::linkedLevel(double moved, double movedReference, double otherReference)
{
  // Nothing to keep the proportion of: the other follows the one that moves.
  if (movedReference <= 0.0)
    return qBound(0.0, moved, 1.0);
  return qBound(0.0, otherReference * moved / movedReference, 1.0);
}

void MappingManager::_applyOpacity()
{
  // As for the sound: a change during a fade goes on from where the output is now.
  _opacityFadeSteps = fadeSteps(_playedOpacity, opacity());
  _opacityFadeTimer->start();
}

void MappingManager::_stepOpacityFade()
{
  if (_opacityFadeSteps.isEmpty())
  {
    _opacityFadeTimer->stop();
    return;
  }
  _playedOpacity = _opacityFadeSteps.takeFirst();
  emit playedOpacityChanged(_playedOpacity);
  if (_opacityFadeSteps.isEmpty())
    _opacityFadeTimer->stop();
}

void MappingManager::setPerformanceMode(bool performance)
{
  if (performance == _performance)
    return;
  _performance = performance;
  _settings->find(ProjectLabels::PERFORMANCE)->notifyChanged();
  emit performanceModeChanged(performance);
}

bool MappingManager::canChangeGeometry(const MShape* shape, ChangeOrigin origin) const
{
  if (origin == ChangeOrigin::Osc || origin == ChangeOrigin::Mcp)
    return true;
  return !_performance && !(shape && shape->isLocked());
}

bool MappingManager::canChangeGeometry(const Layer* layer, ChangeOrigin origin) const
{
  if (origin == ChangeOrigin::Osc || origin == ChangeOrigin::Mcp)
    return true;
  return !_performance && !(layer && layer->isLocked());
}

Setting* MappingManager::linkWritableSetting(const LinkTarget& target) const
{
  Setting* setting = linkTargetSetting(target);
  if (!setting || !setting->info().isGeometry())
    return setting;
  const Layer* layer = target.element == LinkTarget::LayerElement ? layerMap.value(target.id).data() : nullptr;
  return canChangeGeometry(layer, ChangeOrigin::Link) ? setting : nullptr;
}

void MappingManager::resetSettings()
{
  for (SettingNode* node : _settings->children())
    if (node->kind() == SettingNode::SettingKind)
      static_cast<Setting*>(node)->reset();
}

void MappingManager::settingValueChanged(const QString& path, const QVariant& value)
{
  emit settingChanged(path, value);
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
  {
    video->setCueStore(_cues);
    // A video added now plays at the general volume, like the others.
    video->setProjectGain(_playedGain);
  }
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

  layerMap[layer->getId()] = layer;
  _attachLayer(layer);

  // A layer that comes back in its group (undoing its deletion) goes on top of the group;
  // any other goes on top of the stack.
  const Group::ptr group = layer->getGroup();
  const int groupIndex = group.isNull() ? -1 : _stackIndexOfGroup(group->getId());
  if (groupIndex >= 0 && groupMap.value(group->getId()) == group)
    _stack[groupIndex].layers.insert(0, layer);
  else
  {
    layer->_setGroup(Group::ptr());
    _stack.insert(0, StackEntry { Group::ptr(), { layer } });
  }
  _flattenStack(false);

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
    // The layer keeps its group, so that undoing its deletion puts it back in it.
    const int idx = _takeFromStack(layer);
    Q_ASSERT( idx != -1 );
    Q_UNUSED(idx);
    layerMap.remove(mappingId);
    layer->_groupAssigner = nullptr;
    layer->_depthMover = nullptr;
    _flattenStack(true);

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
  const Layer::ptr layer = layerMap.value(mappingId);
  const int idx = layer.isNull() ? -1 : int(layerVector.indexOf(layer));
  if (idx < 0 || toIndex < 0 || toIndex >= layerVector.size())
    return false;
  if (idx == toIndex)
    return true;

  const Group::ptr group = layer->getGroup();
  if (!group.isNull())
  {
    // A layer of a group stays in it: it moves among the layers of the group only.
    StackEntry& entry = _stack[_stackIndexOfGroup(group->getId())];
    const int first = int(layerVector.indexOf(entry.layers.first()));
    const int target = qBound(first, toIndex, first + int(entry.layers.size()) - 1);
    entry.layers.move(idx - first, target - first);
  }
  else
  {
    // A layer in no group goes over a whole group, never into it.
    _stack.removeAt(_stackIndexOfLayer(layer));
    int insertAt = 0;
    if (toIndex > idx)
      // Below the entry that holds the layer that ends up just above it.
      insertAt = _stackIndexOfRow(toIndex - 1) + 1;
    else
      // Above the entry that holds the layer whose place it takes.
      insertAt = _stackIndexOfRow(toIndex);
    _stack.insert(insertAt, StackEntry { Group::ptr(), { layer } });
  }
  _flattenStack(true);

  const int newIndex = int(layerVector.indexOf(layer));
  if (newIndex != idx)
    emit layerMoved(mappingId, idx, newIndex);
  return true;
}

bool MappingManager::layerIsSolo(const Layer::ptr& layer)
{
  const Group::ptr group = layer->getGroup();
  return layer->isSolo() || (!group.isNull() && group->isSolo());
}

bool MappingManager::layerEyeIsOpen(const Layer::ptr& layer)
{
  const Group::ptr group = layer->getGroup();
  return layer->isVisible() && (group.isNull() || group->isVisible());
}

QVector<Layer::ptr> MappingManager::getVisibleLayers() const
{
  QVector<Layer::ptr> visible;

  // First pass: check if one of the layers is in solo, or its group.
  bool hasSolo = false;
  for (const Layer::ptr& layer : layerVector)
  {
    if (layerIsSolo(layer))
    {
      hasSolo = true;
      break;
    }
  }

  // Second pass: fill the visible vector. Solo has priority over the eyes.
  for (const Layer::ptr& layer : layerVector)
  {
    if ((hasSolo && layerIsSolo(layer)) || (!hasSolo && layerEyeIsOpen(layer)))
      visible.push_back(layer);
  }

  return visible;
}

/// Returns true iff the mapping is visible.
bool MappingManager::layerIsVisible(Layer::ptr layer) const
{
  // Layers in solo are always visible.
  if (layerIsSolo(layer))
    return true;

  // Layers whose eye, or that of their group, is closed are not.
  if (!layerEyeIsOpen(layer))
    return false;

  // The eyes are open: the layer is shown unless another one is in solo.
  for (const Layer::ptr& other : layerVector)
  {
    if (layerIsSolo(other))
      return false;
  }
  return true;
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

  // A group without layers keeps its place at the top level of the stack.
  QVector<QPair<int, StackEntry>> emptyGroups;
  for (int i = 0; i < _stack.size(); i++)
    if (!_stack.at(i).group.isNull() && _stack.at(i).layers.isEmpty())
      emptyGroups.append({ i, _stack.at(i) });

  // Each other group takes the place of its topmost layer; its layers keep their new order.
  QVector<StackEntry> stack = _gatherGroups(ordered, [](const Layer::ptr& layer) { return layer->getGroup(); });
  for (const QPair<int, StackEntry>& empty : std::as_const(emptyGroups))
    stack.insert(qMin(empty.first, int(stack.size())), empty.second);

  _stack.swap(stack);
  _flattenStack(true);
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
  for (const Layer::ptr& layer : std::as_const(layerVector))
  {
    layer->_groupAssigner = nullptr;
    layer->_depthMover = nullptr;
  }
  sourceVector.clear();
  layerVector.clear();
  sourceMap.clear();
  layerMap.clear();
  _stack.clear();
  groupMap.clear();
  _outputResolution = QSize();
  _links->clear();
  _cues->clear();
  _unknownProjectKeys = QJsonObject();
  _unusableLinks = QJsonArray();
  // Unlinked first, so that putting each level back to its default does not move the other.
  setLevelsLinked(false);
  resetSettings();
}

Element::ptr MappingManager::linkTargetElement(const LinkTarget& target) const
{
  // The project is not an element: its settings are found by linkTargetSetting().
  if (target.element == LinkTarget::ProjectElement)
    return Element::ptr();
  if (target.element == LinkTarget::SourceElement)
    return sourceMap.value(target.id);
  if (target.element == LinkTarget::GroupElement)
    return groupMap.value(target.id);
  return layerMap.value(target.id);
}

Setting* MappingManager::linkTargetSetting(const LinkTarget& target) const
{
  if (target.element == LinkTarget::ProjectElement)
    return _settings->find(target.path);
  const Element::ptr element = linkTargetElement(target);
  return element ? element->settings()->find(target.path) : nullptr;
}

bool MappingManager::findSettingsOwner(const SettingGroup* root, LinkTarget::ElementKind* element, uid* id) const
{
  for (const Layer::ptr& layer : layerVector)
  {
    if (layer->settings() == root)
    {
      *element = LinkTarget::LayerElement;
      *id = layer->getId();
      return true;
    }
  }
  for (const Source::ptr& source : sourceVector)
  {
    if (source->settings() == root)
    {
      *element = LinkTarget::SourceElement;
      *id = source->getId();
      return true;
    }
  }
  for (const Group::ptr& group : groupMap)
  {
    if (group->settings() == root)
    {
      *element = LinkTarget::GroupElement;
      *id = group->getId();
      return true;
    }
  }
  return false;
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

bool MappingManager::moveEffectTo(LinkTarget::ElementKind from, uid fromId, uid effectId,
                                  LinkTarget::ElementKind to, uid toId, int index, int* fromIndex)
{
  const Element::ptr source = linkTargetElement(LinkTarget::of(from, fromId, QString()));
  const Element::ptr target = linkTargetElement(LinkTarget::of(to, toId, QString()));
  if (source.isNull() || target.isNull() || source->effectById(effectId).isNull())
    return false;
  if (source == target)
  {
    if (fromIndex)
      *fromIndex = int(source->effects().indexOf(source->effectById(effectId)));
    return source->moveEffect(effectId, index);
  }

  int rank = -1;
  const Effect::ptr effect = source->takeEffect(effectId, &rank);
  if (fromIndex)
    *fromIndex = rank;
  // The links name the element and the effect: the effect keeps its id, the element changes.
  QList<Link> links = takeEffectLinks(from, fromId, effectId);
  target->insertEffect(index, effect);
  for (Link& link : links)
  {
    link.target.element = to;
    link.target.id = toId;
    _links->add(link);
  }
  return true;
}

QVector<Group::ptr> MappingManager::getGroups() const
{
  QVector<Group::ptr> groups;
  for (const StackEntry& entry : _stack)
    if (!entry.group.isNull())
      groups.append(entry.group);
  return groups;
}

Group::ptr MappingManager::getGroupByName(const QString& name) const
{
  for (const Group::ptr& group : getGroups())
    if (group->getName() == name)
      return group;
  return Group::ptr();
}

QVector<Group::ptr> MappingManager::getGroupsByNameRegExp(const QString& namePattern) const
{
  QVector<Group::ptr> matched;
  const QRegularExpression regExp(QRegularExpression::wildcardToRegularExpression(namePattern));
  for (const Group::ptr& group : getGroups())
    if (regExp.match(group->getName()).hasMatch())
      matched.append(group);
  return matched;
}

QVector<Layer::ptr> MappingManager::getGroupLayers(uid groupId) const
{
  const int index = _stackIndexOfGroup(groupId);
  return index < 0 ? QVector<Layer::ptr>() : _stack.at(index).layers;
}

int MappingManager::getGroupDepth(uid groupId) const
{
  const int index = _stackIndexOfGroup(groupId);
  return index < 0 ? -1 : _layersAbove(index);
}

uid MappingManager::addGroup(Group::ptr group, int stackIndex)
{
  if (group.isNull() || groupMap.contains(group->getId()))
  {
    qWarning() << "A group that is null or already in the project is not added";
    return NULL_UID;
  }
  groupMap.insert(group->getId(), group);
  _stack.insert(qBound(0, stackIndex, int(_stack.size())), StackEntry { group, {} });
  emit stackChanged();
  return group->getId();
}

bool MappingManager::removeGroup(uid groupId)
{
  const int index = _stackIndexOfGroup(groupId);
  if (index < 0)
    return false;

  // Its layers take its place, in their order, out of any group.
  const StackEntry entry = _stack.takeAt(index);
  for (int i = 0; i < entry.layers.size(); i++)
    _stack.insert(index + i, StackEntry { Group::ptr(), { entry.layers.at(i) } });
  groupMap.remove(groupId);
  _flattenStack(false);
  for (const Layer::ptr& layer : entry.layers)
    layer->_setGroup(Group::ptr());
  emit stackChanged();
  return true;
}

bool MappingManager::setLayerGroup(uid layerId, uid groupId, int index)
{
  const Layer::ptr layer = layerMap.value(layerId);
  if (layer.isNull())
  {
    qWarning() << "No layer" << layerId << "to put in a group";
    return false;
  }
  const Group::ptr group = groupMap.value(groupId);
  if (groupId != NULL_UID && group.isNull())
  {
    qWarning() << "No group" << groupId << "to put the layer" << layerId << "in";
    return false;
  }
  if (layer->getGroup() == group)
    return true;

  const Group::ptr former = layer->getGroup();
  _takeFromStack(layer);
  if (group.isNull())
  {
    // Out of its group: just above it, so that it does not move far.
    _stack.insert(_stackIndexOfGroup(former->getId()), StackEntry { Group::ptr(), { layer } });
  }
  else
  {
    QVector<Layer::ptr>& layers = _stack[_stackIndexOfGroup(groupId)].layers;
    const int at = (index < 0) ? int(layers.size()) : qMin(index, int(layers.size()));
    layers.insert(at, layer);
  }
  _flattenStack(true);
  layer->_setGroup(group);
  emit stackChanged();
  return true;
}

void MappingManager::arrangeGroups(const QVector<QPair<Group::ptr, int>>& groups,
                                   const QHash<uid, uid>& layerGroups)
{
  groupMap.clear();
  for (const QPair<Group::ptr, int>& group : groups)
    groupMap.insert(group.first->getId(), group.first);

  // Each group takes the place of its topmost layer.
  const QMap<uid, Group::ptr> known = groupMap;
  _stack = _gatherGroups(layerVector, [&known, &layerGroups](const Layer::ptr& layer) {
    return known.value(layerGroups.value(layer->getId(), NULL_UID));
  });

  // A group without layers goes below the layers above it, after the groups without layers
  // placed there before it.
  for (const QPair<Group::ptr, int>& group : groups)
  {
    if (_stackIndexOfGroup(group.first->getId()) >= 0)
      continue;
    int at = 0;
    while (at < _stack.size())
    {
      const int above = _layersAbove(at);
      const bool emptyGroup = !_stack.at(at).group.isNull() && _stack.at(at).layers.isEmpty();
      if (above > group.second || (above == group.second && !emptyGroup))
        break;
      at++;
    }
    _stack.insert(at, StackEntry { group.first, {} });
  }

  _flattenStack(false);
  _assignGroups();
  emit stackChanged();
}

bool MappingManager::restoreStack(const QVector<StackEntry>& stack)
{
  // The same layers, each once: undo never adds nor removes one.
  QSet<Layer::ptr> layers;
  int count = 0;
  for (const StackEntry& entry : stack)
  {
    if (entry.group.isNull() && entry.layers.size() != 1)
      return false;
    for (const Layer::ptr& layer : entry.layers)
    {
      if (layerMap.value(layer->getId()) != layer)
        return false;
      layers.insert(layer);
      count++;
    }
  }
  if (count != layerMap.size() || layers.size() != count)
  {
    qWarning() << "A stack whose layers are not those of the project is not put back";
    return false;
  }
  if (stack == _stack)
    return true;

  groupMap.clear();
  for (const StackEntry& entry : stack)
    if (!entry.group.isNull())
      groupMap.insert(entry.group->getId(), entry.group);
  _stack = stack;
  _flattenStack(true);
  _assignGroups();
  emit stackChanged();
  return true;
}

bool MappingManager::placeLayers(const QVector<uid>& layerIds, uid groupId, int index)
{
  QVector<Layer::ptr> layers;
  for (uid layerId : layerIds)
  {
    const Layer::ptr layer = layerMap.value(layerId);
    if (layer.isNull())
    {
      qWarning() << "No layer" << layerId << "to place";
      return false;
    }
    if (!layers.contains(layer))
      layers.append(layer);
  }
  const Group::ptr group = groupMap.value(groupId);
  if (groupId != NULL_UID && group.isNull())
  {
    qWarning() << "No group" << groupId << "to place layers in";
    return false;
  }
  if (layers.isEmpty())
    return true;

  // The place, counted before the layers leave theirs: those above it no longer count.
  const int groupIndex = group.isNull() ? -1 : _stackIndexOfGroup(groupId);
  const int size = group.isNull() ? int(_stack.size()) : int(_stack.at(groupIndex).layers.size());
  int at = (index < 0 || index > size) ? size : index;
  for (int i = at - 1; i >= 0; i--)
  {
    if (group.isNull() ? (_stack.at(i).group.isNull() && layers.contains(_stack.at(i).layers.first()))
                       : layers.contains(_stack.at(groupIndex).layers.at(i)))
      at--;
  }

  for (const Layer::ptr& layer : std::as_const(layers))
    _takeFromStack(layer);
  if (group.isNull())
  {
    for (int i = 0; i < layers.size(); i++)
      _stack.insert(at + i, StackEntry { Group::ptr(), { layers.at(i) } });
  }
  else
  {
    QVector<Layer::ptr>& groupLayers = _stack[_stackIndexOfGroup(groupId)].layers;
    for (int i = 0; i < layers.size(); i++)
      groupLayers.insert(at + i, layers.at(i));
  }
  _flattenStack(true);
  _assignGroups();
  emit stackChanged();
  return true;
}

bool MappingManager::moveGroup(uid groupId, int index)
{
  const int from = _stackIndexOfGroup(groupId);
  if (from < 0)
    return false;
  int to = qBound(0, index, int(_stack.size()));
  if (to > from)
    to--;
  if (to == from)
    return true;
  _stack.move(from, to);
  _flattenStack(true);
  emit stackChanged();
  return true;
}

void MappingManager::_assignGroups()
{
  for (const StackEntry& entry : std::as_const(_stack))
    for (const Layer::ptr& layer : entry.layers)
      layer->_setGroup(entry.group);
}

QVector<MappingManager::StackEntry> MappingManager::_gatherGroups(
    const QVector<Layer::ptr>& layers, const std::function<Group::ptr(const Layer::ptr&)>& groupOf)
{
  QVector<StackEntry> stack;
  QHash<uid, int> groupEntries;
  for (const Layer::ptr& layer : layers)
  {
    const Group::ptr group = groupOf(layer);
    if (group.isNull())
      stack.append(StackEntry { Group::ptr(), { layer } });
    else if (groupEntries.contains(group->getId()))
      stack[groupEntries.value(group->getId())].layers.append(layer);
    else
    {
      groupEntries.insert(group->getId(), int(stack.size()));
      stack.append(StackEntry { group, { layer } });
    }
  }
  return stack;
}

void MappingManager::_flattenStack(bool renumberDepths)
{
  layerVector.clear();
  for (const StackEntry& entry : std::as_const(_stack))
    layerVector.append(entry.layers);
  if (renumberDepths)
    updateLayerDepths();
}

int MappingManager::_stackIndexOfLayer(const Layer::ptr& layer) const
{
  for (int i = 0; i < _stack.size(); i++)
    if (_stack.at(i).layers.contains(layer))
      return i;
  return -1;
}

int MappingManager::_stackIndexOfGroup(uid groupId) const
{
  for (int i = 0; i < _stack.size(); i++)
    if (!_stack.at(i).group.isNull() && _stack.at(i).group->getId() == groupId)
      return i;
  return -1;
}

int MappingManager::_stackIndexOfRow(int row) const
{
  int above = 0;
  for (int i = 0; i < _stack.size(); i++)
  {
    above += int(_stack.at(i).layers.size());
    if (row < above)
      return i;
  }
  return int(_stack.size());
}

int MappingManager::_layersAbove(int stackIndex) const
{
  int above = 0;
  for (int i = 0; i < stackIndex && i < _stack.size(); i++)
    above += int(_stack.at(i).layers.size());
  return above;
}

int MappingManager::_takeFromStack(const Layer::ptr& layer)
{
  const int index = _stackIndexOfLayer(layer);
  if (index < 0)
    return -1;
  if (_stack.at(index).group.isNull())
    _stack.removeAt(index);
  else
    _stack[index].layers.removeOne(layer);
  return index;
}

void MappingManager::_attachLayer(const Layer::ptr& layer)
{
  const uid layerId = layer->getId();
  layer->_groupAssigner = [this, layerId](uid groupId) { return setLayerGroup(layerId, groupId); };
  // A depth past the bottom of the stack moves the layer to the bottom.
  layer->_depthMover = [this, layerId](int depth) {
    return moveLayer(layerId, qBound(0, depth, int(layerVector.size()) - 1));
  };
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
