#pragma once

#include <QByteArray>
#include <QDialog>
#include <QMessageBox>
#include <QString>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>
#include <list>
#include <memory>
#include <vector>

#include "UXTest.h"
#include "gui/parameter/ParameterWidget.h"

// Answers the modal dialogs that are opened while this object exists, in the
// order in which they are expected. Any other dialog is dismissed, so that it
// can't block the test, and makes done() return false.
class DialogResponder
{
public:
  DialogResponder();

  void expectMessageBox(QMessageBox::StandardButton answer);
  void expectTextInput(const QString& text);
  void expectTextInputCancelled();

  // True if exactly the expected dialogs were opened.
  [[nodiscard]] bool done() const { return expected.empty() && !unexpected; }
  // The default button and the text of the last message box.
  [[nodiscard]] QMessageBox::StandardButton defaultButton() const { return lastDefaultButton; }
  [[nodiscard]] QString text() const { return lastText; }

private:
  void respond();

  // Returns false if it can't handle the dialog.
  std::list<std::function<bool(QDialog *)>> expected;
  bool unexpected = false;
  QMessageBox::StandardButton lastDefaultButton = QMessageBox::NoButton;
  QString lastText;
  QTimer timer;
};

// Base class for tests of the customizer's parameter sets (presets).
// Every test gets a design and a json file of its own in a temporary folder.
class CustomizerTest : public UXTest
{
  Q_OBJECT;

protected:
  // Opens a design with the parameters width = 10, label = "none" and size = [1, 2].
  void openDesign(const QByteArray& json);
  void closeDesign();
  void writeJson(const QByteArray& json) const;
  [[nodiscard]] QByteArray readJson() const;
  [[nodiscard]] QString scadFile() const { return dir->filePath("design.scad"); }
  [[nodiscard]] QString jsonFile() const { return dir->filePath("design.json"); }

  [[nodiscard]] ParameterWidget *customizer() const { return window->activeEditor->parameterWidget; }
  [[nodiscard]] QStringList presets() const;
  [[nodiscard]] QString selectedPreset() const { return customizer()->comboBoxPreset->currentText(); }
  void selectPreset(const QString& name) const;
  // The spinbox of the parameter "width".
  [[nodiscard]] QDoubleSpinBox *width() const;
  [[nodiscard]] double widthOf(const QString& preset) const;
  [[nodiscard]] bool tabMarkedModified() const;

  std::unique_ptr<QTemporaryDir> dir;
};
