#pragma once

namespace obspet {

// put in a label of an OBSPETS source's properties, so its dialog can be found
extern const char *const DIALOG_MARK;
// from now on, OBSPETS sources' properties dialogs show without OBS's Defaults button
void watch_properties_dialogs();
void unwatch_properties_dialogs();

} // namespace obspet
