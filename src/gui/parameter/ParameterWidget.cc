/*
 *  OpenSCAD (www.openscad.org)
 *  Copyright (C) 2009-2014 Clifford Wolf <clifford@clifford.at> and
 *                          Marius Kintel <marius@kintel.net>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  As a special exception, you have permission to link this program
 *  with the CGAL library and distribute executables, as long as you
 *  follow the requirements of the GNU GPL in regard to all of the
 *  software in the executable aside from CGAL.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 */
#include "gui/parameter/ParameterWidget.h"

#include <QAction>
#include <QEvent>
#include <QInputDialog>
#include <QLayoutItem>
#include <QLineEdit>
#include <QMenu>
#include <QFile>
#include <QMessageBox>
#include <QRegularExpression>
#include <QString>
#include <QToolButton>
#include <QWidget>
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/customizer/ParameterObject.h"
#include "gui/Preferences.h"
#include "gui/parameter/GroupWidget.h"
#include "gui/parameter/ParameterCheckBox.h"
#include "gui/parameter/ParameterComboBox.h"
#include "gui/parameter/ParameterCompareDialog.h"
#include "gui/parameter/ParameterSlider.h"
#include "gui/parameter/ParameterSpinBox.h"
#include "gui/parameter/ParameterText.h"
#include "gui/parameter/ParameterVector.h"
#include "gui/parameter/ParameterVirtualWidget.h"

ParameterWidget::ParameterWidget(QWidget *parent) : QWidget(parent)
{
  setupUi(this);
  scrollAreaWidgetContents->layout()->setAlignment(Qt::AlignTop);

  autoPreviewTimer.setInterval(1000);
  autoPreviewTimer.setSingleShot(true);

  connect(&autoPreviewTimer, &QTimer::timeout, this, &ParameterWidget::emitParametersChanged);
  // connect(comboBoxPreset, &QComboBox::editTextChanged, this, &ParameterWidget::onSetNameChanged);

  auto *customizer_menu = new QMenu(this);
  parameterMenuButton->setMenu(customizer_menu);

  QAction *collapseAction = customizer_menu->addAction(_("Collapse All"));
  connect(collapseAction, &QAction::triggered, this, &ParameterWidget::onCollapseAll);

  QAction *expandAction = customizer_menu->addAction(_("Expand All"));
  connect(expandAction, &QAction::triggered, this, &ParameterWidget::onExpandAll);

  QAction *compareAction = customizer_menu->addAction(_("Compare Presets..."));
  connect(compareAction, &QAction::triggered, this, &ParameterWidget::onCompare);

  QString fontfamily = GlobalPreferences::inst()->getValue("advanced/customizerFontFamily").toString();
  uint fontsize = GlobalPreferences::inst()->getValue("advanced/customizerFontSize").toUInt();
  setFontFamilySize(fontfamily, fontsize);

  connect(GlobalPreferences::inst(), &Preferences::customizerFontChanged, this,
          &ParameterWidget::setFontFamilySize);
}

// Can only be called before the initial setParameters().
void ParameterWidget::readFile(const QString& scadFile)
{
  assert(sets.empty());
  assert(parameters.empty());
  assert(widgets.empty());

  setCurrentScadFile(scadFile);
  QString jsonFile = getJsonFile(scadFile);
  if (!std::filesystem::exists(jsonFile.toStdString()) || this->sets.readFile(jsonFile.toStdString())) {
    this->invalidJsonFile = QString();
  } else {
    this->invalidJsonFile = jsonFile;
  }

  for (const auto& set : this->sets) {
    comboBoxPreset->addItem(QString::fromStdString(set.name()));
  }
}

