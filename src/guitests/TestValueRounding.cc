#include "TestValueRounding.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSlider>
#include <QString>
#include <QTest>
#include <vector>

#include "core/customizer/ParameterObject.h"
#include "gui/parameter/ParameterSlider.h"
#include "gui/parameter/ParameterSpinBox.h"
#include "gui/parameter/ParameterVector.h"

void TestValueRounding::openParameter(const QByteArray& source, const QByteArray& presetValue)
{
  QTRY_VERIFY(!GuiLocker::isLocked());
  restoreWindowInitialState();
  dir = std::make_unique<QTemporaryDir>();

  QFile file(scadFile());
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("x = " + source + "\n");
  file.close();
  writeJson(R"({"parameterSets": {"a": {"x": ")" + presetValue + R"("}}})");

  window->tabManager->open(scadFile());
  customizer()->checkBoxAutoPreview->setChecked(false);
}

void TestValueRounding::selectAndVisit(QDoubleSpinBox *box)
{
  selectPreset("a");
  QTest::keyClick(box, Qt::Key_Return);
}

QString TestValueRounding::savedValue()
{
  if (!window->tabManager->save(window->activeEditor)) return {};
  const auto root = QJsonDocument::fromJson(readJson()).object();
  return root["parameterSets"].toObject()["a"].toObject()["x"].toString();
}

void TestValueRounding::selectingKeepsNumber_data()
{
  QTest::addColumn<QByteArray>("source");
  QTest::addColumn<QByteArray>("preset");
  QTest::addColumn<int>("decimals");
  QTest::newRow("integer default") << QByteArray("10;") << QByteArray("20.25") << 2;
  QTest::newRow("integer preset") << QByteArray("10;") << QByteArray("20") << 0;
  QTest::newRow("negative") << QByteArray("10;") << QByteArray("-0.5") << 1;
  QTest::newRow("0.57") << QByteArray("0.57;") << QByteArray("0.57") << 2;
  QTest::newRow("0.57 for integer default") << QByteArray("10;") << QByteArray("0.57") << 2;
  QTest::newRow("fewer decimals") << QByteArray("0.57;") << QByteArray("3") << 2;
  QTest::newRow("small") << QByteArray("10;") << QByteArray("1e-9") << 9;
  QTest::newRow("large") << QByteArray("10;") << QByteArray("123456789.125") << 3;
  QTest::newRow("very large") << QByteArray("10;") << QByteArray("1e+30") << 0;
  // Only 7 digits are shown, but all are kept.
  QTest::newRow("many digits") << QByteArray("10;") << QByteArray("0.3333333333333333") << 7;
  QTest::newRow("step") << QByteArray("10; // .5") << QByteArray("20.25") << 2;
}

void TestValueRounding::selectingKeepsNumber()
{
  QFETCH(QByteArray, source);
  QFETCH(QByteArray, preset);
  QFETCH(int, decimals);
  openParameter(source, preset);
  auto *widget = customizer()->findChild<ParameterSpinBox *>();
  QVERIFY(widget);
  auto *box = widget->findChild<QDoubleSpinBox *>();
  const auto *parameter = static_cast<NumberParameter *>(widget->getParameter());

  selectAndVisit(box);
  QVERIFY(!tabMarkedModified());
  QVERIFY(parameter->value == preset.toDouble());
  QCOMPARE(box->decimals(), decimals);
  QVERIFY(qAbs(box->value() - preset.toDouble()) < 1e-7 * qAbs(preset.toDouble()));
  QCOMPARE(savedValue(), QString(preset));
}

void TestValueRounding::editingFractionalNumber()
{
  openParameter("10;", "20.25");
  auto *box = customizer()->findChild<ParameterSpinBox *>()->findChild<QDoubleSpinBox *>();
  selectAndVisit(box);

  // The step still comes from the design.
  box->stepUp();
  QVERIFY(tabMarkedModified());
  QCOMPARE(savedValue(), "21.25");
  QVERIFY(!tabMarkedModified());

  box->selectAll();
  QTest::keyClicks(box, "30");
  QTest::keyClick(box, Qt::Key_Return);
  QVERIFY(tabMarkedModified());
  QCOMPARE(savedValue(), "30");
}

