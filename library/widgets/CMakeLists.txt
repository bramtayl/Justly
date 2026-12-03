
target_sources(JustlyLibrary PUBLIC FILE_SET justly_headers FILES
    "ControlsColumn.hpp"
    "CustomIntervalRow.hpp"
    "GroupedHeader.hpp"
    "IntervalRow.hpp"
    "WindowBody.hpp"
    "SpinBoxes.hpp"
    "MainWindow.hpp"
    "TableWithHeading.hpp"
    "SwitchDelegate.hpp"
    "SwitchTable.hpp"
    "VoicesPanel.hpp"
)

target_sources(JustlyLibrary PRIVATE
    "ControlsColumn.cpp"
    "CustomIntervalRow.cpp"
    "GroupedHeader.cpp"
    "IntervalRow.cpp"
    "WindowBody.cpp"
    "SpinBoxes.cpp"
    "MainWindow.cpp"
    "TableWithHeading.cpp"
    "SwitchDelegate.cpp"
    "SwitchTable.cpp"
    "VoicesPanel.cpp"
)
