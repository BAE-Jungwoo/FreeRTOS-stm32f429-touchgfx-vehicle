#ifndef DASHBOARDPRESENTER_HPP
#define DASHBOARDPRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class DashboardView;

class DashboardPresenter : public touchgfx::Presenter, public ModelListener
{
public:
    DashboardPresenter(DashboardView& v);

    /**
     * The activate function is called automatically when this screen is "switched in"
     * (ie. made active). Initialization logic can be placed here.
     */
    virtual void activate();

    /**
     * The deactivate function is called automatically when this screen is "switched out"
     * (ie. made inactive). Teardown functionality can be placed here.
     */
    virtual void deactivate();

    virtual ~DashboardPresenter() {}

    // ── View 가 Model 을 건드릴 때 쓰는 통로 ──────────────────
    void cycleHeadlightMode()
    {
        model->cycleHeadlightMode();
    }
    void toggleTurnSignal(Model::TurnSignal which)
    {
        model->toggleTurnSignal(which);
    }
    void toggleHazard()
    {
        model->toggleHazard();
    }

    // ── View 가 Model 에서 읽어가는 값 ────────────────────────
    Model::HeadlightMode getHeadlightMode() const
    {
        return model->getHeadlightMode();
    }
    bool isHeadlightOn() const
    {
        return model->isHeadlightOn();
    }
    Model::TurnSignal getTurnSignal() const
    {
        return model->getTurnSignal();
    }
    bool getBlinkPhase() const
    {
        return model->getBlinkPhase();
    }
    int getSpeed() const
    {
        return model->getSpeed();
    }
    bool isOverspeedWarning() const
    {
        return model->isOverspeedWarning();
    }
    int getRpmPercent() const
    {
        return model->getRpmPercent();
    }
    int getAmbientRaw() const
    {
        return model->getAmbientRaw();
    }

private:
    DashboardPresenter();

    DashboardView& view;
};

#endif // DASHBOARDPRESENTER_HPP
