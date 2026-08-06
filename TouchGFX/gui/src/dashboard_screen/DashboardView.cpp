#include <gui/dashboard_screen/DashboardView.hpp>
#include <gui/common/AppConfig.h>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/Unicode.hpp>
#include <texts/TextKeysAndLanguages.hpp>

namespace
{
// 게이지는 왼쪽 아래(225도)에서 시계방향으로 270도를 쓴다.
const int GAUGE_START = 225;
const int GAUGE_SWEEP = 270;

// 막대 그래프의 최대 픽셀 폭 (Designer 의 트랙 폭과 같아야 한다)
const int BAR_FULL_WIDTH = 118;

// ── 터치 구역 ─────────────────────────────────────────────────
// 저항막 터치라 꾹 눌러야 하고 화면도 작다. 구역은 넉넉하게 잡는다.
const int TOPBAR_H = 38;      // 상단바 높이 (Designer 의 topBar 와 같아야 함)
const int BOTTOMBAR_Y = 204;  // 하단바 시작 y
const int ZONE_LEFT_END = 100;    // 좌회전 구역: x < 100
const int ZONE_CENTER_END = 220;  // 헤드라이트 구역: 100 <= x < 220, 그 뒤는 우회전
const int HAZARD_X = 176;
const int HAZARD_Y = 162;
const int HAZARD_W = 138;
const int HAZARD_H = 34;
}

DashboardView::DashboardView()
    : currentSpeed(-1),
      currentAmbient(-1),
      currentMode(Model::HEADLIGHT_MODE_COUNT),
      currentOn(false),
      leftLit(-1),
      rightLit(-1),
      hazardActive(-1)
{
}

void DashboardView::setupScreen()
{
    DashboardViewBase::setupScreen();

    // 화살표는 항상 보이게 둔다. 눌러야 할 자리가 안 보이면 누를 수가 없다.
    // 꺼진 상태는 어두운 회색, 켜진 상태는 초록으로 구분한다.
    signalLeft.setVisible(true);
    signalRight.setVisible(true);

    refreshFromModel();
}

void DashboardView::tearDownScreen()
{
    DashboardViewBase::tearDownScreen();
}

void DashboardView::refreshFromModel()
{
    // 화면에 새로 들어온 것이므로 걸러내지 말고 전부 다시 그린다.
    currentSpeed = -1;
    currentAmbient = -1;
    currentMode = Model::HEADLIGHT_MODE_COUNT;
    leftLit = -1;
    rightLit = -1;
    hazardActive = -1;

    setSpeed(presenter->getSpeed());
    setOverspeedWarning(presenter->isOverspeedWarning());
    setRpmPercent(presenter->getRpmPercent());
    setAmbient(presenter->getAmbientRaw());
    setHeadlight(presenter->getHeadlightMode(), presenter->isHeadlightOn());
    applyTurnSignals();
}

void DashboardView::handleClickEvent(const touchgfx::ClickEvent& event)
{
    // 위젯이 먼저 처리할 기회를 준다.
    DashboardViewBase::handleClickEvent(event);

    if (event.getType() != touchgfx::ClickEvent::RELEASED)
    {
        return;
    }

    const int x = event.getX();
    const int y = event.getY();

    if (x >= HAZARD_X && x < HAZARD_X + HAZARD_W &&
        y >= HAZARD_Y && y < HAZARD_Y + HAZARD_H)
    {
        presenter->toggleHazard();
    }
    else if (y < TOPBAR_H)
    {
        if (x < ZONE_LEFT_END)
        {
            presenter->toggleTurnSignal(Model::TURN_LEFT);
        }
        else if (x < ZONE_CENTER_END)
        {
            presenter->cycleHeadlightMode();
        }
        else
        {
            presenter->toggleTurnSignal(Model::TURN_RIGHT);
        }
    }
    else if (y >= BOTTOMBAR_Y)
    {
        static_cast<FrontendApplication*>(touchgfx::Application::getInstance())->gotoInfoScreen();
    }
}

void DashboardView::handleTickEvent()
{
    DashboardViewBase::handleTickEvent();

    // 센서 값을 매 틱 반영한다. 각 set 함수가 값이 그대로면 스스로 빠져나가므로
    // 실제로 다시 그리는 건 변한 위젯뿐이다.
    setSpeed(presenter->getSpeed());
    setOverspeedWarning(presenter->isOverspeedWarning());
    setRpmPercent(presenter->getRpmPercent());
    setAmbient(presenter->getAmbientRaw());
    setHeadlight(presenter->getHeadlightMode(), presenter->isHeadlightOn());
    applyTurnSignals();
}

void DashboardView::applyTurnSignals()
{
    const Model::TurnSignal sig = presenter->getTurnSignal();
    const bool phase = presenter->getBlinkPhase();
    const bool hazard = sig == Model::TURN_HAZARD;

    setHazard(hazard);
    setTurnSignals(phase && (sig == Model::TURN_LEFT || hazard),
                   phase && (sig == Model::TURN_RIGHT || hazard));
}

