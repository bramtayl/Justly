target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "PianoRollColumnScene.hpp"
    "PianoRollNotesScene.hpp"
    "PianoRollWidget.hpp"
    "PlayheadTransition.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "PianoRollColumnScene.cpp"
    "PianoRollNotesScene.cpp"
    "PianoRollWidget.cpp"
)
