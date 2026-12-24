#pragma once
#include "CustomizerTest.h"

class TestValueRounding : public CustomizerTest
{
  Q_OBJECT;
private slots:
  void cleanup() { closeDesign(); }
  void selectingKeepsNumber_data();
  void selectingKeepsNumber();
  void editingFractionalNumber();
  void decimalsFollowSelectedPreset();
  void rebuildingWidgetsKeepsNumber();
  void editingVectorKeepsOtherNumbers();
  void limitsStillApply();
  void selectingKeepsSliderValue_data();
  void selectingKeepsSliderValue();

private:
  // Opens a design with the preset "a", with the given value for its only parameter "x".
  void openParameter(const QByteArray& source, const QByteArray& presetValue);
  // Selects the preset and visits the box without changing anything.
  void selectAndVisit(QDoubleSpinBox *box);
  // Saves the design and returns the value of x in the preset.
  [[nodiscard]] QString savedValue();
};
