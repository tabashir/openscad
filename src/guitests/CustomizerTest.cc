#include "CustomizerTest.h"

#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QInputDialog>
#include <QPushButton>
#include <QStringList>
#include <QTabWidget>
#include <QTest>

#include "gui/parameter/ParameterSpinBox.h"

DialogResponder::DialogResponder()
{
  QObject::connect(&timer, &QTimer::timeout, [this]() { respond(); });
  timer.start(10);
}

void DialogResponder::expectMessageBox(QMessageBox::StandardButton answer)
{
  expected.emplace_back([this, answer](QDialog *dialog) {
    auto *box = qobject_cast<QMessageBox *>(dialog);
    if (!box || !box->button(answer)) return false;
    lastDefaultButton = box->standardButton(box->defaultButton());
    lastText = box->text() + "\n" + box->informativeText();
    box->button(answer)->click();
    return true;
  });
}

void DialogResponder::expectTextInput(const QString& text)
{
  expected.emplace_back([text](QDialog *dialog) {
    auto *input = qobject_cast<QInputDialog *>(dialog);
    if (!input) return false;
    input->setTextValue(text);
    input->accept();
    return true;
  });
}

void DialogResponder::expectTextInputCancelled()
{
  expected.emplace_back([](QDialog *dialog) {
    auto *input = qobject_cast<QInputDialog *>(dialog);
    if (!input) return false;
    input->reject();
    return true;
  });
}

void DialogResponder::respond()
{
  auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
  if (!dialog) return;

  if (!expected.empty()) {
    const auto answer = expected.front();
    expected.pop_front();
    if (answer(dialog)) return;
  }
  qWarning("Unexpected dialog: %s", qPrintable(dialog->metaObject()->className()));
  unexpected = true;
  dialog->reject();
}

void CustomizerTest::openDesign(const QByteArray& json)
{
  // Tabs can't be closed and previews don't start while another preview is running.
  QTRY_VERIFY(!GuiLocker::isLocked());
  restoreWindowInitialState();
  dir = std::make_unique<QTemporaryDir>();

  QFile file(scadFile());
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("width = 10;\nlabel = \"none\";\nsize = [1, 2];\ncube(width);\n");
  file.close();
  if (!json.isEmpty()) writeJson(json);

  window->tabManager->open(scadFile());
  QCOMPARE(window->activeEditor->filepath, scadFile());
  // Previews are only wanted where a test asks for them.
  customizer()->checkBoxAutoPreview->setChecked(false);
}

void CustomizerTest::closeDesign()
{
  QTRY_VERIFY(!GuiLocker::isLocked());
  // Don't ask to save the changes.
  customizer()->setModified(false);
  window->activeEditor->setContentModified(false);
  const auto tabs = window->tabManager->count();
  window->tabManager->closeCurrentTab();
  QCOMPARE(window->tabManager->count(), tabs - 1);
  dir.reset();
}

void CustomizerTest::writeJson(const QByteArray& json) const
{
  QFile file(jsonFile());
  QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  file.write(json);
}

QByteArray CustomizerTest::readJson() const
{
  QFile file(jsonFile());
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QStringList CustomizerTest::presets() const
{
  QStringList names;
  for (int i = 1; i < customizer()->comboBoxPreset->count(); i++) {
    names << customizer()->comboBoxPreset->itemText(i);
  }
  return names;
}

void CustomizerTest::selectPreset(const QString& name) const
{
  QComboBox *box = customizer()->comboBoxPreset;
  const int index = name.isEmpty() ? 0 : box->findText(name, Qt::MatchExactly);
  QVERIFY(index >= 0);
  box->setCurrentIndex(index);
  emit box->activated(index);
}

QDoubleSpinBox *CustomizerTest::width() const
{
  for (auto *widget : customizer()->findChildren<ParameterSpinBox *>()) {
    if (widget->getParameter()->name() == "width") return widget->findChild<QDoubleSpinBox *>();
  }
  return nullptr;
}

// Selects the preset and leaves it selected.
double CustomizerTest::widthOf(const QString& preset) const
{
  selectPreset(preset);
  return width()->value();
}

bool CustomizerTest::tabMarkedModified() const
{
  auto *tabs = qobject_cast<QTabWidget *>(window->tabManager->getTabContent());
  return tabs && tabs->tabText(tabs->currentIndex()).endsWith("*");
}
