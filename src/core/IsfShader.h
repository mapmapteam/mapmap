/*
 * IsfShader.h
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

#ifndef ISFSHADER_H_
#define ISFSHADER_H_

#include <QCoreApplication>
#include <QHash>
#include <QMap>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

#include "IsfExpression.h"
#include "Phase.h"
#include "Setting.h"

namespace mmp {

/**
 * A fragment shader in the ISF format (isf.video), read from its text: the JSON header
 * in the first comment, then the GLSL code. No OpenGL is needed to read it.
 *
 * MapMap reads generators with inputs of type float, long, bool, color, point2D and event.
 * A file with imported images or other inputs is refused, with a message, and does not
 * affect the other files. A key MapMap does not know is ignored, with a warning.
 *
 * A generator may have several passes (PASSES). A pass with a TARGET draws into an image of
 * that name, which the following passes read; the last pass draws the image of the
 * generator, or, when it has a TARGET, that image is the one shown. An image is kept from
 * one frame to the next when its pass says "PERSISTENT": true, or when PERSISTENT_BUFFERS,
 * the key of version 1 of ISF, names it: the shader then reads what it drew before, and
 * the generator keeps a state (see keepsState()). An image holds floating-point numbers
 * with "FLOAT": true. Its WIDTH and HEIGHT are numbers or small calculations on the size
 * of the image of the generator and on the inputs (see IsfExpression). Its pass may say
 * with "GL_TEXTURE_WRAP", as the image input of an effect, what the shader reads beyond its
 * edges: "REPEAT" closes a simulation on itself. The header may then
 * have "SIMULATION", MapMap's own (see Simulation). An effect of several passes is refused.
 *
 * A file with one input of type image named "inputImage" is an effect (see Effect): MapMap
 * gives it the image of a source or of a layer. An effect does not animate: one that reads
 * the time, declares GENERATORS or has an event input is refused. Its inputs may not start
 * with "mm_", which names what MapMap adds to its code. Its image input may say what the
 * effect reads beyond the edges of its image ("GL_TEXTURE_WRAP") and, on a layer, whether it
 * needs the whole source ("EXTENT"); see textureWrap() and extent().
 *
 * Inputs become settings. Besides the keys of ISF, an input may give, as MapMap reads
 * them (see docs/extensions/isf.md):
 * - "LABEL": "Group/Label", which puts the setting in a group of the panel, as MadMapper;
 * - "DESCRIPTION": one sentence saying what the setting does;
 * - "UNIT": percent (a value from 0 to 1 shown from 0 to 100), degrees, hertz, seconds,
 *   pixels or rpm;
 * - "STEP": the increment of the interface;
 * - "SLIDER_MIN", "SLIDER_MAX": the ends of the slider when they differ from MIN and MAX;
 *   without MAX, larger values can be typed.
 *
 * The header may have "GROUPS", MapMap's own: a list of objects, each naming a group by its
 * "LABEL" and saying with "COLLAPSED": true that the panel shows it folded at first.
 *
 * An input, or an entry of GROUPS, may say with "ACTIVE_IF", MapMap's own, when it counts:
 * while each input it names holds one of the values given (true or false, ids of options)
 * or lies within the bounds given ("MIN" and "MAX" included, "ABOVE" and "BELOW" excluded).
 * Otherwise the panel greys it (see SettingInfo::activeIf()). An ACTIVE_IF that cannot be
 * read is ignored, with a warning: the setting then always counts.
 *
 * A choice of a generator (a long input with LABELS) may give "PRESETS", MapMap's own: a list
 * with one object per option, in order, each giving values to other inputs by their names,
 * numbers, switches or points. Choosing an option sets them; one option has an empty object, for the
 * values of the user's own (see Input::presets). PRESETS that cannot be read are ignored,
 * with a warning: the input is then a choice as any other.
 *
 * The file may also have GENERATORS, as MadMapper:
 * - a "time_base" gives the shader a value that MapMap advances at each frame by its speed
 *   times the time elapsed, so that changing the speed does not make the image jump; it
 *   reads "speed" and "reverse";
 * - an "animator" gives a wave from 0 to 1 over each cycle, of the "shape" In, Out,
 *   Linear, Smooth or Cut; it reads "speed" (cycles per second) and "reverse", as
 *   MadMapper, or instead of "speed", "period" (seconds) or "bpm" (cycles per minute), as
 *   Plaquette. Its phase is kept as a 32-bit fraction of a cycle (see Phase): it keeps its
 *   precision however long MapMap runs.
 *
 * The syntax of GENERATORS and of the groups comes from the documentation of the MadMapper
 * materials (MaterialsDoc.md, github.com/madmappersoftware/MadMapper-Materials, Apache
 * License 2.0).
 *
 * Shipped labels and descriptions are translated in the context "Shaders".
 */
