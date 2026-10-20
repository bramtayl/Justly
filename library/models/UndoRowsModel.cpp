#include "models/UndoRowsModel.hpp"

#include "cell_types/Interval.hpp"

auto is_new_valid_value(QWidget& parent, const QModelIndex& index,
                        const QVariant& new_value, const int role) -> bool {
  if (role != Qt::EditRole) {
    return false;
  }
  if (index.data(Qt::EditRole) == new_value) {
    return false;
  }
  // after normalization, valid intervals can become invalid
  return new_value.metaType() != QMetaType::fromType<Interval>() ||
         check_interval(parent, variant_to<Interval>(new_value));
}
