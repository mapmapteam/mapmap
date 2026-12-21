/*
 * TestInspector.h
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

#ifndef TEST_INSPECTOR_H_
#define TEST_INSPECTOR_H_

#include <QLocale>
#include <QObject>

/// Tests the inspector: its rows, its controls and their gestures.
class TestInspector : public QObject
{
  Q_OBJECT

private slots:
  void initTestCase();
  void cleanupTestCase();
  void init();

  void controlForEachType();
  void colorSourceRows();
  void arrowsMoveByStepsShiftByTen();
  void openBoundHasSliderRange();
  void controlsUseMapMapColors();
  void buttonsOfThePanelAreDarkAtRest();
  void typedCommaIsAccepted();
  void refusedTextShowsValueAgain();
  void labelDragAdjustsShiftIsFine();
  void doubleClickResets();
  void readOnlyRowIsDisabled();
  void lockedRowIsGreyedWithItsReason();
  void switchToggles();
  void shortChoiceShowsChips();
  void choiceTurnsToMenuPastThreeLines();
  void changingOptionsStayAMenu();
  void missingValueShowsTheMenu();
  void optionDescriptionsAreTooltips();
  void menuPreviewsEachLine();
  void chipsGoBackOnEscape();
  void menuWithoutPreviewWaitsForAChoice();
  void chipsKeepTheInspectorColors();
  void sharedRowFollowsTheSwitchToMenu();
  void focusFollowsTheSwitchToMenu();
  void chipsGrowWithTheirFont();
  void chipTextFitsWithoutEllipsis();
  void chipsWrapOntoLines();
  void chipTooLongIsCutShort();
  void chipsChooseByClickAndKeys();
  void menuIgnoresWheel();
  void menuIsNoWiderThanItsRow();
  void sharedRowTakesItsDescribedLabel();
  void currentPageCanBeChosen();
  void choiceKeepsMissingId();
  void referenceMenuFollowsSources();
  void rangeBoundsDoNotCross();
  void pointFieldsWriteCoordinates();
  void externalValueDoesNotRebuild();
  void structureChangeRebuildsLater();
  void foldedGroupStaysFolded();
  void layerGroupsAndSharedRow();
  void liveValueShowsMark();
  void colorCodeIsWrittenAndRemembered();
  void colorOpacityIsEditableWhereAllowed();
  void buttonPressesItsSetting();
  void groupHeaderIsMadeWithTheRows();
  void inactiveRowIsPaleButEditable();
  void editInThePageRelightsARow();
  void groupIsPaleWhenAllItsRowsAre();
  void inactiveRowSaysWhy();
  void labelSaysWhyToo();
  void pickerKeepsHueOfGrey();
  void noHorizontalScrollAtReferenceWidth();
  void textInspectorFitsTheReferenceWidth();
  void switchStaysUnderTheOtherControls();
  void multilineTextWaitsForCtrlEnter();
  void menuDrawsALineBetweenGroups();
  void fontMenuListsRecentFontsFirst();
  void fontFieldCompletesATypedName();
  void fontCompletionsPreviewAndGoBackOnEscape();
  void fontFieldArrowsStepThroughTheWholeList();
  void fontNamesAreDrawnInTheirFont();
  void rowShowsItsKey();
  void effectsHaveNoRowsInTheirElementPage();
  void effectPageShowsOnlyItsGroup();
  void effectPageControlsAreLearnable();
  void effectInspectorShowsTheEffectOfItsOwner();
  void effectInspectorClearsWhenTheEffectGoes();

private:
  QLocale _previousLocale;
};

#endif /* TEST_INSPECTOR_H_ */