class IsfShader
{
  Q_DECLARE_TR_FUNCTIONS(IsfShader)

public:
  /// Prefix of the identifiers of what is shipped with MapMap: no extension may take it.
  static const QString SHIPPED_PREFIX;

  /// Context in which the labels and descriptions of the shipped shaders are translated.
  static const char* const TRANSLATION_CONTEXT;

  /**
   * What an effect reads beyond the edges of its image, from the key "GL_TEXTURE_WRAP" of its
   * image input: transparent ("CLAMP_TO_BORDER", without the key), the nearest edge
   * ("CLAMP_TO_EDGE"), the image repeated ("REPEAT") or repeated as in a mirror
   * ("MIRRORED_REPEAT"). The first three names are those of MadMapper.
   */
  enum TextureWrap { ClampToBorder, ClampToEdge, Repeat, MirroredRepeat };

  /**
   * What an effect on a layer is given, from the key "EXTENT" of its image input: the part of
   * the image the layer shows ("part", without the key), or the whole source around it
   * ("source"). Its positions go from 0 to 1 across the part in both cases. On a source, it
   * changes nothing.
   */
  enum Extent { PartExtent, SourceExtent };

  /// The kinds of inputs MapMap reads.
  enum InputType { Float, Long, Bool, Color, Point2D, Event };

  /// An input of the shader, and the setting it becomes.
  struct Input
  {
    /// Name of the uniform, and id of the setting.
    QString name;
    InputType type = Float;
    /// The setting, labelled, bounded and grouped as the file says.
    SettingInfo setting = SettingInfo::number(QString(), QString());
    /// For a long input with VALUES: the value of the uniform for each option, in order.
    QList<int> values;
    /// For a choice with PRESETS: what each option, in order, gives to other inputs, by
    /// name: a double for a number, a bool for a switch, a QPointF for a point; every
    /// option names the same inputs, but one, which names none: the option shown for
    /// values that match no preset. Empty without PRESETS.
    QList<QMap<QString, QVariant>> presets;
  };

  /// A group of the panel, named by the labels "Group/Label", in order of appearance.
  struct Group
  {
    QString id;
    QString label;
    /// True when the panel shows the group folded at first (see the header key GROUPS).
    bool collapsed = false;
  };

  /// The kinds of GENERATORS that MapMap reads, as MadMapper names them.
  enum GeneratorType {
    /// "time_base": a value that grows by its speed times the time elapsed.
    TimeBase,
    /// "animator": a wave from 0 to 1 over each cycle, at its speed.
    Animator
  };

  /// How the speed of an animator is given.
  enum RateUnit {
    /// "speed", as MadMapper: cycles per second.
    CyclesPerSecond,
    /// "period", as Plaquette: seconds per cycle.
    SecondsPerCycle,
    /// "bpm", as Plaquette: cycles per minute.
    CyclesPerMinute
  };

  /// A generator: a value that MapMap advances at each frame and gives the shader.
  struct Generator
  {
    /// Name of the uniform float.
    QString name;
    GeneratorType type = TimeBase;
    /// The speed: a number, or the name of an input.
    QVariant rate = 1.0;
    RateUnit rateUnit = CyclesPerSecond;
    /// Whether the speed is reversed: a boolean, or the name of an input.
    QVariant reverse = false;
    /// The shape of the wave of an animator.
    Phase::Wave shape = Phase::Ramp;
  };

  /**
   * An image drawn by the passes that name it as their TARGET, and read by the shader by
   * that name.
   */
  struct Buffer
  {
    /// Name of the image in the shader.
    QString name;
    /// True when the image is kept from one frame to the next.
    bool persistent = false;
    /// True when the image holds floating-point numbers of 16 bits, rather than 8-bit levels.
    bool isFloat = false;
    /// The size of the image; empty: the size of the image of the generator.
    IsfExpression width;
    IsfExpression height;
    /// What the shader reads beyond the edges of the image, from the key "GL_TEXTURE_WRAP"
    /// of its pass, MapMap's own: the nearest edge without the key, as other software does.
    TextureWrap textureWrap = ClampToEdge;
  };

  /// A pass of the shader: it draws into its target, or into the image of the generator.
  struct Pass
  {
    /// Name of the buffer drawn into; empty for the image of the generator.
    QString target;
  };

