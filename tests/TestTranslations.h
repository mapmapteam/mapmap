/*
 * TestTranslations.h
 *
 * Unit tests for the list of the languages of MapMap: a language must be named in
 * MM::SUPPORTED_LANGUAGES (the list of the preferences), in mapmap.pro (the .ts files
 * lupdate fills in), in translations/translation.qrc (the translations put in the program)
 * and as a file in translations/. A language missing from one of them is offered but stays
 * in English, or is translated but never offered.
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_TRANSLATIONS_H_
#define TEST_TRANSLATIONS_H_

#include <QtTest/QtTest>

class TestTranslations: public QObject
{
  Q_OBJECT

private slots:
  void projectListsTheSupportedLanguages();
  void resourcesListTheSupportedLanguages();
  void filesAreTheSupportedLanguages();
  void layoutDirectionIsTranslated();
};

#endif /* TEST_TRANSLATIONS_H_ */
