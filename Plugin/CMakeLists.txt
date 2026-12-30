# The Phosphene plugin: VST3 and Standalone around the framework-free core.
#
# NEEDS_MIDI_OUTPUT is what makes the VST3 wrapper offer an event output bus; the processor writes
# the score's notes into it (PluginProcessor.cpp, "MIDI out"). MIDI input since 23.09.2026, for
# controllers only: MIDI learn puts a hardware knob on any parameter (phos/MidiMap.h). The generator
# still plays itself; notes coming in are ignored.
juce_add_plugin(Phosphene
    COMPANY_NAME                "Rene Weller"
    BUNDLE_ID                   "com.reneweller.phosphene"
    IS_SYNTH                    TRUE
    # TRUE since 23.09.2026: the plugin reads MIDI controllers for MIDI learn (phos/MidiMap.h); notes are ignored.
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    Rnwl
    PLUGIN_CODE                 Phos
    FORMATS                     ${FAMILY_PLUGIN_FORMATS}   # VST3, Standalone; AU on macOS, LV2 on Linux (Family.cmake)
    LV2URI                      "https://github.com/reneweller-coding/Phosphene"
    NEEDS_CURL                  TRUE
    VST3_CATEGORIES             Instrument Synth
    VERSION                     ${PROJECT_VERSION}
    # The logo's rings (23.09.2026, Tools/logo/make_logo.py --install rings): the standalone's window, taskbar and
    # file icon. The small one is the mark drawn for 16 to 48 pixels, where the full one's 80 points are a speckle.
    ICON_BIG                    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    ICON_SMALL                  "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon-small.png"
    PRODUCT_NAME                "Phosphene")

target_sources(Phosphene PRIVATE
    PluginProcessor.cpp
    StoreParameter.cpp
    PlugConductor.cpp
    PluginEditor.cpp
    EditorLayout.cpp
    EditorSetTab.cpp
    EditorArrange.cpp
    EditorPerform.cpp
    EditorGallery.cpp
    EditorHelp.cpp
    EditorFlow.cpp
    EditorMixer.cpp
    EditorScope.cpp
    UpdateCheck.cpp
    PhospheneLookAndFeel.cpp
    Frame.cpp LinkClock.cpp AudioStart.cpp Jam.cpp)