// Write the json file if the parameter sets are not empty.
// This prevents creating unnecessary json files.
// If there are no parameter sets, remove a json file left over from earlier
// saves, so that deleted parameter sets don't come back on the next load.
// If the existing json file could not be read, ask before overwriting or
// deleting it.
void ParameterWidget::saveFile(const QString& scadFile)
{
  setCurrentScadFile(scadFile);
  QString jsonFile = getJsonFile(scadFile);
  if (jsonFile == this->invalidJsonFile) {
    if (sets.empty()) {
      QMessageBox deleteBox;
      deleteBox.setWindowTitle(_("Deleting last preset"));
      deleteBox.setText(QString(_("%1 was found, but was unreadable. Do you want to delete %1?"))
                          .arg(this->invalidJsonFile));
      deleteBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
      deleteBox.setDefaultButton(QMessageBox::No);
      if (deleteBox.exec() != QMessageBox::Yes) {
        return;
      }
    } else {
      QMessageBox overwriteBox;
      overwriteBox.setWindowTitle(_("Saving presets"));
      overwriteBox.setText(QString(_("%1 was found, but was unreadable. Do you want to overwrite %1?"))
                             .arg(this->invalidJsonFile));
      overwriteBox.setStandardButtons(QMessageBox::Save | QMessageBox::Cancel);
      overwriteBox.setDefaultButton(QMessageBox::Cancel);
      if (overwriteBox.exec() == QMessageBox::Cancel) {
        return;
      }
    }
    // The unreadable file is about to be replaced or removed, don't ask again.
    this->invalidJsonFile.clear();
  }

  if (sets.empty()) {
    ParameterSets::removeFile(jsonFile.toStdString());
    return;
  }

  cleanSets();
  if (sets.writeFile(jsonFile.toStdString())) {
    for (auto& set : sets) {
      set.setBaseline();
    }
  }
}

void ParameterWidget::removeBackupFile(const QString& scadFile)
{
  QFile::remove(getJsonFile(scadFile));
}

void ParameterWidget::saveBackupFile(const QString& scadFile)
{
  if (sets.empty()) {
    return;
  }

  sets.writeFile(getJsonFile(scadFile).toStdString());
}

void ParameterWidget::setParameters(const SourceFile *sourceFile, const std::string& source)
{
  if (this->source == source) {
    return;
  }
  this->source = source;

  this->parameters = ParameterObjects::fromSourceFile(sourceFile);
  rebuildWidgets();
  loadSet(comboBoxPreset->currentIndex());
}

void ParameterWidget::applyParameters(SourceFile *sourceFile)
{
  this->parameters.apply(sourceFile);
}

bool ParameterWidget::childHasFocus()
{
  if (this->hasFocus()) {
    return true;
  }
  auto children = this->findChildren<QWidget *>();
  for (auto child : children) {
    if (child->hasFocus()) {
      return true;
    }
  }
  return false;
}

void ParameterWidget::setModified(bool modified)
{
  if (this->modified != modified) {
    this->modified = modified;
    emit modificationChanged();
  }
  emit setsChanged();
}

void ParameterWidget::emitParametersChanged()
{
  for (const auto& kvp : widgets) {
    for (ParameterVirtualWidget *widget : kvp.second) {
      widget->valueApplied();
    }
  }
  emit parametersChanged();
}

void ParameterWidget::autoPreview(bool immediate)
{
  autoPreviewTimer.stop();
  if (checkBoxAutoPreview->isChecked()) {
    if (immediate) {
      emitParametersChanged();
    } else {
      autoPreviewTimer.start();
    }
  }
}

void ParameterWidget::on_checkBoxAutoPreview_toggled(bool)
{
  autoPreview(true);
}

void ParameterWidget::on_comboBoxDetails_currentIndexChanged(int)
{
  rebuildWidgets();
}

void ParameterWidget::on_comboBoxPreset_activated(int index)
{
  loadSet(index);
  autoPreview(true);
}

void ParameterWidget::onSetNameChanged()
{
  assert(static_cast<size_t>(comboBoxPreset->count()) == sets.size() + 1);
  comboBoxPreset->setItemText(comboBoxPreset->currentIndex(), comboBoxPreset->lineEdit()->text());
  sets[comboBoxPreset->currentIndex() - 1].setName(comboBoxPreset->currentText().toStdString());
  setModified();
}

