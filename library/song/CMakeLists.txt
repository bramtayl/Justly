target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "Fraction.hpp"
    "NoteEvent.hpp"
    "Song.hpp"
    "VoiceTimeline.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "NoteEvent.cpp"
    "Song.cpp"
    "VoiceTimeline.cpp"
)
