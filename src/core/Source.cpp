/*
 * Source.cpp
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
 * (c) 2014-2016 Vasilis Liaskovitis
 * (c) 2016-2019 Dame Diongue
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

#include "Source.h"
#include <QDir>
#include <QRegularExpression>
#include "ProjectLabels.h"
#include "VideoImpl.h"
#include "VideoPlayerImpl.h"
#include "CameraImpl.h"
#include "Effect.h"
#include "EffectRenderer.h"
#include "FrameCounter.h"
#include "FrameStats.h"
#include "MediaCues.h"
#include "Util.h"
#include "YuvTexture.h"
#include <iostream>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QImageReader>
#include <QSettings>
#include <QTimer>

namespace mmp {

/// Factor between a value kept between 0 and 1 and the percentage shown to the user.
static const double PERCENT_DISPLAY_SCALE = 100.0;
/// Lowest audio volume of a video: silent.
static const double MIN_VOLUME = 0.0;
/// Highest audio volume of a video: as loud as the file.
static const double MAX_VOLUME = 1.0;
/// Volume of a new video: as loud as the file.
static const double DEFAULT_VOLUME = MAX_VOLUME;
/// Playback rate of a new image or video: normal speed.
static const double DEFAULT_RATE = 1.0;
/// Speed at the start of the slider of an image or a video: stopped.
static const double MIN_SLIDER_RATE = 0.0;
/// Speed at the end of the slider: twice the normal speed, so that the normal speed is in the
/// middle. A higher or a negative speed can still be typed.
static const double MAX_SLIDER_RATE = 2.0;
/// The display row of the settings of a cue, shown on one line.
static const char* const CUE_ROW = "cue";
/// The button of a cue that jumps to it, or places it when it is empty.
static const char* const CUE_GO = "go";
/// The button of a cue that places it where the video plays.
static const char* const CUE_SET = "set";
/// The button of a cue that removes it.
static const char* const CUE_CLEAR = "clear";
/// The precision of the moment of a cue, in seconds: a hundredth.
static const double CUE_TIME_STEP = 0.01;

UidAllocator Source::allocator;

QVector<GLuint> Texture::_orphanedTextures;
QMutex          Texture::_orphanedTexturesMutex;

void Texture::orphanTexture(GLuint id)
{
  QMutexLocker locker(&_orphanedTexturesMutex);
  _orphanedTextures.append(id);
}

void Texture::deleteOrphanedTextures()
{
  QMutexLocker locker(&_orphanedTexturesMutex);
  if (_orphanedTextures.isEmpty())
    return;
  glDeleteTextures((GLsizei) _orphanedTextures.size(), _orphanedTextures.constData());
  _orphanedTextures.clear();
}

Texture::~Texture()
{
  // A Texture is usually destroyed (e.g. when its source is removed) when no
  // GL context is current, so we cannot call glDeleteTextures here (issue
  // #229). Instead the id is queued and freed by deleteOrphanedTextures(),
  // which the renderer calls while a context is current.
  if (textureId != 0)
    orphanTexture(textureId);
  if (_effectImage)
    for (GLuint id : _effectImage->textureIds())
      orphanTexture(id);
}

void Texture::updateShown()
{
  const QList<Effect*> effects = activeEffects();
  // Asked before update(), which may take the change, as a generator drawing its image.
  const bool sourceChanged = needsRedraw();
  update();
  const quint64 frame = FrameCounter::current();
  if (sourceChanged && frame != _shownVersionFrame)
  {
    _shownVersion++;
    _shownVersionFrame = frame;
  }
  if (effects.isEmpty())
  {
    if (_showingEffect)
      _shownVersion++;
    _showingEffect = false;
    return;
  }

  if (!_effectImage)
  {
    _effectImage.reset(new EffectStackImage);
    _effectDue = true;
  }
  // Drawn by the first view that paints a frame; the others read it.
  if (sourceChanged && frame != _effectFrame)
    _effectDue = true;
  if (!_effectDue)
    return;

  _effectDue = false;
  _effectFrame = frame;
  const QSize size(getWidth(), getHeight());
  const bool showing = _effectImage->render(EffectInput::of(*this), effects, size, QSizeF(size));
  if (showing || _showingEffect)
    _shownVersion++;
  _showingEffect = showing;
}

void Texture::bindShown()
{
  if (_showingEffect)
    _effectImage->bind(_readsNearestPixel() ? IntermediateImage::NearestPixel : IntermediateImage::Smooth);
  else
    bind();
}

void Texture::releaseShown()
{
  if (!_showingEffect)
    release();
}

const YuvTexture* Texture::shownYuv() const
{
  return _showingEffect ? nullptr : boundYuv();
}

bool Texture::shownIsBottomUp() const
{
  // An image drawn by OpenGL.
  return _showingEffect ? true : isBottomUp();
}

int Texture::effectRenderCount() const
{
  return _effectImage ? _effectImage->renderCount() : 0;
}

int Texture::effectPassCount() const
{
  return _effectImage ? _effectImage->passCount() : 0;
}

int Texture::effectTextureCount() const
{
  return _effectImage ? int(_effectImage->textureIds().size()) : 0;
}

void Texture::update()
{
  if (textureId == 0)
  {
    glGenTextures(1, &textureId);
  }
}

void Texture::bind()
{
  glBindTexture(GL_TEXTURE_2D, textureId);
  uploadBits();

  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
  // Linear minification avoids shimmering when sources are drawn smaller.
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

void Texture::uploadBits()
{
  lockMutex();
  if (bitsHaveChanged())
    _uploadBitsLocked();
  unlockMutex();
}

void Texture::_uploadBitsLocked()
{
  const int width = getWidth();
  const int height = getHeight();
  const uchar* bits = getBits(); // Resets bitsHaveChanged() and may convert a YUV frame.
  Util::uploadTextureBits(width, height, getBitsFormat(), getBitsType(), bits,
                          _uploadedWidth, _uploadedHeight);
}

Texture::Texture(uid id) :
  Source(id),
  textureId(0),
  x(0),
  y(0),
  bitsChanged(false),
  _uploadedWidth(0),
  _uploadedHeight(0),
  _effectDue(true),
  _effectFrame(0),
  _showingEffect(false),
  _shownVersion(0),
  _shownVersionFrame(0)
{
  // The image of the effect is drawn again when the effect changes.
  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    if (path.startsWith(QLatin1String(ProjectLabels::EFFECT) + QLatin1Char('/')))
      _effectDue = true;
  });
  connect(this, &Element::effectsChanged, this, [this](uid) { _effectDue = true; });

  SettingGroup* root = settings();

  // Read-only: x and y are written by the project reader, see read().
  root->addSetting(SettingInfo::number("x", tr("X"))
                   .valueType(QMetaType::Float)
                   .readOnly().notStored().hidden()
                   .description(tr("The horizontal position of the top-left corner of the texture.")))
      ->bind([this]() { return QVariant(float(getX())); },
             [](const QVariant&) { return false; });

  root->addSetting(SettingInfo::number("y", tr("Y"))
                   .valueType(QMetaType::Float)
                   .readOnly().notStored().hidden()
                   .description(tr("The vertical position of the top-left corner of the texture.")))
      ->bind([this]() { return QVariant(float(getY())); },
             [](const QVariant&) { return false; });
}

bool Texture::isRelativeMediaPath(const QString& path)
{
  // A Windows drive or UNC path is absolute even when opened on Unix.
  static const QRegularExpression windowsPath(QStringLiteral(R"(^([A-Za-z]:[/\\]|\\\\))"));
  return QDir::isRelativePath(path) && !windowsPath.match(path).hasMatch();
}

void Texture::read(const QJsonObject& obj)
{
  Source::read(obj);
  if (obj.contains("x"))
    setX(obj["x"].toDouble());
  if (obj.contains("y"))
    setY(obj["y"].toDouble());
}

void Texture::write(QJsonObject& obj)
{
  Source::write(obj);
  obj["x"] = getX();
  obj["y"] = getY();
}

Source::Source(uid id)
  : Element(id, &allocator),
    _isPlaying(false),
    _playRequested(true)
{
}

void Source::setPlayRequested(bool requested)
{
  if (requested == _playRequested)
    return;
  _playRequested = requested;
  if (!requested)
    pause();
  if (settings()->find(ProjectLabels::PLAYING))
    _emitPropertyChanged(ProjectLabels::PLAYING);
}

Source::~Source()
{
  allocator.free(getId());
}

bool Source::canDrawEffect(const Effect& effect) const
{
  return effect.canDrawOnSource();
}

Image::Image(int id)
  : Texture(id),
    _rate(0),
    _currentFrame(0),
    _currentFrameReal(0.0),
    _prevTime(0),
    _bits(0)
  {
    _declareImageSettings();
    setRate(DEFAULT_RATE);
  }

Image::Image(const QString uri_, uid id)
  : Texture(id),
    _rate(0),
    _currentFrame(-1),
    _currentFrameReal(0.0),
    _prevTime(0),
    _bits(0)
  {
    _declareImageSettings();
    setUri(uri_);
    setRate(DEFAULT_RATE);
  }

void Image::_declareImageSettings()
{
  SettingGroup* root = settings();

  root->addSetting(SettingInfo::filePath(ProjectLabels::URI, tr("Image file"),
                                         tr("Image files (%1);;All files (*)").arg(MM::IMAGE_FILES_FILTER))
                   .description(tr("The image file shown by this source.")))
      ->bind([this]() { return QVariant(getUri()); },
             [this](const QVariant& value) {
               // The path is kept even when no image can be read from it, as when a project is read.
               setUri(value.toString());
               return true;
             });

  root->addSetting(SettingInfo::number("rate", tr("Speed"))
                   .defaultValue(DEFAULT_RATE)
                   .sliderRange(MIN_SLIDER_RATE, MAX_SLIDER_RATE)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT_DISPLAY_SCALE)
                   .description(tr("How fast an animated image plays; a negative speed plays it backwards.")))
      ->bind([this]() { return QVariant(getRate()); },
             [this](const QVariant& value) { setRate(value.toDouble()); return true; });
}

bool Image::setUri(const QString &uri)
{
  if (uri != _uri)
  {
    _uri = uri;
    build();
    _emitPropertyChanged("uri");
  }
  return !_images.isEmpty();
}

void Image::build()
{
  // Read all images and convert to RGBA for direct upload to OpenGL.
  QImageReader reader(_uri);
  _images.clear();
  for (int i = 0; i < reader.imageCount(); i++) {
    // Upload rows top-first, like video and camera frames (see
    // CameraImpl::CameraImpl()): the old mirror + 180-degree
    // rotation, a net vertical flip, made images appear upside-down.
    _images.push_back(reader.read().convertToFormat(QImage::Format_RGBA8888));
  }

  rewind();
}

void Image::update()
{
  // Allocate our own texture name (images used to share texture 0).
  Texture::update();

  if (isAnimation() && isPlaying())
  {
    // Compute the interval of time since last call to update().
    qreal currentTime = _elapsedTime();
    qreal diffTime = currentTime - _prevTime;

    // Update next frame.
    _currentFrameReal += diffTime * _rate * MM::DEFAULT_FRAMES_PER_SECOND;
    _currentFrameReal = wrapAround(_currentFrameReal, (qreal)_images.size());
    uint nextFrame = (int)_currentFrameReal;

    // If frame changed, update image bits pointer.
    if (nextFrame != _currentFrame)
    {
      _currentFrame = nextFrame;
      _bits = _images[_currentFrame].bits();
      bitsChanged = true;
    }

    // Reset previous time.
    _prevTime = currentTime;
  }
}

void Image::rewind()
{
  // Reset/restart everything.
  if (isAnimation())
  {
    _currentFrame     = 0;
    _currentFrameReal = 0.0;
    _prevTime         = 0;
    _timer.start();
  }
  _bits = _images.isEmpty() ? 0 : _images[0].bits();
  bitsChanged = true;
}

const uchar* Image::getBits() {
  bitsChanged = false;
  return _bits;
}

QIcon Image::getIcon() const
{
  static QFileIconProvider provider;

  if (!_images.isEmpty())
    // Create icon from image.
    return QIcon(QPixmap::fromImage(_images[0]).scaled(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE,
                                    Qt::IgnoreAspectRatio));
  else
    // Return default icon from filesystem.
    return provider.icon(QFileInfo(_uri));
}


void Image::setRate(double rate)
{
  if (rate != _rate)
  {
    _rate = rate;
    _emitPropertyChanged("rate");
  }
}

void Image::_doPlay()
{
  _prevTime = _elapsedTime();
}

/* Implementation of the Video class */
Video::Video(int id) : Video(VIDEO_URI, id)
{
}