// Returns the name of the current set with a free number added, such as
// "name.1", or the next free number if it already has one. Returns an empty
// string for the design default.
QString ParameterWidget::suggestSetName() const
{
  const int index = comboBoxPreset->currentIndex();
  if (index <= 0) {
    return {};
  }

  QStringList names;
  for (const auto& set : sets) {
    names << QString::fromStdString(set.name());
  }

  QString base = names[index - 1].trimmed();
  if (base.isEmpty()) {
    return {};
  }

  int number = 0;
  int digits = 1;
  static const QRegularExpression numbered("^(.+)\\.([0-9]{1,9})$");
  const auto match = numbered.match(base);
  if (match.hasMatch()) {
    // Don't count up a decimal, as in "width 2.5". It's not a decimal if there
    // is a set without the number, or another number before it.
    static const QRegularExpression digitAtEnd("[0-9]$");
    const QString prefix = match.captured(1);
    if (!prefix.contains(digitAtEnd) || names.contains(prefix) || prefix.contains(numbered)) {
      base = prefix;
      number = match.captured(2).toInt();
      digits = match.captured(2).size();
    }
  }

  QString name;
  do {
    number++;
    name = base + "." + QString::number(number).rightJustified(digits, '0');
  } while (names.contains(name));
  return name;
}

// Like QInputDialog::getText(), but the text isn't selected, as typing would
// replace it.
QString ParameterWidget::askForSetName(const QString& suggestion, bool *ok)
{
  QInputDialog dialog(this);
  dialog.setWindowTitle(_("Create new set of parameter"));
  dialog.setLabelText(_("Enter name of the parameter set"));
  dialog.setTextValue(suggestion);

  if (auto *edit = dialog.findChild<QLineEdit *>()) {
    // Make room for long names, up to a limit.
    const QFontMetrics metrics = edit->fontMetrics();
    edit->setMinimumWidth(qMin(metrics.horizontalAdvance(suggestion) + 4 * metrics.averageCharWidth(),
                               80 * metrics.averageCharWidth()));
    // The dialog selects the text when it's shown.
    QTimer::singleShot(0, edit, [edit]() { edit->end(false); });
  }

  *ok = dialog.exec() == QDialog::Accepted;
  return dialog.textValue();
}

void ParameterWidget::on_addButton_clicked()
{
  bool ok = true;
  QString result = askForSetName(suggestSetName(), &ok);

  if (!ok) {
    return;
  }

  const int oldIndex = comboBoxPreset->currentIndex();
  createSet(result.trimmed());
  setModified();

  // The changes that were made before creating the new set are also in the old set.
  if (oldIndex > 0) {
    ParameterSet& oldSet = sets[oldIndex - 1];
    if (!parameters.sameValues(oldSet, oldSet.baseline()) && askToRevert(oldSet, sets.back())) {
      oldSet.revertToBaseline();
      emit setsChanged();
    }
  }
}

bool ParameterWidget::askToRevert(const ParameterSet& oldSet, const ParameterSet& newSet)
{
  const QString oldName = QString::fromStdString(oldSet.name());
  const QString newName = QString::fromStdString(newSet.name());

  QMessageBox box(this);
  box.setIcon(QMessageBox::Question);
  box.setWindowTitle(_("Create new set of parameter"));
  box.setTextFormat(Qt::PlainText);
  box.setText(QString(_("The preset \"%1\" has unsaved changes, which are now also in \"%2\"."))
                .arg(oldName, newName));
  box.setInformativeText(QString(_("Do you want to revert the changes in \"%1\"?")).arg(oldName));
  box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
  // Reverting is safe, as the new set has the changes. Dismissing the question changes nothing.
  box.setDefaultButton(QMessageBox::Yes);
  box.setEscapeButton(QMessageBox::No);
  return box.exec() == QMessageBox::Yes;
}

void ParameterWidget::on_deleteButton_clicked()
{
  int index = comboBoxPreset->currentIndex();
  assert(index > 0);
  int newIndex;
  if (index + 1 == comboBoxPreset->count()) {
    newIndex = index - 1;
  } else {
    newIndex = index + 1;
  }
  comboBoxPreset->setCurrentIndex(newIndex);
  loadSet(newIndex);

  comboBoxPreset->removeItem(index);
  sets.erase(sets.begin() + (index - 1));
  setModified();
  autoPreview(true);
}

