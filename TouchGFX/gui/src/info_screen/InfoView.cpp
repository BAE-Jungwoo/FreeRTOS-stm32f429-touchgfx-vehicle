#include <gui/info_screen/InfoView.hpp>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Unicode.hpp>

InfoView::InfoView()
    : lastPot(-1),
      lastLdr(-1)
{
}

void InfoView::setupScreen()
{
    InfoViewBase::setupScreen();
    setRawValues(presenter->getPotRaw(), presenter->getLdrRaw());
}

void InfoView::tearDownScreen()
{
    InfoViewBase::tearDownScreen();
}

void InfoView::handleClickEvent(const touchgfx::ClickEvent& event)
{
    InfoViewBase::handleClickEvent(event);

    if (event.getType() == touchgfx::ClickEvent::RELEASED)
    {
        static_cast<FrontendApplication*>(touchgfx::Application::getInstance())->gotoDashboardScreenNoTransition();
    }
}

void InfoView::handleTickEvent()
{
    InfoViewBase::handleTickEvent();
    setRawValues(presenter->getPotRaw(), presenter->getLdrRaw());
}

void InfoView::setRawValues(int pot, int ldr)
{
    if (pot != lastPot)
    {
        lastPot = pot;
        Unicode::snprintf(potValueBuffer, POTVALUE_SIZE, "%d", pot);
        potValue.invalidate();
    }

    if (ldr != lastLdr)
    {
        lastLdr = ldr;
        Unicode::snprintf(ldrValueBuffer, LDRVALUE_SIZE, "%d", ldr);
        ldrValue.invalidate();
    }
}
