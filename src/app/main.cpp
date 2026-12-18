// NOTE: To run, it is recommended not to be in Compiz or Beryl, they have shown some instability.

#include <iostream>
#include <QLocale>
#include <QTranslator>
#include <QDebug>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QOpenGLContext>

#include "MM.h"
#include "FloatImages.h"
#include "FrameStats.h"
#include "VideoImpl.h"
#include "CanvasWindow.h"
#include "MainWindow.h"
#include "AutoMappingDialog.h"
#include "OutputScreen.h"
#include "MainApplication.h"

#include "MetaObjectRegistry.h"
#include "ShaderLibrary.h"
#include "SourceTypes.h"

#ifdef Q_OS_MAC
#include "Syphon.h"
#endif

#ifdef HAVE_GAMEPAD
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QTimer>
#include "GamepadInterface.h"
#endif

#include <stdlib.h>

MM_USE_NAMESPACE

// How long --list-gamepads waits for the controllers already connected before saying there are
// none, in milliseconds.
const int GAMEPAD_SEARCH_DELAY_MS = 1000;

// This class is just used to provide sleep functionalities in the main() method.
class I : public QThread
{
public:
  static void sleep(unsigned long secs) {
    QThread::sleep(secs);
  }
  static void msleep(unsigned long msecs) {
    QThread::msleep(msecs);
  }
  static void usleep(unsigned long usecs) {
    QThread::usleep(usecs);
  }
};

void initRegistry()
{
  MetaObjectRegistry& registry = MetaObjectRegistry::instance();
  registry.addBuiltinTypes();
#ifdef Q_OS_MAC
  SourceTypeRegistry::instance().add(SourceTypeInfo::ofClass<Syphon>(
      ProjectTypes::SYPHON, SourceTypeInfo::Live, []() { return Source::tr("Syphon"); }));
#endif
}

// Writes the game controllers connected, then each button pressed and each axis pushed beyond
// half way, until Ctrl+C, without a window: to check a controller before a show, even on a
// computer without a desktop. Returns the exit code.
int listGamepads(QApplication& app)
{
#ifdef HAVE_GAMEPAD
  GamepadInterface gamepads;
  if (!gamepads.isAvailable())
  {
    std::cerr << "Game controllers are not available on this computer." << std::endl;
    return 1;
  }
  const QString mappings = GamepadInterface::mappingsFilePath();
  std::cout << "Mappings of the user: " << QDir::toNativeSeparators(mappings).toStdString()
            << (QFileInfo::exists(mappings) ? "" : " (not found)") << std::endl;
  std::cout << "Listening to the game controllers. Press Ctrl+C to stop." << std::endl;

  // The controllers already written, to write only those that come or go.
  QStringList written;
  QObject::connect(&gamepads, &GamepadInterface::controllersChanged, [&gamepads, &written]() {
    const QStringList connected = gamepads.controllers();
    for (const QString& name : connected)
      if (!written.contains(name))
        std::cout << "Connected: " << name.toStdString() << std::endl;
    for (const QString& name : written)
      if (!connected.contains(name))
        std::cout << "Disconnected: " << name.toStdString() << std::endl;
    written = connected;
  });
  QTimer::singleShot(GAMEPAD_SEARCH_DELAY_MS, &gamepads, [&gamepads]() {
    if (gamepads.controllers().isEmpty())
      std::cout << "No game controller found yet: connect one or turn it on." << std::endl;
  });

  // The axes pushed beyond half way, by controller and element: written once per push.
  QSet<QString> pushed;
  QObject::connect(&gamepads, &GamepadInterface::eventReceived,
                   [&pushed](const QString& controller, const GamepadEvent& event) {
    const std::string element = QString("%1 (%2)").arg(event.element, gamepadElementText(event.element)).toStdString();
    if (event.kind == GamepadEvent::Button)
    {
      if (event.isPressed())
        std::cout << controller.toStdString() << ": " << element << " pressed" << std::endl;
      return;
    }
    const QString key = controller + QLatin1Char('/') + event.element;
    if (!gamepadAxisCountsAsPressed(event.value))
    {
      pushed.remove(key);
      return;
    }
    if (pushed.contains(key))
      return;
    pushed.insert(key);
    std::cout << controller.toStdString() << ": " << element << " pushed to "
              << QString::number(event.value, 'f', 2).toStdString() << std::endl;
  });
  return app.exec();
#else
  Q_UNUSED(app);
  std::cerr << "MapMap was built without game controllers (SDL 2)." << std::endl;
  return 1;
#endif
}