// Replace the parameter sets with those in the json file, for when it was
// changed outside of OpenSCAD. If it can't be read, the current sets are kept.
void ParameterWidget::on_reloadButton_clicked()
{
  const QString jsonFile = getJsonFile(this->currentScadFile);
  if (!QFile::exists(jsonFile)) {
    QMessageBox::warning(
      this, _("Reload presets"),
      QString(_("%1 was not found. The presets have not been reloaded.")).arg(jsonFile));
    return;
  }

  ParameterSets newSets;
  if (!newSets.readFile(jsonFile.toStdString())) {
    // Ask before overwriting it, see saveFile().
    this->invalidJsonFile = jsonFile;
    QMessageBox::warning(
      this, _("Reload presets"),
      QString(_("%1 is unreadable. The presets have not been reloaded.")).arg(jsonFile));
    return;
  }

  if (this->modified &&
      QMessageBox::warning(this, _("Reload presets"),
                           _("The presets have unsaved changes.\n"
                             "Do you want to discard them and reload the presets from disk?"),
                           QMessageBox::Discard | QMessageBox::Cancel,
                           QMessageBox::Cancel) != QMessageBox::Discard) {
    return;
  }
  this->invalidJsonFile.clear();

  // Keep the same set selected. Names don't have to be unique, so try the same position first.
  size_t index = comboBoxPreset->currentIndex();
  if (index > 0) {
    const std::string name = sets[index - 1].name();
    if (index > newSets.size() || newSets[index - 1].name() != name) {
      const auto it = std::find_if(newSets.begin(), newSets.end(),
                                   [&name](const ParameterSet& set) { return set.name() == name; });
      index = it == newSets.end() ? 0 : it - newSets.begin() + 1;
    }
  }

  sets = std::move(newSets);
  while (comboBoxPreset->count() > 1) {
    comboBoxPreset->removeItem(comboBoxPreset->count() - 1);
  }
  for (const auto& set : this->sets) {
    comboBoxPreset->addItem(QString::fromStdString(set.name()));
  }
  comboBoxPreset->setCurrentIndex(index);

  setModified(false);
  // Importing leaves a parameter alone if its new value is invalid. Fall back
  // to the design default instead of showing the value from before the reload.
  parameters.reset();
  loadSet(index);
  autoPreview(true);
}

void ParameterWidget::onCollapseAll()
{
  for (GroupWidget *groupWidget : this->findChildren<GroupWidget *>()) {
    groupWidget->setExpanded(false);
  }
}

void ParameterWidget::onExpandAll()
{
  for (GroupWidget *groupWidget : this->findChildren<GroupWidget *>()) {
    groupWidget->setExpanded(true);
  }
}

void ParameterWidget::onCompare()
{
  if (!compareDialog) {
    compareDialog = new ParameterCompareDialog(this);
  }
  compareDialog->show();
  compareDialog->raise();
  compareDialog->activateWindow();
}

bool ParameterWidget::event(QEvent *event)
{
  // Unlike the normal hide and show events, these are only sent if this widget
  // itself is hidden or shown, which happens when another tab is selected.
  if (event->type() == QEvent::HideToParent && compareDialog && compareDialog->isVisible()) {
    compareDialog->hide();
    reopenCompareDialog = true;
  } else if (event->type() == QEvent::ShowToParent && reopenCompareDialog) {
    reopenCompareDialog = false;
    if (compareDialog) compareDialog->show();
  }
  return QWidget::event(event);
}

ParameterSet ParameterWidget::getSet(int setIndex) const
{
  return setIndex > 0 ? sets.at(setIndex - 1) : ParameterSet();
}

std::vector<ParameterDifference> ParameterWidget::differencesTo(int setIndex) const
{
  return parameters.differences(getSet(setIndex));
}

