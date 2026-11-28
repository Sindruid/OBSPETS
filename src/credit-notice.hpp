// The credit notice: a small card over OBS's window (notice-card.hpp) when the account's credit is
// running low, and again when it's out. Reactions to chat and Auto mod stop without credit, and a
// streamer mid-stream wouldn't otherwise know why their pets went quiet.
//
// It stays out of the way: once per low spell and once per out spell (remembered across restarts,
// per account), never while OBSPETS Settings is open (that page says it already), never without a
// pet or with React to chat and Auto mod both off, and it never takes focus or shows on stream.
// Credit coming back closes it.
//
// OBSPET_NOTICE_TEST=low or =out (in OBS's environment) shows that card soon after OBS starts, then
// the other one 3 s after each ends, for trying them out.
#pragma once

namespace obspet {

void credit_notice_start();   // OBS finished loading (UI thread)
void credit_notice_stop();    // OBS is closing (UI thread)

} // namespace obspet
