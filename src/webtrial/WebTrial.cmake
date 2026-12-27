# The web editor (D684, docs/design/web-ui-trial.md): the page in JUCE's WebBrowserComponent, WebView2 on Windows, the
# system's web view on the Mac (WKWebView) and Linux (WebKitGTK, NEEDS_WEB_BROWSER in CMakeLists.txt). Included by
# CMakeLists.txt before juce_add_plugin, so JUCE's FindWebView2 finds the package here.
#
# Windows: WebView2's headers and its static loader come in Microsoft's NuGet package. No NuGet client and no
# installer: the package is a zip, fetched once from nuget.org (Microsoft's package source) into this build folder,
# checked against its SHA-256 and unpacked where JUCE_WEBVIEW2_PACKAGE_LOCATION points. The WebView2 runtime itself is
# part of Windows 11.

if(WIN32)
    set(COOLSYNTH_WEBVIEW2_VERSION "1.0.3485.44") # the version JUCE 9.0.5's FindWebView2 names
    set(COOLSYNTH_WEBVIEW2_SHA256 "bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e")
    set(coolsynth_webview2_zip "${CMAKE_BINARY_DIR}/nuget/download/microsoft.web.webview2.${COOLSYNTH_WEBVIEW2_VERSION}.nupkg")
    set(coolsynth_webview2_dir "${CMAKE_BINARY_DIR}/nuget/packages/Microsoft.Web.WebView2.${COOLSYNTH_WEBVIEW2_VERSION}")

    if(NOT EXISTS "${coolsynth_webview2_zip}")
        file(DOWNLOAD "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${COOLSYNTH_WEBVIEW2_VERSION}"
            "${coolsynth_webview2_zip}"
            EXPECTED_HASH SHA256=${COOLSYNTH_WEBVIEW2_SHA256}
            TLS_VERIFY ON
            STATUS coolsynth_webview2_status)
        list(GET coolsynth_webview2_status 0 coolsynth_webview2_code)
        if(NOT coolsynth_webview2_code EQUAL 0)
            message(FATAL_ERROR "Could not fetch the WebView2 package: ${coolsynth_webview2_status}")
        endif()
    endif()

    file(SHA256 "${coolsynth_webview2_zip}" coolsynth_webview2_hash)
    if(NOT coolsynth_webview2_hash STREQUAL COOLSYNTH_WEBVIEW2_SHA256)
        message(FATAL_ERROR "The WebView2 package's SHA-256 is not the expected one: ${coolsynth_webview2_zip}")
    endif()

    if(NOT EXISTS "${coolsynth_webview2_dir}/build/native/include/WebView2.h")
        file(ARCHIVE_EXTRACT INPUT "${coolsynth_webview2_zip}" DESTINATION "${coolsynth_webview2_dir}")
    endif()

    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${CMAKE_BINARY_DIR}/nuget/packages")
endif()

# The pages, built into the program: the Play view page, the folder every page shares and the looks' three pictures,
# zipped under their paths in the checkout (src/webtrial/page-play/index.html, ...), as JUCE's WebViewPluginDemo
# serves its zip (WebTrialView.cpp). COOLSYNTH_WEB_PAGES naming a checkout at run time reads them from its disk instead.
set(coolsynth_pages_root "${CMAKE_CURRENT_SOURCE_DIR}")
file(GLOB_RECURSE coolsynth_page_files CONFIGURE_DEPENDS RELATIVE "${coolsynth_pages_root}"
    "${coolsynth_pages_root}/src/webtrial/page-play/*"
    "${coolsynth_pages_root}/src/webtrial/shared/*")
list(FILTER coolsynth_page_files EXCLUDE REGEX "(__pycache__|\\.py$|\\.md$)")
list(APPEND coolsynth_page_files
    docs/design/prototyping/kit/panel-title.png
    docs/design/prototyping/kit/panel-pattern-ice.png
    docs/design/prototyping/kit/panel-pattern-fresh.png)
list(JOIN coolsynth_page_files "\n" coolsynth_page_lines)
set(coolsynth_pages_list "${CMAKE_CURRENT_BINARY_DIR}/coolsynth-pages/files.txt")
file(CONFIGURE OUTPUT "${coolsynth_pages_list}" CONTENT "${coolsynth_page_lines}\n" @ONLY)
list(TRANSFORM coolsynth_page_files PREPEND "${coolsynth_pages_root}/" OUTPUT_VARIABLE coolsynth_page_paths)
set(coolsynth_pages_zip "${CMAKE_CURRENT_BINARY_DIR}/coolsynth-pages/CoolSynthPages.zip")
add_custom_command(OUTPUT "${coolsynth_pages_zip}"
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${coolsynth_pages_zip}" --format=zip "--files-from=${coolsynth_pages_list}"
    WORKING_DIRECTORY "${coolsynth_pages_root}"
    DEPENDS ${coolsynth_page_paths} "${coolsynth_pages_list}"
    COMMENT "Zipping the web editor's pages"
    VERBATIM)
juce_add_binary_data(CoolSynthPages
    HEADER_NAME CoolSynthPages.h
    NAMESPACE CoolSynthPages
    SOURCES "${coolsynth_pages_zip}")
