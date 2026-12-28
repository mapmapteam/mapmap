/*
 * IsfGenerator.h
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

#ifndef ISFGENERATOR_H_
#define ISFGENERATOR_H_

#include <functional>

#include <QImage>
#include <QSharedPointer>
#include <QVector>

#include "Generator.h"
#include "IsfShader.h"
#include "PassImages.h"
#include "SimulationClock.h"

namespace mmp {

/**
 * A generator drawn by a shader read from an ISF file (see IsfShader).
 *
 * Its type in project files is the identifier of the shader, as
 * "mapmap.shaders:checker.fs", written with a hash of the file, so that a project opened
 * with another version of the file says so. Each input of the shader is a setting; the
 * shader also receives TIME, TIMEDELTA, RENDERSIZE, FRAMEINDEX and DATE, and the value
 * of each of its time bases and animators, which MapMap advances at each frame.
 *
 * A shader of several passes draws them in order, at each frame, with PASSINDEX the
 * number of the pass and RENDERSIZE the size of the image it draws; each pass reads the
 * images of the others by their names (see PassImages). When the last pass draws into one
 * of them, that image is the image of the generator.
 *
 * A shader that keeps an image from one frame to the next is a simulation. It advances by
 * generations of a fixed duration (see SimulationClock): a generation is the passes up to
 * the last one that draws into a kept image, played as many times as generations are due;
 * the passes after it show the result, once per frame. In those passes TIME is the time of
 * the simulation, TIMEDELTA the duration of a generation and FRAMEINDEX its number: 0 for
 * the first one, where the shader lays out its start, as ISF does. An event input is true
 * during exactly one generation. MapMap adds three settings before those of the file, unless
 * the file has inputs of the same names: Speed ("speed", 100 % by default, saved), and two
 * buttons, Reset ("reset"), which starts again from generation 0, and Step ("step"), which
 * advances one generation. The key BUTTON_GROUPS of SIMULATION may put each button into a
 * group of the file, before its first button, or at its end. Changing the input "seed",
 * rewinding the project, or a change of size of a kept image also start again. A simulation
 * that no view shows is not drawn, and resumes where it was.
 *
 * A choice with presets (see IsfShader::Input::presets) sets the inputs they name when an
 * option is chosen, and shows the option that these inputs match, however they are changed:
 * the option of the user's own values when they match no preset. Choosing that option
 * brings back the last values of the user's own. The choice is not saved: the values are.
 *
 * A class that needs more than the file can say derives from this one and adds its
 * settings in C++.
 */
class IsfGenerator : public ShaderGenerator
{
  Q_OBJECT

public:
  /// The shader shared by the generators of a kind.
  typedef QSharedPointer<const IsfShader> ShaderPtr;

  /// Called with the settings and the name of each input before its setting is declared,
  /// so that a derived class can declare its own settings before it.
  typedef std::function<void(SettingGroup* root, const QString& inputName)> InputHook;

  /// Makes a generator of a shader that IsfShader::isValid().
  IsfGenerator(const ShaderPtr& shader, uid id = NULL_UID, const InputHook& beforeInput = InputHook());

  ~IsfGenerator() override;

  /// Returns the identifier of the shader.
  QString typeName() const override { return _shader->id(); }

  QString generatorName() const override { return _shader->name(); }

  /// Animated while the shader reads the time or keeps images, or a time base or an
  /// animator has a speed.
  bool isAnimated() const override;

  /// Returns a small copy of the image, made after a setting changed.
  QIcon getIcon() const override;

  /// Draws the image if due, then copies it for the icon when a setting changed; for a
  /// simulation, after two seconds of simulation, its first image standing in until then.
  void update() override;

  /// Sets the time, the time bases and the animators back to 0.
  void rewind() override;

  /// Reads the settings, the points included; warns when the project was saved with
  /// another version of the shader file.
  void read(const QJsonObject& obj) override;

  /// Writes the settings, the points included, and the hash of the shader file.
  void write(QJsonObject& obj) override;

  /// Returns the shader.
  const IsfShader& shader() const { return *_shader; }

  /// Returns the value that the generator of the given name gives the shader, or 0 when
  /// there is none.
  double generatorValue(const QString& name) const;

  /// Returns the id of the option that the inputs set by the presets of the choice of the
  /// given name match: the one of the user's own values when they match no preset. Empty
  /// when the input has no presets. The choice may show the option of the user's own
  /// values while they match a preset, after that option was chosen.
  QString matchingPreset(const QString& choiceName) const;

  /// Returns the number of generations of a simulation computed since its start; 0 for a
  /// shader that keeps no image.
  int generationCount() const { return _generation; }

