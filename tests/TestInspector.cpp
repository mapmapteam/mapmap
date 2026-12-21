/*
 * TestInspector.cpp
 *
 * (c) 2026 Sofian Audry
 * (c) 2026 Alexandre Quessy
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "TestInspector.h"

#include <QPlainTextEdit>
#include <QScopeGuard>
#include "LearnMode.h"

#include <memory>

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QCompleter>
#include <QAbstractItemView>
#include <QStringListModel>
#include <QPainter>
#include <QCoreApplication>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QToolButton>
#include <QSettings>
#include <QStandardPaths>
#include <QWheelEvent>
#include <QtTest>

#include "ChoiceChips.h"
#include "ColorPicker.h"
#include "Effect.h"
#include "TextGenerator.h"
#include "Generators.h"
#include "EffectInspector.h"
#include "FontControl.h"
#include "Inspector.h"
#include "Layer.h"
#include "Mesh.h"
#include "Setting.h"
#include "SettingControl.h"
#include "Source.h"

using namespace mmp;

namespace {

/// No-break space, written before most units.
const QString NBSP = QString(QChar(0x00A0));

/// Width of reference of the inspector, in pixels.
const int REFERENCE_WIDTH = 360;

/// Height given to the inspector in tests, in pixels.
const int TEST_HEIGHT = 700;

/// Number of vertices on each side of the test mesh.
const int MESH_SIZE = 4;

/// The angle of one notch of a mouse wheel, in eighths of a degree.
const int WHEEL_NOTCH = 120;

/// Distance between two neighbouring vertices of that mesh, in pixels.
const qreal MESH_SPACING = 100;

/// Returns a mesh of MESH_SIZE x MESH_SIZE vertices, MESH_SPACING apart.
MShape::ptr makeMesh()
{
  QVector<QPointF> points;
  for (int row = 0; row < MESH_SIZE; row++)
    for (int column = 0; column < MESH_SIZE; column++)
      points.append(QPointF(column * MESH_SPACING, row * MESH_SPACING));
  return MShape::ptr(new Mesh(points, MESH_SIZE, MESH_SIZE));
}

/// Lists the given sources to the layers while it exists; the list can change meanwhile.
struct SourceListing {
  explicit SourceListing(const QVector<Source::ptr>& initial)
    : sources(new QVector<Source::ptr>(initial))
  {
    std::shared_ptr<QVector<Source::ptr> > listed = sources;
    Layer::setSourceLister([listed]() { return *listed; });
    Layer::setSourceResolver([listed](uid id) {
      for (const Source::ptr& source : *listed)
        if (source->getId() == id)
          return source;
      return Source::ptr();
    });
  }

  ~SourceListing()
  {
    Layer::setSourceLister(Layer::SourceLister());
    Layer::setSourceResolver(Layer::SourceResolver());
  }

  std::shared_ptr<QVector<Source::ptr> > sources;
};

/// An opacity as Element declares it: 0..1 shown in %, modulable.
SettingInfo opacityInfo()
{
  return SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0).defaultValue(1.0)
      .unit(SettingInfo::Percent).displayScale(100.0).modulable();
}

/// Types text in a field, replacing what it shows, and presses Enter.
void typeIn(QLineEdit* field, const QString& text)
{
  field->setFocus();
  field->selectAll();
  QTest::keyClicks(field, text);
  QTest::keyClick(field, Qt::Key_Return);
}

/// Sends a mouse event to a widget, with modifiers.
void sendMouse(QWidget* widget, QEvent::Type type, const QPoint& point, Qt::MouseButtons buttons,
               Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
  QMouseEvent event(type, QPointF(point), QPointF(widget->mapToGlobal(point)),
                    type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, modifiers);
  QCoreApplication::sendEvent(widget, &event);
}

} // namespace

void TestInspector::initTestCase()
{
  // Keep the preferences of the tests away from the user's.
  QStandardPaths::setTestModeEnabled(true);
  QCoreApplication::setOrganizationName(QStringLiteral("MapMapTests"));
  QCoreApplication::setApplicationName(QStringLiteral("TestInspector"));
  _previousLocale = QLocale();
  QLocale::setDefault(QLocale(QLocale::French, QLocale::Canada));
}

void TestInspector::cleanupTestCase()
{
  QSettings().clear();
  QLocale::setDefault(_previousLocale);
}

void TestInspector::init()
{
  QSettings().clear();
}

void TestInspector::controlForEachType()
{
  SettingGroup root;
  root.addSetting(SettingInfo::number("bounded", "Bounded").bounds(0.0, 1.0));
  root.addSetting(SettingInfo::number("open", "Open"));
  root.addSetting(SettingInfo::integer("count", "Count").bounds(1, 10));
  root.addSetting(SettingInfo::boolean("on", "On"));
  root.addSetting(SettingInfo::choice("blend", "Blend", { { "normal", "Normal" }, { "add", "Add" } })
                  .defaultValue("normal"));
  root.addSetting(SettingInfo::text("label", "Label"));
  root.addSetting(SettingInfo::filePath("file", "File", "Images (*.png)"));
  root.addSetting(SettingInfo::point("spot", "Spot").bounds(0.0, 1.0));
  root.addSetting(SettingInfo::point("vertex", "Vertex").unit(SettingInfo::Pixels));
  root.addSetting(SettingInfo::range("span", "Span").bounds(0.0, 10.0));
  root.addSetting(SettingInfo::color("tint", "Tint"));
  InspectorPage page(&root, "test");

  NumberControl* bounded = qobject_cast<NumberControl*>(page.control("bounded"));
  QVERIFY(bounded);
  QVERIFY(bounded->slider());
  NumberControl* open = qobject_cast<NumberControl*>(page.control("open"));
  QVERIFY(open);
  QVERIFY(!open->slider());
  QVERIFY(qobject_cast<NumberControl*>(page.control("count")));
  QVERIFY(qobject_cast<SwitchControl*>(page.control("on")));
  QVERIFY(qobject_cast<ChoiceControl*>(page.control("blend")));
  QVERIFY(qobject_cast<TextControl*>(page.control("label")));
  QVERIFY(qobject_cast<TextControl*>(page.control("file")));
  PointControl* spot = qobject_cast<PointControl*>(page.control("spot"));
  QVERIFY(spot);
  QVERIFY(spot->pad());
  PointControl* vertex = qobject_cast<PointControl*>(page.control("vertex"));
  QVERIFY(vertex);
  QVERIFY(!vertex->pad());
  RangeControl* span = qobject_cast<RangeControl*>(page.control("span"));
  QVERIFY(span);
  QVERIFY(span->bar());
  QVERIFY(qobject_cast<ColorControl*>(page.control("tint")));
  QCOMPARE(page.controls().size(), 11);
}

void TestInspector::colorSourceRows()
{
  ColorGenerator red { QColor(Qt::red) };
  InspectorPage page(red.settings(), "source");
  // Hidden settings have no row; the id is read-only.
  QVERIFY(!page.control("name"));
  QVERIFY(!page.control("locked"));
  QVERIFY(page.control("id"));
  QVERIFY(!page.control("id")->isEnabled());
  QVERIFY(qobject_cast<NumberControl*>(page.control("opacity")));
  QVERIFY(qobject_cast<ColorControl*>(page.control("color")));
  QCOMPARE(qobject_cast<NumberControl*>(page.control("opacity"))->field()->text(),
           QString("100") + NBSP + "%");
}

void TestInspector::arrowsMoveByStepsShiftByTen()
{
  SettingGroup root;
  Setting* count = root.addSetting(SettingInfo::integer("count", "Count").bounds(0, 100).defaultValue(5));
  InspectorPage page(&root, "test");
  NumberControl* control = qobject_cast<NumberControl*>(page.control("count"));
  QVERIFY(control);
  QSignalSpy edited(&page, &InspectorPage::edited);

  QTest::keyClick(control->field(), Qt::Key_Up);
  QCOMPARE(count->value().toInt(), 6);
  QTest::keyClick(control->field(), Qt::Key_Up, Qt::ShiftModifier);
  QCOMPARE(count->value().toInt(), 16);
  QTest::keyClick(control->field(), Qt::Key_Down);
  QCOMPARE(count->value().toInt(), 15);
  QCOMPARE(control->field()->text(), QString("15"));
  QCOMPARE(edited.count(), 3);
}

void TestInspector::openBoundHasSliderRange()
{
  SettingGroup root;
  Setting* speed = root.addSetting(SettingInfo::number("rate", "Speed")
                                     .defaultValue(1.0)
                                     .sliderRange(0.0, 2.0)
                                     .unit(SettingInfo::Percent)
                                     .displayScale(100.0));
  InspectorPage page(&root, "test");
  NumberControl* control = qobject_cast<NumberControl*>(page.control("rate"));
  QVERIFY(control);
  QVERIFY(control->slider());
  QCOMPARE(control->slider()->position(), 0.5);

  emit control->slider()->moved(0.75);
  QCOMPARE(speed->value().toDouble(), 1.5);

  // Typed values go beyond the slider; the handle stays at the end.
  typeIn(control->field(), "400");
  QCOMPARE(speed->value().toDouble(), 4.0);
  QCOMPARE(control->slider()->position(), 1.0);
  typeIn(control->field(), "-50");
  QCOMPARE(speed->value().toDouble(), -0.5);
  QCOMPARE(control->slider()->position(), 0.0);

  // Without bounds nor slider range: a field alone.
  Setting* free = root.addSetting(SettingInfo::number("free", "Free"));
  Q_UNUSED(free);
  InspectorPage otherPage(&root, "test");
  NumberControl* freeControl = qobject_cast<NumberControl*>(otherPage.control("free"));
  QVERIFY(freeControl);
  QVERIFY(!freeControl->slider());
}

void TestInspector::controlsUseMapMapColors()
{
  Inspector inspector;
  SettingGroup root;
  root.addSetting(opacityInfo());
  InspectorPage* page = inspector.addPage("Test", &root, "test");
  NumberControl* control = qobject_cast<NumberControl*>(page->control("opacity"));
  QVERIFY(control);
  // The white of MapMap's style sheet, not the highlight colour of the system.
  QCOMPARE(control->slider()->palette().color(QPalette::Highlight), QColor(0xf6, 0xf5, 0xf5));
  QCOMPARE(control->field()->palette().color(QPalette::Base), QColor(0x27, 0x2a, 0x36));
}

void TestInspector::buttonsOfThePanelAreDarkAtRest()
{
  // With MapMap's style sheet, a button of the panel, the − and + of a counter and the … of a
  // file have the dark background of the buttons of MapMap at rest, not only under the mouse:
  // a style that draws them light, as macOS does, would leave their white text unreadable.
  QFile file(QStringLiteral(MAPMAP_SOURCE_DIR "/resources/qss/mapmap.qss"));
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QString styleSheet = qApp->styleSheet();
  qApp->setStyleSheet(QString::fromUtf8(file.readAll()));
  auto restore = qScopeGuard([&styleSheet]() { qApp->setStyleSheet(styleSheet); });

  SettingGroup root;
  root.addSetting(SettingInfo::boolean("go", "Go").momentary());
  // Two numbers on one row are counters.
  root.addSetting(SettingInfo::integer("count", "Count").bounds(1, 10).defaultValue(5).displayRow("both"));
  root.addSetting(SettingInfo::integer("other", "Other").bounds(1, 10).defaultValue(5).displayRow("both"));
  root.addSetting(SettingInfo::filePath("file", "File", "*"));
  InspectorPage page(&root, "test");
  page.resize(page.sizeHint());
  QVERIFY(qobject_cast<CounterControl*>(page.control("count")));
  QList<QToolButton*> buttons = page.control("count")->findChildren<QToolButton*>();
  QCOMPARE(buttons.size(), 2);
  ButtonControl* go = qobject_cast<ButtonControl*>(page.control("go"));
  QVERIFY(go);
  buttons << go->button();
  QToolButton* browse = page.control("file")->findChild<QToolButton*>();
  QVERIFY(browse);
  buttons << browse;
  const QColor dark(0x32, 0x35, 0x41);
  for (QToolButton* button : buttons)
  {
    const QImage image = button->grab().toImage();
    // A corner of the inside, away from the text and the border.
    const QColor inside = image.pixelColor(image.width() / 6, image.height() / 4);
    QVERIFY2(qAbs(inside.red() - dark.red()) <= 2 && qAbs(inside.green() - dark.green()) <= 2 &&
               qAbs(inside.blue() - dark.blue()) <= 2,
             qPrintable(QString("%1 is %2 at rest").arg(button->text(), inside.name())));
  }
}

void TestInspector::typedCommaIsAccepted()
{
  SettingGroup root;
  Setting* opacity = root.addSetting(opacityInfo());
  InspectorPage page(&root, "test");
  NumberControl* control = qobject_cast<NumberControl*>(page.control("opacity"));
  QVERIFY(control);

  typeIn(control->field(), "33,5");
  QCOMPARE(opacity->value().toDouble(), 0.335);
  // Shown at the precision of the panel.
  QCOMPARE(control->field()->text(), QString("34") + NBSP + "%");
  QVERIFY(qAbs(control->slider()->position() - 0.335) < 1e-9);
}

void TestInspector::refusedTextShowsValueAgain()
{
  SettingGroup root;
  Setting* opacity = root.addSetting(opacityInfo());
  opacity->setValue(0.5);
  InspectorPage page(&root, "test");
  NumberControl* control = qobject_cast<NumberControl*>(page.control("opacity"));

  typeIn(control->field(), "beaucoup");
  QCOMPARE(opacity->value().toDouble(), 0.5);
  QCOMPARE(control->field()->text(), QString("50") + NBSP + "%");

  // Above the maximum: kept at the maximum.
  typeIn(control->field(), "250");
  QCOMPARE(opacity->value().toDouble(), 1.0);
}

void TestInspector::labelDragAdjustsShiftIsFine()
{
  SettingGroup root;
  Setting* count = root.addSetting(SettingInfo::integer("count", "Count").bounds(0, 100).defaultValue(50));
  InspectorPage page(&root, "test");
  InspectorRow* row = page.row("count");
  QVERIFY(row);
  InspectorRowLabel* label = row->label();

  sendMouse(label, QEvent::MouseButtonPress, QPoint(5, 5), Qt::LeftButton);
  sendMouse(label, QEvent::MouseMove, QPoint(15, 5), Qt::LeftButton);
  QCOMPARE(count->value().toInt(), 60);
  // Shift: a tenth of a step per pixel.
  sendMouse(label, QEvent::MouseMove, QPoint(25, 5), Qt::LeftButton, Qt::ShiftModifier);
  QCOMPARE(count->value().toInt(), 61);
  sendMouse(label, QEvent::MouseMove, QPoint(5, 5), Qt::LeftButton);
  QCOMPARE(count->value().toInt(), 41);
  sendMouse(label, QEvent::MouseButtonRelease, QPoint(5, 5), Qt::NoButton);
}

void TestInspector::doubleClickResets()
{
  SettingGroup root;
  Setting* amount = root.addSetting(SettingInfo::number("amount", "Amount").bounds(0.0, 1.0).defaultValue(0.25));
  amount->setValue(0.8);
  InspectorPage page(&root, "test");
  QSignalSpy edited(&page, &InspectorPage::edited);

  QTest::mouseDClick(page.row("amount"), Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
  QCOMPARE(amount->value().toDouble(), 0.25);
  QCOMPARE(edited.count(), 1);
}

void TestInspector::readOnlyRowIsDisabled()
{
  SettingGroup root;
  Setting* fixed = root.addSetting(SettingInfo::number("fixed", "Fixed").readOnly());
  Setting* other = root.addSetting(SettingInfo::number("other", "Other"));
  InspectorPage page(&root, "test");
  QVERIFY(!page.control("fixed")->isEnabled());
  QVERIFY(page.control("other")->isEnabled());

  // A setting made unavailable by its owner is greyed out when the page shows it again.
  other->setAvailable(false);
  page.refresh("other");
  QVERIFY(!page.control("other")->isEnabled());
  Q_UNUSED(fixed);
}

void TestInspector::lockedRowIsGreyedWithItsReason()
{
  // A setting that changes a shape is greyed, with the reason in its tooltip, while the
  // function of the main window says it is locked; the other settings stay as they are.
  SettingGroup root;
  root.addSetting(SettingInfo::number("width", "Width").geometry().description("The width."));
  root.addSetting(SettingInfo::number("opacity", "Opacity"));
  InspectorPage page(&root, "test");
  QVERIFY(page.control("width")->isEnabled());

  bool locked = true;
  Inspector::setLockReason([&locked](const Setting* setting) {
    return locked && setting->info().isGeometry() ? QString("Locked in performance mode") : QString();
  });
  const auto reset = qScopeGuard([] { Inspector::setLockReason(nullptr); });
  Inspector::refreshEditable();
  QVERIFY(!page.control("width")->isEnabled());
  QVERIFY(page.control("opacity")->isEnabled());
  QCOMPARE(page.row("width")->toolTip(), QString("The width.\nLocked in performance mode"));

  locked = false;
  Inspector::refreshEditable();
  QVERIFY(page.control("width")->isEnabled());
  QCOMPARE(page.row("width")->toolTip(), QString("The width."));
}

void TestInspector::switchToggles()
{
  SettingGroup root;
  Setting* on = root.addSetting(SettingInfo::boolean("on", "On"));
  InspectorPage page(&root, "test");
  SwitchControl* control = qobject_cast<SwitchControl*>(page.control("on"));
  control->resize(control->sizeHint());

  QTest::mouseClick(control, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
  QVERIFY(on->value().toBool());
  QVERIFY(control->isOn());
  QTest::keyClick(control, Qt::Key_Space);
  QVERIFY(!on->value().toBool());
}

namespace {

/// Width of a panel where short choices fit on one line, in pixels.
const int WIDE_CONTROL = 330;

/// Height given to a control shown on its own, in pixels.
const int CONTROL_HEIGHT = 80;

/// Shows a control on its own at that width, so that it chooses between chips and a menu.
void showAtWidth(QWidget* control, int width)
{
  control->resize(width, CONTROL_HEIGHT);
  control->show();
  QVERIFY(QTest::qWaitForWindowExposed(control));
}

/// Resizes a widget shown on its own, and lets the switch between chips and menu happen.
void resizeAndSettle(QWidget* widget, int width)
{
  widget->resize(width, widget->height());
  QCoreApplication::processEvents();
}

}

void TestInspector::shortChoiceShowsChips()
{
  SettingGroup root;
  Setting* blend = root.addSetting(SettingInfo::choice("blend", "Blend", { { "normal", "Normal" }, { "add", "Add" } })
                                   .defaultValue("normal"));
  ChoiceControl control(&root, "blend");
  showAtWidth(&control, WIDE_CONTROL);
  QVERIFY(control.showsChips());
  ChoiceChips* chips = control.chips();
  QCOMPARE(chips->currentIndex(), 0);
  QTest::mouseClick(chips, Qt::LeftButton, Qt::NoModifier, chips->chipRect(1).center());
  QCOMPARE(blend->value().toString(), QString("add"));
  QCOMPARE(chips->currentIndex(), 1);

  // Changed from elsewhere (OSC, MIDI, undo): the current chip follows once the page
  // refreshes its controls.
  QVERIFY(blend->setValue("normal"));
  control.refresh();
  QCOMPARE(chips->currentIndex(), 0);
}

void TestInspector::choiceTurnsToMenuPastThreeLines()
{
  const int optionCount = 12;
  QList<SettingOption> options;
  for (int index = 1; index <= optionCount; index++)
    options << SettingOption{ QString::number(index), QString("Option %1").arg(index) };
  SettingGroup root;
  root.addSetting(SettingInfo::choice("many", "Many", options).defaultValue("1"));
  ChoiceControl control(&root, "many");
  ChoiceChips* chips = control.chips();
  QVERIFY(chips);

  // The widest control where the chips would need a fourth line.
  const int oneLine = chips->sizeHint().width();
  int narrow = oneLine;
  while (narrow > 0 && chips->lineCount(narrow) <= ChoiceControl::MAX_CHIP_LINES)
    narrow--;
  QVERIFY(narrow > 0);
  const int scrollBar = control.style()->pixelMetric(QStyle::PM_ScrollBarExtent);

  showAtWidth(&control, oneLine);
  QVERIFY(control.showsChips());
  resizeAndSettle(&control, narrow + 1);
  QVERIFY(control.showsChips());
  resizeAndSettle(&control, narrow);
  QVERIFY(!control.showsChips());
  QVERIFY(control.menu()->isVisible());

  // Back to chips only with room for a scroll bar more: when the chips are taller than the
  // menu, a scroll bar may appear and take that width back.
  resizeAndSettle(&control, narrow + scrollBar);
  QVERIFY(!control.showsChips());
  resizeAndSettle(&control, narrow + 1 + scrollBar);
  QVERIFY(control.showsChips());
  QVERIFY(!control.menu()->isVisible());
}

void TestInspector::changingOptionsStayAMenu()
{
  // Options given by a function may change while MapMap runs: always a menu.
  SettingGroup root;
  root.addSetting(SettingInfo::choice("live", "Live", { { "a", "A" } })
                  .optionsProvider([]() { return QList<SettingOption>{ { "a", "A" }, { "b", "B" } }; })
                  .defaultValue("a"));
  ChoiceControl control(&root, "live");
  showAtWidth(&control, WIDE_CONTROL);
  QVERIFY(!control.chips());
  QVERIFY(!control.showsChips());
  QCOMPARE(control.menu()->count(), 2);
}

void TestInspector::missingValueShowsTheMenu()
{
  SettingGroup root;
  Setting* blend = root.addSetting(SettingInfo::choice("blend", "Blend", { { "normal", "Normal" }, { "add", "Add" } })
                                   .defaultValue("normal"));
  ChoiceControl control(&root, "blend");
  showAtWidth(&control, WIDE_CONTROL);
  QVERIFY(control.showsChips());

  // A value that is not an option: the menu shows it.
  QVERIFY(blend->setValue("gone"));
  control.refresh();
  QVERIFY(!control.showsChips());
  QVERIFY(control.menu()->currentText().contains("gone"));

  emit control.menu()->activated(1);
  QCOMPARE(blend->value().toString(), QString("add"));
  QVERIFY(control.showsChips());
  QCOMPARE(control.chips()->currentIndex(), 1);
}

void TestInspector::optionDescriptionsAreTooltips()
{
  const QString darker = "Makes the image darker.";
  SettingGroup root;
  Setting* blend = root.addSetting(SettingInfo::choice("blend", "Blend",
                                                       { { "normal", "Normal" }, { "multiply", "Multiply", darker } })
                                   .defaultValue("normal"));
  ChoiceControl control(&root, "blend");
  showAtWidth(&control, WIDE_CONTROL);
  QVERIFY(control.showsChips());

  // A chip whose label fits shows only the description; one without a description shows nothing.
  ChoiceChips* chips = control.chips();
  QCOMPARE(chips->toolTipOf(1), darker);
  QVERIFY(chips->toolTipOf(0).isEmpty());
  QVERIFY(chips->toolTipOf(2).isEmpty());

  // The same sentence on the line of the menu.
  QVERIFY(blend->setValue("gone"));
  control.refresh();
  QCOMPARE(control.menu()->itemData(1, Qt::ToolTipRole).toString(), darker);
  QVERIFY(!control.menu()->itemData(0, Qt::ToolTipRole).isValid());
}

namespace {

/// Width of a control too narrow for twelve chips on three lines.
const int NARROW_CONTROL = 60;

/// A choice of twelve options, "1" to "12", at "1"; previewing while browsing or not.
Setting* addManyOptions(SettingGroup& root, bool previews)
{
  QList<SettingOption> options;
  for (int index = 1; index <= 12; index++)
    options << SettingOption{ QString::number(index), QString("Option %1").arg(index) };
  SettingInfo info = SettingInfo::choice("many", "Many", options).defaultValue("1");
  if (previews)
    info.previewWhileBrowsing();
  return root.addSetting(info);
}

}

void TestInspector::menuPreviewsEachLine()
{
  SettingGroup root;
  Setting* many = addManyOptions(root, true);
  ChoiceControl control(&root, "many");
  showAtWidth(&control, NARROW_CONTROL);
  QVERIFY(!control.showsChips());
  QComboBox* menu = control.menu();

  // Each line reached is written at once; closing without a choice puts back the first value.
  menu->showPopup();
  emit menu->highlighted(2);
  QCOMPARE(many->value().toString(), QString("3"));
  emit menu->highlighted(5);
  QCOMPARE(many->value().toString(), QString("6"));
  menu->hidePopup();
  QCoreApplication::processEvents();
  QCOMPARE(many->value().toString(), QString("1"));
  QCOMPARE(menu->currentIndex(), 0);

  // A line chosen stays.
  menu->showPopup();
  emit menu->highlighted(3);
  menu->hidePopup();
  emit menu->activated(3);
  QCoreApplication::processEvents();
  QCOMPARE(many->value().toString(), QString("4"));
  QCOMPARE(menu->currentIndex(), 3);
}

void TestInspector::chipsGoBackOnEscape()
{
  SettingGroup root;
  Setting* blend = root.addSetting(SettingInfo::choice("blend", "Blend",
                                                       { { "normal", "Normal" }, { "add", "Add" }, { "screen", "Screen" } })
                                   .defaultValue("normal").previewWhileBrowsing());
  ChoiceControl control(&root, "blend");
  showAtWidth(&control, WIDE_CONTROL);
  QVERIFY(control.showsChips());
  ChoiceChips* chips = control.chips();

  // The arrows write at once; Escape puts back the value the chips had when they took the focus.
  QFocusEvent focusIn(QEvent::FocusIn);
  QCoreApplication::sendEvent(chips, &focusIn);
  QTest::keyClick(chips, Qt::Key_Right);
  QTest::keyClick(chips, Qt::Key_Right);
  QCOMPARE(blend->value().toString(), QString("screen"));
  QTest::keyClick(chips, Qt::Key_Escape);
  QCOMPARE(blend->value().toString(), QString("normal"));
  QCOMPARE(chips->currentIndex(), 0);
}

void TestInspector::menuWithoutPreviewWaitsForAChoice()
{
  // A choice that does not preview, such as the source of a layer, changes only when a line is chosen.
  SettingGroup root;
  Setting* many = addManyOptions(root, false);
  ChoiceControl control(&root, "many");
  showAtWidth(&control, NARROW_CONTROL);
  QComboBox* menu = control.menu();
  menu->showPopup();
  emit menu->highlighted(2);
  QCOMPARE(many->value().toString(), QString("1"));
  menu->hidePopup();
  QCoreApplication::processEvents();
  QCOMPARE(many->value().toString(), QString("1"));
}

void TestInspector::chipsKeepTheInspectorColors()
{
  // With the style sheet of the application, a widget given its style before its colours
  // gets the colours of Qt back when its page goes into a tab.
  const QString styleSheet = qApp->styleSheet();
  qApp->setStyleSheet("QLabel { color: #f6f5f5; }");
  SettingGroup root;
  root.addSetting(SettingInfo::choice("blend", "Blend", { { "normal", "Normal" }, { "add", "Add" } })
                  .defaultValue("normal"));
  Inspector inspector;
  inspector.addPage("Media", &root, "test");
  ChoiceControl* control = inspector.findChild<ChoiceControl*>();
  QVERIFY(control && control->chips());
  QCOMPARE(control->chips()->palette().color(QPalette::Base), control->palette().color(QPalette::Base));
  QCOMPARE(control->chips()->palette().color(QPalette::Highlight), control->palette().color(QPalette::Highlight));
  qApp->setStyleSheet(styleSheet);
}

void TestInspector::sharedRowFollowsTheSwitchToMenu()
{
  // Presets next to a counter, as the resolution of a generator, with a row below: when the
  // chips give way to the menu in one resize, the counter stays inside its shorter row.
  const int maxSide = 4096;
  const int pageHeight = 300;
  const int settle = 300;
  SettingGroup root;
  root.describeDisplayRow("size", "Resolution");
  root.addSetting(SettingInfo::choice("preset", "Preset",
                                      { { "256", "256 × 256" }, { "512", "512 × 512" }, { "1024", "1024 × 1024" },
                                        { "2048", "2048 × 2048" }, { "4096", "4096 × 4096" }, { "c", "Custom" } })
                  .defaultValue("512").displayRow("size"));
  root.addSetting(SettingInfo::integer("side", "Side").bounds(1, maxSide).defaultValue(512).displayRow("size"));
  root.addSetting(SettingInfo::number("after", "After").bounds(0.0, 1.0));
  InspectorPage page(&root, "test");
  ChoiceControl* control = qobject_cast<ChoiceControl*>(page.control("preset"));
  QWidget* counter = page.control("side");

  // The narrowest page that still shows chips, found from a wide page step by step.
  int width = 900;
  page.resize(width, pageHeight);
  page.show();
  QVERIFY(QTest::qWaitForWindowExposed(&page));
  QVERIFY(control->showsChips());
  while (width > 0 && control->showsChips()) {
    page.resize(--width, pageHeight);
    QCoreApplication::processEvents();
  }
  QVERIFY(width > 0);

  // Back to chips, a little wider; then one jump past the threshold.
  const int room = 30;
  const int jump = 40;
  page.resize(width + 1 + control->style()->pixelMetric(QStyle::PM_ScrollBarExtent) + room, pageHeight);
  QTest::qWait(settle);
  QVERIFY(control->showsChips());
  page.resize(width - jump, pageHeight);
  QTest::qWait(settle);
  QVERIFY(!control->showsChips());
  QVERIFY(page.row("side")->rect().contains(counter->geometry()));
}

void TestInspector::focusFollowsTheSwitchToMenu()
{
  // The focus does not go to the control of another row when the chips give way to the menu:
  // an arrow key would then change another setting.
  SettingGroup root;
  Setting* blend = root.addSetting(SettingInfo::choice("blend", "Blend", { { "normal", "Normal" }, { "add", "Add" } })
                                   .defaultValue("normal"));
  ChoiceControl control(&root, "blend");
  showAtWidth(&control, WIDE_CONTROL);
  control.activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(&control));
  control.chips()->setFocus();
  QVERIFY(control.chips()->hasFocus());
  QVERIFY(blend->setValue("gone"));
  control.refresh();
  QVERIFY(control.menu()->hasFocus());
  QVERIFY(blend->setValue("add"));
  control.refresh();
  QVERIFY(control.chips()->hasFocus());
}

void TestInspector::chipsGrowWithTheirFont()
{
  const int largeFont = 30;
  ChoiceChips chips;
  chips.setLabels({ "Luminance" });
  QFont font = chips.font();
  font.setPixelSize(largeFont);
  chips.setFont(font);
  QVERIFY(chips.chipRect(0).height() > chips.fontMetrics().height());
  QCOMPARE(chips.heightForWidth(chips.sizeHint().width()), chips.chipRect(0).height());
}

void TestInspector::chipTextFitsWithoutEllipsis()
{
  // A chip is as wide as its text: the text is never cut short when the row has room.
  ChoiceChips chips;
  chips.setLabels({ "Luminance", "Maximum", "Average" });
  chips.resize(chips.sizeHint());
  for (int index = 0; index < chips.labels().size(); index++)
    QVERIFY(!chips.isCutShort(index));
}

void TestInspector::chipsWrapOntoLines()
{
  ChoiceChips chips;
  chips.setLabels({ "Luminance", "Maximum", "Average" });
  const int oneLine = chips.sizeHint().width();
  QCOMPARE(chips.lineCount(oneLine), 1);
  const int narrower = oneLine - 1;
  const int lines = chips.lineCount(narrower);
  QVERIFY(lines >= 2);
  const int chipHeight = chips.chipRect(0).height();
  QCOMPARE(chips.heightForWidth(narrower), lines * (chipHeight + ChoiceChips::CHIP_GAP) - ChoiceChips::CHIP_GAP);
  // The chips never make the panel wider: past three lines, a menu takes their place.
  QVERIFY(chips.minimumSizeHint().width() <= chipHeight);
}

void TestInspector::chipTooLongIsCutShort()
{
  const int width = 100;
  ChoiceChips chips;
  chips.setLabels({ "An option with a very long name, longer than any panel" });
  chips.resize(width, chips.heightForWidth(width));
  QVERIFY(chips.chipRect(0).width() <= width);
  QCOMPARE(chips.lineCount(width), 1);
}

void TestInspector::chipsChooseByClickAndKeys()
{
  ChoiceChips chips;
  chips.setLabels({ "A", "B", "C" });
  chips.setCurrentIndex(0);
  chips.resize(chips.sizeHint());
  QSignalSpy spy(&chips, &ChoiceChips::chosen);
  QTest::mouseClick(&chips, Qt::LeftButton, Qt::NoModifier, chips.chipRect(2).center());
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.takeFirst().at(0).toInt(), 2);

  // The arrows move to the option next to the current one, without going round.
  chips.setCurrentIndex(2);
  QTest::keyClick(&chips, Qt::Key_Right);
  QCOMPARE(spy.count(), 0);
  QTest::keyClick(&chips, Qt::Key_Left);
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.takeFirst().at(0).toInt(), 1);
  QTest::keyClick(&chips, Qt::Key_Home);
  QCOMPARE(spy.count(), 1);
  QCOMPARE(spy.takeFirst().at(0).toInt(), 0);

  // Clicking the current chip writes nothing.
  chips.setCurrentIndex(0);
  QTest::mouseClick(&chips, Qt::LeftButton, Qt::NoModifier, chips.chipRect(0).center());
  QCOMPARE(spy.count(), 0);
}

void TestInspector::menuIgnoresWheel()
{
  SettingGroup root;
  Setting* shape = root.addSetting(SettingInfo::choice("shape", "Shape",
                                                       { { "a", "Circle" }, { "b", "Square" }, { "c", "Diamond" },
                                                         { "d", "Triangle" }, { "e", "Star" } }).defaultValue("a"));
  InspectorPage page(&root, "test");
  QComboBox* menu = qobject_cast<ChoiceControl*>(page.control("shape"))->menu();

  // A wheel turned over the menu, as when scrolling the panel, leaves the value as it is
  // and lets the panel scroll.
  const QPointF centre(menu->width() / 2.0, menu->height() / 2.0);
  QWheelEvent wheel(centre, menu->mapToGlobal(centre), QPoint(), QPoint(0, -WHEEL_NOTCH),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
  QApplication::sendEvent(menu, &wheel);
  QVERIFY(!wheel.isAccepted());
  QCOMPARE(menu->currentIndex(), 0);
  QCOMPARE(shape->value().toString(), QString("a"));
}

void TestInspector::menuIsNoWiderThanItsRow()
{
  // The longest option of a menu does not set the least width of the panel: fonts differ
  // between systems, and a menu next to a counter would make the panel scroll sideways.
  SettingGroup root;
  root.addSetting(SettingInfo::choice("short", "Short",
                                      { { "a", "A" }, { "b", "B" }, { "c", "C" }, { "d", "D" }, { "e", "E" } })
                  .defaultValue("a"));
  root.addSetting(SettingInfo::choice("long", "Long",
                                      { { "a", "A" }, { "b", "B" }, { "c", "C" }, { "d", "D" },
                                        { "e", "An option with a very long name, longer than any panel" } })
                  .defaultValue("a"));
  InspectorPage page(&root, "test");
  QComboBox* shortMenu = qobject_cast<ChoiceControl*>(page.control("short"))->menu();
  QComboBox* longMenu = qobject_cast<ChoiceControl*>(page.control("long"))->menu();
  QVERIFY(shortMenu && longMenu);
  QCOMPARE(longMenu->minimumSizeHint().width(), shortMenu->minimumSizeHint().width());
}

void TestInspector::sharedRowTakesItsDescribedLabel()
{
  // A row shared by a menu of presets and a counter, named as a whole; another row, not
  // named, joins the labels of its settings.
  const int maxSide = 10;
  SettingGroup root;
  root.describeDisplayRow("size", "Resolution");
  root.addSetting(SettingInfo::choice("preset", "Preset", { { "a", "Small" }, { "b", "Large" } })
                  .defaultValue("a").displayRow("size"));
  root.addSetting(SettingInfo::integer("side", "Side").bounds(1, maxSide).defaultValue(1).displayRow("size"));
  root.addSetting(SettingInfo::integer("w", "Width").bounds(1, maxSide).defaultValue(1).displayRow("dimensions"));
  root.addSetting(SettingInfo::integer("h", "Height").bounds(1, maxSide).defaultValue(1).displayRow("dimensions"));
  InspectorPage page(&root, "test");

  QCOMPARE(page.row("preset"), page.row("side"));
  QCOMPARE(page.row("preset")->label()->text(), QString("Resolution"));
  QVERIFY(qobject_cast<CounterControl*>(page.control("side")));
  QCOMPARE(page.row("w")->label()->text(), QString("Width × Height"));
}

void TestInspector::currentPageCanBeChosen()
{
  SettingGroup root;
  root.addSetting(opacityInfo());
  Inspector inspector;
  InspectorPage* first = inspector.addPage("Surface", &root, "test");
  InspectorPage* second = inspector.addPage("Media", &root, "test");
  QCOMPARE(inspector.currentPage(), first);
  inspector.setCurrentPage(second);
  QCOMPARE(inspector.currentPage(), second);
  QCOMPARE(inspector.tabBar()->currentIndex(), 1);
}

void TestInspector::choiceKeepsMissingId()
{
  SettingGroup root;
  Setting* blend = root.addSetting(SettingInfo::choice("blend", "Blend", { { "normal", "Normal" }, { "add", "Add" } }));
  QVERIFY(blend->setValue("gone"));
  InspectorPage page(&root, "test");
  ChoiceControl* control = qobject_cast<ChoiceControl*>(page.control("blend"));
  QVERIFY(!control->showsChips());
  QCOMPARE(control->menu()->count(), 3);
  QCOMPARE(control->menu()->currentIndex(), 2);
  QVERIFY(control->menu()->currentText().contains("gone"));

  // Choosing a real entry writes its id; the missing entry then goes away.
  emit control->menu()->activated(1);
  QCOMPARE(blend->value().toString(), QString("add"));
  QCOMPARE(control->menu()->count(), 2);
}

void TestInspector::referenceMenuFollowsSources()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  red->setName("red");
  SourceListing listing({ red });
  TextureLayer layer(red, makeMesh(), makeMesh());
  InspectorPage page(layer.settings(), "layer");
  ChoiceControl* source = qobject_cast<ChoiceControl*>(page.control("source_id"));
  QVERIFY(source);
  QCOMPARE(source->menu()->count(), 1);
  QCOMPARE(source->menu()->currentText(), QString("red"));

  Source::ptr blue(new ColorGenerator(QColor(Qt::blue)));
  blue->setName("blue");
  listing.sources->append(blue);
  source->refresh();
  QCOMPARE(source->menu()->count(), 2);
  emit source->menu()->activated(1);
  QCOMPARE(layer.getSource(), blue);
}

void TestInspector::rangeBoundsDoNotCross()
{
  SettingGroup root;
  Setting* span = root.addSetting(SettingInfo::range("span", "Span").bounds(0.0, 10.0).step(1));
  span->setValue(QPointF(2, 5));
  InspectorPage page(&root, "test");
  RangeControl* control = qobject_cast<RangeControl*>(page.control("span"));

  typeIn(control->field(0), "8");
  QCOMPARE(span->value().toPointF(), QPointF(5, 5));
  typeIn(control->field(1), "1");
  QCOMPARE(span->value().toPointF(), QPointF(5, 5));
  typeIn(control->field(1), "9");
  QCOMPARE(span->value().toPointF(), QPointF(5, 9));
}

void TestInspector::pointFieldsWriteCoordinates()
{
  SettingGroup root;
  Setting* vertex = root.addSetting(SettingInfo::point("vertex", "Vertex").unit(SettingInfo::Pixels));
  vertex->setValue(QPointF(10, 20));
  InspectorPage page(&root, "test");
  PointControl* control = qobject_cast<PointControl*>(page.control("vertex"));

  QCOMPARE(control->field(0)->text(), QString("10"));
  typeIn(control->field(0), "120");
  QCOMPARE(vertex->value().toPointF(), QPointF(120, 20));
  QTest::keyClick(control->field(1), Qt::Key_Up);
  QCOMPARE(vertex->value().toPointF(), QPointF(120, 21));
}

void TestInspector::externalValueDoesNotRebuild()
{
  SettingGroup root;
  Setting* opacity = root.addSetting(opacityInfo());
  InspectorPage page(&root, "test");
  const int builds = page.buildCount();
  NumberControl* control = qobject_cast<NumberControl*>(page.control("opacity"));

  opacity->setValue(0.5);
  page.refresh("opacity");
  QCOMPARE(control->field()->text(), QString("50") + NBSP + "%");
  // A burst of values: the last one is shown after the interval, without making rows again.
  opacity->setValue(0.6);
  page.refresh("opacity");
  opacity->setValue(0.7);
  page.refresh("opacity");
  QTRY_COMPARE(control->field()->text(), QString("70") + NBSP + "%");
  QCOMPARE(page.buildCount(), builds);
  QCOMPARE(page.control("opacity"), control);
}

void TestInspector::structureChangeRebuildsLater()
{
  SettingGroup root;
  root.addSetting(SettingInfo::number("first", "First"));
  InspectorPage page(&root, "test");
  const int builds = page.buildCount();

  root.addSetting(SettingInfo::number("second", "Second"));
  page.rebuild();
  page.rebuild();
  QCOMPARE(page.buildCount(), builds);
  QTRY_COMPARE(page.buildCount(), builds + 1);
  QVERIFY(page.control("second"));
}

void TestInspector::foldedGroupStaysFolded()
{
  SettingGroup root;
  root.describeDisplayGroup("more", "More", 1, false);
  root.addSetting(SettingInfo::number("extra", "Extra").displayGroup("more"));
  InspectorPage page(&root, "test");
  QCOMPARE(page.groups().size(), 1);
  QVERIFY(!page.groups().first()->isFolded());

  page.groups().first()->setFolded(true);
  page.rebuild();
  QTRY_VERIFY(page.groups().size() == 1 && page.groups().first()->isFolded());

  // Kept in the preferences, for the next launch.
  InspectorPage again(&root, "test");
  QVERIFY(again.groups().first()->isFolded());
}

void TestInspector::layerGroupsAndSharedRow()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  SourceListing listing({ red });
  TextureLayer layer(red, makeMesh(), makeMesh());
  InspectorPage page(layer.settings(), "layer");
  page.setGroupLabel("output", "Output shape");
  QTRY_VERIFY(!page.groups().isEmpty());

  // The columns and rows of the mesh share one row, with a counter each.
  QVERIFY(qobject_cast<CounterControl*>(page.control("output/n_columns")));
  QVERIFY(qobject_cast<CounterControl*>(page.control("output/n_rows")));
  QCOMPARE(page.row("output/n_columns"), page.row("output/n_rows"));
  // Only the four corners of the mesh have a row.
  QVERIFY(page.control("output/vertices/0"));
  QVERIFY(page.control("output/vertices/15"));
  QVERIFY(!page.control("output/vertices/5"));

  CounterControl* columns = qobject_cast<CounterControl*>(page.control("output/n_columns"));
  QTest::keyClick(columns->field(), Qt::Key_Down);
  QCOMPARE(static_cast<Mesh*>(layer.getShape().data())->nColumns(), MESH_SIZE - 1);
}

void TestInspector::liveValueShowsMark()
{
  SettingGroup root;
  root.addSetting(opacityInfo());
  InspectorPage page(&root, "test");
  NumberControl* control = qobject_cast<NumberControl*>(page.control("opacity"));
  QVERIFY(control->slider()->livePosition() < 0);

  // A modulation that keeps the rendered opacity at 20 %.
  page.setLiveValueReader([](const Setting* setting) {
    return setting->path() == "opacity" ? QVariant(0.2) : setting->effectiveValue();
  });
  QTRY_VERIFY(qAbs(control->slider()->livePosition() - 0.2) < 1e-9);
  // The handle still shows the base value.
  QCOMPARE(control->slider()->position(), 1.0);
}

void TestInspector::colorCodeIsWrittenAndRemembered()
{
  SettingGroup root;
  Setting* tint = root.addSetting(SettingInfo::color("tint", "Tint").defaultValue(QColor(0, 0, 255, 128)));
  InspectorPage page(&root, "test");
  ColorControl* control = qobject_cast<ColorControl*>(page.control("tint"));

  typeIn(control->field(), "#ff0000");
  const QColor written = tint->value().value<QColor>();
  QCOMPARE(written.rgb(), QColor(Qt::red).rgb());
  // The code has no alpha: the setting keeps its own.
  QCOMPARE(written.alpha(), 128);
  QVERIFY(!ColorPicker::recentColors().isEmpty());
  QCOMPARE(ColorPicker::recentColors().first(), written);

  control->setPickerShown(true);
  QVERIFY(control->picker());
  QVERIFY(control->picker()->isVisibleTo(control));
  QCOMPARE(control->picker()->color().rgb(), written.rgb());
}

void TestInspector::colorOpacityIsEditableWhereAllowed()
{
  SettingGroup root;
  Setting* fixed = root.addSetting(SettingInfo::color("fixed", "Fixed").defaultValue(QColor(0, 0, 255, 128)));
  Setting* free = root.addSetting(SettingInfo::color("free", "Free").defaultValue(QColor(Qt::white))
                                  .editableAlpha());
  InspectorPage page(&root, "test");
  ColorControl* fixedControl = qobject_cast<ColorControl*>(page.control("fixed"));
  ColorControl* freeControl = qobject_cast<ColorControl*>(page.control("free"));

  // A code of eight digits gives the opacity only where it may change.
  typeIn(fixedControl->field(), "#40ff0000");
  QCOMPARE(fixed->value().value<QColor>(), QColor(255, 0, 0, 128));
  typeIn(freeControl->field(), "#40ff0000");
  QCOMPARE(free->value().value<QColor>(), QColor(255, 0, 0, 0x40));
  QCOMPARE(freeControl->field()->text(), QString("#40FF0000"));
  // Six digits keep it.
  typeIn(freeControl->field(), "#00ff00");
  QCOMPARE(free->value().value<QColor>(), QColor(0, 255, 0, 0x40));

  // The bar of opacity shows only where it may change.
  fixedControl->setPickerShown(true);
  freeControl->setPickerShown(true);
  QVERIFY(!fixedControl->picker()->isAlphaShown());
  QVERIFY(freeControl->picker()->isAlphaShown());

  // An opaque colour has six digits, a transparent one eight, as in project files.
  QCOMPARE(ColorPicker::codeOf(QColor(255, 136, 0)), QString("#FF8800"));
  QCOMPARE(ColorPicker::codeOf(QColor(255, 136, 0, 128)), QString("#80FF8800"));
  QVERIFY(!ColorPicker::colorOfCode("not a colour", QColor(Qt::red), true).isValid());
}

void TestInspector::pickerKeepsHueOfGrey()
{
  ColorPicker picker;
  picker.setColor(QColor::fromHsvF(0.6f, 1.0f, 1.0f));
  QVERIFY(qAbs(picker.hue() - 0.6) < 0.01);
  picker.setColor(QColor(128, 128, 128));
  QVERIFY(qAbs(picker.hue() - 0.6) < 0.01);
  QCOMPARE(picker.color().hsvSaturation(), 0);
  picker.setColor(QColor(Qt::black));
  QVERIFY(qAbs(picker.hue() - 0.6) < 0.01);
}

void TestInspector::noHorizontalScrollAtReferenceWidth()
{
  Source::ptr red(new ColorGenerator(QColor(Qt::red)));
  SourceListing listing({ red });
  TextureLayer layer(red, makeMesh(), makeMesh());
  Inspector inspector;
  inspector.setHeader("Layer 1", "Mesh");
  InspectorPage* surface = inspector.addPage("Surface", layer.settings(), "layer");
  InspectorPage* media = inspector.addPage("Media", red->settings(), "source");
  for (InspectorGroup* group : surface->groups())
    group->setFolded(false);
  qobject_cast<ColorControl*>(media->control("color"))->setPickerShown(true);
  inspector.resize(REFERENCE_WIDTH, TEST_HEIGHT);
  inspector.show();
  QVERIFY(QTest::qWaitForWindowExposed(&inspector));

  for (InspectorPage* page : { surface, media }) {
    // A page out of sight does not lay its rows out: show it first.
    inspector.setCurrentPage(page);
    QCoreApplication::processEvents();
    page->widget()->adjustSize();
    QVERIFY2(page->widget()->minimumSizeHint().width() <= REFERENCE_WIDTH,
             qPrintable(QString::number(page->widget()->minimumSizeHint().width())));
  }
}

void TestInspector::textInspectorFitsTheReferenceWidth()
{
  Source::ptr text(new TextGenerator);
  Inspector inspector;
  inspector.setHeader("Text", "Mesh");
  InspectorPage* media = inspector.addPage("Media", text->settings(), "source");
  inspector.resize(REFERENCE_WIDTH, TEST_HEIGHT);
  inspector.show();
  QVERIFY(QTest::qWaitForWindowExposed(&inspector));
  media->widget()->adjustSize();
  QVERIFY2(media->widget()->minimumSizeHint().width() <= REFERENCE_WIDTH,
           qPrintable(QString::number(media->widget()->minimumSizeHint().width())));
}

void TestInspector::switchStaysUnderTheOtherControls()
{
  SettingGroup root;
  root.addSetting(SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0));
  root.addSetting(SettingInfo::boolean("bold", "Bold"));
  InspectorPage page(&root, "test");
  page.resize(REFERENCE_WIDTH, TEST_HEIGHT);
  page.show();
  QVERIFY(QTest::qWaitForWindowExposed(&page));

  // The labels in one column, and the switch where the slider starts.
  InspectorRow* slider = page.row("opacity");
  InspectorRow* toggle = page.row("bold");
  QCOMPARE(toggle->x(), slider->x());
  QCOMPARE(toggle->width(), slider->width());
  QCOMPARE(page.control("bold")->mapTo(toggle, QPoint()).x(), page.control("opacity")->mapTo(slider, QPoint()).x());
}

void TestInspector::multilineTextWaitsForCtrlEnter()
{
  SettingGroup root;
  Setting* setting = root.addSetting(SettingInfo::text("text", "Text").multiline().defaultValue("One"));
  std::unique_ptr<SettingControl> made(SettingControl::create(&root, setting, false));
  MultilineTextControl* control = qobject_cast<MultilineTextControl*>(made.get());
  QVERIFY(control);
  QPlainTextEdit* field = control->field();
  QCOMPARE(field->toPlainText(), QString("One"));
  control->show();
  field->setFocus();

  // Enter starts a line; the setting waits.
  field->moveCursor(QTextCursor::End);
  QTest::keyClick(field, Qt::Key_Return);
  QTest::keyClicks(field, "Two");
  QCOMPARE(field->toPlainText(), QString("One\nTwo"));
  QVERIFY(control->isPending());
  QCOMPARE(setting->value().toString(), QString("One"));

  // A change from elsewhere does not erase the text being typed.
  control->refresh();
  QCOMPARE(field->toPlainText(), QString("One\nTwo"));

  // Ctrl+Enter writes it.
  QTest::keyClick(field, Qt::Key_Return, Qt::ControlModifier);
  QCOMPARE(setting->value().toString(), QString("One\nTwo"));
  QVERIFY(!control->isPending());

  // Escape gives back the text written.
  QTest::keyClicks(field, "!");
  QTest::keyClick(field, Qt::Key_Escape);
  QCOMPARE(field->toPlainText(), QString("One\nTwo"));
  QCOMPARE(setting->value().toString(), QString("One\nTwo"));

  // Once written elsewhere, the field shows the new text.
  setting->setValue("Three");
  control->refresh();
  QCOMPARE(field->toPlainText(), QString("Three"));
}

void TestInspector::rowShowsItsKey()
{
  LinkTable links;
  LearnMode learn;
  learn.makeCurrent();
  learn.setLinks(&links);
  SettingGroup root;
  root.addSetting(SettingInfo::number("opacity", "Opacity").bounds(0.0, 1.0).description("How opaque."));
  root.addSetting(SettingInfo::text("label", "Label"));
  learn.setElementFinder([&root](const SettingGroup* tree, LinkTarget::ElementKind* element, uid* id) {
    if (tree != &root)
      return false;
    *element = LinkTarget::LayerElement;
    *id = 1;
    return true;
  });
  InspectorPage page(&root, "test");
  InspectorRow* row = page.row("opacity");
  QVERIFY(row);
  QVERIFY(!row->linkButton()->isVisibleTo(row));
  QCOMPARE(row->toolTip(), QString("How opaque."));

  Link link;
  link.trigger = LinkTrigger::forKey("M");
  link.target = LinkTarget::of(LinkTarget::LayerElement, 1, "opacity");
  links.add(link);
  QVERIFY(row->linkButton()->isVisibleTo(row));
  QCOMPARE(row->toolTip(), QString("How opaque.\nKeyboard: M"));

  // A MIDI control is named too.
  Link knob;
  knob.trigger = LinkTrigger::forMidi(MidiMessage::ControlChange, 1, 21);
  knob.target = link.target;
  knob.action = LinkAction::Follow;
  links.add(knob);
  QCOMPARE(row->toolTip(), QString("How opaque.\nKeyboard: M\nMIDI: Control 21, channel 1"));

  // The menu of the row learns and removes its key and its MIDI control: Learn a Key,
  // Remove the Key, a separator, Learn a MIDI Control, Remove the MIDI Control.
  std::unique_ptr<QMenu> menu(row->createLinkMenu(nullptr));
  QVERIFY(menu);
  QCOMPARE(menu->actions().size(), 5);
  menu->actions().at(0)->trigger();
  QVERIFY(learn.isLearning(LinkTrigger::Key));
  QVERIFY(learn.isChosen(link.target));
  QCOMPARE(learn.triggerText(link.target), QString("M"));
  menu->actions().at(3)->trigger();
  QVERIFY(learn.isLearning(LinkTrigger::Midi));
  QVERIFY(learn.isChosen(link.target));
  QCOMPARE(learn.triggerText(link.target), QString("CC 21"));
  menu->actions().at(1)->trigger();
  QCOMPARE(links.count(), 1);
  QVERIFY(row->linkButton()->isVisibleTo(row));
  menu->actions().at(4)->trigger();
  QVERIFY(links.isEmpty());
  QVERIFY(!row->linkButton()->isVisibleTo(row));

  // A text cannot be linked: its row has no menu.
  std::unique_ptr<QMenu> none(page.row("label")->createLinkMenu(nullptr));
  QVERIFY(!none);
}

void TestInspector::effectsHaveNoRowsInTheirElementPage()
{
  // The settings of an effect have a page of their own (second pull request): not in the
  // "Media" page of their source.
  ColorGenerator source{QColor(Qt::red)};
  InspectorPage before(source.settings(), "source");
  const int rowsBefore = int(before.controls().size());
  const int groupsBefore = int(before.groups().size());

  const QByteArray text = "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" },"
                          " { \"NAME\": \"amount\", \"TYPE\": \"float\" } ] }*/\n"
                          "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * amount; }\n";
  Effect::ptr effect(new IsfEffect(IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(text, "test.inspector:effect.fs", "effect.fs")))));
  source.insertEffect(0, effect);
  InspectorPage page(source.settings(), "source");
  QCOMPARE(int(page.controls().size()), rowsBefore);
  QCOMPARE(int(page.groups().size()), groupsBefore);
  QVERIFY(!page.control(QString("effect/%1/amount").arg(effect->getId())));

}

