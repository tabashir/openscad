#include "TestComparePresets.h"

#include <QAction>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>
#include <QTreeWidget>

#include "gui/parameter/ParameterCompareDialog.h"

static const QByteArray design = R"(
width = 10;
label = "none";
size = [1, 2];
/* [Options] */
hole = false;
kind = 1; // [1:Round, 2:Square]
/* [Hidden] */
secret = 1;
cube(width);
)";

// "same" has the same values as "a", but written in another way. The hidden
// parameter in "b" isn't used, like when loading it.
static const QByteArray initialJson = R"({"fileFormatVersion": "1", "parameterSets": {
  "a": {"width": "20", "label": "A", "size": "[3, 4]"},
  "b": {"width": "30", "label": "A", "size": "[3, 5]", "hole": "true", "kind": "2", "secret": "2"},
  "same": {"width": "2e1", "label": "A", "size": "[3.0,4]", "hole": "false", "kind": "1"}}})";

static const QStringList differencesOfB = {"width: 20 > 30", "size: [3, 4] > [3, 5]",
                                           "hole: false > true", "kind: Round > Square"};

void TestComparePresets::init()
{
  openDesign(initialJson);
  preview(design);
  selectPreset("a");
  customizer()->setModified(false);
}

void TestComparePresets::preview(const QByteArray& source)
{
  window->activeEditor->setText(QString(source));
  window->actionRenderPreview();
  QTRY_VERIFY(!GuiLocker::isLocked());
}

ParameterCompareDialog *TestComparePresets::dialog() const
{
  return customizer()->findChild<ParameterCompareDialog *>();
}

QComboBox *TestComparePresets::otherPreset() const
{
  return dialog()->findChild<QComboBox *>();
}

QTreeWidget *TestComparePresets::table() const
{
  return dialog()->findChild<QTreeWidget *>();
}

QPushButton *TestComparePresets::button(const QString& text) const
{
  for (auto *button : dialog()->findChildren<QPushButton *>()) {
    if (button->text().remove('&') == text) return button;
  }
  return nullptr;
}

QString TestComparePresets::status() const
{
  QStringList texts;
  for (const auto *label : dialog()->findChildren<QLabel *>()) {
    if (label->wordWrap()) texts << label->text();
  }
  return texts.join("\n");
}

QStringList TestComparePresets::rows() const
{
  QStringList output;
  for (int i = 0; i < table()->topLevelItemCount(); i++) {
    const auto *item = table()->topLevelItem(i);
    output << QString("%1%2: %3 > %4")
                .arg(item->checkState(0) == Qt::Checked ? "*" : "", item->text(0), item->text(2),
                     item->text(3));
  }
  return output;
}

void TestComparePresets::compareWith(const QString& name)
{
  for (auto *action : customizer()->parameterMenuButton->menu()->actions()) {
    if (action->text() == "Compare Presets...") action->trigger();
  }
  QVERIFY(dialog());
  QVERIFY(dialog()->isVisible());
  QVERIFY(!dialog()->isModal());
  selectOther(name);
}

void TestComparePresets::selectOther(const QString& name)
{
  const int index = otherPreset()->findText(name, Qt::MatchExactly);
  QVERIFY(index >= 0);
  otherPreset()->setCurrentIndex(index);
}

void TestComparePresets::check(const QStringList& names)
{
  for (const auto& name : names) {
    const auto items = table()->findItems(name, Qt::MatchExactly);
    QCOMPARE(items.size(), 1);
    items[0]->setCheckState(0, Qt::Checked);
  }
}

void TestComparePresets::showsDifferences()
{
  compareWith("b");
  QCOMPARE(rows(), differencesOfB);
  QCOMPARE(table()->topLevelItem(3)->text(1), "Options");
  QVERIFY(status().contains("Parameters that differ: 4"));
  QVERIFY(!button("Copy to Current")->isEnabled());

  selectOther(customizer()->comboBoxPreset->itemText(0));
  QCOMPARE(rows(), QStringList({"width: 20 > 10", "label: \"A\" > \"none\"", "size: [3, 4] > [1, 2]"}));
  QVERIFY(!customizer()->isModified());
}

void TestComparePresets::showsNoDifferences()
{
  compareWith("same");
  QCOMPARE(rows(), QStringList());
  QCOMPARE(status(), "There are no differences.");
  QVERIFY(!button("Select All")->isEnabled());
  QVERIFY(!button("Copy to Current")->isEnabled());
}

void TestComparePresets::copiesSelected_data()
{
  QTest::addColumn<QStringList>("names");
  QTest::addColumn<QStringList>("remaining");
  QTest::newRow("one") << QStringList{"width"} << differencesOfB.mid(1);
  QTest::newRow("vector") << QStringList{"size"}
                          << QStringList{differencesOfB[0], differencesOfB[2], differencesOfB[3]};
  QTest::newRow("several") << QStringList{"width", "hole", "kind"} << QStringList{differencesOfB[1]};
  QTest::newRow("all") << QStringList{} << QStringList{};
}

