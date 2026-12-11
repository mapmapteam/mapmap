/*
 * TestCanvasOverlay.h
 *
 * Unit tests for the window that shows the image of a view (src/gui/CanvasOverlay): it
 * follows the viewport of the view, and leaves it the mouse.
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef TEST_CANVAS_OVERLAY_H_
#define TEST_CANVAS_OVERLAY_H_

#include <QtTest/QtTest>

class TestCanvasOverlay : public QObject
{
  Q_OBJECT

private slots:
  void coversTheViewport();
  void followsTheScrollBars();
  void followsAHiddenView();
  void attachesToALateParent();
  void leavesTheMouseToTheView();
  void seesTheMouseComeBack();
  void leavesTheWidgetsAround();
  void neverPaintsTheViewport();
  void makesNoWidgetNative();
  void goesWithTheView();
};

#endif /* TEST_CANVAS_OVERLAY_H_ */
