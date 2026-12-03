#ifndef INFOPRESENTER_HPP
#define INFOPRESENTER_HPP

#include <gui/model/ModelListener.hpp>
#include <mvp/Presenter.hpp>

using namespace touchgfx;

class InfoView;

class InfoPresenter : public touchgfx::Presenter, public ModelListener
{
public:
    InfoPresenter(InfoView& v);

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

    virtual ~InfoPresenter() {}

    /** 가변저항 ADC 값 (1/8 저역 통과 필터 적용) */
    int getPotRaw() const
    {
        return model->getPotRaw();
    }
    /** LDR ADC 값 (1/8 저역 통과 필터 적용) */
    int getLdrRaw() const
    {
        return model->getAmbientRaw();
    }

private:
    InfoPresenter();

    InfoView& view;
};

#endif // INFOPRESENTER_HPP
