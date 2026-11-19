# so desktops can find and launch Justly
set(app_id "io.github.bramtayl.Justly")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/${app_id}.desktop"
    DESTINATION "share/applications")
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/${app_id}.metainfo.xml"
    DESTINATION "share/metainfo")
# file types, so desktops can open songs and scores with Justly
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/${app_id}.mime.xml"
    DESTINATION "share/mime/packages"
    RENAME "${app_id}.xml")
install(FILES "${Justly_SOURCE_DIR}/share/Justly.svg"
    DESTINATION "share/icons/hicolor/scalable/apps"
    RENAME "${app_id}.svg")
