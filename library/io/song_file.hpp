#pragma once

#include <QtCore/QString>

struct MainWindow;
struct WindowBody;

[[nodiscard]] auto can_discard_changes(WindowBody& window_body) -> bool;

[[nodiscard]] auto get_recovery_file_path() -> QString;

void remove_recovery_file();

void write_recovery_file(WindowBody& window_body);

void save_as_file(WindowBody& window_body, const QString& filename);

auto open_file(MainWindow& main_window, const QString& filename) -> bool;

auto import_musicxml(MainWindow& main_window, const QString& filename) -> bool;

// opens or imports by extension, without asking about unsaved changes
auto load_file(MainWindow& main_window, const QString& filename) -> bool;

auto open_or_import(MainWindow& main_window, const QString& filename) -> bool;

auto maybe_restore_recovery(MainWindow& main_window) -> bool;

void connect_recovery_timer(WindowBody& window_body);
