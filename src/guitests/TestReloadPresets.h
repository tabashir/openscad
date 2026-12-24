#pragma once
#include "CustomizerTest.h"

class TestReloadPresets : public CustomizerTest
{
  Q_OBJECT;
private slots:
  void cleanup() { closeDesign(); }
  void loadsExternalChanges();
  void previewsIfAutomatic();
  void followsSelectedPresetByName();
  void fallsBackToDesignDefault();
  void invalidValueFallsBackToDesignDefault();
  void loadsFileCreatedAfterOpening();
  void asksBeforeDiscardingChanges();
  void keepsPresetsIfFileIsInvalid_data();
  void keepsPresetsIfFileIsInvalid();
  void keepsPresetsIfFileIsMissing();
  void disabledUntilDesignIsSaved();

private:
  [[nodiscard]] QPushButton *reloadButton() const;
};
