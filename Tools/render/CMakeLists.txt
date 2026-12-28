add_executable(phos_render main.cpp)
target_link_libraries(phos_render PRIVATE PhospheneCore)
# The data files beside it, as beside the tests and the program (28.12.2026): a build with PHOS_SHIP knows no other place,
# went on without a word with the built-in waves, and the sound check's golden levels were recorded that way.
foreach(f library.phoswt melody.phosmdl bass.phosmdl voices.phosvx)
    add_custom_command(TARGET phos_render POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/Core/data/${f}" "$<TARGET_FILE_DIR:phos_render>/${f}"
        VERBATIM)
endforeach()
if(MSVC)
    target_compile_options(phos_render PRIVATE /W4 /permissive- /utf-8)
    target_compile_definitions(phos_render PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Into bin/<preset> after every build (cmake/Family.cmake, 01.10.2026).
family_bin(phos_render)
