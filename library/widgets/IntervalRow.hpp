#pragma once

#include <QtWidgets/QWidget>

#include "cell_types/Interval.hpp"

class QPushButton;
class QUndoStack;
struct SwitchTable;

struct IntervalRow : public QWidget {
  SwitchTable& switch_table;
  QPushButton& minus_button;
  QPushButton& plus_button;
  const Interval interval;

  IntervalRow(SwitchTable& switch_table_input, const char* interval_name,
              Interval interval_input);
};

void update_interval(SwitchTable& switch_table, const Interval& interval);

void make_square(QPushButton& button);