Video::Video(VideoType type, int id) : Texture(id),
    _uri(""),
    _videoType(type),
    _impl(nullptr),
    _seekCount(0),
    _yuv(nullptr),
    _yuvActive(false),
    _cues(new MediaCues)
{
  switch (type) {
    case VIDEO_WEBCAM:
      _impl = new CameraImpl();
      break;
    case VIDEO_URI:
    default:
      _impl = new VideoPlayerImpl();
      break;
  }

  // Declared once _impl exists, before the setters below notify them.
  SettingGroup* root = settings();

  root->addSetting(SettingInfo::filePath(ProjectLabels::URI, tr("Source"),
                                         tr("Video files (%1);;All files (*)").arg(MM::VIDEO_FILES_FILTER))
                   .description(tr("The video file, or the camera, shown by this source.")))
      ->bind([this]() { return QVariant(getUri()); },
             [this](const QVariant& value) { return setUri(value.toString()); });

  root->addSetting(SettingInfo::number("rate", tr("Speed"))
                   .defaultValue(DEFAULT_RATE)
                   .sliderRange(MIN_SLIDER_RATE, MAX_SLIDER_RATE)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT_DISPLAY_SCALE)
                   .description(tr("How fast the video plays; at zero the image stops. A negative speed stops it too for now: the video cannot play backwards yet.")))
      ->bind([this]() { return QVariant(getRate()); },
             [this](const QVariant& value) { setRate(value.toDouble()); return true; });

  root->addSetting(SettingInfo::number("volume", tr("Volume"))
                   .bounds(MIN_VOLUME, MAX_VOLUME)
                   .defaultValue(DEFAULT_VOLUME)
                   .unit(SettingInfo::Percent)
                   .displayScale(PERCENT_DISPLAY_SCALE)
                   .description(tr("How loud the sound of the video plays.")))
      ->bind([this]() { return QVariant(getVolume()); },
             [this](const QVariant& value) { setVolume(value.toDouble()); return true; });

  // A camera cannot be sought, has no length and no sound.
  if (type != VIDEO_WEBCAM)
    _addPlaybackSettings();

  setRate(DEFAULT_RATE);
  setVolume(DEFAULT_VOLUME);
}

