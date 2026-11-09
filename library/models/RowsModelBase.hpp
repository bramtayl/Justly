#pragma once

#include <QtCore/QAbstractTableModel>

// RowsModel is a template, so it can't declare signals itself
struct RowsModelBase : public QAbstractTableModel {
  Q_OBJECT

 signals:
  void open_table_for_chord_number(int chord_number);
};