namespace {

/// Returns an effect with one setting, amount, for the tests of effect pages.
Effect::ptr makeAmountEffect()
{
  const QByteArray text = "/*{ \"INPUTS\": [ { \"NAME\": \"inputImage\", \"TYPE\": \"image\" },"
                          " { \"NAME\": \"amount\", \"TYPE\": \"float\" } ] }*/\n"
                          "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage) * amount; }\n";
  return Effect::ptr(new IsfEffect(IsfEffect::ShaderPtr(new IsfShader(IsfShader::fromText(text, "test.inspector:effect.fs", "effect.fs")))));
}

}

void TestInspector::effectPageShowsOnlyItsGroup()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr effect = makeAmountEffect();
  source.insertEffect(0, effect);
  const QString group = QString("effect/%1").arg(effect->getId());

  // Rooted at the settings of the source, so that paths are those of OSC, links and projects.
  InspectorPage page(source.settings(), "effect");
  int builds = page.buildCount();
  page.setFocusGroup(group);
  QTRY_COMPARE(page.buildCount(), builds + 1);
  QCOMPARE(int(page.controls().size()), 3);
  SettingControl* amount = page.control(group + "/amount");
  QVERIFY(amount);
  QVERIFY(page.control(group + "/enabled"));
  QVERIFY(page.control(group + "/mix"));
  QVERIFY(!page.control("color"));

  // The control reaches the setting of the effect.
  QCOMPARE(amount->setting(), effect->settings()->find("amount"));

  // An empty group shows the whole tree again, without the hidden effects.
  builds = page.buildCount();
  page.setFocusGroup(QString());
  QTRY_COMPARE(page.buildCount(), builds + 1);
  QVERIFY(page.control("color"));
  QVERIFY(!page.control(group + "/amount"));
}