// Intercept all logging message and display it in the console
void logMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
  ConsoleWindow::console()->printMessage(type, context, msg);
}

int main(int argc, char *argv[])
{
  // Enable shared OpenGL contexts so the two canvases share textures.
  QApplication::setAttribute(Qt::AA_ShareOpenGLContexts);

  // Initialize meta-object registry.
  initRegistry();

  MainApplication app(argc, argv);

  // Install message handler after QGuiApplication has been instantiated.
  qInstallMessageHandler(logMessageHandler);

  QCommandLineParser parser;
  parser.setApplicationDescription("Video mapping editor");

  // --help option
  const QCommandLineOption helpOption = parser.addHelpOption();

  // --version option
  const QCommandLineOption versionOption = parser.addVersionOption();

  // --fullscreen option
  QCommandLineOption fullscreenOption(QStringList() << "F" << "fullscreen",
    "Cover the output screen with the output, without asking (see --output-screen).");
  parser.addOption(fullscreenOption);

  // --performance option
  QCommandLineOption performanceOption("performance",
    "Start in performance mode, even if the project was saved in edit mode: the shapes are locked against "
    "the mouse, the keyboard and controllers, and nothing can be added or deleted.");
  parser.addOption(performanceOption);

  // --output-screen option
  QCommandLineOption outputScreenOption("output-screen",
    "Show the output on <screen> for this session: its name, as --list-screens writes it, or its number in that list.",
    "screen");
  parser.addOption(outputScreenOption);

  // --list-screens option
  QCommandLineOption listScreensOption("list-screens",
    "Write the number and the name of each connected screen, then quit.");
  parser.addOption(listScreensOption);

  // --file option
  QCommandLineOption fileOption(QStringList() << "f" << "file",
    "Load project from <file>.", "file", "");
  parser.addOption(fileOption);

  // --reset-settings option
  QCommandLineOption resetSettingsOption(QStringList() << "R" << "reset-settings",
    "Reset MapMap settings, such as GUI properties.");
  parser.addOption(resetSettingsOption);

  // --osc-port option
  QCommandLineOption oscPortOption(QStringList() << "p" << "osc-port",
    "Use OSC port number <osc-port>.", "osc-port", "");
  parser.addOption(oscPortOption);

#ifdef HAVE_MCP
  // --mcp-port option
  QCommandLineOption mcpPortOption(QStringList() << "m" << "mcp-port",
    "Use MCP server port number <mcp-port> (0 to disable). Its token is that of the environment "
    "variable MAPMAP_MCP_TOKEN (none when it is empty, except on Windows), or a random one; the log gives the file "
    "that holds the port and the token.", "mcp-port", "");
  parser.addOption(mcpPortOption);
#endif

  // --lang option
  QCommandLineOption localeOption(QStringList() << "l" << "lang",
    "Use language <lang>.", "lang", "");
  parser.addOption(localeOption);

  // --verbose option
  QCommandLineOption verboseOption(QStringList() << "V" << "verbose",
    "Enable verbose output, including OSC message logging.");
  parser.addOption(verboseOption);

  // --frame-rate option
  QCommandLineOption frameRateOption(QStringList() << "r" << "frame-rate",
    "Use a framerate of <frame-rate> per second (default: the one set in the preferences).", "frame-rate");
  parser.addOption(frameRateOption);

  // --frame-stats option
  QCommandLineOption frameStatsOption("frame-stats",
    "Write the time of each step of the image path to the log, once per second.");
  parser.addOption(frameStatsOption);

  // --frame-stats-sync option
  QCommandLineOption frameStatsSyncOption("frame-stats-sync",
    "Like --frame-stats, but wait for the graphics card after each step, to get its real cost (slows MapMap down).");
  parser.addOption(frameStatsSyncOption);

  // --force-cpu-conversion option
  QCommandLineOption forceCpuConversionOption("force-cpu-conversion",
    "Convert the colors of videos on the processor instead of the graphics card, to compare.");
  parser.addOption(forceCpuConversionOption);

  // --widget-canvases option
  QCommandLineOption widgetCanvasesOption("widget-canvases",
    "Draw the editors and the output in widgets, composed with the rest of their window, "
    "instead of in windows of their own, to compare.");
  parser.addOption(widgetCanvasesOption);

  // --list-gamepads option
  QCommandLineOption listGamepadsOption("list-gamepads",
    "Write the game controllers connected, then each button pressed and each axis pushed beyond half way, until Ctrl+C. Opens no window.");
  parser.addOption(listGamepadsOption);

  // --auto-mapping-simulation option
  QCommandLineOption autoMappingSimulationOption("auto-mapping-simulation",
    "In Tools > Auto-Mapping, film a computed scene instead of a camera: to try the scan without a camera or a projector.");
  parser.addOption(autoMappingSimulationOption);

  // --auto-mapping-save-images option
  QCommandLineOption autoMappingSaveImagesOption("auto-mapping-save-images",
    "Write the images of the camera kept by Tools > Auto-Mapping, and the scene seen from the projector, to <folder>. "
    "Without this option, no image of the camera is ever written.", "folder");
  parser.addOption(autoMappingSaveImagesOption);

  // Positional argument: file
  parser.addPositionalArgument("file", "Load project from that file.");

  parser.process(app);
  if (parser.isSet(versionOption) || parser.isSet(helpOption))
  {
    return 0;
  }
  // Written to the terminal, not to the log: a Raspberry Pi without a desktop has nothing else.
  if (parser.isSet(listScreensOption))
  {
    for (const QString& line : describeConnectedScreens())
      std::cout << line.toStdString() << std::endl;
    return 0;
  }
  if (parser.isSet(resetSettingsOption))
  {
    Util::eraseSettings();
  }
  if (parser.isSet(listGamepadsOption))
  {
    return listGamepads(app);
  }

  // Before any video is opened.
  if (parser.isSet(frameStatsOption) || parser.isSet(frameStatsSyncOption))
  {
    FrameStats::setEnabled(true);
    FrameStats::setSynchronous(parser.isSet(frameStatsSyncOption));
    FrameStats::startLogging();
  }
  VideoImpl::setForceCpuConversion(parser.isSet(forceCpuConversionOption));
  // Before the main window is created.
  CanvasWindow::setUsed(!parser.isSet(widgetCanvasesOption));

  // IMPORTANT: Translator must be set *before* the MainWindow is created for it to work.
  QSettings settings;
  // Get language from command line or user settings
  QString lang = parser.value("lang").isEmpty()
                 ? settings.value("language").toString()
                 : parser.value("lang");

  QTranslator qtTranslator;
  QTranslator appTranslator;
  if (MM::SUPPORTED_LANGUAGES.contains(lang))
  {
#ifdef Q_OS_WIN32
    (void)qtTranslator.load(QString("qt_%1").arg(lang),
                      QApplication::applicationDirPath().append("/translations"));
#else
    (void)qtTranslator.load(QString("qtbase_%1").arg(lang),
                      QLibraryInfo::path(QLibraryInfo::TranslationsPath));
#endif
    app.installTranslator(&qtTranslator);

    (void)appTranslator.load(QString(":/translations_mapmap_%1").arg(lang));
    app.installTranslator(&appTranslator);

    // Qt lays the interface out from right to left when this text is translated as "RTL"
    // (Arabic), from left to right when it is "LTR" (every other language).
    // The text and its comment are those Qt looks up (see QGuiApplication).
    static const char* const LAYOUT_DIRECTION_TEXT[] = QT_TRANSLATE_NOOP3(
      "QGuiApplication", "QT_LAYOUT_DIRECTION",
      "Translate this string to the string 'LTR' in left-to-right languages or to 'RTL' "
      "in right-to-left languages (such as Hebrew and Arabic) to get proper widget layout.");
    (void)LAYOUT_DIRECTION_TEXT;

    // Numbers are written in the language of the interface, as in "2,4 Hz" in French.
    // In Arabic, with the digits 0 to 9, as in Morocco, rather than the Arabic-Indic
    // digits of the default Arabic of Qt: they are safer for times, ports and OSC values.
    QLocale locale(lang);
    if (locale.language() == QLocale::Arabic)
      locale = QLocale(QLocale::Arabic, QLocale::Morocco);
    QLocale::setDefault(locale);
  }
  else {
    qWarning() << "Unrecognized/unsupported language: " << lang;
  }

  // Create splash screen.
  QPixmap pixmap(":/mapmap-splash");
  QSplashScreen splash(pixmap);

  // Show splash.
  splash.show();

  splash.showMessage("  " + QObject::tr("Initiating program..."),
                     Qt::AlignLeft | Qt::AlignTop, MM::WHITE);

  // Let splash for at least one second.
  I::sleep(1);

  // Tried once, during the splash, so that the log tells it from the start: generators
  // that keep their state need images of floating-point numbers.
  FloatImages::isSupported();

  // The generators shipped as shader files, once the translator is set: their names are
  // translated as they are read. Before the window, whose menus list them.
  ShaderLibrary::loadShipped();

  // Create window.
  MainWindow* win = MainWindow::window();
  // Add custom font
  int id = QFontDatabase::addApplicationFont(":/base-font");
  QString family = QFontDatabase::applicationFontFamilies(id).at(0);
  app.setFont(QFont(family, 11, QFont::Normal));

  // Load stylesheet.
  QFile stylesheet(":/stylesheet");
  if (!stylesheet.open(QFile::ReadOnly))
    qWarning() << "Could not open embedded stylesheet" << stylesheet.fileName();
  app.setStyleSheet(QLatin1String(stylesheet.readAll()));

  // read positional argument:
  const QStringList args = parser.positionalArguments();
  QString projectFileValue = QString();

  // there are two ways to specify the project file name.
  // The 2nd overrides the first:

  // read the file option value: (overrides the positional argument)
  projectFileValue = parser.value("file");
  // read the first positional argument:
  if (! args.isEmpty())
  {
    projectFileValue = args.first();
  }

  // An installation that starts on its own has nobody to answer: it opens the project as it
  // was saved, and the log says that a backup copy waits.
  const bool unattended = parser.isSet(performanceOption) || parser.isSet(fullscreenOption);

  // finally, load the project file.
  if (projectFileValue != "")
  {
    if (unattended)
    {
      win->loadFile(projectFileValue);
      win->logWaitingRecovery(projectFileValue);
    }
    else
    {
      // Asks first when MapMap stopped before the changes of this project were saved.
      win->openProjectFile(projectFileValue);
    }
  }
  else if (unattended)
  {
    win->logWaitingRecovery(QString());
  }

  // After the project, which may have been saved in edit mode.
  if (parser.isSet(performanceOption))
    win->getMappingManager().setPerformanceMode(true);

  QString oscPortValue = parser.value("osc-port");
  if (oscPortValue != "")
    win->setOscPort(oscPortValue);

  if (parser.isSet(verboseOption))
    win->setVerbose(true);

  AutoMappingDialog::setSimulation(parser.isSet(autoMappingSimulationOption));
  AutoMappingDialog::setImagesFolder(parser.value(autoMappingSaveImagesOption));

#ifdef HAVE_MCP
  QString mcpPortValue = parser.value("mcp-port");
  if (mcpPortValue != "")
    win->setMcpPort(mcpPortValue);
#endif

  // When not given, the frame rate saved in the preferences is used.
  if (parser.isSet(frameRateOption))
  {
    bool optionOk;
    qreal fps = parser.value(frameRateOption).toDouble(&optionOk);
    if (optionOk)
      win->setFramesPerSecond(fps);
    else
      qFatal("Invalid option <frame-rate>.");
  }

  // Terminate splash.
  splash.showMessage("  " + QObject::tr("Done."),
                     Qt::AlignLeft | Qt::AlignTop, MM::WHITE);
  splash.finish(win);
  splash.raise();

  // Launch program.
  win->show();

  if (parser.isSet(outputScreenOption))
  {
    const QString screen = parser.value(outputScreenOption);
    if (!win->setOutputScreenByNameOrNumber(screen))
      qWarning().noquote() << "No screen is called" << screen << "- the output stays on the retained screen."
                           << "Connected screens:\n" << describeConnectedScreens().join('\n');
  }

  if (parser.isSet(fullscreenOption))
  {
    win->startFullScreen();
  }

  // Without a project file, the projects whose MapMap stopped before they were saved, once
  // the window is shown.
  if (projectFileValue == "" && !unattended)
    QTimer::singleShot(0, win, &MainWindow::offerRecoveryAtLaunch);

  // Start app.
  int result = app.exec();

  delete win;
  return result;
}
