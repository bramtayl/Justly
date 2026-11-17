target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "FileOpener.hpp"
    "XMLChildren.hpp"
    "XMLDocument.hpp"
    "XMLValidator.hpp"
    "measure_order.hpp"
    "musicxml_import.hpp"
    "musicxml_reader.hpp"
    "song_file.hpp"
    "xml_helpers.hpp"
    "zip_reader.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "FileOpener.cpp"
    "XMLDocument.cpp"
    "XMLValidator.cpp"
    "measure_order.cpp"
    "musicxml_import.cpp"
    "musicxml_reader.cpp"
    "song_file.cpp"
    "xml_helpers.cpp"
    "zip_reader.cpp"
)
