#include "MouseListener.h"

#include <utility>

MouseListenerWithCallback::MouseListenerWithCallback(Component& c)
    : component(c)
{
    component.addMouseListener(this, true);  // a box's text is a child of it
}

MouseListenerWithCallback::~MouseListenerWithCallback()
{
    component.removeMouseListener(this);
}

void MouseListenerWithCallback::setRmbCallback(std::function<void()> cb)
{
    rmbCallback = std::move(cb);
}

void MouseListenerWithCallback::mouseDown(const MouseEvent& e)
{
    if (rmbCallback && e.mods.isPopupMenu()) {
        rmbCallback();
    }
}
