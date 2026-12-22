/*
 * main.cpp
 *
 * Test runner for the MapMap unit tests. Runs every test suite in a single
 * executable and returns a non-zero status if any suite fails.
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <QApplication>
#include <QtTest/QtTest>
#include <QDir>

#ifdef Q_OS_MACOS
#include <QTimer>
#include <CoreFoundation/CoreFoundation.h>
#endif

#include "TestMaths.h"
#include "TestUtil.h"
#include "TestMcpAccess.h"
#include "TestFrameStats.h"
#include "TestMediaCues.h"
#include "TestUidAllocator.h"
#include "TestShape.h"
#include "TestShapeGeometry.h"
#include "TestShapeRenderer.h"
#include "TestGenerators.h"
#include "TestTextGenerator.h"
#include "TestCanvasOverlay.h"
#include "TestEditorKeys.h"
#include "TestHandleModeKeys.h"
#include "TestVertexArrowKeys.h"
#include "TestWheelNavigation.h"
#include "TestLevelSlider.h"
#include "TestOsc.h"
#include "TestFileVersion.h"
#include "TestVideo.h"
#include "TestCameraSource.h"
#include "TestMappingManager.h"
#include "TestProjectRoundTrip.h"
#include "TestProjectTypes.h"
#include "TestSettings.h"
#include "TestSettingFormat.h"
#include "TestInspector.h"
#include "TestLinks.h"
#include "TestLinkKeys.h"
#include "TestMidi.h"
#include "TestGamepad.h"
#include "TestMidiLinks.h"
#include "TestSourceTypes.h"
#include "TestIsfShader.h"
#include "TestLayerTree.h"
#include "TestEffects.h"
#include "TestOutputScreen.h"
#include "TestTranslations.h"
#include "TestAutoMap.h"
#include "TestRecovery.h"

namespace {

/// Environment variable naming a folder where each test class also writes its results.
const char* const LOG_DIR_VARIABLE = "MAPMAP_TESTS_LOG_DIR";

/**
 * Runs the tests of @a test with the arguments of the command line.
 *
 * When MAPMAP_TESTS_LOG_DIR names a folder, the results of each class are also written there,
 * in <class>.txt. The automated builds of Windows need it: there, the results written to the
 * console never reach the log of the build, even redirected to a file.
 */
int runTests(QObject* test, int argc, char** argv)
{
  const QString logDir = qEnvironmentVariable(LOG_DIR_VARIABLE);
  if (logDir.isEmpty())
    return QTest::qExec(test, argc, argv);

  QDir().mkpath(logDir);
  const QString className = QString::fromLatin1(test->metaObject()->className()).section("::", -1);
  QStringList arguments;
  for (int i = 0; i < argc; ++i)
    arguments << QString::fromLocal8Bit(argv[i]);
  // Once a logger is given with -o, the console needs one too.
  arguments << "-o" << QDir(logDir).filePath(className + ".txt") + ",txt" << "-o" << "-,txt";
  return QTest::qExec(test, arguments);
}

} // namespace

#ifdef Q_OS_MACOS
namespace {

/// How often the macOS main run loop is run by hand, in milliseconds.
const int MAIN_RUN_LOOP_INTERVAL_MS = 5;

/**
 * Runs the macOS main run loop at a steady pace when Qt's event loop does
 * not, with a timer owned by the application.
 *
 * AVFoundation, which plays video on macOS, reports through the main run
 * loop: a file is loaded and frames are delivered only when that loop runs.
 * The native "cocoa" platform runs it, but the "offscreen" one used by the
 * tests does not (with Homebrew's Qt it runs a GLib event loop instead), so
 * without this a QMediaPlayer stays in LoadingMedia and never gives a frame.
 */
void runMainRunLoopIfNeeded(QApplication& app)
{
  if (QGuiApplication::platformName() == QLatin1String("cocoa"))
    return;

  QTimer* timer = new QTimer(&app);
  QObject::connect(timer, &QTimer::timeout, [] {
    // Handle what is pending, without waiting.
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true);
  });
  timer->start(MAIN_RUN_LOOP_INTERVAL_MS);
}

} // namespace
#endif

int main(int argc, char** argv)
{
  // QApplication: video decoding and OpenGL tests need a GUI platform, and
  // sources use QFileIconProvider (Qt Widgets) for their icons
  // (CI runs with QT_QPA_PLATFORM=offscreen).
  QApplication app(argc, argv);

#ifdef Q_OS_MACOS
  runMainRunLoopIfNeeded(app);
#endif

  int status = 0;
  {
    TestMaths test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestUtil test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestMcpAccess test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestFrameStats test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestMediaCues test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestUidAllocator test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestShape test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestShapeGeometry test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestShapeRenderer test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestGenerators test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestTextGenerator test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestCanvasOverlay test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestEditorKeys test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestHandleModeKeys test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestVertexArrowKeys test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestWheelNavigation test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestLevelSlider test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestOsc test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestFileVersion test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestVideo test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestCameraSource test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestMappingManager test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestLinks test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestLinkKeys test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestMidi test;
    status |= QTest::qExec(&test, argc, argv);
  }
  {
    TestGamepad test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestMidiLinks test;
    status |= QTest::qExec(&test, argc, argv);
  }
  {
    TestOutputScreen test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestTranslations test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestAutoMap test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestRecovery test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestProjectRoundTrip test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestProjectTypes test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestSettings test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestSettingFormat test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestInspector test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestSourceTypes test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestIsfShader test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestLayerTree test;
    status |= runTests(&test, argc, argv);
  }
  {
    TestEffects test;
    status |= runTests(&test, argc, argv);
  }

  return status;
}