void DashboardView::setSpeed(int kmh)
{
    if (kmh < 0)
    {
        kmh = 0;
    }
    if (kmh > MAX_SPEED)
    {
        kmh = MAX_SPEED;
    }
    if (kmh == currentSpeed)
    {
        return;
    }
    currentSpeed = kmh;

    // 숫자
    Unicode::snprintf(speedValueBuffer, SPEEDVALUE_SIZE, "%d", kmh);
    speedValue.invalidate();

    // 게이지 아크 — 속도 구간에 따라 색이 바뀐다
    colortype arcColor;
    if (kmh <= 90)
    {
        arcColor = Color::getColorFromRGB(0, 229, 255);
    }
    else if (kmh < APP_OVERSPEED_ON)
    {
        arcColor = Color::getColorFromRGB(255, 179, 0);
    }
    else
    {
        arcColor = Color::getColorFromRGB(255, 59, 48);
    }
    gaugeFillPainter.setColor(arcColor);
    gaugeFill.updateArcEnd(GAUGE_START + (GAUGE_SWEEP * kmh) / MAX_SPEED);
    gaugeFill.invalidate();
}

void DashboardView::setOverspeedWarning(bool active)
{
    if (active != warnLabel.isVisible())
    {
        warnLabel.setVisible(active);
        warnLabel.invalidate();
    }
}

void DashboardView::setRpmPercent(int percent)
{
    setBarWidth(rpmFill, percent, 100, BAR_FULL_WIDTH);
}

void DashboardView::setAmbient(int raw)
{
    if (raw < 0)
    {
        raw = 0;
    }
    if (raw > APP_ADC_MAX_VALUE)
    {
        raw = APP_ADC_MAX_VALUE;
    }
    if (raw == currentAmbient)
    {
        return;
    }
    currentAmbient = raw;

    Unicode::snprintf(ambValueBuffer, AMBVALUE_SIZE, "%d", raw);
    ambValue.invalidate();

    setBarWidth(ambFill, raw, APP_ADC_MAX_VALUE, BAR_FULL_WIDTH);
}

void DashboardView::setHeadlight(Model::HeadlightMode mode, bool on)
{
    if (mode == currentMode && on == currentOn)
    {
        return;
    }
    currentMode = mode;
    currentOn = on;

    switch (mode)
    {
    case Model::HEADLIGHT_ON:
        headlightLabel.setTypedText(touchgfx::TypedText(T_T_LIGHTS_ON));
        break;
    case Model::HEADLIGHT_OFF:
        headlightLabel.setTypedText(touchgfx::TypedText(T_T_LIGHTS_OFF));
        break;
    default:
        headlightLabel.setTypedText(touchgfx::TypedText(T_T_LIGHTS_AUTO));
        break;
    }

    // 글자는 모드를, 색은 실제 점등 여부를 나타낸다.
    if (on)
    {
        headlightPill.setColor(Color::getColorFromRGB(255, 179, 0));
        headlightLabel.setColor(Color::getColorFromRGB(10, 14, 20));
    }
    else
    {
        headlightPill.setColor(Color::getColorFromRGB(28, 35, 46));
        headlightLabel.setColor(Color::getColorFromRGB(95, 105, 120));
    }
    headlightPill.invalidate();
    headlightLabel.invalidate();
}

void DashboardView::setTurnSignals(bool left, bool right)
{
    // 숨기지 않고 색만 바꾼다. 꺼져 있어도 화살표가 보여야 어디를 눌러야
    // 하는지 알 수 있다.
    const colortype litColor = Color::getColorFromRGB(0, 230, 118);
    const colortype idleColor = Color::getColorFromRGB(55, 63, 75);

    if (static_cast<int>(left) != leftLit)
    {
        leftLit = left;
        signalLeft.setColor(left ? litColor : idleColor);
        signalLeft.invalidate();
    }
    if (static_cast<int>(right) != rightLit)
    {
        rightLit = right;
        signalRight.setColor(right ? litColor : idleColor);
        signalRight.invalidate();
    }
}

void DashboardView::setHazard(bool active)
{
    if (static_cast<int>(active) == hazardActive)
    {
        return;
    }
    hazardActive = active;

    if (active)
    {
        hazardPill.setColor(Color::getColorFromRGB(255, 59, 48));
        hazardLabel.setColor(Color::getColorFromRGB(255, 255, 255));
    }
    else
    {
        hazardPill.setColor(Color::getColorFromRGB(30, 38, 50));
        hazardLabel.setColor(Color::getColorFromRGB(120, 130, 145));
    }

    hazardPill.invalidate();
    hazardLabel.invalidate();
}

void DashboardView::setBarWidth(touchgfx::Box& bar, int value, int maxValue, int fullWidth)
{
    if (value < 0)
    {
        value = 0;
    }
    if (value > maxValue)
    {
        value = maxValue;
    }

    const int16_t width = static_cast<int16_t>((fullWidth * value) / maxValue);
    if (width == bar.getWidth())
    {
        return;
    }

    // 줄어드는 경우까지 덮으려면 변경 전/후 영역을 모두 무효화해야 한다.
    bar.invalidate();
    bar.setWidth(width);
    bar.invalidate();
}