void TestInspector::effectPageControlsAreLearnable()
{
  LinkTable links;
  LearnMode learn;
  learn.makeCurrent();
  learn.setLinks(&links);
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr effect = makeAmountEffect();
  source.insertEffect(0, effect);
  const uid sourceId = source.getId();
  learn.setElementFinder([&source, sourceId](const SettingGroup* tree, LinkTarget::ElementKind* element, uid* id) {
    if (tree != source.settings())
      return false;
    *element = LinkTarget::SourceElement;
    *id = sourceId;
    return true;
  });

  const QString path = QString("effect/%1/amount").arg(effect->getId());
  InspectorPage page(source.settings(), "effect");
  const int builds = page.buildCount();
  page.setFocusGroup(QString("effect/%1").arg(effect->getId()));
  QTRY_COMPARE(page.buildCount(), builds + 1);
  SettingControl* amount = page.control(path);
  QVERIFY(amount);
  LinkTarget target;
  QVERIFY(learn.targetOf(amount->root(), amount->path(), &target));
  QVERIFY(target == LinkTarget::of(LinkTarget::SourceElement, sourceId, path));
}


void TestInspector::effectInspectorShowsTheEffectOfItsOwner()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr effect = makeAmountEffect();
  source.insertEffect(0, effect);
  const QString amountPath = QString("effect/%1/amount").arg(effect->getId());

  EffectInspector inspector;
  QVERIFY(!inspector.hasEffect());
  inspector.showEffect(&source, LinkTarget::SourceElement, effect->getId(), "Used by 2 layers");
  QVERIFY(inspector.hasEffect());
  QCOMPARE(inspector.elementKind(), LinkTarget::SourceElement);
  QCOMPARE(inspector.elementId(), source.getId());
  QCOMPARE(inspector.effectId(), effect->getId());
  QCOMPARE(inspector.headerName(), effect->effectName());
  InspectorPage* page = inspector.effectPage();
  QVERIFY(page);
  QCOMPARE(page->notice(), QString("Used by 2 layers"));
  QTRY_VERIFY(page->control(amountPath));
  QVERIFY(!page->control("color"));
  QCOMPARE(page->control(amountPath)->setting(), effect->settings()->find("amount"));
}

