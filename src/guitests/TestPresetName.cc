#include "TestPresetName.h"

#include <QApplication>
#include <QComboBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTimer>

void TestPresetName::openPresets(const QStringList& names)
{
  QStringList sets;
  for (const auto& name : names) {
    sets << QString(R"("%1": {"width": "20"})").arg(name);
  }
  openDesign(
    QString(R"({"fileFormatVersion": "1", "parameterSets": {%1}})").arg(sets.join(", ")).toUtf8());
  QCOMPARE(presets(), names);
  customizer()->comboBoxPreset->setCurrentIndex(1);
  emit customizer() -> comboBoxPreset->activated(1);
}

void TestPresetName::add(const std::function<void(QInputDialog *, QLineEdit *)>& respond)
{
  int dialogs = 0;
  QTimer timer;
  connect(&timer, &QTimer::timeout, [&]() {
    if (auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) {
      dialogs++;
      respond(dialog, dialog->findChild<QLineEdit *>());
      if (dialog->isVisible()) dialog->reject();
    }
  });
  timer.start(10);
  customizer()->addButton->click();
  QCOMPARE(dialogs, 1);
}

void TestPresetName::suggestsName_data()
{
  QTest::addColumn<QStringList>("names");  // the first one is selected
  QTest::addColumn<QString>("suggestion");

  QTest::newRow("plain") << QStringList{"name"} << "name.1";
  QTest::newRow("with spaces") << QStringList{"my long name"} << "my long name.1";
  QTest::newRow("taken") << QStringList{"name", "name.1", "name.2"} << "name.3";
  QTest::newRow("gap") << QStringList{"name", "name.2"} << "name.1";
  QTest::newRow("counts up") << QStringList{"name.1"} << "name.2";
  QTest::newRow("counts up to free number") << QStringList{"name.1", "name.2", "name"} << "name.3";
  QTest::newRow("carry") << QStringList{"name.9"} << "name.10";
  QTest::newRow("leading zeros") << QStringList{"name.009"} << "name.010";
  QTest::newRow("decimal") << QStringList{"width 2.5"} << "width 2.5.1";
  QTest::newRow("after decimal") << QStringList{"width 2.5.1"} << "width 2.5.2";
  QTest::newRow("name ends in digit") << QStringList{"New set 1", "New set 1.1"} << "New set 1.2";
  QTest::newRow("copy of name that ends in digit") << QStringList{"box 20.1", "box 20"} << "box 20.2";
  QTest::newRow("not a number") << QStringList{"name.1a"} << "name.1a.1";
  QTest::newRow("too large") << QStringList{"name.99999999999999999999"}
                             << "name.99999999999999999999.1";
  QTest::newRow("only a suffix") << QStringList{".1"} << ".1.1";
  QTest::newRow("non-ASCII") << QStringList{QString::fromUtf8("Gehäuse größer 箱 🙂")}
                             << QString::fromUtf8("Gehäuse größer 箱 🙂.1");
  QTest::newRow("empty") << QStringList{""} << "";
}

void TestPresetName::suggestsName()
{
  QFETCH(QStringList, names);
  QFETCH(QString, suggestion);
  openPresets(names);

  add([&](QInputDialog *dialog, QLineEdit *edit) {
    QCOMPARE(dialog->textValue(), suggestion);
    // All of it can be edited, instead of being replaced by the first key.
    QVERIFY(!edit->hasSelectedText());
    QCOMPARE(edit->cursorPosition(), suggestion.size());
    dialog->accept();
  });
  QCOMPARE(selectedPreset(), suggestion);
  QCOMPARE(presets(), names + QStringList{suggestion});
}

void TestPresetName::suggestsNothingForDesignDefault()
{
  openPresets({"name"});
  selectPreset("");
  add([](QInputDialog *dialog, QLineEdit *) { QCOMPARE(dialog->textValue(), ""); });
}

void TestPresetName::typingEditsSuggestion()
{
  openPresets({"name"});
  add([](QInputDialog *dialog, QLineEdit *edit) {
    QTest::keyClick(edit, Qt::Key_Backspace);
    QTest::keyClicks(edit, "red");
    dialog->accept();
  });
  QCOMPARE(presets(), QStringList({"name", "name.red"}));
}

void TestPresetName::showsEndOfLongName_data()
{
  QTest::addColumn<int>("length");
  QTest::addColumn<bool>("completelyVisible");
  QTest::newRow("long") << 50 << true;
  QTest::newRow("very long") << 1000 << false;
}

void TestPresetName::showsEndOfLongName()
{
  QFETCH(int, length);
  QFETCH(bool, completelyVisible);
  const QString name = QString("preset ").repeated(length).left(length - 1) + "x";
  openPresets({name});

  add([&](QInputDialog *dialog, QLineEdit *edit) {
    QCOMPARE(dialog->textValue(), name + ".1");
    QVERIFY(!edit->hasSelectedText());
    edit->grab();  // it scrolls to the cursor when it's painted
    const QRect cursor = edit->inputMethodQuery(Qt::ImCursorRectangle).toRect();
    QVERIFY(edit->rect().contains(cursor.center()));
    QCOMPARE(edit->width() > edit->fontMetrics().horizontalAdvance(edit->text()), completelyVisible);
    QVERIFY(dialog->width() < 1000);
    dialog->accept();
  });
  QCOMPARE(selectedPreset(), name + ".1");
}

void TestPresetName::cancellingChangesNothing()
{
  openPresets({"name", "other"});
  add([](QInputDialog *dialog, QLineEdit *) { dialog->reject(); });
  QCOMPARE(presets(), QStringList({"name", "other"}));
  QCOMPARE(selectedPreset(), "name");
}

void TestPresetName::trimsName()
{
  openPresets({"name"});
  add([](QInputDialog *dialog, QLineEdit *edit) {
    edit->setText("  new  ");
    dialog->accept();
  });
  QCOMPARE(presets(), QStringList({"name", "new"}));
}
