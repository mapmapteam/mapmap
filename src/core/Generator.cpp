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

/// Id of the row that shows the preset and the side of the image.
const char* const RESOLUTION_ROW = "resolution";

/// Returns the presets of the resolution, custom included, as the options of a Choice setting.
QList<SettingOption> resolutionOptions()
{
  QList<SettingOption> options;
  for (int side : RESOLUTION_PRESETS)
    options.append({ QString::number(side), Generator::tr("%1 × %1").arg(side) });
  options.append({ Generator::CUSTOM_RESOLUTION, Generator::tr("Custom") });
  return options;
}

} // namespace

Generator::Generator(uid id, int defaultSize)
  : Texture(id),
    _size(qBound(1, defaultSize, int(MAX_SIZE))),
    _customSize(0),
    _applyingPreset(false),
    _changed(true),
    _renderedFrame(0),
    _renderCount(0),
    _playedSeconds(0)
{
  SettingGroup* root = settings();
  root->describeDisplayRow(QLatin1String(RESOLUTION_ROW), tr("Resolution"));
  root->addSetting(SettingInfo::choice("resolution_preset", tr("Resolution Preset"), resolutionOptions())
                   .notStored()
                   .displayRow(QLatin1String(RESOLUTION_ROW))
                   .description(tr("Sets the side of the square image to a usual size; Custom brings back the last one typed.")))
      ->bind([this]() { return QVariant(_resolutionId); },
             [this](const QVariant& value) { _selectResolution(value.toString()); return true; });
  root->addSetting(SettingInfo::integer("resolution", tr("Resolution"))
                   .bounds(1, MAX_SIZE)
                   .defaultValue(_size)
                   .unit(SettingInfo::Pixels)
                   .formerId(QStringLiteral("width"))
                   .displayRow(QLatin1String(RESOLUTION_ROW))
                   .description(tr("The width and height of the square generated image, in pixels.")))
      ->bind([this]() { return QVariant(_size); },
             [this](const QVariant& value) { setResolution(value.toInt()); return true; });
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
  size = qBound(1, size, int(MAX_SIZE));
  if (size == _size)
    return;

  const int oldSize = _size;
  _size = size;
  _changed = true;
  if (!_applyingPreset)
    _followResolution();
  _emitPropertyChanged("resolution");
  if (Setting* preset = settings()->find("resolution_preset"))
    preset->notifyChanged();
  emit sizeChanged(int(getId()), oldSize, oldSize, size, size);
}

QString Generator::resolutionPreset() const
{
  for (int side : RESOLUTION_PRESETS)
    if (side == _size)
      return QString::number(side);
  return CUSTOM_RESOLUTION;
}

void Generator::_followResolution()
{
  _resolutionId = resolutionPreset();
  if (_resolutionId == CUSTOM_RESOLUTION)
    _customSize = _size;
}

void Generator::_selectResolution(const QString& id)
{
  if (id == CUSTOM_RESOLUTION)
  {
    // The resolution of the user's own, if any; otherwise the current one, to change.
    _resolutionId = CUSTOM_RESOLUTION;
    if (_customSize > 0)
    {
      _applyingPreset = true;
      setResolution(_customSize);
      _applyingPreset = false;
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
    return;
  }
}

void Generator::read(const QJsonObject& obj)
{
  Texture::read(obj);
  // The resolution read is the user's own only when it matches no preset.
  _customSize = 0;
  _followResolution();
}

QStringList Generator::_reservedKeys() const
{
  return Texture::_reservedKeys() << QStringLiteral("height");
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
  if (_image.render(QSize(_size, _size), [this]() { _render(); }))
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

ShaderGenerator::ShaderGenerator(uid id, int defaultSize)
  : Generator(id, defaultSize)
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
