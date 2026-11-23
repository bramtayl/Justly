#pragma once

#include "rows/RowType.hpp"

struct TableSelection {
  RowType row_type = RowType::timeline_type;
  int chord_number = -1;
  int first_row_number = -1;
  int number_of_rows = 0;
};
