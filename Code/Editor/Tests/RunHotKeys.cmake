# SPDX-License-Identifier: Apache-2.0 OR MIT
string(RANDOM LENGTH 12 id)
set(SHARED_USER_ROOT "${CMAKE_CURRENT_BINARY_DIR}/hotkeys-${id}")
set(STAGE A5)
set(settings "${SHARED_USER_ROOT}/CrossEngineEditor/CrossEngineEditor.ini")
file(MAKE_DIRECTORY "${SHARED_USER_ROOT}/CrossEngineEditor")
file(WRITE "${settings}" [=[
[HotKeys]
cee.action.view.focusSelection=Ctrl+Alt+F9
cee.action.file.newLevel=Ctrl+Alt+N
cee.action.file.openLevel=Ctrl+Alt+O
o3de.action.file.open=Ctrl+Alt+F10
cee.action.file.saveLevel=
cee.action.edit.redo=Ctrl+Z
]=])
foreach(HOTKEY_CASE IN ITEMS migrate restart edit verify)
    include("${CMAKE_CURRENT_LIST_DIR}/RunDocuments.cmake")
endforeach()