void ParameterWidget::copyValues(int setIndex, const std::set<std::string>& names)
{
  const ParameterSet other = getSet(setIndex);
  if (comboBoxPreset->currentIndex() == 0) {
    createNumberedSet();
  }

  ParameterSet& current = sets[comboBoxPreset->currentIndex() - 1];
  for (const auto& [parameter, parameterWidgets] : widgets) {
    if (!names.count(parameter->name())) continue;

    auto it = other.find(parameter->name());
    if (it == other.end()) {
      parameter->reset();
      current[parameter->name()] = parameter->exportValue();
    } else {
      parameter->importValue(it->second, true);
      current[parameter->name()] = it->second;
    }
    for (ParameterVirtualWidget *widget : parameterWidgets) {
      widget->setValue();
    }
  }

  setModified();
  autoPreview(true);
}

// Creates a set with the current values, and a name that isn't used yet.
void ParameterWidget::createNumberedSet()
{
  std::set<std::string> setNames;
  for (const auto& set : this->sets) {
    setNames.insert(set.name());
  }

  QString name;
  for (int i = 1;; i++) {
    name = _("New set ") + QString::number(i);
    if (setNames.count(name.toStdString()) == 0) {
      break;
    }
  }
  createSet(name);
}

void ParameterWidget::parameterModified(bool immediate)
{
  auto *widget = (ParameterVirtualWidget *)sender();
  ParameterObject *parameter = widget->getParameter();

  // When attempting to modify the design default, create a new set to edit.
  if (comboBoxPreset->currentIndex() == 0) {
    createNumberedSet();
    // The set was created with the design default, before this change.
    sets.back().erase(parameter->name());
    sets.back().setBaseline();
  }

  size_t setIndex = comboBoxPreset->currentIndex() - 1;
  assert(setIndex < sets.size());
  sets[setIndex][parameter->name()] = parameter->exportValue();

  assert(widgets.count(parameter) == 1);
  for (ParameterVirtualWidget *otherWidget : widgets[parameter]) {
    if (otherWidget != widget) {
      otherWidget->setValue();
    }
  }

  setModified();
  autoPreview(immediate);
}

void ParameterWidget::loadSet(size_t index)
{
  assert(index <= sets.size());
  if (index == 0) {
    parameters.reset();
  } else {
    parameters.importValues(sets[index - 1]);
  }

  updateSetEditability();

  for (const auto& pair : widgets) {
    for (ParameterVirtualWidget *widget : pair.second) {
      widget->setValue();
    }
  }
  emit setsChanged();
}

void ParameterWidget::createSet(const QString& name)
{
  sets.push_back(parameters.exportValues(name.toStdString()));
  sets.back().setBaseline();
  comboBoxPreset->addItem(name);
  comboBoxPreset->setCurrentIndex(comboBoxPreset->count() - 1);
  updateSetEditability();
}

void ParameterWidget::updateSetEditability()
{
  if (comboBoxPreset->currentIndex() == 0) {
    comboBoxPreset->setEditable(false);
    deleteButton->setEnabled(false);
  } else {
    if (!comboBoxPreset->isEditable()) {
      comboBoxPreset->setEditable(true);
      connect(comboBoxPreset->lineEdit(), &QLineEdit::textEdited, this,
              &ParameterWidget::onSetNameChanged);
    }
    deleteButton->setEnabled(true);
  }
}

void ParameterWidget::rebuildWidgets()
{
  std::map<QString, bool> expandedGroups;
  for (GroupWidget *groupWidget : this->findChildren<GroupWidget *>()) {
    expandedGroups.emplace(groupWidget->title(), groupWidget->isExpanded());
  }

  widgets.clear();
  QLayout *layout = this->scrollAreaWidgetContents->layout();
  while (layout->count() > 0) {
    QLayoutItem *child = layout->takeAt(0);
    delete child->widget();
    delete child;
  }

  auto descriptionStyle = static_cast<DescriptionStyle>(comboBoxDetails->currentIndex());
  std::vector<ParameterGroup> parameterGroups = getParameterGroups();
  for (const auto& group : parameterGroups) {
    auto *groupWidget = new GroupWidget(group.name);
    for (ParameterObject *parameter : group.parameters) {
      ParameterVirtualWidget *parameterWidget = createParameterWidget(parameter, descriptionStyle);
      connect(parameterWidget, &ParameterVirtualWidget::changed, this,
              &ParameterWidget::parameterModified);
      if (!widgets.count(parameter)) {
        widgets[parameter] = {};
      }
      widgets[parameter].push_back(parameterWidget);
      groupWidget->addWidget(parameterWidget);
    }
    auto it = expandedGroups.find(group.name);
    groupWidget->setExpanded(it == expandedGroups.end() || it->second);
    layout->addWidget(groupWidget);
  }
}