# The help page's text (23.09.2026, EditorHelp.cpp): the manual's prose, compiled in, so the help and the PDF
# are one text.
juce_add_binary_data(PhospheneHelpData
    HEADER_NAME PhospheneHelpData.h
    NAMESPACE PhospheneHelpData
    SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../Tools/manual/chapters.txt
            ${CMAKE_CURRENT_SOURCE_DIR}/Resources/backdrop.jpg ${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon-small.png)

target_compile_definitions(Phosphene PUBLIC
    JUCE_WEB_BROWSER=0
    # The update check fetches GitHub over https, which JUCE does on Linux only through libcurl (02.10.2026): there
    # NEEDS_CURL sets JUCE_USE_CURL itself, and the library is loaded when the check runs, so a machine without it
    # only goes without the check. Windows and macOS have their own https and keep curl out.
    $<$<NOT:$<PLATFORM_ID:Linux>>:JUCE_USE_CURL=0>
    JUCE_LOAD_CURL_SYMBOLS_LAZILY=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)
# The test switches are read with std::getenv (FAMILY_JAM_LOG, FAMILY_CUES, FAMILY_LINK ...), as in the core and in the
# tests: MSVC's C4996 on it is off here as it is there (10.11.2026; the build had come to nine warnings).
if(MSVC)
    target_compile_definitions(Phosphene PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
# ASIO in the standalone's audio dialog (Windows, 15.10.2026, as Empyrean): the Steinberg ASIO SDK under its GPLv3 option
# (since 29.10.2025), which goes with this program's AGPLv3. The SDK Steinberg publishes, where it lies beside the
# repositories (_Sources/ASIO-SDK/ASIOSDK, from https://www.steinberg.net/asiosdk); else the same headers JUCE carries.
if(WIN32)
    set(FAMILY_ASIO_SDK "${CMAKE_SOURCE_DIR}/../_Sources/ASIO-SDK/ASIOSDK/common" CACHE PATH "the ASIO SDK's common folder")
    target_compile_definitions(Phosphene PUBLIC JUCE_ASIO=1)
    if(EXISTS "${FAMILY_ASIO_SDK}/iasiodrv.h")
        target_compile_definitions(Phosphene PUBLIC JUCE_ASIO_USE_EXTERNAL_SDK=1)
        target_include_directories(Phosphene PUBLIC "${FAMILY_ASIO_SDK}")
        message(STATUS "Phosphene: ASIO from ${FAMILY_ASIO_SDK}")
    else()
        message(STATUS "Phosphene: ASIO from JUCE's copy of the SDK's headers")
    endif()
endif()

target_link_libraries(Phosphene
    PRIVATE
        PhospheneCore
        PhospheneHelpData
        juce::juce_audio_utils
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# The shipped resources, installed beside the artefacts (PluginProcessor.cpp,
# resolveResourceDirectory()): the wavetable pack and the two learned models of Phase 8. Without
# these copies the plugin has nothing to find -- PHOS_SOURCE_DATA_DIR only ever points at a source
# tree and a shipping build does not define it at all (Core/CMakeLists.txt) -- so an installed
# plugin would fall back to the six built-in tables and to the Markov composer, and never say why.
#
# The standalone gets them beside its executable; the VST3 gets them in Contents/Resources, which is
# where the VST3 specification keeps a plugin's data and the one place a host copying a bundle takes
# with it. The release staging packages exactly these two locations (Deploy/build_release.ps1) and
# the package check proves both are filled (Tools/release/check_package.ps1).
# 19.09.2026: the voice pack (Vocal.h) beside them; the core finds it through the wavetables' search path.
# 02.10.2026: on macOS the standalone is a bundle too, and its data goes to Contents/Resources -- codesign takes every
# file in Contents/MacOS for code and refuses the bundle. resolveResourceDirectory() looks there as well.
set(PHOS_RESOURCES library.phoswt melody.phosmdl bass.phosmdl voices.phosvx)
if(APPLE)
    set(PHOS_STANDALONE_RESOURCES "$<TARGET_FILE_DIR:Phosphene_Standalone>/../Resources")
else()
    set(PHOS_STANDALONE_RESOURCES "$<TARGET_FILE_DIR:Phosphene_Standalone>")
endif()
foreach(f ${PHOS_RESOURCES})
    if(TARGET Phosphene_Standalone)
        add_custom_command(TARGET Phosphene_Standalone POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${PHOS_STANDALONE_RESOURCES}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/../Core/data/${f}" "${PHOS_STANDALONE_RESOURCES}/${f}"
            VERBATIM)
    endif()
    if(TARGET Phosphene_VST3)
        add_custom_command(TARGET Phosphene_VST3 POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Phosphene_VST3>/../Resources"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/../Core/data/${f}" "$<TARGET_FILE_DIR:Phosphene_VST3>/../Resources/${f}"
            VERBATIM)
    endif()
    # 02.10.2026: the Audio Unit keeps them in its bundle's Contents/Resources as the VST3 does; the LV2 bundle has no
    # Contents, its binary lies at its top, and they lie beside it (resolveResourceDirectory() looks in both places).
    if(TARGET Phosphene_AU)
        add_custom_command(TARGET Phosphene_AU POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Phosphene_AU>/../Resources"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/../Core/data/${f}" "$<TARGET_FILE_DIR:Phosphene_AU>/../Resources/${f}"
            VERBATIM)
    endif()
    if(TARGET Phosphene_LV2)
        add_custom_command(TARGET Phosphene_LV2 POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/../Core/data/${f}" "$<TARGET_FILE_DIR:Phosphene_LV2>/${f}"
            VERBATIM)
    endif()
endforeach()

# The composer's probe renders put whole Engine objects on the stack (see Composer.cpp); the
# standalone's message thread gets the same 16 MB the offline tools get.
if(MSVC)
    target_compile_options(Phosphene PRIVATE /utf-8)
    foreach(t Phosphene_Standalone Phosphene_VST3)
        if(TARGET ${t})
            target_link_options(${t} PRIVATE "LINKER:/STACK:16777216")
        endif()
    endforeach()
elseif(APPLE AND TARGET Phosphene_Standalone)
    # The same 16 MB for the macOS app's main thread (02.10.2026); a plugin cannot set its host's.
    target_link_options(Phosphene_Standalone PRIVATE "LINKER:-stack_size,0x1000000")
endif()

# Into bin/<preset> after every build (cmake/Family.cmake, 01.10.2026): the standalone with the files it reads
# beside it, as in its build tree, and the VST3 bundle (its Resources inside).
set(PHOS_BIN_RESOURCES)
foreach(f ${PHOS_RESOURCES})
    list(APPEND PHOS_BIN_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../Core/data/${f}")
endforeach()
family_bin(Phosphene_Standalone FILES ${PHOS_BIN_RESOURCES})
family_bin(Phosphene_VST3 VST3)

family_link(Phosphene)   # Ableton Link in the standalone (cmake/Family.cmake, 02.10.2026)