Video::Video(const QString uri_, VideoType type, double rate, uid id):
    Video(type, id)
{
  setRate(rate);
  setUri(uri_);
}

void Video::_addPlaybackSettings()
{
  SettingGroup* root = settings();

  root->addSetting(SettingInfo::boolean("muted", tr("Mute"))
                   .defaultValue(false)
                   .description(tr("Silences the sound of the video; its volume comes back when the sound does.")))
      ->bind([this]() { return QVariant(isMuted()); },
             [this](const QVariant& value) { setMuted(value.toBool()); return true; });

  root->addSetting(SettingInfo::boolean(ProjectLabels::PLAYING, tr("Play"))
                   .defaultValue(true)
                   .notStored()
                   .description(tr("Plays this video, or pauses it alone while the others play.")))
      ->bind([this]() { return QVariant(isPlayRequested()); },
             [this](const QVariant& value) { setPlayRequested(value.toBool()); return true; });

  // Changes at every image: hidden from the panel, which would redraw at that pace, and
  // notified only after a seek.
  root->addSetting(SettingInfo::number("position", tr("Position"))
                   .bounds(0.0, QVariant())
                   .unit(SettingInfo::Seconds)
                   .notStored()
                   .hidden()
                   .description(tr("The moment of the video being played; writing it moves there.")))
      ->bind([this]() { return QVariant(position()); },
             [this](const QVariant& value) { return seek(value.toDouble()); });

  root->addSetting(SettingInfo::number("duration", tr("Duration"))
                   .unit(SettingInfo::Seconds)
                   .readOnly()
                   .notStored()
                   .description(tr("How long the video lasts.")))
      ->bind([this]() { return QVariant(duration()); },
             [](const QVariant&) { return false; });

  // The duration is known once the video is loaded, and a seek kept until then is done.
  if (VideoPlayerImpl* player = dynamic_cast<VideoPlayerImpl*>(_impl))
  {
    connect(player, &VideoPlayerImpl::loaded, this, [this]() {
      _emitPropertyChanged("duration");
      _emitPropertyChanged("position");
    });
  }

  _addCueSettings();
  setCueStore(_cues);
}

