/*
 * Generator.cpp
 *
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


#include "Generator.h"

#include "FrameCounter.h"

#include <QDebug>
#include <QHash>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>

namespace mmp {

namespace {

/// Milliseconds in a second.
const double MS_PER_SECOND = 1000.0;

/// Attribute location of the position of a vertex.
const int POSITION_LOCATION = 0;

/// Number of components of a position (x, y).
const int POSITION_SIZE = 2;

/// Two triangles covering the whole target, in clip coordinates.
const GLfloat FULL_TARGET[] = {
  -1, -1,   1, -1,   1, 1,
  -1, -1,   1,  1,  -1, 1,
};

/// Number of vertices of FULL_TARGET.
const int N_FULL_TARGET_VERTICES = int(sizeof(FULL_TARGET) / (POSITION_SIZE * sizeof(GLfloat)));

const char* VERTEX_SHADER =
  "#version 120\n"
  "attribute vec2 position;\n"
  "varying vec2 isf_FragNormCoord;\n"
  "void main() {\n"
  "  isf_FragNormCoord = position * 0.5 + 0.5;\n"
  "  gl_Position = vec4(position, 0.0, 1.0);\n"
  "}\n";

const char* FRAGMENT_HEADER =
  "#version 120\n"
  "uniform float TIME;\n"
  "uniform vec2 RENDERSIZE;\n"
  "varying vec2 isf_FragNormCoord;\n";

/// Copies the texture of unit 0, pixel for pixel when it has the size of the target.
const char* COPY_SHADER =
  "#version 120\n"
  "uniform sampler2D image;\n"
  "varying vec2 isf_FragNormCoord;\n"
  "void main() { gl_FragColor = texture2D(image, isf_FragNormCoord); }\n";

/// The OpenGL objects of the generators in a group of shared contexts.
struct GroupResources
{
  /// Programs by kind of generator; null when the shader did not build.
  QHash<QString, QOpenGLShaderProgram*> programs;
  QOpenGLBuffer* fullTarget = nullptr;
  /// Copies an image as it is (see COPY_SHADER), made on first use.
  QOpenGLShaderProgram* copy = nullptr;
};

/// Returns the resources of the current context's group, made on first use.
GroupResources* currentResources()
{
  static QHash<QOpenGLContextGroup*, GroupResources> resources;

  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (!context)
    return nullptr;
  QOpenGLContextGroup* group = context->shareGroup();

  auto found = resources.find(group);
  if (found != resources.end())
    return &found.value();

  GroupResources& made = resources[group];
  made.fullTarget = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
  if (made.fullTarget->create())
  {
    made.fullTarget->bind();
    made.fullTarget->allocate(FULL_TARGET, int(sizeof(FULL_TARGET)));
    made.fullTarget->release();
  }
  QObject::connect(group, &QObject::destroyed, [group]() {
    // The OpenGL objects die with the group; just forget the wrappers.
    resources.remove(group);
  });
  return &made;
}

/// Returns the GLSL type of a setting passed to a shader, or an empty text when it cannot be.
QString glslType(SettingInfo::Type type)
{
  switch (type) {
  case SettingInfo::Number:  return QStringLiteral("float");
  case SettingInfo::Integer: return QStringLiteral("int");
  case SettingInfo::Boolean: return QStringLiteral("bool");
  case SettingInfo::Color:   return QStringLiteral("vec4");
  default:                   return QString();
  }
}

} // namespace

const QString Generator::CUSTOM_RESOLUTION = QStringLiteral("custom");

namespace {

/// Sides of the presets of the resolution, in pixels.
const int RESOLUTION_PRESETS[] = { 256, 512, 1024, 2048, 4096 };

/// Id of the row that shows the size of the image, and its preset when the image is square.
const char* const RESOLUTION_ROW = "resolution";

/// Id of the row of the preset of a rectangular image.
const char* const PRESET_ROW = "resolution_preset";

/// Id of the side of a square image, and the former id of the width and the height.
const char* const RESOLUTION_ID = "resolution";

/// Ids of the width and the height of a rectangular image, and the former id of the side.
const char* const WIDTH_ID = "width";
const char* const HEIGHT_ID = "height";

/// Id of the link between the width and the height.
const char* const LINKED_ID = "resolution_linked";

/// Returns the presets of the resolution, custom included, as the options of a Choice setting.
/// Beside the width and the height, a preset is named by its side alone, to keep the row narrow.
QList<SettingOption> resolutionOptions(Generator::ImageShape shape)
{
  QList<SettingOption> options;
  for (int side : RESOLUTION_PRESETS)
    options.append({ QString::number(side), shape == Generator::RectangularImage
                                            ? QString::number(side)
                                            : Generator::tr("%1 × %1").arg(side) });
  options.append({ Generator::CUSTOM_RESOLUTION, Generator::tr("Custom") });
  return options;
}

/// Returns a side kept within 1 and Generator::MAX_SIZE.
int boundedSide(int side)
{
  return qBound(1, side, int(Generator::MAX_SIZE));
}

} // namespace

Generator::Generator(uid id, int defaultSize, ImageShape shape)
  : Texture(id),
    _shape(shape),
    _width(boundedSide(defaultSize)),
    _height(boundedSide(defaultSize)),
    _linked(true),
    _linkedRatio(1.0),
    _reading(false),
    _applyingPreset(false),
    _changed(true),
    _renderedFrame(0),
    _renderCount(0),
    _playedSeconds(0)
{
  SettingGroup* root = settings();
  root->describeDisplayRow(QLatin1String(RESOLUTION_ROW), tr("Resolution"));
  if (shape == RectangularImage)
  {
    // The menu has a row of its own: with the width and the height, the row would be wider
    // than the panel.
    _declareRectangularSize(root);
    root->describeDisplayRow(QLatin1String(PRESET_ROW), tr("Preset"));
    _declarePreset(root, shape, QLatin1String(PRESET_ROW));
  }
  else
  {
    _declarePreset(root, shape, QLatin1String(RESOLUTION_ROW));
    root->addSetting(SettingInfo::integer(RESOLUTION_ID, tr("Resolution"))
                     .bounds(1, MAX_SIZE)
                     .defaultValue(_width)
                     .unit(SettingInfo::Pixels)
                     .formerId(QLatin1String(WIDTH_ID))
                     .displayRow(QLatin1String(RESOLUTION_ROW))
                     .description(tr("The width and height of the square generated image, in pixels.")))
        ->bind([this]() { return QVariant(_width); },
               [this](const QVariant& value) { setResolution(value.toInt()); return true; });
  }
  _followResolution();

  // Any change of setting may change the image, but those of its effects, which are drawn
  // after it (see Texture::updateShown()).
  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    if (path.startsWith(QLatin1String(ProjectLabels::EFFECT) + QLatin1Char('/')))
      return;
    _changed = true;
    if (path == QLatin1String("name"))
      _frameStats.setName(getName());
  });
}

void Generator::_declarePreset(SettingGroup* root, ImageShape shape, const QString& rowId)
{
  root->addSetting(SettingInfo::choice("resolution_preset", tr("Resolution Preset"), resolutionOptions(shape))
                   .notStored()
                   .displayRow(rowId)
                   .description(shape == RectangularImage
                                ? tr("Sets the width and height of the image to a usual square size; Custom brings back the last size typed.")
                                : tr("Sets the side of the square image to a usual size; Custom brings back the last one typed.")))
      ->bind([this]() { return QVariant(_resolutionId); },
             [this](const QVariant& value) { _selectResolution(value.toString()); return true; });
}

void Generator::_declareRectangularSize(SettingGroup* root)
{
  // An image of one side before the width and the height: both read it.
  root->addSetting(SettingInfo::integer(WIDTH_ID, tr("Width"))
                   .bounds(1, MAX_SIZE)
                   .defaultValue(_width)
                   .unit(SettingInfo::Pixels)
                   .formerId(QLatin1String(RESOLUTION_ID))
                   .displayRow(QLatin1String(RESOLUTION_ROW))
                   .description(tr("The width of the generated image, in pixels.")))
      ->bind([this]() { return QVariant(_width); },
             [this](const QVariant& value) { _setWidth(value.toInt()); return true; });
  root->addSetting(SettingInfo::boolean(LINKED_ID, tr("Link Width and Height"))
                   .defaultValue(true)
                   .notStored()
                   .linkToggle()
                   .displayRow(QLatin1String(RESOLUTION_ROW))
                   .description(tr("Keeps the proportions of the image when its width or height changes.")))
      ->bind([this]() { return QVariant(_linked); },
             [this](const QVariant& value) { setSizeLinked(value.toBool()); return true; });
  root->addSetting(SettingInfo::integer(HEIGHT_ID, tr("Height"))
                   .bounds(1, MAX_SIZE)
                   .defaultValue(_height)
                   .unit(SettingInfo::Pixels)
                   .formerId(QLatin1String(RESOLUTION_ID))
                   .displayRow(QLatin1String(RESOLUTION_ROW))
                   .description(tr("The height of the generated image, in pixels.")))
      ->bind([this]() { return QVariant(_height); },
             [this](const QVariant& value) { _setHeight(value.toInt()); return true; });
}

Generator::~Generator()
{
  // No context is current here: the textures are freed later.
  for (GLuint id : _image.textureIds())
    orphanTexture(id);
}

void Generator::bind()
{
  _image.bind();
}

void Generator::setResolution(int size)
{
  setImageSize(size, size);
}

void Generator::setImageSize(int width, int height)
{
  width = boundedSide(width);
  height = _shape == SquareImage ? width : boundedSide(height);
  if (width == _width && height == _height)
    return;

  const int oldWidth = _width;
  const int oldHeight = _height;
  _width = width;
  _height = height;
  _changed = true;
  if (!_applyingPreset)
    _followResolution();
  if (_shape == SquareImage)
  {
    _emitPropertyChanged(RESOLUTION_ID);
  }
  else
  {
    if (width != oldWidth)
      _emitPropertyChanged(WIDTH_ID);
    if (height != oldHeight)
      _emitPropertyChanged(HEIGHT_ID);
  }
  if (Setting* preset = settings()->find("resolution_preset"))
    preset->notifyChanged();
  emit sizeChanged(int(getId()), oldWidth, oldHeight, width, height);
}

void Generator::setSizeLinked(bool linked)
{
  if (_shape == SquareImage || linked == _linked)
    return;
  _linked = linked;
  _linkedRatio = double(_height) / _width;
  _emitPropertyChanged(LINKED_ID);
}

void Generator::_setWidth(int width)
{
  width = boundedSide(width);
  if (_linked && !_reading && !_applyingPreset)
    setImageSize(width, qRound(width * _linkedRatio));
  else
    setImageSize(width, _height);
}

void Generator::_setHeight(int height)
{
  height = boundedSide(height);
  if (_linked && !_reading && !_applyingPreset)
    setImageSize(qRound(height / _linkedRatio), height);
  else
    setImageSize(_width, height);
}

QString Generator::resolutionPreset() const
{
  if (_width != _height)
    return CUSTOM_RESOLUTION;
  for (int side : RESOLUTION_PRESETS)
    if (side == _width)
      return QString::number(side);
  return CUSTOM_RESOLUTION;
}

void Generator::_followResolution()
{
  _resolutionId = resolutionPreset();
  if (_resolutionId == CUSTOM_RESOLUTION)
    _customSize = QSize(_width, _height);
}

void Generator::_selectResolution(const QString& id)
{
  if (id == CUSTOM_RESOLUTION)
  {
    // The size of the user's own, if any; otherwise the current one, to change.
    _resolutionId = CUSTOM_RESOLUTION;
    if (_customSize.isValid() && !_customSize.isEmpty())
    {
      _applyingPreset = true;
      setImageSize(_customSize.width(), _customSize.height());
      _applyingPreset = false;
      if (_linked)
        _linkedRatio = double(_height) / _width;
    }
    return;
  }
  for (int side : RESOLUTION_PRESETS)
  {
    if (id != QString::number(side))
      continue;
    _resolutionId = id;
    _applyingPreset = true;
    setResolution(side);
    _applyingPreset = false;
    // A square preset makes the proportions those of a square.
    _linkedRatio = 1.0;
    return;
  }
}

void Generator::read(const QJsonObject& obj)
{
  _reading = true;
  Texture::read(obj);
  _reading = false;
  // The size read is the user's own only when it matches no preset.
  _customSize = QSize();
  _followResolution();
  if (_shape == RectangularImage)
  {
    // The link is not saved: a square is linked, a rectangle is not.
    const bool linked = (_width == _height);
    if (linked != _linked)
    {
      _linked = linked;
      _emitPropertyChanged(LINKED_ID);
    }
    _linkedRatio = double(_height) / _width;
  }
}

QStringList Generator::_reservedKeys() const
{
  if (_shape == RectangularImage)
    return Texture::_reservedKeys();
  return Texture::_reservedKeys() << QLatin1String(HEIGHT_ID);
}

void Generator::update()
{
  // Drawn by the first view that paints a frame; the others read it.
  const quint64 frame = FrameCounter::current();
  const bool due = _changed || _renderCount == 0 ||
                   (isAnimated() && isPlaying() && frame != _renderedFrame);
  if (!due)
    return;

  if (_renderCount == 0)
  {
    _frameStats.setName(getName());
    _frameStats.setPath(tr("%1 generator, drawn on the GPU").arg(generatorName()));
  }

  const bool measuring = FrameStats::isEnabled();
  const qint64 startNs = measuring ? FrameStats::now() : 0;

  _changed = false;
  _renderedFrame = frame;
  if (_image.render(QSize(_width, _height), [this]() { _render(); }))
    _renderCount++;

  if (measuring)
  {
    // OpenGL works asynchronously: without glFinish() this only times the
    // sending of the commands, not the drawing itself.
    if (FrameStats::isSynchronous())
      QOpenGLContext::currentContext()->functions()->glFinish();
    const qint64 endNs = FrameStats::now();
    _frameStats.record(FrameStats::RENDER, endNs - startNs, endNs);
  }
}

void Generator::rewind()
{
  _playedSeconds = 0;
  if (_playTimer.isValid())
    _playTimer.restart();
  _changed = true;
}

double Generator::time() const
{
  return _playedSeconds + (_playTimer.isValid() ? _playTimer.elapsed() / MS_PER_SECOND : 0);
}

void Generator::_doPlay()
{
  if (!_playTimer.isValid())
    _playTimer.start();
}

void Generator::_doPause()
{
  if (_playTimer.isValid())
  {
    _playedSeconds += _playTimer.elapsed() / MS_PER_SECOND;
    _playTimer.invalidate();
  }
}

ShaderGenerator::ShaderGenerator(uid id, int defaultSize, ImageShape shape)
  : Generator(id, defaultSize, shape)
{
}

QString ShaderGenerator::_programKey() const
{
  return QString::fromLatin1(metaObject()->className());
}

void ShaderGenerator::_addShaderInput(const QString& id)
{
  Setting* setting = settings()->find(id);
  if (!setting || glslType(setting->info().type()).isEmpty())
  {
    qWarning() << "The setting" << id << "cannot be an input of a shader.";
    return;
  }
  _shaderInputs.append(id);
}

QOpenGLShaderProgram* ShaderGenerator::_program()
{
  GroupResources* resources = currentResources();
  if (!resources)
    return nullptr;

  // One program per kind of generator.
  const QString kind = _programKey();
  auto found = resources->programs.constFind(kind);
  if (found != resources->programs.constEnd())
    return found.value();

  QString fragment = QString::fromLatin1(FRAGMENT_HEADER);
  for (const QString& id : std::as_const(_shaderInputs))
    fragment += QStringLiteral("uniform %1 %2;\n").arg(glslType(settings()->find(id)->info().type()), id);
  fragment += _extraUniforms();
  fragment += _fragmentShader();

  QOpenGLShaderProgram* program = new QOpenGLShaderProgram;
  program->bindAttributeLocation("position", POSITION_LOCATION);
  if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, VERTEX_SHADER) ||
      !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment) ||
      !program->link())
  {
    qWarning() << "The generator" << generatorName() << "cannot be drawn: its shader does not build:"
               << program->log();
    delete program;
    program = nullptr;
  }
  resources->programs.insert(kind, program);
  return program;
}

void ShaderGenerator::_render()
{
  QOpenGLShaderProgram* program = _program();
  if (!program)
    return;

  program->bind();
  _setUniforms(program);
  _drawFullTarget(program);
  program->release();
}

void ShaderGenerator::_setUniforms(QOpenGLShaderProgram* program)
{
  program->setUniformValue("TIME", GLfloat(time()));
  program->setUniformValue("RENDERSIZE", QSizeF(getWidth(), getHeight()));
  for (const QString& id : std::as_const(_shaderInputs))
  {
    const Setting* setting = settings()->find(id);
    const QVariant value = setting->effectiveValue();
    const QByteArray name = id.toLatin1();
    switch (setting->info().type()) {
    case SettingInfo::Number:  program->setUniformValue(name.constData(), GLfloat(value.toDouble())); break;
    case SettingInfo::Integer: program->setUniformValue(name.constData(), GLint(value.toInt())); break;
    case SettingInfo::Boolean: program->setUniformValue(name.constData(), GLint(value.toBool())); break;
    case SettingInfo::Color:   program->setUniformValue(name.constData(), value.value<QColor>()); break;
    default: break;
    }
  }
  _setExtraUniforms(program);
}

void ShaderGenerator::_drawFullTarget(QOpenGLShaderProgram* program)
{
  GroupResources* resources = currentResources();
  if (!resources || !resources->fullTarget->isCreated())
    return;

  resources->fullTarget->bind();
  program->enableAttributeArray(POSITION_LOCATION);
  program->setAttributeBuffer(POSITION_LOCATION, GL_FLOAT, 0, POSITION_SIZE);
  QOpenGLContext::currentContext()->functions()->glDrawArrays(GL_TRIANGLES, 0, N_FULL_TARGET_VERTICES);
  program->disableAttributeArray(POSITION_LOCATION);
  resources->fullTarget->release();
}

void ShaderGenerator::_drawCopy()
{
  GroupResources* resources = currentResources();
  if (!resources)
    return;
  if (!resources->copy)
  {
    resources->copy = new QOpenGLShaderProgram;
    resources->copy->bindAttributeLocation("position", POSITION_LOCATION);
    if (!resources->copy->addShaderFromSourceCode(QOpenGLShader::Vertex, VERTEX_SHADER) ||
        !resources->copy->addShaderFromSourceCode(QOpenGLShader::Fragment, COPY_SHADER) ||
        !resources->copy->link())
      qWarning() << "The shader that copies an image does not build:" << resources->copy->log();
  }
  if (!resources->copy->isLinked())
    return;
  resources->copy->bind();
  resources->copy->setUniformValue("image", 0);
  _drawFullTarget(resources->copy);
  resources->copy->release();
}

} // namespace mmp
