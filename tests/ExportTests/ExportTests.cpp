#ifdef __linux__
#include <sys/resource.h>

#include <csignal>
#endif

#include <sndfile.h>

#include <QtCore/QTemporaryDir>
#include <QtCore/QTemporaryFile>
#include <QtWidgets/QFileDialog>
#include <algorithm>
#include <span>
#include <vector>

#include "ExportTests.hpp"
#include "menus/SongMenuBar.hpp"
#include "song/Song.hpp"
#include "sound/playback.hpp"
#include "widgets/WindowBody.hpp"

namespace {

// largest absolute sample in frames [first_frame, end_frame) of interleaved
// samples, which must not be empty
auto get_peak(const std::vector<short>& samples, const int channels,
              const sf_count_t first_frame, const sf_count_t end_frame) -> int {
  const auto absolute = [](const short sample) -> int {
    return std::abs(static_cast<int>(sample));
  };
  return absolute(std::ranges::max(
      std::span(samples).subspan(
          static_cast<size_t>(first_frame * channels),
          static_cast<size_t>((end_frame - first_frame) * channels)),
      {}, absolute));
}

}  // namespace

// drive export through the actual dialog so FileMenu's export_action lambda
// (maybe_choose_file and the call to export_to_file itself) is exercised too
void ExportTests::test_export_via_dialog() {
  static const auto STEREO = 2;
  static const auto MILLISECONDS_PER_SECOND = 1000.0;
  // the renderer stops at the end of the block where the finished timer
  // fires, so allow a few blocks of slack either way (blocks are larger on
  // Windows, where fluidsynth's default audio.period-size is bigger)
  static const auto LENGTH_TOLERANCE_MILLISECONDS = 20.0;
  // the first note starts at the end of the padding, so check a bit less
  static const auto LEAD_IN_CHECK_MILLISECONDS = 400.0;
  // out of 32767
  static const auto SILENT_PEAK = 10;
  static const auto AUDIBLE_PEAK = 1000;

  auto& song_menu_bar = main_window.song_menu_bar;
  const auto& window_body = main_window.window_body;

  // a path that doesn't exist yet -- unlike QTemporaryFile, which
  // pre-creates the file and would make QFileDialog::accept() pop up an
  // "already exists" overwrite-confirmation box nobody is waiting to
  // close
  const QTemporaryDir temp_export_dir;
  QVERIFY(temp_export_dir.isValid());
  auto export_filename = temp_export_dir.filePath("export.wav");

  accept_file_dialog_later(main_window, export_filename);
  song_menu_bar.file_menu.export_action.trigger();

  SF_INFO info{};
  auto* const sound_file =
      sf_open(QFile::encodeName(export_filename).constData(), SFM_READ, &info);
  QVERIFY2(sound_file != nullptr, sf_strerror(nullptr));
  std::vector<short> samples(static_cast<size_t>(info.frames * info.channels));
  const auto frames_read =
      sf_readf_short(sound_file, samples.data(), info.frames);
  // close before any check can return early
  sf_close(sound_file);
  QCOMPARE(frames_read, info.frames);

  // the format the synth was set up to write
  auto synth_sample_rate = 0.0;
  QCOMPARE(fluid_settings_getnum(window_body.player.settings.get(),
                                 "synth.sample-rate", &synth_sample_rate),
           FLUID_OK);
  QCOMPARE(info.format, SF_FORMAT_WAV | SF_FORMAT_PCM_16);
  QCOMPARE(info.channels, STEREO);
  QCOMPARE(info.samplerate, static_cast<int>(synth_sample_rate));

  // the whole song plus the padding on each end
  const auto& song = window_body.song;
  const auto song_milliseconds =
      get_play_state_before_row(song, static_cast<int>(song.timeline.size()))
          .current_time;
  const auto file_milliseconds = static_cast<double>(info.frames) *
                                 MILLISECONDS_PER_SECOND / info.samplerate;
  QVERIFY2(std::abs(file_milliseconds -
                    (song_milliseconds + 2 * EXPORT_PADDING_MILLISECONDS)) <=
               LENGTH_TOLERANCE_MILLISECONDS,
           qPrintable(QStringLiteral("file is %1 ms, song is %2 ms")
                          .arg(file_milliseconds)
                          .arg(song_milliseconds)));

  // silent until the first note, then actually audible
  const auto milliseconds_to_frames =
      [&info](const double milliseconds) -> sf_count_t {
    return static_cast<sf_count_t>(milliseconds * info.samplerate /
                                   MILLISECONDS_PER_SECOND);
  };
  const auto lead_in_peak =
      get_peak(samples, info.channels, 0,
               milliseconds_to_frames(LEAD_IN_CHECK_MILLISECONDS));
  QVERIFY2(lead_in_peak < SILENT_PEAK,
           qPrintable(QStringLiteral("lead-in peak %1").arg(lead_in_peak)));
  QVERIFY(get_peak(samples, info.channels,
                   milliseconds_to_frames(EXPORT_PADDING_MILLISECONDS),
                   info.frames) > AUDIBLE_PEAK);
}

