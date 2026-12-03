/*
 * TestMediaCues.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestMediaCues.h"

#include <cmath>
#include <limits>

#include <QDir>
#include <QJsonDocument>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>

#include "CueBar.h"
#include "Generators.h"
#include "Inspector.h"
#include "Link.h"
#include "MediaCues.h"
#include "OscAction.h"
#include "RemoteSettingWrite.h"
#include "Setting.h"
#include "Source.h"

using namespace mmp;

namespace {

/// How long a clip of the tests lasts, in seconds.
const int CLIP_SECONDS = 4;

/// How long a clip may take to load, in milliseconds.
const int LOAD_TIMEOUT_MS = 10000;

/// How far a jump may land from its cue, in seconds: one image of the clip, and some margin.
const double JUMP_TOLERANCE = 0.25;

/// A file the tests give cues to; it does not need to exist.
const QString WOLF = QStringLiteral("/videos/loup.mp4");

/// Ids of the sources of the tests, far from those of other tests.
const uid FIRST_ID = 9101;
const uid SECOND_ID = 9102;

/// Returns the setting of a cue of a video: "cues/<number>/<id>".
Setting* cueSetting(Video& video, int number, const QString& id)
{
  return video.settings()->find(QStringLiteral("cues/%1/%2").arg(number).arg(id));
}

} // namespace

QString TestMediaCues::_makeClip(const QString& color, int seconds)
{
  const QString path = _tmpDir.filePath(QStringLiteral("%1-%2s.mp4").arg(color).arg(seconds));
  const QStringList args = {
    "-y", "-hide_banner", "-loglevel", "error",
    "-f", "lavfi", "-i", QStringLiteral("color=%1:s=64x64:d=%2:r=15").arg(color).arg(seconds),
    "-c:v", "libx264", "-pix_fmt", "yuv420p", path
  };
  QProcess process;
  process.start(_ffmpeg, args);
  if (!process.waitForFinished(30000) || process.exitCode() != 0)
    return QString();
  return path;
}

void TestMediaCues::initTestCase()
{
  QVERIFY(_tmpDir.isValid());
  _ffmpeg = QStandardPaths::findExecutable("ffmpeg");
  if (_ffmpeg.isEmpty())
    return; // The tests of video sources skip.
  _clip = _makeClip("red", CLIP_SECONDS);
  _otherClip = _makeClip("blue", CLIP_SECONDS);
}

void TestMediaCues::placesRenamesColoursAndClears()
{
  MediaCues cues;
  QSignalSpy changed(&cues, &MediaCues::changed);
  QSignalSpy placed(&cues, &MediaCues::placed);
  QVERIFY(cues.isEmpty());
  QVERIFY(!cues.hasCue(WOLF, 1));

  QVERIFY(cues.placeCue(WOLF, 1, 12.48));
  QVERIFY(cues.hasCue(WOLF, 1));
  QCOMPARE(cues.cue(WOLF, 1).time, 12.48);
  QCOMPARE(placed.count(), 1);
  QCOMPARE(placed.at(0).at(0).toString(), MediaCues::fileKey(WOLF));
  QCOMPARE(placed.at(0).at(1).toInt(), 1);
  QCOMPARE(cues.files(), QStringList { MediaCues::fileKey(WOLF) });

  QVERIFY(cues.setName(WOLF, 1, "Entrée du loup"));
  QVERIFY(cues.setColor(WOLF, 1, QColor("#e03030")));
  // Moved, it keeps its name and its colour.
  QVERIFY(cues.placeCue(WOLF, 1, 20.0));
  QCOMPARE(cues.cue(WOLF, 1).name, QString("Entrée du loup"));
  QCOMPARE(cues.cue(WOLF, 1).color, QColor("#e03030"));
  QCOMPARE(cues.cue(WOLF, 1).time, 20.0);

  QVERIFY(cues.clearCue(WOLF, 1));
  QVERIFY(!cues.hasCue(WOLF, 1));
  QVERIFY(!cues.clearCue(WOLF, 1));
  QVERIFY(cues.isEmpty());
  QVERIFY(changed.count() >= 5);
}

void TestMediaCues::refusesInvalidCues()
{
  MediaCues cues;
  QVERIFY(!cues.placeCue(WOLF, 0, 1.0));
  QVERIFY(!cues.placeCue(WOLF, MediaCues::CUE_COUNT + 1, 1.0));
  QVERIFY(!cues.placeCue(WOLF, 1, -1.0));
  QVERIFY(!cues.placeCue(WOLF, 1, std::numeric_limits<double>::quiet_NaN()));
  QVERIFY(!cues.placeCue(QString(), 1, 1.0));
  // An empty cue is only placed: it cannot be named or coloured.
  QVERIFY(!cues.setName(WOLF, 2, "Explosion"));
  QVERIFY(!cues.setColor(WOLF, 2, Qt::red));
  QVERIFY(cues.isEmpty());
}

void TestMediaCues::namesAndColoursByNumber()
{
  // Red, orange, yellow, green, cyan, blue, violet and pink, as on DJ controllers.
  const int hues[MediaCues::CUE_COUNT] = { 0, 30, 50, 120, 185, 210, 285, 335 };
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
    const int hue = MediaCues::defaultColor(number).hue();
    QVERIFY2(std::abs(hue - hues[number - 1]) <= 15,
             qPrintable(QStringLiteral("cue %1 has the hue %2").arg(number).arg(hue)));
  }
  Cue cue;
  QCOMPARE(MediaCues::displayName(cue, 3), QString("Cue 3"));
  cue.name = "Explosion";
  QCOMPARE(MediaCues::displayName(cue, 3), QString("Explosion"));
}

void TestMediaCues::readsAndWritesProjectEntries()
{
  const QJsonArray media = QJsonDocument::fromJson(R"([
    { "uri": "videos/loup.mp4", "later": 1, "cues": [
        { "number": 1, "time": 12.48, "name": "Entrée du loup", "color": "#e03030" },
        { "number": 3, "time": 60, "glow": true } ] },
    { "cues": [ { "number": 1, "time": 1 } ] },
    { "uri": "videos/vide.mp4", "cues": [
        { "number": 9, "time": 1 },
        { "number": 2, "time": 1.5 },
        { "number": 2, "time": 3 },
        { "number": 4 },
        { "number": 5, "time": -2 } ] }
  ])").array();
  // An absolute folder of this system: on Windows, a path starting with "/" gets a drive.
  const QString project = QDir(_tmpDir.path()).absoluteFilePath("show");
  auto fileForPath = [&project](const QString& path) { return QDir(project).absoluteFilePath(path); };
  auto pathForFile = [&project](const QString& file, bool) { return QDir(project).relativeFilePath(file); };

  MediaCues cues;
  QStringList skipped;
  cues.fromJson(media, fileForPath, &skipped);
  QCOMPARE(skipped, QStringList({ "media[1]", "media[2].cues[0]", "media[2].cues[2]",
                                  "media[2].cues[3]", "media[2].cues[4]" }));
  const QString wolf = project + "/videos/loup.mp4";
  QVERIFY(cues.hasCue(wolf, 1));
  QCOMPARE(cues.cue(wolf, 1).name, QString("Entrée du loup"));
  QCOMPARE(cues.cue(wolf, 1).color, QColor("#e03030"));
  QVERIFY(!cues.cue(wolf, 3).color.isValid());
  QCOMPARE(cues.cue(project + "/videos/vide.mp4", 2).time, 1.5);

  // Written back as read, unknown keys included; a cue without a colour of its own has none.
  const QJsonArray written = cues.toJson(pathForFile);
  QCOMPARE(written.size(), 2);
  QCOMPARE(written.at(0).toObject(), media.at(0).toObject());
  QCOMPARE(written.at(1).toObject(), QJsonDocument::fromJson(R"(
    { "uri": "videos/vide.mp4", "cues": [ { "number": 2, "time": 1.5 } ] })").object());

  // Nothing to write without cues.
  cues.clear();
  QVERIFY(cues.toJson(pathForFile).isEmpty());
}

void TestMediaCues::videoHasEightCues()
{
  Video video(FIRST_ID);
  for (int number = 1; number <= MediaCues::CUE_COUNT; ++number) {
    for (const QString& id : { "color", "name", "time", "go", "set", "clear" })
      QVERIFY2(cueSetting(video, number, id), qPrintable(QStringLiteral("cues/%1/%2").arg(number).arg(id)));
    // Kept by file in the project, never with the source.
    QVERIFY(!cueSetting(video, number, "time")->info().isStored());
    QVERIFY(cueSetting(video, number, "go")->info().isMomentary());
    // An empty cue can only be placed.
    QVERIFY(!cueSetting(video, number, "time")->value().isValid());
    QVERIFY(!cueSetting(video, number, "name")->isAvailable());
    QVERIFY(!cueSetting(video, number, "clear")->isAvailable());
    QVERIFY(cueSetting(video, number, "go")->isAvailable());
    QVERIFY(cueSetting(video, number, "set")->isAvailable());
    QCOMPARE(cueSetting(video, number, "color")->value().value<QColor>(), MediaCues::defaultColor(number));
  }
  QVERIFY(!cueSetting(video, MediaCues::CUE_COUNT + 1, "go"));
}

void TestMediaCues::cueIsNamedWithItsNumberInLinks()
{
  Video video(FIRST_ID);
  const LinkTarget target = LinkTarget::of(LinkTarget::SourceElement, FIRST_ID, "cues/3/go");
  QCOMPARE(linkSettingLabel(target, cueSetting(video, 3, "go")), QString("Cue 3: Go"));
}

void TestMediaCues::emptyCueOfUnloadedVideoIsNotPlaced()
{
  // Where the video plays is not known: nothing is placed.
  Video video(FIRST_ID);
  QVERIFY(!video.goToCue(1));
  QVERIFY(!video.placeCueHere(1));
  QVERIFY(video.cueStore()->isEmpty());
}

void TestMediaCues::sourcesOfOneFileShareItsCues()
{
  if (_clip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");
  QSharedPointer<MediaCues> cues(new MediaCues);
  Video first(_clip, VIDEO_URI, 1.0, FIRST_ID);
  Video second(_clip, VIDEO_URI, 1.0, SECOND_ID);
  first.setCueStore(cues);
  second.setCueStore(cues);
  QTRY_VERIFY_WITH_TIMEOUT(first.duration() > 0.0, LOAD_TIMEOUT_MS);

  // A press on an empty cue places it where the video plays.
  QVERIFY(cueSetting(first, 1, "go")->setValue(true));
  QVERIFY(cues->hasCue(_clip, 1));
  QVERIFY(cueSetting(second, 1, "time")->value().isValid());
  QVERIFY(cueSetting(second, 1, "name")->isAvailable());

  // Written in one source, seen in the other.
  QVERIFY(cueSetting(first, 2, "time")->setValue(1.5));
  QCOMPARE(cueSetting(second, 2, "time")->value().toDouble(), 1.5);
  QVERIFY(cueSetting(second, 2, "name")->setValue("Explosion"));
  QCOMPARE(cueSetting(first, 2, "name")->value().toString(), QString("Explosion"));
  QVERIFY(cueSetting(second, 2, "color")->setValue(QColor(Qt::cyan)));
  QCOMPARE(cueSetting(first, 2, "color")->value().value<QColor>(), QColor(Qt::cyan));

  QVERIFY(cueSetting(second, 2, "clear")->setValue(true));
  QVERIFY(!cues->hasCue(_clip, 2));
  QVERIFY(!cueSetting(first, 2, "time")->value().isValid());
  QVERIFY(!cueSetting(first, 2, "name")->isAvailable());
}

void TestMediaCues::goJumpsAndPlays()
{
  if (_clip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");
  Video video(_clip, VIDEO_URI, 1.0, FIRST_ID);
  QSignalSpy jumped(video.cueStore(), &MediaCues::jumped);
  QTRY_VERIFY_WITH_TIMEOUT(video.duration() > 0.0, LOAD_TIMEOUT_MS);
  QVERIFY(cueSetting(video, 4, "time")->setValue(2.0));

  // Paused alone, then pressed: it jumps and plays from there.
  video.setPlayRequested(false);
  QVERIFY(cueSetting(video, 4, "go")->setValue(true));
  QVERIFY(video.isPlayRequested());
  QCOMPARE(jumped.count(), 1);
  QCOMPARE(jumped.at(0).at(1).toInt(), 4);
  QTRY_VERIFY_WITH_TIMEOUT(std::abs(video.position() - 2.0) < JUMP_TOLERANCE
                           || video.position() > 2.0, LOAD_TIMEOUT_MS);
}

void TestMediaCues::anotherFileHasItsOwnCues()
{
  if (_clip.isEmpty() || _otherClip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");
  Video video(_clip, VIDEO_URI, 1.0, FIRST_ID);
  QVERIFY(cueSetting(video, 1, "time")->setValue(1.0));
  QVERIFY(cueSetting(video, 1, "name")->isAvailable());

  QVERIFY(video.setUri(_otherClip));
  QVERIFY(!cueSetting(video, 1, "time")->value().isValid());
  QVERIFY(!cueSetting(video, 1, "name")->isAvailable());

  // The cues of the first file are still there.
  QVERIFY(video.setUri(_clip));
  QCOMPARE(cueSetting(video, 1, "time")->value().toDouble(), 1.0);
}

void TestMediaCues::barShowsCuesOfVideosOnly()
{
  // Not for a camera nor for another kind of source.
  ColorGenerator color;
  InspectorPage colorPage(color.settings(), "cue-bar-test");
  showCueBar(&colorPage, &color);
  QVERIFY(!colorPage.findChild<CueBar*>());

  if (_clip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");
  Video video(_clip, VIDEO_URI, 1.0, FIRST_ID);
  QTRY_VERIFY_WITH_TIMEOUT(video.duration() > 0.0, LOAD_TIMEOUT_MS);
  QVERIFY(cueSetting(video, 1, "time")->setValue(0.0));
  QVERIFY(cueSetting(video, 2, "time")->setValue(1.0));
  QVERIFY(cueSetting(video, 3, "time")->setValue(video.duration()));
  QVERIFY(cueSetting(video, 2, "name")->setValue("Entrée du loup"));
  InspectorPage page(video.settings(), "cue-bar-test");
  page.resize(360, 900);
  showCueBar(&page, &video);
  CueBar* bar = nullptr;
  QTRY_VERIFY((bar = page.findChild<CueBar*>()));
  bar->resize(300, bar->height());
  // From one end of the bar to the other, in order.
  QVERIFY(bar->xOf(0.0) >= 0);
  QVERIFY(bar->xOf(1.0) > bar->xOf(0.0));
  QVERIFY(bar->xOf(video.duration()) > bar->xOf(1.0));
  QVERIFY(bar->xOf(video.duration()) < bar->width());
  QCOMPARE(bar->xOf(video.duration() * 2), bar->xOf(video.duration()));
  // The rows of the cues fit the narrowest inspector, without scrolling sideways.
  QVERIFY2(page.widget()->minimumSizeHint().width() <= 360,
           qPrintable(QString::number(page.widget()->minimumSizeHint().width())));
  if (!qEnvironmentVariableIsEmpty("MAPMAP_CUE_SNAPSHOT"))
    page.widget()->grab().save(qEnvironmentVariable("MAPMAP_CUE_SNAPSHOT"));
}

void TestMediaCues::oscPlacesJumpsToAndClearsCues()
{
  // OSC reaches the cues at their paths, without commands of their own.
  if (_clip.isEmpty())
    QSKIP("ffmpeg (with libx264) not available to generate test clips");
  Video video(_clip, VIDEO_URI, 1.0, FIRST_ID);
  QTRY_VERIFY_WITH_TIMEOUT(video.duration() > 0.0, LOAD_TIMEOUT_MS);
  auto send = [&video](const QString& path, const QVariantList& values) {
    const OscAction action = parseOscAction(QStringLiteral("/mapmap/source/%1/%2").arg(FIRST_ID).arg(path), values);
    if (action.type != OscAction::SourceSetting || action.id != FIRST_ID)
      return false;
    Setting* setting = video.settings()->find(action.path);
    return setting && writeRemoteSetting(video, setting, action.values, false);
  };

  QVERIFY(send("cues/3/time", { 2.5 }));
  QCOMPARE(video.cueStore()->cue(_clip, 3).time, 2.5);
  QVERIFY(send("cues/3/name", { QString("Explosion") }));
  QCOMPARE(video.cueStore()->cue(_clip, 3).name, QString("Explosion"));

  // A press: 1 jumps and plays; 0, a release, does nothing.
  QSignalSpy jumped(video.cueStore(), &MediaCues::jumped);
  video.setPlayRequested(false);
  QVERIFY(send("cues/3/go", { 0 }));
  QCOMPARE(jumped.count(), 0);
  QVERIFY(!video.isPlayRequested());
  QVERIFY(send("cues/3/go", { 1 }));
  QCOMPARE(jumped.count(), 1);
  QVERIFY(video.isPlayRequested());

  QVERIFY(send("cues/3/clear", { 1 }));
  QVERIFY(!video.cueStore()->hasCue(_clip, 3));
}
