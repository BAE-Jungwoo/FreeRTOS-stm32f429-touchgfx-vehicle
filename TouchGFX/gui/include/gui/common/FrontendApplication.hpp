#ifndef FRONTENDAPPLICATION_HPP
#define FRONTENDAPPLICATION_HPP

#include <gui_generated/common/FrontendApplicationBase.hpp>

class FrontendHeap;

using namespace touchgfx;

class FrontendApplication : public FrontendApplicationBase
{
public:
    FrontendApplication(Model& m, FrontendHeap& heap);
    virtual ~FrontendApplication() { }

    virtual void handleTickEvent()
    {
        model.tick();
        FrontendApplicationBase::handleTickEvent();
    }

    /**
     * Info 화면으로 전환한다.
     *
     * TouchGFX Designer 는 화면 전환 인터랙션이 걸린 화면에 대해서만 goto 함수를
     * 생성한다. Designer 에는 "화면 아무 곳이나 터치" 트리거가 없어서 Info 로 가는
     * 인터랙션을 만들 수 없으므로 여기에 직접 구현했다.
     * (Dashboard 로 돌아가는 함수는 시작 화면이라 Base 에 이미 생성되어 있다.)
     */
    void gotoInfoScreen();

protected:
    touchgfx::Callback<FrontendApplication> infoTransitionCallback;
    void gotoInfoScreenImpl();
};

#endif // FRONTENDAPPLICATION_HPP
