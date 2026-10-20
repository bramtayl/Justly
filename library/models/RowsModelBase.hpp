#pragma once

#include <QtCore/QAbstractTableModel>

// RowsModel is a template, so it can't declare signals itself
struct RowsModelBase : public QAbstractTableModel {
  Q_OBJECT

 signals:
  void show_rows_requested(int chord_number);
};