  /**
   * What the header key "SIMULATION", MapMap's own, says of a generator that keeps a state.
   * Other software ignores it.
   */
  struct Simulation
  {
    /// "RATE": generations per second at a speed of 100 %; 0 when not given, for one
    /// generation per frame shown.
    double rate = 0;
    /// "WARM_UP": generations computed before the first image shown.
    int warmUp = 0;
    /// "BLEND": false for generations shown one after the other, without a crossfade
    /// when the simulation is slowed down.
    bool blend = true;
    /// "BUTTON_GROUPS": the group of the inputs, by its id, where the button "reset" or "step"
    /// of MapMap goes; a button not named goes at the top, after Speed.
    QHash<QString, QString> buttonGroups;
  };

  /// Reads a shader from its text. id identifies it, as "mapmap.shaders:checker.fs";
  /// fileName is used for its name and in messages.
  static IsfShader fromText(const QByteArray& text, const QString& id, const QString& fileName);

  /// Reads a shader from a file; a file that cannot be read gives an invalid shader.
  static IsfShader fromFile(const QString& path, const QString& id);

  /// Returns the name of a kind of generator from the name of its file: "color-wheel.fs"
  /// gives "Color Wheel", and a few names of colour models are written in capitals:
  /// "rgb-shift.fs" gives "RGB Shift".
  static QString nameFromFileName(const QString& fileName);

  /// Returns the text translated in the context of the shipped shaders.
  static QString translated(const QString& text);

  /// True when the shader can be used.
  bool isValid() const { return _error.isEmpty(); }

  /// Returns why the shader is refused, or an empty text.
  QString error() const { return _error; }

  /// Returns the warnings about what was ignored.
  QStringList warnings() const { return _warnings; }

  /// Returns the identifier given to fromText().
  QString id() const { return _id; }

  /// Returns the translated name of the kind of generator.
  QString name() const { return _name; }

  /// Returns the translated DESCRIPTION of the file, or an empty text.
  QString description() const { return _description; }

  /// Returns the CATEGORIES of the file, as it writes them, such as "Color": the first one is
  /// the family of an effect in the menus.
  QStringList categories() const { return _categories; }

  /// Returns a hash of the whole text, as hexadecimal digits of its SHA-256.
  QString hash() const { return _hash; }

  /// Returns the inputs, in the order of the file.
  const QList<Input>& inputs() const { return _inputs; }

  /// True when the header says "IMAGE_SHAPE": "rectangle": the image of the generator may
  /// have a width and a height of its own. Otherwise it is square, with one side.
  bool hasRectangularImage() const { return _rectangularImage; }

  /// Returns the groups of the panel, in order of appearance.
  const QList<Group>& groups() const { return _groups; }

  /// Returns the generators that MapMap reads, time bases and animators.
  const QList<Generator>& generators() const { return _generators; }

  /// Returns the names of the generators of other types: uniforms that stay at 0.
  QStringList ignoredGenerators() const { return _ignoredGenerators; }

  /// Returns the passes, in order; one pass without target when the file has no PASSES.
  const QList<Pass>& passes() const { return _passes; }

  /// Returns the images the passes draw into, in the order they first appear.
  const QList<Buffer>& buffers() const { return _buffers; }

  /// True when an image is kept from one frame to the next: the generator keeps a state.
  bool keepsState() const;

  /// True when an image holds floating-point numbers.
  bool needsFloat() const;

  /// Returns what the key SIMULATION says, or its defaults.
  Simulation simulation() const { return _simulation; }

  /// Returns the GLSL code after the header, without a #version line.
  QString code() const { return _code; }

  /// True when the code reads the time (TIME, TIMEDELTA, FRAMEINDEX or DATE): the image
  /// then changes at each frame.
  bool readsTime() const { return _readsTime; }

  /// True when the file has one input of type image named "inputImage": it is an effect,
  /// not a generator. That input is not in inputs(): MapMap gives the image.
  bool isEffect() const { return _isEffect; }

  /// True when the code reads gl_FragCoord, the position of the pixel on the screen: such an
  /// effect is refused on a layer, where that position says nothing of the image.
  bool readsFragCoord() const { return _readsFragCoord; }

  /**
   * True when the code reads its image only at the pixel it draws (IMG_THIS_PIXEL or
   * IMG_THIS_NORM_PIXEL), and not gl_FragCoord: such an effect, a change of color, gives
   * the same image whether it is drawn on each layer of a group or on all of them at once.
   * It may still read the position of the pixel in its image (isf_FragNormCoord).
   */
  bool readsOnlyItsPixel() const { return _readsOnlyItsPixel; }

