#pragma once

#include <QtWidgets/QLineEdit>

struct TextEditor : QLineEdit {
  explicit TextEditor(QWidget* parent_pointer);

  [[nodiscard]] auto sizeHint() const -> QSize override;
};