  /// Id of the speed of a simulation, and of its two buttons.
  static const char* const SPEED_SETTING;
  static const char* const RESET_SETTING;
  static const char* const STEP_SETTING;

protected:
  /// Returns the factor by which the speed of the generator of the given name is
  /// multiplied: 1, unless a derived class makes the speed depend on other settings. It
  /// then calls _advanceGenerators() when they change.
  virtual double _rateFactor(const QString& generatorName) const { return 1.0; }

  /// Advances every generator to now at the speed it had, then gives it the speed of now,
  /// so that a change of speed never makes it jump.
  void _advanceGenerators();

  QStringList _reservedKeys() const override;
  QString _programKey() const override;
  QString _fragmentShader() const override;
  QString _extraUniforms() const override;
  void _setExtraUniforms(QOpenGLShaderProgram* program) override;

  /// Draws the passes, or the single pass as any shader generator.
  void _render() override;

private:
  /// The state of a generator: the value of a time base or the phase of an animator, when
  /// it was last advanced, and its rate since, in units or cycles per second.
  struct GeneratorState
  {
    double value = 0;
    Phase phase;
    double time = 0;
    double rate = 0;
  };

  /// Returns the rate of a generator now, in units or cycles per second, reversed if it
  /// says so.
  double _rateOf(const IsfShader::Generator& generator) const;

  /// Advances a generator to now at the rate it had, and takes the rate of now.
  void _advanceGenerator(int index);

  /// Returns the value of a generator for the shader.
  double _valueOf(int index) const;

  /// Copies a small mipmap level of the image for the icon.
  void _captureIcon();

  /// Returns the formats of the images of the passes now, for an image of the generator of
  /// the size given.
  QVector<PassImages::Format> _passFormats(const QSize& imageSize) const;

  /// Draws the passes into their images, the image of the generator being the target bound.
  void _renderPasses();

  /// Declares Speed, Reset and Step, for a shader that keeps an image, but those whose
  /// names the file takes; returns the buttons that go into a group of the file, which the
  /// caller declares among its inputs.
  QStringList _addSimulationSettings(SettingGroup* root);

  /// Declares the button Reset or Step, by its name, in the group the file gives it.
  void _addSimulationButton(SettingGroup* root, const QString& name);

  /// Starts the simulation again from generation 0, at the next drawing.
  void _restart();

  /// Returns the speed of the simulation, 1 for 100 %.
  double _speed() const;

  /// What a choice with presets shows, and the last values of the user's own (empty when
  /// none); applying is set while the choice sets its inputs.
  struct PresetState
  {
    QString shown;
    QMap<QString, QVariant> ownValues;
    bool applying = false;
  };

  /// Returns the input of the given name, or null.
  const IsfShader::Input* _input(const QString& name) const;

  /// Returns the id of the option of a choice with presets that is for the user's own values.
  static QString _ownValuesOption(const IsfShader::Input& choice);

  /// Returns the values now of the inputs that the presets of the choice set.
  QMap<QString, QVariant> _presetValues(const IsfShader::Input& choice) const;

  /// Sets the inputs that the presets of the choice set.
  void _setPresetValues(const IsfShader::Input& choice, const QMap<QString, QVariant>& values);

  /// Returns true when the value of an input is that of a preset: the same number, switch
  /// or point, within PRESET_TOLERANCE.
  static bool _matches(const QVariant& value, const QVariant& preset);

  /// Applies the option of a choice with presets; the one of the user's own values brings
  /// back the last of them, or keeps the current ones when there are none. Nothing for an
  /// unknown id.
  void _selectPreset(const IsfShader::Input& choice, const QString& optionId);

  /// Shows the option that the inputs match, and remembers their values when they are the
  /// user's own.
  void _followPreset(const IsfShader::Input& choice);

  ShaderPtr _shader;
  QVector<GeneratorState> _generators;

  /// The images the passes draw into and read.
  PassImages _passImages;

  /// True once a failure to draw the passes was written to the log.
  bool _warnedAboutPasses;

  /// The clock of a simulation, the number of the next generation, and what is due at the
  /// next drawing: generation 0, the images cleared, generations asked for with Step.
  SimulationClock _clock;
  int _generation;
  bool _startDue;
  bool _clearDue;
  int _stepsDue;

  /// The choices with presets, by the name of their input.
  QHash<QString, PresetState> _presets;

  /// The event inputs pressed, until a frame, or a generation of a simulation, sees them.
  QStringList _pressedEvents;

  /// The time of the last drawing, for TIMEDELTA.
  double _lastRenderTime;

  /// True when a setting changed since the icon was made.
  bool _iconDue;
  QImage _icon;
};

} // namespace mmp

#endif /* ISFGENERATOR_H_ */