void TestInspector::effectInspectorClearsWhenTheEffectGoes()
{
  ColorGenerator source{QColor(Qt::red)};
  Effect::ptr effect = makeAmountEffect();
  source.insertEffect(0, effect);
  EffectInspector inspector;
  inspector.showEffect(&source, LinkTarget::SourceElement, effect->getId(), QString());
  QVERIFY(inspector.hasEffect());

  // Taken from its source, as by Remove Effect or an undo: the page goes.
  source.takeEffect(effect->getId());
  QVERIFY(!inspector.hasEffect());
  QVERIFY(!inspector.effectPage());

  // An effect that is not there shows nothing.
  inspector.showEffect(&source, LinkTarget::SourceElement, effect->getId(), QString());
  QVERIFY(!inspector.hasEffect());

  // Its owner gone, the inspector keeps no pointer to it.
  {
    ColorGenerator other{QColor(Qt::blue)};
    Effect::ptr second = makeAmountEffect();
    other.insertEffect(0, second);
    inspector.showEffect(&other, LinkTarget::SourceElement, second->getId(), QString());
    QVERIFY(inspector.hasEffect());
  }
  QVERIFY(!inspector.hasEffect());
}

void TestInspector::buttonPressesItsSetting()
{
  SettingGroup root;
  int presses = 0;
  Setting* go = root.addSetting(SettingInfo::boolean("go", "Go").momentary());
  go->bind([]() { return QVariant(false); },
           [&presses](const QVariant& value) { presses += value.toBool() ? 1 : 0; return true; });
  InspectorPage page(&root, "test");
  ButtonControl* control = qobject_cast<ButtonControl*>(page.control("go"));
  QVERIFY(control);
  QCOMPARE(control->button()->text(), QString("Go"));
  control->button()->click();
  control->button()->click();
  QCOMPARE(presses, 2);
}

