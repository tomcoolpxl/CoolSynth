cmake_minimum_required(VERSION 3.22)

# macOS (D234): Apple Silicon only, macOS 13 Ventura or newer. Set before project(), so every target takes them.
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "CoolSynth builds for Apple Silicon only (D234)")
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "The oldest macOS CoolSynth runs on (D234)")

project(CoolSynth VERSION 0.35.1 LANGUAGES C CXX) # C as well: JUCE 9 builds zlib, libpng, libjpeg and libflac as C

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

juce_add_binary_data(CoolSynthImages
    SOURCES
        resources/icon/coolsynth-icon-512.png) # the icon beside the version in Preferences

# The interface's typefaces (D375, WP01; 0.13.0, D560): the outside designer's Inter and JetBrains Mono, made from the
# prototyping kit's files (Inter's variable font instanced at 400, 500 and 600), and Archivo ExtraBold (the title until
# 0.25.0, now the designer's picture, D606; still the kit's title face);
# Archivo SemiCondensed SemiBold and Bold only measure the widths parts take from their words. All SIL OFL 1.1. With them the
# designer's two grain pictures (resources/look), the kit's other files.
juce_add_binary_data(CoolSynthKitFonts
    HEADER_NAME KitFonts.h
    NAMESPACE KitFonts
    SOURCES
        resources/fonts/Inter-Regular.ttf
        resources/fonts/Inter-Medium.ttf
        resources/fonts/Inter-SemiBold.ttf
        resources/fonts/JetBrainsMono-Regular.ttf
        resources/fonts/JetBrainsMono-Medium.ttf
        resources/fonts/ArchivoSemiCondensed-SemiBold.ttf
        resources/fonts/ArchivoSemiCondensed-Bold.ttf
        resources/fonts/Archivo-ExtraBold.ttf
        resources/look/patternLight.png
        resources/look/patternDark.png
        resources/look/title.png) # the designer's own picture of the title (D606)

# The new interface's kit (D375, WP01): fonts, shaped text, kept images, the skin, the drawing of each primitive.
# Since WP04 the panel draws with it: it is part of the shared sources below.
set(COOLSYNTH_KIT_SOURCES
    src/ui/kit/Fonts.cpp
    src/ui/kit/KeptImages.cpp
    src/ui/kit/Skin.cpp
    src/ui/kit/Draw.cpp
    src/ui/kit/TopCard.cpp)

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

# A trial, never released (docs/design/web-ui-trial.md): the top strip as a web page in a second window of the app,
# started with --web-trial. Off: nothing of it is compiled and no WebView2 is needed. Build it in build-webtrial/ only.
option(COOLSYNTH_WEB_TRIAL "Build the web UI trial window into the standalone app (WebView2, WKWebView, WebKitGTK)" OFF)
if (COOLSYNTH_WEB_TRIAL)
    include(src/webtrial/WebTrial.cmake)
endif()

juce_add_plugin(CoolSynth
    COMPANY_NAME "tomcoolpxl"
    PRODUCT_NAME "CoolSynth"
    PLUGIN_NAME "CoolSynth"
    PLUGIN_MANUFACTURER_CODE Tcpx
    PLUGIN_CODE Csyn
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
    NEEDS_WEBVIEW2 ${COOLSYNTH_WEB_TRIAL} # the web UI trial's WebView2 loader, linked statically; OFF: none
    NEEDS_WEB_BROWSER ${COOLSYNTH_WEB_TRIAL}) # Linux: WebKitGTK for the trial, and JUCE's JUCE_WEB_BROWSER from it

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
        -DPROJECT_VERSION=${PROJECT_VERSION}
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
    src/plugin/PanelEditor.cpp
    src/plugin/panel/Board.cpp
    src/plugin/panel/PlayStrip.cpp
    src/plugin/panel/SoundList.cpp
    src/plugin/panel/KeysRow.cpp
    src/plugin/panel/HintPopup.cpp
    src/plugin/panel/Editor.cpp
    src/plugin/panel/Matrix.cpp
    src/interface/RouteLines.cpp
    src/interface/CardSettings.cpp
    src/plugin/panel/Rack.cpp
    src/interface/Pictures.cpp
    src/plugin/panel/Sources.cpp
    src/interface/Modulators.cpp
    src/interface/MenuSpec.cpp
    src/interface/KeysRules.cpp
    src/interface/Chain.cpp
    src/interface/Cards.cpp
    src/interface/SlotMenu.cpp
    src/interface/ViewSteps.cpp
    src/plugin/panel/PictureEdit.cpp
    src/plugin/panel/SampleScreen.cpp
    src/plugin/panel/PictureEditEqStep.cpp
    src/plugin/panel/Drag.cpp
    src/plugin/panel/Prefs.cpp
    src/plugin/panel/Controller.cpp
    src/plugin/panel/Menu.cpp
    src/interface/SettingMenu.cpp
    src/plugin/panel/ArpBox.cpp
    src/interface/ArpPattern.cpp
    src/plugin/panel/ArpScreen.cpp
    src/plugin/panel/ArpStepGrid.cpp
    src/plugin/panel/ChordKeys.cpp
    src/plugin/panel/SmallBox.cpp
    src/plugin/panel/AboutBox.cpp
    src/plugin/panel/Browser.cpp
    src/plugin/panel/SaveSound.cpp
    src/plugin/panel/Focus.cpp
    src/plugin/panel/AccessTree.cpp
    src/plugin/panel/KeyRouter.cpp
    src/interface/ComputerKeys.cpp
    src/plugin/panel/Announcer.cpp
    src/plugin/panel/AnnouncerWindows.cpp
    src/plugin/panel/WindowFrame.cpp
    src/ui/controls/Knob.cpp
    ${COOLSYNTH_KIT_SOURCES}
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
    src/mcp/CoolSynthTools.cpp)

