cmake_minimum_required(VERSION 3.22)

# macOS (D234): Apple Silicon only, macOS 13 Ventura or newer. Set before project(), so every target takes them.
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "CoolSynth builds for Apple Silicon only (D234)")
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "The oldest macOS CoolSynth runs on (D234)")

project(CoolSynth VERSION 1.0.0 LANGUAGES C CXX) # C as well: JUCE 9 builds zlib, libpng, libjpeg and libflac as C

# A release tag's pre-release part ("-rc.1" of v1.0.0-rc.1) goes into the version label only; VERSION above holds the
# digits hosts and installers need. The release workflow names its tag in COOLSYNTH_RELEASE_TAG; it must be
# v<VERSION> with or without such a part.
set(COOLSYNTH_VERSION_SUFFIX "")
if(DEFINED ENV{COOLSYNTH_RELEASE_TAG} AND NOT "$ENV{COOLSYNTH_RELEASE_TAG}" STREQUAL "")
    string(REPLACE "." "\\." coolsynth_version_pattern "${PROJECT_VERSION}")
    if(NOT "$ENV{COOLSYNTH_RELEASE_TAG}" MATCHES "^v${coolsynth_version_pattern}(-[0-9A-Za-z.]+)?$")
        message(FATAL_ERROR "The tag $ENV{COOLSYNTH_RELEASE_TAG} does not match this version, ${PROJECT_VERSION}: set project(CoolSynth VERSION ...) to the tag's digits.")
    endif()
    set(COOLSYNTH_VERSION_SUFFIX "${CMAKE_MATCH_1}")
endif()
set(COOLSYNTH_VERSION_LABEL "${PROJECT_VERSION}${COOLSYNTH_VERSION_SUFFIX}")

# JUCE is a submodule. The release's source archive leaves it out and names the JUCE to fetch in JUCE-VERSION.txt.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/CMakeLists.txt")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE-VERSION.txt")
        file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE-VERSION.txt" coolsynth_juce_fetch REGEX "^Fetch: ")
        string(REPLACE "Fetch: " "" coolsynth_juce_fetch "${coolsynth_juce_fetch}")
        # The command on a line of its own, indented, so CMake prints it unwrapped.
        message(FATAL_ERROR "JUCE is missing from external/JUCE; JUCE-VERSION.txt names the version, the commit and the licence. In this folder run:\n  ${coolsynth_juce_fetch}")
    endif()
    message(FATAL_ERROR "JUCE is missing from external/JUCE. In this folder run:\n  git submodule update --init --recursive")
endif()

# The build settings every CoolSynth program shares come with the engine (D265).
include(external/coolsynth-engine/cmake/CoolSynthFlags.cmake)

add_subdirectory(external/JUCE)
# CLAP beside the VST3 (D216): free-audio/clap-juce-extensions, pinned in external/.
add_subdirectory(external/clap-juce-extensions EXCLUDE_FROM_ALL)

