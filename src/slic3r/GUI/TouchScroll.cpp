#include "TouchScroll.hpp"

#ifdef _WIN32

#include <algorithm>
#include <vector>

#include <boost/log/trivial.hpp>

#include <wx/dataview.h>
#include <wx/eventfilter.h>
#include <wx/popupwin.h>
#include <wx/scrolwin.h>
#include <wx/slider.h>
#include <wx/textctrl.h>
#include <wx/weakref.h>

namespace Slic3r { namespace GUI {

namespace {

// Windows targets a gesture at the window under the finger, so every
// descendant has to opt in and pan events are routed to the owning scroller
// by an application-wide event filter.
class TouchScroller : public wxEventFilter
{
public:
    static TouchScroller& get()
    {
        static TouchScroller* instance = new TouchScroller; // lives as long as the app
        return *instance;
    }

    void add(wxScrolledWindow* scroller)
    {
        m_scrollers.emplace_back(scroller);
        enable_tree(scroller);
        BOOST_LOG_TRIVIAL(info) << "[TOUCHSCROLL] attached";
    }

    int FilterEvent(wxEvent& event) override
    {
        const wxEventType type = event.GetEventType();
        if (type == wxEVT_CREATE) {
            // Rows are built lazily. Wait until the window is fully constructed,
            // both so it is parented and so dynamic_cast sees its real type.
            wxWindow* win = static_cast<wxWindowCreateEvent&>(event).GetWindow();
            if (win != nullptr)
                if (wxScrolledWindow* owner = find_owner(win)) {
                    wxWeakRef<wxWindow> ref(win);
                    owner->CallAfter([this, ref] {
                        if (ref && find_owner(ref.get()))
                            enable_tree(ref.get());
                    });
                }
        } else if (type == wxEVT_GESTURE_PAN) {
            auto* win = dynamic_cast<wxWindow*>(event.GetEventObject());
            if (win != nullptr)
                if (wxScrolledWindow* owner = find_owner(win)) {
                    pan(win, owner, static_cast<wxPanGestureEvent&>(event));
                    return Event_Processed;
                }
        }
        return Event_Skip;
    }

private:
    TouchScroller() { wxEvtHandler::AddFilter(this); }

    // These want a one-finger drag for themselves, or scroll on their own.
    static bool excluded(wxWindow* win)
    {
        if (auto* text = dynamic_cast<wxTextCtrl*>(win))
            return text->IsMultiLine();
        return dynamic_cast<wxSlider*>(win) || dynamic_cast<wxDataViewCtrl*>(win)
            || dynamic_cast<wxPopupWindow*>(win) || win->IsTopLevel();
    }

    bool registered(wxWindow* win) const
    {
        return std::any_of(m_scrollers.begin(), m_scrollers.end(),
            [win](const wxWeakRef<wxScrolledWindow>& s) { return s.get() == win; });
    }

    wxScrolledWindow* find_owner(wxWindow* win) const
    {
        for (; win != nullptr; win = win->GetParent()) {
            if (registered(win))
                return static_cast<wxScrolledWindow*>(win);
            if (excluded(win) || dynamic_cast<wxScrolledWindow*>(win))
                break;
        }
        return nullptr;
    }

    void enable_tree(wxWindow* win)
    {
        if (!registered(win) && (excluded(win) || dynamic_cast<wxScrolledWindow*>(win)))
            return;
        win->EnableTouchEvents(wxTOUCH_VERTICAL_PAN_GESTURE);
        for (wxWindow* child : win->GetChildren())
            enable_tree(child);
    }

    void pan(wxWindow* win, wxScrolledWindow* scroller, wxPanGestureEvent& event)
    {
        // Measure in screen coordinates: the target window moves with the
        // content, so deltas in its client coordinates would feed back.
        const int y = win->ClientToScreen(event.GetPosition()).y;
        if (event.IsGestureStart()) {
            m_last_y    = y;
            m_remainder = 0;
            BOOST_LOG_TRIVIAL(info) << "[TOUCHSCROLL] pan started on "
                                    << win->GetClassInfo()->GetClassName();
            return;
        }

        m_remainder -= y - m_last_y;
        m_last_y = y;

        int step_x = 0, step_y = 0;
        scroller->GetScrollPixelsPerUnit(&step_x, &step_y);
        if (step_y <= 0)
            return;

        const int units = m_remainder / step_y;
        if (units == 0)
            return;
        m_remainder -= units * step_y;
        scroller->Scroll(-1, std::max(0, scroller->GetViewStart().y + units));
    }

    std::vector<wxWeakRef<wxScrolledWindow>> m_scrollers;
    int m_last_y    = 0;
    int m_remainder = 0;
};

} // namespace

void enable_touch_scroll(wxScrolledWindow* scroller) { TouchScroller::get().add(scroller); }

}} // namespace Slic3r::GUI

#else

namespace Slic3r { namespace GUI {
void enable_touch_scroll(wxScrolledWindow*) {}
}} // namespace Slic3r::GUI

#endif
