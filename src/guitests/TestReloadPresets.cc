#include "TestReloadPresets.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QPushButton>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>

#include "gui/MainWindow.h"

static const QByteArray initialJson = R"({"fileFormatVersion": "1", "parameterSets": {
  "a": {"width": "20"}, "b": {"width": "30"}}})";
static const QByteArray changedJson = R"({"fileFormatVersion": "1", "parameterSets": {
  "a": {"width": "21"}, "b": {"width": "31"}, "c": {"width": "41"}}})";

QPushButton *TestReloadPresets::reloadButton() const
{
  return customizer()->findChild<QPushButton *>("reloadButton");
}

void TestReloadPresets::loadsExternalChanges()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  QCOMPARE(widthOf("b"), 30.0);

  writeJson(changedJson);
  // Reloading the design leaves the presets alone.
  window->actionReloadRenderPreview();
  QTRY_VERIFY(!GuiLocker::isLocked());
  QCOMPARE(width()->value(), 30.0);

  // There are no unsaved changes, so it doesn't ask.
  DialogResponder dialogs;
  reloadButton()->click();
  QVERIFY(dialogs.done());
  QCOMPARE(selectedPreset(), "b");
  QCOMPARE(width()->value(), 31.0);
  QCOMPARE(presets(), QStringList({"a", "b", "c"}));
  QVERIFY(!customizer()->isModified());
  QVERIFY(!tabMarkedModified());
  QCOMPARE(widthOf("a"), 21.0);
  QCOMPARE(widthOf("c"), 41.0);
}

void TestReloadPresets::previewsIfAutomatic()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  selectPreset("a");
  QSignalSpy previews(customizer(), &ParameterWidget::parametersChanged);

  reloadButton()->click();
  QCOMPARE(previews.count(), 0);

  customizer()->checkBoxAutoPreview->setChecked(true);
  previews.clear();
  reloadButton()->click();
  QCOMPARE(previews.count(), 1);
}

void TestReloadPresets::followsSelectedPresetByName()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  selectPreset("a");
  writeJson(R"({"parameterSets": {"c": {"width": "41"}, "b": {}, "a": {"width": "21"}}})");
  reloadButton()->click();
  QCOMPARE(selectedPreset(), "a");
  QCOMPARE(customizer()->comboBoxPreset->currentIndex(), 3);
  QCOMPARE(width()->value(), 21.0);
}

void TestReloadPresets::fallsBackToDesignDefault()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  selectPreset("b");
  writeJson(R"({"parameterSets": {"a": {"width": "21"}}})");
  reloadButton()->click();
  QCOMPARE(customizer()->comboBoxPreset->currentIndex(), 0);
  QCOMPARE(width()->value(), 10.0);
  QCOMPARE(presets(), QStringList({"a"}));
  QVERIFY(!customizer()->deleteButton->isEnabled());

  selectPreset("a");
  writeJson(R"({"parameterSets": {}})");
  reloadButton()->click();
  QCOMPARE(customizer()->comboBoxPreset->currentIndex(), 0);
  QCOMPARE(presets(), QStringList());
}

void TestReloadPresets::invalidValueFallsBackToDesignDefault()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  selectPreset("a");
  writeJson(R"({"parameterSets": {"a": {"width": "wide"}}})");
  reloadButton()->click();
  QCOMPARE(selectedPreset(), "a");
  QCOMPARE(width()->value(), 10.0);
}

void TestReloadPresets::loadsFileCreatedAfterOpening()
{
  openDesign("");
  QVERIFY(reloadButton());
  QCOMPARE(presets(), QStringList());
  writeJson(initialJson);
  reloadButton()->click();
  QCOMPARE(presets(), QStringList({"a", "b"}));
  QCOMPARE(customizer()->comboBoxPreset->currentIndex(), 0);
}

void TestReloadPresets::asksBeforeDiscardingChanges()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  selectPreset("a");
  width()->setValue(25);
  QVERIFY(tabMarkedModified());
  writeJson(changedJson);

  DialogResponder dialogs;
  dialogs.expectMessageBox(QMessageBox::Cancel);
  reloadButton()->click();
  QVERIFY(dialogs.done());
  QCOMPARE(dialogs.defaultButton(), QMessageBox::Cancel);
  QCOMPARE(width()->value(), 25.0);
  QCOMPARE(presets(), QStringList({"a", "b"}));
  QVERIFY(tabMarkedModified());

  dialogs.expectMessageBox(QMessageBox::Discard);
  reloadButton()->click();
  QVERIFY(dialogs.done());
  QCOMPARE(selectedPreset(), "a");
  QCOMPARE(width()->value(), 21.0);
  QCOMPARE(presets(), QStringList({"a", "b", "c"}));
  QVERIFY(!customizer()->isModified());
  QVERIFY(!tabMarkedModified());
}

void TestReloadPresets::keepsPresetsIfFileIsInvalid_data()
{
  QTest::addColumn<QByteArray>("json");
  QTest::newRow("truncated") << changedJson.left(changedJson.size() / 2);
  QTest::newRow("empty") << QByteArray();
  QTest::newRow("no parameterSets") << QByteArray("{}");
}

void TestReloadPresets::keepsPresetsIfFileIsInvalid()
{
  QFETCH(QByteArray, json);
  openDesign(initialJson);
  QVERIFY(reloadButton());
  selectPreset("a");
  width()->setValue(25);
  writeJson(json);

  // It doesn't ask to discard changes that it isn't going to discard.
  DialogResponder dialogs;
  dialogs.expectMessageBox(QMessageBox::Ok);
  reloadButton()->click();
  QVERIFY(dialogs.done());
  QVERIFY(dialogs.text().contains(jsonFile()));
  QCOMPARE(presets(), QStringList({"a", "b"}));
  QCOMPARE(selectedPreset(), "a");
  QCOMPARE(width()->value(), 25.0);
  QVERIFY(tabMarkedModified());

  // Like after opening an unreadable file, saving asks before overwriting it.
  dialogs.expectMessageBox(QMessageBox::Cancel);
  customizer()->saveFile(scadFile());
  QVERIFY(dialogs.done());
  QCOMPARE(readJson(), json);

  // That's no longer needed once the file has been repaired and reloaded.
  writeJson(changedJson);
  dialogs.expectMessageBox(QMessageBox::Discard);
  reloadButton()->click();
  QCOMPARE(width()->value(), 21.0);
  customizer()->saveFile(scadFile());
  QVERIFY(dialogs.done());
}

void TestReloadPresets::keepsPresetsIfFileIsMissing()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  selectPreset("b");
  QVERIFY(QFile::remove(jsonFile()));

  DialogResponder dialogs;
  dialogs.expectMessageBox(QMessageBox::Ok);
  reloadButton()->click();
  QVERIFY(dialogs.done());
  QVERIFY(dialogs.text().contains(jsonFile()));
  QCOMPARE(presets(), QStringList({"a", "b"}));
  QCOMPARE(selectedPreset(), "b");
  QCOMPARE(width()->value(), 30.0);
}

void TestReloadPresets::disabledUntilDesignIsSaved()
{
  openDesign(initialJson);
  QVERIFY(reloadButton());
  QVERIFY(reloadButton()->isEnabled());

  window->tabManager->createTab("");
  QVERIFY(window->activeEditor->filepath.isEmpty());
  QVERIFY(!reloadButton()->isEnabled());

  const QString path = dir->filePath("other.scad");
  QVERIFY(window->tabManager->saveAs(window->activeEditor, path));
  QVERIFY(reloadButton()->isEnabled());
  window->tabManager->closeCurrentTab();
}