file(GLOB COOLSYNTH_BANK_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/resources/presets/*.csbank)
juce_add_binary_data(CoolSynthFactoryBank
    HEADER_NAME FactoryBankData.h
    NAMESPACE FactoryBankData
    SOURCES ${COOLSYNTH_BANK_FILES})

include(CTest)
# The engine (D265), its own repository as a submodule: its sources, its data and its own test program.
add_subdirectory(external/coolsynth-engine)

option(COOLSYNTH_ENABLE_VST3_USER_INSTALL
    "Copy CoolSynth.vst3 to the per-user Windows VST3 folder after build"
    OFF)

if (WIN32)
    file(TO_CMAKE_PATH
        "$ENV{LOCALAPPDATA}/Programs/Common/VST3"
        COOLSYNTH_VST3_USER_DIR)
endif()

# The web editor (D684, docs/design/screen.md): the page in JUCE's browser, WebView2 on Windows, WKWebView on
# the Mac, WebKitGTK on Linux; its pages built into the program. Always built.
include(src/screen/Screen.cmake)

juce_add_plugin(CoolSynth
    COMPANY_NAME "tomcoolpxl"
    PRODUCT_NAME "CoolSynth"
    PLUGIN_NAME "CoolSynth"
    PLUGIN_MANUFACTURER_CODE Tcpx
    PLUGIN_CODE Csyn
    # Fixed from 1.0 on with the codes above and CLAP_ID below (tests/CompatibilityTests.cpp): JUCE's own default for
    # this company and target, written out so a renamed target keeps it.
    BUNDLE_ID com.tomcoolpxl.CoolSynth
    # AU (AUv2, D234, D624) is built on the Mac only: JUCE leaves it out on Windows and Linux.
    FORMATS Standalone VST3 AU
    # An instrument ('aumu'), written out though IS_SYNTH gives it already, so a later MIDI setting cannot turn it into
    # a music effect. Not sandbox-safe: CoolSynth reads Music/CoolSynth and Documents, writes its settings and may open
    # its MCP port and the MiniLab's MIDI ports.
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    AU_SANDBOX_SAFE FALSE
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    # Two knobs over a little keyboard (D209): the app's icon, and the VST3 bundle's in Explorer.
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/coolsynth-icon-512.png"
    COPY_PLUGIN_AFTER_BUILD ${COOLSYNTH_ENABLE_VST3_USER_INSTALL}
    VST3_COPY_DIR "${COOLSYNTH_VST3_USER_DIR}"
    NEEDS_WEBVIEW2 TRUE # the web editor's WebView2 loader, linked statically
    NEEDS_WEB_BROWSER TRUE) # Linux: WebKitGTK for the web editor, and JUCE's JUCE_WEB_BROWSER from it

# The CLAP version (D216): its remote control pages let a controller's knobs follow the panel's page in Bitwig,
# Reaper, FL Studio and Studio One. Stepped parameters keep their steps (DISCRETE).
clap_juce_extensions_plugin(TARGET CoolSynth
    CLAP_ID "com.tomcoolpxl.coolsynth"
    CLAP_FEATURES instrument synthesizer stereo
    # No "#readme" anchor: a '#' in a define is dropped by the Ninja and Makefile generators (the repository's page
    # opens on the README anyway).
    CLAP_MANUAL_URL "https://github.com/tomcoolpxl/CoolSynth"
    CLAP_SUPPORT_URL "https://github.com/tomcoolpxl/CoolSynth/issues"
    CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE)

add_custom_target(UpdateBuildInfo ALL
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DPROJECT_VERSION=${COOLSYNTH_VERSION_LABEL}
        -DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/GeneratedBuildInfo.h
        -P ${CMAKE_CURRENT_SOURCE_DIR}/scripts/GenerateBuildInfo.cmake
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/GeneratedBuildInfo.h
)

# MIDI, preset, UI and standalone sources shared by the plugin, the test runner and the tools; the engine's come
# with coolsynth_engine. Kept in one list so the targets cannot drift apart.
set(COOLSYNTH_SHARED_SOURCES
    src/BuildInfo.cpp
    src/presets/BankFile.cpp
    src/presets/FactoryPresets.cpp
    src/presets/PatchState.cpp
    src/presets/MySounds.cpp
    src/presets/Ratings.cpp
    src/midi/ControllerMap.cpp
    src/midi/ControllerSetup.cpp
    src/parameters/ParameterLayout.cpp
    src/parameters/v3/SlotParameters.cpp
    src/parameters/v3/PartParameters.cpp
    src/interface/InterfaceModel.cpp
    src/interface/SoundCatalog.cpp
    src/interface/ControllerSetupCard.cpp
    src/interface/IdleRules.cpp
    src/interface/PartNames.cpp
    src/interface/ModRoutings.cpp
    src/interface/SlotClipboard.cpp
    src/interface/ControllerInput.cpp
    src/interface/RouteLines.cpp
    src/interface/CardSettings.cpp
    src/interface/Pictures.cpp
    src/interface/PictureEdit.cpp
    src/interface/Modulators.cpp
    src/interface/MenuSpec.cpp
    src/interface/KeysRules.cpp
    src/interface/Chain.cpp
    src/interface/Cards.cpp
    src/interface/SlotMenu.cpp
    src/interface/ViewSteps.cpp
    src/interface/LayerMenu.cpp
    src/interface/Preferences.cpp
    src/interface/SampleTab.cpp
    src/interface/AddFiles.cpp
    src/interface/SettingMenu.cpp
    src/interface/ArpPattern.cpp
    src/interface/ComputerKeys.cpp
    src/interface/HintCard.cpp
    src/plugin/RemoteControlPages.cpp
    src/plugin/ClapHostModulation.cpp
    src/plugin/LiveState.cpp
    src/plugin/PreviewPhrases.cpp
    src/plugin/SampleChoices.cpp
    src/plugin/OwnFiles.cpp
    src/plugin/RetiredSources.cpp
    src/plugin/UserFileLevel.cpp
    src/plugin/SynthAudioProcessor.cpp
    src/standalone/CoolSynthStandaloneApp.cpp
    src/standalone/SettingsStore.cpp
    src/standalone/StandaloneAudioSupport.cpp
    src/interface/MiniLab3Driver.cpp
    src/mcp/McpServer.cpp
    src/mcp/SynthLookups.cpp
    src/mcp/CoolSynthTools.cpp
    src/screen/WindowPicture.cpp)

target_sources(CoolSynth PRIVATE ${COOLSYNTH_SHARED_SOURCES})

target_include_directories(CoolSynth
    PRIVATE
        src
        ${CMAKE_CURRENT_BINARY_DIR})

target_compile_features(CoolSynth PUBLIC cxx_std_20)

target_compile_definitions(CoolSynth
    PUBLIC
        # the web editor's browser. On Linux JUCE sets it on this target too, from NEEDS_WEB_BROWSER above: the
        # same value, so the two agree; this one, PUBLIC, also reaches the format targets (CoolSynth_VST3 ...).
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        # No VST2 build has ever shipped, so the VST3 does not need to masquerade as
        # one. This is JUCE's recommended setting for a VST3-only plugin and makes the
        # VST2/VST3 parameter-ID conflict check pass without suppressing it.
        JUCE_VST3_CAN_REPLACE_VST2=0
    PRIVATE
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

add_dependencies(CoolSynth UpdateBuildInfo)

# The plugin's and the app's editor, the web editor, with JUCE's browser
target_sources(CoolSynth PRIVATE src/screen/ScreenView.cpp src/screen/WebEditor.cpp
                                 src/screen/HostKeys.cpp src/screen/NativeDrop.cpp src/screen/LinkBridge.cpp)
target_compile_definitions(CoolSynth PUBLIC JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
target_link_libraries(CoolSynth PRIVATE CoolSynthPages juce::juce_gui_extra)

# The screen's own test host (docs/design/screen.md, "The test host"): the built VST3 twice, its web editors
# opened, closed, resized and typed into by a fixed sequence, a log in the temp folder. Not part of ALL; it builds
# nothing else and copies nothing anywhere. Windows only: it drives the editors through Win32.
if (WIN32)
    juce_add_gui_app(CoolSynthScreenHost PRODUCT_NAME "CoolSynthScreenHost")
    set_target_properties(CoolSynthScreenHost PROPERTIES EXCLUDE_FROM_ALL TRUE)
    target_sources(CoolSynthScreenHost PRIVATE src/screen/host/ScreenHost.cpp)
    target_include_directories(CoolSynthScreenHost PRIVATE src)
    target_compile_features(CoolSynthScreenHost PUBLIC cxx_std_20)
    target_compile_definitions(CoolSynthScreenHost
        PRIVATE
            JUCE_PLUGINHOST_VST3=1
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            COOLSYNTH_SCREEN_HOST_VST3="${CMAKE_BINARY_DIR}/CoolSynth_artefacts/$<CONFIG>/VST3/CoolSynth.vst3")
    target_link_libraries(CoolSynthScreenHost
        PRIVATE
            juce::juce_audio_processors
            juce::juce_gui_basics
            coolsynth_config_flags
            juce::juce_recommended_warning_flags)
endif()

target_link_libraries(CoolSynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        clap_juce_extensions
        CoolSynthFactoryBank
        coolsynth_engine
        coolsynth_config_flags
        juce::juce_recommended_warning_flags)

if(BUILD_TESTING)
    juce_add_console_app(CoolSynthMidiLearnTests NEEDS_WEBVIEW2 TRUE NEEDS_WEB_BROWSER TRUE) # the link's tests, below

    target_sources(CoolSynthMidiLearnTests
        PRIVATE
            tests/MidiLearnTests.cpp
            tests/ControllerTests.cpp
            external/coolsynth-engine/tests/AudioThreadAlarm.cpp
            tests/AudioScenarioTests.cpp
            tests/ClickDetectorTests.cpp
            tests/V3EarlierSoundTests.cpp
            tests/LoadWithoutPanicTests.cpp
            tests/ArpCarryTests.cpp
            tests/PreviewOnPickTests.cpp
            tests/LatencyTests.cpp
            tests/AudioDeviceChoiceTests.cpp
            tests/InterfaceModelTests.cpp
            tests/PatchStateTests.cpp
            tests/StabilityAndDisconnectTests.cpp
            tests/V3ParameterTests.cpp
            tests/V3LfoTests.cpp
            tests/V3MatrixTests.cpp
            tests/V3GlobalModulatorTests.cpp
            tests/V3DelayTests.cpp
            tests/V3WavetableTests.cpp
            tests/V3SvfTests.cpp
            tests/V3ReverbTests.cpp
            tests/V3LoFiTests.cpp
            tests/V3ModernFxTests.cpp
            tests/V3ChordTests.cpp
            tests/V3PartsTests.cpp
            tests/V3InsertTests.cpp
            tests/V3RoomTests.cpp
            tests/V3PitchTests.cpp
            tests/V3StutterTests.cpp
            tests/V3VintageChorusTests.cpp
            tests/V3TremoloTests.cpp
            tests/ArpStepLanesTests.cpp
            tests/OwnRecordingsTests.cpp
            tests/QualityFollowerTests.cpp
            tests/SampleEndTests.cpp
            tests/DeterminismTests.cpp
            tests/V3VoiceCapTests.cpp
            tests/McpServerTests.cpp
            tests/V3InstrumentTests.cpp
            tests/V3PressureTests.cpp
            tests/V3UserSoundTests.cpp
            tests/V3SliceTests.cpp
            tests/V3BankTests.cpp
            tests/HostedPluginTests.cpp
            tests/HostedClapTests.cpp
            tests/ParameterRoundTripTests.cpp
            tests/PanelModelTests.cpp
            tests/LiveStateTests.cpp
            tests/ArpPatternTests.cpp
            tests/SlotClipboardTests.cpp
            tests/PanelSamplesTests.cpp
            tests/LoadingReviewTests.cpp
            tests/EditingReviewTests.cpp
            tests/EditingModulationTests.cpp
            tests/EditingUndoTests.cpp
            tests/EditingLastPolishTests.cpp
            tests/AtelierFirstTests.cpp
            tests/MatrixPickTests.cpp
            tests/FirstMinutesTests.cpp
            tests/PlayingWithoutKeyboardTests.cpp
            tests/TempoAndOpeningTests.cpp
            tests/MacrosSaveWheelsTests.cpp
            tests/ControllerFixesTests.cpp
            tests/MidiChannelTests.cpp
            tests/PitchRouteTests.cpp
            tests/KeepingFixesTests.cpp
            tests/HostNamesTests.cpp
            tests/CompatibilityTests.cpp
            tests/ScreensTruthTests.cpp
            tests/IdleKnobsTests.cpp
            tests/ControllerWordsTests.cpp
            tests/RepairFaultsTests.cpp
            tests/RepairPinsShadowTests.cpp
            tests/PinsTests.cpp
            tests/PickedChangesTests.cpp
            tests/BankRoutesTests.cpp
            tests/Fixes0122Tests.cpp
            tests/PrototypingFactsTests.cpp
            tests/EgTargetWheelTests.cpp
            tests/AccentSlideDiodeTests.cpp
            tests/RetiredSourcesTests.cpp
            tests/StandaloneStartTests.cpp
            tests/Release0220Tests.cpp
            tests/Release0230Tests.cpp
            tests/Release0250Tests.cpp
            tests/Release0290Tests.cpp
            tests/Release0290ArpTests.cpp
            tests/Release0310Tests.cpp
            tests/Release0320Tests.cpp
            tests/Release0330Tests.cpp
            tests/Release0330EditTests.cpp
            tests/Release0340SoundTests.cpp
            tests/Release0350EqTests.cpp
            tests/Release0350ArpTests.cpp
            tests/Release0350LooseTests.cpp
            tests/Release0350MidiTests.cpp
            tests/TempoClockSaveTests.cpp
            ${COOLSYNTH_SHARED_SOURCES})

    target_include_directories(CoolSynthMidiLearnTests
        PRIVATE
            src
            external/coolsynth-engine/tests # the engine's test helpers
            ${CMAKE_CURRENT_BINARY_DIR}
    )

    # The Mac's audio-thread watch rebinds the program's own imports with fishhook (the engine's tests/fishhook, D272).
    if(APPLE)
        target_sources(CoolSynthMidiLearnTests PRIVATE external/coolsynth-engine/tests/fishhook/fishhook.c)
        set_source_files_properties(external/coolsynth-engine/tests/fishhook/fishhook.c PROPERTIES COMPILE_OPTIONS -w)
    endif()

    target_compile_features(CoolSynthMidiLearnTests PUBLIC cxx_std_20)

    target_compile_definitions(CoolSynthMidiLearnTests
        PRIVATE
            COOLSYNTH_BUILD_VERSION="${COOLSYNTH_VERSION_LABEL}"
            COOLSYNTH_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
            # The test program hosts the built VST3 as a DAW does (D228, tests/HostedPluginTests.cpp).
            JUCE_PLUGINHOST_VST3=1
            COOLSYNTH_VST3_BUNDLE="${CMAKE_BINARY_DIR}/CoolSynth_artefacts/$<CONFIG>/VST3/CoolSynth.vst3"
            # and the built CLAP, as a CLAP host does, for its modulation (0.30.0, tests/HostedClapTests.cpp)
            COOLSYNTH_CLAP_FILE="${CMAKE_BINARY_DIR}/CoolSynth_artefacts/$<CONFIG>/CLAP/CoolSynth.clap")

    add_dependencies(CoolSynthMidiLearnTests UpdateBuildInfo)
    if(TARGET CoolSynth_VST3)
        add_dependencies(CoolSynthMidiLearnTests CoolSynth_VST3) # the plugin it hosts is today's
    endif()
    if(TARGET CoolSynth_CLAP)
        add_dependencies(CoolSynthMidiLearnTests CoolSynth_CLAP)
    endif()

    target_link_libraries(CoolSynthMidiLearnTests
        PRIVATE
            juce::juce_core
            juce::juce_audio_basics
            juce::juce_audio_devices
            juce::juce_audio_processors
            juce::juce_audio_utils
            juce::juce_gui_basics
            juce::juce_dsp
            clap_juce_extensions
            CoolSynthFactoryBank
            coolsynth_engine
            coolsynth_config_flags
            coolsynth_counted_new # its operator new counts (D408)
            juce::juce_recommended_warning_flags
    )

    # The link (tests/LinkBridgeTests.cpp): the program holds the web editor's sources and defines as the plugin does
    target_sources(CoolSynthMidiLearnTests PRIVATE src/screen/ScreenView.cpp src/screen/WebEditor.cpp
                                                   src/screen/HostKeys.cpp src/screen/NativeDrop.cpp src/screen/LinkBridge.cpp tests/LinkBridgeTests.cpp)
    target_compile_definitions(CoolSynthMidiLearnTests
        PRIVATE
            JUCE_WEB_BROWSER=1
            JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
    target_link_libraries(CoolSynthMidiLearnTests PRIVATE CoolSynthPages juce::juce_gui_extra)

    add_test(NAME CoolSynthMidiLearnTests COMMAND CoolSynthMidiLearnTests)
    # Its every-preset groups grow with the bank: a plain ctest runs the suite and the bank-wide click guard in one go,
    # about 1940 s and 1430 s here with 209 sounds; 5400 leaves room for a loaded machine.
    set_tests_properties(CoolSynthMidiLearnTests PROPERTIES TIMEOUT 5400)
endif()

# Offline preset renderer (a preset playing given notes, to a WAV file). Not part of ALL:
#   cmake --build <build-dir> --config <Config> --target CoolSynthRender
juce_add_console_app(CoolSynthRender)
set_target_properties(CoolSynthRender PROPERTIES EXCLUDE_FROM_ALL TRUE)

target_sources(CoolSynthRender
    PRIVATE
        tools/RenderPreset.cpp
        ${COOLSYNTH_SHARED_SOURCES})

target_include_directories(CoolSynthRender
    PRIVATE
        src
        ${CMAKE_CURRENT_BINARY_DIR})

target_compile_features(CoolSynthRender PUBLIC cxx_std_20)

target_compile_definitions(CoolSynthRender
    PRIVATE
        COOLSYNTH_BUILD_VERSION="${PROJECT_VERSION}")

add_dependencies(CoolSynthRender UpdateBuildInfo)

target_link_libraries(CoolSynthRender
    PRIVATE
        juce::juce_core
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_gui_basics
        juce::juce_dsp
        clap_juce_extensions
        CoolSynthFactoryBank
        coolsynth_engine
        coolsynth_config_flags
        juce::juce_recommended_warning_flags)

# Offline preset-loudness tool. Not part of ALL: build it on demand with
#   cmake --build <build-dir> --config <Config> --target CoolSynthPresetNormalizer
juce_add_console_app(CoolSynthPresetNormalizer)
set_target_properties(CoolSynthPresetNormalizer PROPERTIES EXCLUDE_FROM_ALL TRUE)

target_sources(CoolSynthPresetNormalizer
    PRIVATE
        tools/NormalizePresets.cpp
        ${COOLSYNTH_SHARED_SOURCES})

target_include_directories(CoolSynthPresetNormalizer
    PRIVATE
        src
        ${CMAKE_CURRENT_BINARY_DIR})

target_compile_features(CoolSynthPresetNormalizer PUBLIC cxx_std_20)

target_compile_definitions(CoolSynthPresetNormalizer
    PRIVATE
        COOLSYNTH_BUILD_VERSION="${PROJECT_VERSION}")

add_dependencies(CoolSynthPresetNormalizer UpdateBuildInfo)

target_link_libraries(CoolSynthPresetNormalizer
    PRIVATE
        juce::juce_core
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_gui_basics
        juce::juce_dsp
        clap_juce_extensions
        CoolSynthFactoryBank
        coolsynth_engine
        coolsynth_config_flags
        juce::juce_recommended_warning_flags)

# Packs the sampled-instrument library once (decision D163). Not part of ALL: build it on demand with
#   cmake --build <build-dir> --config <Config> --target CoolSynthPackLibrary
juce_add_console_app(CoolSynthPackLibrary)
set_target_properties(CoolSynthPackLibrary PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(CoolSynthPackLibrary PRIVATE tools/PackLibrary.cpp ${COOLSYNTH_SHARED_SOURCES})
target_include_directories(CoolSynthPackLibrary PRIVATE src ${CMAKE_CURRENT_BINARY_DIR})
target_compile_features(CoolSynthPackLibrary PUBLIC cxx_std_20)
target_compile_definitions(CoolSynthPackLibrary PRIVATE COOLSYNTH_BUILD_VERSION="${PROJECT_VERSION}")
add_dependencies(CoolSynthPackLibrary UpdateBuildInfo)
target_link_libraries(CoolSynthPackLibrary
    PRIVATE
        juce::juce_core
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_gui_basics
        juce::juce_dsp
        clap_juce_extensions
        CoolSynthFactoryBank
        coolsynth_engine
        coolsynth_config_flags
        juce::juce_recommended_warning_flags)
