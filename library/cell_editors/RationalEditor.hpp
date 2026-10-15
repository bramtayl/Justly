#pragma once

#include <QtWidgets/QWidget>

#include "cell_types/Rational.hpp"

class QLayout;
class QSpinBox;

// leaves an even gap around a row of spin boxes
void set_spin_box_row_margins(QLayout& row_layout);

struct RationalEditor : QWidget {
  Q_OBJECT
  Q_PROPERTY(Rational rational READ value WRITE setValue USER true)

 public:
  QSpinBox& numerator_box;
  QSpinBox& denominator_box;

  explicit RationalEditor(QWidget* parent_pointer);

  [[nodiscard]] auto value() const -> Rational;

  void setValue(const Rational& new_value) const;
};