void TestInspector::groupHeaderIsMadeWithTheRows()
{
  SettingGroup root;
  SettingGroup* group = root.addGroup("shape");
  group->setPanelTitle("Shape", false);
  group->addSetting(SettingInfo::number("size", "Size").bounds(0.0, 1.0));
  InspectorPage page(&root, "header-test");
  int made = 0;
  page.setGroupHeader("shape", [&made]() { made++; return new QLabel("header"); });
  QTRY_COMPARE(made, 1);
  QCOMPARE(page.groups().size(), 1);
  QVERIFY(page.groups().first()->findChild<QLabel*>());
  // Made again with the rows.
  page.rebuild();
  QTRY_COMPARE(made, 2);
}

namespace {

/// Returns the condition that holds while the Boolean setting id is on.
SettingCondition whileOn(const QString& id)
{
  SettingCondition condition;
  condition.settingId = id;
  condition.values = { true };
  return condition;
}

} // namespace

void TestInspector::inactiveRowIsPaleButEditable()
{
  SettingGroup root;
  Setting* threeColors = root.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  Setting* amount = root.addSetting(SettingInfo::number("amount", "Amount").bounds(0.0, 1.0)
                                    .activeIf({ whileOn("three_colors") }));
  InspectorPage page(&root, "test");
  const int builds = page.buildCount();
  NumberControl* control = qobject_cast<NumberControl*>(page.control("amount"));
  QVERIFY(page.row("amount")->isInactive());
  QVERIFY(!page.row("three_colors")->isInactive());
  // Grey, but it takes a value.
  QVERIFY(control->isEnabled());
  typeIn(control->field(), "0.25");
  QCOMPARE(amount->value().toDouble(), 0.25);

  threeColors->setValue(true);
  page.refresh("three_colors");
  QVERIFY(!page.row("amount")->isInactive());
  // Without making the rows again: a control being dragged stays under the mouse.
  QCOMPARE(page.buildCount(), builds);
  QCOMPARE(page.control("amount"), control);
}

