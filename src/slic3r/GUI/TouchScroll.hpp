#ifndef slic3r_GUI_TouchScroll_hpp_
#define slic3r_GUI_TouchScroll_hpp_

class wxScrolledWindow;

namespace Slic3r { namespace GUI {

// Lets a vertical one-finger drag scroll the given window, including when the
// drag starts on one of its descendants. Windows only, a no-op elsewhere.
void enable_touch_scroll(wxScrolledWindow* scroller);

}} // namespace Slic3r::GUI

#endif
