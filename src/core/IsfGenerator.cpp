/*
 * IsfGenerator.cpp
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

#include "IsfGenerator.h"

#include "FrameStats.h"

#include "IsfUniforms.h"

#include <QDateTime>
#include <QJsonArray>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QPixmap>
#include <QPointF>
#include <QVector4D>

#include <cmath>
#include <cstring>

namespace mmp {

namespace {

/// Key of the hash of the shader file in project files.
const char* const SHADER_HASH_KEY = "shader_hash";

/// Smallest side of the copy of the image made for the icon, in pixels: twice the icon,
/// for screens of high density.
const int ICON_SOURCE_SIDE = 2 * MM::MAPPING_LIST_ICON_SIZE;

/// Seconds in a minute, in an hour.
const int SECONDS_PER_MINUTE = 60;
const int SECONDS_PER_HOUR = 3600;

/// Milliseconds in a second.
const double MS_PER_SECOND = 1000.0;

/// The values ISF gives every shader, besides TIME and RENDERSIZE (see ShaderGenerator).
const char* const ISF_UNIFORMS =
  "uniform float TIMEDELTA;\n"
  "uniform int FRAMEINDEX;\n"
  "uniform int PASSINDEX;\n"
  "uniform vec4 DATE;\n";

/// Names of the size of the image of the generator, in the calculations of the sizes of
/// the images of the passes.
const char* const WIDTH_VARIABLE = "WIDTH";
const char* const HEIGHT_VARIABLE = "HEIGHT";

/// Number of values of a viewport: x, y, width, height.
const int N_VIEWPORT_VALUES = 4;

/// Highest speed of a simulation: twice the rate of its file.
const double MAX_SIMULATION_SPEED = 2.0;

/// Factor between a speed and the percentage shown.
const double PERCENT_SCALE = 100.0;

/// Tolerance when the values of inputs are compared with a preset.
const double PRESET_TOLERANCE = 1e-6;

/// Seconds of simulation after which the icon of a simulation is taken: its start, drops or
/// noise, rarely looks like what it becomes.
const double ICON_SIMULATION_SECONDS = 2.0;

/// Name of the input that gives the start of a simulation drawn by chance.
const char* const SEED_INPUT = "seed";

} // namespace

const char* const IsfGenerator::SPEED_SETTING = "speed";
const char* const IsfGenerator::RESET_SETTING = "reset";
const char* const IsfGenerator::STEP_SETTING = "step";

IsfGenerator::IsfGenerator(const ShaderPtr& shader, uid id, const InputHook& beforeInput)
  : ShaderGenerator(id, DEFAULT_SIZE, shader->hasRectangularImage() ? RectangularImage : SquareImage),
    _shader(shader),
    _warnedAboutPasses(false),
    _generation(0),
    _startDue(true),
    _clearDue(false),
    _stepsDue(0),
    _lastRenderTime(0),
    _iconDue(true)
{
  SettingGroup* root = settings();
  // Reset and Step, when the file puts them into one of its groups.
  QStringList placedButtons;
  if (_shader->keepsState())
  {
    _clock.setRate(_shader->simulation().rate);
    placedButtons = _addSimulationSettings(root);
  }
  int order = 0;
  for (const IsfShader::Group& group : _shader->groups())
    root->describeDisplayGroup(group.id, group.label, order++, group.collapsed);
  for (const IsfShader::Input& input : _shader->inputs())
  {
    // Points have no text form: this class reads and writes them (see read()).
    if (beforeInput)
      beforeInput(root, input.name);
    SettingInfo info = input.setting;
    if (input.type == IsfShader::Point2D)
      info.notStored();
    // Reset and Step go before the first button of their group.
    if (input.type == IsfShader::Event)
      for (const QString& button : QStringList(placedButtons))
        if (_shader->simulation().buttonGroups.value(button) == input.setting.displayGroup())
        {
          _addSimulationButton(root, button);
          placedButtons.removeAll(button);
        }
    Setting* setting = root->addSetting(info);
    // A choice with presets: it shows what its inputs match, and sets them when chosen.
    if (!input.presets.isEmpty() && setting)
    {
      const QString name = input.name;
      _presets.insert(name, PresetState());
      setting->bind([this, name]() { return QVariant(_presets.value(name).shown); },
                    [this, name](const QVariant& value) {
                      if (const IsfShader::Input* choice = _input(name))
                        _selectPreset(*choice, value.toString());
                      return true;
                    });
    }
    // A button: pressed, it waits for the next drawing.
    if (input.type == IsfShader::Event && setting)
    {
      const QString name = input.name;
      setting->bind([]() { return QVariant(false); },
                    [this, name](const QVariant& value) {
                      if (value.toBool() && !_pressedEvents.contains(name))
                        _pressedEvents << name;
                      if (value.toBool())
                        _requestRedraw();
                      return true;
                    });
    }
  }

  // Or at the end of their group, which has none.
  for (const QString& button : std::as_const(placedButtons))
    _addSimulationButton(root, button);

  _generators.resize(int(_shader->generators().size()));
  for (int i = 0; i < _generators.size(); i++)
    _generators[i].rate = _rateOf(_shader->generators().at(i));

  // The inputs set by presets are declared: each choice shows what their defaults match.
  for (const IsfShader::Input& input : _shader->inputs())
    if (_presets.contains(input.name))
      _followPreset(input);

  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    // A choice with presets follows its inputs, however they were changed, except while it
    // sets them itself.
    for (const IsfShader::Input& input : _shader->inputs())
    {
      if (!_presets.contains(input.name) || _presets.value(input.name).applying)
        continue;
      bool sets = false;
      for (const QMap<QString, QVariant>& preset : input.presets)
        sets = sets || preset.contains(path);
      if (!sets)
        continue;
      _followPreset(input);
      if (Setting* choice = settings()->find(input.name))
        choice->notifyChanged();
    }
  });

  connect(this, &Element::settingChanged, this, [this](uid, const QString& path) {
    // The effects of the source are not in its icon.
    if (path.startsWith(QLatin1String(ProjectLabels::EFFECT) + QLatin1Char('/')))
      return;
    // Neither does the pace of a simulation change how it looks.
    if (_shader->keepsState() && (path == QLatin1String(SPEED_SETTING) || path == QLatin1String(STEP_SETTING)))
      return;
    _iconDue = true;
    // Another seed is another start.
    if (_shader->keepsState() && path == QLatin1String(SEED_INPUT))
      _restart();
    // A generator keeps the value it reached when its speed or direction changes.
    for (int i = 0; i < _generators.size(); i++)
    {
      const IsfShader::Generator& generator = _shader->generators().at(i);
      if (generator.rate.toString() == path || generator.reverse.toString() == path)
        _advanceGenerator(i);
    }
  });
}

QStringList IsfGenerator::_addSimulationSettings(SettingGroup* root)
{
  auto taken = [this](const QString& name) {
    for (const IsfShader::Input& input : _shader->inputs())
      if (input.name == name)
        return true;
    return false;
  };

  if (!taken(QLatin1String(SPEED_SETTING)))
    root->addSetting(SettingInfo::number(SPEED_SETTING, tr("Speed"))
                     .bounds(0.0, MAX_SIMULATION_SPEED)
                     .defaultValue(1.0)
                     .unit(SettingInfo::Percent)
                     .displayScale(PERCENT_SCALE)
                     .description(tr("How fast the simulation advances; at 0 % it stops, and Step advances it "
                                     "one generation at a time.")));

  QStringList placed;
  for (const QString& button : { QString(RESET_SETTING), QString(STEP_SETTING) })
  {
    if (taken(button))
      continue;
    if (_shader->simulation().buttonGroups.contains(button))
      placed << button;
    else
      _addSimulationButton(root, button);
  }
  return placed;
}

void IsfGenerator::_addSimulationButton(SettingGroup* root, const QString& name)
{
  const bool resets = name == QLatin1String(RESET_SETTING);
  SettingInfo info = resets
    ? SettingInfo::boolean(RESET_SETTING, tr("Reset")).description(tr("Starts the simulation again from its start."))
    : SettingInfo::boolean(STEP_SETTING, tr("Step"))
        .description(tr("Advances the simulation by one generation: to watch it closely, at a Speed of 0 % "
                        "or very low. At full speed, one more among hundreds a second does not show."));
  info.momentary();
  const QString group = _shader->simulation().buttonGroups.value(name);
  if (!group.isEmpty())
    info.displayGroup(group);
  Setting* button = root->addSetting(info);
  if (!button)
    return;
  button->bind([]() { return QVariant(false); },
               [this, resets](const QVariant& value) {
                 if (!value.toBool())
                   return true;
                 if (resets)
                   _restart();
                 else
                 {
                   _stepsDue++;
                   _requestRedraw();
                 }
                 return true;
               });
}

const IsfShader::Input* IsfGenerator::_input(const QString& name) const
{
  for (const IsfShader::Input& input : _shader->inputs())
    if (input.name == name)
      return &input;
  return nullptr;
}

QString IsfGenerator::_ownValuesOption(const IsfShader::Input& choice)
{
  const QList<SettingOption> options = choice.setting.options();
  for (int i = 0; i < choice.presets.size(); i++)
    if (choice.presets.at(i).isEmpty())
      return options.value(i).id;
  return QString();
}

QMap<QString, QVariant> IsfGenerator::_presetValues(const IsfShader::Input& choice) const
{
  QMap<QString, QVariant> values;
  for (const QMap<QString, QVariant>& preset : choice.presets)
    for (auto it = preset.constBegin(); it != preset.constEnd(); ++it)
      if (const Setting* setting = settings()->find(it.key()))
        values.insert(it.key(), setting->value());
  return values;
}

void IsfGenerator::_setPresetValues(const IsfShader::Input& choice, const QMap<QString, QVariant>& values)
{
  _presets[choice.name].applying = true;
  for (auto it = values.constBegin(); it != values.constEnd(); ++it)
    if (Setting* setting = settings()->find(it.key()))
      setting->setValue(it.value());
  _presets[choice.name].applying = false;
}

bool IsfGenerator::_matches(const QVariant& value, const QVariant& preset)
{
  if (preset.metaType().id() == QMetaType::QPointF)
  {
    const QPointF point = value.toPointF();
    const QPointF wanted = preset.toPointF();
    return std::fabs(point.x() - wanted.x()) < PRESET_TOLERANCE && std::fabs(point.y() - wanted.y()) < PRESET_TOLERANCE;
  }
  return std::fabs(value.toDouble() - preset.toDouble()) < PRESET_TOLERANCE;
}

QString IsfGenerator::matchingPreset(const QString& choiceName) const
{
  const IsfShader::Input* choice = _input(choiceName);
  if (!choice || choice->presets.isEmpty())
    return QString();
  const QMap<QString, QVariant> values = _presetValues(*choice);
  const QList<SettingOption> options = choice->setting.options();
  for (int i = 0; i < choice->presets.size(); i++)
  {
    const QMap<QString, QVariant>& preset = choice->presets.at(i);
    bool matches = !preset.isEmpty();
    for (auto it = preset.constBegin(); it != preset.constEnd() && matches; ++it)
      matches = values.contains(it.key()) && _matches(values.value(it.key()), it.value());
    if (matches)
      return options.value(i).id;
  }
  return _ownValuesOption(*choice);
}

void IsfGenerator::_selectPreset(const IsfShader::Input& choice, const QString& optionId)
{
  const QList<SettingOption> options = choice.setting.options();
  for (int i = 0; i < choice.presets.size(); i++)
  {
    if (options.value(i).id != optionId)
      continue;
    PresetState& state = _presets[choice.name];
    if (!choice.presets.at(i).isEmpty())
      _setPresetValues(choice, choice.presets.at(i));
    else if (!state.ownValues.isEmpty())
      // The values of the user's own, if any; otherwise the current ones, to change.
      _setPresetValues(choice, state.ownValues);
    state.shown = optionId;
    return;
  }
}

void IsfGenerator::_followPreset(const IsfShader::Input& choice)
{
  PresetState& state = _presets[choice.name];
  state.shown = matchingPreset(choice.name);
  if (state.shown == _ownValuesOption(choice))
    state.ownValues = _presetValues(choice);
}

void IsfGenerator::_restart()
{
  // The icon waits for the new start to grow.
  _iconDue = true;
  _generation = 0;
  _startDue = true;
  _clearDue = true;
  _stepsDue = 0;
  _clock.reset();
  _requestRedraw();
}

double IsfGenerator::_speed() const
{
  // The speed of the file, when it has an input of that name, is its own: not this one.
  for (const IsfShader::Input& input : _shader->inputs())
    if (input.name == QLatin1String(SPEED_SETTING))
      return 1.0;
  const Setting* speed = settings()->find(QLatin1String(SPEED_SETTING));
  return speed ? speed->effectiveValue().toDouble() : 1.0;
}

IsfGenerator::~IsfGenerator()
{
  // No context is current here: the textures are freed later.
  for (GLuint id : _passImages.textureIds())
    orphanTexture(id);
}

bool IsfGenerator::isAnimated() const
{
  // An image kept from one frame to the next changes at each frame.
  if (_shader->readsTime() || _shader->keepsState())
    return true;
  for (const IsfShader::Generator& generator : _shader->generators())
    if (_rateOf(generator) != 0)
      return true;
  return false;
}

double IsfGenerator::_rateOf(const IsfShader::Generator& generator) const
{
  // A parameter is a value, or the name of an input.
  auto valueOf = [this](const QVariant& parameter) -> QVariant {
    if (parameter.typeId() == QMetaType::QString)
    {
      const Setting* setting = settings()->find(parameter.toString());
      return setting ? setting->effectiveValue() : QVariant();
    }
    return parameter;
  };
  const double given = valueOf(generator.rate).toDouble();
  double rate = given;
  switch (generator.rateUnit) {
  case IsfShader::CyclesPerSecond: rate = given; break;
  // A period of 0 would be infinitely fast: it stops instead.
  case IsfShader::SecondsPerCycle: rate = given > 0 ? 1.0 / given : 0.0; break;
  case IsfShader::CyclesPerMinute: rate = given / SECONDS_PER_MINUTE; break;
  }
  rate *= _rateFactor(generator.name);
  return valueOf(generator.reverse).toBool() ? -rate : rate;
}

void IsfGenerator::_advanceGenerator(int index)
{
  GeneratorState& state = _generators[index];
  const double now = time();
  const double advance = (now - state.time) * state.rate;
  if (_shader->generators().at(index).type == IsfShader::Animator)
    state.phase.advance(advance);
  else
    state.value += advance;
  state.time = now;
  state.rate = _rateOf(_shader->generators().at(index));
}

void IsfGenerator::_advanceGenerators()
{
  for (int i = 0; i < _generators.size(); i++)
    _advanceGenerator(i);
}

double IsfGenerator::_valueOf(int index) const
{
  const GeneratorState& state = _generators.at(index);
  const IsfShader::Generator& generator = _shader->generators().at(index);
  return generator.type == IsfShader::Animator ? state.phase.wave(generator.shape) : state.value;
}

double IsfGenerator::generatorValue(const QString& name) const
{
  for (int i = 0; i < _generators.size(); i++)
    if (_shader->generators().at(i).name == name)
      return _valueOf(i);
  return 0;
}

void IsfGenerator::rewind()
{
  ShaderGenerator::rewind();
  if (_shader->keepsState())
    _restart();
  _lastRenderTime = 0;
  for (int i = 0; i < _generators.size(); i++)
  {
    _generators[i] = GeneratorState();
    _generators[i].rate = _rateOf(_shader->generators().at(i));
  }
}

QString IsfGenerator::_programKey() const
{
  // Two versions of a file, such as one edited while MapMap runs, are two programs.
  return _shader->id() + QLatin1Char('#') + _shader->hash();
}

QString IsfGenerator::_fragmentShader() const
{
  return IsfUniforms::readImages(_shader->code(), *_shader);
}

QString IsfGenerator::_extraUniforms() const
{
  QString uniforms = QString::fromLatin1(ISF_UNIFORMS) + IsfUniforms::declarations(*_shader) +
                     IsfUniforms::imageDeclarations(*_shader);
  for (const IsfShader::Generator& generator : _shader->generators())
    uniforms += QStringLiteral("uniform float %1;\n").arg(generator.name);
  // Generators of other types stay at 0.
  for (const QString& name : _shader->ignoredGenerators())
    uniforms += QStringLiteral("const float %1 = 0.0;\n").arg(name);
  return uniforms;
}

void IsfGenerator::_setExtraUniforms(QOpenGLShaderProgram* program)
{
  const double now = time();
  program->setUniformValue("TIMEDELTA", GLfloat(now - _lastRenderTime));
  program->setUniformValue("FRAMEINDEX", GLint(renderCount()));
  _lastRenderTime = now;

  // Year, month, day, and seconds since midnight, as ISF says.
  const QDateTime date = QDateTime::currentDateTime();
  const QTime clock = date.time();
  program->setUniformValue("DATE", QVector4D(float(date.date().year()), float(date.date().month()),
                                             float(date.date().day()),
                                             float(clock.hour() * SECONDS_PER_HOUR + clock.minute() * SECONDS_PER_MINUTE
                                                   + clock.second() + clock.msec() / MS_PER_SECOND)));

  IsfUniforms::set(program, *_shader, settings(), _pressedEvents);

  for (int i = 0; i < _generators.size(); i++)
  {
    _advanceGenerator(i);
    program->setUniformValue(_shader->generators().at(i).name.toLatin1().constData(), GLfloat(_valueOf(i)));
  }

  // A button pressed is true for one frame; in a simulation, for one generation (see
  // _renderPasses()).
  if (!_shader->keepsState() && !_pressedEvents.isEmpty())
  {
    _pressedEvents.clear();
    // Drawn again at the next frame, without the event, even when nothing moves.
    _requestRedraw();
  }
}

void IsfGenerator::_render()
{
  if (_shader->passes().size() == 1 && _shader->buffers().isEmpty())
    ShaderGenerator::_render();
  else
    _renderPasses();
}

QVector<PassImages::Format> IsfGenerator::_passFormats(const QSize& imageSize) const
{
  GLint maxSide = 0;
  QOpenGLContext::currentContext()->functions()->glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSide);

  // A size is a calculation on the size of the image of the generator and on the inputs.
  QHash<QString, double> values = IsfUniforms::numberValues(*_shader, settings());
  values.insert(QLatin1String(WIDTH_VARIABLE), imageSize.width());
  values.insert(QLatin1String(HEIGHT_VARIABLE), imageSize.height());
  auto sideOf = [&](const IsfExpression& expression, int imageSide) {
    if (expression.isEmpty())
      return imageSide;
    // A calculation may give anything: a pixel at least, and what the graphics card draws at most.
    const double side = expression.evaluate(values);
    if (!std::isfinite(side) || side < 1)
      return 1;
    return int(qMin(std::floor(side), double(maxSide > 0 ? maxSide : MAX_SIZE)));
  };

  QVector<PassImages::Format> formats;
  for (const IsfShader::Buffer& buffer : _shader->buffers())
  {
    PassImages::Format format;
    format.size = QSize(sideOf(buffer.width, imageSize.width()), sideOf(buffer.height, imageSize.height()));
    format.isFloat = buffer.isFloat;
    format.persistent = buffer.persistent;
    format.wrap = buffer.textureWrap;
    formats.append(format);
  }
  return formats;
}

void IsfGenerator::_renderPasses()
{
  QOpenGLContext* context = QOpenGLContext::currentContext();
  QOpenGLShaderProgram* program = _program();
  if (!context || !program)
    return;
  QOpenGLFunctions* gl = context->functions();

  // The image of the generator, which IntermediateImage has bound: the last pass draws into it.
  GLint imageFramebuffer = 0;
  gl->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &imageFramebuffer);
  GLint imageViewport[N_VIEWPORT_VALUES] = { 0, 0, 0, 0 };
  gl->glGetIntegerv(GL_VIEWPORT, imageViewport);
  const QSize imageSize(getWidth(), getHeight());

  const QList<IsfShader::Buffer>& buffers = _shader->buffers();
  GLint maxUnits = 0;
  gl->glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &maxUnits);
  if (buffers.size() > maxUnits)
  {
    if (!_warnedAboutPasses)
      qWarning().noquote() << QStringLiteral("The generator %1 reads %2 images: this graphics card reads %3 at most.")
                              .arg(generatorName()).arg(buffers.size()).arg(maxUnits);
    _warnedAboutPasses = true;
    return;
  }

  // Framebuffers are not shared between contexts: one for this drawing.
  GLuint framebuffer = 0;
  gl->glGenFramebuffers(1, &framebuffer);
  bool remadeKept = false;
  const bool prepared = _passImages.prepare(_passFormats(imageSize), framebuffer, &remadeKept);
  // A kept image made again is empty: the simulation starts again.
  if (remadeKept && _shader->keepsState() && _generation > 0)
    _restart();
  if (prepared && _clearDue)
    _passImages.clear(framebuffer);
  _clearDue = false;
  if (prepared)
  {
    program->bind();
    _setUniforms(program);
    // Each image is read from its own texture unit, the unit of its rank.
    for (int i = 0; i < buffers.size(); i++)
    {
      const QByteArray name = buffers.at(i).name.toLatin1();
      program->setUniformValue(name.constData(), GLint(i));
      program->setUniformValue(QByteArray("_" + name + "_imgSize").constData(), QSizeF(_passImages.size(i)));
    }

    const QList<IsfShader::Pass>& passes = _shader->passes();
    auto drawPass = [&](int p) {
      int target = -1;
      for (int i = 0; i < buffers.size(); i++)
        if (buffers.at(i).name == passes.at(p).target)
          target = i;

      // Every image read as it was last drawn; an image that is not kept is never read
      // by the pass that draws into it, which would read and write the same texture: it
      // reads an empty image instead.
      for (int i = 0; i < buffers.size(); i++)
      {
        gl->glActiveTexture(GLenum(GL_TEXTURE0 + i));
        if (i == target && !buffers.at(i).persistent)
          _passImages.bindEmptyForReading();
        else
          _passImages.bindForReading(i);
      }
      gl->glActiveTexture(GL_TEXTURE0);

      program->setUniformValue("PASSINDEX", GLint(p));
      if (target >= 0)
      {
        gl->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        if (!_passImages.attachForDrawing(target))
          return;
        const QSize size = _passImages.size(target);
        gl->glViewport(0, 0, size.width(), size.height());
        program->setUniformValue("RENDERSIZE", QSizeF(size));
      }
      else
      {
        gl->glBindFramebuffer(GL_FRAMEBUFFER, GLuint(imageFramebuffer));
        gl->glViewport(imageViewport[0], imageViewport[1], imageViewport[2], imageViewport[3]);
        program->setUniformValue("RENDERSIZE", QSizeF(imageSize));
      }
      _drawFullTarget(program);
      if (target >= 0)
        _passImages.finishDrawing(target);
    };

    // A generation is the passes up to the last one that draws into a kept image; the
    // passes after it show. Without a kept image, every pass shows.
    int lastGenerationPass = -1;
    for (int p = 0; p < passes.size(); p++)
      for (const IsfShader::Buffer& buffer : buffers)
        if (buffer.persistent && buffer.name == passes.at(p).target)
          lastGenerationPass = p;

    if (_shader->keepsState())
    {
      // Generation 0 lays out the start, whatever the speed; then the generations due, and
      // those asked for with Step.
      const int due = _clock.advance(time(), _speed());
      int generations = _startDue ? 1 : due;
      _startDue = false;
      generations += _stepsDue;
      _stepsDue = 0;
      if (FrameStats::isEnabled())
        frameStats()->recordGenerations(generations);

      const double step = _clock.step();
      program->setUniformValue("TIMEDELTA", GLfloat(step));
      for (int g = 0; g < generations; g++)
      {
        program->setUniformValue("FRAMEINDEX", GLint(_generation));
        program->setUniformValue("TIME", GLfloat(_generation * step));
        // An event is true during the first generation only.
        if (g == 1)
          for (const QString& name : std::as_const(_pressedEvents))
            program->setUniformValue(name.toLatin1().constData(), GLint(false));
        for (int p = 0; p <= lastGenerationPass; p++)
          drawPass(p);
        _generation++;
      }

      // The passes that show see the last generation, and no event.
      program->setUniformValue("FRAMEINDEX", GLint(qMax(_generation - 1, 0)));
      program->setUniformValue("TIME", GLfloat(qMax(_generation - 1, 0) * step));
      for (const QString& name : std::as_const(_pressedEvents))
        program->setUniformValue(name.toLatin1().constData(), GLint(false));
      if (generations > 0)
        _pressedEvents.clear();
    }
    for (int p = lastGenerationPass + 1; p < passes.size(); p++)
      drawPass(p);
    program->release();

    for (int i = 0; i < buffers.size(); i++)
    {
      gl->glActiveTexture(GLenum(GL_TEXTURE0 + i));
      gl->glBindTexture(GL_TEXTURE_2D, 0);
    }
    gl->glActiveTexture(GL_TEXTURE0);

    // The last pass drew into one of the images: it is the image of the generator.
    const QString& last = passes.last().target;
    gl->glBindFramebuffer(GL_FRAMEBUFFER, GLuint(imageFramebuffer));
    gl->glViewport(imageViewport[0], imageViewport[1], imageViewport[2], imageViewport[3]);
    for (int i = 0; i < buffers.size(); i++)
      if (!last.isEmpty() && buffers.at(i).name == last)
      {
        _passImages.bindForReading(i);
        _drawCopy();
        gl->glBindTexture(GL_TEXTURE_2D, 0);
      }
  }
  else if (!_warnedAboutPasses)
  {
    qWarning().noquote() << QStringLiteral("The images of the passes of the generator %1 cannot be made.")
                            .arg(generatorName());
    _warnedAboutPasses = true;
  }

  gl->glBindFramebuffer(GL_FRAMEBUFFER, GLuint(imageFramebuffer));
  gl->glViewport(imageViewport[0], imageViewport[1], imageViewport[2], imageViewport[3]);
  gl->glDeleteFramebuffers(1, &framebuffer);
}

void IsfGenerator::update()
{
  ShaderGenerator::update();
  // A small mipmap level, read once the image is drawn after a change of setting; for a
  // simulation, once it has run for a while, the first image standing in until then.
  if (!_iconDue || renderCount() == 0)
    return;
  const bool grown = !_shader->keepsState() || _generation * _clock.step() >= ICON_SIMULATION_SECONDS;
  if (grown || _icon.isNull())
  {
    _captureIcon();
    _iconDue = !grown;
  }
}

void IsfGenerator::_captureIcon()
{
  _iconDue = false;

  // The smallest mipmap level that is still at least ICON_SOURCE_SIDE wide.
  int level = 0;
  for (int side = resolution(); side / 2 >= ICON_SOURCE_SIDE; side /= 2)
    level++;

  bind();
  GLint width = 0;
  GLint height = 0;
  glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_WIDTH, &width);
  glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_HEIGHT, &height);
  if (width > 0 && height > 0)
  {
    QImage bottomUp(width, height, QImage::Format_RGBA8888);
    glGetTexImage(GL_TEXTURE_2D, level, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp.bits());
    // OpenGL gives the bottom row first. Copied row by row: QImage::mirrored() is deprecated
    // by recent versions of Qt, and flipped() is missing from older ones.
    _icon = QImage(bottomUp.size(), bottomUp.format());
    for (int y = 0; y < height; y++)
      memcpy(_icon.scanLine(y), bottomUp.constScanLine(height - 1 - y), size_t(_icon.bytesPerLine()));
  }
  release();
  emit iconChanged(getId());
}

QIcon IsfGenerator::getIcon() const
{
  if (_icon.isNull())
  {
    QPixmap empty(MM::MAPPING_LIST_ICON_SIZE, MM::MAPPING_LIST_ICON_SIZE);
    empty.fill(Qt::transparent);
    return QIcon(empty);
  }
  return QIcon(QPixmap::fromImage(_icon));
}

QStringList IsfGenerator::_reservedKeys() const
{
  QStringList keys = ShaderGenerator::_reservedKeys() << QLatin1String(SHADER_HASH_KEY);
  for (const IsfShader::Input& input : _shader->inputs())
    if (input.type == IsfShader::Point2D)
      keys << input.name;
  return keys;
}

void IsfGenerator::read(const QJsonObject& obj)
{
  ShaderGenerator::read(obj);

  // Points have no text form: they are written as [x, y].
  for (const IsfShader::Input& input : _shader->inputs())
  {
    if (input.type != IsfShader::Point2D)
      continue;
    const QJsonArray point = obj.value(input.name).toArray();
    if (point.size() == 2 && point.at(0).isDouble() && point.at(1).isDouble())
      settings()->find(input.name)->setValue(QPointF(point.at(0).toDouble(), point.at(1).toDouble()));
    else if (obj.contains(input.name))
      qWarning() << generatorName() << "setting" << input.name << "cannot be read from"
                 << obj.value(input.name) << ": skipped";
  }

  // The values read are the user's own only when they match no preset.
  for (const IsfShader::Input& input : _shader->inputs())
    if (_presets.contains(input.name))
    {
      _presets[input.name].ownValues.clear();
      _followPreset(input);
    }

  const QString savedHash = obj.value(QLatin1String(SHADER_HASH_KEY)).toString();
  if (!savedHash.isEmpty() && savedHash != _shader->hash())
    qWarning().noquote() << QStringLiteral("The shader %1 of the source %2 changed since the project was saved.")
                            .arg(_shader->id(), getName());
}

void IsfGenerator::write(QJsonObject& obj)
{
  ShaderGenerator::write(obj);
  for (const IsfShader::Input& input : _shader->inputs())
  {
    if (input.type != IsfShader::Point2D)
      continue;
    const QPointF point = settings()->find(input.name)->value().toPointF();
    obj[input.name] = QJsonArray({ point.x(), point.y() });
  }
  obj[QLatin1String(SHADER_HASH_KEY)] = _shader->hash();
}

} // namespace mmp