void Video::_addCueSettings()
{
  SettingGroup* cues = settings()->addGroup(ProjectLabels::CUES);
  // Shown in the bottom section of the window, not with the other settings of the video.
  cues->setHiddenFromPanel(true);
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number)
  {
    SettingGroup* group = cues->addGroup(QString::number(number));
    // One row per cue, among those of the group of the cues, its number on its colour, as on
    // the pads of a controller.
    group->setInlineInPanel(true);
    group->setRowBadgeInPanel(QString::number(number));
    group->describeDisplayRow(QLatin1String(CUE_ROW), tr("Cue %1").arg(number));

    // Kept in the cues of the project, by file, not with the source.
    group->addSetting(SettingInfo::color(ProjectLabels::COLOR, tr("Colour"))
                      .defaultValue(MediaCues::defaultColor())
                      .notStored()
                      .displayRow(QLatin1String(CUE_ROW))
                      .description(tr("The colour of the cue.")))
        ->bind([this, number]() {
                 const QColor color = _cues->cue(_uri, number).color;
                 return QVariant(color.isValid() ? color : MediaCues::defaultColor());
               },
               [this, number](const QVariant& value) {
                 return _cues->setColor(_uri, number, value.value<QColor>());
               });

    group->addSetting(SettingInfo::text(ProjectLabels::NAME, tr("Name"))
                      .notStored()
                      .displayRow(QLatin1String(CUE_ROW))
                      .description(tr("The name of the cue, shown when it is reached.")))
        ->bind([this, number]() { return QVariant(_cues->cue(_uri, number).name); },
               [this, number](const QVariant& value) {
                 return _cues->setName(_uri, number, value.toString());
               });

    // Empty (an invalid value) while the cue is not placed: writing any time places it.
    group->addSetting(SettingInfo::number(ProjectLabels::TIME, tr("Time"))
                      .bounds(0.0, QVariant())
                      .step(CUE_TIME_STEP)
                      .unit(SettingInfo::Seconds)
                      .notStored()
                      .displayRow(QLatin1String(CUE_ROW))
                      .description(tr("The moment of the video where the cue is; empty while it is not placed.")))
        ->bind([this, number]() {
                 return _cues->hasCue(_uri, number) ? QVariant(_cues->cue(_uri, number).time) : QVariant();
               },
               [this, number](const QVariant& value) {
                 Cue moved = _cues->cue(_uri, number);
                 moved.time = value.toDouble();
                 return _cues->setCue(_uri, number, moved);
               });

    group->addSetting(SettingInfo::boolean(CUE_GO, tr("Go"))
                      .momentary()
                      .displayRow(QLatin1String(CUE_ROW))
                      .description(tr("Jumps to the cue and plays from there; places it where the video plays when it is empty.")))
        ->bind([]() { return QVariant(false); },
               [this, number](const QVariant& value) { return value.toBool() && goToCue(number); });

    group->addSetting(SettingInfo::boolean(CUE_SET, tr("Set"))
                      .momentary()
                      .displayRow(QLatin1String(CUE_ROW))
                      .description(tr("Places or moves the cue where the video plays.")))
        ->bind([]() { return QVariant(false); },
               [this, number](const QVariant& value) { return value.toBool() && placeCueHere(number); });

    group->addSetting(SettingInfo::boolean(CUE_CLEAR, tr("Clear"))
                      .momentary()
                      .displayRow(QLatin1String(CUE_ROW))
                      .description(tr("Removes the cue.")))
        ->bind([]() { return QVariant(false); },
               [this, number](const QVariant& value) {
                 return value.toBool() && _cues->clearCue(_uri, number);
               });
  }
}

