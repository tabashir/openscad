#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>

#include "CustomizerTest.h"

class ParameterCompareDialog;
class QComboBox;
class QPushButton;
class QTreeWidget;

class TestComparePresets : public CustomizerTest
{
  Q_OBJECT;
private slots:
  void init();
  void cleanup() { closeDesign(); }
  void showsDifferences();
  void showsNoDifferences();
  void copiesSelected_data();
  void copiesSelected();
  void copyingIsLikeOneEdit();
  void copiesMissingAndInvalidValues();
  void keepsExactValues();
  void copyingToDesignDefaultCreatesPreset();
  void worksWithKeyboard();
  void followsCurrentPreset();
  void followsEditsAndKeepsSelection();
  void followsRenaming();
  void followsDeletion();
  void followsReloading();
  void followsReverting();
  void followsDesignChange();
  void isDisabledWithCustomizer();
  void belongsToTab();
  void isClosedWithTab();

private:
  // Opens the window, and compares with the preset.
  void compareWith(const QString& name);
  void selectOther(const QString& name);
  void check(const QStringList& names);
  void copy() { button("Copy to Current")->click(); }
  void preview(const QByteArray& source);

  [[nodiscard]] ParameterCompareDialog *dialog() const;
  [[nodiscard]] QComboBox *otherPreset() const;
  [[nodiscard]] QTreeWidget *table() const;
  [[nodiscard]] QPushButton *button(const QString& text) const;
  [[nodiscard]] QString status() const;
  // The rows as "name: current value > other value", with a "*" if selected.
  [[nodiscard]] QStringList rows() const;
};
