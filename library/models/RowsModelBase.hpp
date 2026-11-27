#pragma once

#include <QtCore/QAbstractTableModel>

// RowsModel is a template, so it can't declare signals itself
struct RowsModelBase : public QAbstractTableModel {
  Q_OBJECT

 signals:
  // shows the table, unless it's already shown
  void open_table_for_chord_number(int chord_number);
  // shows the table, even if it's already shown, e.g. after its rows change
  void reopen_table_for_chord_number(int chord_number);
};