void Video::setCueStore(QSharedPointer<MediaCues> cues)
{
  if (!cues || isCamera())
    return;
  disconnect(_cuesConnection);
  _cues = cues;
  _cuesConnection = connect(_cues.data(), &MediaCues::changed, this, [this](const QString& file) {
    if (file == MediaCues::fileKey(_uri))
      _showCues();
  });
  _showCues();
}

bool Video::goToCue(int number)
{
  if (isCamera() || !MediaCues::isValidNumber(number))
    return false;
  if (!_cues->hasCue(_uri, number))
    return placeCueHere(number);
  if (!seek(_cues->cue(_uri, number).time))
    return false;
  setPlayRequested(true);
  _cues->noteJump(_uri, number);
  return true;
}

bool Video::placeCueHere(int number)
{
  // Where the video plays is not known before it is loaded.
  if (isCamera() || _uri.isEmpty() || duration() <= 0.0)
    return false;
  return _cues->placeCue(_uri, number, position());
}

void Video::_showCues()
{
  SettingGroup* cues = settings()->findNode(ProjectLabels::CUES)
      ? static_cast<SettingGroup*>(settings()->findNode(ProjectLabels::CUES)) : nullptr;
  if (!cues)
    return;
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number)
  {
    const bool placed = _cues->hasCue(_uri, number);
    const QString prefix = QString::number(number) + QLatin1Char('/');
    // An empty cue can only be placed: "Go" and "Set" stay available.
    for (const char* id : { ProjectLabels::COLOR, ProjectLabels::NAME, ProjectLabels::TIME, CUE_CLEAR })
    {
      if (Setting* setting = cues->find(prefix + QLatin1String(id)))
      {
        setting->setAvailable(placed);
        setting->notifyChanged();
      }
    }
  }
}

