#include "widgets/GroupedHeader.hpp"

#include <QtGui/QPainter>
#include <QtWidgets/QStyleOptionHeader>

#include "common/helpers.hpp"

namespace {

[[nodiscard]] auto has_group(const GroupedHeader& header) -> bool {
  return header.first_grouped_column >= 0;
}

[[nodiscard]] auto is_grouped(const GroupedHeader& header,
                              const int logical_index) -> bool {
  return has_group(header) && logical_index >= header.first_grouped_column &&
         logical_index <= header.last_grouped_column;
}

}  // namespace

GroupedHeader::GroupedHeader(QWidget* const parent_pointer)
    : QHeaderView(Qt::Horizontal, parent_pointer) {}

auto GroupedHeader::sizeHint() const -> QSize {
  auto size = QHeaderView::sizeHint();
  if (has_group(*this)) {
    size.setHeight(2 * size.height());
  }
  return size;
}

void GroupedHeader::paintSection(QPainter* const painter_pointer,
                                 const QRect& rect,
                                 const int logical_index) const {
  // grouped columns leave the top half for the group's label
  auto section_rect = rect;
  if (is_grouped(*this, logical_index)) {
    section_rect.setTop(rect.top() + rect.height() / 2);
  }
  QHeaderView::paintSection(painter_pointer, section_rect, logical_index);
}

void GroupedHeader::paintEvent(QPaintEvent* const event_pointer) {
  QHeaderView::paintEvent(event_pointer);
  if (!has_group(*this) || last_grouped_column >= count()) {
    return;
  }
  const auto left = sectionViewportPosition(first_grouped_column);
  const auto right = sectionViewportPosition(last_grouped_column) +
                     sectionSize(last_grouped_column);
  QStyleOptionHeader option;
  initStyleOption(&option);
  option.rect = QRect(left, 0, right - left, height() / 2);
  option.text = group_label;
  option.textAlignment = Qt::AlignCenter;
  option.position = QStyleOptionHeader::Middle;
  QPainter painter(viewport());
  get_reference(style()).drawControl(QStyle::CE_Header, &option, &painter,
                                     this);
}

void set_column_group(GroupedHeader& header, const QString& label,
                      const int first_column, const int last_column) {
  header.group_label = label;
  header.first_grouped_column = first_column;
  header.last_grouped_column = last_column;
  header.updateGeometry();
  get_reference(header.viewport()).update();
}

void clear_column_group(GroupedHeader& header) {
  set_column_group(header, QString(), -1, -1);
}