void TestInspector::editInThePageRelightsARow()
{
  SettingGroup root;
  root.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  root.addSetting(SettingInfo::color("color_c", "Color C").activeIf({ whileOn("three_colors") }));
  InspectorPage page(&root, "test");
  QVERIFY(page.row("color_c")->isInactive());

  // No owner tells the page of the change: the page sees its own edits.
  SwitchControl* control = qobject_cast<SwitchControl*>(page.control("three_colors"));
  control->resize(control->sizeHint());
  QTest::mouseClick(control, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
  QVERIFY(!page.row("color_c")->isInactive());
}

void TestInspector::groupIsPaleWhenAllItsRowsAre()
{
  SettingGroup root;
  Setting* keepColors = root.addSetting(SettingInfo::boolean("keep_colors", "Keep Colors"));
  SettingCondition whileOff;
  whileOff.settingId = "keep_colors";
  whileOff.values = { false };
  root.addSetting(SettingInfo::boolean("red", "Red").displayGroup("channels").activeIf({ whileOff }));
  root.addSetting(SettingInfo::boolean("green", "Green").displayGroup("channels").activeIf({ whileOff }));
  root.describeDisplayGroup("channels", "Channels", 0, false);
  InspectorPage page(&root, "group-test");
  QCOMPARE(page.groups().size(), 1);
  InspectorGroup* channels = page.groups().first();
  QVERIFY(!channels->isInactive());

  keepColors->setValue(true);
  page.refresh("keep_colors");
  QVERIFY(channels->isInactive());
}

void TestInspector::inactiveRowSaysWhy()
{
  SettingGroup root;
  Setting* threeColors = root.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  root.addSetting(SettingInfo::color("color_c", "Color C").description("The third colour.")
                  .activeIf({ whileOn("three_colors") }));
  InspectorPage page(&root, "test");
  QCOMPARE(page.row("color_c")->toolTip(), QString("The third colour.\nUsed when Three Colors is on."));

  threeColors->setValue(true);
  page.refresh("three_colors");
  QCOMPARE(page.row("color_c")->toolTip(), QString("The third colour."));
}

void TestInspector::labelSaysWhyToo()
{
  SettingGroup root;
  Setting* threeColors = root.addSetting(SettingInfo::boolean("three_colors", "Three Colors"));
  root.addSetting(SettingInfo::color("color_c", "Color C").description("The third colour.")
                  .activeIf({ whileOn("three_colors") }));
  InspectorPage page(&root, "test");
  // The name comes first, for a label too narrow to show it whole.
  QCOMPARE(page.row("color_c")->label()->toolTip(),
           QString("Color C\nThe third colour.\nUsed when Three Colors is on."));

  threeColors->setValue(true);
  page.refresh("three_colors");
  QCOMPARE(page.row("color_c")->label()->toolTip(), QString("Color C\nThe third colour."));
  QCOMPARE(page.row("three_colors")->label()->toolTip(), QString("Three Colors"));
}

namespace {

/// Two fonts shipped with MapMap, then three names that are not fonts of any computer.
const QString ATKINSON = QStringLiteral("Atkinson Hyperlegible");
const QString FRAUNCES = QStringLiteral("Fraunces");
const QString ALPHA = QStringLiteral("Alpha Of The Tests");
const QString BETA_SANS = QStringLiteral("Beta Sans Of The Tests");
const QString BETA_SERIF = QStringLiteral("Beta Serif Of The Tests");

/// What a menu gives as the description of a line between two groups.
const QString SEPARATOR = QStringLiteral("separator");

/// Size of the image a line of a list of fonts is drawn in, in pixels.
const QSize FONT_LINE_SIZE(280, 30);

/// A choice among five fonts in two groups, at the first one, that previews while browsing.
Setting* addFonts(SettingGroup& root)
{
  const QList<SettingOption> options = {
    { ATKINSON, ATKINSON, QString(), "shipped" },
    { FRAUNCES, FRAUNCES, QString(), "shipped" },
    { ALPHA, ALPHA, QString(), "computer" },
    { BETA_SANS, BETA_SANS, QString(), "computer" },
    { BETA_SERIF, BETA_SERIF, QString(), "computer" },
  };
  return root.addSetting(SettingInfo::choice("font", "Font", options)
                         .fontFamilies().previewWhileBrowsing().defaultValue(ATKINSON));
}

/// Returns the control of the fonts, shown, with the keyboard in its field.
std::unique_ptr<FontControl> shownFontControl(SettingGroup& root, Setting* font)
{
  std::unique_ptr<FontControl> control(qobject_cast<FontControl*>(SettingControl::create(&root, font, false)));
  if (control) {
    control->show();
    control->menu()->lineEdit()->setFocus();
    control->menu()->lineEdit()->selectAll();
  }
  return control;
}

/// Returns a line of a list drawn by a delegate.
QImage drawnLine(const QAbstractItemDelegate& delegate, const QString& text)
{
  QStringListModel model(QStringList { text });
  QImage image(FONT_LINE_SIZE, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::white);
  QStyleOptionViewItem option;
  option.rect = QRect(QPoint(0, 0), FONT_LINE_SIZE);
  option.font = QApplication::font();
  option.fontMetrics = QFontMetrics(option.font);
  QPainter painter(&image);
  delegate.paint(&painter, option, model.index(0));
  painter.end();
  return image;
}

}

void TestInspector::menuDrawsALineBetweenGroups()
{
  SettingGroup root;
  Setting* choice = root.addSetting(SettingInfo::choice("choice", "Choice", QList<SettingOption>())
                                    .optionsProvider([]() {
                                      return QList<SettingOption> {
                                        { "a1", "A1", QString(), "a" },
                                        { "a2", "A2", QString(), "a" },
                                        { "b1", "B1", QString(), "b" },
                                      };
                                    })
                                    .defaultValue("b1"));
  ChoiceControl control(&root, "choice");
  QComboBox* menu = control.menu();

  // One line, between the two groups; it has no id and is not the entry chosen.
  QCOMPARE(control.optionIds(), QStringList({ "a1", "a2", QString(), "b1" }));
  QCOMPARE(menu->count(), 4);
  QCOMPARE(menu->itemData(2, Qt::AccessibleDescriptionRole).toString(), SEPARATOR);
  QCOMPARE(menu->currentIndex(), 3);
  Q_UNUSED(choice);
}

void TestInspector::fontMenuListsRecentFontsFirst()
{
  SettingGroup root;
  Setting* font = addFonts(root);
  std::unique_ptr<FontControl> control = shownFontControl(root, font);
  QVERIFY(control);
  // Names of fonts are never chips, however few they are.
  QVERIFY(!control->showsChips());
  QComboBox* menu = control->menu();

  // No font chosen yet: the two groups of the setting.
  QCOMPARE(control->optionIds(), QStringList({ ATKINSON, FRAUNCES, QString(), ALPHA, BETA_SANS, BETA_SERIF }));

  // A font chosen comes first, above a line, and stays at its place below.
  emit menu->activated(4);
  QCOMPARE(font->value().toString(), BETA_SANS);
  QCOMPARE(FontControl::recentFonts(), QStringList({ BETA_SANS }));
  QCOMPARE(control->optionIds(), QStringList({ BETA_SANS, QString(), ATKINSON, FRAUNCES, QString(),
                                               ALPHA, BETA_SANS, BETA_SERIF }));
  QCOMPARE(menu->itemData(1, Qt::AccessibleDescriptionRole).toString(), SEPARATOR);
  QCOMPARE(menu->currentIndex(), 0);

  // The last one chosen is the first.
  emit menu->activated(5);
  QCOMPARE(font->value().toString(), ALPHA);
  QCOMPARE(FontControl::recentFonts(), QStringList({ ALPHA, BETA_SANS }));

  // A font that the setting no longer offers is not listed; only the last ones are kept.
  FontControl::addRecentFont("Gone Font Of The Tests");
  control->refresh();
  QVERIFY(!control->optionIds().contains("Gone Font Of The Tests"));
  for (int index = 0; index < FontControl::MAX_RECENT_FONTS + 2; index++)
    FontControl::addRecentFont(QString("Font %1").arg(index));
  QCOMPARE(FontControl::recentFonts().size(), FontControl::MAX_RECENT_FONTS);
}

void TestInspector::fontFieldCompletesATypedName()
{
  SettingGroup root;
  Setting* font = addFonts(root);
  std::unique_ptr<FontControl> control = shownFontControl(root, font);
  QVERIFY(control);
  QLineEdit* field = control->menu()->lineEdit();
  QCOMPARE(field->text(), ATKINSON);

  // A part of a name, in any case, lists the fonts whose name holds it; nothing is written.
  QTest::keyClicks(field, "SERIF");
  QCOMPARE(control->completer()->completionCount(), 1);
  QCOMPARE(control->completer()->currentCompletion(), BETA_SERIF);
  QCOMPARE(font->value().toString(), ATKINSON);

  // A change from elsewhere does not erase what is typed.
  control->refresh();
  QCOMPARE(field->text(), QString("SERIF"));

  // Enter takes the first font listed, which becomes the last one chosen.
  QTest::keyClick(field, Qt::Key_Return);
  QCOMPARE(font->value().toString(), BETA_SERIF);
  QCOMPARE(field->text(), BETA_SERIF);
  QCOMPARE(FontControl::recentFonts(), QStringList({ BETA_SERIF }));

  // The whole name of a font, typed in any case, is that font.
  field->selectAll();
  QTest::keyClicks(field, FRAUNCES.toLower());
  QTest::keyClick(field, Qt::Key_Return);
  QCOMPARE(font->value().toString(), FRAUNCES);
  QCOMPARE(field->text(), FRAUNCES);

  // A name that no font holds is not kept.
  field->selectAll();
  QTest::keyClicks(field, "zzz");
  QTest::keyClick(field, Qt::Key_Return);
  QCOMPARE(font->value().toString(), FRAUNCES);
  QCOMPARE(field->text(), FRAUNCES);

  // Escape gives back the name the field had.
  field->selectAll();
  QTest::keyClicks(field, "alp");
  QTest::keyClick(field, Qt::Key_Escape);
  QCOMPARE(font->value().toString(), FRAUNCES);
  QCOMPARE(field->text(), FRAUNCES);

  // An empty field lists every font: they all hold nothing. It is not a choice.
  QAbstractItemView* completions = control->completer()->popup();
  field->selectAll();
  QTest::keyClick(field, Qt::Key_Backspace);
  QCoreApplication::processEvents();
  QVERIFY(field->text().isEmpty());
  QVERIFY(completions->isVisible());
  QCOMPARE(control->completer()->completionCount(), 5);
  QTest::keyClick(field, Qt::Key_Return);
  QCOMPARE(font->value().toString(), FRAUNCES);
  QCOMPARE(field->text(), FRAUNCES);
}

void TestInspector::fontCompletionsPreviewAndGoBackOnEscape()
{
  SettingGroup root;
  Setting* font = addFonts(root);
  std::unique_ptr<FontControl> control = shownFontControl(root, font);
  QVERIFY(control);
  QLineEdit* field = control->menu()->lineEdit();
  QAbstractItemView* completions = control->completer()->popup();

  // Each font reached with the arrows in the list is written at once.
  QTest::keyClicks(field, "beta");
  QVERIFY(completions->isVisible());
  QTest::keyClick(completions, Qt::Key_Down);
  QCOMPARE(font->value().toString(), BETA_SANS);
  QTest::keyClick(completions, Qt::Key_Down);
  QCOMPARE(font->value().toString(), BETA_SERIF);

  // Escape puts back the font and the name; none of them counts as chosen.
  QTest::keyClick(completions, Qt::Key_Escape);
  QCOMPARE(font->value().toString(), ATKINSON);
  QCOMPARE(field->text(), ATKINSON);
  QVERIFY(!completions->isVisible());
  QVERIFY(FontControl::recentFonts().isEmpty());

  // Enter keeps the font reached.
  field->selectAll();
  QTest::keyClicks(field, "beta");
  QTest::keyClick(completions, Qt::Key_Down);
  QTest::keyClick(completions, Qt::Key_Return);
  QCOMPARE(font->value().toString(), BETA_SANS);
  QCOMPARE(field->text(), BETA_SANS);
  QCOMPARE(FontControl::recentFonts(), QStringList({ BETA_SANS }));

  // Opening the menu while a font is only reached starts from the font kept.
  field->selectAll();
  QTest::keyClicks(field, "serif");
  QTest::keyClick(completions, Qt::Key_Down);
  QCOMPARE(font->value().toString(), BETA_SERIF);
  control->menu()->showPopup();
  QCOMPARE(font->value().toString(), BETA_SANS);
  control->menu()->hidePopup();
  QCoreApplication::processEvents();
  QCOMPARE(font->value().toString(), BETA_SANS);
}

void TestInspector::fontFieldArrowsStepThroughTheWholeList()
{
  SettingGroup root;
  Setting* font = addFonts(root);
  FontControl::addRecentFont(BETA_SERIF);
  std::unique_ptr<FontControl> control = shownFontControl(root, font);
  QVERIFY(control);
  QLineEdit* field = control->menu()->lineEdit();

  // The arrows follow the whole list, not the fonts chosen lately that come first.
  QTest::keyClick(field, Qt::Key_Down);
  QCOMPARE(font->value().toString(), FRAUNCES);
  QTest::keyClick(field, Qt::Key_Down);
  QCOMPARE(font->value().toString(), ALPHA);
  QTest::keyClick(field, Qt::Key_PageDown);
  QCOMPARE(font->value().toString(), BETA_SERIF);
  QTest::keyClick(field, Qt::Key_Down);
  QCOMPARE(font->value().toString(), BETA_SERIF);
  QTest::keyClick(field, Qt::Key_Up);
  QCOMPARE(font->value().toString(), BETA_SANS);
  QCOMPARE(field->text(), BETA_SANS);
  QTest::keyClick(field, Qt::Key_PageUp);
  QCOMPARE(font->value().toString(), ATKINSON);

  // Going through the fonts is not choosing them.
  QCOMPARE(FontControl::recentFonts(), QStringList({ BETA_SERIF }));
}

void TestInspector::fontNamesAreDrawnInTheirFont()
{
  // The fonts shipped with MapMap are read the first time they are asked for.
  QVERIFY(TextGenerator::shippedFamilies().contains(FRAUNCES));
  const FontNameDelegate fonts;
  const QStyledItemDelegate plain;

  // A font of symbols draws icons in place of the letters: it is not made for the Latin
  // script, or it is, but has only the places of the letters, without any punctuation.
  const QList<QFontDatabase::WritingSystem> latin = { QFontDatabase::Latin };
  const QList<QFontDatabase::WritingSystem> symbols = { QFontDatabase::Symbol };
  const QList<QFontDatabase::WritingSystem> both = { QFontDatabase::Latin, QFontDatabase::Symbol };
  QVERIFY(FontNameDelegate::drawsLatinLetters(latin, false));
  QVERIFY(!FontNameDelegate::drawsLatinLetters(symbols, true));
  QVERIFY(!FontNameDelegate::drawsLatinLetters(both, false));
  QVERIFY(FontNameDelegate::drawsLatinLetters(both, true));
  QVERIFY(!FontNameDelegate::drawsLatinLetters({}, true));

  // A font is written with its own letters; a name that is not a font, as any text.
  QVERIFY(FontNameDelegate::writesItsName(FRAUNCES));
  QVERIFY(drawnLine(fonts, FRAUNCES) != drawnLine(plain, FRAUNCES));
  QCOMPARE(drawnLine(fonts, ALPHA), drawnLine(plain, ALPHA));

  // Every line has the same height, whatever its font, and no font is read to know it.
  QStringListModel model(QStringList { FRAUNCES, ALPHA });
  QStyleOptionViewItem option;
  option.font = QApplication::font();
  option.fontMetrics = QFontMetrics(option.font);
  QCOMPARE(fonts.sizeHint(option, model.index(0)), fonts.sizeHint(option, model.index(1)));
}