// vertigo

Video::~Video()
{
  delete _impl;
  if (_yuv) {
    // No GL context is current here (see orphanTexture()).
    for (GLuint id : _yuv->textureIds())
      orphanTexture(id);
    delete _yuv;
  }
}

void Video::bind()
{
  lockMutex();
  const bool uploading = _impl->bitsHaveChanged();
  const bool measuring = uploading && FrameStats::isEnabled();
  const qint64 startNs = measuring ? FrameStats::now() : 0;

  if (uploading)
  {
    if (_impl->hasVideoFrame() && YuvTexture::isAvailable())
    {
      if (!_yuv)
        _yuv = new YuvTexture;
      _yuvActive = _yuv->upload(_impl->takeVideoFrame());
    }
    else
      _yuvActive = false; // RGB frame: uploaded below.
  }

  if (_yuvActive)
    _yuv->bind();
  else
  {
    glBindTexture(GL_TEXTURE_2D, textureId);
    // Taking the YUV frame cleared its change flag, even if the upload failed.
    if (uploading)
      _uploadBitsLocked();
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  }

  if (measuring)
  {
    // OpenGL works asynchronously: without glFinish() this only times
    // the sending of the commands, not the copy itself.
    if (FrameStats::isSynchronous())
      glFinish();
    const qint64 endNs = FrameStats::now();
    _impl->frameStats()->record(FrameStats::UPLOAD, endNs - startNs, endNs);
  }
  unlockMutex();
}

FrameStats* Video::frameStats() const
{
  return _impl->frameStats();
}

void Video::release()
{
  if (_yuvActive)
    _yuv->release();
}

/* Implementation of the Camera class */
Camera::Camera(int id) : Video(VIDEO_WEBCAM, id)
{
}

Camera::Camera(const QString deviceId, double rate, uid id):
    Video(deviceId, VIDEO_WEBCAM, rate, id)
{
}

