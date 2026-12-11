/*
 * TestCanvasOverlay.cpp
 *
 * (c) 2026 MapMap contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "TestCanvasOverlay.h"

#include <QApplication>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPointer>
#include <QVBoxLayout>
#include <QWindow>

#include "CanvasOverlay.h"

using namespace mmp;

namespace {

/// Size of the window of the tests, and of a scene larger than it.
const QSize WINDOW_SIZE(400, 300);
const QRectF LARGE_SCENE(0, 0, 4000, 3000);
/// Height of a widget beside a view.
const int BUTTON_HEIGHT = 40;

/// Counts the events of a kind that a widget receives.
class EventCounter : public QObject
{
public:
  EventCounter(QWidget* watched, QEvent::Type type) : _type(type) { watched->installEventFilter(this); }

  int count = 0;

protected:
  bool eventFilter(QObject* watched, QEvent* event) override
  {
    if (event->type() == _type)
      count++;
    return QObject::eventFilter(watched, event);
  }

private:
  QEvent::Type _type;
};

/// A view in a panel of a window, as the editors are, and the window that shows its image.
struct Editor
{
  QGraphicsScene scene;
  QWidget window;
  QWidget* panel = new QWidget;
  QPointer<QGraphicsView> view = new QGraphicsView(&scene);
  QPointer<QWindow> image = new QWindow;
  QPointer<CanvasOverlay> overlay = new CanvasOverlay(image, view);

  Editor()
  {
    // As in the main window: the view has no parent yet, then is in a panel of the window.
    auto* panelLayout = new QVBoxLayout(panel);
    panelLayout->addWidget(view);
    auto* layout = new QVBoxLayout(&window);
    layout->addWidget(panel);
    window.resize(WINDOW_SIZE);
  }

  void show()
  {
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
  }

  /// The places of the viewport and of the image, in the window.
  QRect viewportPlace() const { return QRect(view->viewport()->mapTo(&window, QPoint()), view->viewport()->size()); }
  QRect imagePlace() const
  {
    const QWidget* container = overlay->container();
    return container ? QRect(container->mapTo(&window, QPoint()), container->size()) : QRect();
  }
};

} // namespace

void TestCanvasOverlay::coversTheViewport()
{
  Editor editor;
  editor.show();
  QVERIFY(editor.overlay->container()->isVisible());
  QVERIFY(editor.image->isVisible());
  QCOMPARE(editor.imagePlace(), editor.viewportPlace());

  editor.window.resize(2 * WINDOW_SIZE);
  QCoreApplication::processEvents();
  QCOMPARE(editor.imagePlace(), editor.viewportPlace());
  QCOMPARE(editor.image->geometry(), editor.viewportPlace());
}

void TestCanvasOverlay::followsTheScrollBars()
{
  Editor editor;
  editor.view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  editor.view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  editor.show();

  // The scroll bars stay beside the image, to be seen and used.
  editor.scene.setSceneRect(LARGE_SCENE);
  editor.view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
  editor.view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
  QCoreApplication::processEvents();
  QCOMPARE(editor.imagePlace(), editor.viewportPlace());
}

void TestCanvasOverlay::followsAHiddenView()
{
  Editor editor;
  editor.show();
  editor.view->hide();
  QVERIFY(!editor.image->isVisible());
  editor.view->show();
  QVERIFY(editor.image->isVisible());
  editor.panel->hide();
  QVERIFY(!editor.image->isVisible());
  editor.panel->show();
  QVERIFY(editor.image->isVisible());
  QCOMPARE(editor.imagePlace(), editor.viewportPlace());
}

void TestCanvasOverlay::attachesToALateParent()
{
  QWidget window;
  QGraphicsView* view = new QGraphicsView;
  CanvasOverlay* overlay = new CanvasOverlay(new QWindow, view);
  QVERIFY(!overlay->container());
  view->setParent(&window);
  QVERIFY(overlay->container());
  QCOMPARE(overlay->container()->parentWidget(), &window);
}

void TestCanvasOverlay::leavesTheMouseToTheView()
{
  Editor editor;
  editor.view->viewport()->setMouseTracking(true);
  editor.show();
  const QPoint middle = editor.viewportPlace().center();
  QCOMPARE(editor.window.childAt(middle), editor.view->viewport());
  QVERIFY(editor.image->flags() & Qt::WindowTransparentForInput);
  QVERIFY(editor.image->flags() & Qt::WindowDoesNotAcceptFocus);

  // As the system sends them: to the window.
  EventCounter moves(editor.view->viewport(), QEvent::MouseMove);
  EventCounter presses(editor.view->viewport(), QEvent::MouseButtonPress);
  QWindow* handle = editor.window.windowHandle();
  QTest::mouseMove(handle, middle - QPoint(10, 10));
  QTest::mouseMove(handle, middle);
  QTest::mouseClick(handle, Qt::LeftButton, Qt::NoModifier, middle);
  QVERIFY(moves.count > 0);
  QCOMPARE(presses.count, 1);
}

void TestCanvasOverlay::seesTheMouseComeBack()
{
#ifdef Q_OS_MACOS
  Editor editor;
  QWidget* viewport = editor.view->viewport();
  viewport->setMouseTracking(true);
  editor.show();
  const QPoint pointer = viewport->mapToGlobal(viewport->rect().center());
  CanvasOverlay::sendHover(viewport, pointer);
  QVERIFY(viewport->underMouse());

  // The mouse goes to another screen, then comes back.
  QEvent leave(QEvent::Leave);
  QCoreApplication::sendEvent(editor.window.windowHandle(), &leave);
  QVERIFY(!viewport->underMouse());
  EventCounter entries(editor.view, QEvent::Enter);
  EventCounter moves(viewport, QEvent::MouseMove);
  CanvasOverlay::sendHover(viewport, pointer);
  CanvasOverlay::sendHover(viewport, pointer + QPoint(1, 1));
  QVERIFY(viewport->underMouse());
  QCOMPARE(entries.count, 1);
  QCOMPARE(moves.count, 2);
#else
  QSKIP("The moves of the mouse are only given back to the view on macOS");
#endif
}

void TestCanvasOverlay::leavesTheWidgetsAround()
{
#ifdef Q_OS_MACOS
  Editor editor;
  QWidget* viewport = editor.view->viewport();
  QWidget* button = new QWidget;
  button->setMouseTracking(true);
  button->setFixedHeight(BUTTON_HEIGHT);
  editor.window.layout()->addWidget(button);
  editor.show();

  // From a button of the same window to the view: the button does not stay highlighted.
  CanvasOverlay::sendHover(button, button->mapToGlobal(button->rect().center()));
  QVERIFY(button->underMouse());
  EventCounter departures(button, QEvent::Leave);
  CanvasOverlay::sendHover(viewport, viewport->mapToGlobal(viewport->rect().center()));
  QVERIFY(viewport->underMouse());
  QVERIFY(!button->underMouse());
  QCOMPARE(departures.count, 1);
#else
  QSKIP("The moves of the mouse are only given back to the view on macOS");
#endif
}

void TestCanvasOverlay::neverPaintsTheViewport()
{
  Editor editor;
  EventCounter paints(editor.view->viewport(), QEvent::Paint);
  editor.show();
  for (int i = 0; i < 5; i++)
  {
    editor.scene.update();
    editor.view->viewport()->update();
    editor.window.resize(WINDOW_SIZE + QSize(i, i));
    QCoreApplication::processEvents();
  }
  QCOMPARE(paints.count, 0);
}

void TestCanvasOverlay::makesNoWidgetNative()
{
  Editor editor;
  editor.show();
  QVERIFY(!editor.panel->testAttribute(Qt::WA_NativeWindow));
  QVERIFY(!editor.view->testAttribute(Qt::WA_NativeWindow));
  QCOMPARE(editor.image->parent(), editor.window.windowHandle());
}

void TestCanvasOverlay::goesWithTheView()
{
  Editor editor;
  editor.show();
  QPointer<QWidget> container = editor.overlay->container();
  delete editor.view;
  QVERIFY(!editor.overlay);
  QVERIFY(!container);
  QVERIFY(!editor.image);
}
