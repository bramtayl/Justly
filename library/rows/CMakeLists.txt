target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "Chord.hpp"
    "Modulation.hpp"
    "Note.hpp"
    "PitchedNote.hpp"
    "PitchedVoice.hpp"
    "Row.hpp"
    "RowType.hpp"
    "TimelineRow.hpp"
    "UnpitchedNote.hpp"
    "UnpitchedVoice.hpp"
    "Voice.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "Note.cpp"
    "PitchedNote.cpp"
    "PitchedVoice.cpp"
    "Row.cpp"
    "TimelineRow.cpp"
    "UnpitchedNote.cpp"
    "UnpitchedVoice.cpp"
)
