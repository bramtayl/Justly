#include "actions/OrphanedVoiceNameLocation.hpp"

#include <QtWidgets/QMessageBox>

void warn_reassigned_voices(QWidget& parent, const int reassigned_count,
                            const QString& first_remaining_voice_name,
                            const bool is_pitched, const bool is_clipboard) {
  const auto is_one = reassigned_count == 1;
  QString message;
  if (is_clipboard) {
    if (is_pitched) {
      message = is_one ? OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 clipboard pitched note "
                             "voice to the first remaining voice \"%2\"")
                       : OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 clipboard pitched note "
                             "voices to the first remaining voice "
                             "\"%2\"");
    } else {
      message = is_one ? OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 clipboard unpitched note "
                             "voice to the first remaining voice \"%2\"")
                       : OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 clipboard unpitched note "
                             "voices to the first remaining voice "
                             "\"%2\"");
    }
  } else {
    if (is_pitched) {
      message = is_one ? OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 pitched note voice to the "
                             "first remaining voice \"%2\"")
                       : OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 pitched note voices to "
                             "the first remaining voice \"%2\"");
    } else {
      message = is_one ? OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 unpitched note voice to "
                             "the first remaining voice \"%2\"")
                       : OrphanedVoiceNameLocation::tr(
                             "Reassigning %1 unpitched note voices to "
                             "the first remaining voice \"%2\"");
    }
  }
  QMessageBox::warning(&parent,
                       is_clipboard
                           ? OrphanedVoiceNameLocation::tr("Unknown voice")
                           : OrphanedVoiceNameLocation::tr("Voice removed"),
                       message.arg(QString::number(reassigned_count),
                                   first_remaining_voice_name));
}