bool Camera::isCaptureDeviceId(const QString& uri)
{
  if (uri.isEmpty())
    return false;

  for (const QCameraDevice& device : QMediaDevices::videoInputs())
  {
    if (QString::fromUtf8(device.id()) == uri)
      return true;
  }
  return false;
}

void Video::build()
{
  this->_impl->build();
}

int Video::getWidth() const
{
  int w = this->_impl->getWidth();
  return w > 0 ? w : DEFAULT_WIDTH;
}

int Video::getHeight() const
{
  int h = this->_impl->getHeight();
  return h > 0 ? h : DEFAULT_HEIGHT;
}

void Video::update() {
  _impl->update();
  Texture::update();
}

void Video::rewind()
{
  _impl->resetMovie();
}

void Video::releaseResources()
{
  // Release the capture device / media player but keep the impl object, so the
  // device is freed as soon as the source is removed (e.g. to let the same
  // camera be re-opened) without invalidating the source. See reacquireResources().
  if (_impl)
    _impl->unloadMovie();
}

void Video::reacquireResources()
{
  // Re-open using the stored URI/device id (set by loadMovie()).
  if (_impl)
    _impl->build();
}

void Video::lockMutex() {
  _impl->lockMutex();
}

void Video::unlockMutex() {
  _impl->unlockMutex();
}

const uchar* Video::getBits()
{
  return this->_impl->getBits();
}

bool Video::bitsHaveChanged() const
{
  return this->_impl->bitsHaveChanged();
}

GLenum Video::getBitsFormat() const
{
  GLenum format, type;
  Util::glUploadFormat(_impl->getFrameFormat(), format, type);
  return format;
}

GLenum Video::getBitsType() const
{
  GLenum format, type;
  Util::glUploadFormat(_impl->getFrameFormat(), format, type);
  return type;
}

void Video::setRate(double rate)
{
  if (rate != _impl->getRate())
  {
    _impl->setRate(rate);
    _emitPropertyChanged("rate");
  }
}

double Video::getRate() const
{
  return _impl->getRate();
}

void Video::setVolume(double volume)
{
  // The bounds are those of the setting.
  bool ok = false;
  const QVariant clean = settings()->find("volume")->sanitized(volume, &ok);
  if (!ok)
    return;
  volume = clean.toDouble();
  if (volume != _impl->getVolume())
  {
    _impl->setVolume(volume);
    _emitPropertyChanged("volume");
  }
}

double Video::getVolume() const
{
  return _impl->getVolume();
}

void Video::setMuted(bool muted)
{
  if (isCamera() || muted == _impl->isMuted())
    return;
  _impl->setMuted(muted);
  _emitPropertyChanged("muted");
}

bool Video::isMuted() const
{
  return _impl->isMuted();
}

void Video::setProjectGain(double gain)
{
  _impl->setProjectGain(gain);
}

double Video::playedVolume() const
{
  return _impl->playedVolume();
}

double Video::position() const
{
  return isCamera() ? 0.0 : double(_impl->position()) / MM::MILLISECONDS_PER_SECOND;
}

double Video::duration() const
{
  return isCamera() ? 0.0 : double(_impl->duration()) / MM::MILLISECONDS_PER_SECOND;
}

bool Video::seek(double seconds)
{
  if (isCamera() || !qIsFinite(seconds))
    return false;
  if (!_impl->seekTo(qint64(qRound64(seconds * MM::MILLISECONDS_PER_SECOND))))
    return false;
  _seekCount++;
  _emitPropertyChanged("position");
  return true;
}

bool Video::skip(double seconds)
{
  if (!qIsFinite(seconds))
    return false;
  return seek(position() + seconds);
}

bool Video::hasVideoSupport()
{
  return VideoImpl::hasVideoSupport();
}

