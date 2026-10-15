target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "IntervalEditor.hpp"
    "RationalEditor.hpp"
    "StringPicker.hpp"
    "TextEditor.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "IntervalEditor.cpp"
    "RationalEditor.cpp"
    "StringPicker.cpp"
    "TextEditor.cpp"
)
