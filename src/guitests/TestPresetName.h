#pragma once
#include <functional>

#include "CustomizerTest.h"

class QInputDialog;
class QLineEdit;

class TestPresetName : public CustomizerTest
{
  Q_OBJECT;
private slots:
  void cleanup() { closeDesign(); }
  void suggestsName_data();
  void suggestsName();
  void suggestsNothingForDesignDefault();
  void typingEditsSuggestion();
  void showsEndOfLongName_data();
  void showsEndOfLongName();
  void cancellingChangesNothing();
  void trimsName();

private:
  // Opens a design with the presets, and selects the first one.
  void openPresets(const QStringList& names);
  // Clicks the add button, and calls the function when the dialog for the name is shown.
  void add(const std::function<void(QInputDialog *, QLineEdit *)>& respond);
};
