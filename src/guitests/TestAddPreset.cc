#include "TestAddPreset.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTimer>

// "removed" isn't a parameter of the design, and "a" has no values for its other parameters.
static const QByteArray initialJson = R"({"fileFormatVersion": "1", "parameterSets": {
  "a": {"width": "2e1", "removed": "5"}, "b": {"width": "30"}}})";

void TestAddPreset::add(const QString& name, QMessageBox::StandardButton answer)
{
  DialogResponder dialogs;
  dialogs.expectTextInput(name);
  if (answer != QMessageBox::NoButton) dialogs.expectMessageBox(answer);
  const QString oldName = selectedPreset();
  customizer()->addButton->click();
  QVERIFY(dialogs.done());
  if (answer != QMessageBox::NoButton) {
    QVERIFY(dialogs.text().contains("\"" + oldName + "\""));
    QCOMPARE(dialogs.defaultButton(), QMessageBox::Yes);
  }
  QCOMPARE(selectedPreset(), name);
}

void TestAddPreset::revertsOldPreset()
{
  openDesign(initialJson);
  selectPreset("a");
  width()->setValue(25);
  add("new", QMessageBox::Yes);
  QCOMPARE(width()->value(), 25.0);
  QCOMPARE(presets(), QStringList({"a", "b", "new"}));
  QVERIFY(tabMarkedModified());
  QCOMPARE(widthOf("a"), 20.0);
  QCOMPARE(widthOf("new"), 25.0);
}

void TestAddPreset::keepsOldPreset()
{
  openDesign(initialJson);
  selectPreset("a");
  width()->setValue(25);
  add("new", QMessageBox::No);
  QCOMPARE(width()->value(), 25.0);
  QCOMPARE(widthOf("a"), 25.0);
  QCOMPARE(widthOf("new"), 25.0);
}

void TestAddPreset::dismissingKeepsOldPreset_data()
{
  QTest::addColumn<bool>("escape");
  QTest::newRow("escape key") << true;
  QTest::newRow("close window") << false;
}

void TestAddPreset::dismissingKeepsOldPreset()
{
  QFETCH(bool, escape);
  openDesign(initialJson);
  selectPreset("a");
  width()->setValue(25);

  int questions = 0;
  QTimer timer;
  connect(&timer, &QTimer::timeout, [&]() {
    QWidget *dialog = QApplication::activeModalWidget();
    if (auto *input = qobject_cast<QInputDialog *>(dialog)) {
      input->setTextValue("new");
      input->accept();
    } else if (dialog) {
      questions++;
      if (escape) QTest::keyClick(dialog, Qt::Key_Escape);
      else dialog->close();
    }
  });
  timer.start(10);
  customizer()->addButton->click();
  QCOMPARE(questions, 1);
  QCOMPARE(selectedPreset(), "new");
  QCOMPARE(widthOf("a"), 25.0);
  QCOMPARE(widthOf("new"), 25.0);
}

void TestAddPreset::doesNotAskIfUnchanged()
{
  openDesign(initialJson);
  selectPreset("a");
  add("new");
  QCOMPARE(widthOf("new"), 20.0);
  // Changes to another preset don't matter.
  width()->setValue(25);
  selectPreset("a");
  add("new 2");
}

void TestAddPreset::doesNotAskForDesignDefault()
{
  openDesign(initialJson);
  add("new");
  QCOMPARE(widthOf("new"), 10.0);
}

void TestAddPreset::cancellingChangesNothing()
{
  openDesign(initialJson);
  selectPreset("a");

  DialogResponder dialogs;
  dialogs.expectTextInputCancelled();
  customizer()->addButton->click();
  QVERIFY(dialogs.done());
  QVERIFY(!customizer()->isModified());

  width()->setValue(25);
  dialogs.expectTextInputCancelled();
  customizer()->addButton->click();
  QVERIFY(dialogs.done());
  QCOMPARE(presets(), QStringList({"a", "b"}));
  QCOMPARE(selectedPreset(), "a");
  QCOMPARE(width()->value(), 25.0);
}

void TestAddPreset::comparesValuesNotSpelling()
{
  openDesign(initialJson);
  selectPreset("a");
  // This replaces "2e1" by "20".
  width()->setValue(25);
  width()->setValue(20);
  add("new");
}

void TestAddPreset::savedValuesAreTheBaseline()
{
  openDesign(initialJson);
  selectPreset("a");
  width()->setValue(25);
  QVERIFY(window->tabManager->save(window->activeEditor));
  QVERIFY(!readJson().contains("removed"));
  add("new");
  selectPreset("a");
  width()->setValue(26);

  const QString path = dir->filePath("other.scad");
  QVERIFY(window->tabManager->saveAs(window->activeEditor, path));
  add("new 2");
  selectPreset("a");
  width()->setValue(27);
  add("new 3", QMessageBox::Yes);
  QCOMPARE(widthOf("a"), 26.0);
}

void TestAddPreset::failedSaveIsNotTheBaseline()
{
  openDesign(initialJson);
  selectPreset("a");
  width()->setValue(25);
  customizer()->saveFile(dir->filePath("no such folder/design.scad"));
  add("new", QMessageBox::Yes);
  QCOMPARE(widthOf("a"), 20.0);
}

void TestAddPreset::backupIsNotTheBaseline()
{
  openDesign(initialJson);
  selectPreset("a");
  width()->setValue(25);
  const QString backup = dir->filePath("backup.scad");
  customizer()->saveBackupFile(backup);
  QVERIFY(QFile::exists(dir->filePath("backup.json")));
  customizer()->removeBackupFile(backup);
  add("new", QMessageBox::Yes);
  QCOMPARE(widthOf("a"), 20.0);
}

void TestAddPreset::presetThatWasNeverSaved()
{
  openDesign(initialJson);
  selectPreset("a");
  add("new");
  width()->setValue(25);
  add("new 2", QMessageBox::Yes);
  QCOMPARE(widthOf("new"), 20.0);
  QCOMPARE(widthOf("new 2"), 25.0);

  // Changing the design default creates a preset from it.
  selectPreset("");
  width()->setValue(15);
  const QString created = selectedPreset();
  QCOMPARE(customizer()->comboBoxPreset->currentIndex(), 5);
  add("new 3", QMessageBox::Yes);
  QCOMPARE(widthOf(created), 10.0);
  QCOMPARE(widthOf("new 3"), 15.0);
}

void TestAddPreset::survivesRenameAndDelete()
{
  openDesign(initialJson);
  selectPreset("b");
  width()->setValue(35);
  selectPreset("a");
  customizer()->deleteButton->click();
  QCOMPARE(presets(), QStringList({"b"}));
  selectPreset("b");
  QTest::keyClicks(customizer()->comboBoxPreset->lineEdit(), "2");
  QCOMPARE(presets(), QStringList({"b2"}));

  add("new", QMessageBox::Yes);
  QCOMPARE(presets(), QStringList({"b2", "new"}));
  QCOMPARE(widthOf("b2"), 30.0);
}
