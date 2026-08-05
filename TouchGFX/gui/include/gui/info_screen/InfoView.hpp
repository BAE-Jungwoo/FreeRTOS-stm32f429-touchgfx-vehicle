#ifndef INFOVIEW_HPP
#define INFOVIEW_HPP

#include <gui_generated/info_screen/InfoViewBase.hpp>
#include <gui/info_screen/InfoPresenter.hpp>

class InfoView : public InfoViewBase
{
public:
    InfoView();
    virtual ~InfoView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    /** 아무 곳이나 터치하면 Dashboard 로 돌아간다. */
    virtual void handleClickEvent(const touchgfx::ClickEvent& event);

    /** 값이 계속 갱신되도록 매 틱 Model 을 다시 읽는다. */
    virtual void handleTickEvent();

    /** 두 센서의 ADC 원시값을 그대로 표시한다. 배선/스케일링 확인용. */
    void setRawValues(int pot, int ldr);

protected:
    int lastPot;
    int lastLdr;
};

#endif // INFOVIEW_HPP
