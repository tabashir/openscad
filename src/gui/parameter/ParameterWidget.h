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
#pragma once

#include <QPointer>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/customizer/ParameterObject.h"
#include "core/customizer/ParameterSet.h"
#include "gui/parameter/ParameterVirtualWidget.h"
#include "gui/qtgettext.h"  // IWYU pragma: keep
#include "ui_ParameterWidget.h"

class ParameterCompareDialog;

class ParameterWidget : public QWidget, public Ui::ParameterWidget
{
  Q_OBJECT
private:
  ParameterSets sets;
  std::string source;
  ParameterObjects parameters;
  std::map<ParameterObject *, std::vector<ParameterVirtualWidget *>> widgets;

  QString currentScadFile;  // the design that the json file belongs to, empty if it has no file yet
  QString invalidJsonFile;  // set if a json file was read that could not be parsed
  QTimer autoPreviewTimer;
  bool modified = false;
  QPointer<ParameterCompareDialog> compareDialog;
  bool reopenCompareDialog = false;

public:
  ParameterWidget(QWidget *parent = nullptr);
  void readFile(const QString& scadFile);
  void saveFile(const QString& scadFile);
  void saveBackupFile(const QString& scadFile);
  void removeBackupFile(const QString& scadFile);
  void setParameters(const SourceFile *sourceFile, const std::string& source);
  void applyParameters(SourceFile *sourceFile);
  bool childHasFocus();
  bool isModified() const { return modified; }

  // The index of a set is that of its item in comboBoxPreset, so 0 is the design default.
  std::vector<ParameterDifference> differencesTo(int setIndex) const;
  // Copies the values of these parameters from another set to the current one.
  void copyValues(int setIndex, const std::set<std::string>& names);

public slots:
  void setModified(bool modified = true);
  void setFontFamilySize(const QString& fontfamily, uint fontsize);

protected slots:
  void autoPreview(bool immediate = false);
  void emitParametersChanged();
  void on_comboBoxPreset_activated(int index);
  void onSetNameChanged();
  void on_addButton_clicked();
  void on_deleteButton_clicked();
  void on_reloadButton_clicked();
  void onCollapseAll();
  void onExpandAll();
  void onCompare();
  void parameterModified(bool immediate);
  void loadSet(size_t index);
  void createSet(const QString& name);
  void updateSetEditability();
  void rebuildWidgets();
  void on_checkBoxAutoPreview_toggled(bool);
  void on_comboBoxDetails_currentIndexChanged(int);

signals:
  // emitted when a set was loaded, and when the sets or their values have changed
  void setsChanged();
  // emitted when the effective values of the parameters have changed,
  // and the model view can be updated
  void parametersChanged();
  // emitted when the sets that would be saved to the json file have changed,
  // and the parameter sets should be saved before closing
  void modificationChanged();

protected:
  bool event(QEvent *event) override;

  struct ParameterGroup {
    QString name;
    std::vector<ParameterObject *> parameters;
  };
  std::vector<ParameterGroup> getParameterGroups();
  ParameterVirtualWidget *createParameterWidget(ParameterObject *parameter,
                                                DescriptionStyle descriptionStyle);
  void setCurrentScadFile(const QString& scadFile);
  QString getJsonFile(const QString& scadFile);
  ParameterSet getSet(int setIndex) const;
  void createNumberedSet();
  QString suggestSetName() const;
  QString askForSetName(const QString& suggestion, bool *ok);
  void cleanSets();
  bool askToRevert(const ParameterSet& oldSet, const ParameterSet& newSet);
};
