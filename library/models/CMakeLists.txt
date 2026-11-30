target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES 
    "Cells.hpp"
    "TimelineModel.hpp"
    "NotesModel.hpp"
    "RowsModel.hpp"
    "RowsModelBase.hpp"
    "SectionsModel.hpp"
    "TableSelection.hpp"
    "UndoRowsModel.hpp"
    "VoicesModel.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "SectionsModel.cpp"
    "TimelineModel.cpp"
    "UndoRowsModel.cpp"
)
