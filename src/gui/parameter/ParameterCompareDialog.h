#pragma once

#include <QDialog>
#include <QString>

class ParameterWidget;
class QComboBox;
class QLabel;
class QPushButton;
class QTreeWidget;

// Shows which parameters differ between the current preset and another one, and
// copies the values that the user selects to the current one.
class ParameterCompareDialog : public QDialog
{
  Q_OBJECT

public:
  explicit ParameterCompareDialog(ParameterWidget *parameterWidget);

private:
  void refresh();
  void updateButtons();
  void setAllChecked(bool checked);
  void copyChecked();

  ParameterWidget *parameterWidget;
  // The names of the compared presets.
  QString currentName;
  QString otherName;

  QLabel *currentLabel;
  QComboBox *otherComboBox;
  QTreeWidget *table;
  QLabel *statusLabel;
  QPushButton *allButton;
  QPushButton *noneButton;
  QPushButton *copyButton;
};
