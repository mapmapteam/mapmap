/*
 * MediaCues.h
 *
 * (c) 2026 MapMap contributors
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

#ifndef MEDIA_CUES_H_
#define MEDIA_CUES_H_

#include <functional>

#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>

namespace mmp {

/// A moment marked in a video file, which a key or a pad jumps to.
struct Cue {
  /// The moment, in seconds from the start of the file.
  double time = 0.0;
  /// The name given by the user; empty when none was given.
  QString name;
  /// The colour; invalid for the colour of its number (see MediaCues::defaultColor()).
  QColor color;
  /// The keys of the project file this version does not know, written back as they were.
  QJsonObject unknownKeys;
};

/**
 * The cues of the video files of a project: up to eight per file, numbered from 1.
 *
 * Cues belong to a file, not to a source: two sources reading the same file share its cues,
 * and a source that reads another file shows the cues of that file. A file is named by its
 * absolute path, cleaned. The project writes them under the key "media".
 */
class MediaCues : public QObject {
  Q_OBJECT

public:
  /// The number of cues of a file: they are numbered from 1 to this number.
  static const int CUE_COUNT = 8;

  /// Creates an empty set of cues.
  explicit MediaCues(QObject* parent = nullptr);

  /// Returns true for a number from 1 to CUE_COUNT.
  static bool isValidNumber(int number);

  /// Returns the colour of a cue that has none of its own: red, orange, yellow, green, cyan,
  /// blue, violet and pink, in the order of DJ controllers.
  static QColor defaultColor(int number);

  /// Returns the text naming a cue: its name, or "Cue <number>" when it has none.
  static QString displayName(const Cue& cue, int number);

  /// Returns the name of a file as these cues know it: an absolute path, cleaned.
  static QString fileKey(const QString& uri);

  /// Returns true when the file has a cue at this number.
  bool hasCue(const QString& uri, int number) const;

  /// Returns the cue of a file at a number, or a default cue when there is none.
  Cue cue(const QString& uri, int number) const;

  /// Sets the cue of a file at a number. Returns false for a number out of range or a time
  /// that is negative or not finite.
  bool setCue(const QString& uri, int number, const Cue& cue);

  /// Places a cue at a moment, keeping its name and colour when it had some, and says it
  /// with placed(). Returns false as setCue() does.
  bool placeCue(const QString& uri, int number, double time);

  /// Renames a cue that exists; returns false when there is none.
  bool setName(const QString& uri, int number, const QString& name);

  /// Colours a cue that exists; returns false when there is none or the colour is invalid.
  bool setColor(const QString& uri, int number, const QColor& color);

  /// Removes a cue; returns false when there was none.
  bool clearCue(const QString& uri, int number);

  /// Says that a source jumped to a cue (see jumped()).
  void noteJump(const QString& uri, int number);

  /// Returns the files that have cues, in the order of their paths.
  QStringList files() const;

  /// Returns true when no file has a cue.
  bool isEmpty() const;

  /// Removes every cue, for a new project.
  void clear();

  /**
   * Returns the entries of the key "media" of a project file: one per file with cues.
   *
   * @param pathForFile gives the path written in the file for an absolute path, relative
   *                    to the project when it should be (see ProjectWriter)
   */
  QJsonArray toJson(std::function<QString(const QString&, bool)> pathForFile) const;

  /**
   * Reads the entries of the key "media" of a project file, replacing every cue. An entry
   * without "uri", a cue whose number is out of range or given twice, and a cue without a
   * valid time are skipped; each is added to skipped.
   *
   * @param fileForPath gives the absolute path of a path read in the file
   */
  void fromJson(const QJsonArray& media, std::function<QString(const QString&)> fileForPath,
                QStringList* skipped);

signals:
  /// The cues of a file changed: one was placed, moved, renamed, coloured or removed.
  void changed(const QString& uri);

  /// A cue was placed at the moment that played, by a press or by "Set Here".
  void placed(const QString& uri, int number);

  /// A source jumped to a cue.
  void jumped(const QString& uri, int number);

private:
  /// The cues of one file.
  struct Media {
    /// The cues, by number.
    QMap<int, Cue> cues;
    /// The keys of the entry this version does not know.
    QJsonObject unknownKeys;
    /// True when the project file gave a path relative to the project.
    bool relativePath = false;
  };

  /// Removes the entry of a file that has nothing left to write.
  void _dropIfEmpty(const QString& key);

  QMap<QString, Media> _media;
};

} // namespace mmp

#endif /* MEDIA_CUES_H_ */
