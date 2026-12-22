# Adds the XAZA skin kit to a plug-in target: include path plus its three embedded typefaces (00_CORE/ui/fonts, OFL / Apache 2.0).
#   xaza_add_identity(<target> TITLE <font> BODY <font> BOLD <font>)     font = file name without .ttf
set(XAZA_UI_DIR ${CMAKE_CURRENT_LIST_DIR})
function(xaza_add_identity target)
    cmake_parse_arguments(ID "" "TITLE;BODY;BOLD" "" ${ARGN})
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${target}_fonts)
    configure_file(${XAZA_UI_DIR}/fonts/${ID_TITLE}.ttf ${dir}/title.ttf COPYONLY)
    configure_file(${XAZA_UI_DIR}/fonts/${ID_BODY}.ttf ${dir}/regular.ttf COPYONLY)
    configure_file(${XAZA_UI_DIR}/fonts/${ID_BOLD}.ttf ${dir}/bold.ttf COPYONLY)
    juce_add_binary_data(${target}_Fonts HEADER_NAME XazaFontData.h NAMESPACE XazaFontData
        SOURCES ${dir}/title.ttf ${dir}/regular.ttf ${dir}/bold.ttf)
    set_target_properties(${target}_Fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(${target} PRIVATE ${XAZA_UI_DIR})
    target_compile_definitions(${target} PRIVATE XAZA_HAS_FONTS=1)
    target_link_libraries(${target} PRIVATE ${target}_Fonts)
endfunction()
