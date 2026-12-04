/*
 * TestCameraSource.cpp
 *
 * (c) 2026 Alexandre Quessy
 * (c) 2026 Sofian Audry
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestCameraSource.h"

#include <QCameraDevice>
#include <QJsonObject>
#include <QMediaDevices>
#include <QScopedPointer>

#include "SourceTypes.h"
#include "ProjectLabels.h"
#include "Source.h"

using namespace mmp;

void TestCameraSource::initTestCase()
{
  // Video and Camera are registered with the SourceTypeRegistry on its first use.
}

void TestCameraSource::cameraIsSavedUnderItsOwnClassName()
{
  Camera camera;
  QJsonObject savedCamera;
  camera.write(savedCamera);
  QCOMPARE(savedCamera[ProjectLabels::TYPE].toString(), ProjectTypes::CAMERA);

  Video video;
  QJsonObject savedVideo;
  video.write(savedVideo);
  QCOMPARE(savedVideo[ProjectLabels::TYPE].toString(), ProjectTypes::VIDEO);
}

void TestCameraSource::savedClassNameReloadsAsTheSameKindOfSource_data()
{
  QTest::addColumn<QString>("savedClassName");
  QTest::addColumn<bool>("expectedIsCamera");

  QTest::newRow("camera") << "Camera" << true;
  QTest::newRow("video file") << "Video" << false;
}

void TestCameraSource::savedClassNameReloadsAsTheSameKindOfSource()
{
  QFETCH(QString, savedClassName);
  QFETCH(bool, expectedIsCamera);

  // Same steps as ProjectReader::parseSource().
  QVERIFY(SourceTypeRegistry::instance().find(savedClassName) != nullptr);
  QScopedPointer<Source> instance(SourceTypeRegistry::instance().create(savedClassName, NULL_UID));
  Video* source = qobject_cast<Video*>(instance.data());
  QVERIFY(source != nullptr);
  QCOMPARE(source->isCamera(), expectedIsCamera);
  QCOMPARE(source->getUri(), QString(""));
}

void TestCameraSource::unknownUriIsNotACaptureDeviceId()
{
  QVERIFY(!Camera::isCaptureDeviceId(""));
  QVERIFY(!Camera::isCaptureDeviceId("/no/such/folder/movie.mov"));
}

void TestCameraSource::availableCameraIdIsACaptureDeviceId()
{
  const QList<QCameraDevice> cameras = QMediaDevices::videoInputs();
  if (cameras.isEmpty())
    QSKIP("No camera on this machine.");

  for (const QCameraDevice& camera : cameras)
    QVERIFY(Camera::isCaptureDeviceId(QString::fromUtf8(camera.id())));
}
