#pragma once

#include <QtWidgets/QHeaderView>

// a horizontal header that can label a range of columns together, above
// their own labels, e.g. "Modulation" above a chord's modulation columns
struct GroupedHeader : public QHeaderView {
  QString group_label;
  int first_grouped_column = -1;
  int last_grouped_column = -1;

  explicit GroupedHeader(QWidget* parent_pointer);

  [[nodiscard]] auto sizeHint() const -> QSize override;

 protected:
  void paintSection(QPainter* painter_pointer, const QRect& rect,
                    int logical_index) const override;

  void paintEvent(QPaintEvent* event_pointer) override;
};

// labels columns [first_column, last_column] together; set before showing a
// model, so the table makes room for the label
void set_column_group(GroupedHeader& header, const QString& label,
                      int first_column, int last_column);

void clear_column_group(GroupedHeader& header);
