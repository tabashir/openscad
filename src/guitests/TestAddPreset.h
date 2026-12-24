#pragma once
#include "CustomizerTest.h"

class TestAddPreset : public CustomizerTest
{
  Q_OBJECT;
private slots:
  void cleanup() { closeDesign(); }
  void revertsOldPreset();
  void keepsOldPreset();
  void dismissingKeepsOldPreset_data();
  void dismissingKeepsOldPreset();
  void doesNotAskIfUnchanged();
  void doesNotAskForDesignDefault();
  void cancellingChangesNothing();
  void comparesValuesNotSpelling();
  void savedValuesAreTheBaseline();
  void failedSaveIsNotTheBaseline();
  void backupIsNotTheBaseline();
  void presetThatWasNeverSaved();
  void survivesRenameAndDelete();

private:
  // Clicks the add button. Expects the question about the old preset if there is an answer to it.
  void add(const QString& name, QMessageBox::StandardButton answer = QMessageBox::NoButton);
};
