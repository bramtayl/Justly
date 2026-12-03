#pragma once

#include <QtCore/QCoreApplication>
#include <QtWidgets/QWidget>
#include <optional>

#include "common/helpers.hpp"
#include "song/Song.hpp"

class QListWidget;
class QPushButton;

// a checkbox for each voice, pitched first, to view only the checked voices'
// notes; each has the voice's color in the piano roll
struct VoicesPanel : public QWidget {
  QListWidget& voices_list;
  QPushButton& show_all_button;

  explicit VoicesPanel();

  ~VoicesPanel() override = default;

  NO_MOVE_COPY(VoicesPanel)

  Q_DECLARE_TR_FUNCTIONS(VoicesPanel)
};

// lists every voice in the song, checked if it's viewed, without emitting
// itemChanged
void fill_voices_panel(VoicesPanel& voices_panel, const Song& song);

// checks only the voice in row_number, without emitting itemChanged
void check_only_voice(VoicesPanel& voices_panel, int row_number);

// the filter the checked voices make, or nullopt if every voice is checked.
// There has to be at least one checked voice
[[nodiscard]] auto get_checked_filter(const VoicesPanel& voices_panel)
    -> std::optional<VoiceFilter>;

// whether any voice is checked
[[nodiscard]] auto has_checked_voice(const VoicesPanel& voices_panel) -> bool;