// regression test: an export path whose parent directory doesn't exist
// makes new_fluid_file_renderer fail to open the file -- export_to_file
// should warn instead of dereferencing the null renderer pointer, and
// should still restore playback state (synth.lock-memory, audio driver)
// afterward rather than leaving the app stuck with realtime audio off
void ExportTests::test_export_unwritable_path() {
  auto& window_body = main_window.window_body;

  const QTemporaryDir temp_export_dir;
  QVERIFY(temp_export_dir.isValid());
  auto unwritable_path =
      temp_export_dir.filePath("nonexistent_subdir/export.wav");

  close_message_later(main_window, waiting_for_message, "Cannot write to file");
  export_to_file(window_body.player, window_body.song, unwritable_path);

  QVERIFY(!QFile::exists(unwritable_path));

  // a subsequent export to a valid path should still work, confirming
  // export_to_file restored playback state rather than leaving it broken
  QTemporaryFile temp_export_file;
  QVERIFY(temp_export_file.open());
  temp_export_file.close();
  export_to_file(window_body.player, window_body.song,
                 temp_export_file.fileName());
}

// a file size limit lets the renderer open its output file and then fails
// its writes partway through the export, which a full disk would do too
void ExportTests::test_export_write_error() {
#ifdef __linux__
  static const rlim_t SMALL_FILE_SIZE_LIMIT = 4096;

  const QTemporaryDir temp_export_dir;
  QVERIFY(temp_export_dir.isValid());
  const auto export_filename = temp_export_dir.filePath("export.wav");

  rlimit old_limit{};
  QCOMPARE(getrlimit(RLIMIT_FSIZE, &old_limit), 0);
  auto* const old_handler = std::signal(SIGXFSZ, SIG_IGN);
  auto new_limit = old_limit;
  new_limit.rlim_cur = SMALL_FILE_SIZE_LIMIT;
  QCOMPARE(setrlimit(RLIMIT_FSIZE, &new_limit), 0);

  close_message_later(main_window, waiting_for_message, "Error writing file");
  export_to_file(main_window.window_body.player, main_window.window_body.song,
                 export_filename);

  QCOMPARE(setrlimit(RLIMIT_FSIZE, &old_limit), 0);
  static_cast<void>(std::signal(SIGXFSZ, old_handler));
#else
  QSKIP("file size limits are Linux-specific");
#endif
}

// regression test: FileMenu's dialogs (maybe_choose_file) must not leak --
// Open/Import/Save As/Export used to create a new QFileDialog
// with no matching deleteLater(), so every use of a file dialog left a
// live QFileDialog parented to window_body for the rest of the process.
// dialog_was_shown makes sure the dialog actually existed, so a null pointer
// afterward means it was destroyed rather than never found
void ExportTests::test_file_dialog_cleanup() {
  auto& file_menu = main_window.song_menu_bar.file_menu;

  QPointer<QFileDialog> dialog_pointer;
  auto& timer =  // NOLINT(cppcoreguidelines-owning-memory)
      *(new QTimer(&main_window));
  timer.setSingleShot(true);
  QObject::connect(&timer, &QTimer::timeout, &main_window,
                   [&dialog_pointer]() -> auto {
                     auto* const found_dialog = find_top_level_file_dialog();
                     QVERIFY(found_dialog != nullptr);
                     dialog_pointer = found_dialog;
                     found_dialog->reject();
                   });
  timer.start(WAIT_TIME);

  auto dialog_was_shown = false;
  QObject::connect(&timer, &QTimer::timeout, &main_window,
                   [&dialog_pointer, &dialog_was_shown]() -> auto {
                     dialog_was_shown = !dialog_pointer.isNull();
                   });

  file_menu.save_as_action.trigger();

  // maybe_choose_file owns its dialog, so it's already destroyed by the time
  // trigger() returns
  QVERIFY(dialog_was_shown);
  QVERIFY(dialog_pointer.isNull());
}

QTEST_MAIN(ExportTests)
