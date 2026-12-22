// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

namespace CrossEngineEditor::LubanFaults
{
    // Test builds only. No user settings or process switches can enable these.
    enum class Save { Normal, ShortWrite, InterruptCommit };
    inline Save nextSave = Save::Normal;
    inline int rejectRestoreOnCall = 0;
}
