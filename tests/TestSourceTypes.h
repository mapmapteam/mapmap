/*
 * TestSourceTypes.h
 *
 * Unit tests for the registry of the kinds of sources (src/core/SourceTypes) and the
 * menu actions made from it (src/gui/AddSourceActions).
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_SOURCE_TYPES_H_
#define TEST_SOURCE_TYPES_H_

#include <QtTest/QtTest>

class TestSourceTypes : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();
  void cleanup();

  void builtinTypesAreRegistered();
  void sourcesNameTheirKind();
  void categoriesHaveAWordForMcp();
  void newTypeIsOfferedInTheAddMenu();
  void newTypeIsReadFromProjects();
  void formerTypesAreFollowed();
  void unknownTypeMakesNoSource();
};

#endif /* TEST_SOURCE_TYPES_H_ */