void TestValueRounding::decimalsFollowSelectedPreset()
{
  openParameter("0.57;", "0.5775");
  auto *box = customizer()->findChild<ParameterSpinBox *>()->findChild<QDoubleSpinBox *>();
  QCOMPARE(box->decimals(), 2);
  QCOMPARE(box->singleStep(), 0.01);
  selectPreset("a");
  QCOMPARE(box->decimals(), 4);
  QCOMPARE(box->singleStep(), 0.01);
  selectPreset("");
  QCOMPARE(box->decimals(), 2);
  QCOMPARE(customizer()->comboBoxPreset->currentIndex(), 0);
  QVERIFY(!tabMarkedModified());
}

void TestValueRounding::rebuildingWidgetsKeepsNumber()
{
  openParameter("0.123456789;", "0.987654321");
  selectPreset("a");
  customizer()->comboBoxDetails->setCurrentIndex(1);
  auto *widget = customizer()->findChild<ParameterSpinBox *>();
  QVERIFY(static_cast<NumberParameter *>(widget->getParameter())->value == 0.987654321);
  QVERIFY(!tabMarkedModified());
}

void TestValueRounding::editingVectorKeepsOtherNumbers()
{
  openParameter("[10, 20, 30];", "[20.25, 0.123456789, 5]");
  auto *widget = customizer()->findChild<ParameterVector *>();
  QVERIFY(widget);
  const auto boxes = widget->findChildren<QDoubleSpinBox *>();
  const auto& value = static_cast<VectorParameter *>(widget->getParameter())->value;

  selectAndVisit(boxes[0]);
  QVERIFY(!tabMarkedModified());
  QVERIFY(value == std::vector<double>({20.25, 0.123456789, 5}));
  QCOMPARE(boxes[0]->value(), 20.25);
  QCOMPARE(boxes[1]->value(), 0.1234568);
  QCOMPARE(boxes[2]->decimals(), 0);

  boxes[2]->stepUp();
  QVERIFY(tabMarkedModified());
  QVERIFY(value == std::vector<double>({20.25, 0.123456789, 6}));
}

void TestValueRounding::limitsStillApply()
{
  // With only a maximum, the minimum is 0.
  openParameter("5; // [10]", "-5");
  selectPreset("a");
  QVERIFY(tabMarkedModified());
  QCOMPARE(savedValue(), "0");
  closeDesign();

  openParameter("[5, 5]; // [10]", "[-5, 5]");
  selectPreset("a");
  QVERIFY(!tabMarkedModified());
  customizer()->findChild<ParameterVector *>()->findChildren<QDoubleSpinBox *>()[1]->stepUp();
  QCOMPARE(savedValue(), "[0, 6]");
}

void TestValueRounding::selectingKeepsSliderValue_data()
{
  QTest::addColumn<QByteArray>("preset");
  // 3 * 0.1 isn't exactly 0.3
  for (const char *value : {"0.1", "0.3", "0.6", "0.7", "0.9"}) {
    QTest::newRow(value) << QByteArray(value);
  }
}

void TestValueRounding::selectingKeepsSliderValue()
{
  QFETCH(QByteArray, preset);
  openParameter("0.5; // [0:0.1:1]", preset);
  auto *widget = customizer()->findChild<ParameterSlider *>();
  QVERIFY(widget);
  auto *box = widget->findChild<QDoubleSpinBox *>();

  selectAndVisit(box);
  QVERIFY(!tabMarkedModified());
  QCOMPARE(box->value(), preset.toDouble());
  QCOMPARE(savedValue(), QString(preset));

  auto *slider = widget->findChild<QSlider *>();
  slider->setValue(slider->value() - 1);
  QVERIFY(tabMarkedModified());
  QCOMPARE(box->value(), preset.toDouble() - 0.1);
}
