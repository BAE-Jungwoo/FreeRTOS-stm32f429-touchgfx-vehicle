#include <gui/dashboard_screen/DashboardView.hpp>
#include <gui/common/AppConfig.h>
#include <gui/common/FrontendApplication.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/Unicode.hpp>
#include <texts/TextKeysAndLanguages.hpp>

namespace
{
const int GAUGE_START = 225;
const int GAUGE_SWEEP = 270;

const int BAR_FULL_WIDTH = 118;

const int TOPBAR_H = 38;
const int BOTTOMBAR_Y = 204;
const int ZONE_LEFT_END = 100;
const int ZONE_CENTER_END = 220;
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
      gaugeWarning(false),
      leftLit(-1),
      rightLit(-1),
      hazardActive(-1)
{
}

void DashboardView::setupScreen()
{
    DashboardViewBase::setupScreen();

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

    Unicode::snprintf(speedValueBuffer, SPEEDVALUE_SIZE, "%d", kmh);
    speedValue.invalidate();

    gaugeFillPainter.setColor(gaugeColor(kmh));
    gaugeFill.updateArcEnd(GAUGE_START + (GAUGE_SWEEP * kmh) / MAX_SPEED);
    gaugeFill.invalidate();
}

colortype DashboardView::gaugeColor(int kmh) const
{
    // 경고 문구와 같은 기준(130 km/h에 켜지고 120 km/h에 꺼짐)으로 빨간색을 정한다.
    if (gaugeWarning)
    {
        return Color::getColorFromRGB(255, 59, 48);
    }
    if (kmh <= APP_GAUGE_CAUTION_KMH)
    {
        return Color::getColorFromRGB(0, 229, 255);
    }
    return Color::getColorFromRGB(255, 179, 0);
}

void DashboardView::setOverspeedWarning(bool active)
{
    if (active != gaugeWarning)
    {
        gaugeWarning = active;
        gaugeFillPainter.setColor(gaugeColor(currentSpeed));
        gaugeFill.invalidate();
    }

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

    bar.invalidate();
    bar.setWidth(width);
    bar.invalidate();
}
