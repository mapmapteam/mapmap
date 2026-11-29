/*
 * LearnMode.h
 *
 * (c) 2026 MapMap contributors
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

#ifndef LEARN_MODE_H_
#define LEARN_MODE_H_

#include <functional>

#include <QObject>
#include <QPointer>

#include "Link.h"

namespace mmp {

class SettingGroup;

/**
 * The state of learning, shared by the widgets that show the controls one can link: whether
 * MapMap is learning, the kind of trigger learned (keys of the keyboard, or MIDI), and which
 * setting was chosen to receive the next trigger.
 *
 * The main window creates one and makes it current; the rows of the inspector and the list of
 * layers ask the current one, if any, what to show. It also tells them the links of the
 * project, so that a control shows the key it is linked to.
 *
 * A point, such as a vertex of a shape, is learned in steps: one trigger to move it right, one
 * to move it left, one up and one down. A MIDI control learned for a direction drives the
 * whole coordinate by its turns, and the other direction of that coordinate is skipped.
 */
class LearnMode : public QObject
{
  Q_OBJECT

public:
  /// Finds the element whose tree of settings has root as its topmost group.
  typedef std::function<bool(const SettingGroup* root, LinkTarget::ElementKind* element, uid* id)> ElementFinder;

  /// Creates a learn mode, not learning.
  explicit LearnMode(QObject* parent = nullptr);

  /// Destroys the learn mode; it stops being current.
  ~LearnMode() override;

  /// Returns the current learn mode, or nullptr when there is none (as in tests).
  static LearnMode* current();

  /// Makes this learn mode the current one.
  void makeCurrent();

  /// Sets the links shown by the controls.
  void setLinks(LinkTable* links);

  /// Returns the links shown by the controls, or nullptr.
  LinkTable* links() const { return _links; }

  /// Sets the function finding the element of a tree of settings.
  void setElementFinder(ElementFinder finder) { _finder = finder; }

  /// Returns the target of the setting at path in the tree whose topmost group is root;
  /// false when no element has this tree.
  bool targetOf(const SettingGroup* root, const QString& path, LinkTarget* target) const;

  /// Returns true while learning.
  bool isActive() const { return _active; }

  /// Returns the kind of trigger learned: keys, or MIDI controls and notes.
  LinkTrigger::Kind kind() const { return _kind; }

  /// Returns true while learning triggers of a kind.
  bool isLearning(LinkTrigger::Kind kind) const { return _active && _kind == kind; }

  /// Returns true when a setting was chosen to receive the next trigger.
  bool hasTarget() const { return _target.isValid(); }

  /// Returns the setting chosen to receive the next trigger.
  LinkTarget target() const { return _target; }

  /// Returns true when target is the setting chosen.
  bool isChosen(const LinkTarget& target) const { return hasTarget() && _target == target; }

  /// Returns true when the setting chosen comes with the action its trigger gets, as for the
  /// steps of a point; otherwise the trigger gets defaultLinkAction().
  bool hasAction() const { return _hasAction; }

  /// Returns the action the next trigger gets, when hasAction().
  LinkAction action() const { return _action; }

  /// Returns the triggers of a kind linked to a target, in a few letters (see
  /// LinkTrigger::shortText()) and joined by commas, or an empty text.
  QString triggerText(const LinkTarget& target, LinkTrigger::Kind kind) const;

  /// Returns the triggers of the kind learned linked to a target, as triggerText() does.
  QString triggerText(const LinkTarget& target) const { return triggerText(target, _kind); }

  /// Returns the lines naming the triggers linked to a target, such as "Keyboard: M", for
  /// tooltips; an empty list when there is none.
  QStringList triggerLines(const LinkTarget& target) const;

public slots:
  /// Starts learning triggers of a kind, with no setting chosen.
  void start(LinkTrigger::Kind kind = LinkTrigger::Key);

  /// Starts learning triggers of a kind, with a setting already chosen.
  void startWith(const LinkTarget& target, LinkTrigger::Kind kind = LinkTrigger::Key);

  /// Stops learning.
  void stop();

  /// Starts learning the triggers that move a point (the whole value of point): right, left,
  /// up, then down.
  void startPoint(const LinkTarget& point, LinkTrigger::Kind kind = LinkTrigger::Key);

  /// Says that a trigger was learned for the setting chosen: goes to the next step of a point,
  /// or forgets the setting chosen. axisTaken: a MIDI control now drives the whole coordinate,
  /// whose other direction is skipped.
  void learned(bool axisTaken = false);

  /// Chooses the setting that receives the next trigger; starts learning keys when needed.
  void choose(const LinkTarget& target);

  /// Forgets the setting chosen, and keeps learning.
  void clearTarget();

signals:
  /// Learning started or stopped, or another setting was chosen.
  void changed();

  /// A link was added, removed or changed.
  void linksChanged();

private:
  /// A coordinate of a point to learn, and the action of its trigger.
  struct Step {
    LinkTarget target;
    LinkAction action;
  };

  /// Chooses the next step of a point.
  void _nextStep();

  /// Forgets the steps of a point.
  void _clearSteps();

  bool _active;
  LinkTrigger::Kind _kind;
  LinkTarget _target;
  bool _hasAction;
  LinkAction _action;
  QList<Step> _steps;
  QPointer<LinkTable> _links;
  QMetaObject::Connection _linksConnection;
  ElementFinder _finder;
};

} // namespace mmp

#endif /* LEARN_MODE_H_ */
