# Bazarish project (c) 2026
cmake_minimum_required(VERSION 3.20)
project(bazarish-client-qt C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/common/CMakeLists.txt")
    message(FATAL_ERROR "no common library at ${CMAKE_CURRENT_SOURCE_DIR}/common"
        " - run: git submodule update --init --recursive")
endif()
set(BAZARISH_WITH_CHROME_TLS ON CACHE BOOL "Build the Chrome-like TLS of the link to a gateway" FORCE)
# Without it PE/COFF caps an object file at 32767 sections.
if(MINGW)
    add_compile_options(-Wa,-mbig-obj)
endif()
add_subdirectory(common bazarish-common)

# No Svg: the qsvg plugin draws the logo, and a missing Svg dev config would fail this find.
find_package(Qt6 COMPONENTS Quick QuickControls2 Qml Gui Multimedia Widgets Network Test QUIET)
if(Qt6_FOUND)
    qt_standard_project_setup(REQUIRES 6.5)

    # Separate: a missing DBus dev config must not fail the Qt6 find above.
    find_package(Qt6 COMPONENTS DBus QUIET)

    find_library(QRENCODE_LIBRARY NAMES qrencode REQUIRED)
    find_path(QRENCODE_INCLUDE_DIR NAMES qrencode.h REQUIRED)

    # Vendored QR reader (libqrencode only writes codes); not ours to lint.
    add_library(quirc STATIC
        third_party/quirc/quirc.c
        third_party/quirc/decode.c
        third_party/quirc/identify.c
        third_party/quirc/version_db.c
    )
    target_include_directories(quirc SYSTEM PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/quirc)
    target_compile_options(quirc PRIVATE -w)
    set_target_properties(quirc PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # The core keeps every account and runs with no window: no Qt Quick, no Qt QML.
    add_library(bazarish_app_shared STATIC
        app/Background.cpp
        app/Background.hpp
        app/SingleInstance.cpp
        app/SingleInstance.hpp
        app/AppSettings.cpp
        app/UiLock.cpp
        app/UiLock.hpp
        app/I2pEvents.hpp
        app/AccountCommands.hpp
        app/AccountEvents.hpp
        app/AppCommands.hpp
        app/AppEvents.hpp
        app/CoreSocket.cpp
        app/CoreSocket.hpp
        app/ContactBook.cpp
        app/ContactBook.hpp
        app/Documents.cpp
        app/Documents.hpp
        app/Wire.cpp
        app/Wire.hpp
        app/SessionShared.cpp
        app/SessionShared.hpp
        app/SystemNotes.cpp
        app/SystemNotes.hpp
        app/ChatPreview.cpp
        app/ChatPreview.hpp
        app/Markup.cpp
        app/Markup.hpp
        app/MentionText.cpp
        app/MentionText.hpp
        app/LinkFailureText.cpp
        app/LinkFailureText.hpp
        app/DelegationRenewal.hpp
        app/Translations.cpp
        app/Translations.hpp
        app/TranscriptStore.cpp
        app/TranscriptStore.hpp
        app/QtAudioIo.cpp
        app/QtAudioIo.hpp
        app/AudioRoute.cpp
        app/AudioRoute.hpp
        app/VoiceNote.cpp
    )
    target_include_directories(bazarish_app_shared PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/app
        ${SQLCIPHER_INCLUDE_DIR})
    # No Qt6::Sql: its QSQLITE driver links plain libsqlite3, whose symbols SQLCipher exports too.
    target_link_libraries(bazarish_app_shared PUBLIC bazarish_client ${SQLCIPHER_LIBRARY}
        Qt6::Core Qt6::Multimedia Qt6::Network)
    target_compile_options(bazarish_app_shared PRIVATE -Wall -Wextra)

    set(kFfmpegLibraries avformat avcodec avutil swscale swresample)
    add_library(bazarish_ffmpeg INTERFACE)
    if(ANDROID)
        # Qt for Android ships these libraries without headers.
        find_path(FFMPEG_INCLUDE_DIR libavcodec/avcodec.h REQUIRED)
        target_include_directories(bazarish_ffmpeg INTERFACE ${FFMPEG_INCLUDE_DIR})
        foreach(library IN LISTS kFfmpegLibraries)
            find_library(FFMPEG_${library}_LIBRARY ${library} REQUIRED)
            target_link_libraries(bazarish_ffmpeg INTERFACE ${FFMPEG_${library}_LIBRARY})
        endforeach()
    else()
        find_package(PkgConfig REQUIRED)
        list(TRANSFORM kFfmpegLibraries PREPEND lib OUTPUT_VARIABLE kFfmpegModules)
        pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET ${kFfmpegModules})
        target_link_libraries(bazarish_ffmpeg INTERFACE PkgConfig::FFMPEG)
    endif()

    add_library(bazarish_app_core STATIC
        app/CoreMain.cpp
        app/CoreMain.hpp
        app/I2pService.cpp
        app/I2pService.hpp
        app/CoreHost.cpp
        app/CoreHost.hpp
        app/LatestRelease.cpp
        app/LatestRelease.hpp
        app/UpdateCheck.cpp
        app/UpdateCheck.hpp
        app/ReleaseKey.hpp
        app/UpdateDownload.cpp
        app/UpdateDownload.hpp
        app/DownloadRow.cpp
        app/DownloadRow.hpp
        app/NetworkWatch.cpp
        app/NetworkWatch.hpp
        app/DataMove.cpp
        app/DataMove.hpp
        app/CoreAccount.cpp
        app/CoreAccount.hpp
        app/CoreCalls.cpp
        app/CoreChats.cpp
        app/CoreServers.cpp
        app/CoreCatalog.cpp
        app/CatalogWords.cpp
        app/CatalogWords.hpp
        app/CoreContacts.cpp
        app/CoreSending.cpp
        app/CoreTransfers.cpp
        app/PosterGrabber.cpp
        app/PosterGrabber.hpp
        app/VideoConverter.cpp
        app/VideoConverter.hpp
        app/VideoConversion.cpp
        app/VideoConversion.hpp
        app/MessageIngest.cpp
        app/MessageIngest.hpp
        app/OperationLog.cpp
        app/OperationLog.hpp
        app/SessionWorker.cpp
        app/SessionWorker.hpp
        app/CallTones.cpp
        app/CallTones.hpp
        app/Notifier.cpp
        app/Notifier.hpp
        app/NotifySound.cpp
        app/NotifySound.hpp
        app/Ringtone.cpp
        app/Ringtone.hpp
    )
    target_link_libraries(bazarish_app_core PUBLIC bazarish_app_shared Qt6::QmlIntegration)
    target_link_libraries(bazarish_app_core PRIVATE bazarish_ffmpeg)
    if(ANDROID)
        target_link_libraries(bazarish_app_core PRIVATE Qt6::CorePrivate)
    endif()
    target_compile_options(bazarish_app_core PRIVATE -Wall -Wextra)

    add_library(bazarish_app_ui STATIC
        app/AppController.cpp
        app/ShowInFolder.cpp
        app/ShowInFolder.hpp
        app/Licenses.cpp
        app/Licenses.hpp
        app/SelectionHold.cpp
        app/PopupStack.cpp
        app/AppController.hpp
        app/I2pController.cpp
        app/I2pController.hpp
        app/MediaSource.cpp
        app/MediaSource.hpp
        app/SessionController.cpp
        app/SessionController.hpp
        app/SessionCalls.cpp
        app/SessionServers.cpp
        app/SessionVoice.cpp
        app/SessionTransfers.cpp
        app/SessionReactions.cpp
        app/SessionReceive.cpp
        app/SessionContacts.cpp
        app/EmojiText.cpp
        app/EmojiText.hpp
        app/AppFont.cpp
        app/AppFont.hpp
        app/Picture.cpp
        app/Picture.hpp
        app/Models.cpp
        app/Models.hpp
        app/PendingAttachments.cpp
        app/SearchResults.cpp
        app/SearchResults.hpp
        app/PendingAttachments.hpp
        app/DesktopEntry.cpp
        app/DesktopEntry.hpp
        app/TrayIcon.cpp
        app/TrayIcon.hpp
        app/Identicon.cpp
        app/Identicon.hpp
        app/LetterAvatar.cpp
        app/LetterAvatar.hpp
        app/AvatarStore.cpp
        app/PictureStore.cpp
        app/ImageFormat.cpp
        app/AvatarStore.hpp
        app/LocalOnlyNetwork.cpp
        app/LocalOnlyNetwork.hpp
    )
    target_include_directories(bazarish_app_ui PRIVATE ${QRENCODE_INCLUDE_DIR})
    target_link_libraries(bazarish_app_ui PUBLIC bazarish_app_shared quirc ${QRENCODE_LIBRARY}
        Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Gui Qt6::Widgets)
    target_compile_options(bazarish_app_ui PRIVATE -Wall -Wextra)
    bazarish_stamp_version(bazarish_app_ui)
    bazarish_stamp_version(bazarish_app_core)

    qt_add_executable(bazarish
        app/main.cpp
        app/DeliveryStatus.hpp
        app/LinkStatus.hpp
        app/SearchKind.hpp
        app/PhotoShot.cpp
        app/PhotoShot.hpp
        app/QrScanner.cpp
        app/QrScanner.hpp
        app/Utf8Limit.cpp
        app/Utf8Limit.hpp
        app/ModalGuard.cpp
        app/ModalGuard.hpp
    )
    target_link_libraries(bazarish PRIVATE bazarish_app_core bazarish_app_ui)
    target_include_directories(bazarish PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app
        ${QRENCODE_INCLUDE_DIR} ${SQLCIPHER_INCLUDE_DIR})
    target_compile_options(bazarish PRIVATE -Wall -Wextra)
    if(NOT QT6_IS_SHARED_LIBS_BUILD)
        target_compile_definitions(bazarish PRIVATE BAZARISH_STATIC_QT)
        target_compile_definitions(bazarish_app_ui PRIVATE BAZARISH_STATIC_QT)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            qt_import_plugins(bazarish INCLUDE Qt6::QXdgDesktopPortalThemePlugin)
        endif()
    endif()

    if(APPLE)
        set_target_properties(bazarish PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_INFO_PLIST
                ${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in
            MACOSX_BUNDLE_GUI_IDENTIFIER org.bazarish.client
            MACOSX_BUNDLE_BUNDLE_NAME Bazarish
            MACOSX_BUNDLE_EXECUTABLE_NAME bazarish)
    endif()

    if(ANDROID)
        # 31 is Android 12, the first with Notification.CallStyle for the incoming call.
        set(kAndroidMinSdk 31)
        set(kAndroidTargetSdk 34)
        target_sources(bazarish PRIVATE app/AndroidShade.cpp app/AndroidShade.hpp
            app/AndroidWindow.cpp app/AndroidWindow.hpp
            app/AndroidCallAudio.cpp app/AndroidCallAudio.hpp)
        bazarish_git_version(${CMAKE_CURRENT_SOURCE_DIR} kAndroidVersionName kAndroidVersionCode)
        set_target_properties(bazarish PROPERTIES
            QT_ANDROID_VERSION_NAME "${kAndroidVersionName}"
            QT_ANDROID_VERSION_CODE ${kAndroidVersionCode}
            QT_ANDROID_PACKAGE_NAME org.bazarish.client
            QT_ANDROID_MIN_SDK_VERSION ${kAndroidMinSdk}
            QT_ANDROID_TARGET_SDK_VERSION ${kAndroidTargetSdk}
            QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/packaging/android/source)
    endif()

    if(WIN32)
        # Without RC enabled the .rc file is silently skipped and the binary gets no icon.
        enable_language(RC)
        set_target_properties(bazarish PROPERTIES WIN32_EXECUTABLE TRUE)
        bazarish_git_version(${CMAKE_CURRENT_SOURCE_DIR} kWindowsVersionName unusedVersionCode)
        set(kWindowsVersion 0,0,0,0)
        if(kWindowsVersionName MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)[ -]")
            set(kWindowsVersion ${CMAKE_MATCH_1},${CMAKE_MATCH_2},${CMAKE_MATCH_3},0)
        endif()
        set(kWindowsResources ${CMAKE_CURRENT_BINARY_DIR}/bazarish.rc)
        configure_file(app/icon/bazarish.rc.in ${kWindowsResources} @ONLY)
        target_sources(bazarish PRIVATE ${kWindowsResources})
        set_source_files_properties(${kWindowsResources} PROPERTIES
            COMPILE_OPTIONS "-I${CMAKE_CURRENT_SOURCE_DIR}/app/icon")
        target_sources(bazarish PRIVATE app/UrlScheme.cpp app/UrlScheme.hpp)
    endif()

    if(TARGET Qt6::DBus)
        target_link_libraries(bazarish_app_ui PRIVATE Qt6::DBus)
        target_compile_definitions(bazarish_app_ui PRIVATE BAZARISH_HAVE_QTDBUS)
    endif()

    qt_add_resources(bazarish appfonts
        PREFIX "/fonts"
        BASE app/fonts
        FILES
            app/fonts/RobotoMono-Regular.ttf
            app/fonts/RobotoMono-Bold.ttf
            app/fonts/TwemojiMozilla.ttf
    )

    qt_add_resources(bazarish applicenses
        PREFIX "/licenses"
        BASE app/licenses
        FILES
            app/licenses/licenses.json
    )

    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_custom_target(check-translations ALL
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check-translations.py
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Checking that every string shown has every language"
        VERBATIM)
    add_dependencies(bazarish check-translations)

    qt_add_resources(bazarish_app_shared appi18n
        PREFIX "/i18n"
        BASE app/i18n
        FILES
            app/i18n/messages.json
    )

    qt_add_resources(bazarish_app_core appsound
        PREFIX "/sound"
        BASE app/sound
        FILES
            app/sound/notify.wav
            app/sound/reaction.wav
            app/sound/ringtone.wav
    )

    qt_add_resources(bazarish appicon
        PREFIX "/icon"
        BASE app/icon
        FILES
            app/icon/bazarish.png
            app/icon/icon-dark.svg
            app/icon/logo.svg
            app/icon/logo-onlight.svg
            app/icon/mark.svg
    )

    set_source_files_properties(app/qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    set_source_files_properties(app/qml/components/ServerMemory.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    set_source_files_properties(app/qml/components/TextSelection.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    qt_add_qml_module(bazarish
        URI Bazarish
        VERSION 1.0
        # Explicit: the default prefix moved in Qt 6.5, and the engine loads one fixed URL.
        RESOURCE_PREFIX "/qt/qml"
        # QrScanner's C++ sink property is a QVideoSink.
        DEPENDENCIES QtMultimedia
        QML_FILES
            app/qml/Main.qml
            app/qml/Theme.qml
            app/qml/Format.js
            app/qml/Placement.js
            app/qml/Emoji.js
            app/qml/Stories.js
            app/qml/AccountPicker.qml
            app/qml/CreateAccountWizard.qml
            app/qml/ConnectServerPage.qml
            app/qml/MainView.qml
            app/qml/ChatList.qml
            app/qml/StoryStrip.qml
            app/qml/StoryViewer.qml
            app/qml/StoryComposer.qml
            app/qml/StoryAudienceWindow.qml
            app/qml/StoryTrimBar.qml
            app/qml/AccountSwitcher.qml
            app/qml/ConversationView.qml
            app/qml/ImageViewer.qml
            app/qml/MessageBubble.qml
            app/qml/AttachmentRow.qml
            app/qml/SeedRate.qml
            app/qml/Splash.qml
            app/qml/VideoCard.qml
            app/qml/MediaControls.qml
            app/qml/VideoWindow.qml
            app/qml/AlbumMosaic.qml
            app/qml/PicturePreview.qml
            app/qml/SearchPopup.qml
            app/qml/ReactionPicker.qml
            app/qml/EmojiPicker.qml
            app/qml/ForwardSheet.qml
            app/qml/DownloadDetails.qml
            app/qml/DownloadsSheet.qml
            app/qml/SeedTermButton.qml
            app/qml/BotMenuSheet.qml
            app/qml/Composer.qml
            app/qml/FilePlayer.qml
            app/qml/FileSendDialog.qml
            app/qml/VoiceRecorder.qml
            app/qml/PhotoCapture.qml
            app/qml/NewChatSheet.qml
        app/qml/PairDeviceSheet.qml
        app/qml/PairThisDeviceSheet.qml
            app/qml/InviteSheet.qml
            app/qml/AliasesPage.qml
            app/qml/AliasWalletWindow.qml
            app/qml/BotPublicPane.qml
            app/qml/CatalogSearchPane.qml
            app/qml/BotHostWindow.qml
            app/qml/BotHostSystemWindow.qml
            app/qml/GatewayWindow.qml
            app/qml/AddServerWindow.qml
            app/qml/EndpointField.qml
            app/qml/FrontFields.qml
            app/qml/FrontForm.qml
            app/qml/ServerAddresses.qml
            app/qml/MyServersWindow.qml
            app/qml/OwnServers.qml
            app/qml/ServerAccountsPane.qml
            app/qml/ServerAddressesPane.qml
            app/qml/ServerCorePane.qml
            app/qml/ServerFacadePage.qml
            app/qml/ServerFacadesPane.qml
            app/qml/ServerGatewayPage.qml
            app/qml/ServerGatewaysPane.qml
            app/qml/ServerLogsPane.qml
            app/qml/ServerPaneFooter.qml
            app/qml/ServerPanelPane.qml
            app/qml/ServerPortalPane.qml
            app/qml/ServerRegistrationPane.qml
            app/qml/ServerRouterFacts.qml
            app/qml/ServerUserPage.qml
            app/qml/ServerUsersPane.qml
            app/qml/ServerWindow.qml
            app/qml/BotAccountWindow.qml
            app/qml/BotChatsPane.qml
            app/qml/BotContactsPane.qml
            app/qml/BotAliasesPane.qml
            app/qml/BotSignPane.qml
            app/qml/BotApiPane.qml
            app/qml/BotSettingsPane.qml
            app/qml/BotGroupPane.qml
            app/qml/BotMembersPane.qml
            app/qml/BotRequestsPane.qml
            app/qml/BotPostsPane.qml
            app/qml/BotSeederPane.qml
            app/qml/AliasBuyWindow.qml
            app/qml/AliasReceiveWindow.qml
            app/qml/AliasSendWindow.qml
            app/qml/AliasTakeWindow.qml
            app/qml/AliasDepositsWindow.qml
            app/qml/AliasWindow.qml
            app/qml/AliasCodeBox.qml
            app/qml/AliasExpiredNote.qml
            app/qml/AliasStorageOffer.qml
            app/qml/AliasSyncNote.qml
            app/qml/AliasBusyNote.qml
            app/qml/AliasWalletBalance.qml
            app/qml/AliasDepositState.qml
            app/qml/SignWithKeySheet.qml
            app/qml/ContactInfo.qml
            app/qml/ContactShareSheet.qml
            app/qml/MemberListSheet.qml
            app/qml/CallScreen.qml
            app/qml/CallBar.qml
            app/qml/VoiceBar.qml
            app/qml/VoiceTrack.qml
            app/qml/IncomingCallWindow.qml
            app/qml/AppSettingsPage.qml
            app/qml/SettingsPage.qml
            app/qml/AccountIdentifiersPage.qml
            app/qml/AppLockPage.qml
            app/qml/IntruderDialog.qml
            app/qml/LockScreen.qml
            app/qml/PinSetDialog.qml
            app/qml/RouterStatusPage.qml
            app/qml/DestinationSheet.qml
            app/qml/ConnectionLogPage.qml
            app/qml/LicensesPage.qml
        app/qml/StoragePage.qml
            app/qml/FirstRunPage.qml
            app/qml/AccountDeleteConfirmDialog.qml
            app/qml/AddressChoiceDialog.qml
            app/qml/RestoredDevicesDialog.qml
            app/qml/DeviceRoleDialog.qml
            app/qml/AccountDeleteLockedDialog.qml
            app/qml/AccountDeleteFailedDialog.qml
            app/qml/OperationsOverlay.qml
            app/qml/OperationRow.qml
            app/qml/ConnectionStrip.qml
            app/qml/EpochReserveStrip.qml
            app/qml/UpdateStrip.qml
            app/qml/UpdateWindow.qml
            app/qml/StorageStrip.qml
            app/qml/components/Avatar.qml
            app/qml/components/AvatarViewer.qml
            app/qml/components/SavedMark.qml
            app/qml/components/QrView.qml
            app/qml/components/ServerClient.qml
            app/qml/components/ServerMemory.qml
            app/qml/components/ServerNotice.qml
            app/qml/components/BusyLine.qml
            app/qml/components/FillBar.qml
            app/qml/components/DayClock.qml
            app/qml/components/Bone.qml
            app/qml/components/Bones.qml
            app/qml/components/BotHint.qml
            app/qml/components/BotSectionTitle.qml
            app/qml/components/BotFact.qml
            app/qml/components/BotConfirm.qml
            app/qml/components/BotAskText.qml
            app/qml/components/BackupPasswordDialog.qml
            app/qml/components/KeyboardDialog.qml
            app/qml/components/BotMarkupText.qml
            app/qml/components/CameraSheet.qml
            app/qml/components/QrScanSheet.qml
            app/qml/components/QrScanButton.qml
            app/qml/components/AvatarCropDialog.qml
            app/qml/components/Toggle.qml
            app/qml/components/StoryRing.qml
            app/qml/components/ContextMenu.qml
            app/qml/components/Fingerprint.qml
            app/qml/components/MiddleElided.qml
            app/qml/components/LockButton.qml
            app/qml/components/PinRow.qml
            app/qml/components/FormatChip.qml
            app/qml/components/SelectionTools.qml
            app/qml/components/TextSelection.qml
            app/qml/components/TextField.qml
            app/qml/components/TextArea.qml
            app/qml/components/UnlockDialog.qml
            app/qml/components/PhoneSelection.qml
            app/qml/components/FocusSelection.qml
            app/qml/components/ContextMenuItem.qml
            app/qml/components/CameraGate.qml
            app/qml/components/Dropdown.qml
            app/qml/components/UnreadBadge.qml
            app/qml/components/ButtonRow.qml
            app/qml/components/ListBlock.qml
            app/qml/components/BlockFrame.qml
            app/qml/components/OpenBlock.qml
            app/qml/components/ScrollColumn.qml
            app/qml/components/ScrollBoost.qml
            app/qml/components/DialogButtons.qml
            app/qml/components/DialogFrame.qml
            app/qml/components/Hairline.qml
            app/qml/components/WindowHeader.qml
            app/qml/components/WindowPopup.qml
            app/qml/components/Label.qml
            app/qml/components/Icon.qml
            app/qml/components/IconButton.qml
            app/qml/components/PhotoButton.qml
            app/qml/components/BeamSpinner.qml
            app/qml/components/IconLabel.qml
            app/qml/components/MenuButton.qml
            app/qml/components/MicrophoneGate.qml
            app/qml/components/FormField.qml
            app/qml/components/ModeTab.qml
            app/qml/components/IconTab.qml
            app/qml/components/ShareLinkSheet.qml
            app/qml/components/ServerConnectForm.qml
            app/qml/components/ConnectProgressDialog.qml
            app/qml/components/LinkWarningDialog.qml
            app/qml/components/ServerMoveDialog.qml
            app/qml/components/CallGlow.qml
            app/qml/components/CallButton.qml
            app/qml/components/CopyableError.qml
    )
    message(STATUS "Qt6 Quick found: building bazarish")
else()
    message(STATUS "Qt6 Quick not found: skipping bazarish")
endif()

enable_testing()

add_executable(TestAppSettings tests/TestAppSettings.cpp app/AppSettings.cpp app/UiLock.cpp)
target_include_directories(TestAppSettings PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_link_libraries(TestAppSettings PRIVATE bazarish_test_util bazarish_client)
target_compile_options(TestAppSettings PRIVATE -Wall -Wextra)
add_test(NAME TestAppSettings COMMAND TestAppSettings)

add_executable(TestMailboxFill tests/TestMailboxFill.cpp app/MailboxFill.hpp)
target_include_directories(TestMailboxFill PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_compile_options(TestMailboxFill PRIVATE -Wall -Wextra -Werror)
add_test(NAME TestMailboxFill COMMAND TestMailboxFill)

add_executable(TestDelegationRenewal tests/TestDelegationRenewal.cpp app/DelegationRenewal.hpp)
target_include_directories(TestDelegationRenewal PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_link_libraries(TestDelegationRenewal PRIVATE bazarish_test_util bazarish_client)
target_compile_options(TestDelegationRenewal PRIVATE -Wall -Wextra -Werror)
add_test(NAME TestDelegationRenewal COMMAND TestDelegationRenewal)

add_executable(TestDataMove tests/TestDataMove.cpp app/DataMove.cpp app/DataMove.hpp)
target_include_directories(TestDataMove PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_link_libraries(TestDataMove PRIVATE bazarish_test_util)
target_compile_options(TestDataMove PRIVATE -Wall -Wextra -Werror)
add_test(NAME TestDataMove COMMAND TestDataMove)

if(Qt6_FOUND)
    add_executable(TestMarkup tests/TestMarkup.cpp app/Markup.cpp app/MentionText.cpp)
    target_include_directories(TestMarkup PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestMarkup PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestMarkup PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestMarkup COMMAND TestMarkup)

    add_executable(TestMentionText tests/TestMentionText.cpp app/MentionText.cpp)
    target_include_directories(TestMentionText PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestMentionText PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestMentionText PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestMentionText COMMAND TestMentionText)

    add_executable(TestLicenses tests/TestLicenses.cpp app/Licenses.cpp)
    target_include_directories(TestLicenses PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestLicenses PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_definitions(TestLicenses PRIVATE BAZARISH_LICENSES="${CMAKE_CURRENT_SOURCE_DIR}/app/licenses/licenses.json")
    target_compile_options(TestLicenses PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestLicenses COMMAND TestLicenses)

    add_executable(TestVideoConverter tests/TestVideoConverter.cpp app/VideoConverter.cpp app/VideoConverter.hpp)
    target_include_directories(TestVideoConverter PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestVideoConverter PRIVATE bazarish_test_util bazarish_client Qt6::Core bazarish_ffmpeg)
    target_compile_definitions(TestVideoConverter PRIVATE BAZARISH_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    target_compile_options(TestVideoConverter PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestVideoConverter COMMAND TestVideoConverter)

    add_executable(TestPosterGrabber tests/TestPosterGrabber.cpp app/PosterGrabber.cpp app/PosterGrabber.hpp)
    target_include_directories(TestPosterGrabber PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestPosterGrabber PRIVATE bazarish_test_util bazarish_client Qt6::Gui Qt6::Multimedia)
    target_compile_definitions(TestPosterGrabber PRIVATE BAZARISH_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    target_compile_options(TestPosterGrabber PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestPosterGrabber COMMAND TestPosterGrabber)
    set_tests_properties(TestPosterGrabber PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(TestQrScan tests/TestQrScan.cpp app/QrScanner.cpp)
    target_include_directories(TestQrScan PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/app ${QRENCODE_INCLUDE_DIR})
    target_link_libraries(TestQrScan PRIVATE
        bazarish_test_util
        bazarish_client quirc ${QRENCODE_LIBRARY} Qt6::Gui Qt6::Multimedia Qt6::Qml)
    target_compile_options(TestQrScan PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestQrScan COMMAND TestQrScan)

    add_executable(TestUtf8Limit tests/TestUtf8Limit.cpp app/Utf8Limit.cpp app/Utf8Limit.hpp)
    target_include_directories(TestUtf8Limit PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestUtf8Limit PRIVATE bazarish_test_util bazarish_client Qt6::Gui Qt6::Qml)
    target_compile_options(TestUtf8Limit PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestUtf8Limit COMMAND TestUtf8Limit)

    add_executable(TestPopupStack tests/TestPopupStack.cpp app/PopupStack.cpp)
    target_include_directories(TestPopupStack PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestPopupStack PRIVATE bazarish_test_util Qt6::Quick Qt6::Qml)
    target_compile_options(TestPopupStack PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestPopupStack COMMAND TestPopupStack)
    set_tests_properties(TestPopupStack PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

    if(TARGET Qt6::Test)
        add_executable(TestSelectionHold tests/TestSelectionHold.cpp app/SelectionHold.cpp)
        target_include_directories(TestSelectionHold PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
        target_link_libraries(TestSelectionHold PRIVATE bazarish_test_util Qt6::Quick Qt6::Test)
        target_compile_options(TestSelectionHold PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestSelectionHold COMMAND TestSelectionHold)
        set_tests_properties(TestSelectionHold PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()

    add_executable(TestPictureStore tests/TestPictureStore.cpp app/PictureStore.cpp
        app/ImageFormat.cpp)
    target_include_directories(TestPictureStore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestPictureStore PRIVATE bazarish_test_util Qt6::Quick)
    target_compile_options(TestPictureStore PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestPictureStore COMMAND TestPictureStore)
    set_tests_properties(TestPictureStore PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(TestLocalOnlyNetwork tests/TestLocalOnlyNetwork.cpp app/LocalOnlyNetwork.cpp)
    target_include_directories(TestLocalOnlyNetwork PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestLocalOnlyNetwork PRIVATE bazarish_test_util Qt6::Qml Qt6::Network)
    target_compile_options(TestLocalOnlyNetwork PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestLocalOnlyNetwork COMMAND TestLocalOnlyNetwork)

    add_executable(TestAvatarStore tests/TestAvatarStore.cpp app/AvatarStore.cpp
        app/AvatarStore.hpp app/ImageFormat.cpp)
    target_include_directories(TestAvatarStore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestAvatarStore PRIVATE bazarish_test_util Qt6::Gui)
    target_compile_options(TestAvatarStore PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestAvatarStore COMMAND TestAvatarStore)
    set_tests_properties(TestAvatarStore PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(TestPicture tests/TestPicture.cpp app/Picture.cpp)
    target_include_directories(TestPicture PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app
        ${CMAKE_CURRENT_SOURCE_DIR}/common/include)
    target_link_libraries(TestPicture PRIVATE bazarish_test_util Qt6::Gui)
    target_compile_options(TestPicture PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestPicture COMMAND TestPicture)
    set_tests_properties(TestPicture PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(TestEmojiText tests/TestEmojiText.cpp app/EmojiText.cpp)
    target_include_directories(TestEmojiText PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestEmojiText PRIVATE bazarish_test_util Qt6::Core)
    target_compile_options(TestEmojiText PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestEmojiText COMMAND TestEmojiText)

    add_executable(TestEmojiSet tests/TestEmojiSet.cpp app/AppFont.cpp app/EmojiText.cpp)
    qt_add_resources(TestEmojiSet testfonts
        PREFIX "/fonts"
        BASE app/fonts
        FILES
            app/fonts/RobotoMono-Regular.ttf
            app/fonts/RobotoMono-Bold.ttf
            app/fonts/TwemojiMozilla.ttf
    )
    target_include_directories(TestEmojiSet PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_compile_definitions(TestEmojiSet PRIVATE
        BAZARISH_EMOJI_JS="${CMAKE_CURRENT_SOURCE_DIR}/app/qml/Emoji.js")
    target_link_libraries(TestEmojiSet PRIVATE bazarish_test_util bazarish_common Qt6::Gui Qt6::Qml)
    target_compile_options(TestEmojiSet PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestEmojiSet COMMAND TestEmojiSet)
    # Offscreen draws with CoreText on macOS; the app draws with FreeType there, as everywhere.
    if(APPLE)
        set_tests_properties(TestEmojiSet PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa:fontengine=freetype")
    else()
        set_tests_properties(TestEmojiSet PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()

    add_executable(TestLatestRelease tests/TestLatestRelease.cpp app/LatestRelease.cpp)
    target_include_directories(TestLatestRelease PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestLatestRelease PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestLatestRelease PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestLatestRelease COMMAND TestLatestRelease)

    add_executable(TestConversationModel tests/TestConversationModel.cpp app/Models.cpp
        app/Models.hpp)
    target_link_libraries(TestConversationModel PRIVATE bazarish_test_util bazarish_app_shared Qt6::Gui Qt6::Qml)
    target_compile_options(TestConversationModel PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestConversationModel COMMAND TestConversationModel)
    set_tests_properties(TestConversationModel PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    if(TARGET Qt6::Test)
        add_executable(TestConversationView tests/TestConversationView.cpp app/Models.cpp
            app/Models.hpp)
        target_compile_definitions(TestConversationView PRIVATE
            BAZARISH_CONVERSATION_VIEW="${CMAKE_CURRENT_SOURCE_DIR}/app/qml/ConversationView.qml"
            BAZARISH_SCROLL_BOOST="${CMAKE_CURRENT_SOURCE_DIR}/app/qml/components/ScrollBoost.qml"
            BAZARISH_VIEW_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/ConversationViewStubs")
        target_link_libraries(TestConversationView PRIVATE bazarish_test_util bazarish_app_shared
            Qt6::Quick Qt6::Qml Qt6::Test)
        target_compile_options(TestConversationView PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestConversationView COMMAND TestConversationView)
        set_tests_properties(TestConversationView PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestMessageBubble tests/TestMessageBubble.cpp app/Models.cpp app/Models.hpp)
        target_compile_definitions(TestMessageBubble PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_BUBBLE_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/MessageBubbleStubs"
            BAZARISH_VIEW_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/ConversationViewStubs")
        target_link_libraries(TestMessageBubble PRIVATE bazarish_test_util bazarish_app_shared
            Qt6::Quick Qt6::Qml Qt6::Test)
        target_compile_options(TestMessageBubble PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestMessageBubble COMMAND TestMessageBubble)
        set_tests_properties(TestMessageBubble PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestMentionsUi tests/TestMentionsUi.cpp app/MentionText.cpp)
        target_compile_definitions(TestMentionsUi PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_MENTION_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/MentionsUiStubs")
        target_include_directories(TestMentionsUi PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
        target_link_libraries(TestMentionsUi PRIVATE bazarish_test_util bazarish_client
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestMentionsUi PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestMentionsUi COMMAND TestMentionsUi)
        set_tests_properties(TestMentionsUi PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestDownloadsUi tests/TestDownloadsUi.cpp)
        target_compile_definitions(TestDownloadsUi PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_DOWNLOADS_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/DownloadsUiStubs")
        target_link_libraries(TestDownloadsUi PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestDownloadsUi PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestDownloadsUi COMMAND TestDownloadsUi)
        set_tests_properties(TestDownloadsUi PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestAliasesUi tests/TestAliasesUi.cpp)
        target_compile_definitions(TestAliasesUi PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_ALIASES_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/AliasesUiStubs")
        target_link_libraries(TestAliasesUi PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestAliasesUi PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestAliasesUi COMMAND TestAliasesUi)
        set_tests_properties(TestAliasesUi PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestCatalogUi tests/TestCatalogUi.cpp)
        target_compile_definitions(TestCatalogUi PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_CATALOG_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/CatalogUiStubs")
        target_link_libraries(TestCatalogUi PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestCatalogUi PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestCatalogUi COMMAND TestCatalogUi)
        set_tests_properties(TestCatalogUi PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestServerUi tests/TestServerUi.cpp)
        target_compile_definitions(TestServerUi PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_SERVER_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/ServerUiStubs"
            BAZARISH_FONT="${CMAKE_CURRENT_SOURCE_DIR}/app/fonts/RobotoMono-Regular.ttf")
        target_link_libraries(TestServerUi PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestServerUi PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestServerUi COMMAND TestServerUi)
        set_tests_properties(TestServerUi PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestPagesUi tests/TestPagesUi.cpp)
        target_compile_definitions(TestPagesUi PRIVATE
            BAZARISH_LATEST_SAMPLE="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/latest.json"
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_PAGES_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/PagesUiStubs"
            BAZARISH_CATALOG="${CMAKE_CURRENT_SOURCE_DIR}/app/i18n/messages.json"
            BAZARISH_FONT="${CMAKE_CURRENT_SOURCE_DIR}/app/fonts/RobotoMono-Regular.ttf")
        target_link_libraries(TestPagesUi PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestPagesUi PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestPagesUi COMMAND TestPagesUi)
        set_tests_properties(TestPagesUi PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestStoriesUi tests/TestStoriesUi.cpp)
        target_compile_definitions(TestStoriesUi PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_STORIES_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/StoriesUiStubs"
            BAZARISH_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
        target_link_libraries(TestStoriesUi PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestStoriesUi PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestStoriesUi COMMAND TestStoriesUi)
        set_tests_properties(TestStoriesUi PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestFingerprintLine tests/TestFingerprintLine.cpp)
        target_compile_definitions(TestFingerprintLine PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml")
        target_link_libraries(TestFingerprintLine PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestFingerprintLine PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestFingerprintLine COMMAND TestFingerprintLine)
        set_tests_properties(TestFingerprintLine PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestWindowBack tests/TestWindowBack.cpp)
        target_compile_definitions(TestWindowBack PRIVATE
            BAZARISH_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/app/qml"
            BAZARISH_WINDOW_BACK_STUBS="${CMAKE_CURRENT_SOURCE_DIR}/tests/WindowBackStubs")
        target_link_libraries(TestWindowBack PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestWindowBack PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestWindowBack COMMAND TestWindowBack)
        set_tests_properties(TestWindowBack PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")

        add_executable(TestModalGuard tests/TestModalGuard.cpp app/ModalGuard.cpp app/ModalGuard.hpp)
        target_include_directories(TestModalGuard PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
        target_link_libraries(TestModalGuard PRIVATE bazarish_test_util
            Qt6::Quick Qt6::QuickControls2 Qt6::Qml Qt6::Test)
        target_compile_options(TestModalGuard PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestModalGuard COMMAND TestModalGuard)
        set_tests_properties(TestModalGuard PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_CONTROLS_STYLE=Basic")
    endif()

    add_executable(TestLetterAvatar tests/TestLetterAvatar.cpp app/LetterAvatar.cpp)
    target_include_directories(TestLetterAvatar PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestLetterAvatar PRIVATE bazarish_test_util Qt6::Gui)
    target_compile_options(TestLetterAvatar PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestLetterAvatar COMMAND TestLetterAvatar)

    add_executable(TestTranscript tests/TestTranscript.cpp app/TranscriptStore.cpp
        app/SystemNotes.cpp app/ChatPreview.cpp app/Markup.cpp app/MentionText.cpp)
    target_include_directories(TestTranscript PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/app ${SQLCIPHER_INCLUDE_DIR})
    target_link_libraries(TestTranscript PRIVATE
        bazarish_test_util
        bazarish_client ${SQLCIPHER_LIBRARY} Qt6::Core)
    target_compile_options(TestTranscript PRIVATE -Wall -Wextra)
    add_test(NAME TestTranscript COMMAND TestTranscript)

    add_executable(TestChatPreview tests/TestChatPreview.cpp app/ChatPreview.cpp app/Markup.cpp
        app/MentionText.cpp app/SystemNotes.cpp)
    target_include_directories(TestChatPreview PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/app ${SQLCIPHER_INCLUDE_DIR})
    target_link_libraries(TestChatPreview PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestChatPreview PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestChatPreview COMMAND TestChatPreview)

    add_executable(TestUiLock tests/TestUiLock.cpp app/UiLock.cpp)
    target_include_directories(TestUiLock PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestUiLock PRIVATE bazarish_test_util bazarish_client)
    target_compile_options(TestUiLock PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestUiLock COMMAND TestUiLock)

    add_executable(TestLinkFailureText tests/TestLinkFailureText.cpp app/LinkFailureText.cpp)
    target_include_directories(TestLinkFailureText PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestLinkFailureText PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestLinkFailureText PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestLinkFailureText COMMAND TestLinkFailureText)

    add_executable(TestDownloads tests/TestDownloads.cpp app/Documents.cpp)
    target_include_directories(TestDownloads PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestDownloads PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestDownloads PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestDownloads COMMAND TestDownloads)

    add_executable(TestPostIfHeld tests/TestPostIfHeld.cpp app/PostIfHeld.hpp)
    target_include_directories(TestPostIfHeld PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestPostIfHeld PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestPostIfHeld PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestPostIfHeld COMMAND TestPostIfHeld)

    add_executable(TestAudioSamples tests/TestAudioSamples.cpp)
    target_include_directories(TestAudioSamples PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestAudioSamples PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestAudioSamples PRIVATE -Wall -Wextra -Werror)
    # MinGW ships no UBSan runtime.
    if(NOT WIN32)
        target_compile_options(TestAudioSamples PRIVATE
            -fsanitize=alignment,undefined -fno-sanitize-recover=all)
        target_link_options(TestAudioSamples PRIVATE -fsanitize=alignment,undefined)
    endif()
    add_test(NAME TestAudioSamples COMMAND TestAudioSamples)

    add_executable(TestHumanBytes tests/TestHumanBytes.cpp app/SessionShared.cpp)
    target_include_directories(TestHumanBytes PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestHumanBytes PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestHumanBytes PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestHumanBytes COMMAND TestHumanBytes)

    add_executable(TestMediaSource tests/TestMediaSource.cpp app/MediaSource.cpp)
    target_include_directories(TestMediaSource PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestMediaSource PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestMediaSource PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestMediaSource COMMAND TestMediaSource)

    add_executable(TestIngest tests/TestIngest.cpp app/MessageIngest.cpp app/ContactBook.cpp
        app/TranscriptStore.cpp app/SystemNotes.cpp app/SessionShared.cpp
        app/ChatPreview.cpp app/Markup.cpp app/MentionText.cpp)
    target_include_directories(TestIngest PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/app ${SQLCIPHER_INCLUDE_DIR})
    target_link_libraries(TestIngest PRIVATE
        bazarish_test_util
        bazarish_client ${SQLCIPHER_LIBRARY} Qt6::Core Qt6::QmlIntegration)
    target_compile_options(TestIngest PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestIngest COMMAND TestIngest)

    add_executable(TestWire tests/TestWire.cpp app/Wire.cpp app/AccountCommands.hpp
        app/AccountEvents.hpp app/AppCommands.hpp app/AppEvents.hpp app/I2pEvents.hpp)
    target_include_directories(TestWire PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestWire PRIVATE bazarish_test_util bazarish_client Qt6::Core)
    target_compile_options(TestWire PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestWire COMMAND TestWire)

    add_executable(TestI2pController tests/TestI2pController.cpp app/I2pController.cpp app/I2pController.hpp)
    target_link_libraries(TestI2pController PRIVATE bazarish_test_util bazarish_app_shared Qt6::Qml Qt6::Test)
    target_compile_options(TestI2pController PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestI2pController COMMAND TestI2pController)

    add_executable(TestNetworkWatch tests/TestNetworkWatch.cpp app/NetworkWatch.cpp)
    target_include_directories(TestNetworkWatch PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestNetworkWatch PRIVATE bazarish_test_util bazarish_client Qt6::Network)
    target_compile_options(TestNetworkWatch PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestNetworkWatch COMMAND TestNetworkWatch)

    add_executable(TestCatalogWords tests/TestCatalogWords.cpp app/CatalogWords.cpp)
    target_include_directories(TestCatalogWords PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestCatalogWords PRIVATE bazarish_test_util Qt6::Core)
    target_compile_options(TestCatalogWords PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestCatalogWords COMMAND TestCatalogWords)

    add_executable(TestMailWaitGate tests/TestMailWaitGate.cpp)
    target_link_libraries(TestMailWaitGate PRIVATE bazarish_test_util bazarish_client)
    target_compile_options(TestMailWaitGate PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestMailWaitGate COMMAND TestMailWaitGate)

    add_executable(TestTransportChoice tests/TestTransportChoice.cpp)
    target_include_directories(TestTransportChoice PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestTransportChoice PRIVATE bazarish_test_util bazarish_app_core)
    target_compile_options(TestTransportChoice PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestTransportChoice COMMAND TestTransportChoice)

    if(NOT WIN32)
        add_executable(TestFullDisk tests/TestFullDisk.cpp)
        target_include_directories(TestFullDisk PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
        target_link_libraries(TestFullDisk PRIVATE bazarish_test_util bazarish_app_core)
        target_compile_options(TestFullDisk PRIVATE -Wall -Wextra -Werror)
        add_test(NAME TestFullDisk COMMAND TestFullDisk)
    endif()

    add_executable(TestMailWhileSilent tests/TestMailWhileSilent.cpp)
    target_include_directories(TestMailWhileSilent PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app
        ${CMAKE_CURRENT_SOURCE_DIR}/common/client/tests)
    target_link_libraries(TestMailWhileSilent PRIVATE bazarish_test_util bazarish_app_core)
    target_compile_options(TestMailWhileSilent PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestMailWhileSilent COMMAND TestMailWhileSilent)

    add_executable(TestSocketChannel tests/TestSocketChannel.cpp app/CoreSocket.cpp app/Wire.cpp
        app/AppSettings.cpp app/UiLock.cpp)
    target_include_directories(TestSocketChannel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestSocketChannel PRIVATE bazarish_test_util bazarish_client Qt6::Core Qt6::Network)
    target_compile_options(TestSocketChannel PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestSocketChannel COMMAND TestSocketChannel)

    # The core alone, as Android runs it: linked with nothing of the window.
    add_executable(bazarish-core-harness tests/CoreHarness.cpp)
    target_link_libraries(bazarish-core-harness PRIVATE bazarish_app_core)

    add_executable(TestTwoProcess tests/TestTwoProcess.cpp app/CoreSocket.cpp app/Wire.cpp
        app/AppSettings.cpp app/UiLock.cpp app/AppCommands.hpp app/AppEvents.hpp app/AccountCommands.hpp
        app/AccountEvents.hpp app/I2pEvents.hpp)
    target_include_directories(TestTwoProcess PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
    target_link_libraries(TestTwoProcess PRIVATE bazarish_test_util bazarish_client Qt6::Core Qt6::Network)
    target_compile_options(TestTwoProcess PRIVATE -Wall -Wextra -Werror)
    add_test(NAME TestTwoProcess COMMAND TestTwoProcess $<TARGET_FILE:bazarish-core-harness>)
endif()
