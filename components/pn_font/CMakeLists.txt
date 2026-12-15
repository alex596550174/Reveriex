set(harmony_font_c ${CMAKE_CURRENT_BINARY_DIR}/pn_harmony_font.c)
set(ui_font_c ${CMAKE_CURRENT_BINARY_DIR}/pn_ui_font.c)
set(reading_font_c ${CMAKE_CURRENT_BINARY_DIR}/pn_reading_font.c)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(ui_font "${CMAKE_CURRENT_LIST_DIR}/../../assets/fonts/reverie-ui.ttf")
    set(reading_font "${CMAKE_CURRENT_LIST_DIR}/../../assets/fonts/reverie-default.ttf")
    add_custom_command(OUTPUT ${ui_font_c} COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed_font_view.py "${ui_font}" "${reading_font}" ${ui_font_c}
        --report ${CMAKE_CURRENT_BINARY_DIR}/pn_font_view.json
        DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed_font_view.py "${ui_font}" "${reading_font}" VERBATIM)
    add_custom_command(OUTPUT ${reading_font_c} COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed_binary.py
        ${CMAKE_CURRENT_LIST_DIR}/../../assets/fonts/reverie-default.ttf ${reading_font_c} pn_reading_font --deflate-blocks 32768
        DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed_binary.py
        ${CMAKE_CURRENT_LIST_DIR}/../../assets/fonts/reverie-default.ttf VERBATIM)
    add_custom_command(OUTPUT ${harmony_font_c} COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed_binary.py ${CMAKE_CURRENT_LIST_DIR}/../../assets/fonts/HarmonyOS_Sans_Regular.ttf ${harmony_font_c} pn_harmony_font --deflate-blocks 32768 DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../../tools/embed_binary.py ${CMAKE_CURRENT_LIST_DIR}/../../assets/fonts/HarmonyOS_Sans_Regular.ttf VERBATIM)
    set_source_files_properties(${ui_font_c} ${reading_font_c} ${harmony_font_c} PROPERTIES GENERATED TRUE)
endif()
idf_component_register(SRCS pn_font.c pn_font_blob.c pn_font_zbank.c pn_font_chain.c pn_font_asset.c pn_font_set.c ${ui_font_c} ${reading_font_c} ${harmony_font_c} INCLUDE_DIRS include
    REQUIRES pn_core pn_ui pn_text pn_freetype pn_storage pn_zlib)
