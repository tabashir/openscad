#include "gui/parameter/ParameterCompareDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QString>
#include <QStringList>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <set>
#include <string>

#include "core/customizer/ParameterObject.h"
#include "gui/parameter/ParameterWidget.h"
#include "gui/qtgettext.h"  // IWYU pragma: keep

namespace {

enum Column { NAME, GROUP, CURRENT_VALUE, OTHER_VALUE };

QString numberText(double value)
{
  return QString::number(value, 'g', QLocale::FloatingPointShortest);
}

QString valueText(const ParameterObject& parameter)
{
  switch (parameter.type()) {
  case ParameterObject::ParameterType::Bool:
    return static_cast<const BoolParameter&>(parameter).value ? "true" : "false";
  case ParameterObject::ParameterType::String:
    return "\"" + QString::fromStdString(static_cast<const StringParameter&>(parameter).value) + "\"";
  case ParameterObject::ParameterType::Number:
    return numberText(static_cast<const NumberParameter&>(parameter).value);
  case ParameterObject::ParameterType::Vector: {
    QStringList items;
    for (double item : static_cast<const VectorParameter&>(parameter).value) {
      items << numberText(item);
    }
    return "[" + items.join(", ") + "]";
  }
  case ParameterObject::ParameterType::Enum: {
    const auto& enumParameter = static_cast<const EnumParameter&>(parameter);
    return QString::fromStdString(enumParameter.items[enumParameter.valueIndex].key);
  }
  }
  return {};
}

}  // namespace

ParameterCompareDialog::ParameterCompareDialog(ParameterWidget *parameterWidget)
  : QDialog(parameterWidget), parameterWidget(parameterWidget)
{
  setAttribute(Qt::WA_DeleteOnClose);
  setWindowTitle(_("Compare Presets"));

  currentLabel = new QLabel(this);
  currentLabel->setTextFormat(Qt::PlainText);
  otherComboBox = new QComboBox(this);
  // Long names must not make the window wider.
  currentLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  otherComboBox->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  auto *form = new QFormLayout();
  form->addRow(_("Current preset:"), currentLabel);
  form->addRow(_("Compare with:"), otherComboBox);

  table = new QTreeWidget(this);
  table->setRootIsDecorated(false);
  table->setAlternatingRowColors(true);
  table->setHeaderLabels({_("Parameter"), _("Group"), _("Current value"), _("Other value")});

  statusLabel = new QLabel(this);
  statusLabel->setWordWrap(true);

  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
  allButton = buttons->addButton(_("Select All"), QDialogButtonBox::ActionRole);
  noneButton = buttons->addButton(_("Select None"), QDialogButtonBox::ActionRole);
  copyButton = buttons->addButton(_("Copy to Current"), QDialogButtonBox::ActionRole);
  // The return key must not copy or close by accident.
  for (auto *button : findChildren<QPushButton *>()) {
    button->setAutoDefault(false);
  }

  auto *layout = new QVBoxLayout(this);
  layout->addLayout(form);
  layout->addWidget(table);
  layout->addWidget(statusLabel);
  layout->addWidget(buttons);
  resize(700, 450);
  for (int column : {NAME, GROUP, CURRENT_VALUE}) {
    table->setColumnWidth(column, 165);
  }

  connect(parameterWidget, &ParameterWidget::setsChanged, this, &ParameterCompareDialog::refresh);
  connect(otherComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
    otherName = otherComboBox->currentText();
    table->clear();
    refresh();
  });
  connect(table, &QTreeWidget::itemChanged, this, &ParameterCompareDialog::updateButtons);
  connect(allButton, &QPushButton::clicked, this, [this]() { setAllChecked(true); });
  connect(noneButton, &QPushButton::clicked, this, [this]() { setAllChecked(false); });
  connect(copyButton, &QPushButton::clicked, this, &ParameterCompareDialog::copyChecked);
  connect(buttons, &QDialogButtonBox::rejected, this, &ParameterCompareDialog::reject);

  refresh();
}

void ParameterCompareDialog::refresh()
{
  const QComboBox *presets = parameterWidget->comboBoxPreset;
  const int current = presets->currentIndex();
  int other = otherComboBox->currentIndex();
  if (other != current && presets->itemText(other) != otherName) {
    // Presets were removed or reloaded. Only the current one can be renamed.
    other = presets->findText(otherName, Qt::MatchExactly | Qt::MatchCaseSensitive);
  }

  {
    const QSignalBlocker blocker(otherComboBox);
    otherComboBox->clear();
    auto *model = qobject_cast<QStandardItemModel *>(otherComboBox->model());
    for (int i = 0; i < presets->count(); i++) {
      otherComboBox->addItem(presets->itemText(i));
      model->item(i)->setEnabled(i != current);
    }
    otherComboBox->setCurrentIndex(other);
  }

  // Keep the selection while the same presets are compared.
  std::set<QString> checked;
  if (currentName == presets->currentText() && otherName == otherComboBox->currentText()) {
    for (int i = 0; i < table->topLevelItemCount(); i++) {
      const auto *item = table->topLevelItem(i);
      if (item->checkState(NAME) == Qt::Checked) checked.insert(item->text(NAME));
    }
  }
  currentName = presets->currentText();
  if (other >= 0) otherName = otherComboBox->currentText();
  currentLabel->setText(currentName);
  currentLabel->setToolTip(currentName);

  const QSignalBlocker blocker(table);
  table->clear();
  if (other >= 0 && other != current) {
    for (const auto& difference : parameterWidget->differencesTo(other)) {
      const auto& parameter = *difference.current;
      auto *item = new QTreeWidgetItem(
        table, {QString::fromStdString(parameter.name()), QString::fromStdString(parameter.group()),
                valueText(parameter), valueText(*difference.other)});
      item->setCheckState(NAME, checked.count(item->text(NAME)) ? Qt::Checked : Qt::Unchecked);
      for (int column = 0; column < table->columnCount(); column++) {
        item->setToolTip(column, item->text(column));
      }
    }
  }

  QStringList status;
  if (other < 0 || other == current) {
    status << _("Choose another preset to compare with.");
  } else if (table->topLevelItemCount() == 0) {
    status << _("There are no differences.");
  } else {
    status << QString(_("Parameters that differ: %1")).arg(table->topLevelItemCount());
    if (current == 0)
      status << _("Copying creates a new preset, as the design default can't be changed.");
  }
  statusLabel->setText(status.join("\n"));
  updateButtons();
}

void ParameterCompareDialog::updateButtons()
{
  int checked = 0;
  const int count = table->topLevelItemCount();
  for (int i = 0; i < count; i++) {
    if (table->topLevelItem(i)->checkState(NAME) == Qt::Checked) checked++;
  }
  allButton->setEnabled(checked < count);
  noneButton->setEnabled(checked > 0);
  copyButton->setEnabled(checked > 0);
}

void ParameterCompareDialog::setAllChecked(bool checked)
{
  for (int i = 0; i < table->topLevelItemCount(); i++) {
    table->topLevelItem(i)->setCheckState(NAME, checked ? Qt::Checked : Qt::Unchecked);
  }
}

void ParameterCompareDialog::copyChecked()
{
  std::set<std::string> names;
  for (int i = 0; i < table->topLevelItemCount(); i++) {
    const auto *item = table->topLevelItem(i);
    if (item->checkState(NAME) == Qt::Checked) names.insert(item->text(NAME).toStdString());
  }
  parameterWidget->copyValues(otherComboBox->currentIndex(), names);
}