std::vector<ParameterWidget::ParameterGroup> ParameterWidget::getParameterGroups()
{
  std::vector<ParameterWidget::ParameterGroup> output;
  std::map<std::string, size_t> groupIndices;
  std::vector<ParameterObject *> globalParameters;

  for (const std::unique_ptr<ParameterObject>& parameter : parameters) {
    std::string group = parameter->group();
    if (group == "Global") {
      globalParameters.push_back(parameter.get());
    } else if (group == "Hidden") {
      continue;
    } else {
      if (!groupIndices.count(group)) {
        groupIndices[group] = output.size();
        output.push_back({QString::fromStdString(group)});
      }
      output[groupIndices[group]].parameters.push_back(parameter.get());
    }
  }

  if (output.size() == 0 && globalParameters.size() > 0) {
    ParameterGroup global;
    global.name = "Global";
    global.parameters = std::move(globalParameters);
    output.push_back(std::move(global));
  } else {
    for (auto& group : output) {
      group.parameters.insert(group.parameters.end(), globalParameters.begin(), globalParameters.end());
    }
  }

  return output;
}

ParameterVirtualWidget *ParameterWidget::createParameterWidget(ParameterObject *parameter,
                                                               DescriptionStyle descriptionStyle)
{
  if (parameter->type() == ParameterObject::ParameterType::Bool) {
    return new ParameterCheckBox(this, static_cast<BoolParameter *>(parameter), descriptionStyle);
  } else if (parameter->type() == ParameterObject::ParameterType::String) {
    return new ParameterText(this, static_cast<StringParameter *>(parameter), descriptionStyle);
  } else if (parameter->type() == ParameterObject::ParameterType::Number) {
    auto *numberParameter = static_cast<NumberParameter *>(parameter);
    if (numberParameter->minimum && numberParameter->maximum) {
      return new ParameterSlider(this, numberParameter, descriptionStyle);
    } else {
      return new ParameterSpinBox(this, numberParameter, descriptionStyle);
    }
  } else if (parameter->type() == ParameterObject::ParameterType::Vector) {
    return new ParameterVector(this, static_cast<VectorParameter *>(parameter), descriptionStyle);
  } else if (parameter->type() == ParameterObject::ParameterType::Enum) {
    return new ParameterComboBox(this, static_cast<EnumParameter *>(parameter), descriptionStyle);
  } else {
    assert(false);
    throw std::runtime_error("Unsupported parameter widget type");
  }
}

void ParameterWidget::setCurrentScadFile(const QString& scadFile)
{
  this->currentScadFile = scadFile;
  reloadButton->setEnabled(!scadFile.isEmpty());
}

QString ParameterWidget::getJsonFile(const QString& scadFile)
{
  std::filesystem::path p = scadFile.toStdString();
  return QString::fromStdString(p.replace_extension(".json").string());
}

// Remove set values that do not correspond to a parameter,
// or that cannot be parsed as such.
void ParameterWidget::cleanSets()
{
  std::map<std::string, ParameterObject *> namedParameters;
  for (const auto& parameter : parameters) {
    namedParameters[parameter->name()] = parameter.get();
  }

  for (ParameterSet& set : sets) {
    for (auto it = set.begin(); it != set.end();) {
      if (!namedParameters.count(it->first)) {
        it = set.erase(it);
      } else {
        if (namedParameters[it->first]->importValue(it->second, false)) {
          ++it;
        } else {
          it = set.erase(it);
        }
      }
    }
  }
}

void ParameterWidget::setFontFamilySize(const QString& fontFamily, uint fontSize)
{
  scrollArea->setFont(QFont(fontFamily, fontSize));
}
