/*
 * TestTranslations.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestTranslations.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include "MM.h"

using namespace mmp;

namespace {

/// The languages MapMap offers, sorted.
QStringList supportedLanguages()
{
  QStringList languages = MM::SUPPORTED_LANGUAGES.split(", ");
  languages.sort();
  return languages;
}

QString readSourceFile(const QString& path)
{
  QFile file(QDir(QStringLiteral(MAPMAP_SOURCE_DIR)).filePath(path));
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    return QString();
  return QString::fromUtf8(file.readAll());
}

/// The languages named in @a text by @a pattern, whose first group is the language, sorted.
QStringList languagesIn(const QString& text, const QString& pattern)
{
  QStringList languages;
  QRegularExpressionMatchIterator matches = QRegularExpression(pattern).globalMatch(text);
  while (matches.hasNext())
    languages << matches.next().captured(1);
  languages.sort();
  return languages;
}

/// The translation of QT_LAYOUT_DIRECTION in the .ts file of @a language.
QString layoutDirection(const QString& language)
{
  QFile file(QDir(QStringLiteral(MAPMAP_SOURCE_DIR)).filePath(
               QString("translations/mapmap_%1.ts").arg(language)));
  if (!file.open(QIODevice::ReadOnly))
    return QString();

  QXmlStreamReader xml(&file);
  bool inMessage = false;
  QString source;
  while (!xml.atEnd())
  {
    xml.readNext();
    if (xml.isStartElement() && xml.name() == QLatin1String("message"))
    {
      inMessage = true;
      source.clear();
    }
    else if (inMessage && xml.isStartElement() && xml.name() == QLatin1String("source"))
      source = xml.readElementText();
    else if (inMessage && xml.isStartElement() && xml.name() == QLatin1String("translation")
             && source == QLatin1String("QT_LAYOUT_DIRECTION"))
      return xml.readElementText();
    else if (xml.isEndElement() && xml.name() == QLatin1String("message"))
      inMessage = false;
  }
  return QString();
}

} // namespace

void TestTranslations::projectListsTheSupportedLanguages()
{
  const QString project = readSourceFile("mapmap.pro");
  QVERIFY(!project.isEmpty());
  QCOMPARE(languagesIn(project, "translations/mapmap_(\\w+)\\.ts"), supportedLanguages());
}

void TestTranslations::resourcesListTheSupportedLanguages()
{
  const QString resources = readSourceFile("translations/translation.qrc");
  QVERIFY(!resources.isEmpty());
  QCOMPARE(languagesIn(resources, "alias=\"translations_mapmap_(\\w+)\">mapmap_\\1\\.qm<"),
           supportedLanguages());
}

void TestTranslations::filesAreTheSupportedLanguages()
{
  const QDir folder(QDir(QStringLiteral(MAPMAP_SOURCE_DIR)).filePath("translations"));
  const QString files = folder.entryList({ "mapmap_*.ts" }, QDir::Files).join(' ');
  QCOMPARE(languagesIn(files, "mapmap_(\\w+)\\.ts"), supportedLanguages());
}

void TestTranslations::layoutDirectionIsTranslated()
{
  // Qt lays the interface out from right to left only when this text says so.
  const QStringList rightToLeft = { "ar" };
  for (const QString& language : supportedLanguages())
  {
    const QString expected = rightToLeft.contains(language) ? "RTL" : "LTR";
    QVERIFY2(layoutDirection(language) == expected,
             qPrintable(QString("%1: QT_LAYOUT_DIRECTION is \"%2\", not \"%3\"")
                        .arg(language, layoutDirection(language), expected)));
  }
}