target_sources(CoolSynth PRIVATE ${COOLSYNTH_SHARED_SOURCES})

target_include_directories(CoolSynth
    PRIVATE
        src
        ${CMAKE_CURRENT_BINARY_DIR})

target_compile_features(CoolSynth PUBLIC cxx_std_20)

target_compile_definitions(CoolSynth
    PUBLIC
        # 0; 1 only for the web UI trial. On Linux JUCE sets it on this target too, from NEEDS_WEB_BROWSER above: the
        # same value, so the two agree; this one, PUBLIC, also reaches the format targets (CoolSynth_VST3 ...).
        JUCE_WEB_BROWSER=$<IF:$<BOOL:${COOLSYNTH_WEB_TRIAL}>,1,0>
        JUCE_USE_CURL=0
        # No VST2 build has ever shipped, so the VST3 does not need to masquerade as
        # one. This is JUCE's recommended setting for a VST3-only plugin and makes the
        # VST2/VST3 parameter-ID conflict check pass without suppressing it.
        JUCE_VST3_CAN_REPLACE_VST2=0
    PRIVATE
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

add_dependencies(CoolSynth UpdateBuildInfo)

if (COOLSYNTH_WEB_TRIAL)
    # The trial's window, with JUCE's browser (JUCE_WEB_BROWSER above is 1 with the trial on) on WebView2.
    # and the plugin's web editor (COOLSYNTH_WEB_EDITOR=1 at start), on the same view
    target_sources(CoolSynth PRIVATE src/webtrial/WebTrialView.cpp src/webtrial/WebTrialWindow.cpp src/webtrial/WebEditor.cpp
                                     src/webtrial/HostKeys.cpp src/webtrial/LinkBridge.cpp)
    target_compile_definitions(CoolSynth
        PUBLIC
            JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        PRIVATE
            COOLSYNTH_WEB_TRIAL=1
            COOLSYNTH_WEB_TRIAL_PAGE_DIR="${COOLSYNTH_WEB_TRIAL_PAGE_DIR}")

    # The trial's own test host (docs/design/web-ui-trial.md, "The test host"): the built VST3 twice, its web editors
    # opened, closed, resized and typed into by a fixed sequence, a log in the temp folder. Not part of ALL; it builds
    # nothing else and copies nothing anywhere. Windows only: it drives the editors through Win32.
    if (WIN32)
        juce_add_gui_app(CoolSynthWebTrialHost PRODUCT_NAME "CoolSynthWebTrialHost")
        set_target_properties(CoolSynthWebTrialHost PROPERTIES EXCLUDE_FROM_ALL TRUE)
        target_sources(CoolSynthWebTrialHost PRIVATE src/webtrial/host/WebTrialHost.cpp)
        target_include_directories(CoolSynthWebTrialHost PRIVATE src)
        target_compile_features(CoolSynthWebTrialHost PUBLIC cxx_std_20)
        target_compile_definitions(CoolSynthWebTrialHost
            PRIVATE
                JUCE_PLUGINHOST_VST3=1
                JUCE_WEB_BROWSER=0
                JUCE_USE_CURL=0
                COOLSYNTH_WEB_TRIAL_HOST_VST3="${CMAKE_BINARY_DIR}/CoolSynth_artefacts/$<CONFIG>/VST3/CoolSynth.vst3")
        target_link_libraries(CoolSynthWebTrialHost
            PRIVATE
                juce::juce_audio_processors
                juce::juce_gui_basics
                coolsynth_config_flags
                juce::juce_recommended_warning_flags)
    endif()
endif()

target_link_libraries(CoolSynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        CoolSynthImages
        CoolSynthKitFonts
        clap_juce_extensions
        CoolSynthFactoryBank
        coolsynth_engine
        coolsynth_config_flags
        juce::juce_recommended_warning_flags)

if(BUILD_TESTING)
    juce_add_console_app(CoolSynthMidiLearnTests NEEDS_WEBVIEW2 ${COOLSYNTH_WEB_TRIAL}) # the trial's link tests, below

    target_sources(CoolSynthMidiLearnTests
        PRIVATE
            tests/MidiLearnTests.cpp
            tests/ControllerTests.cpp
            external/coolsynth-engine/tests/AudioThreadAlarm.cpp
            tests/AudioScenarioTests.cpp
            tests/ClickDetectorTests.cpp
            tests/V3EarlierSoundTests.cpp
            tests/LoadWithoutPanicTests.cpp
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
            tests/MatrixBackTests.cpp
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
            tests/KitTests.cpp
            tests/PanelModelTests.cpp
            tests/LiveStateTests.cpp
            tests/PanelTests.cpp
            tests/PanelLidTests.cpp
            tests/PanelRackTests.cpp
            tests/PanelLiveTests.cpp
            tests/PanelOldPartsTests.cpp
            tests/PanelArpBoxTests.cpp
            tests/ArpPatternTests.cpp
            tests/SlotClipboardTests.cpp
            tests/PanelSoundListTests.cpp
            tests/PanelBrowserTests.cpp
            tests/PanelSamplesTests.cpp
            tests/PanelKeysTests.cpp
            tests/PanelAccessTests.cpp
            tests/LoadingReviewTests.cpp
            tests/EditingReviewTests.cpp
            tests/EditingModulationTests.cpp
            tests/EditingUndoTests.cpp
            tests/EditingModKnobTests.cpp
            tests/EditingSeeingTests.cpp
            tests/EditingKnobPolishTests.cpp
            tests/EditingLastPolishTests.cpp
            tests/AtelierFirstTests.cpp
            tests/MatrixPickTests.cpp
            tests/FirstMinutesTests.cpp
            tests/PlayingWithoutKeyboardTests.cpp
            tests/TempoAndOpeningTests.cpp
            tests/MacrosSaveWheelsTests.cpp
            tests/ControllerFixesTests.cpp
            tests/KeepingFixesTests.cpp
            tests/HostNamesTests.cpp
            tests/ScreensTruthTests.cpp
            tests/IdleKnobsTests.cpp
            tests/ControllerWordsTests.cpp
            tests/StateRepairsTests.cpp
            tests/TopStripTests.cpp
            tests/LanesCardsTests.cpp
            tests/LayoutCombineTests.cpp
            tests/LayoutEnvVoicesTests.cpp
            tests/LayoutPinsTests.cpp
            tests/RepairFaultsTests.cpp
            tests/RepairPinsShadowTests.cpp
            tests/ModulationLaneTests.cpp
            tests/PinsTests.cpp
            tests/PickedChangesTests.cpp
            tests/SideColumnTests.cpp
            tests/LayoutBoardTests.cpp
            tests/WindowFoldTests.cpp
            tests/BankRoutesTests.cpp
            tests/Fixes0122Tests.cpp
            tests/PrototypingFactsTests.cpp
            tests/EgIntAmountBarTests.cpp
            tests/EgTargetWheelTests.cpp
            tests/AccentSlideDiodeTests.cpp
            tests/RetiredSourcesTests.cpp
            tests/StandaloneStartTests.cpp
            tests/PanelD2DTimingTests.cpp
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
            tests/Release0340StripTests.cpp
            tests/Release0340PanelTests.cpp
            tests/Release0350SampleTests.cpp
            tests/Release0350EqTests.cpp
            tests/Release0350ArpTests.cpp
            tests/Release0350HintTests.cpp
            tests/Release0350LooseTests.cpp
            tests/Release0350MidiTests.cpp
            tests/TempoClockSaveTests.cpp
            tests/GraphicsDeviceLoss.cpp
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
            COOLSYNTH_BUILD_VERSION="${PROJECT_VERSION}"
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
            CoolSynthImages
            CoolSynthKitFonts
            clap_juce_extensions
            CoolSynthFactoryBank
            coolsynth_engine
            coolsynth_config_flags
            coolsynth_counted_new # its operator new counts (D408)
            juce::juce_recommended_warning_flags
    )

    # The web UI trial's link (tests/LinkBridgeTests.cpp), only in the trial's build: the program then holds the trial
    # as the plugin does, its sources and defines, so every file sees one LiveState and one standalone app
    if (COOLSYNTH_WEB_TRIAL)
        target_sources(CoolSynthMidiLearnTests PRIVATE src/webtrial/WebTrialView.cpp src/webtrial/WebTrialWindow.cpp src/webtrial/WebEditor.cpp
                                                       src/webtrial/HostKeys.cpp src/webtrial/LinkBridge.cpp tests/LinkBridgeTests.cpp)
        target_compile_definitions(CoolSynthMidiLearnTests
            PRIVATE
                JUCE_WEB_BROWSER=1
                JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
                COOLSYNTH_WEB_TRIAL=1
                COOLSYNTH_WEB_TRIAL_PAGE_DIR="${COOLSYNTH_WEB_TRIAL_PAGE_DIR}")
        target_link_libraries(CoolSynthMidiLearnTests PRIVATE juce::juce_gui_extra)
    endif()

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
        CoolSynthImages
        CoolSynthKitFonts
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
        CoolSynthImages
        CoolSynthKitFonts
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
        CoolSynthImages
        CoolSynthKitFonts
        clap_juce_extensions
        CoolSynthFactoryBank
        coolsynth_engine
        coolsynth_config_flags
        juce::juce_recommended_warning_flags)
