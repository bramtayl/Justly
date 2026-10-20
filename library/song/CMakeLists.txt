target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "NoteEvent.hpp"
    "Song.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "NoteEvent.cpp"
    "Song.cpp"
)
