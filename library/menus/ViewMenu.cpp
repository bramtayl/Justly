#include "menus/ViewMenu.hpp"

#include "common/helpers.hpp"

ViewMenu::ViewMenu()
    : QMenu(ViewMenu::tr("&View")),
      back_to_timeline_action(ViewMenu::tr("&Back to timeline")),
      edit_pitched_voices_action(ViewMenu::tr("&Pitched voices")),
      edit_unpitched_voices_action(ViewMenu::tr("&Unpitched voices")),
      edit_sections_action(ViewMenu::tr("&Sections")),
      edit_arrangement_action(ViewMenu::tr("&Arrangement")),
      show_voices_action(ViewMenu::tr("Sho&wn voices")),
      previous_chord_action(ViewMenu::tr("&Previous chord")),
      next_chord_action(ViewMenu::tr("&Next chord")),
      show_piano_roll_action(ViewMenu::tr("&Piano roll")),
      zoom_in_action(ViewMenu::tr("Zoom &in")),
      zoom_out_action(ViewMenu::tr("Zoom &out")) {
  add_menu_action(*this, back_to_timeline_action, QKeySequence::Back, false);
  add_menu_action(*this, edit_pitched_voices_action);
  add_menu_action(*this, edit_unpitched_voices_action);
  add_menu_action(*this, edit_sections_action);
  add_menu_action(*this, edit_arrangement_action);
  add_menu_action(*this, show_voices_action);
  show_voices_action.setCheckable(true);

  add_menu_action(*this, previous_chord_action, QKeySequence::PreviousChild,
                  false);
  add_menu_action(*this, next_chord_action, QKeySequence::NextChild, false);

  add_menu_action(*this, show_piano_roll_action);
  show_piano_roll_action.setCheckable(true);

  add_menu_action(*this, zoom_in_action, QKeySequence::ZoomIn);
  add_menu_action(*this, zoom_out_action, QKeySequence::ZoomOut);
}