  /// Returns what an effect reads beyond the edges of its image.
  TextureWrap textureWrap() const { return _textureWrap; }

  /// Returns what an effect on a layer is given: the part the layer shows, or the whole source.
  Extent extent() const { return _extent; }

  /// Name of the image input of an effect.
  static const char* const EFFECT_IMAGE_INPUT;

  /// Prefix of the names that MapMap adds to the code of an effect.
  static const char* const RESERVED_PREFIX;

private:
  IsfShader() {}

  void _refuse(const QString& reason) { if (_error.isEmpty()) _error = reason; }
  void _warn(const QString& warning) { _warnings << warning; }

  void _readHeader(const QJsonObject& header);
  void _readInput(const QJsonObject& object, int index);

  /// Reads the keys of the image input of an effect: GL_TEXTURE_WRAP and EXTENT.
  void _readImageKeys(const QJsonObject& object, const QString& name);
  void _readGenerator(const QJsonObject& object, int index);

  /// Reads PASSES, PERSISTENT_BUFFERS and SIMULATION; after the inputs and the generators,
  /// whose names a target cannot take and a size may read.
  void _readPasses(const QJsonObject& header);

  /// Reads the WIDTH or the HEIGHT (key) of a buffer; false, refusing the file, when it cannot be read.
  bool _readSize(const QJsonValue& value, const QString& key, const QString& buffer, IsfExpression* size);

  /// Reads a flag of a pass, true or false; a value of another kind is ignored with a warning.
  bool _readFlag(const QJsonObject& object, const QString& key, int pass);

  /// Reads the key SIMULATION; after the passes.
  void _readSimulation(const QJsonValue& value);
  void _readGroups(const QJsonValue& groups);
  void _readCode(const QString& code);

  /// Refuses an effect that animates or uses a name of MapMap; called once all is read.
  void _checkEffect(const QJsonObject& header);

  /// Applies the keys that MapMap adds to an input: description, unit, step, slider.
  void _readSettingKeys(const QJsonObject& object, SettingInfo& setting);

  /// Gives each input the conditions of its ACTIVE_IF and of that of its group; called once
  /// the inputs and the groups are read, since a condition may name an input declared later.
  void _readActiveConditions();

  /// Gives each choice the presets of its PRESETS; called once the inputs are read, since a
  /// preset names other inputs.
  void _readPresets();

  /// Reads the PRESETS of a choice into presets; false, with a warning, when they cannot be
  /// read. taken holds the inputs that the presets of other choices set.
  bool _readPresetsOf(const Input& choice, const QJsonValue& value, const QStringList& taken,
                      QList<QMap<QString, QVariant>>* presets);

  /// Reads the ACTIVE_IF of an input or of a group, named owner in the warnings, into
  /// conditions. Returns false, with a warning, when it cannot be read or names an input of
  /// excluded: the whole ACTIVE_IF is then ignored.
  bool _readActiveIf(const QJsonValue& value, const QString& owner, const QStringList& excluded,
                     QList<SettingCondition>* conditions);

  /// Reads the condition of an ACTIVE_IF on the input read; false, with a warning, when it
  /// does not suit the input.
  bool _readCondition(const QJsonValue& value, const QString& owner, const Input& read,
                      SettingCondition* condition);

  /// Returns the id of the group of a label "Group/Label", adding the group if new, and
  /// gives the label without the group; an empty id when there is no group.
  QString _groupOf(QString* label);

  QString _id;
  QString _fileName;
  QString _name;
  QString _description;
  QStringList _categories;
  QString _hash;
  QString _error;
  QStringList _warnings;
  QList<Input> _inputs;
  QList<Group> _groups;
  /// The ACTIVE_IF of the inputs, by name, and of the groups, by id, until they are read.
  QHash<QString, QJsonValue> _activeIfOfInputs;
  QHash<QString, QJsonValue> _activeIfOfGroups;
  /// The PRESETS of the inputs, by name, until they are read.
  QHash<QString, QJsonValue> _presetsOfInputs;
  QList<Generator> _generators;
  QList<Pass> _passes;
  QList<Buffer> _buffers;
  Simulation _simulation;
  QStringList _ignoredGenerators;
  QString _code;
  bool _readsTime = false;
  bool _isEffect = false;
  bool _rectangularImage = false;
  bool _readsFragCoord = false;
  bool _readsOnlyItsPixel = false;
  TextureWrap _textureWrap = ClampToBorder;
  Extent _extent = PartExtent;
};

} // namespace mmp

#endif /* ISFSHADER_H_ */
