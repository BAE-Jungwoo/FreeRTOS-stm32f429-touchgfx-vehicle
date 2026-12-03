#ifndef DASHBOARDVIEW_HPP
#define DASHBOARDVIEW_HPP

#include <gui_generated/dashboard_screen/DashboardViewBase.hpp>
#include <gui/dashboard_screen/DashboardPresenter.hpp>

class DashboardView : public DashboardViewBase
{
public:
    DashboardView();
    virtual ~DashboardView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    /** 터치 영역 판정. 이 화면에는 버튼 위젯이 없고 좌표로 구역을 나눈다. */
    virtual void handleClickEvent(const touchgfx::ClickEvent& event);

    /** 방향지시등 깜빡임 타이밍. */
    virtual void handleTickEvent();

    /** Model 의 현재 값을 화면 전체에 다시 반영한다. */
    void refreshFromModel();

    /** 속도계 갱신. kmh 는 0 ~ MAX_SPEED 로 클램프된다. */
    void setSpeed(int kmh);

    /** WarningTask가 판단한 과속 경고 표시. */
    void setOverspeedWarning(bool active);

    /** RPM 막대 갱신. 0 ~ 100 (%) */
    void setRpmPercent(int percent);

    /** 조도 막대 + 수치 갱신. raw 는 필터를 거친 12비트 ADC 값 (0 ~ 4095) */
    void setAmbient(int raw);

    /** 상단 표시등. mode 는 글자로, on 은 색으로 나타낸다. */
    void setHeadlight(Model::HeadlightMode mode, bool on);

    /** 방향지시등 화살표 표시. 깜빡임 위상은 Model 이 센다. */
    void setTurnSignals(bool left, bool right);

    /** 비상등 버튼의 활성 상태를 표시한다. */
    void setHazard(bool active);

    /** 게이지 눈금의 최대값. 속도를 만들어내는 Model 과 같아야 한다. */
    static const int MAX_SPEED = Model::MAX_SPEED;

protected:
    /** 게이지 색. 빨간색은 과속 경고 상태를 따르고, 그 외에는 속도로 정한다. */
    touchgfx::colortype gaugeColor(int kmh) const;

    /** 막대 그래프 하나를 비율에 맞춰 다시 그린다. */
    void setBarWidth(touchgfx::Box& bar, int value, int maxValue, int fullWidth);

    /** 현재 깜빡임 위상을 방향지시등 위젯에 적용한다. */
    void applyTurnSignals();

    /**
     * 마지막으로 화면에 반영한 값들. 매 틱 Model 을 다시 읽기 때문에
     * 값이 그대로면 다시 그리지 않도록 여기서 걸러낸다.
     */
    int currentSpeed;
    int currentAmbient;
    Model::HeadlightMode currentMode;
    bool currentOn;

    /** 게이지 색에 반영된 과속 경고 상태. */
    bool gaugeWarning;

    /** 화살표 점등 상태. -1 은 "아직 한 번도 안 그림". */
    int leftLit;
    int rightLit;
    int hazardActive;
};

#endif // DASHBOARDVIEW_HPP