void TestComparePresets::copiesSelected()
{
  QFETCH(QStringList, names);
  QFETCH(QStringList, remaining);
  compareWith("b");
  if (names.isEmpty()) button("Select All")->click();
  else check(names);
  copy();
  QCOMPARE(rows(), remaining);
  QCOMPARE(selectedPreset(), "a");

  // The other preset still has its values, and so has the current one after loading it again.
  selectPreset("same");
  selectOther("b");
  QCOMPARE(rows(), differencesOfB);
  selectPreset("a");
  QCOMPARE(rows(), remaining);
}

void TestComparePresets::copyingIsLikeOneEdit()
{
  compareWith("b");
  customizer()->checkBoxAutoPreview->setChecked(true);
  QTRY_VERIFY(!GuiLocker::isLocked());
  QSignalSpy previews(customizer(), &ParameterWidget::parametersChanged);
  QSignalSpy modifications(customizer(), &ParameterWidget::modificationChanged);
  const QByteArray json = readJson();

  button("Select All")->click();
  QCOMPARE(previews.count(), 0);
  copy();
  QCOMPARE(previews.count(), 1);
  QCOMPARE(modifications.count(), 1);
  QCOMPARE(width()->value(), 30.0);
  QVERIFY(customizer()->isModified());
  QCOMPARE(readJson(), json);

  // No delayed preview either.
  QTest::qWait(1200);
  QCOMPARE(previews.count(), 1);
  QTRY_VERIFY(!GuiLocker::isLocked());
}

void TestComparePresets::copiesMissingAndInvalidValues()
{
  closeDesign();
  openDesign(R"({"parameterSets": {"a": {"width": "20", "label": "A", "size": "[3, 4]"},
    "partial": {"label": "A", "size": "[3]"}}})");
  selectPreset("a");
  // The size is invalid, so loading "partial" would leave it alone. The width is the default.
  compareWith("partial");
  QCOMPARE(rows(), QStringList{"width: 20 > 10"});
  check({"width"});
  copy();
  QCOMPARE(status(), "There are no differences.");
  QCOMPARE(widthOf("a"), 10.0);
}

void TestComparePresets::keepsExactValues()
{
  closeDesign();
  openDesign(R"({"parameterSets": {"a": {}, "b": {"size": "[123456.75, 2]"}, "c": {}}})");
  selectPreset("a");
  compareWith("b");
  check({"size"});
  copy();
  selectPreset("c");
  selectOther("a");
  QCOMPARE(rows(), QStringList{"size: [1, 2] > [123456.75, 2]"});
}

void TestComparePresets::copyingToDesignDefaultCreatesPreset()
{
  selectPreset("");
  compareWith("b");
  QVERIFY(status().contains("Copying creates a new preset"));
  check({"width"});
  copy();
  QCOMPARE(selectedPreset(), "New set 1");
  QCOMPARE(presets(), QStringList({"a", "b", "same", "New set 1"}));
  QCOMPARE(otherPreset()->currentText(), "b");
  QCOMPARE(rows().size(), 4);
  QVERIFY(!status().contains("Copying creates a new preset"));
  QCOMPARE(widthOf("New set 1"), 30.0);
  QCOMPARE(widthOf(""), 10.0);
}

void TestComparePresets::worksWithKeyboard()
{
  compareWith("b");
  table()->setFocus();
  table()->setCurrentItem(table()->topLevelItem(1));
  QTest::keyClick(table(), Qt::Key_Return);
  QTest::keyClick(table(), Qt::Key_Space);
  QCOMPARE(rows()[1], "*size: [3, 4] > [3, 5]");
  QTest::keyClick(button("Copy to Current"), Qt::Key_Space);
  QCOMPARE(rows().size(), 3);
  button("Select All")->click();
  QVERIFY(!button("Select All")->isEnabled());
  button("Select None")->click();
  QVERIFY(!button("Copy to Current")->isEnabled());
  QTest::keyClick(table(), Qt::Key_Escape);
  QTRY_VERIFY(!dialog());
}

void TestComparePresets::followsCurrentPreset()
{
  compareWith("b");
  check({"width"});
  const auto isEnabled = [this](int index) {
    return otherPreset()->model()->index(index, 0).flags().testFlag(Qt::ItemIsEnabled);
  };
  QVERIFY(isEnabled(0));
  QVERIFY(!isEnabled(customizer()->comboBoxPreset->currentIndex()));
  selectPreset("");
  QCOMPARE(rows(), QStringList({"width: 10 > 30", "label: \"none\" > \"A\"", "size: [1, 2] > [3, 5]",
                                "hole: false > true", "kind: Round > Square"}));
  // A preset can't be compared with itself, but is still selected afterwards.
  selectPreset("b");
  QCOMPARE(rows(), QStringList());
  QVERIFY(status().contains("Choose another preset"));
  selectPreset("a");
  QCOMPARE(otherPreset()->currentText(), "b");
  QCOMPARE(rows(), differencesOfB);
}

