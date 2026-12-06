/*
 * ProjectReader.h
 *
 * (c) 2013-2026 Sofian Audry
 * (c) 2013-2026 Alexandre Quessy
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

#ifndef PROJECT_READER_H_
#define PROJECT_READER_H_

#include <functional>
#include <QHash>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include "MappingManager.h"
#include "Layer.h"
#include "Source.h"

#include "MetaObjectRegistry.h"
#include "ProjectLabels.h"

namespace mmp {

/**
 * Reads a JSON project file into a MappingManager. Has no dependency on the
 * GUI, so it can be used by the tests.
 */
class ProjectReader
{
public:
    /**
     * Called for each image and video source with its uri and whether it is
     * an image. Returns the uri to use instead (eg. after asking the user to
     * locate a missing file), or the same uri (or an empty one, eg. when the
     * user cancels) to keep it.
     */
    typedef std::function<QString(const QString& uri, bool isImage)> MediaLocator;

    /// Reads media relative to projectDirectory when a file location is available.
    ProjectReader(MappingManager& manager, MediaLocator mediaLocator = {}, const QString& projectDirectory = {});
    /// Reads a project, notifying the owner before replacing a validated project.
    bool readFile(QIODevice* device, std::function<void()> beforeReplace = {});
    /// Entries omitted from the last successfully opened project.
    const QStringList& skippedEntries() const { return _skippedEntries; }
    /// Types of the sources of the last project read that this version cannot open: they
    /// are kept as pending sources (see PendingSource), in the order they were found.
    const QStringList& pendingTypes() const { return _pendingTypes; }
    /// The format of the last project read when it is later than the one this version writes
    /// (ProjectLabels::FORMAT_VERSION), such as "1.0.0-beta.3"; empty otherwise. Saving over
    /// such a project may lose what a later version added.
    const QString& newerFormat() const { return _newerFormat; }
    QString errorString() const;

private:
    void parseProject(const QJsonObject& project);
    /// Reads the output resolution, if the project has a usable one.
    void parseOutputResolution(const QJsonObject& project);
    /// Reads the settings of the project itself, such as "performance".
    void parseProjectSettings(const QJsonObject& project);
    Source::ptr   parseSource(QJsonObject obj, bool legacyPaths);
    Layer::ptr parseLayer(const QJsonObject& obj);
    /// Reads the links, once the sources and the layers are read. A link this version cannot
    /// use (unknown trigger, action or target, or a setting the project does not have) is
    /// kept as it was read, to be written back, with a warning naming it.
    void parseLinks(const QJsonObject& project);
    /// Reads the cues of the video files, once the sources are read. A cue whose file was
    /// located elsewhere while reading the sources follows it.
    void parseMedia(const QJsonObject& project);
    /// Reads the groups, once the layers are added, and puts in them the layers that name
    /// them (layerGroups: the group of each layer, by id of the layer). A group that cannot
    /// be read is skipped; a layer naming a group the project does not have stays in none,
    /// with a warning.
    void parseGroups(const QJsonObject& project, const QHash<uid, uid>& layerGroups);

    /// Gives a colour layer of an earlier version, read as a texture layer, the input shape
    /// that covers the image of its colour generator. A quad becomes a mesh of four corners.
    static void giveInputShapeToColorLayer(const Layer::ptr& layer);

    /// Draws the input outline of a free shape again from its output outline, the largest
    /// that fits in the image of its source, when the two outlines do not have as many
    /// vertices; with a warning.
    static void matchInputPath(const Layer::ptr& layer);

    /// Returns why a freshly read layer cannot be shown (missing source,
    /// missing or unsupported shape), or an empty string if it is usable.
    static QString unusableLayerReason(const Layer::ptr& layer);
    /**
     * Checks if the version attribute of the project tag matches the regex of supported versions of MapMap.
     * Some older versions of MapMap might not be supported by this version.
     */
    bool isValidVersion(const QString& versionString);

    const QString _projectDirectory;

    QStringList _skippedEntries;
    QStringList _pendingTypes;
    QString _newerFormat;
    QString _errorString;
    MappingManager& _manager;
    MediaLocator _mediaLocator;
    /// The media files that were located elsewhere while reading the sources: the path
    /// read, made absolute, and the one used instead.
    QHash<QString, QString> _locatedMedia;
};

}

#endif