bool Video::setUri(const QString &uri)
{
  QSettings settings;
  bool sameMediaSourceOSC = settings.value("oscSameMediaSource").toBool();
  // Check if we're actually changing the uri.
  // In some case with OSC message the user may need to allow
  // the same media source (uri)
  if (sameMediaSourceOSC || uri != _uri)
  {
    // Try to load movie.
    if (!_impl->loadMovie(uri))
    {
      qDebug() << "Cannot load movie " << uri << "." << Qt::endl;
      return false;
    }

    // Set uri.
    _uri = uri;

    // Show a generic icon right away. A real thumbnail (video files only) is
    // filled in below, asynchronously, once frames actually start arriving:
    // we cannot wait for it here without blocking the GUI thread, which is
    // also the thread Qt Multimedia needs free to deliver those frames.
    _setFallbackIcon();

    const int firstFrameMaxAttempts = FIRST_FRAME_TIMEOUT / THUMBNAIL_POLL_INTERVAL;
    const int thumbnailMaxAttempts  = ICON_TIMEOUT / THUMBNAIL_POLL_INTERVAL;

    if (_videoType == VIDEO_WEBCAM)
    {
      // No thumbnail to generate for a camera: just confirm the feed comes up.
      _pollForBits([this]() {
        emit frameSizeKnown(getId(), getWidth(), getHeight());
        emit iconChanged(getId());
      }, firstFrameMaxAttempts);
    }
    else
    {
      _pollForBits([this]() {
        // The first frame just arrived, so getWidth()/getHeight() now report
        // the real resolution instead of the DEFAULT_WIDTH/HEIGHT placeholder.
        emit frameSizeKnown(getId(), getWidth(), getHeight());

        // Try seeking to the middle of the movie for a representative frame, then go back
        // where the video was: at the start, or where a seek asked before it was loaded
        // sent it. A seek asked meanwhile is left alone.
        const qint64 positionBefore = _impl->position();
        const int seekCountBefore = _seekCount;
        auto goBack = [this, positionBefore, seekCountBefore]() {
          if (_seekCount == seekCountBefore)
            _impl->seekTo(positionBefore);
        };
        if (_impl->seekTo(0.5))
        {
          _pollForBits([this, goBack]() {
            if (!_generateThumbnail())
              qDebug() << "Could not generate thumbnail for " << _uri << ": using generic icon." << Qt::endl;
            goBack();
            emit iconChanged(getId());
          }, thumbnailMaxAttempts);
        }
        else
        {
          goBack();
          emit iconChanged(getId());
        }
      }, firstFrameMaxAttempts);
    }

    _emitPropertyChanged("uri");
    // The cues are those of the new file.
    _showCues();

    // Return success.
    return true;
  }

  return false;
}

void Video::_doPlay()
{
  _impl->setPlayState(true);
}

void Video::_doPause()
{
  _impl->setPlayState(false);
}

void Video::_setFallbackIcon()
{
  static QFileIconProvider provider;

  _icon = provider.icon(QFileInfo(_uri));
  if (_icon.isNull())
    _icon = (_videoType == VIDEO_WEBCAM) ? QIcon(":/add-camera") : QIcon(":/add-video");
}

void Video::_pollForBits(std::function<void()> onReady, int attemptsLeft)
{
  if (_impl->hasBits() && _impl->bitsHaveChanged())
  {
    onReady();
    return;
  }

  if (attemptsLeft <= 0)
  {
    qDebug() << "No bits coming for " << _uri << Qt::endl;
    return;
  }

  // Re-check shortly, giving the Qt event loop a chance to actually run and
  // deliver the frame we're waiting for.
  QTimer::singleShot(THUMBNAIL_POLL_INTERVAL, this, [this, onReady, attemptsLeft]() {
    _pollForBits(onReady, attemptsLeft - 1);
  });
}

bool Video::_generateThumbnail()
{
  // Assumes the caller (_pollForBits()'s onReady callback) has already
  // confirmed a fresh frame is available.
  // Copy the frame without consuming it (getBits() would reset
  // bitsHaveChanged() and delay the first texture upload).
  QImage thumbnail = _impl->getFrameImage();
  if (thumbnail.isNull())
    return false;

  // Generate icon.
  _icon = QIcon(QPixmap::fromImage(thumbnail).scaled(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE,
                                                     Qt::IgnoreAspectRatio));

  return true;
}

}
