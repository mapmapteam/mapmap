/*
 * TestProjectTypes.h
 *
 * Unit tests for the types written in project files (src/core/ProjectTypes): their form
 * "<provider>:<name>", the names of earlier versions, and the types MapMap registers.
 *
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_PROJECT_TYPES_H_
#define TEST_PROJECT_TYPES_H_

#include <QtTest/QtTest>

class TestProjectTypes : public QObject
{
  Q_OBJECT

private slots:
  void idsHaveAProviderAndAName_data();
  void idsHaveAProviderAndAName();
  void formerNamesLeadToTheirIds_data();
  void formerNamesLeadToTheirIds();
  void typeIsReadFromEitherKey();
  void everySourceTypeHasAProvider();
  void everyLayerAndShapeTypeHasAProvider();
  void sourceTypeWithoutProviderIsRefused();
};

#endif /* TEST_PROJECT_TYPES_H_ */
