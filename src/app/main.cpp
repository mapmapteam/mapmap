// NOTE: To run, it is recommended not to be in Compiz or Beryl, they have shown some instability.

#include <iostream>
#include <QLocale>
#include <QTranslator>
#include <QDebug>
#include <QCommandLineParser>
#include <QCommandLineOption>
#include <QOpenGLContext>

#include "MM.h"
#include "FrameStats.h"
#include "VideoImpl.h"
#include "MainWindow.h"
#include "OutputScreen.h"
#include "MainApplication.h"

#include "MetaObjectRegistry.h"
#include "ShaderLibrary.h"
#include "SourceTypes.h"

#ifdef Q_OS_MAC
#include "Syphon.h"
#endif

#include <stdlib.h>

MM_USE_NAMESPACE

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
      QStringLiteral("Syphon"), SourceTypeInfo::Live, []() { return Source::tr("Syphon"); }));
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
    "Use MCP server port number <mcp-port> (0 to disable).", "mcp-port", "");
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

  // Before any video is opened.
  if (parser.isSet(frameStatsOption) || parser.isSet(frameStatsSyncOption))
  {
    FrameStats::setEnabled(true);
    FrameStats::setSynchronous(parser.isSet(frameStatsSyncOption));
    FrameStats::startLogging();
  }
  VideoImpl::setForceCpuConversion(parser.isSet(forceCpuConversionOption));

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

    // Numbers are written in the language of the interface, as in "2,4 Hz" in French.
    QLocale::setDefault(QLocale(lang));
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

  // finally, load the project file.
  if (projectFileValue != "")
  {
    win->loadFile(projectFileValue);
  }

  QString oscPortValue = parser.value("osc-port");
  if (oscPortValue != "")
    win->setOscPort(oscPortValue);

  if (parser.isSet(verboseOption))
    win->setVerbose(true);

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

  // Start app.
  int result = app.exec();

  delete win;
  return result;
}
