#pragma once

#include <QtCore/QDir>
#include <QtGui/QKeySequence>

class QAction;
class QClipboard;
class QAbstractItemModel;
class QItemSelectionModel;
class QItemSelectionRange;
class QMenu;
class QUndoCommand;
class QUndoStack;

// NOLINTBEGIN(cppcoreguidelines-macro-usage,bugprone-macro-parentheses)
#define NO_COPY(classname)              \
  classname(const classname&) = delete; \
  auto operator=(const classname&)->classname = delete;

#define NO_MOVE_COPY(classname)    \
  NO_COPY(classname)               \
  classname(classname&&) = delete; \
  auto operator=(classname&&)->classname = delete;
// NOLINTEND(cppcoreguidelines-macro-usage,bugprone-macro-parentheses)

// lets a std::unique_ptr own a pointer from a C library, freeing it with
// free_function; unique_ptr skips the deleter for null, since not every
// library's free function accepts null
template <auto free_function>
struct CDeleter {
  void operator()(auto* const pointer) const { free_function(pointer); }
};

template <typename Thing>
[[nodiscard]] auto get_reference(Thing* thing_pointer) -> auto& {
  Q_ASSERT(thing_pointer != nullptr);
  return *thing_pointer;
}

[[nodiscard]] auto to_int(double value) -> int;

[[nodiscard]] auto get_clipboard() -> QClipboard&;

void clear_and_clean(QUndoStack& undo_stack);

void maybe_push(QUndoStack& undo_stack, QUndoCommand* undo_command);

void add_menu_action(
    QMenu& menu, QAction& action,
    QKeySequence::StandardKey key_sequence = QKeySequence::UnknownKey,
    bool enabled = true);

[[nodiscard]] auto get_number_of_rows(const QItemSelectionRange& range) -> int;

[[nodiscard]] auto make_range(QAbstractItemModel& model, int first_row_number,
                              int number_of_rows, int left_column,
                              int right_column) -> QItemSelectionRange;

// replaces selection_model's selection with range
void select_only(QItemSelectionModel& selection_model,
                 const QItemSelectionRange& range);

template <typename Item>
[[nodiscard]] auto copy_items(const QList<Item>& items,
                              const int first_row_number,
                              const int number_of_rows) {
  Q_ASSERT(first_row_number >= 0);
  Q_ASSERT(number_of_rows >= 0);
  Q_ASSERT(first_row_number + number_of_rows <= items.size());

  QList<Item> copied;
  std::copy(items.cbegin() + first_row_number,
            items.cbegin() + first_row_number + number_of_rows,
            std::back_inserter(copied));
  return copied;
}

template <typename SubType>
[[nodiscard]] auto variant_to(const QVariant& variant) {
  Q_ASSERT(variant.canConvert<SubType>());
  return variant.value<SubType>();
}

template <typename SubNamed>
concept NamedInterface = requires(SubNamed named) { named.name; };

template <NamedInterface Named>
auto get_named_index(const QList<Named>& nameds, const QString& name) -> auto {
  return std::find_if(
      nameds.cbegin(), nameds.cend(),
      [&name](const Named& named) -> auto { return named.name == name; });
}

template <NamedInterface Named>
[[nodiscard]] auto get_names(const QList<Named>& nameds) {
  QList<QString> names;
  std::transform(nameds.cbegin(), nameds.cend(), std::back_inserter(names),
                 [](const Named& named) -> auto { return named.name; });
  return names;
}

// returns base_name if it isn't in nameds yet, or else base_name with the
// lowest numbered suffix, starting from (2), that isn't
template <NamedInterface Named>
[[nodiscard]] auto get_unused_name(const QList<Named>& nameds,
                                   const QString& base_name) -> QString {
  const auto is_used = [&nameds](const QString& name) -> bool {
    return get_named_index(nameds, name) != nameds.cend();
  };
  auto name = base_name;
  auto number = 2;
  while (is_used(name)) {
    name = base_name + QString(" (%1)").arg(number);
    ++number;
  }
  return name;
}

[[nodiscard]] auto get_share_folder() -> QDir;

[[nodiscard]] auto get_share_file(const char* file_name) -> QString;

[[nodiscard]] auto get_missing_share_files(const QList<const char*>& file_names)
    -> QStringList;
