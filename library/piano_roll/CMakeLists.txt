target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "PianoRollColumnScene.hpp"
    "PianoRollNotesScene.hpp"
    "PianoRollWidget.hpp"
    "PlayheadTransition.hpp"
    "SceneWithView.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "PianoRollColumnScene.cpp"
    "PianoRollNotesScene.cpp"
    "PianoRollWidget.cpp"
    "SceneWithView.cpp"
)