void TestComparePresets::followsEditsAndKeepsSelection()
{
  compareWith("b");
  check({"size"});
  width()->setValue(25);
  QCOMPARE(rows()[0], "width: 25 > 30");
  QCOMPARE(rows()[1], "*size: [3, 4] > [3, 5]");
  width()->setValue(30);
  QCOMPARE(rows().size(), 3);
  selectOther("same");
  QCOMPARE(rows(), QStringList{"width: 30 > 20"});
}

void TestComparePresets::followsRenaming()
{
  compareWith("b");
  QTest::keyClicks(customizer()->comboBoxPreset->lineEdit(), "2");
  QCOMPARE(otherPreset()->itemText(1), "a2");
  QCOMPARE(rows(), differencesOfB);

  selectPreset("b");
  QTest::keyClicks(customizer()->comboBoxPreset->lineEdit(), "2");
  selectPreset("a2");
  QCOMPARE(otherPreset()->currentText(), "b2");
  QCOMPARE(rows(), differencesOfB);
}

void TestComparePresets::followsDeletion()
{
  // The other preset moves to another position.
  selectPreset("a");
  compareWith("same");
  customizer()->deleteButton->click();
  QCOMPARE(selectedPreset(), "b");
  QCOMPARE(otherPreset()->currentText(), "same");
  QCOMPARE(rows()[0], "width: 30 > 20");
  check({"width"});
  copy();
  QCOMPARE(width()->value(), 20.0);

  // The other preset is deleted.
  selectPreset("same");
  customizer()->deleteButton->click();
  selectPreset("");
  QCOMPARE(presets(), QStringList{"b"});
  selectPreset("b");
  QCOMPARE(rows(), QStringList());
  QVERIFY(status().contains("Choose another preset"));
  QVERIFY(!button("Copy to Current")->isEnabled());
}

void TestComparePresets::followsReloading()
{
  compareWith("b");
  check({"width"});
  writeJson(R"({"parameterSets": {"b": {"width": "31"}, "new": {}, "a": {"width": "21"}}})");
  customizer()->reloadButton->click();
  QCOMPARE(selectedPreset(), "a");
  QCOMPARE(otherPreset()->currentText(), "b");
  QCOMPARE(rows(), QStringList{"*width: 21 > 31"});
  copy();
  QCOMPARE(width()->value(), 31.0);

  // The other preset is gone.
  customizer()->setModified(false);
  writeJson(R"({"parameterSets": {"new": {}, "a": {"width": "21"}}})");
  customizer()->reloadButton->click();
  QCOMPARE(rows(), QStringList());
  QVERIFY(status().contains("Choose another preset"));
}

void TestComparePresets::followsReverting()
{
  // Copied values can be reverted like others.
  compareWith("b");
  check({"width"});
  copy();
  selectPreset("same");
  selectOther("a");
  selectPreset("a");
  DialogResponder dialogs;
  dialogs.expectTextInput("new");
  dialogs.expectMessageBox(QMessageBox::Yes);
  customizer()->addButton->click();
  QVERIFY(dialogs.done());
  QCOMPARE(selectedPreset(), "new");
  QCOMPARE(otherPreset()->currentText(), "a");
  QCOMPARE(rows(), QStringList{"width: 30 > 20"});
}

void TestComparePresets::followsDesignChange()
{
  compareWith("b");
  check({"width"});
  QByteArray changed = design;
  changed.replace("size =", "sized =").replace("hole = false", "hole = true");
  preview(changed);
  QCOMPARE(rows(), QStringList({"*width: 20 > 30", "kind: Round > Square"}));
  copy();
  QCOMPARE(width()->value(), 30.0);
}

void TestComparePresets::isDisabledWithCustomizer()
{
  compareWith("b");
  check({"width"});
  preview("width = ;");
  QVERIFY(!customizer()->isEnabled());
  QVERIFY(!button("Copy to Current")->isEnabled());
  preview(design);
  QVERIFY(button("Copy to Current")->isEnabled());
  QCOMPARE(rows().size(), 4);
}

void TestComparePresets::belongsToTab()
{
  compareWith("b");
  check({"width"});
  QPointer<ParameterCompareDialog> compare = dialog();
  ParameterWidget *first = customizer();

  window->tabManager->createTab("");
  QVERIFY(customizer() != first);
  QVERIFY(!dialog());
  QVERIFY(!compare->isVisible());

  // The other tab has a window of its own.
  compareWith(customizer()->comboBoxPreset->itemText(0));
  QVERIFY(dialog() != compare);
  window->activeEditor->setContentModified(false);
  window->tabManager->closeCurrentTab();
  QCOMPARE(customizer(), first);
  QVERIFY(compare->isVisible());
  QCOMPARE(rows()[0], "*width: 20 > 30");
}

void TestComparePresets::isClosedWithTab()
{
  compareWith("b");
  QPointer<ParameterCompareDialog> compare = dialog();
  closeDesign();
  QVERIFY(!compare);
  openDesign(initialJson);
}
