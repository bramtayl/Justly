target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "VoicesLegend.hpp"
    "NotesScene.hpp"
    "PianoRollWidget.hpp"
    "PitchAxis.hpp"
    "PlayheadTransition.hpp"
    "SceneWithView.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "VoicesLegend.cpp"
    "NotesScene.cpp"
    "PianoRollWidget.cpp"
    "PitchAxis.cpp"
    "SceneWithView.cpp"
)
