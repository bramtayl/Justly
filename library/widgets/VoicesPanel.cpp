#include "widgets/VoicesPanel.hpp"

#include <QtCore/QSignalBlocker>
#include <QtGui/QPixmap>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>

#include "piano_roll/VoicesLegend.hpp"

namespace {

// whether a voices_list item is for a pitched voice
const auto IS_PITCHED_ROLE = Qt::UserRole;

[[nodiscard]] auto get_item(const VoicesPanel& voices_panel,
                            const int row_number) -> QListWidgetItem& {
  return get_reference(voices_panel.voices_list.item(row_number));
}

[[nodiscard]] auto is_checked(const QListWidgetItem& item) -> bool {
  return item.checkState() == Qt::Checked;
}

[[nodiscard]] auto get_number_of_items(const VoicesPanel& voices_panel) -> int {
  return voices_panel.voices_list.count();
}

template <VoiceInterface SubVoice>
void add_voice_items(VoicesPanel& voices_panel, const QList<SubVoice>& voices,
                     const std::optional<VoiceFilter>& voice_filter) {
  static const auto SWATCH_SIZE = 12;
  auto& voices_list = voices_panel.voices_list;
  const auto is_pitched = SubVoice::is_pitched();
  for (const auto& voice : voices) {
    const auto& name = voice.name;
    const auto is_viewed = !voice_filter.has_value() ||
                           (is_pitched ? voice_filter->pitched_voice_names
                                       : voice_filter->unpitched_voice_names)
                               .contains(name);
    QPixmap swatch(SWATCH_SIZE, SWATCH_SIZE);
    // the same global index as the piano roll's legend
    swatch.fill(get_voice_color(get_number_of_items(voices_panel)));
    auto& item =  // NOLINT(cppcoreguidelines-owning-memory)
        *(new QListWidgetItem(QIcon(swatch), name, &voices_list));
    item.setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                  Qt::ItemIsUserCheckable);
    item.setCheckState(is_viewed ? Qt::Checked : Qt::Unchecked);
    item.setData(IS_PITCHED_ROLE, is_pitched);
  }
}

}  // namespace

VoicesPanel::VoicesPanel()
    : voices_list(*(new QListWidget(this))),
      show_all_button(
          *(new QPushButton(VoicesPanel::tr("Show &all voices"), this))) {
  voices_list.setToolTip(
      VoicesPanel::tr("Check voices to view only their notes. Double click a "
                      "voice to view only it"));
  auto& column_layout =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QVBoxLayout(this));
  column_layout.addWidget(&voices_list);
  column_layout.addWidget(&show_all_button);
}

void fill_voices_panel(VoicesPanel& voices_panel, const Song& song) {
  auto& voices_list = voices_panel.voices_list;
  const QSignalBlocker blocker(voices_list);
  const auto current_row = voices_list.currentRow();
  voices_list.clear();
  const auto& voice_filter = song.voice_filter;
  add_voice_items(voices_panel, song.pitched_voices, voice_filter);
  add_voice_items(voices_panel, song.unpitched_voices, voice_filter);
  // keeps the keyboard focus where it was, e.g. after toggling with space
  if (current_row >= 0 && current_row < voices_list.count()) {
    voices_list.setCurrentRow(current_row);
  }
  voices_panel.show_all_button.setEnabled(voice_filter.has_value());
}

void check_only_voice(VoicesPanel& voices_panel, const int row_number) {
  const QSignalBlocker blocker(voices_panel.voices_list);
  for (auto item_number = 0; item_number < get_number_of_items(voices_panel);
       item_number++) {
    get_item(voices_panel, item_number)
        .setCheckState(item_number == row_number ? Qt::Checked : Qt::Unchecked);
  }
}

auto get_checked_filter(const VoicesPanel& voices_panel)
    -> std::optional<VoiceFilter> {
  VoiceFilter voice_filter;
  auto all_checked = true;
  for (auto item_number = 0; item_number < get_number_of_items(voices_panel);
       item_number++) {
    const auto& item = get_item(voices_panel, item_number);
    if (!is_checked(item)) {
      all_checked = false;
      continue;
    }
    (item.data(IS_PITCHED_ROLE).toBool() ? voice_filter.pitched_voice_names
                                         : voice_filter.unpitched_voice_names)
        .push_back(item.text());
  }
  Q_ASSERT(!get_all_filter_names(voice_filter).empty());
  if (all_checked) {
    return std::nullopt;
  }
  return voice_filter;
}

auto has_checked_voice(const VoicesPanel& voices_panel) -> bool {
  for (auto item_number = 0; item_number < get_number_of_items(voices_panel);
       item_number++) {
    if (is_checked(get_item(voices_panel, item_number))) {
      return true;
    }
  }
  return false;
}
